/*
 *  SPDX-FileCopyrightText: 2019 David Redondo <kde@david-redondo.de>
 *  SPDX-FileCopyrightText: 2015 Boudhayan Gupta <bgupta@kde.org>
 *  SPDX-FileCopyrightText: 2025 Jhair Paris <dev@jhairparis.com>
 *
 *  SPDX-License-Identifier: LGPL-2.0-or-later
 */

#include "SpectacleCore.h"
#include "CaptureModeModel.h"
#include "CommandLineOptions.h"
#include "Config.h"
#include "ExportHooks.h"
#include "ExportManager.h"
#include "Geometry.h"
#include "ImagePlacement.h"
#include "Gui/CaptureWindow.h"
#include "Gui/InlineMessageModel.h"
#include "Gui/Selection.h"
#include "Gui/SelectionEditor.h"
#include "Gui/SpectacleWindow.h"
#include "Gui/WidgetWindowUtils.h"
#include "HistoryThumbnailProvider.h"
#include "ImageMetaData.h"
#include "OcrManager.h"
#if WITH_X11
#include "Platforms/ImagePlatformXcb.h"
#endif
#include "PlasmaVersion.h"
#include "Platforms/PlatformLoader.h"
#include "RecordingModeModel.h"
#include "ShortcutActions.h"
#include "VoidTileProvider.h"
// generated
#include "settings.h"

#include <KFormat>
#include <KGlobalAccel>
#include <KIO/OpenFileManagerWindowJob>
#include <KIO/OpenUrlJob>
#include <KLocalizedString>
#include <KMessageBox>
#include <KNotification>
#include <KStatusNotifierItem>
#include <KSystemClipboard>
#include <KWindowSystem>
#if WITH_X11
#include <KX11Extras>
#include <private/qtx11extras_p.h>
#include <xcb/xcb.h>
#endif
#include <LayerShellQt/Shell>
#include <LayerShellQt/Window>

#include <algorithm>

#include <KLocalizedQmlContext>
#include <QApplication>
#include <QClipboard>
#include <QCommandLineParser>
#include <QCursor>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDir>
#include <QDrag>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QQuickImageProvider>
#include <QKeySequence>
#include <QMetaObject>
#include <QMimeData>
#include <QMessageBox>
#include <QPushButton>
#include <QMovie>
#include <QObject>
#include <QProcess>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QScopedPointer>
#include <QScopedValueRollback>
#include <QScreen>
#include <QSystemTrayIcon>
#include <QTemporaryFile>
#include <QTextStream>
#include <QTimer>
#include <QtMath>
#include <QtConcurrent/QtConcurrentRun>
#include <qobjectdefs.h>

using namespace Qt::StringLiterals;

SpectacleCore *SpectacleCore::s_self = nullptr;
static std::unique_ptr<KStatusNotifierItem> s_systemTrayIcon;

static QList<KNotification *> notifications;

#if WITH_X11
// Tiling window managers such as i3 put a new window on the focused output, whatever position it
// asks for, but honour _NET_WM_DESKTOP when it is set before the window is mapped. This returns
// that 0-based desktop and its property atom for the output whose top-left corner is origin: the only
// desktop there, else the only one there showing a window. Window managers whose desktops all share
// one viewport, and anything else ambiguous, return nothing and keep their own placement.
static std::optional<uint32_t> shownDesktopAt(const QPoint &origin, xcb_atom_t &desktopAtom)
{
    auto connection = QX11Info::connection();
    const auto root = QX11Info::appRootWindow();
    const auto atom = [connection](const char *name) {
        const auto reply = xcb_intern_atom_reply(connection, xcb_intern_atom(connection, true, strlen(name), name), nullptr);
        const xcb_atom_t result = reply ? reply->atom : xcb_atom_t(XCB_ATOM_NONE);
        free(reply);
        return result;
    };
    const auto cardinals = [connection](xcb_window_t window, xcb_atom_t property, xcb_atom_t type) {
        QList<uint32_t> values;
        const auto reply = xcb_get_property_reply(connection, xcb_get_property(connection, false, window, property, type, 0, 4096), nullptr);
        if (reply && reply->format == 32) {
            const auto data = static_cast<const uint32_t *>(xcb_get_property_value(reply));
            values = QList<uint32_t>(data, data + xcb_get_property_value_length(reply) / 4);
        }
        free(reply);
        return values;
    };

    const xcb_atom_t viewportAtom = atom("_NET_DESKTOP_VIEWPORT");
    desktopAtom = atom("_NET_WM_DESKTOP");
    if (viewportAtom == XCB_ATOM_NONE || desktopAtom == XCB_ATOM_NONE) {
        return {};
    }
    QSet<uint32_t> candidates;
    bool perOutputDesktops = false;
    const auto viewports = cardinals(root, viewportAtom, XCB_ATOM_CARDINAL);
    for (qsizetype i = 0; i + 1 < viewports.size(); i += 2) {
        perOutputDesktops |= viewports[i] != viewports[0] || viewports[i + 1] != viewports[1];
        if (int(viewports[i]) == origin.x() && int(viewports[i + 1]) == origin.y()) {
            candidates.insert(uint32_t(i / 2));
        }
    }
    if (!perOutputDesktops && viewports.size() > 2) {
        return {};
    }
    if (candidates.size() <= 1) {
        return candidates.isEmpty() ? std::nullopt : std::optional(*candidates.cbegin());
    }

    // Windows on hidden desktops are unmapped, so a viewable window marks its desktop as shown.
    QSet<uint32_t> shown;
    for (const uint32_t client : cardinals(root, atom("_NET_CLIENT_LIST"), XCB_ATOM_WINDOW)) {
        const auto desktops = cardinals(client, desktopAtom, XCB_ATOM_CARDINAL);
        if (desktops.isEmpty() || !candidates.contains(desktops.first())) {
            continue;
        }
        const auto attributes = xcb_get_window_attributes_reply(connection, xcb_get_window_attributes(connection, client), nullptr);
        if (attributes && attributes->map_state == XCB_MAP_STATE_VIEWABLE) {
            shown.insert(desktops.first());
        }
        free(attributes);
    }
    if (shown.size() == 1) {
        return *shown.cbegin();
    }
    return {};
}
#endif

namespace
{
// QML requests this synchronously. Decoding happens off-thread; the provider
// only shares the already published pixels, never a filename or a DPI variant.
class HistoryPreviewProvider final : public QQuickImageProvider
{
public:
    explicit HistoryPreviewProvider(const QImage &image)
        : QQuickImageProvider(Image)
        , m_image(image)
    {
    }

    QImage requestImage(const QString &, QSize *size, const QSize &) override
    {
        if (size) {
            *size = m_image.size();
        }
        return m_image;
    }

private:
    const QImage &m_image;
};
}

#if WITH_X11
static xcb_window_t x11FocusWindow()
{
    auto connection = QX11Info::connection();
    const auto reply = xcb_get_input_focus_reply(connection, xcb_get_input_focus(connection), nullptr);
    const xcb_window_t focus = reply ? reply->focus : xcb_window_t(XCB_NONE);
    free(reply);
    return focus;
}
#endif

// Whether no window has X keyboard focus. An overlay sets focus itself, bypassing the window
// manager, so this is where closing it leaves focus.
static bool x11FocusIsLost()
{
#if WITH_X11
    if (!KWindowSystem::isPlatformX11()) {
        return false;
    }
    const auto focus = x11FocusWindow();
    return focus == XCB_NONE || focus == XCB_INPUT_FOCUS_POINTER_ROOT || focus == QX11Info::appRootWindow();
#else
    return false;
#endif
}

// Whether another application's window has X keyboard focus.
static bool x11FocusIsForeign()
{
#if WITH_X11
    if (!KWindowSystem::isPlatformX11()) {
        return false;
    }
    const auto focus = x11FocusWindow();
    if (focus == XCB_NONE || focus == XCB_INPUT_FOCUS_POINTER_ROOT || focus == QX11Info::appRootWindow()) {
        return false;
    }
    const auto windows = QGuiApplication::allWindows();
    return std::none_of(windows.cbegin(), windows.cend(), [focus](QWindow *window) {
        return window->handle() && window->winId() == focus;
    });
#else
    return false;
#endif
}

// Whether the keyboard is in a capture overlay, or in a menu opened from one.
static bool focusIsInOverlay()
{
    for (auto window = QGuiApplication::focusWindow(); window; window = window->transientParent()) {
        if (qobject_cast<CaptureWindow *>(window)) {
            return true;
        }
    }
    return false;
}

// Takes Spectacle's windows off screen for a grab, applying each visibility in turn, and returns the
// windows it changed. A window that is minimized or hidden already is off screen and keeps that
// state, so it does not come back as anything else afterwards.
static QList<QPointer<SpectacleWindow>> hideWindowsForCapture(std::initializer_list<QWindow::Visibility> visibilities)
{
    QList<QPointer<SpectacleWindow>> shown;
    for (auto window : SpectacleWindow::instances()) {
        if (window->isVisible() && window->visibility() != QWindow::Minimized) {
            shown.append(window);
        }
    }
    for (const auto visibility : visibilities) {
        for (const auto &window : std::as_const(shown)) {
            window->setVisibility(visibility);
        }
    }
    return shown;
}

