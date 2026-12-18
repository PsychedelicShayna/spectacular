/* This file is part of Spectacle, the KDE screenshot utility
 * SPDX-FileCopyrightText: 2015 Boudhayan Gupta <bgupta@kde.org>
 * SPDX-FileCopyrightText: 2019 David Redondo <kde@david-redondo.de>
 * SPDX-FileCopyrightText: 2022 Noah Davis <noahadvs@gmail.com>
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#include "CaptureWindow.h"

#include "Config.h"
#include "Gui/SelectionEditor.h"
#include "SpectacleCore.h"

#include <KWaylandExtras>
#include <KWindowSystem>

#include <QApplication>
#include <QCursor>
#include <QClipboard>
#include <QDialog>
#include <QElapsedTimer>
#include <QEventLoopLocker>
#include <QInputMethod>
#include <QScreen>
#include <QShortcut>
#include <QTimer>
#if WITH_X11
#include <private/qtx11extras_p.h>
#include <xcb/xcb.h>
#endif

#include <algorithm>

using namespace Qt::StringLiterals;

QList<CaptureWindow *> CaptureWindow::s_captureWindowInstances = {};
qreal CaptureWindow::s_maxDevicePixelRatio = 1;
CaptureWindow *CaptureWindow::s_interactiveWindow = nullptr;
bool CaptureWindow::s_interactionHeld = false;
int CaptureWindow::s_focusRecoveries = 0;

namespace
{
// Focus losses closer together than this are answered by one deferred recheck.
constexpr int focusRecoveryIntervalMs = 500;
// After this many recoveries in quick succession another client is contesting the keyboard; stop.
constexpr int maxRapidFocusRecoveries = 3;
QElapsedTimer s_lastFocusRecovery;
// The overlay that held the keyboard when it was lost; the recheck only ever focuses it.
QPointer<CaptureWindow> s_focusRecoveryTarget;
// Set while the overlays are hidden behind one of our dialogs; overlays of a capture started
// meanwhile wait too. Keeps the process alive while nothing of ours is visible.
std::unique_ptr<QEventLoopLocker> s_dialogSuspension;
}

CaptureWindow::CaptureWindow(Mode mode, QScreen *screen, QQmlEngine *engine, const QPointF &documentOrigin)
    : SpectacleWindow(engine, nullptr)
    , m_screenToFollow(screen)
    , m_documentOrigin(documentOrigin)
{
    s_captureWindowInstances.append(this);

    // Set up shortcuts. We won't need to access these again and the memory will be managed by Qt.
    new QShortcut(QKeySequence::Save, this, this, &CaptureWindow::save);
    new QShortcut(QKeySequence::SaveAs, this, this, &CaptureWindow::saveAs);
    new QShortcut(QKeySequence::Copy, this, this, &CaptureWindow::copyImage);
    new QShortcut(QKeySequence::Print, this, this, [this] {
        if (!s_interactionHeld) {
            showPrintDialog();
        }
    });

    // One application-wide connection is enough.
    static const auto focusConnection = connect(qGuiApp, &QGuiApplication::focusWindowChanged, qApp, &CaptureWindow::onFocusWindowChanged);
    Q_UNUSED(focusConnection);
    // A fresh capture starts with a full recovery budget.
    if (s_captureWindowInstances.size() == 1) {
        s_focusRecoveries = 0;
        s_lastFocusRecovery.invalidate();
    }
    m_context->setContextObject(this); // Must be before QML is initialized

    Qt::WindowFlags windowFlags = {
        Qt::Window, // the default window flag
        Qt::FramelessWindowHint,
        Qt::NoDropShadowWindowHint,
        Qt::MaximizeUsingFullscreenGeometryHint // also use the areas where system UIs are
    };
#if WITH_X11
    if (KWindowSystem::isPlatformX11()) {
        windowFlags |= Qt::BypassWindowManagerHint;
    }
#endif
    setFlags(windowFlags);

    setWindowStates(Qt::WindowFullScreen);

    KWaylandExtras::setXdgToplevelTag(this, QStringLiteral("region-editor"));

    this->setColor(Qt::transparent);

    // follow a screen
    connect(screen, &QScreen::geometryChanged, this, &CaptureWindow::syncGeometryWithScreen);
    connect(screen, &QScreen::physicalDotsPerInchChanged, this, &CaptureWindow::syncGeometryWithScreen);
    syncGeometryWithScreen();
    Q_EMIT screenToFollowChanged();
    // BUG: https://bugs.kde.org/show_bug.cgi?id=502047
    // Workaround window choosing wrong screen with some fractional DPR screen layout combinations.
    connect(this, &QWindow::screenChanged, this, [this] {
        syncGeometryWithScreen();
    });

    // sync visibility
    connect(this, &QWindow::visibilityChanged, this, [this](QWindow::Visibility visibility) {
        if (s_synchronizingVisibility || s_captureWindowInstances.size() <= 1) {
            return;
        }
        s_synchronizingVisibility = true;
        for (auto window : std::as_const(s_captureWindowInstances)) {
            if (window == this) {
                continue;
            }
            window->setVisibility(visibility);
        }
        s_synchronizingVisibility = false;
    });

    // setup selectionEditor
    auto selectionEditor = SelectionEditor::instance();
    connect(selectionEditor, &SelectionEditor::screensRectChanged, this, [this]() {
        syncGeometryWithScreen();
    });
    // The motion gate is shared. A passive monitor presenting the same update must not
    // grant another sample; retired windows must not reopen a later capture's gate.
    connect(this, &QQuickWindow::frameSwapped, this, [this, selectionEditor] {
        if (isInteractive() && isVisible()) {
            selectionEditor->framePresented();
        }
    }, Qt::QueuedConnection);

    // The overlay under the pointer carries the editor. Decide before QML loads so the
    // other overlays never instantiate it.
    const auto cursorScreen = QGuiApplication::screenAt(QCursor::pos());
    if (screen == cursorScreen || (!s_interactiveWindow && !cursorScreen)) {
        setInteractiveWindow(this);
    }

    // set up QML
    setMode(mode); // sets source and other stuff based on mode.
    installEventFilter(selectionEditor);
    if (auto rootItem = rootObject()) {
        rootItem->installEventFilter(selectionEditor);
    }
}

CaptureWindow::~CaptureWindow()
{
    s_captureWindowInstances.removeOne(this);
    if (s_interactiveWindow == this) {
        s_interactiveWindow = nullptr;
        s_interactionHeld = false;
    }
    removeEventFilter(SelectionEditor::instance());
    if (auto rootItem = rootObject()) {
        rootItem->removeEventFilter(SelectionEditor::instance());
    }
}

CaptureWindow::UniquePointer CaptureWindow::makeUnique(Mode mode, QScreen *screen, QQmlEngine *engine, const QPointF &documentOrigin)
{
    return UniquePointer(new CaptureWindow(mode, screen, engine, documentOrigin), [](CaptureWindow *window) {
        // Retirement precedes deferred QObject deletion. Never focus or create another
        // editor on a sibling that is about to go away with this capture.
        if (s_interactiveWindow == window) {
            s_interactiveWindow = nullptr;
            s_interactionHeld = false;
        }
        s_captureWindowInstances.removeOne(window);
        deleter(window);
    });
}

QList<CaptureWindow *> CaptureWindow::instances()
{
    return s_captureWindowInstances;
}

QScreen *CaptureWindow::screenToFollow() const
{
    return m_screenToFollow;
}

qreal CaptureWindow::maxDevicePixelRatio()
{
    return s_maxDevicePixelRatio;
}

bool CaptureWindow::isInteractive() const
{
    return s_interactiveWindow == this;
}

void CaptureWindow::setInteractiveWindow(CaptureWindow *window)
{
    // A pending decision keeps the editor where it was asked; only teardown may move it.
    if (s_interactiveWindow == window || !s_captureWindowInstances.contains(window) || (s_interactionHeld && s_interactiveWindow)) {
        return;
    }
    auto previous = s_interactiveWindow;
    s_interactiveWindow = window;
    if (previous) {
        Q_EMIT previous->interactiveChanged();
    }
    if (window) {
        Q_EMIT window->interactiveChanged();
        window->focusIfInteractive();
    }
}

void CaptureWindow::focusInteractive()
{
    if (s_interactiveWindow) {
        s_interactiveWindow->focusIfInteractive();
    }
}

void CaptureWindow::focusIfInteractive()
{
    if (s_dialogSuspension || !isInteractive() || !isVisible() || !isExposed()) {
        return;
    }
    requestActivate();
#if WITH_X11
    if (KWindowSystem::isPlatformX11()) {
        xcb_set_input_focus(QX11Info::connection(), XCB_INPUT_FOCUS_POINTER_ROOT, winId(), XCB_TIME_CURRENT_TIME);
        xcb_flush(QX11Info::connection());
    }
#endif
}

bool CaptureWindow::isKeyboardElsewhere()
{
    const auto focusWindow = QGuiApplication::focusWindow();
    return focusWindow && !qobject_cast<CaptureWindow *>(focusWindow);
}

void CaptureWindow::suspendForDialog(QDialog *dialog)
{
#if WITH_X11
    if (!dialog || !KWindowSystem::isPlatformX11() || s_dialogSuspension || s_captureWindowInstances.isEmpty()) {
        return;
    }
    for (auto window : std::as_const(s_captureWindowInstances)) {
        // Recording overlays let input through to the desktop and must stay up.
        if (!window->isVisible() || window->flags().testFlag(Qt::WindowTransparentForInput)) {
            return;
        }
    }
    // Nothing else is visible while a capture is up, so the hidden overlays would otherwise let
    // the process quit when the dialog closes.
    s_dialogSuspension = std::make_unique<QEventLoopLocker>();
    // The dialog no longer belongs to a hidden overlay, which also keeps overlay shortcuts
    // from matching keys typed into it.
    if (auto handle = dialog->windowHandle()) {
        handle->setTransientParent(nullptr);
    }
    SpectacleWindow::setVisibilityForCaptureWindows(QWindow::Hidden);
    auto resume = [] {
        if (!s_dialogSuspension) {
            return;
        }
        // Ended first so the overlays may be shown again; released last so it cannot end the process.
        const auto locker = std::move(s_dialogSuspension);
        // Shows whatever capture is current: these overlays, or a capture started while the
        // dialog was open, which waited so it would not cover the dialog.
        SpectacleWindow::setVisibilityForCaptureWindows(QWindow::FullScreen);
        // A dialog that is destroyed while focused sends no focus change, so nothing else would
        // hand the keyboard back to the capture once it is gone.
        QTimer::singleShot(0, qApp, [] {
            const auto window = s_interactiveWindow;
            const auto focus = QGuiApplication::focusWindow();
            const bool ourOtherWindowHasKeyboard = focus && focus->isVisible() && !qobject_cast<CaptureWindow *>(focus);
            if (window && s_captureWindowInstances.contains(window) && window->isVisible() && !ourOtherWindowHasKeyboard
                && !QGuiApplication::modalWindow()) {
                window->focusIfInteractive();
            }
        });
    };
    // A finished dialog may be destroyed after another one has already taken its place.
    const auto destroyed = connect(dialog, &QObject::destroyed, qApp, resume, Qt::SingleShotConnection);
    connect(dialog, &QDialog::finished, qApp, [destroyed, resume] {
        QObject::disconnect(destroyed);
        resume();
    }, Qt::SingleShotConnection);
#else
    Q_UNUSED(dialog);
#endif
}

bool CaptureWindow::isSuspendedForDialog()
{
    return bool(s_dialogSuspension);
}

void CaptureWindow::onFocusWindowChanged(QWindow *focusWindow)
{
    for (auto window : std::as_const(s_captureWindowInstances)) {
        Q_EMIT window->keyboardElsewhereChanged();
    }
#if WITH_X11
    if (!KWindowSystem::isPlatformX11()) {
        return;
    }
    static QTimer *recheck = [] {
        auto timer = new QTimer(qApp);
        timer->setSingleShot(true);
        connect(timer, &QTimer::timeout, qApp, &CaptureWindow::recoverKeyboardFocus);
        return timer;
    }();
    if (focusWindow) {
        // One of our windows has the keyboard: an overlay, a dialog or a menu.
        recheck->stop();
        return;
    }
    if (recheck->isActive()) {
        return;
    }
    // Only a registered overlay of the running capture is eligible; retired ones are being deleted.
    if (!s_interactiveWindow || !s_captureWindowInstances.contains(s_interactiveWindow)) {
        return;
    }
    s_focusRecoveryTarget = s_interactiveWindow;
    const qint64 sinceLast = s_lastFocusRecovery.isValid() ? s_lastFocusRecovery.elapsed() : focusRecoveryIntervalMs;
    recheck->start(int(std::max<qint64>(0, focusRecoveryIntervalMs - sinceLast)));
#else
    Q_UNUSED(focusWindow);
#endif
}

void CaptureWindow::recoverKeyboardFocus()
{
    // Re-checked when the deferred call runs: the capture may have ended, moved to another
    // screen, started recording, or a dialog or menu of ours may now own the keyboard.
    const auto window = s_focusRecoveryTarget.data();
    s_focusRecoveryTarget.clear();
    if (!window || window != s_interactiveWindow || !s_captureWindowInstances.contains(window) || !window->isVisible() || !window->isExposed()
        || window->flags().testFlag(Qt::WindowTransparentForInput) || QGuiApplication::focusWindow() || QGuiApplication::modalWindow()
        || QApplication::activePopupWidget()) {
        return;
    }
    const bool rapid = s_lastFocusRecovery.isValid() && s_lastFocusRecovery.elapsed() < 2 * focusRecoveryIntervalMs;
    s_focusRecoveries = rapid ? s_focusRecoveries + 1 : 1;
    if (s_focusRecoveries > maxRapidFocusRecoveries) {
        // Leave the keyboard where the other client keeps putting it; a click on the overlay takes it back.
        return;
    }
    s_lastFocusRecovery.start();
    window->focusIfInteractive();
}

bool CaptureWindow::isEditingText()
{
    // Keep the editor where text is being typed; moving away would discard it.
    const auto focus = QGuiApplication::focusObject();
    return s_interactiveWindow && focus && (focus->inherits("QQuickTextEdit") || focus->inherits("QQuickTextInput"));
}

void CaptureWindow::claimInteraction()
{
    if (!isInteractive() && isEditingText()) {
        // The outgoing TextTool's debounce timer dies with its loader. Flush the IME
        // first, then commit the edit to the undo stack before changing focus.
        QGuiApplication::inputMethod()->commit();
        if (auto document = SpectacleCore::instance()->annotationDocument()) {
            document->selectedItemWrapper()->commitChanges();
            // The next editor may be on a screen that cannot show this text; it must
            // not reopen it and take the typing there.
            document->deselectItem();
        }
        if (s_interactiveWindow) {
            s_interactiveWindow->contentItem()->forceActiveFocus();
        }
    }
    setInteractiveWindow(this);
}

void CaptureWindow::holdInteraction(bool held)
{
    // A retired loader can close its dialog after the next owner has opened one.
    if (isInteractive()) {
        s_interactionHeld = held;
    }
}

bool CaptureWindow::isInteractionHeld()
{
    return s_interactionHeld;
}

void CaptureWindow::handOverToPointerScreen()
{
    if (QGuiApplication::mouseButtons() != Qt::NoButton || isEditingText()) {
        return;
    }
    const auto screen = QGuiApplication::screenAt(QCursor::pos());
    for (auto window : std::as_const(s_captureWindowInstances)) {
        if (window->screenToFollow() == screen && window->isVisible()) {
            setInteractiveWindow(window);
            return;
        }
    }
}

bool CaptureWindow::event(QEvent *event)
{
    if (event->type() == QEvent::Enter && QGuiApplication::mouseButtons() == Qt::NoButton && !isEditingText()) {
        setInteractiveWindow(this);
    }
    const bool handled = SpectacleWindow::event(event);
    if (event->type() == QEvent::MouseButtonRelease && QGuiApplication::mouseButtons() == Qt::NoButton) {
        // A drag keeps the editor on the screen it started on, and the screen it ends on gets
        // no Enter event. Hand over after delivery so the editor is never unloaded mid-event.
        QMetaObject::invokeMethod(this, [this] {
            if (isVisible() && isInteractive()) {
                handOverToPointerScreen();
            }
        }, Qt::QueuedConnection);
    }
    return handled;
}

void CaptureWindow::setMode(CaptureWindow::Mode mode)
{
    syncGeometryWithScreen();
    QVariantMap initialProperties = {// Set the parent in initialProperties to avoid having
                                     // the parent and window be null in Component.onCompleted
                                     {u"parent"_s, QVariant::fromValue(contentItem())}};
    setSource(QUrl("%1/Gui/CaptureOverlay.qml"_L1.arg(SPECTACLE_QML_PATH)), initialProperties);
}

bool CaptureWindow::accept()
{
    return !s_interactionHeld && SelectionEditor::instance()->acceptSelection();
}

void CaptureWindow::cancel()
{
    SpectacleCore::instance()->cancelScreenshot();
}

// The window-level shortcuts below are not blocked by an open QML dialog, so they check
// the pending decision themselves.
void CaptureWindow::save()
{
    if (!s_interactionHeld) {
        SelectionEditor::instance()->acceptSelection(ExportManager::Save | ExportManager::UserAction);
    }
}

void CaptureWindow::saveAs()
{
    if (!s_interactionHeld) {
        SelectionEditor::instance()->acceptSelection(ExportManager::SaveAs | ExportManager::UserAction);
    }
}

void CaptureWindow::copyImage()
{
    if (!s_interactionHeld) {
        SelectionEditor::instance()->acceptSelection(ExportManager::CopyImage | ExportManager::UserAction);
    }
}

void CaptureWindow::copyLocation()
{
    if (!s_interactionHeld) {
        SelectionEditor::instance()->acceptSelection(ExportManager::Save | ExportManager::CopyPath | ExportManager::UserAction);
    }
}

void CaptureWindow::exposeEvent(QExposeEvent *event)
{
    SpectacleWindow::exposeEvent(event);
    // An overlay uncovered again while another overlay has the keyboard leaves it there.
    const auto focusedCapture = qobject_cast<CaptureWindow *>(QGuiApplication::focusWindow());
    if (isExposed()) {
        syncGeometryWithScreen();
    }
    if (isExposed() && (!focusedCapture || focusedCapture == this)) {
        focusIfInteractive();
    }
    // Work around release events being ignored when setting WindowTransparentForInput.
    // With WindowTransparentForInput, input device events are filtered by the
    // QPlatformWindow. You can still send synthetic input events.
    if (flags().testFlags(Qt::WindowTransparentForInput) && m_pressedButtons != Qt::NoButton) {
        QMouseEvent me(QEvent::MouseButtonRelease,
                       QPointF{0, 0},
                       QPointF{0, 0},
                       position(),
                       Qt::MouseButton(m_pressedButtons.toInt()),
                       m_pressedButtons,
                       m_pressedKeys[0].keyboardModifiers(),
                       Qt::MouseEventSynthesizedByApplication);
        QApplication::sendEvent(this, &me);
    }
    if (!isExposed()) {
        return;
    }
    qreal maxDpr = 0;
    int windowsExposed = 0;
    const auto windows = CaptureWindow::instances();
    for (auto window : windows) {
        if (!window->isExposed()) {
            return;
        }
        ++windowsExposed;
        maxDpr = std::max(maxDpr, window->devicePixelRatio());
    }
    if (windowsExposed == windows.size()) {
        if (!s_interactiveWindow && !windows.isEmpty()) {
            // The pointer's screen may have no pixels in the captured image.
            setInteractiveWindow(windows.constFirst());
        }
        const bool maxDprChanged = s_maxDevicePixelRatio != maxDpr;
        s_maxDevicePixelRatio = maxDpr;
        for (auto window : windows) {
            if (maxDprChanged) {
                Q_EMIT window->maxDevicePixelRatioChanged();
            }
            Q_EMIT window->allExposed();
        }
    }
}

void CaptureWindow::mousePressEvent(QMouseEvent *event)
{
    focusIfInteractive();
    SpectacleWindow::mousePressEvent(event);
}

void CaptureWindow::keyReleaseEvent(QKeyEvent *event)
{
    // SpectacleWindow acts on unhandled releases (New, Preferences, Help, Cancel). None of
    // them may act behind a pending decision.
    if (s_interactionHeld) {
        QQuickView::keyReleaseEvent(event);
        m_pressedKeys = {};
        return;
    }
    SpectacleWindow::keyReleaseEvent(event);
}

void CaptureWindow::showEvent(QShowEvent *event)
{
    SpectacleWindow::showEvent(event);
    syncGeometryWithScreen();
    // The pointer may be on a screen without an overlay; one overlay must still take the keyboard.
    if (!s_interactiveWindow) {
        setInteractiveWindow(this);
    }
    focusIfInteractive();
}

void CaptureWindow::syncGeometryWithScreen()
{
    if (!m_screenToFollow) {
        return;
    }

    QRect screenRect = m_screenToFollow->geometry();

    // Set minimum size to ensure the window always covers the area it is meant to.
    setMinimumSize(screenRect.size());
    setMaximumSize(screenRect.size());
    setScreen(m_screenToFollow);
    setGeometry(screenRect);
}

#include "moc_CaptureWindow.cpp"
