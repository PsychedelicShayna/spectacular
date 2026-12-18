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
#include <QInputMethod>
#include <QScreen>
#include <QShortcut>
#if WITH_X11
#include <private/qtx11extras_p.h>
#include <xcb/xcb.h>
#endif

using namespace Qt::StringLiterals;

QList<CaptureWindow *> CaptureWindow::s_captureWindowInstances = {};
qreal CaptureWindow::s_maxDevicePixelRatio = 1;
CaptureWindow *CaptureWindow::s_interactiveWindow = nullptr;
bool CaptureWindow::s_interactionHeld = false;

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
    if (!isInteractive() || !isExposed()) {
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
    if (isExposed()) {
        syncGeometryWithScreen();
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