SpectacleCore::SpectacleCore(QObject *parent)
    : QObject(parent)
{
    m_grabTimer.setSingleShot(true);
    // Folders left by crashed instances go at startup; this instance's own go when it quits.
    auto sweep = QtConcurrent::run(&ExportManager::removeStaleTemporaryDirs);
    m_delayAnimation = std::make_unique<QVariantAnimation>(this);
    m_delayAnimation->setStartValue(0.0);
    m_delayAnimation->setEndValue(1.0);
    m_delayAnimation->setDuration(1);
    m_delayAnimation->setCurrentTime(0);
    auto delayAnimation = m_delayAnimation.get();
    // We need to reset this on start in case a previous instance
    // didn't reset these before it closed or crashed.
    unityLauncherUpdate({{u"progress-visible"_s, false}, {u"progress"_s, 0}});
    using State = QVariantAnimation::State;
    auto onStateChanged = [this](State newState, State oldState) {
        Q_UNUSED(oldState)
        if (newState == State::Running) {
            unityLauncherUpdate({{u"progress-visible"_s, true}});
        } else if (newState == State::Stopped) {
            unityLauncherUpdate({{u"progress-visible"_s, false}});
            m_delayAnimation->setCurrentTime(0);
        }
    };
    // What the countdown minimized goes off screen fully, as a window manager without minimizing may
    // still show it, and so does any window shown again since. A window that was minimized before
    // the countdown stays minimized.
    auto hideForGrab = [this] {
        if (!Settings::hideWindowDuringCapture()) {
            return;
        }
        for (const auto &window : std::exchange(m_minimizedForCountdown, {})) {
            if (window) {
                window->setVisibility(QWindow::Hidden);
            }
        }
        hideWindowsForCapture({QWindow::Hidden});
    };
    auto onValueChanged = [this, hideForGrab](const QVariant &value) {
        Q_EMIT captureTimeRemainingChanged();
        Q_EMIT captureProgressChanged();
        unityLauncherUpdate({{u"progress"_s, value.toReal()}});
        const auto windows = SpectacleWindow::instances();
        if (m_delayAnimation->state() != State::Stopped && !windows.isEmpty()) {
            if (captureTimeRemaining() <= 500) {
                hideForGrab();
            }
            SpectacleWindow::setTitleForAll(SpectacleWindow::Timer);
        }
    };
    // Both the countdown and the hide delay dispatch through a single cancellable timer, which
    // retireCapture() stops, so a superseded or cancelled countdown never grabs.
    connect(&m_grabTimer, &QTimer::timeout, this, [this] {
        m_grabInFlight = true;
        m_imagePlatform->doGrab(ImagePlatform::ShutterMode::Immediate, m_lastGrabMode, m_lastIncludePointer, m_lastIncludeDecorations, m_lastIncludeShadow);
    });
    connect(delayAnimation, &QVariantAnimation::stateChanged, this, onStateChanged);
    connect(delayAnimation, &QVariantAnimation::valueChanged, this, onValueChanged);
    connect(delayAnimation, &QVariantAnimation::finished, this, [this, hideForGrab] {
        // A late tick may have been skipped, or a window shown again after the last one.
        hideForGrab();
        // The countdown hands over to the grab; windows it left minimized must not keep its title.
        SpectacleWindow::setTitleForAll(SpectacleWindow::Previous);
        updateWindowTitle();
        m_grabTimer.start(0);
    });

    m_imagePlatform = loadImagePlatform();
    m_videoPlatform = loadVideoPlatform();
    auto imagePlatform = m_imagePlatform.get();
    m_documents = std::make_unique<DocumentSessionModel>(this);
    m_historyStore = std::make_unique<HistoryStore>(QString(), this);
    // The core is a child of qApp, so without this the QML engine would be destroyed after the event
    // loop has ended. Its image-loading thread (started once history thumbnails load) cannot finish
    // then, and the process hangs on exit while still owning the D-Bus name.
    connect(qApp, &QCoreApplication::aboutToQuit, this, [this] {
        ExportManager::instance()->releaseTemporaryFiles();
        deleteWindows();
        // Windows are deleted later; their QML contexts must go before the engine does.
        QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
        m_engine.reset();
    });
    // Which overlay last had the keyboard, and with it any text being typed, outlives focus theft.
    connect(qApp, &QGuiApplication::focusWindowChanged, this, [this](QWindow *window) {
        if (auto captureWindow = qobject_cast<CaptureWindow *>(window)) {
            m_lastFocusedCapture = captureWindow;
        }
    });
    // A hook can fail long after its menu closed, so its errors are reported here.
    connect(ExportHookRunner::instance(), &ExportHookRunner::failed, this, [](const QString &message) {
        InlineMessageModel::instance()->push(InlineMessageModel::Error, message);
    });
    // History problems (a file that cannot be trashed, an unwritable index) are inline, never modal.
    connect(m_historyStore.get(), &HistoryStore::errorMessage, this, [this](const QString &message) {
        if (m_overlayExport) {
            m_overlayExport->indexError = message;
            qWarning().noquote() << message;
            return;
        }
        InlineMessageModel::instance()->push(InlineMessageModel::Error, message);
    });
    if (!m_historyStore->initializationError().isEmpty()) {
        QTimer::singleShot(0, this, [this] {
            InlineMessageModel::instance()->push(InlineMessageModel::Error, m_historyStore->initializationError());
        });
    }
    auto historyModel = m_historyStore->model();
    connect(historyModel, &HistoryModel::openInTabRequested, this, [this](const QString &id) {
        openHistoryRecord(id);
    });
    connect(historyModel, &HistoryModel::copyImageRequested, this, [this](const QString &id) {
        if (const auto record = m_historyStore->findById(id)) {
            // historyTarget() reports a file it cannot read; there is nothing to copy then.
            if (const auto target = historyTarget(*record); !target.image.isNull()) {
                ExportManager::instance()->exportImage(target, ExportManager::CopyImage | ExportManager::UserAction);
            }
        }
    });
    connect(historyModel, &HistoryModel::copyAndEjectRequested, this, &SpectacleCore::copyAndEjectHistory);
    connect(historyModel, &HistoryModel::copyPathRequested, this, [this](const QString &id) {
        const auto record = m_historyStore->findById(id);
        if (!record || !QFileInfo(record->url.toLocalFile()).isFile()) {
            InlineMessageModel::instance()->push(InlineMessageModel::Error, i18nc("@info", "The selected history image is unavailable."));
            return;
        }
        auto data = new QMimeData();
        data->setText(record->url.toLocalFile());
        KSystemClipboard::instance()->setMimeData(data, QClipboard::Clipboard);
    });
    connect(historyModel, &HistoryModel::showInFolderRequested, this, [this](const QString &id) {
        if (const auto record = m_historyStore->findById(id)) {
            KIO::highlightInFileManager({record->url});
        }
    });
    connect(historyModel, &HistoryModel::runHookRequested, this, [this](const QString &id, const QString &hookId) {
        const auto record = m_historyStore->findById(id);
        const auto hooks = ExportHookStore::enabledHooks();
        const auto hook = std::find_if(hooks.cbegin(), hooks.cend(), [&hookId](const ExportHook &hook) {
            return hook.id == hookId;
        });
        if (record && hook != hooks.cend()) {
            ExportHookRunner::instance()->run(*hook, record->url.toLocalFile());
        }
    });
    // A forgotten, trashed or externally deleted preview falls back to the active tab.
    connect(historyModel, &HistoryModel::countChanged, this, [this] {
        if (!m_previewHistoryId.isEmpty() && !m_historyStore->findById(m_previewHistoryId)) {
            m_previewHistoryId.clear();
        }
        Q_EMIT viewerSubjectChanged();
    });
    connect(this, &SpectacleCore::currentSessionChanged, this, &SpectacleCore::viewerSubjectChanged);
    connect(this, &SpectacleCore::historyVisibleChanged, this, &SpectacleCore::viewerSubjectChanged);
    connect(this, &SpectacleCore::viewerSubjectChanged, this, &SpectacleCore::updateHistoryPreview);
    connect(historyModel, &HistoryModel::dataChanged, this, [this](const QModelIndex &first, const QModelIndex &last) {
        if (const auto record = viewerHistoryRecord(); m_historyVisible && record) {
            const auto row = history()->rowOf(record->id);
            if (row >= first.row() && row <= last.row()) {
                Q_EMIT viewerSubjectChanged();
            }
        }
    });
    connect(historyModel, &HistoryModel::currentIndexChanged, this, [this] {
        if (!m_currentSession && m_previewHistoryId.isEmpty()) {
            Q_EMIT viewerSubjectChanged();
        }
    });

    // essential connections
    connect(SelectionEditor::instance(), &SelectionEditor::accepted, this, [this](const QRectF &rect, ExportManager::Actions actions) {
        // A text extraction belongs to this acceptance only.
        const auto ocrLanguage = std::exchange(m_pendingOcr, std::nullopt);
        if (m_overlayGeneration != m_captureGeneration) {
            // A replacement capture is already on its way; this overlay cannot stand in for it.
            return;
        }
        // Keep teardown out of the input handler, but never apply its rectangle to
        // another overlay or capture, or consume that capture's output destination. Everything that
        // identifies the capture is recorded here, while the emitting overlay's capture is current.
        const auto generation = m_captureGeneration;
        const auto overlay = m_overlayId;
        const QPointer<AnnotationDocument> pending = m_pendingDocument.get();
        const bool video = m_videoMode;
        // The overlay's Yes travels with this capture only; anything naming another
        // document is left for that document's own acceptance.
        QImage placementImage;
        if (!video && pending) {
            if (m_placeAfterAccept.document == pending) {
                placementImage = std::exchange(m_placeAfterAccept, {}).image;
            }
            if (m_fitPlacement.document == pending) {
                m_fitPlacement = {};
            }
        }
        QMetaObject::invokeMethod(this, [this, rect, actions, generation, overlay, pending, video, placementImage = std::move(placementImage), textExtraction = ocrLanguage.has_value()] {
            if (generation != m_captureGeneration || overlay != m_overlayId || video != m_videoMode
                || (!video && (!pending || pending != m_pendingDocument.get()))) {
                return;
            }
            m_returnToViewer = m_startMode == StartMode::Gui;
            if (m_videoMode) {
                const auto captureWindows = CaptureWindow::instances();
                SpectacleWindow::setVisibilityForCaptureWindows(QWindow::Hidden);
                for (auto captureWindow : captureWindows) {
                    // Destroy the QPlatformWindow so we can change the window behavior.
                    // The QPlatformWindow will be recreated when the window is shown again.
                    captureWindow->destroy();
                    captureWindow->setFlag(Qt::WindowTransparentForInput, true);
                    captureWindow->setFlag(Qt::WindowStaysOnTopHint, true);
                    if (auto window = LayerShellQt::Window::get(captureWindow)) {
                        using namespace LayerShellQt;
                        window->setCloseOnDismissed(true);
                        window->setLayer(Window::LayerOverlay);
                        auto anchors = Window::Anchors::fromInt(Window::AnchorTop | Window::AnchorBottom | Window::AnchorLeft | Window::AnchorRight);
                        window->setAnchors(anchors);
                        // -1 means this window should not make way for other surfaces such as panels.
                        window->setExclusiveZone(-1);
                        window->setKeyboardInteractivity(Window::KeyboardInteractivityNone);
                        window->setScreen(captureWindow->screenToFollow());
                    }
                }
                SpectacleWindow::setVisibilityForCaptureWindows(QWindow::FullScreen);
                // deleteWindows();
                // showViewerIfGuiMode(true);
                bool includePointer = m_cliOptions[CommandLineOptions::Pointer];
                includePointer |= m_startMode != StartMode::Background && Settings::videoIncludePointer();
                ExportManager::instance()->updateTimestamp();
                const auto &output = m_outputUrl.isLocalFile() ? videoOutputUrl() : QUrl();
                static const auto rectKey = u"rect"_s;
                setCurrentVideo({});
                m_videoPlatform->startRecording(output, VideoPlatform::Region, {{rectKey, rect}}, includePointer);
            } else {
                SpectacleWindow::setVisibilityForCaptureWindows(QWindow::Hidden);
                deleteCaptureWindows();
                // The selection is in global logical coordinates; the document starts at the source origin.
                m_pendingDocument->cropCanvas(ImageMetaData::documentRect(rect, m_pendingMetadata.origin));
                // A text extraction is run by startOcrExtraction() on the tab this opens.
                acceptCapture(std::move(m_pendingDocument), m_pendingMetadata, actions, placementImage, textExtraction);
            }
        }, Qt::QueuedConnection);
    }, Qt::DirectConnection);

    connect(imagePlatform, &ImagePlatform::newScreenshotTaken, this, [this](const QImage &image) {
        m_grabInFlight = false;
        InlineMessageModel::instance()->clear();
        auto document = std::make_unique<AnnotationDocument>();
        document->setCanvasBackground(QColor(Qt::black));
        if (!document->setBaseImage(image)) {
            // The same terminal handling as a failed grab, for every start mode.
            Q_EMIT m_imagePlatform->newScreenshotFailed(i18nc("@info", "The screenshot could not be opened in the editor."));
            return;
        }
        m_returnToViewer = true;
        acceptCapture(std::move(document), CaptureMetadata::fromImage(image), {});
        leaveVideoMode();
    });
    connect(imagePlatform, &ImagePlatform::newCroppableScreenshotTaken, this, [this](const QImage &image) {
        m_grabInFlight = false;
        // Sampled just before the overlay takes keyboard focus, after any capture delay. An overlay
        // this one replaces held focus itself, so the editor's focus before that overlay carries over.
        const bool replacedOverlayHadFocus = m_viewerHadFocus && x11FocusIsLost();
        const auto viewer = ViewerWindow::instance();
        m_viewerHadFocus = viewer && (QGuiApplication::focusWindow() == viewer || replacedOverlayHadFocus);
        SelectionEditor::instance()->setFrozenCaptureState(m_imagePlatform->frozenCaptureState());
        InlineMessageModel::instance()->clear();
        auto document = std::make_unique<AnnotationDocument>();
        document->setCanvasBackground(QColor(Qt::black));
        if (!document->setBaseImage(image)) {
            Q_EMIT m_imagePlatform->newScreenshotFailed(i18nc("@info", "The screenshot could not be opened in the editor."));
            return;
        }
        m_pendingDocument = std::move(document);
        m_pendingMetadata = CaptureMetadata::fromImage(image);
        // Only now that a document exists: leaving video mode without one would start another grab.
        setVideoMode(false);
        Q_EMIT currentSessionChanged();
        ExportManager::instance()->updateTimestamp();
        initCaptureWindows(CaptureWindow::Image);
        if (m_captureWindows.empty()) {
            Q_EMIT m_imagePlatform->newScreenshotFailed(i18nc("@info", "No screen matches the captured image."));
            return;
        }
        SpectacleWindow::setTitleForCaptureWindows(SpectacleWindow::Unsaved);
        SpectacleWindow::setVisibilityForCaptureWindows(QWindow::FullScreen);
        // SelectionEditor::reset has to be delayed until after all the DPRs are correct on Wayland.
        connect(m_captureWindows.front().get(),
                &CaptureWindow::allExposed, //
                SelectionEditor::instance(),
                &SelectionEditor::reset,
                Qt::SingleShotConnection);
    });

    // The behavior happens to be very similar right now, so we use a shared base function
    auto onScreenshotOrRecordingFailed = [this](const QString &message, QString uiMessage, void (SpectacleCore::*dBusFailedSignal)(const QString &)) {
        m_grabInFlight = false;
        m_recordingStarting = false;
        retireCapture();
        if (!message.isEmpty()) {
            uiMessage = uiMessage % u"\n"_s % message;
        }
        const auto &windows = qGuiApp->allWindows();
        const bool hasVisibleWindow = std::any_of(windows.cbegin(), windows.cend(), [](auto *window) {
            // Is visible and is a normal window or dialog (no tooltips or menus)
            const auto typeFlags = window->flags() & Qt::WindowType_Mask;
            return window->isVisible() && (typeFlags == Qt::Window || typeFlags == Qt::Dialog);
        });
        switch (m_startMode) {
        case StartMode::Background:
            m_viewerHadFocus = false;
            showErrorMessage(uiMessage);
            if (!hasVisibleWindow) {
                requestAllDone();
            }
            return;
        case StartMode::DBus: {
            m_viewerHadFocus = false;
            showErrorMessage(uiMessage);
            Q_EMIT(this->*dBusFailedSignal)(message);
            if (!hasVisibleWindow) {
                requestAllDone();
            }
            return;
        }
        case StartMode::Gui: {
            if (!ViewerWindow::instance()) {
                InlineMessageModel::instance()->clear();
                if (hasVisibleWindow) {
                    showErrorMessage(uiMessage);
                    return;
                } else {
                    initViewerWindow(ViewerWindow::Dialog);
                }
            }
            qWarning().noquote() << message;
            auto viewer = ViewerWindow::instance();
            SpectacleWindow::setTitleForAll(SpectacleWindow::Previous);
            viewer->unminimize();
            viewer->requestActivate();
            returnFocusToViewer();
            InlineMessageModel::instance()->push(InlineMessageModel::Error, uiMessage);
            return;
        }
        }
    };
    connect(imagePlatform, &ImagePlatform::newScreenshotFailed, this, [this, onScreenshotOrRecordingFailed](const QString message) {
        m_outputUrl.clear();
        // An overlay the failed replacement left on screen is the current capture again.
        m_overlayGeneration = m_captureGeneration;
        auto uiMessage = i18nc("@info", "An error occurred while taking a screenshot.");
        onScreenshotOrRecordingFailed(message, uiMessage, &SpectacleCore::dbusScreenshotFailed);
    });
    connect(imagePlatform, &ImagePlatform::newScreenshotCanceled, this, [this]() {
        m_grabInFlight = false;
        cancelScreenshot();
    });

    auto videoPlatform = m_videoPlatform.get();
    connect(videoPlatform, &VideoPlatform::recordingStateChanged, this, [this](VideoPlatform::RecordingState state) {
        m_recordingStarting = false;
        if (state == VideoPlatform::RecordingState::Recording) {
            static const auto recordingIcon = u":/icons/256-status-media-recording.webp"_s;
            static const auto recordingStartedIcon = u":/icons/256-status-media-recording-started.webp"_s;
            static const auto recordingPulseIcon = u":/icons/256-status-media-recording-pulse.webp"_s;
            s_systemTrayIcon = std::make_unique<KStatusNotifierItem>();
            s_systemTrayIcon->setStatus(KStatusNotifierItem::Active);
            s_systemTrayIcon->setCategory(KStatusNotifierItem::SystemServices);
            s_systemTrayIcon->setToolTipTitle(i18nc("@info:tooltip title for recording tray icon", //
                                                    "Spectacle is Recording"));
            s_systemTrayIcon->setStandardActionsEnabled(false);
            connect(s_systemTrayIcon.get(), &KStatusNotifierItem::activateRequested, this, [this] {
                // While rendering, the recording has already finished; there is nothing to stop.
                if (m_videoPlatform->recordingState() != VideoPlatform::RecordingState::Recording) {
                    return;
                }
                SpectacleCore::instance()->finishRecording();
            });
            const auto messageTitle = i18nc("recording notification title", "Spectacle is Recording");
            auto getSimpleDefaultShortcut = [] {
                const auto shortcuts = KGlobalAccel::self()->shortcut(ShortcutActions::self()->recordRegionAction());
                if (shortcuts.contains(QKeySequence{Qt::META | Qt::Key_R})) {
                    return QKeySequence{Qt::META | Qt::Key_R};
                }
                return QKeySequence{};
            };
            auto getShortcut = [](const auto &list) {
                auto it = std::find_if(list.cbegin(), list.cend(), [](const QKeySequence &shortcut) {
                    return !shortcut.isEmpty();
                });
                return it != list.cend() ? *it : QKeySequence{};
            };
            QKeySequence stopShortcut = getSimpleDefaultShortcut();
            if (stopShortcut.isEmpty()) {
                auto mode = m_videoPlatform->recordingMode();
                if (mode == VideoPlatform::Screen) {
                    stopShortcut = getShortcut(KGlobalAccel::self()->shortcut(ShortcutActions::self()->recordScreenAction()));
                } else if (mode == VideoPlatform::Window) {
                    stopShortcut = getShortcut(KGlobalAccel::self()->shortcut(ShortcutActions::self()->recordWindowAction()));
                } else if (mode == VideoPlatform::Region) {
                    stopShortcut = getShortcut(KGlobalAccel::self()->shortcut(ShortcutActions::self()->recordRegionAction()));
                }
            }
            const auto messageBody = stopShortcut.isEmpty()
                ? i18nc("recording notification message without shortcut", "To finish the recording, click the pulsing red System Tray icon.")
                : xi18nc("recording notification message with shortcut",
                         "To finish the recording, click the pulsing red System Tray icon or press <shortcut>%1</shortcut>.",
                         stopShortcut.toString(QKeySequence::NativeText));
            auto notification = new KNotification(u"notification"_s, KNotification::CloseOnTimeout | KNotification::DefaultEvent, this);
            notification->setTitle(messageTitle);
            notification->setText(messageBody);
            notification->setIconName(u"media-record"_s);
            // Whether the notification is transient and should not be kept in history.
            notification->setHint(u"transient"_s, true);
            // Can't set notification duration with KNotification directly.
            // Also see https://bugs.kde.org/show_bug.cgi?id=503838
            QTimer::singleShot(4000, notification, &KNotification::close);
            connect(m_videoPlatform.get(), &VideoPlatform::recordingStateChanged, notification, [notification](VideoPlatform::RecordingState state) {
                if (state != VideoPlatform::RecordingState::Recording) {
                    notification->close();
                }
            });
            notification->sendEvent();
            if (!QMovie::supportedFormats().contains("webp"_ba)) {
                const auto messageTitle = i18nc("missing webp support notification title", "WebP support is missing.");
                const auto messageBody = i18nc("missing webp support notification message",
                                               "Please install Qt Image Formats to get animated system tray icons for Spectacle, and then report this "
                                               "packaging issue to your distributor.");
                s_systemTrayIcon->showMessage(messageTitle, messageBody, u"dialog-warning"_s, 4000);
                s_systemTrayIcon->setIconByName(u"media-record"_s);
                return;
            }
            static const auto initPulseAnimation = [] {
                auto animation = new QMovie(recordingPulseIcon, {}, s_systemTrayIcon.get());
                animation->setCacheMode(QMovie::CacheAll);
                connect(animation, &QMovie::frameChanged, animation, [animation] {
                    s_systemTrayIcon->setIconByPixmap(animation->currentPixmap());
                });
                // We periodically switch to a static image instead of having a period in the
                // animation where nothing happens to be a bit more efficient.
                // NOTE: If QMovie::finished isn't working,
                // you probably edited the icon and forgot to set the loop count.
                connect(animation, &QMovie::finished, animation, [animation] {
                    animation->stop();
                    static const auto recordingPixmap = QPixmap{recordingIcon};
                    s_systemTrayIcon->setIconByPixmap(recordingPixmap);
                    const auto animationDuration = animation->nextFrameDelay() * animation->frameCount() / (animation->speed() / 100.0);
                    QTimer::singleShot(animationDuration / 2, animation, &QMovie::start);
                });
                animation->start();
            };
            auto startedAnimation = new QMovie(recordingStartedIcon, {}, s_systemTrayIcon.get());
            startedAnimation->setCacheMode(QMovie::CacheAll);
            connect(startedAnimation, &QMovie::frameChanged, startedAnimation, [startedAnimation] {
                s_systemTrayIcon->setIconByPixmap(startedAnimation->currentPixmap());
            });
            connect(startedAnimation, &QMovie::finished, startedAnimation, [startedAnimation] {
                startedAnimation->stop();
                startedAnimation->deleteLater();
                initPulseAnimation();
            });
            startedAnimation->start();
        } else if (state == VideoPlatform::RecordingState::Rendering && s_systemTrayIcon) {
            const auto messageTitle = i18nc("recording notification title", "Spectacle is Finishing the Recording");
            const auto messageBody = i18nc("recording notification message", "Please wait");
            s_systemTrayIcon->setToolTipTitle(i18nc("@info:tooltip title for rendering tray icon", //
                                                    "Spectacle is Finishing the Recording"));
            auto subtitle = i18nc("@info:tooltip subtitle for rendering tray icon", //
                                  "Time recorded: %1\n" //
                                  "Click to stop rendering early (this will lose data)",
                                  recordedTime());
            auto notification = new KNotification(u"notification"_s, KNotification::CloseOnTimeout | KNotification::DefaultEvent, this);
            notification->setTitle(messageTitle);
            notification->setText(messageBody);
            notification->setIconName(u"process-working-symbolic"_s);
            notification->setHint(u"transient"_s, true);
            connect(m_videoPlatform.get(), &VideoPlatform::recordingStateChanged, notification, [notification](VideoPlatform::RecordingState state) {
                if (state != VideoPlatform::RecordingState::Rendering) {
                    notification->close();
                }
            });
            notification->sendEvent();
            s_systemTrayIcon->setToolTipSubTitle(subtitle);
        } else {
            s_systemTrayIcon.reset();
            m_captureWindows.clear();
        }
    });
    connect(videoPlatform, &VideoPlatform::recordedTimeChanged, this, [this, videoPlatform] {
        Q_EMIT recordedTimeChanged();
        if (!s_systemTrayIcon || videoPlatform->recordingState() != VideoPlatform::RecordingState::Recording) {
            return;
        }
        auto subtitle = i18nc("@info:tooltip subtitle for recording tray icon", //
                              "Time recorded: %1\n" //
                              "Click to finish recording",
                              recordedTime());
        s_systemTrayIcon->setToolTipSubTitle(subtitle);
    });
    connect(videoPlatform, &VideoPlatform::recordingSaved, this, [this](const QUrl &fileUrl) {
        // Always try to save. Needed to move recordings out of temp dir.
        ExportManager::instance()->exportVideo(autoExportActions() | ExportManager::Save, fileUrl, videoOutputUrl());
    });
    connect(videoPlatform, &VideoPlatform::recordingCanceled, this, [this] {
        m_recordingStarting = false;
        leaveVideoMode();
        if (m_startMode != StartMode::Gui || !m_returnToViewer || isGuiNull()) {
            requestAllDone();
            return;
        }
        SpectacleWindow::setTitleForAll(SpectacleWindow::Previous);
        const auto windows = SpectacleWindow::instances();
        if (windows.empty()) {
            initViewerWindow(ViewerWindow::Viewer);
            return;
        }
        for (auto w : windows) {
            w->setVisible(true);
        }
    });
    connect(videoPlatform, &VideoPlatform::recordingFailed, this, [this, onScreenshotOrRecordingFailed](const QString &message) {
        leaveVideoMode();
        auto uiMessage = i18nc("@info", "An error occurred while attempting to record the screen.");
        onScreenshotOrRecordingFailed(message, uiMessage, &SpectacleCore::dbusRecordingFailed);
    });
    connect(videoPlatform, &VideoPlatform::regionRequested, this, [this] {
        initCaptureWindows(CaptureWindow::Video);
        // Video capture initialization deletes every window, so only capture windows exist here.
        SpectacleWindow::setTitleForAll(SpectacleWindow::Unsaved);
        SpectacleWindow::setVisibilityForCaptureWindows(QWindow::FullScreen);
        // SelectionEditor::reset has to be delayed until after all the DPRs are correct on Wayland.
        connect(m_captureWindows.front().get(),
                &CaptureWindow::allExposed, //
                SelectionEditor::instance(),
                &SelectionEditor::reset,
                Qt::SingleShotConnection);
    });

    // set up the export manager
    auto exportManager = ExportManager::instance();
    auto onImageExported = [this](const ExportManager::Actions &actions, const QUrl &url) {
        const auto [sessionId, revision] = std::exchange(m_lastExported, {});
        if (m_overlayExport && (!isGuiNull() || m_documents->rowCount() > 0)) {
            // Copy or Save straight from the overlay leaves the open window and tabs exactly as they
            // were, visible or not; open tabs keep the process alive (see acceptCapture).
            if (actions & ExportManager::AnySave) {
                doNotify(ScreenCapture::Screenshot, actions, url);
            }
            return;
        }
        if (actions & ExportManager::UserAction && Settings::quitAfterSaveCopyExport() && !m_overlayExport) {
            quitAfterExport(sessionId, revision);
        }

        if (isGuiNull()) {
            if (m_cliOptions[CommandLineOptions::NoNotify]) {
                // if we notify, we Q_EMIT allDone only if the user either dismissed the notification or pressed
                // the "Open" button, otherwise the app closes before it can react to it.
                if (actions & ExportManager::CopyImage) {
                    // Allow some time for clipboard content to transfer if '--nonotify' is used, see Bug #411263
                    // TODO: Find better solution
                    QTimer::singleShot(250, this, &SpectacleCore::requestAllDone);
                } else {
                    requestAllDone();
                }
            } else {
                doNotify(ScreenCapture::Screenshot, actions, url);
            }
            return;
        }

        auto viewerWindow = ViewerWindow::instance();
        if (!viewerWindow) {
            return;
        }

        if (actions & ExportManager::AnySave) {
            // The title shows the active tab, which is not necessarily the one just saved.
            updateWindowTitle();
            if (actions & ExportManager::CopyImage) {
                auto text =
                    xi18nc("@info", "The screenshot was copied to the clipboard and saved as <link url=\"%1\">%2</link>", url.toString(), url.fileName());
                InlineMessageModel::instance()->push(InlineMessageModel::Saved, text, url);
            } else if (actions & ExportManager::CopyPath) {
                auto text = xi18nc("@info",
                                   "The screenshot has been saved as <link url=\"%1\">%2</link> and its location has been copied to clipboard",
                                   url.toString(),
                                   url.fileName());
                InlineMessageModel::instance()->push(InlineMessageModel::Saved, text, url);
            } else {
                auto text = xi18nc("@info", "The screenshot was saved as <link url=\"%1\">%2</link>", url.toString(), url.fileName());
                InlineMessageModel::instance()->push(InlineMessageModel::Saved, text, url);
            }
        } else if (actions & ExportManager::CopyImage) {
            auto text = i18nc("@info", "The screenshot has been copied to the clipboard.");
            InlineMessageModel::instance()->push(InlineMessageModel::Copied, text);
        }
    };
    connect(exportManager, &ExportManager::imageExported, this, onImageExported);
    auto onVideoExported = [this](const ExportManager::Actions &actions, const QUrl &url) {
        setCurrentVideo(url);

        if (actions & ExportManager::UserAction && Settings::quitAfterSaveCopyExport()) {
            // A recording is no tab: every unsaved tab keeps the application open.
            quitAfterExport(0, 0);
        } else if (!ViewerWindow::instance()) {
            showViewerIfGuiMode();
        }

        if (isGuiNull()) {
            if (m_cliOptions[CommandLineOptions::NoNotify]) {
                requestAllDone();
            } else {
                doNotify(ScreenCapture::Recording, actions, url);
            }
            return;
        }

        auto viewerWindow = ViewerWindow::instance();
        if (!viewerWindow) {
            return;
        }

        if (actions & ExportManager::AnySave) {
            SpectacleWindow::setTitleForAll(SpectacleWindow::Saved, url.fileName());
            if (actions & ExportManager::CopyPath) {
                auto text = xi18nc("@info",
                                   "The video has been saved as <link url=\"%1\">%2</link> and its location has been copied to clipboard",
                                   url.toString(),
                                   url.fileName());
                InlineMessageModel::instance()->push(InlineMessageModel::Saved, text, url);
            } else {
                auto text = xi18nc("@info", "The video was saved as <link url=\"%1\">%2</link>", url.toString(), url.fileName());
                InlineMessageModel::instance()->push(InlineMessageModel::Saved, text, url);
            }
        } else if (actions & ExportManager::CopyPath) {
            auto text = i18nc("@info", "The video location has been copied to the clipboard.");
            InlineMessageModel::instance()->push(InlineMessageModel::Copied, text);
        }
    };
    connect(exportManager, &ExportManager::videoExported, this, onVideoExported);

    auto onQRCodeScanned = [this](const QVariant &result, quint64 sessionId, quint64 revision) {
        auto viewerWindow = ViewerWindow::instance();
        // A code belongs to the capture it was read from, and only while that capture is on screen.
        if (!viewerWindow || !m_currentSession || m_currentSession->sessionId() != sessionId || m_currentSession->revision() != revision
            || viewerSubjectIsHistory() || m_videoMode || !m_captureWindows.empty()) {
            return;
        }
        // Thanks to: https://stackoverflow.com/questions/1500260/detect-urls-in-text-with-javascript
        using QRE = QRegularExpression;
        static const QRE urlRegex(u"(\\b(https?|ftp|file)://[-A-Z0-9+&@#/%?=~_|!:,.;]*[-A-Z0-9+&@#/%=~_|])"_s, QRE::CaseInsensitiveOption);
        static const auto linkifier = u"<a href=\"\\1\">\\1</a>"_s;
        auto text = [](const QVariant &result) -> QString {
            if (result.typeId() == QMetaType::QString) {
                // Not using xi18nc because it doesn't work with the link replacement logic.
                // Also see https://invent.kde.org/graphics/spectacle/-/merge_requests/432#note_1111125
                auto text = i18nc("@info", //
                                  "Code found: %1",
                                  result.toString().toHtmlEscaped().replace(urlRegex, linkifier));
                return u"<html>" % text % u"</html>";
            }
            return i18nc("@info", "Found QR code with binary content.");
        }(result);
        InlineMessageModel::instance()->push(InlineMessageModel::Scanned, text, result);
    };
    connect(exportManager, &ExportManager::qrCodeScanned, this, onQRCodeScanned);

    auto onOcrTextRecognized = [this](const QString &text, const QStringList &languageCodes, bool success) {
        if (!m_ocrSubject) {
            return;
        }
        const auto [sessionId, revision] = *std::exchange(m_ocrSubject, std::nullopt);
        const bool quitAfterOcr = std::exchange(m_quitAfterOcr, false);
        if (sessionId && !m_documents->sessionById(sessionId)) {
            // The tab was closed while its text was being read.
            return;
        }
        if (!success) {
            InlineMessageModel::instance()->push(InlineMessageModel::Error, i18nc("@info", "Text extraction failed"));
            return;
        }

        if (text.isEmpty()) {
            InlineMessageModel::instance()->push(InlineMessageModel::Copied, i18nc("@info", "No text found in the image"));
            return;
        }

        QApplication::clipboard()->setText(text);
        InlineMessageModel::instance()->push(InlineMessageModel::Copied, i18nc("@info", "Text extraction completed"));

        // ensure program stays alive until the notification finishes.
        if (!m_eventLoopLocker) {
            m_eventLoopLocker = std::make_unique<QEventLoopLocker>();
        }

        auto notification = new KNotification(u"ocrTextExtracted"_s, KNotification::CloseOnTimeout, nullptr);
        notification->setTitle(i18nc("@info:notification title", "Text Extracted"));

        notifications.append(notification);

        auto ocrManager = OcrManager::instance();
        auto languageNames = ocrManager->availableLanguagesWithNames();

        QStringList displayLanguages;
        for (const QString &code : languageCodes) {
            QString displayName = languageNames.value(code, code);
            if (!displayLanguages.contains(displayName)) {
                displayLanguages.append(displayName);
            }
        }

        QString languagesText;
        if (displayLanguages.size() == 1) {
            languagesText = displayLanguages.first();
        } else if (displayLanguages.size() == 2) {
            languagesText =
                i18nc("@info The variables are language names, e.g. 'English and German'", "%1 and %2", displayLanguages.at(0), displayLanguages.at(1));
        } else {
            languagesText = displayLanguages.join(u", "_s);
        }

        auto notificationText = xi18nc("@info", "Text copied to clipboard.<nl/>Languages used: %1", languagesText);
        notification->setText(notificationText);
        notification->setIconName(u"document-scan"_s);

        if (!text.isEmpty()) {
            auto openEditorAction = notification->addAction(i18nc("@action:button", "Open in Text Editor"));
            connect(openEditorAction, &KNotificationAction::activated, this, [text, notification]() {
                // Create temporary file with extracted text
                auto exportManager = ExportManager::instance();
                exportManager->updateTimestamp();
                auto timestamp = exportManager->timestamp();

                QString filename = QStringLiteral("spectacle_ocr_%1.txt").arg(timestamp.toString(QStringLiteral("yyyyMMdd_HHmmss")));
                QString templatePath = QDir::tempPath() + QStringLiteral("/") + filename;

                QTemporaryFile tempFile;
                tempFile.setFileTemplate(templatePath);
                tempFile.setAutoRemove(false);

                if (tempFile.open()) {
                    QTextStream stream(&tempFile);
                    stream << text;
                    tempFile.close();

                    auto job = new KIO::OpenUrlJob(QUrl::fromLocalFile(tempFile.fileName()));
                    job->setStartupId(notification->xdgActivationToken().toUtf8());
                    job->start();
                }

                notification->close();
            });
        }

        auto onExpired = [this, notification] {
            notifications.removeOne(static_cast<KNotification *>(notification));

            if (notifications.empty() && m_eventLoopLocker) {
                QTimer::singleShot(250, this, [this] {
                    m_eventLoopLocker.reset();
                });
            }
        };
        connect(notification, &QObject::destroyed, this, onExpired);
        // We keep the application running for a while to ensure the notification action remains available in the history.
        // See: https://bugs.kde.org/show_bug.cgi?id=514434
        QTimer::singleShot(180000, notification, onExpired);

        notification->sendEvent();

        if (quitAfterOcr) {
            quitAfterExport(sessionId, revision);
        }
    };

    // Connect to OCR manager
    connect(OcrManager::instance(), &OcrManager::textRecognized, this, onOcrTextRecognized);
    connect(OcrManager::instance(), &OcrManager::statusChanged, this, [this](OcrManager::OcrStatus) {
        Q_EMIT ocrStatusChanged();
    });

    connect(exportManager, &ExportManager::errorMessage, this, [this](const QString &message) {
        if (m_overlayExport) {
            m_overlayExport->error = message;
        } else {
            showErrorMessage(message);
        }
    });
    connect(exportManager,
            &ExportManager::imageTargetExported,
            this,
            [this](ExportManager::Actions actions, const QUrl &url, quint64 sessionId, quint64 revision) {
                m_lastExported = {sessionId, revision};
                if (!(actions & ExportManager::AnySave) || !url.isValid()) {
                    return;
                }
                if (!sessionId) {
                    // A capture saved from the overlay has no tab; it still belongs in the library index.
                    if (m_overlayExport && url.isLocalFile()) {
                        m_historyStore->addFile(HistoryRecord::Origin::Capture, canonicalSaveUrl(url), {}, ExportManager::instance()->timestamp());
                    }
                    return;
                }
                // sessionById() logs a tab that closed meanwhile; its result is dropped.
                auto session = m_documents->sessionById(sessionId);
                if (!session) {
                    return;
                }
                session->setSaveUrl(canonicalSaveUrl(url));
                updateSessionHistoryAfterSave(session, canonicalSaveUrl(url));
                // Edits made while the file was written keep the tab unsaved.
                session->markClean(revision);
            });
    connect(exportManager, &ExportManager::imageTargetExportFailed, this, [this](quint64 sessionId, quint64) {
        if (!sessionId && m_overlayExport) {
            m_overlayExport->failed = true;
        }
    });

    // set up shortcuts
    KGlobalAccel::self()->setGlobalShortcut(ShortcutActions::self()->openAction(),
                                            QList<QKeySequence>{
                                                Qt::Key_Print,
                                                // Default screenshot shortcut on Windows.
                                                // Also for keyboards without a print screen key.
                                                Qt::META | Qt::SHIFT | Qt::Key_S,
                                            });
    KGlobalAccel::self()->setGlobalShortcut(ShortcutActions::self()->fullScreenAction(), Qt::SHIFT | Qt::Key_Print);
    KGlobalAccel::self()->setGlobalShortcut(ShortcutActions::self()->activeWindowAction(), Qt::META | Qt::Key_Print);
    KGlobalAccel::self()->setGlobalShortcut(ShortcutActions::self()->windowUnderCursorAction(), Qt::META | Qt::CTRL | Qt::Key_Print);
    KGlobalAccel::self()->setGlobalShortcut(ShortcutActions::self()->regionAction(), Qt::META | Qt::SHIFT | Qt::Key_Print);
    KGlobalAccel::self()->setGlobalShortcut(ShortcutActions::self()->currentScreenAction(), QList<QKeySequence>());
    KGlobalAccel::self()->setGlobalShortcut(ShortcutActions::self()->openWithoutScreenshotAction(), QList<QKeySequence>());
    KGlobalAccel::self()->setGlobalShortcut(ShortcutActions::self()->recordScreenAction(), Qt::META | Qt::ALT | Qt::Key_R);
    KGlobalAccel::self()->setGlobalShortcut(ShortcutActions::self()->recordWindowAction(), Qt::META | Qt::CTRL | Qt::Key_R);
    KGlobalAccel::self()->setGlobalShortcut(ShortcutActions::self()->recordRegionAction(),
                                            QList<QKeySequence>{
                                                // Similar to region screenshot
                                                Qt::META | Qt::SHIFT | Qt::Key_R,
                                                // Also use Meta+R for now
                                                Qt::META | Qt::Key_R,
                                            });

    connect(qApp, &QApplication::screenRemoved, this, [this](QScreen *screen) {
        // It's dangerous to erase from within a for loop, so we use std::find_if
        auto hasScreen = [screen](const CaptureWindow::UniquePointer &window) {
            return window->screenToFollow() == screen;
        };
        auto it = std::find_if(m_captureWindows.begin(), m_captureWindows.end(), hasScreen);
        if (it != m_captureWindows.end()) {
            // Only individual monitor removal needs a successor, never whole-capture teardown.
            if ((*it)->isInteractive() && m_captureWindows.size() > 1) {
                auto &survivor = it == m_captureWindows.begin() ? m_captureWindows.back() : m_captureWindows.front();
                // A question on the departing screen must not prevent the survivor taking focus.
                (*it)->holdInteraction(false);
                survivor->claimInteraction();
            }
            m_captureWindows.erase(it);
        }
    });
}

bool SpectacleCore::ocrAvailable() const
{
    return OcrManager::instance()->isAvailable();
}

OcrManager::OcrStatus SpectacleCore::ocrStatus() const
{
    return OcrManager::instance()->status();
}

QVariantMap SpectacleCore::ocrAvailableLanguages() const
{
    auto ocrManager = OcrManager::instance();
    if (!ocrManager->isAvailable()) {
        return QVariantMap();
    }

    auto languageMap = ocrManager->availableLanguagesWithNames();
    QVariantMap result;
    for (auto it = languageMap.constBegin(); it != languageMap.constEnd(); ++it) {
        result[it.key()] = it.value();
    }
    return result;
}

bool SpectacleCore::startOcrExtraction(const QString &languageCode)
{
    if (m_videoMode) {
        return false;
    }
    // One run at a time; checked before an overlay selection is accepted for it.
    if (m_ocrSubject || OcrManager::instance()->status() == OcrManager::OcrStatus::Processing) {
        InlineMessageModel::instance()->push(InlineMessageModel::Error, i18nc("@info", "Text extraction is already running."));
        return false;
    }

    if (!CaptureWindow::instances().isEmpty()) {
        // The extraction travels with this acceptance only; the accepted handler takes it, and
        // a refused selection leaves nothing behind for the next capture.
        m_pendingOcr = languageCode;
        const auto target = acceptOverlayForExport(ExportManager::UserAction);
        m_pendingOcr.reset();
        if (!target) {
            InlineMessageModel::instance()->push(InlineMessageModel::Error, i18nc("@info", "Please select a region before extracting text"));
            return false;
        }
        return performOcrExtraction(languageCode, *target);
    }

    // OCR reads the same image Copy would: the previewed history file in viewer mode.
    return performOcrExtraction(languageCode, exportTarget());
}

bool SpectacleCore::performOcrExtraction(const QString &languageCode, const ExportManager::ExportTarget &target)
{
    auto ocrManager = OcrManager::instance();
    auto inlineMessages = InlineMessageModel::instance();

    const QString refusal = !ocrManager->isAvailable() ? i18nc("@info", "OCR is not available.")
        : target.image.isNull()                        ? i18nc("@info", "No screenshot available.")
                                                       : QString();
    if (!refusal.isEmpty()) {
        // No result will come, so nothing may quit because of this request later.
        m_quitAfterOcr = false;
        inlineMessages->push(InlineMessageModel::Error, refusal);
        return false;
    }

    inlineMessages->push(InlineMessageModel::Copied, i18nc("@info", "Extracting text from image..."));

    m_ocrSubject = std::pair(target.sessionId, target.revision);
    if (languageCode.isEmpty()) {
        ocrManager->recognizeText(target.image);
    } else {
        ocrManager->recognizeTextWithLanguage(target.image, languageCode);
    }

    return true;
}

SpectacleCore::~SpectacleCore() noexcept
{
    s_self = nullptr;
}

SpectacleCore *SpectacleCore::instance()
{
    if (!s_self) {
        s_self = new SpectacleCore(qApp);
    }

    return s_self;
}

ImagePlatform *SpectacleCore::imagePlatform() const
{
    return m_imagePlatform.get();
}

VideoPlatform *SpectacleCore::videoPlatform() const
{
    return m_videoPlatform.get();
}

AnnotationDocument *SpectacleCore::annotationDocument() const
{
    if (m_pendingDocument) {
        return m_pendingDocument.get();
    }
    return m_currentSession ? m_currentSession->document() : nullptr;
}

DocumentSessionModel *SpectacleCore::documents() const
{
    return m_documents.get();
}

DocumentSession *SpectacleCore::currentSession() const
{
    return m_currentSession;
}

int SpectacleCore::currentSessionIndex() const
{
    return m_documents->indexOf(m_currentSession);
}

void SpectacleCore::setCurrentSessionIndex(int index)
{
    // Switching tabs keeps the mode: a tab viewed in viewer mode stays read-only.
    setCurrentSession(m_documents->at(index));
}

HistoryModel *SpectacleCore::history() const
{
    return m_historyStore->model();
}

bool SpectacleCore::historyVisible() const
{
    return m_historyVisible;
}

void SpectacleCore::setHistoryVisible(bool visible)
{
    if (visible) {
        history()->refresh();
    }
    if (m_historyVisible == visible) {
        return;
    }
    m_historyVisible = visible;
    Q_EMIT historyVisibleChanged();
}

const HistoryRecord *SpectacleCore::viewerHistoryRecord() const
{
    if (!m_previewHistoryId.isEmpty()) {
        return m_historyStore->findById(m_previewHistoryId);
    }
    // With no tab open, the viewer shows the highlighted thumbnail.
    return m_currentSession ? nullptr : history()->recordAt(history()->currentIndex());
}

QUrl SpectacleCore::viewerSubjectUrl() const
{
    if (const auto record = viewerHistoryRecord()) {
        return record->url;
    }
    if (!m_currentSession) {
        return {};
    }
    return m_currentSession->ownedUrl();
}

bool SpectacleCore::viewerSubjectIsHistory() const
{
    return viewerHistoryRecord() != nullptr;
}

bool SpectacleCore::viewerSubjectAvailable() const
{
    if (viewerHistoryRecord()) {
        return !m_historyPreview.isNull();
    }
    return m_currentSession != nullptr;
}

QUrl SpectacleCore::historyPreviewSource() const
{
    return m_historyPreview.isNull() ? QUrl() : QUrl(u"image://historypreview/"_s + QString::number(m_historyPreviewRevision));
}

void SpectacleCore::updateHistoryPreview()
{
    const auto record = m_historyVisible ? viewerHistoryRecord() : nullptr;
    history()->watchPreview(record ? record->id : QString());
    const auto url = record && record->isAvailable() ? record->url : QUrl();
    const int revision = record ? history()->index(history()->rowOf(record->id)).data(HistoryModel::RevisionRole).toInt() : -1;
    if (url == m_historyPreviewUrl && revision == m_historyFileRevision) {
        return;
    }
    m_historyPreviewUrl = url;
    m_historyFileRevision = revision;
    m_historyPreview = {};
    const auto generation = ++m_historyPreviewRevision;
    m_historyPreviewLoading = url.isLocalFile();
    if (m_historyPreviewLoading) {
        QtConcurrent::run([url] {
            return loadLocalImage(url, nullptr);
        }).then(this, [this, generation](QImage image) {
            if (generation == m_historyPreviewRevision) {
                m_historyPreview = std::move(image);
                m_historyPreviewLoading = false;
                Q_EMIT viewerSubjectChanged();
            }
        });
    }
}

void SpectacleCore::previewHistory(int row)
{
    const auto record = history()->recordAt(row);
    if (!record) {
        return;
    }
    history()->setCurrentIndex(row);
    // A file that is already open is previewed as its tab, with any unsaved edits.
    if (auto session = m_documents->findByOwnedUrl(record->url)) {
        setCurrentSession(session);
        m_previewHistoryId.clear();
    } else {
        m_previewHistoryId = record->id;
    }
    Q_EMIT viewerSubjectChanged();
}

void SpectacleCore::previewActiveTab()
{
    m_previewHistoryId.clear();
    Q_EMIT viewerSubjectChanged();
}

void SpectacleCore::stepViewerSubject(int delta)
{
    const int count = history()->rowCount();
    if (count == 0 || delta == 0) {
        return;
    }
    int anchor = -1;
    if (const auto record = viewerHistoryRecord()) {
        anchor = history()->rowOf(record->id);
    } else if (m_currentSession) {
        if (const auto record = m_historyStore->findByUrl(m_currentSession->saveUrl())) {
            anchor = history()->rowOf(record->id);
        }
    }
    previewHistory(anchor < 0 ? (delta > 0 ? 0 : count - 1) : std::clamp(anchor + delta, 0, count - 1));
}

ExportManager::ExportTarget SpectacleCore::historyTarget(const HistoryRecord &record)
{
    QString error;
    if (!record.isAvailable()) {
        InlineMessageModel::instance()->push(InlineMessageModel::Error, i18nc("@info", "The selected history image is unavailable."));
        return {};
    }
    const bool preview = m_historyVisible && m_historyPreviewUrl == record.url;
    if (preview && m_historyPreview.isNull()) {
        return {};
    }
    const auto image = preview ? m_historyPreview : loadLocalImage(record.url, &error);
    if (image.isNull()) {
        InlineMessageModel::instance()->push(InlineMessageModel::Error, error);
        return {};
    }
    ExportManager::ExportTarget target;
    target.image = image;
    target.timestamp = record.timestamp;
    target.destinationAllowed = [core = QPointer(this), source = canonicalSaveUrl(record.url)](const QUrl &url) {
        if (canonicalSaveUrl(url) == source) {
            InlineMessageModel::instance()->push(InlineMessageModel::Error, i18nc("@info", "Choose a different file to keep the history image unchanged."));
            return false;
        }
        return core && core->saveDestinationAllowed(url, nullptr);
    };
    target.saveUrl = record.url;
    return target;
}

static bool needsClosePrompt(const DocumentSession *session)
{
    // An image being placed is also an active transform, not yet an undo entry.
    return session->dirty() || session->document()->transformActive();
}

void SpectacleCore::copyAndEject()
{
    const HistoryRecord *record = m_historyVisible ? viewerHistoryRecord() : nullptr;
    if (!record && m_currentSession) {
        record = m_historyStore->findById(m_currentSession->historyId());
    }
    // The key acts on whatever is in front, which may be a file opened from anywhere. Only a
    // capture is trashed this way; the history menu ejects any entry it lists, like Move to Trash.
    if (!record || record->origin != HistoryRecord::Origin::Capture) {
        InlineMessageModel::instance()->push(InlineMessageModel::Error, i18nc("@info", "Only a saved capture can be copied and ejected."));
        return;
    }
    copyAndEjectHistory(QString(record->id));
}

void SpectacleCore::copyAndEjectHistory(const QString &id)
{
    Q_EMIT pendingEditsFlushRequested();
    QList<quint64> openTabs;
    for (int index = 0; index < m_documents->rowCount(); ++index) {
        const auto session = m_documents->at(index);
        if (session->historyId() != id) {
            continue;
        }
        // The clipboard would get the saved file, and the edits would lose their file.
        if (needsClosePrompt(session)) {
            InlineMessageModel::instance()->push(
                InlineMessageModel::Error,
                i18nc("@info %1 is a document title", "%1 has unsaved changes. Save or close it before Copy & Eject.", session->title()));
            return;
        }
        openTabs.append(session->sessionId());
    }
    const auto record = m_historyStore->findById(id);
    if (!record) {
        return;
    }
    // historyTarget() reports a file it cannot read; nothing is trashed without a copy.
    const auto target = historyTarget(*record);
    if (target.image.isNull()) {
        return;
    }
    ExportManager::instance()->exportImage(target, ExportManager::CopyImage | ExportManager::UserAction);
    // The store reports a file it could not trash and keeps the entry.
    if (!m_historyStore->moveToTrash(id)) {
        return;
    }
    for (const auto sessionId : std::as_const(openTabs)) {
        if (const auto session = m_documents->sessionById(sessionId)) {
            removeSession(session);
        }
    }
}

static bool commitTransformForSave(DocumentSession *session)
{
    if (!session->commitTransformForSave()) {
        InlineMessageModel::instance()->push(InlineMessageModel::Error, i18nc("@info", "The transform could not be applied. The document was not saved."));
        return false;
    }
    return true;
}

ExportManager::ExportTarget SpectacleCore::sessionTarget(DocumentSession *session, bool forClose)
{
    if (!session) {
        return {};
    }
    const quint64 sessionId = session->sessionId();
    ExportManager::ExportTarget target;
    target.image = session->renderImage();
    target.timestamp = session->timestamp();
    target.sessionId = sessionId;
    target.revision = session->revision();
    target.destinationAllowed = [core = QPointer(this), sessionId, forClose, revision = target.revision](const QUrl &url) {
        if (!core) {
            return false;
        }
        auto session = core->m_documents->sessionById(sessionId);
        if (session && session->document()->transformActive()) {
            // A newer preview can start while Save As is waiting for a destination.
            InlineMessageModel::instance()->push(InlineMessageModel::Error, i18nc("@info", "Finish or cancel the transform before saving this document."));
            return false;
        }
        if (forClose && session && session->revision() != revision) {
            InlineMessageModel::instance()->push(InlineMessageModel::Error,
                                                 i18nc("@info", "Nothing was closed because a document changed while it was being saved."));
            return false;
        }
        return session && core->saveDestinationAllowed(url, session);
    };
    target.saveUrl = session->saveUrl();
    target.suggestedSaveUrl = session->suggestedSaveUrl();
    target.dirty = needsClosePrompt(session);
    // Ordinary Save As follows edits until the dialog finishes. A close decision authorizes
    // only this snapshot, checked again above before any file can be overwritten.
    if (!forClose) {
        target.refresh = [core = QPointer(this), sessionId] {
            auto session = core ? core->m_documents->sessionById(sessionId) : nullptr;
            return session ? core->sessionTarget(session) : ExportManager::ExportTarget{};
        };
    }
    return target;
}

ExportManager::ExportTarget SpectacleCore::exportTarget(ExportManager::Actions actions)
{
    if (m_historyVisible) {
        if (const auto record = viewerHistoryRecord()) {
            return historyTarget(*record);
        }
    }
    Q_EMIT pendingEditsFlushRequested();
    if (actions.testAnyFlags(ExportManager::AnySave) && m_currentSession && !commitTransformForSave(m_currentSession)) {
        return {};
    }
    auto target = sessionTarget(m_currentSession);
    if (actions.testFlag(ExportManager::Save) && m_currentSession) {
        target.saveUrl = m_currentSession->saveDestination();
    }
    return target;
}

bool SpectacleCore::hasExportSubject() const
{
    return m_pendingDocument || (m_historyVisible ? viewerSubjectAvailable() : m_currentSession != nullptr);
}

std::optional<ExportManager::ExportTarget> SpectacleCore::acceptOverlayForExport(ExportManager::Actions actions)
{
    if (!SelectionEditor::instance()->acceptSelection(actions)) {
        return std::nullopt;
    }
    // The acceptance is queued so the overlay can finish handling its event; it is run now, and
    // the export acts on exactly the tab it created, or on nothing if it created none.
    m_acceptedSessionId = 0;
    QCoreApplication::sendPostedEvents(this, QEvent::MetaCall);
    const quint64 sessionId = std::exchange(m_acceptedSessionId, 0);
    auto session = sessionId ? m_documents->sessionById(sessionId) : nullptr;
    if (!session) {
        return std::nullopt;
    }
    return sessionTarget(session);
}

QUrl SpectacleCore::canonicalLocalUrl(const QUrl &url)
{
    if (!url.isLocalFile()) {
        return {};
    }
    const QString path = QFileInfo(url.toLocalFile()).canonicalFilePath();
    return path.isEmpty() ? QUrl() : QUrl::fromLocalFile(path);
}
QUrl SpectacleCore::canonicalSaveUrl(const QUrl &url)
{
    if (!url.isLocalFile()) {
        return url.adjusted(QUrl::NormalizePathSegments);
    }

    const QFileInfo file(url.toLocalFile());
    const QString canonicalPath = file.canonicalFilePath();
    if (!canonicalPath.isEmpty()) {
        return QUrl::fromLocalFile(canonicalPath);
    }

    const QString canonicalParent = QFileInfo(file.absolutePath()).canonicalFilePath();
    if (canonicalParent.isEmpty()) {
        return QUrl::fromLocalFile(file.absoluteFilePath());
    }
    return QUrl::fromLocalFile(QDir(canonicalParent).filePath(file.fileName()));
}

bool SpectacleCore::saveDestinationAllowed(const QUrl &url, const DocumentSession *session)
{
    const QUrl destination = canonicalSaveUrl(url);
    for (int index = 0; index < m_documents->rowCount(); ++index) {
        auto other = m_documents->at(index);
        if (other == session) {
            continue;
        }
        const auto owned = other->ownedUrl();
        if (!owned.isEmpty() && canonicalSaveUrl(owned) == destination) {
            InlineMessageModel::instance()->push(InlineMessageModel::Error, i18nc("@info", "That file is already open in another tab."));
            return false;
        }
    }
    return true;
}

QImage SpectacleCore::loadLocalImage(const QUrl &url, QString *error)
{
    const QUrl canonicalUrl = canonicalLocalUrl(url);
    if (canonicalUrl.isEmpty()) {
        if (error) {
            *error = i18nc("@info", "The selected image does not exist or is not a readable local file.");
        }
        return {};
    }

    QFile file(canonicalUrl.toLocalFile());
    if (!file.open(QIODevice::ReadOnly)) {
        if (error) {
            *error = file.errorString();
        }
        return {};
    }
    QImageReader reader(&file);
    reader.setAutoTransform(true);
    QImage image = reader.read();
    if (image.isNull() && error) {
        *error = i18nc("@info", "Could not open the selected image: %1", reader.errorString());
    }
    // Text chunks in a file on disk are not capture metadata: they must not name exports or scale them.
    for (const auto &key : {ImageMetaData::Keys::windowTitle,
                            ImageMetaData::Keys::screen,
                            ImageMetaData::Keys::logicalX,
                            ImageMetaData::Keys::logicalY,
                            ImageMetaData::Keys::subGeometryList}) {
        if (!image.text(key).isEmpty()) {
            image.setText(key, {});
        }
    }
    return image;
}

DocumentSession *SpectacleCore::appendSession(DocumentSession::DocumentOrigin origin,
                                              std::unique_ptr<AnnotationDocument> document,
                                              const QUrl &sourceUrl,
                                              const QUrl &saveUrl,
                                              const QString &historyId,
                                              const QString &title,
                                              const QDateTime &timestamp,
                                              const CaptureMetadata &metadata)
{
    auto session = new DocumentSession(origin, std::move(document), sourceUrl, saveUrl, historyId, title, timestamp, m_documents.get());
    if (origin == DocumentSession::DocumentOrigin::Capture) {
        session->setCaptureMetadata(metadata);
    }
    if ((origin == DocumentSession::DocumentOrigin::Capture || origin == DocumentSession::DocumentOrigin::BlankCanvas) && saveUrl.isEmpty()) {
        const QUrl directory = DocumentSessionModel::suggestedDirectoryForNewSession(m_currentSession, Settings::imageSaveLocation());
        session->setSuggestedSaveUrl(ExportManager::suggestedImageSaveUrl(timestamp, metadata.windowTitle, directory));
    }
    m_documents->append(session);
    setCurrentSession(session);
    return session;
}

void SpectacleCore::setCurrentSession(DocumentSession *session)
{
    if (!session) {
        return;
    }
    // Choosing a tab makes it the viewer subject again.
    if (!m_previewHistoryId.isEmpty()) {
        m_previewHistoryId.clear();
        Q_EMIT viewerSubjectChanged();
    }
    if (m_currentSession == session) {
        return;
    }
    m_currentSession = session;
    // The title follows the tab's saved state while it is active, not only when it becomes active.
    for (auto &connection : m_titleConnections) {
        disconnect(connection);
    }
    m_titleConnections = {connect(session, &DocumentSession::dirtyChanged, this, &SpectacleCore::updateWindowTitle),
                          connect(session, &DocumentSession::titleChanged, this, &SpectacleCore::updateWindowTitle)};
    Q_EMIT currentSessionChanged();
    updateWindowTitle();
}

void SpectacleCore::updateWindowTitle()
{
    if (m_currentSession) {
        SpectacleWindow::setTitleForAll(m_currentSession->dirty() ? SpectacleWindow::Modified : SpectacleWindow::Saved, m_currentSession->title());
    }
}

bool SpectacleCore::openImage(const QUrl &url)
{
    const QUrl canonicalUrl = canonicalLocalUrl(url);
    if (auto existing = m_documents->findByOwnedUrl(canonicalUrl)) {
        setCurrentSession(existing);
        setHistoryVisible(false);
        m_returnToViewer = true;
        showViewerIfGuiMode();
        return true;
    }

    QString error;
    QImage image = loadLocalImage(url, &error);
    if (image.isNull()) {
        showErrorMessage(error);
        return false;
    }

    const auto record = m_historyStore->addFile(HistoryRecord::Origin::OpenedFile, canonicalUrl, QFileInfo(canonicalUrl.toLocalFile()).fileName());
    auto document = std::make_unique<AnnotationDocument>();
    document->setCanvasBackground(QColor(Qt::black));
    if (!document->setBaseImage(image)) {
        showErrorMessage(i18nc("@info", "The image could not be opened in the editor."));
        return false;
    }
    document->setModified(false);
    appendSession(DocumentSession::DocumentOrigin::OpenedFile,
                  std::move(document),
                  canonicalUrl,
                  canonicalUrl,
                  record ? record->id : QString(),
                  QFileInfo(canonicalUrl.toLocalFile()).fileName());
    setHistoryVisible(false);
    m_returnToViewer = true;
    showViewerIfGuiMode();
    return true;
}

bool SpectacleCore::openSelectedHistory()
{
    const auto record = m_historyVisible ? viewerHistoryRecord() : history()->recordAt(history()->currentIndex());
    return record && openHistoryRecord(record->id);
}

DocumentSession *SpectacleCore::openHistoryRecord(const QString &id)
{
    const auto record = m_historyStore->findById(id);
    if (!record || !record->isAvailable()) {
        InlineMessageModel::instance()->push(InlineMessageModel::Error, i18nc("@info", "The selected history image is unavailable."));
        return nullptr;
    }

    auto session = m_documents->findByOwnedUrl(record->url);
    if (!session) {
        QString error;
        const auto image = loadLocalImage(record->url, &error);
        if (image.isNull()) {
            InlineMessageModel::instance()->push(InlineMessageModel::Error, error);
            return nullptr;
        }
        auto document = std::make_unique<AnnotationDocument>();
        document->setCanvasBackground(QColor(Qt::black));
        if (!document->setBaseImage(image)) {
            InlineMessageModel::instance()->push(InlineMessageModel::Error, i18nc("@info", "The image could not be opened in the editor."));
            return nullptr;
        }
        document->setModified(false);
        // Keep the classification even if the file is deleted and pruned while the tab is open.
        auto origin = DocumentSession::DocumentOrigin::OpenedFile;
        if (record->origin == HistoryRecord::Origin::Capture) {
            origin = DocumentSession::DocumentOrigin::Capture;
        } else if (record->origin == HistoryRecord::Origin::BlankCanvas) {
            origin = DocumentSession::DocumentOrigin::BlankCanvas;
        }
        session = appendSession(origin, std::move(document), record->url, record->url, record->id, {}, record->timestamp);
    }
    setCurrentSession(session);
    setHistoryVisible(false);
    m_returnToViewer = true;
    showViewerIfGuiMode();
    return session;
}

bool SpectacleCore::pasteImage(AnnotationDocument *document, const QPointF &center)
{
    const QImage image = QApplication::clipboard()->image();
    if (image.isNull()) {
        showErrorMessage(i18nc("@info", "The clipboard does not contain an image."));
        return false;
    }
    return insertImage(document, image, center);
}

bool SpectacleCore::insertImage(AnnotationDocument *document, const QUrl &url, const QPointF &center)
{
    QString error;
    const QImage image = loadLocalImage(url, &error);
    if (image.isNull()) {
        showErrorMessage(error);
        return false;
    }
    return insertImage(document, image, center);
}

bool SpectacleCore::pasteEmbedded(AnnotationDocument *document, const QPointF &center, const QSizeF &visibleViewport)
{
    const QImage image = QApplication::clipboard()->image();
    if (image.isNull()) {
        showErrorMessage(i18nc("@info", "The clipboard does not contain an image."));
        return false;
    }
    return embedImage(document, image, center, visibleViewport);
}

bool SpectacleCore::embedImageFile(AnnotationDocument *document, const QUrl &url, const QPointF &center, const QSizeF &visibleViewport)
{
    QString error;
    const QImage image = loadLocalImage(url, &error);
    if (image.isNull()) {
        showErrorMessage(error);
        return false;
    }
    return embedImage(document, image, center, visibleViewport);
}

bool SpectacleCore::embedImage(AnnotationDocument *document, const QImage &image, const QPointF &center, const QSizeF &visibleViewport)
{
    // Like insertion, the image goes to the document the user is looking at.
    if (!document || image.isNull()) {
        showErrorMessage(i18nc("@info", "No image document is available."));
        return false;
    }

    QSizeF imageSize = image.deviceIndependentSize();
    QSizeF viewportSize = visibleViewport;
    if (viewportSize.isEmpty()) {
        viewportSize = document->canvasRect().size();
    }
    const QSizeF maximumSize = viewportSize * 0.8;
    const qreal scale = std::min({1.0, maximumSize.width() / imageSize.width(), maximumSize.height() / imageSize.height()});
    imageSize *= scale;
    const QRectF targetRect(center - QPointF(imageSize.width() / 2, imageSize.height() / 2), imageSize);
    return bool(document->embedImage(image, targetRect));
}

QRectF SpectacleCore::pendingCaptureRect() const
{
    if (!m_pendingDocument) {
        return {};
    }
    // The same rectangle SelectionEditor::acceptSelection() would accept, translated from global
    // logical coordinates into the document as the accepted crop is; with no region yet, the
    // whole frozen desktop is what a capture can keep.
    const auto editor = SelectionEditor::instance();
    const QPointF origin = m_pendingMetadata.origin;
    if (editor->scope() != SelectionEditor::AllScreens) {
        const auto selection = editor->selection()->normalized();
        if (!selection.isEmpty()) {
            return ImageMetaData::documentRect(selection, origin);
        }
    }
    return editor->screensRect().isEmpty() ? m_pendingDocument->canvasRect() : ImageMetaData::documentRect(editor->screensRect(), origin);
}

quint64 SpectacleCore::placeImage(AnnotationDocument *document, const QImage &image, const QRectF &targetRect)
{
    // The origin lands on the document's pixel grid, so the image stays sharp and a fitted
    // canvas does not gain a pixel, at fractional ratios too.
    const quint64 layerId = document->insertImage(image, snapToPixelGrid(targetRect, document->imageDpr()));
    if (!layerId) {
        showErrorMessage(i18nc("@info", "Could not insert the image."));
    }
    return layerId;
}

bool SpectacleCore::insertImage(AnnotationDocument *document, const QImage &image, const QPointF &center)
{
    // The caller names the document it is showing: a capture still waiting in the overlay
    // must never receive an image pasted into a tab, and the reverse.
    if (!document || image.isNull()) {
        showErrorMessage(i18nc("@info", "No image document is available."));
        return false;
    }

    // One source pixel per output pixel: the source's own device pixel ratio (an @2x file
    // name, a HiDPI clipboard) is ignored, and the size is expressed in this document's units.
    const QRectF targetRect = imagePlacementRect(image.size(), document->imageDpr(), center);
    const auto layerId = placeImage(document, image, targetRect);
    if (!layerId) {
        return false;
    }
    // In the overlay the question is about what the capture keeps, not the frozen desktop.
    const bool pendingCapture = document == m_pendingDocument.get();
    const auto bounds = pendingCapture ? pendingCaptureRect() : document->canvasRect();
    if (imageExceeds(targetRect.size(), bounds)) {
        // Both answers change the placement preview, not the committed canvas. Escape
        // can therefore remove the image and any growth in one operation. Only the overlay's
        // answers need the image again; it is released with the capture.
        if (pendingCapture) {
            m_fitPlacement = {document, layerId, image};
        }
        Q_EMIT imageFitRequested(document, layerId);
    }
    return true;
}

bool SpectacleCore::acceptCaptureAndPlace(AnnotationDocument *document, quint64 layerId)
{
    if (!document || document != m_pendingDocument.get() || m_fitPlacement.document != document || m_fitPlacement.layerId != layerId) {
        return false;
    }
    // Taken by the accepted handler only while this document is still the pending capture.
    m_placeAfterAccept = std::exchange(m_fitPlacement, {});
    if (!SelectionEditor::instance()->acceptSelection()) {
        // The image stays placed with its handles; the question is closed and not asked again.
        // The overlay that asked shows why, since the viewer's messages are not on screen.
        m_placeAfterAccept = {};
        Q_EMIT captureRefused(document, i18nc("@info", "Select the area to capture first."));
        return false;
    }
    // The accepted capture is rendered later, from the document without the image.
    document->cancelSelectionTransform();
    return true;
}

bool SpectacleCore::scaleToCapture(AnnotationDocument *document, quint64 layerId)
{
    if (!document || document != m_pendingDocument.get() || m_fitPlacement.document != document || m_fitPlacement.layerId != layerId) {
        return false;
    }
    const auto placement = std::exchange(m_fitPlacement, {});
    const auto bounds = pendingCaptureRect();
    const QSizeF size = QSizeF(placement.image.size()).scaled(bounds.size(), Qt::KeepAspectRatio);
    document->cancelSelectionTransform();
    return placeImage(document, placement.image, QRectF(bounds.center() - QPointF(size.width() / 2, size.height() / 2), size));
}

void SpectacleCore::acceptCapture(std::unique_ptr<AnnotationDocument> document,
                                  const CaptureMetadata &metadata,
                                  ExportManager::Actions actions,
                                  const QImage &placementImage,
                                  bool textExtraction)
{
    const auto timestamp = QDateTime::currentDateTime();
    ExportManager::instance()->setTimestamp(timestamp);
    auto exportActions = actions & ExportManager::AnyAction ? actions : autoExportActions();
    // Consume the request even when no automatic export is enabled. A later capture must
    // never write to this destination, including when a dialog spins a nested event loop.
    const auto destination = std::exchange(m_outputUrl, {});
    m_cliOptions[CommandLineOptions::Output] = false;
    SelectionEditor::instance()->forceReleaseCapture(false);
    if (textExtraction) {
        if (Settings::closeAfterOcr()) {
            exportActions.setFlag(ExportManager::Action::Save, false);
            exportActions.setFlag(ExportManager::Action::CopyPath, false);
            m_quitAfterOcr = true;
        }
        exportActions.setFlag(ExportManager::Action::CopyImage, false);
    }

    // Copy and Save chosen in the overlay finish there: no tab, no window, and Copy writes no file.
    const bool terminal =
        actions.testFlag(ExportManager::UserAction) && actions.testAnyFlags(ExportManager::AnyAction) && !actions.testFlag(ExportManager::SaveAs);
    OverlayExport result;
    if (terminal) {
        ExportManager::ExportTarget target;
        target.image = CaptureMetadata::render(*document, metadata);
        target.timestamp = timestamp;
        target.destinationAllowed = [core = QPointer(this)](const QUrl &url) {
            return core && core->saveDestinationAllowed(url, nullptr);
        };
        {
            // Export signals are synchronous; a remote write may run a nested event loop.
            QScopedValueRollback scope(m_overlayExport, &result);
            ExportManager::instance()->exportImage(target, exportActions, destination);
        }
        if (!result.failed) {
            if (!result.error.isEmpty()) {
                showErrorMessage(result.error);
            }
            // Open tabs must neither be lost when the overlay closes nor be brought to the front. A
            // viewer that `spectacular -r` deleted or hide-during-capture hid does not keep the event
            // loop alive, so the process holds it until the viewer is shown again.
            const auto viewer = ViewerWindow::instance();
            if (m_documents->rowCount() > 0 && !(viewer && viewer->isVisible())) {
                m_worksetLocker = std::make_unique<QEventLoopLocker>();
            }
            // The closing overlay still binds to this document until its deferred deletion. An open
            // editor must rebind to its own tab now, or it keeps showing the discarded capture.
            document.release()->deleteLater();
            if (m_currentSession) {
                Q_EMIT currentSessionChanged();
            }
            returnFocusToViewer();
            return;
        }
        // The file could not be written: keep the capture as an unsaved tab rather than lose it,
        // whatever mode the process started in, since nothing else holds the image.
        exportActions = {};
        m_startMode = StartMode::Gui;
        m_returnToViewer = true;
    }

    if (exportActions.testFlag(ExportManager::SaveAs) || !placementImage.isNull()) {
        // The dialog can be cancelled or the write refused, and a placed image still needs
        // its Enter or Escape. Keep the dirty capture accessible in either case;
        // imageExported applies quit-after-save only once the file has actually been written.
        m_startMode = StartMode::Gui;
        m_returnToViewer = true;
    }
    // The editor first appears on the screen that holds the middle of the accepted selection.
    const QPointF selectionCenter = metadata.origin + document->canvasRect().center();
    auto session = appendSession(DocumentSession::DocumentOrigin::Capture, std::move(document), {}, {}, {}, i18nc("@title:tab", "Capture"), timestamp, metadata);
    if (!placementImage.isNull()) {
        // The overlay's Yes: full size in the new tab, the canvas grown to hold it; Enter places it there.
        const auto tabDocument = session->document();
        const auto targetRect = imagePlacementRect(placementImage.size(), tabDocument->imageDpr(), tabDocument->canvasRect().center());
        if (const auto layerId = placeImage(tabDocument, placementImage, targetRect)) {
            tabDocument->fitCanvasToLayer(layerId);
        }
    }
    m_acceptedSessionId = session->sessionId();
    if (!destination.isEmpty()) {
        session->setRequestedOutput(destination);
    }
    setHistoryVisible(false);
    showViewerIfGuiMode(false, selectionCenter);
    returnFocusToViewer();
    // The title names the new tab, "Capture" until it is saved.
    updateWindowTitle();
    if (!result.error.isEmpty()) {
        showErrorMessage(result.error);
    }
    const auto target = sessionTarget(session);
    ExportManager::instance()->scanQRCode(target);
    if (!exportActions) {
        return;
    }
    // With auto-save on (the default) this writes the capture into the library: the tab then
    // carries that file as its save URL and the index lists it. A failed write leaves the tab
    // unsaved and the history untouched.
    ExportManager::instance()->exportImage(target, exportActions, destination);
}

void SpectacleCore::updateSessionHistoryAfterSave(DocumentSession *session, const QUrl &url)
{
    if (!session || !url.isLocalFile()) {
        return;
    }
    auto origin = HistoryRecord::Origin::OpenedFile;
    switch (session->origin()) {
    case DocumentSession::DocumentOrigin::Capture:
        origin = HistoryRecord::Origin::Capture;
        break;
    case DocumentSession::DocumentOrigin::BlankCanvas:
        origin = HistoryRecord::Origin::BlankCanvas;
        break;
    case DocumentSession::DocumentOrigin::OpenedFile:
        break;
    }
    // Save As writes a second file; the first one stays indexed as long as it exists.
    if (const auto record = m_historyStore->addFile(origin, url, {}, session->timestamp())) {
        session->setHistoryId(record->id);
    }
}
bool SpectacleCore::createBlankCanvas(int width, int height, const QColor &background)
{
    if (width <= 0 || height <= 0 || !background.isValid()) {
        showErrorMessage(i18nc("@info", "Canvas width and height must be positive and the background color must be valid."));
        return false;
    }

    QImage image(QSize(width, height), QImage::Format_ARGB32_Premultiplied);
    if (image.isNull()) {
        showErrorMessage(i18nc("@info", "Could not allocate the requested blank canvas."));
        return false;
    }
    image.fill(background);

    auto document = std::make_unique<AnnotationDocument>();
    if (!document->setBaseImage(image)) {
        showErrorMessage(i18nc("@info", "Could not allocate the requested blank canvas."));
        return false;
    }
    document->setCanvasBackground(background);
    Settings::setBlankCanvasWidth(width);
    Settings::setBlankCanvasHeight(height);
    Settings::setBlankCanvasColor(background);
    appendSession(DocumentSession::DocumentOrigin::BlankCanvas, std::move(document), {}, {}, {}, i18nc("@title:tab", "Untitled"));
    setHistoryVisible(false);
    m_returnToViewer = true;
    showViewerIfGuiMode();
    return true;
}

void SpectacleCore::removeSession(DocumentSession *session)
{
    const int index = m_documents->indexOf(session);
    if (index < 0) {
        return;
    }
    ExportManager::instance()->releaseTemporaryFile(session->sessionId());
    const bool wasCurrent = session == m_currentSession;
    const int count = m_documents->rowCount();
    if (wasCurrent && count == 1) {
        m_currentSession = nullptr;
        for (auto &connection : m_titleConnections) {
            disconnect(connection);
        }
        m_documents->remove(session);
        setHistoryVisible(true);
        Q_EMIT currentSessionChanged();
        return;
    }
    if (wasCurrent) {
        setCurrentSession(m_documents->at(index + 1 < count ? index + 1 : index - 1));
    }
    if (m_documents->remove(session)) {
        Q_EMIT currentSessionChanged();
    }
}

void SpectacleCore::requestCloseSession(quint64 sessionId)
{
    beginClose({sessionId}, false);
}

void SpectacleCore::requestQuit()
{
    QList<quint64> sessionIds;
    for (int index = 0; index < m_documents->rowCount(); ++index) {
        sessionIds.append(m_documents->at(index)->sessionId());
    }
    beginClose(sessionIds, true);
}

bool SpectacleCore::quitApproved() const
{
    return m_quitApproved;
}

void SpectacleCore::beginClose(const QList<quint64> &sessionIds, bool quit)
{
    // One close at a time: asking again while a prompt is open or saves are running just brings
    // the prompt back, so a repeated Ctrl+W or window close can never act on stale answers.
    if (m_closeRequest) {
        if (m_closePrompt) {
            m_closePrompt->raise();
            m_closePrompt->activateWindow();
        }
        return;
    }
    Q_EMIT pendingEditsFlushRequested();

    CloseRequest request{{}, {}, quit};
    for (const auto sessionId : sessionIds) {
        if (auto session = m_documents->sessionById(sessionId)) {
            request.sessionIds.append(sessionId);
            if (needsClosePrompt(session)) {
                request.unsavedRevisions.insert(sessionId, session->revision());
            }
        }
    }
    m_closeRequest = request;
    if (request.unsavedRevisions.isEmpty()) {
        finishClose();
        return;
    }

    const bool several = request.unsavedRevisions.size() > 1;
    auto prompt = new QMessageBox(QMessageBox::Warning,
                                  i18nc("@title:window", "Save Changes?"),
                                  several ? i18np("One document has unsaved changes.", "%1 documents have unsaved changes.", request.unsavedRevisions.size())
                                          : xi18nc("@info",
                                                   "<filename>%1</filename> has unsaved changes.",
                                                   m_documents->sessionById(request.unsavedRevisions.keys().constFirst())->title()),
                                  QMessageBox::Save | QMessageBox::Discard | QMessageBox::Cancel);
    if (request.quit) {
        prompt->button(QMessageBox::Save)->setText(i18nc("@action:button", "Save All"));
        prompt->button(QMessageBox::Discard)->setText(i18nc("@action:button", "Discard All"));
    }
    prompt->setDefaultButton(QMessageBox::Save);
    prompt->setEscapeButton(QMessageBox::Cancel);
    prompt->setWindowModality(Qt::ApplicationModal);
    prompt->setAttribute(Qt::WA_DeleteOnClose);
    setWidgetTransientParent(prompt, ViewerWindow::instance());
    connect(prompt, &QMessageBox::finished, this, [this, prompt](int) {
        const auto answer = prompt->standardButton(prompt->clickedButton());
        if (!m_closeRequest) {
            return;
        }
        if (answer != QMessageBox::Save && answer != QMessageBox::Discard) {
            m_closeRequest.reset();
            return;
        }
        // The prompt answered for exactly what it showed. A tab edited, closed or added in the
        // meantime (a hotkey capture can still arrive) leaves everything open.
        const auto &request = *m_closeRequest;
        for (auto it = request.unsavedRevisions.cbegin(); it != request.unsavedRevisions.cend(); ++it) {
            auto session = m_documents->sessionById(it.key());
            if (!session || session->revision() != it.value()) {
                abandonClose(i18nc("@info", "Nothing was closed because a document changed while you were being asked."));
                return;
            }
        }
        if (request.quit) {
            for (int index = 0; index < m_documents->rowCount(); ++index) {
                const auto session = m_documents->at(index);
                if (needsClosePrompt(session) && !request.unsavedRevisions.contains(session->sessionId())) {
                    abandonClose(i18nc("@info", "Nothing was closed because a document changed while you were being asked."));
                    return;
                }
            }
        }
        if (answer == QMessageBox::Discard) {
            m_closeRequest->discard = true;
            finishClose();
        } else {
            saveNextForClose();
        }
    });
    m_closePrompt = prompt;
    prompt->open();
}

void SpectacleCore::saveNextForClose()
{
    if (!m_closeRequest) {
        return;
    }
    auto &request = *m_closeRequest;
    for (const auto sessionId : std::as_const(request.sessionIds)) {
        if (!request.unsavedRevisions.contains(sessionId)) {
            continue;
        }
        auto session = m_documents->sessionById(sessionId);
        if (!session || session->revision() != request.unsavedRevisions.value(sessionId)) {
            abandonClose(i18nc("@info", "Nothing was closed because a document changed while it was being saved."));
            return;
        }
        if (!commitTransformForSave(session)) {
            abandonClose();
            return;
        }
        auto target = sessionTarget(session, true);
        // Saves run one after another; each reports back to this request alone.
        target.completion = [this, sessionId, revision = target.revision](bool saved, const QUrl &) {
            QMetaObject::invokeMethod(
                this,
                [this, sessionId, revision, saved] {
                    if (!m_closeRequest) {
                        return;
                    }
                    if (!saved) {
                        // A failed or cancelled save keeps every tab of this request open.
                        abandonClose();
                        return;
                    }
                    auto session = m_documents->sessionById(sessionId);
                    if (!session || session->revision() != revision || needsClosePrompt(session)) {
                        abandonClose(i18nc("@info", "Nothing was closed because a document changed while it was being saved."));
                        return;
                    }
                    m_closeRequest->unsavedRevisions.remove(sessionId);
                    saveNextForClose();
                },
                Qt::QueuedConnection);
        };
        const auto destination = session->saveDestination();
        const auto action = destination.isEmpty() ? ExportManager::SaveAs : ExportManager::Save;
        ExportManager::instance()->exportImage(target, action, destination);
        return;
    }
    finishClose();
}

void SpectacleCore::abandonClose(const QString &reason)
{
    m_closeRequest.reset();
    if (!reason.isEmpty()) {
        InlineMessageModel::instance()->push(InlineMessageModel::Error, reason);
    }
}

void SpectacleCore::finishClose()
{
    const auto request = std::exchange(m_closeRequest, std::nullopt);
    if (!request) {
        return;
    }
    // Last check before anything is removed: each tab is saved, or unsaved exactly as the user
    // agreed to discard it, and a quit still covers every open tab.
    Q_EMIT pendingEditsFlushRequested();
    QList<DocumentSession *> sessions;
    for (const auto sessionId : request->sessionIds) {
        auto session = m_documents->sessionById(sessionId);
        if (!session) {
            continue;
        }
        const auto agreed = request->unsavedRevisions.constFind(sessionId);
        const bool discardable = request->discard && agreed != request->unsavedRevisions.cend() && *agreed == session->revision();
        if (needsClosePrompt(session) && !discardable) {
            abandonClose(i18nc("@info", "Nothing was closed because a document changed while it was being closed."));
            return;
        }
        sessions.append(session);
    }
    if (request->quit && sessions.size() != m_documents->rowCount()) {
        abandonClose(i18nc("@info", "Nothing was closed because a document was opened while the window was being closed."));
        return;
    }
    for (auto session : std::as_const(sessions)) {
        if (request->discard && session->document()->transformActive()) {
            // Detaching the viewport would otherwise commit the discarded preview as a tab switch.
            session->document()->cancelSelectionTransform();
        }
        removeSession(session);
    }
    if (!request->quit) {
        return;
    }
    // The original close event is still being handled. A capture queued ahead of the retry
    // can open a new tab in this same window; the previous approval never covers it.
    if (auto viewer = ViewerWindow::instance()) {
        QMetaObject::invokeMethod(
            viewer,
            [this, viewer] {
                if (viewer == ViewerWindow::instance() && m_documents->rowCount() == 0 && !m_closeRequest) {
                    m_quitApproved = true;
                    m_worksetLocker.reset();
                    viewer->close();
                }
            },
            Qt::QueuedConnection);
    } else {
        m_worksetLocker.reset();
    }
}

QUrl SpectacleCore::screenCaptureUrl() const
{
    return m_screenCaptureUrl;
}

void SpectacleCore::setScreenCaptureUrl(const QUrl &url)
{
    if (m_screenCaptureUrl == url) {
        return;
    }
    m_screenCaptureUrl = url;
    Q_EMIT screenCaptureUrlChanged();
}

void SpectacleCore::setScreenCaptureUrl(const QString &filePath)
{
    if (QDir::isRelativePath(filePath)) {
        setScreenCaptureUrl(QUrl::fromUserInput(QDir::current().absoluteFilePath(filePath)));
    } else {
        setScreenCaptureUrl(QUrl::fromUserInput(filePath));
    }
}

int SpectacleCore::captureTimeRemaining() const
{
    int totalDuration = m_delayAnimation->totalDuration();
    int currentTime = m_delayAnimation->currentTime();
    return currentTime > totalDuration || m_delayAnimation->state() == QVariantAnimation::Stopped ? 0 : totalDuration - currentTime;
}

qreal SpectacleCore::captureProgress() const
{
    // using currentValue() sometimes gives 1.0 when we don't want it.
    return m_delayAnimation->state() == QVariantAnimation::Stopped ? 0 : m_delayAnimation->currentValue().toReal();
}

void SpectacleCore::activate(const QStringList &arguments, const QString &workingDirectory)
{
    if (m_videoPlatform->isRecording()) {
        // BUG: https://bugs.kde.org/show_bug.cgi?id=481471
        // TODO: find a way to support screenshot shortcuts while recording?
        finishRecording();
        return;
    }
    if (m_grabInFlight || m_recordingStarting) {
        // Nothing is changed for a request that cannot run: the grab under way keeps its own
        // options and output file.
        qWarning() << "Ignoring a request while a screenshot or recording is starting";
        return;
    }
    if (!workingDirectory.isEmpty()) {
        QDir::setCurrent(workingDirectory);
    }

    // We can't re-use QCommandLineParser instances, it preserves earlier parsed values
    QCommandLineParser parser;
    parser.addOptions(CommandLineOptions::self()->allOptions);
    parser.parse(arguments);

    // A bare activation that just focuses a window or starts a separate process does not
    // own this instance's pending capture, its destination or its command-line flags.
    using Actions = Settings::EnumPrintKeyRunningAction;
    const bool relaunch = parser.optionNames().isEmpty() && !isGuiNull();
    if (relaunch && Settings::printKeyRunningAction() == Actions::FocusWindow) {
        SpectacleWindow *window = ViewerWindow::instance();
        if (!m_captureWindows.empty()) {
            window = m_captureWindows.front().get();
            SpectacleWindow::setVisibilityForCaptureWindows(QWindow::FullScreen);
        } else if (window) {
            window->unminimize();
        }
        if (window) {
            window->requestActivate();
        }
        return;
    }
    if (relaunch && Settings::printKeyRunningAction() == Actions::StartNewInstance) {
        QProcess::startDetached(QCoreApplication::applicationFilePath(), {CommandLineOptions::toArgument(CommandLineOptions::self()->newInstance)});
        return;
    }

    if (protectAnnotatedOverlay()) {
        return;
    }
    beginCaptureRequest();
    // Collect parsed command line options
    using Option = CommandLineOptions::Option;
    int optionsToCheck = parser.optionNames().size();
    for (int i = 0; optionsToCheck > 0 && i < CommandLineOptions::self()->allOptions.size(); ++i) {
        m_cliOptions[i] = parser.isSet(CommandLineOptions::self()->allOptions[i]);
        if (m_cliOptions[i]) {
            --optionsToCheck;
        }
    }

    // Determine start mode
    m_startMode = StartMode::Gui; // Default to Gui
    // Gui is an option that's normally useless since it's the default mode.
    // Make it override the other modes if explicitly set, using the launchonly option,
    // or editing an existing image. Editing an existing image requires a viewer window.
    if (!m_cliOptions[Option::Gui] && !m_cliOptions[Option::LaunchOnly] && !m_cliOptions[Option::EditExisting]) {
        // Background gets precedence over DBus
        if (m_cliOptions[Option::Background]) {
            m_startMode = StartMode::Background;
        } else if (m_cliOptions[Option::DBus]) {
            m_startMode = StartMode::DBus;
        }
    }

    // reset last region if it should not be remembered across restarts
    if (!(Settings::rememberSelectionRect() == Settings::EnumRememberSelectionRect::Always)) {
        Settings::setSelectionRect({0, 0, 0, 0});
    }

    /* The logic for setting options for each start mode:
     *
     * - Gui/DBus: Prioritise command line options and default to saved settings.
     * - Background: Prioritise command line options and use defaults based on
     *   how command line options are meant to be used.
     *
     * Never start with a delay by default. It is annoying and confuses users
     * when nothing happens immediately after starting spectacle.
     */

    // In the GUI/CLI, the TransientWithParent mode is represented by the
    // "Window Under Cursor" option and the real WindowUnderCursor mode is
    // represented by the popup-only/transientOnly setting, which is meant to
    // override TransientWithParent. Needless to say, This is rather convoluted.
    // TODO: Improve the API for transientOnly or make it obsolete.
    bool transientOnly;
    bool onClick;
    bool includeDecorations;
    bool includePointer;
    bool includeShadow;
    if (m_startMode == StartMode::Background) {
        transientOnly = m_cliOptions[Option::TransientOnly];
        onClick = m_cliOptions[Option::OnClick];
        includeDecorations = !m_cliOptions[Option::NoDecoration];
        includePointer = m_cliOptions[Option::Pointer];
        includeShadow = !m_cliOptions[Option::NoShadow];
    } else {
        transientOnly = Settings::transientOnly() || m_cliOptions[Option::TransientOnly];
        onClick = Settings::captureOnClick() || m_cliOptions[Option::OnClick];
        includeDecorations = Settings::includeDecorations() && !m_cliOptions[Option::NoDecoration];
        includeShadow = Settings::includeShadow() && !m_cliOptions[Option::NoShadow];
        includePointer = Settings::includePointer() || m_cliOptions[Option::Pointer];
    }
    onClick &= m_imagePlatform->supportedShutterModes().testFlag(ImagePlatform::OnClick);

    int delayMsec = 0; // default to 0 if cli value parse fails
    if (onClick) {
        delayMsec = -1;
    } else if (m_cliOptions[Option::Delay]) {
        bool parseOk = false;
        int value = parser.value(CommandLineOptions::self()->delay).toInt(&parseOk);
        if (parseOk) {
            delayMsec = value;
        }
    }

    m_outputUrl.clear();
    if (m_cliOptions[Option::EditExisting]) {
        const auto input = parser.value(CommandLineOptions::self()->editExisting);
        const auto url = QUrl::fromUserInput(input, QDir::currentPath(), QUrl::AssumeLocalFile);
        InlineMessageModel::instance()->clear();
        if (openImage(url)) {
            return;
        }
        m_cliOptions[Option::EditExisting] = false;
    }

    if (m_cliOptions[Option::Output]) {
        m_outputUrl = QUrl::fromUserInput(parser.value(CommandLineOptions::self()->output), QDir::currentPath(), QUrl::AssumeLocalFile);
        if (!m_outputUrl.isValid()) {
            m_cliOptions[Option::Output] = false;
            m_outputUrl.clear();
        }
    }

    // Determine grab mode
    using CaptureMode = CaptureModeModel::CaptureMode;
    using GrabMode = ImagePlatform::GrabMode;
    auto cliGrabMode = [&]() -> std::optional<GrabMode> {
        if (m_cliOptions[Option::Fullscreen]) {
            return m_cliOptions[Option::Scaled] ? GrabMode::AllScreensScaled : GrabMode::AllScreens;
        } else if (m_cliOptions[Option::Current]) {
            return GrabMode::CurrentScreen;
        } else if (m_cliOptions[Option::ActiveWindow]) {
            return GrabMode::ActiveWindow;
        } else if (m_cliOptions[Option::Region]) {
            return GrabMode::PerScreenImageNative;
        } else if (m_cliOptions[Option::WindowUnderCursor]) {
            return GrabMode::WindowUnderCursor;
        }
        return std::nullopt;
    };
    auto launchActionGrabMode = [&] {
        switch (Settings::launchAction()) {
        case Settings::TakeRectangularScreenshot:
            return GrabMode::PerScreenImageNative;
        case Settings::TakeFullscreenScreenshot:
            return GrabMode::AllScreens;
        case Settings::UseLastUsedCapturemode:
            return toGrabMode(CaptureMode(Settings::captureMode()), transientOnly);
        default:
            return GrabMode::NoGrabModes;
        }
    };
    auto grabMode = cliGrabMode().value_or(m_startMode == StartMode::Background ? GrabMode::AllScreens : launchActionGrabMode());

    if (m_cliOptions[Option::Scaled] && !m_cliOptions[Option::Fullscreen]) {
        qWarning().noquote() << i18nc("@info:shell", "--scaled is only allowed together with -f/--fullscreen and will be ignored");
    }

    using RecordingMode = VideoPlatform::RecordingMode;
    RecordingMode recordingMode = RecordingMode::NoRecordingModes;
    if (m_cliOptions[Option::Record]) {
        auto input = parser.value(CommandLineOptions::self()->record);
        if (input.startsWith(u"s"_s, Qt::CaseInsensitive)) {
            recordingMode = RecordingMode::Screen;
        } else if (input.startsWith(u"w"_s, Qt::CaseInsensitive)) {
            recordingMode = RecordingMode::Window;
        } else if (input.startsWith(u"r"_s, Qt::CaseInsensitive)) {
            recordingMode = RecordingMode::Region;
        } else {
            // QCommandLineParser handles the case where input is empty
            qWarning().noquote() << i18nc("@info:shell", "%1 is not a valid mode for --record", input);
            requestAllDone();
            return;
        }
        setVideoMode(true);

        if (m_startMode != StartMode::Background) {
            includePointer = Settings::videoIncludePointer() || m_cliOptions[Option::Pointer];
        }
    } else {
        setVideoMode(false);
    }

    if (m_cliOptions[Option::ReleaseCapture]) {
        SelectionEditor::instance()->forceReleaseCapture(true);
    }

    // If any capture mode is given in the cli options, let it override
    // the setting to not take a screenshot on launch
    // clang-format off
    bool captureModeFromCli =
        m_cliOptions[Option::Fullscreen] ||
        m_cliOptions[Option::Current] ||
        m_cliOptions[Option::ActiveWindow] ||
        m_cliOptions[Option::WindowUnderCursor] ||
        m_cliOptions[Option::TransientOnly] ||
        m_cliOptions[Option::Region] ||
        m_cliOptions[Option::Record];
    // clang-format on

    switch (m_startMode) {
    case StartMode::DBus:
        break;
    case StartMode::Background:
        hideViewerForCapture();
        if (m_videoMode) {
            startRecording(recordingMode, includePointer);
        } else {
            takeNewScreenshot(grabMode, delayMsec, includePointer, includeDecorations, includeShadow);
        }
        break;
    case StartMode::Gui:
        // A capture asked for on the command line is taken even while the window is open, hidden
        // or not; only a bare relaunch follows the "while running" setting.
        if (isGuiNull() || captureModeFromCli || m_cliOptions[Option::LaunchOnly]) {
            if (m_cliOptions[Option::LaunchOnly] || //
                (Settings::launchAction() == Settings::DoNotTakeScreenshot && !captureModeFromCli)) {
                initGuiNoScreenshot();
            } else {
                hideViewerForCapture();
                if (m_videoMode) {
                    startRecording(recordingMode, includePointer);
                } else {
                    takeNewScreenshot(grabMode, delayMsec, includePointer, includeDecorations, includeShadow);
                }
            }
        } else {
            // An option without a capture mode reaches the running window; it still follows the
            // "while running" setting. A bare relaunch was handled before the request was retired.
            switch (Settings::printKeyRunningAction()) {
            case Actions::TakeNewScreenshot:
                // takeNewScreenshot switches to on click if immediate is not supported.
                takeNewScreenshot(grabMode, 0, includePointer, includeDecorations, includeShadow);
                break;
            case Actions::FocusWindow:
                if (!m_captureWindows.empty()) {
                    SpectacleWindow::setVisibilityForCaptureWindows(QWindow::FullScreen);
                    CaptureWindow::focusInteractive();
                } else if (auto viewer = ViewerWindow::instance()) {
                    viewer->unminimize();
                    viewer->requestActivate();
                }
                break;
            case Actions::StartNewInstance:
                QProcess::startDetached(QCoreApplication::applicationFilePath(), {CommandLineOptions::toArgument(CommandLineOptions::self()->newInstance)});
                break;
            }
        }

        break;
    }
}

void SpectacleCore::takeNewScreenshot(ImagePlatform::GrabMode grabMode, int timeout, bool includePointer, bool includeDecorations, bool includeWindowShadow)
{
    // The platform reports one grab at a time; a second request now could take over the first
    // one's result with its own options.
    if (m_grabInFlight) {
        qWarning() << "Ignoring a screenshot request while another screenshot is being taken";
        return;
    }
    InlineMessageModel::instance()->clear();
    m_cliOptions[CommandLineOptions::EditExisting] = false;

    // A countdown, delayed grab or backend request of an earlier request must not fire into this one.
    ++m_captureGeneration;
    m_delayAnimation->stop();
    m_grabTimer.stop();
    m_imagePlatform->cancelGrab();

    m_lastGrabMode = grabMode;
    m_lastIncludePointer = includePointer;
    m_lastIncludeDecorations = includeDecorations;
    m_lastIncludeShadow = includeWindowShadow;

    if ((timeout < 0 || !m_imagePlatform->supportedShutterModes().testFlag(ImagePlatform::Immediate))
        && m_imagePlatform->supportedShutterModes().testFlag(ImagePlatform::OnClick)) {
        if (Settings::hideWindowDuringCapture()) {
            hideWindowsForCapture({QWindow::Hidden});
        }
        m_grabInFlight = true;
        m_imagePlatform->doGrab(ImagePlatform::ShutterMode::OnClick, m_lastGrabMode, m_lastIncludePointer, m_lastIncludeDecorations, m_lastIncludeShadow);
        return;
    }

    timeout = qMax(0, timeout);
    const bool noDelay = timeout == 0;
#if WITH_X11
    if (PlasmaVersion::get() < PlasmaVersion::check(5, 27, 4) && KX11Extras::compositingActive()) {
        // when compositing is enabled, we need to give it enough time for the window
        // to disappear and all the effects are complete before we take the shot. there's
        // no way of knowing how long the disappearing effects take, but as per default
        // settings (and unless the user has set an extremely slow effect), 200
        // milliseconds is a good amount of wait time.
        timeout = qMax(timeout, 200);
    } else if (qobject_cast<ImagePlatformXcb *>(m_imagePlatform.get())) {
        // X11 compositors (which may or may not be kwin) require small delay for
        // window to disappear.
        // Also, minimum 50ms delay is needed to prevent segfaults from xcb function
        // calls that don't get replies fast enough.
        timeout = qMax(timeout, 50);
    }
#endif

    if (noDelay) {
        if (Settings::hideWindowDuringCapture()) {
            hideWindowsForCapture({QWindow::Hidden});
        }
        m_grabTimer.start(timeout);
        return;
    }

    m_delayAnimation->setDuration(timeout);
    m_delayAnimation->start();

    if (Settings::hideWindowDuringCapture()) {
        // Hidden first to skip the minimize animation.
        m_minimizedForCountdown = hideWindowsForCapture({QWindow::Hidden, QWindow::Minimized});
    }
}

void SpectacleCore::takeNewScreenshot(int captureMode, int timeout, bool includePointer, bool includeDecorations, bool includeShadow)
{
    if (m_grabInFlight || m_recordingStarting) {
        qWarning() << "Ignoring a screenshot request while a screenshot or recording is starting";
        return;
    }
    // The overlay's own controls may replace it. The editor's New Screenshot and Ctrl+N, which the
    // window manager can bring back above the overlay, may not discard its drawings.
    if (!focusIsInOverlay() && protectAnnotatedOverlay()) {
        return;
    }
    const bool pending = !m_captureWindows.empty() || m_grabTimer.isActive() || m_delayAnimation->state() != QVariantAnimation::Stopped;
    if (ViewerWindow::instance() || pending) {
        // The editor's New Screenshot action and a D-Bus call replacing a pending capture are new
        // requests. An idle headless D-Bus service, however, retains its startup options.
        beginCaptureRequest();
        if (ViewerWindow::instance()) {
            m_startMode = StartMode::Gui;
        }
    }
    using CaptureMode = CaptureModeModel::CaptureMode;
    if (timeout < 0 && !m_imagePlatform->supportedShutterModes().testFlag(ImagePlatform::OnClick)) {
        timeout = Settings::captureDelay() * 1000;
    }
    takeNewScreenshot(toGrabMode(CaptureMode(captureMode), Settings::transientOnly()), timeout, includePointer, includeDecorations, includeShadow);
}

void SpectacleCore::cancelScreenshot()
{
    if (m_recordingStarting) {
        // A region recording waits for the overlay's selection; cancelling it starts nothing, and
        // the platform reports nothing back.
        m_recordingStarting = false;
        leaveVideoMode();
    }
    retireCapture();
    // Escape in an editor that is already on screen never ends the application. One that is hidden
    // or minimized, and was not on screen when the capture began, stays that way.
    const auto shownViewer = ViewerWindow::instance();
    const bool viewerShown = shownViewer && shownViewer->isVisible() && shownViewer->visibility() != QWindow::Minimized;
    if (!m_returnToViewer && !viewerShown) {
        // There is nothing to give focus back to. A minimized editor keeps the application running.
        m_viewerHadFocus = false;
        if (!(shownViewer && shownViewer->visibility() == QWindow::Minimized)) {
            requestAllDone();
        }
        return;
    }

    m_startMode = StartMode::Gui;
    SpectacleWindow::setTitleForAll(SpectacleWindow::Previous);
    auto viewer = ViewerWindow::instance();
    if (!viewer) {
        setHistoryVisible(!m_currentSession);
        initViewerWindow(ViewerWindow::Viewer);
        viewer = ViewerWindow::instance();
    }
    if (m_currentSession) {
        updateWindowTitle();
    }
    // An editor the capture hid comes back and the window manager focuses it. One that stayed on
    // screen is not activated: it gets the keyboard back only if it had it.
    if (!viewerShown) {
        viewer->unminimize();
        viewer->requestActivate();
    }
    returnFocusToViewer();
}

void SpectacleCore::beginCaptureRequest()
{
    // A replacement inherits the original return destination, not the hidden viewer
    // left by its predecessor. A completed Copy or Save, in contrast, ends that chain.
    if (m_captureWindows.empty() && !m_grabTimer.isActive() && m_delayAnimation->state() == QVariantAnimation::Stopped) {
        const auto viewer = ViewerWindow::instance();
        m_returnToViewer = viewer && viewer->isVisible() && viewer->visibility() != QWindow::Minimized;
        m_viewerHadFocus = false;
    }
    retireCapture();
}

void SpectacleCore::retireCapture()
{
    ++m_captureGeneration;
    m_grabTimer.stop();
    const bool countingDown = m_delayAnimation->state() != QVariantAnimation::Stopped;
    // A superseded or cancelled countdown leaves what it minimized off screen, as its end would
    // have; a successor that saw only minimized windows would leave them to the window manager.
    for (const auto &window : std::exchange(m_minimizedForCountdown, {})) {
        if (window) {
            window->setVisibility(QWindow::Hidden);
        }
    }
    m_delayAnimation->stop();
    if (countingDown) {
        // The window title showed the countdown.
        SpectacleWindow::setTitleForAll(SpectacleWindow::Previous);
        updateWindowTitle();
    }
    // The backend's outstanding request is retired too. Only a backend that guarantees no
    // result can follow frees the slot; otherwise its completion still clears it.
    if (m_imagePlatform->cancelGrab()) {
        m_grabInFlight = false;
    }
    m_outputUrl.clear();
    m_cliOptions.fill(false);
    SelectionEditor::instance()->forceReleaseCapture(false);
    // A retired capture takes its unanswered image with it.
    m_fitPlacement = {};
    m_placeAfterAccept = {};
    if (!m_captureWindows.empty()) {
        SpectacleWindow::setVisibilityForCaptureWindows(QWindow::Hidden);
        deleteCaptureWindows();
    }
    // An overlay closed without accepting leaves no capture behind to shadow the open tabs.
    if (m_pendingDocument) {
        // The closing overlay can still read this document until its deferred deletion.
        m_pendingDocument.release()->deleteLater();
        if (m_currentSession) {
            // The editor rebinds to its own tab now; the overlay sees a valid document too.
            Q_EMIT currentSessionChanged();
        } else {
            // Without a tab there is no document; tell bindings only once the overlay is gone.
            QMetaObject::invokeMethod(this, &SpectacleCore::currentSessionChanged, Qt::QueuedConnection);
        }
    }
}

bool SpectacleCore::protectAnnotatedOverlay()
{
    // Drawings in an open overlay, finished or still being drawn, exist nowhere else. A request
    // from outside the overlay that would replace them is refused before it changes any option or
    // destination, and the overlay comes back to the front. An untouched overlay or a countdown is
    // still replaced.
    if (!m_pendingDocument || m_captureWindows.empty() || (!m_pendingDocument->isModified() && m_pendingDocument->layerCount() <= 1)) {
        return false;
    }
    qWarning() << "Ignoring a capture request while the capture overlay holds drawings";
    // Another application took the keyboard while the overlay was open, so the editor is no longer
    // where the user was; closing the overlay later must not focus it.
    if (x11FocusIsForeign()) {
        m_viewerHadFocus = false;
    }
    SpectacleWindow::setVisibilityForCaptureWindows(QWindow::FullScreen);
    // Keys go back to the overlay that last had them, where any text being typed is, even if
    // another window took focus since; else to the one under the pointer. It is activated before
    // any overlay is raised, so an overlay uncovered by the raise sees it focused and leaves it.
    const auto captureWindows = CaptureWindow::instances();
    const auto pointerScreen = QGuiApplication::screenAt(QCursor::pos());
    CaptureWindow *owner = captureWindows.contains(m_lastFocusedCapture.data()) ? m_lastFocusedCapture.data() : nullptr;
    for (auto window : captureWindows) {
        if (!owner && window->screenToFollow() == pointerScreen) {
            owner = window;
        }
    }
    if (!owner) {
        owner = captureWindows.constFirst();
    }
    owner->requestActivate();
    for (auto window : captureWindows) {
        if (window != owner) {
            window->raise();
        }
    }
    owner->raise();
    return true;
}

void SpectacleCore::returnFocusToViewer()
{
    // Closing the overlay leaves X focus with no window while the window manager still thinks the
    // editor is active, so it ignores an activation request. Focus is handed back directly, only to
    // a visible editor the user was in when the overlay opened, and only while no other window has
    // taken it since.
    if (!std::exchange(m_viewerHadFocus, false)) {
        return;
    }
#if WITH_X11
    const auto viewer = ViewerWindow::instance();
    if (!viewer || !viewer->isVisible() || viewer->visibility() == QWindow::Minimized || !x11FocusIsLost()) {
        return;
    }
    // A window shown again just now is mapped by the window manager, which focuses it itself.
    auto connection = QX11Info::connection();
    const auto attributes = xcb_get_window_attributes_reply(connection, xcb_get_window_attributes(connection, viewer->winId()), nullptr);
    const bool viewable = attributes && attributes->map_state == XCB_MAP_STATE_VIEWABLE;
    free(attributes);
    if (viewable) {
        xcb_set_input_focus(connection, XCB_INPUT_FOCUS_PARENT, viewer->winId(), XCB_TIME_CURRENT_TIME);
        xcb_flush(connection);
    }
#endif
}

void SpectacleCore::hideViewerForCapture()
{
    auto viewer = ViewerWindow::instance();
    // A minimized editor is off screen already and stays minimized.
    if (!viewer || !viewer->isVisible() || viewer->visibility() == QWindow::Minimized) {
        return;
    }
    // Hidden, never destroyed: the tabs and the window's place survive the capture. A hidden
    // window does not keep the process running, so the open tabs do, until it is shown again.
    if (m_documents->rowCount() > 0) {
        m_worksetLocker = std::make_unique<QEventLoopLocker>();
    }
    viewer->hide();
}

void SpectacleCore::requestAllDone()
{
    // Tabs opened in the window outlive a one-off command-line or D-Bus request; they stay as the
    // user left them, hidden or not. Without a window, tabs only carried a headless capture.
    if (ViewerWindow::instance() && m_documents->rowCount() > 0) {
        return;
    }
    Q_EMIT allDone();
}

void SpectacleCore::quitAfterExport(quint64 exportedSession, quint64 exportedRevision)
{
    // A completed export cannot answer a close prompt, interrupt a capture or settle a
    // different tab's pending property edit. Explicit tab exports already flushed their edits.
    if (m_closeRequest || m_pendingDocument || m_viewerEditPending) {
        return;
    }
    for (int index = 0; index < m_documents->rowCount(); ++index) {
        const auto session = m_documents->at(index);
        // Only the exported tab, exactly as it was exported, may be closed unsaved.
        const bool exported = exportedSession && session->sessionId() == exportedSession && session->revision() == exportedRevision;
        if (session->document()->transformActive() || (session->dirty() && !exported)) {
            // A live preview was not part of the exported pixels, even at the same revision.
            return;
        }
    }
    while (m_documents->rowCount() > 0) {
        removeSession(m_documents->at(0));
    }
    m_quitApproved = true;
    m_worksetLocker.reset();
    deleteWindows();
}

void SpectacleCore::leaveVideoMode()
{
    // Unlike setVideoMode(false), never starts a new screenshot.
    if (m_videoMode) {
        m_videoMode = false;
        Q_EMIT videoModeChanged(false);
    }
}

void SpectacleCore::showErrorMessage(const QString &message)
{
    qWarning().noquote() << message;

    // Inside the main window errors are inline; a modal box would stack over the editor.
    if ((m_startMode == StartMode::Gui || m_startMode == StartMode::DBus) && ViewerWindow::instance()) {
        InlineMessageModel::instance()->push(InlineMessageModel::Error, message);
    } else if (m_startMode == StartMode::Gui || m_startMode == StartMode::DBus) {
        KMessageBox::error(nullptr, message);
    }
}

void SpectacleCore::showViewerIfGuiMode(bool minimized, std::optional<QPointF> anchor)
{
    if (m_startMode != StartMode::Gui || !m_returnToViewer) {
        return;
    }
    const bool created = !ViewerWindow::instance();
    initViewerWindow(ViewerWindow::Viewer);
    auto viewer = ViewerWindow::instance();
    if (created && anchor) {
        // A new window opens on the screen that holds the capture; one already on screen stays put.
        if (auto screen = QGuiApplication::screenAt(anchor->toPoint())) {
            const QRect available = screen->availableGeometry();
            viewer->setScreen(screen);
            const QSize size = viewer->size().boundedTo(available.size());
            viewer->setPosition(available.center() - QPoint(size.width() / 2, size.height() / 2));
#if WITH_X11
            if (KWindowSystem::isPlatformX11()) {
                // Qt keeps an X11 screen's top-left in device pixels and scales only its size.
                xcb_atom_t desktopAtom = XCB_ATOM_NONE;
                if (const auto desktop = shownDesktopAt(screen->geometry().topLeft(), desktopAtom)) {
                    xcb_change_property(QX11Info::connection(), XCB_PROP_MODE_REPLACE, viewer->winId(), desktopAtom, XCB_ATOM_CARDINAL, 32, 1, &*desktop);
                }
            }
#endif
        }
    }
    if (minimized) {
        viewer->showMinimized();
    } else {
        // The viewer is reused across captures, so it may still carry the
        // minimized state the opt-in hide-during-capture path left behind.
        viewer->unminimize();
        viewer->requestActivate();
    }
}

void SpectacleCore::doNotify(ScreenCapture type, const ExportManager::Actions &actions, const QUrl &saveUrl)
{
    if (m_cliOptions[CommandLineOptions::NoNotify]) {
        return;
    }

    // ensure program stays alive until the notification finishes.
    if (!m_eventLoopLocker) {
        m_eventLoopLocker = std::make_unique<QEventLoopLocker>();
    }

    KNotification *notification = nullptr;
    QString title;
    // Use nullptr as the notification parent to prevent them from disappearing from history.
    if (type == ScreenCapture::Screenshot) {
        notification = new KNotification(u"newScreenshotSaved"_s, KNotification::CloseOnTimeout, nullptr);
        title = CaptureModeModel::captureModeLabel(toCaptureMode(m_lastGrabMode));
    } else {
        notification = new KNotification(u"recordingSaved"_s, KNotification::CloseOnTimeout, nullptr);
        title = RecordingModeModel::recordingModeLabel(m_lastRecordingMode);
    }
    notification->setTitle(title);

    notifications.append(notification);

    // a speaking message is prettier than a URL, special case for copy image/location to clipboard and the default pictures location
    const QString &saveDirPath = saveUrl.adjusted(QUrl::RemoveFilename | QUrl::StripTrailingSlash).path();
    const QString &saveFileName = saveUrl.fileName();

    using Action = ExportManager::Action;
    if (type == ScreenCapture::Screenshot) {
        if (actions & Action::AnySave && !saveFileName.isEmpty()) {
            if (m_overlayExport && !m_overlayExport->indexError.isEmpty()) {
                notification->setText(i18nc("@info", "Saved %1, but could not add it to history: %2", saveUrl.toDisplayString(), m_overlayExport->indexError));
            } else if (actions & Action::CopyPath) {
                notification->setText(i18nc("%1 is the filename, %2 the path to the save location",
                                            "A screenshot was saved as '%1' to '%2' and the file path of the screenshot has been saved to your clipboard.",
                                            saveFileName,
                                            saveDirPath));
            } else if (saveDirPath == QStandardPaths::writableLocation(QStandardPaths::PicturesLocation)) {
                notification->setText(i18nc("%1 is the filename", "A screenshot was saved as '%1' to your Pictures folder.", saveFileName));
            } else {
                notification->setText(
                    i18nc("%1 is the filename, %2 the path to the save location", "A screenshot was saved as '%1' to '%2'.", saveFileName, saveDirPath));
            }
        } else if (actions & Action::CopyImage) {
            notification->setText(i18n("A screenshot was saved to your clipboard."));
        }
    } else if (type == ScreenCapture::Recording && actions & Action::AnySave && !saveFileName.isEmpty()) {
        if (actions & Action::CopyPath) {
            notification->setText(i18nc("%1 is the filename, %2 the path to the save location",
                                        "A recording was saved as '%1' to '%2' and the file path of the recording has been saved to your clipboard.",
                                        saveFileName,
                                        saveDirPath));
        } else if (saveDirPath == QStandardPaths::writableLocation(QStandardPaths::MoviesLocation)) {
            notification->setText(i18nc("%1 is the filename", "A recording was saved as '%1' to your Videos folder.", saveFileName));
        } else {
            notification->setText(
                i18nc("%1 is the filename, %2 the path to the save location", "A recording was saved as '%1' to '%2'.", saveFileName, saveDirPath));
        }
    }

    if (!saveUrl.isEmpty()) {
        notification->setUrls({saveUrl});

        auto open = [notification, saveUrl]() {
            auto job = new KIO::OpenUrlJob(saveUrl);
            job->setStartupId(notification->xdgActivationToken().toUtf8());
            job->start();
        };
        auto defaultAction = notification->addDefaultAction(i18nc("Open the screenshot we just saved", "Open"));
        connect(defaultAction, &KNotificationAction::activated, this, open);

        if (type == ScreenCapture::Screenshot) {
            auto annotate = [saveUrl]() {
                QProcess newInstance;
                newInstance.setProgram(QCoreApplication::applicationFilePath());
                newInstance.setArguments({CommandLineOptions::toArgument(CommandLineOptions::self()->newInstance),
                                          CommandLineOptions::toArgument(CommandLineOptions::self()->editExisting),
                                          saveUrl.toLocalFile()});
                newInstance.startDetached();
            };
            auto annotateAction = notification->addAction(i18n("Annotate"));
            connect(annotateAction, &KNotificationAction::activated, this, annotate);
        }
    }

    auto onExpired = [this, notification] {
        notifications.removeOne(static_cast<KNotification *>(notification));
        // When there are no more notifications running, we can remove the loop locker.
        if (notifications.empty() && m_eventLoopLocker) {
            QTimer::singleShot(250, this, [this] {
                m_eventLoopLocker.reset();
            });
        }
    };
    connect(notification, &QObject::destroyed, this, onExpired);
    // BUG: https://bugs.kde.org/show_bug.cgi?id=503838
    // We can't call KNotification::close or else the notifications will be removed from history.
    // 10 seconds is roughly the expected default duration.
    QTimer::singleShot(10000, notification, onExpired);

    notification->sendEvent();
}

ExportManager::Actions SpectacleCore::autoExportActions() const
{
    using Action = ExportManager::Action;
    using Option = CommandLineOptions::Option;
    bool save = (m_startMode != StartMode::Gui && m_cliOptions[Option::Output]) || m_videoMode;
    bool copyImage = m_cliOptions[Option::CopyImage] && !m_videoMode;
    bool copyPath = m_cliOptions[Option::CopyPath];
    ExportManager::Actions actions;
    if (m_startMode != StartMode::Background) {
        save |= Settings::autoSaveImage();
        copyImage |= Settings::clipboardGroup() == Settings::PostScreenshotCopyImage && !m_videoMode;
        copyPath |= Settings::clipboardGroup() == Settings::PostScreenshotCopyLocation;
    }
    if (m_startMode == StartMode::Gui) {
        actions.setFlag(Action::Save, save);
        actions.setFlag(Action::CopyImage, copyImage);
    } else {
        // In background and dbus mode, ensure that either save or copy image is enabled.
        actions.setFlag(Action::Save, save || !copyImage);
        actions.setFlag(Action::CopyImage, !actions.testFlag(Action::Save) || copyImage);
    }
    actions.setFlag(Action::CopyPath, actions.testFlag(Action::Save) && copyPath);
    return actions;
}

ImagePlatform::GrabMode SpectacleCore::toGrabMode(CaptureModeModel::CaptureMode captureMode, bool transientOnly) const
{
    using GrabMode = ImagePlatform::GrabMode;
    using CaptureMode = CaptureModeModel::CaptureMode;
    const auto &supportedGrabModes = m_imagePlatform->supportedGrabModes();
    if (captureMode == CaptureMode::CurrentScreen && supportedGrabModes.testFlag(ImagePlatform::CurrentScreen)) {
        return GrabMode::CurrentScreen;
    } else if (captureMode == CaptureMode::ActiveWindow && supportedGrabModes.testFlag(ImagePlatform::ActiveWindow)) {
        return GrabMode::ActiveWindow;
    } else if (captureMode == CaptureMode::WindowUnderCursor && supportedGrabModes.testFlag(ImagePlatform::WindowUnderCursor)) {
        // TODO: Improve API for transientOnly or make it obsolete.
        if (transientOnly || !supportedGrabModes.testFlag(ImagePlatform::TransientWithParent)) {
            return GrabMode::WindowUnderCursor;
        } else {
            return GrabMode::TransientWithParent;
        }
    } else if (captureMode == CaptureMode::RectangularRegion && supportedGrabModes.testFlag(ImagePlatform::PerScreenImageNative)) {
        return GrabMode::PerScreenImageNative;
    } else if (captureMode == CaptureMode::AllScreensScaled && supportedGrabModes.testFlag(ImagePlatform::AllScreensScaled)) {
        return GrabMode::AllScreensScaled;
    } else if (supportedGrabModes.testFlag(ImagePlatform::AllScreens)) { // default if supported
        return GrabMode::AllScreens;
    } else {
        return GrabMode::NoGrabModes;
    }
}

CaptureModeModel::CaptureMode SpectacleCore::toCaptureMode(ImagePlatform::GrabMode grabMode) const
{
    using GrabMode = ImagePlatform::GrabMode;
    using CaptureMode = CaptureModeModel::CaptureMode;
    if (grabMode == GrabMode::CurrentScreen) {
        return CaptureMode::CurrentScreen;
    } else if (grabMode == GrabMode::ActiveWindow) {
        return CaptureMode::ActiveWindow;
    } else if (grabMode == GrabMode::WindowUnderCursor) {
        return CaptureMode::WindowUnderCursor;
    } else if (grabMode == GrabMode::PerScreenImageNative) {
        return CaptureMode::RectangularRegion;
    } else if (grabMode == GrabMode::AllScreensScaled) {
        return CaptureMode::AllScreensScaled;
    } else {
        if (m_imagePlatform->supportedGrabModes().testFlag(ImagePlatform::CurrentScreen)) {
            return CaptureMode::AllScreens;
        } else {
            return CaptureMode::FullScreen;
        }
    }
}

bool SpectacleCore::isGuiNull() const
{
    return SpectacleWindow::instances().isEmpty();
}

void SpectacleCore::initGuiNoScreenshot()
{
    // Opening the window replaces a pending delayed capture or overlay, which must not fire later.
    if (protectAnnotatedOverlay()) {
        return;
    }
    if (!m_grabInFlight && !m_recordingStarting) {
        retireCapture();
    }
    setHistoryVisible(true);
    initViewerWindow(ViewerWindow::Viewer);
    ViewerWindow::instance()->setVisible(true);
    returnFocusToViewer();
}

QQmlEngine *SpectacleCore::getQmlEngine()
{
    if (m_engine == nullptr) {
        m_engine = std::make_unique<QQmlEngine>(this);
        m_engine->rootContext()->setContextObject(new KLocalizedQmlContext(m_engine.get()));
        m_engine->addImageProvider(u"historythumbnail"_s, new HistoryThumbnailProvider(m_historyStore.get()));
        m_engine->addImageProvider(u"voidtile"_s, new VoidTileProvider);
        m_engine->addImageProvider(u"historypreview"_s, new HistoryPreviewProvider(m_historyPreview));
    }
    return m_engine.get();
}

void SpectacleCore::initCaptureWindows(CaptureWindow::Mode mode)
{
    if (mode == CaptureWindow::Video) {
        // A visible viewer would end up inside the recording; it is hidden, keeping its tabs.
        hideViewerForCapture();
    }
    deleteCaptureWindows();

    // Allow the window to be transparent. Used for video recording UI.
    // It has to be set before creating the window.
    QQuickWindow::setDefaultAlphaBuffer(true);

    auto engine = getQmlEngine();
    const auto screens = qApp->screens();
    // The document starts at the capture's global origin, which is negative left of or above the primary screen.
    const QPointF origin = mode == CaptureWindow::Image && m_pendingDocument ? m_pendingMetadata.origin : QPointF();
    for (auto *screen : screens) {
        const auto screenRect = Geometry::mapFromPlatformRect(screen->geometry(), screen->devicePixelRatio());
        // Don't show windows for screens that don't have an image.
        auto document = annotationDocument();
        if (!m_videoMode && document && !document->canvasRect().isEmpty() && !ImageMetaData::documentRect(screenRect, origin).intersects(document->canvasRect())) {
            continue;
        }
        m_captureWindows.emplace_back(CaptureWindow::makeUnique(mode, screen, engine, origin));
    }
    ++m_overlayId;
    m_overlayGeneration = m_captureGeneration;
}

void SpectacleCore::initViewerWindow(ViewerWindow::Mode mode)
{
    // always switch to gui mode when a viewer window is used.
    m_startMode = SpectacleCore::StartMode::Gui;
    m_returnToViewer = true;
    deleteCaptureWindows();

    // Reuse a viewer that is already up. Recreating it makes the window manager
    // re-place the new window, which loses the position the user put it in.
    if (m_viewerWindow && m_viewerWindow->mode() == mode) {
        return;
    }
    m_viewerWindow.reset();

    // Transparency isn't needed for this window.
    QQuickWindow::setDefaultAlphaBuffer(false);

    m_viewerWindow = ViewerWindow::makeUnique(mode, getQmlEngine());
    // A visible viewer keeps the process alive on its own; whichever path shows it releases the
    // lock that held hidden tabs (see acceptCapture).
    connect(m_viewerWindow.get(), &QWindow::visibleChanged, this, [this](bool visible) {
        if (visible) {
            // A visible viewer keeps the process alive on its own.
            m_worksetLocker.reset();
            m_quitApproved = false;
        } else if (!m_quitApproved && m_documents->rowCount() > 0 && !m_worksetLocker) {
            // Hidden with tabs open (a capture, or the window manager): the tabs keep the
            // process running, so a notification timing out cannot end it.
            m_worksetLocker = std::make_unique<QEventLoopLocker>();
        }
    });
    if (m_viewerWindow->isVisible()) {
        m_worksetLocker.reset();
    }
    // A tab opened before the window existed set its title on no window.
    updateWindowTitle();
}

void SpectacleCore::deleteCaptureWindows()
{
    m_captureWindows.clear();
    ++m_overlayId;
}

void SpectacleCore::deleteWindows()
{
    m_viewerWindow.reset();
    m_captureWindows.clear();
    ++m_overlayId;
}

void SpectacleCore::unityLauncherUpdate(const QVariantMap &properties) const
{
    QDBusMessage message = QDBusMessage::createSignal(u"/io/github/psychedelicshayna/spectacular"_s, u"com.canonical.Unity.LauncherEntry"_s, u"Update"_s);
    message.setArguments({QApplication::desktopFileName(), properties});
    QDBusConnection::sessionBus().send(message);
}

void SpectacleCore::startRecording(VideoPlatform::RecordingMode mode, bool withPointer)
{
    // A finished recording that is still being encoded counts as busy as well: the platform
    // reports it as not recording, but cannot start another one yet.
    const bool rendering = m_videoPlatform->recordingState() == VideoPlatform::RecordingState::Rendering;
    if (m_videoPlatform->isRecording() || rendering || m_recordingStarting || mode == VideoPlatform::NoRecordingModes) {
        if (m_recordingStarting || rendering) {
            InlineMessageModel::instance()->push(InlineMessageModel::Error, i18nc("@info", "A recording is already starting or being saved."));
        }
        return;
    }
    // As for screenshots: the editor's recording controls may not discard the overlay's drawings.
    if (!focusIsInOverlay() && protectAnnotatedOverlay()) {
        return;
    }
    // A previous recording's file must not stay actionable while this one is pending.
    setCurrentVideo({});
    if (!CaptureWindow::instances().empty()) {
        SpectacleWindow::setVisibilityForCaptureWindows(QWindow::Hidden);
        if (mode != VideoPlatform::Region) {
            m_returnToViewer = true;
        }
    }
    m_lastRecordingMode = mode;
    setCurrentVideo({});
    setVideoMode(true);
    const auto &output = m_outputUrl.isLocalFile() ? videoOutputUrl() : QUrl();
    m_recordingStarting = true;
    m_videoPlatform->startRecording(output, mode, {}, withPointer);
}

void SpectacleCore::finishRecording()
{
    Q_ASSERT(m_videoPlatform->isRecording());
    m_videoPlatform->finishRecording();
}

bool SpectacleCore::videoMode() const
{
    return m_videoMode;
}

void SpectacleCore::setVideoMode(bool videoMode)
{
    if (videoMode == m_videoMode) {
        return;
    }
    InlineMessageModel::instance()->clear();
    m_videoMode = videoMode;
    if (!videoMode && (!annotationDocument() || annotationDocument()->canvasRect().isEmpty())) {
        // Change this if there ends up being a way to toggle video mode outside of rectangle capture mode.
        takeNewScreenshot(ImagePlatform::PerScreenImageNative, 0, Settings::includePointer(), Settings::includeDecorations(), Settings::includeShadow());
    }
    Q_EMIT videoModeChanged(videoMode);
}

QUrl SpectacleCore::currentVideo() const
{
    return m_currentVideo;
}

void SpectacleCore::setCurrentVideo(const QUrl &currentVideo)
{
    if (currentVideo == m_currentVideo) {
        return;
    }
    m_currentVideo = currentVideo;
    Q_EMIT currentVideoChanged(currentVideo);
}

QUrl SpectacleCore::videoOutputUrl() const
{
    return VideoPlatform::formatForPath(m_outputUrl.path()) != VideoPlatform::NoFormat ? m_outputUrl : QUrl();
}

QString SpectacleCore::recordedTime() const
{
    return timeFromMilliseconds(m_videoPlatform->recordedTime());
}

QString SpectacleCore::timeFromMilliseconds(qint64 milliseconds) const
{
    KFormat::DurationFormatOptions options = KFormat::DefaultDuration;
    if (milliseconds < 1000.0 * 60.0 * 60.0) {
        options |= KFormat::FoldHours;
    }
    return KFormat().formatDuration(milliseconds, options);
}

void SpectacleCore::activateAction(const QString &actionName, const QVariant &parameter)
{
    Q_UNUSED(parameter)
    if (m_grabInFlight || m_recordingStarting) {
        qWarning() << "Ignoring a shortcut while a screenshot or recording is starting";
        return;
    }
    if (m_videoPlatform->isRecording()) {
        // BUG: https://bugs.kde.org/show_bug.cgi?id=481471
        // TODO: find a way to support screenshot shortcuts while recording?
        finishRecording();
        return;
    }
    if (protectAnnotatedOverlay()) {
        return;
    }
    beginCaptureRequest();
    m_startMode = StartMode::DBus;
    const auto capture = [this](CaptureModeModel::CaptureMode mode) {
        // A screenshot shortcut follows the rules of a request from the editor when there is one, as a
        // direct D-Bus call does: Enter opens the capture there, Copy and Save leave the windows as
        // they were. Without an editor it stays a headless capture.
        if (ViewerWindow::instance()) {
            m_startMode = StartMode::Gui;
        }
        takeNewScreenshot(toGrabMode(mode, Settings::transientOnly()), 0, Settings::includePointer(), Settings::includeDecorations(), Settings::includeShadow());
    };
    if (actionName == ShortcutActions::self()->fullScreenAction()->objectName()) {
        capture(CaptureModeModel::AllScreens);
    } else if (actionName == ShortcutActions::self()->currentScreenAction()->objectName()) {
        capture(CaptureModeModel::CurrentScreen);
    } else if (actionName == ShortcutActions::self()->activeWindowAction()->objectName()) {
        capture(CaptureModeModel::ActiveWindow);
    } else if (actionName == ShortcutActions::self()->windowUnderCursorAction()->objectName()) {
        capture(CaptureModeModel::WindowUnderCursor);
    } else if (actionName == ShortcutActions::self()->regionAction()->objectName()) {
        capture(CaptureModeModel::RectangularRegion);
    } else if (actionName == ShortcutActions::self()->recordRegionAction()->objectName()) {
        startRecording(VideoPlatform::Region);
    } else if (actionName == ShortcutActions::self()->recordScreenAction()->objectName()) {
        startRecording(VideoPlatform::Screen);
    } else if (actionName == ShortcutActions::self()->recordWindowAction()->objectName()) {
        startRecording(VideoPlatform::Window);
    } else if (actionName == ShortcutActions::self()->openWithoutScreenshotAction()->objectName()) {
        initGuiNoScreenshot();
    }
}

#include "moc_SpectacleCore.cpp"
