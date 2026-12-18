/* This file is part of Spectacle, the KDE screenshot utility
 * SPDX-FileCopyrightText: 2015 Boudhayan Gupta <bgupta@kde.org>
 * SPDX-FileCopyrightText: 2019 David Redondo <kde@david-redondo.de>
 * SPDX-FileCopyrightText: 2022 Noah Davis <noahadvs@gmail.com>
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#include "ViewerWindow.h"

#include "Config.h"
#include "ExportHooks.h"
#include "ExportManager.h"
#include "Gui/ExportHandover.h"
#include "Gui/ExportMenu.h"
#include "InlineMessageModel.h"
#include "SpectacleCore.h"

#include <KSharedConfig>
#include <KUrlMimeData>
#include <QScreen>
#include <KWindowConfig>
#include <Kirigami/Platform/Units>

#include <QApplication>
#include <QClipboard>
#include <QDrag>
#include <QDropEvent>
#include <QFile>
#include <QFileInfo>
#include <QMimeData>
#include <QQuickImageProvider>
#include <QShortcut>

using namespace Qt::StringLiterals;

namespace
{
// Only requested synchronously, on the GUI thread. Unlike a viewport grab, the composition
// never contains selection or transform handles, and it is prepared exactly as Copy and
// Save prepare it, so its size and 100 % zoom describe the exported pixels.
class TabPreviewProvider final : public QQuickImageProvider
{
public:
    TabPreviewProvider()
        : QQuickImageProvider(QQuickImageProvider::Image)
    {
    }

    QImage requestImage(const QString &, QSize *size, const QSize &) override
    {
        // The current tab, never a pending capture that an open overlay is still editing.
        const auto session = SpectacleCore::instance()->currentSession();
        const QImage image = session ? ExportManager::exportedImage(session->renderImage()) : QImage();
        if (size) {
            *size = image.size();
        }
        return image;
    }
};
}

ViewerWindow *ViewerWindow::s_viewerWindowInstance = nullptr;

ViewerWindow::ViewerWindow(Mode mode, QQmlEngine *engine, QWindow *parent)
    : SpectacleWindow(engine, parent)
    , m_mode(mode)
{
    s_viewerWindowInstance = this;

    // Set up shortcuts. We won't need to access these again and the memory will be managed by Qt.
    // Image exports need an image to act on: an empty viewer, or one showing a recording, ignores
    // them instead of acting on a tab that is not on screen. Save As also saves a recording.
    const auto whenImage = [this](void (ViewerWindow::*action)(), bool videoToo) {
        return [this, action, videoToo] {
            auto core = SpectacleCore::instance();
            if (core->videoMode() ? videoToo : core->viewerSubjectAvailable()) {
                (this->*action)();
            }
        };
    };
    new QShortcut(QKeySequence::Save, this, this, [this] {
        auto core = SpectacleCore::instance();
        if (!core->videoMode() && core->currentSession() && !(core->historyVisible() && core->viewerSubjectIsHistory())) {
            save();
        }
    });
    new QShortcut(QKeySequence::SaveAs, this, this, whenImage(&ViewerWindow::saveAs, true));
    new QShortcut(QKeySequence::Copy, this, this, whenImage(&ViewerWindow::copyImage, false));
    new QShortcut(QKeySequence::Print, this, this, whenImage(&ViewerWindow::showPrintDialog, false));
    // Closing a tab and quitting share the core's one close path, which asks about unsaved work.
    new QShortcut(QKeySequence::Close, this, this, [] {
        auto core = SpectacleCore::instance();
        if (auto session = core->currentSession(); session && !core->videoMode()) {
            core->requestCloseSession(session->sessionId());
        }
    });
    new QShortcut(QKeySequence::Quit, this, this, [] {
        SpectacleCore::instance()->requestQuit();
    });

    m_context->setContextObject(this); // Must be before QML is initialized

    connect(ExportMenu::instance(), &ExportMenu::imageShared, this, [this](int error, const QString &message) {
        if (error == 1 || status() != QQuickView::Ready) {
            // error == 1 means the user cancelled the sharing
            return;
        }

        if (error) {
            auto text = i18nc("@info, %1 is the error message", "There was a problem sharing the image: %1", message);
            InlineMessageModel::instance()->push(InlineMessageModel::Error, text);
        } else {
            auto text = i18nc("@info", "The shared image link (<a href=\"%1\">%1</a>) has been copied to the clipboard.", message);
            InlineMessageModel::instance()->push(InlineMessageModel::Shared, text);
            if (!message.isEmpty()) {
                QApplication::clipboard()->setText(message);
            }
        }
    });

    // set up QML
    setResizeMode(QQuickView::SizeRootObjectToView);
    setMode(mode); // sets source and other stuff based on mode.
    m_oldWindowStates = windowStates();

    // Restore window state from config (only for Viewer mode - the screenshot viewer window)
    if (mode == Viewer) {
        KConfigGroup configGroup(KSharedConfig::openConfig(), u"ViewerWindow"_s);
        const QSize unsized = size();
        KWindowConfig::restoreWindowSize(this, configGroup);
        if (size() == unsized && screen()) {
            // Nothing saved yet: open at a workable size, not at the minimum.
            resize((screen()->availableGeometry().size() * 2 / 3).expandedTo(minimumSize()));
        }
    }
}

ViewerWindow::~ViewerWindow()
{
    if (s_viewerWindowInstance == this) {
        s_viewerWindowInstance = nullptr;
    }
}

ViewerWindow::UniquePointer ViewerWindow::makeUnique(Mode mode, QQmlEngine *engine, QWindow *parent)
{
    return UniquePointer(new ViewerWindow(mode, engine, parent), [](ViewerWindow *window) {
        // Messages belong to the viewer that is current. A viewer that has already been
        // replaced must not wipe feedback its successor has posted in the meantime.
        if (s_viewerWindowInstance == window) {
            s_viewerWindowInstance = nullptr;
            InlineMessageModel::instance()->clear();
        }
        deleter(window);
    });
}

ViewerWindow *ViewerWindow::instance()
{
    return s_viewerWindowInstance;
}

void ViewerWindow::setMode(ViewerWindow::Mode mode)
{
    if (mode == Dialog) {
        setBackgroundColorRole(QPalette::Window);
        QVariantMap initialProperties = {// Set the parent in initialProperties to avoid having
                                         // the parent and window be null in Component.onCompleted
                                         {u"parent"_s, QVariant::fromValue(contentItem())}};
        setSource(QUrl("%1/Gui/DialogPage.qml"_L1.arg(SPECTACLE_QML_PATH)), initialProperties);
        auto rootItem = rootObject();
        if (!rootItem) {
            return;
        }
        const QSize implicitSize = {qRound(rootItem->implicitWidth()), qRound(rootItem->implicitHeight())};
        setMinimumSize(implicitSize);
        setMaximumSize(implicitSize);
        connect(rootItem, &QQuickItem::implicitWidthChanged, this, [this]() {
            int implicitWidth = qRound(rootObject()->implicitWidth());
            setMinimumWidth(implicitWidth);
            setMaximumWidth(implicitWidth);
        });
        connect(rootItem, &QQuickItem::implicitHeightChanged, this, [this]() {
            int implicitHeight = qRound(rootObject()->implicitHeight());
            setMinimumHeight(implicitHeight);
            setMaximumHeight(implicitHeight);
        });
    } else if (mode == Viewer) {
        if (!engine()->imageProvider(u"tabpreview"_s)) {
            engine()->addImageProvider(u"tabpreview"_s, new TabPreviewProvider);
        }
        setBackgroundColorRole(QPalette::Base);
        QVariantMap initialProperties = {// Set the parent in initialProperties to avoid having
                                         // the parent and window be null in Component.onCompleted
                                         {u"parent"_s, QVariant::fromValue(contentItem())}};
        setSource(QUrl("%1/Gui/ViewerPage.qml"_L1.arg(SPECTACLE_QML_PATH)), initialProperties);
        auto rootItem = rootObject();
        if (!rootItem) {
            return;
        }
        updateMinimumSize();
        connect(rootItem, SIGNAL(minimumWidthChanged()), this, SLOT(updateMinimumSize()));
        connect(rootItem, SIGNAL(minimumHeightChanged()), this, SLOT(updateMinimumSize()));
    }
}

void ViewerWindow::updateColor()
{
    setColor(qGuiApp->palette().color(m_backgroundColorRole));
}

void ViewerWindow::setBackgroundColorRole(QPalette::ColorRole role)
{
    m_backgroundColorRole = role;
    updateColor();
}

void ViewerWindow::updateMinimumSize()
{
    if (auto rootItem = rootObject()) {
        const QSize size = {qRound(rootItem->property("minimumWidth").toReal()), qRound(rootItem->property("minimumHeight").toReal())};
        // Resizing should be automatic, but sometimes a manual resizing is needed
        // to fix window sizing/graphical glitches after a minimum size change.
        if (size.width() > width()) {
            setWidth(size.width());
        }
        if (size.height() > height()) {
            setHeight(size.height());
        }
        setMinimumSize(size);
    }
}

void ViewerWindow::startDrag()
{
    if (m_mode == Dialog) {
        return;
    }

    auto core = SpectacleCore::instance();
    if (core->videoMode()) {
        if (hasCompletedVideo()) {
            dragFile(core->currentVideo(), DragKind::Video, true);
        }
        return;
    }

    // The subject as shown: the active tab's composition, or the decoded revision of the
    // previewed history file, which may differ from the file if it changed on disk since.
    const auto target = core->exportTarget();
    if (target.image.isNull()) {
        return;
    }
    // The subject's own file is handed over only while it still holds exactly the pixels
    // shown. Otherwise, and always from the editor, the composition is staged as a PNG that
    // lives as long as the drag.
    const auto file = ExportHandover::stage(target, core->historyVisible());
    if (!file.url.isEmpty()) {
        dragFile(file.url, DragKind::Image, true, file.pixels);
    }
}

void ViewerWindow::startHistoryDrag(const QUrl &url)
{
    if (m_mode == Dialog || !url.isLocalFile() || !QFileInfo(url.toLocalFile()).isFile()) {
        return;
    }
    dragFile(url, DragKind::Image, false);
}

void ViewerWindow::dragFile(const QUrl &url, DragKind kind, bool shownImage, const QImage &pixels)
{
    if (!url.isValid()) {
        return;
    }

    // The image data is the pixels the file holds: a caller that already compared or wrote
    // them passes them in; otherwise they are read from the file being handed over. A
    // recording may live at a remote URL; it is handed over without being read.
    const bool video = kind == DragKind::Video;
    QImage image = pixels;
    if (!video && image.isNull()) {
        if (!url.isLocalFile()) {
            return;
        }
        QString error;
        image = ExportHandover::readExactFile(url.toLocalFile(), &error);
        if (image.isNull()) {
            InlineMessageModel::instance()->push(InlineMessageModel::Error,
                                                 i18nc("@info", "Could not read %1 to drag it: %2", url.toLocalFile(), error));
            return;
        }
    }

    auto mimeData = new QMimeData;
    mimeData->setUrls({url});
    if (!video) {
        mimeData->setImageData(image);
    }
    mimeData->setData(u"application/x-kde-suggestedfilename"_s, QFile::encodeName(url.fileName()));
    // The canvas refuses its own image back: an aborted drag must not paste it into itself.
    if (shownImage) {
        mimeData->setData(u"application/x-spectacular-shown-image"_s, QByteArrayLiteral("1"));
    }
    KUrlMimeData::exportUrlsToPortal(mimeData);

    auto dragHandler = new QDrag(this);
    dragHandler->setMimeData(mimeData);

    if (video) {
        auto units = engine()->singletonInstance<Kirigami::Platform::Units *>("org.kde.kirigami.platform", "Units");
        auto iconSize = units->iconSizes()->large();
        dragHandler->setPixmap(QIcon::fromTheme(u"video-x-generic"_s).pixmap(iconSize, iconSize));
    } else {
        const auto preview = image.width() > 256 || image.height() > 256 ? image.scaled(256, 256, Qt::KeepAspectRatio, Qt::SmoothTransformation) : image;
        dragHandler->setPixmap(QPixmap::fromImage(preview));
    }
    dragHandler->exec(Qt::CopyAction);
}

QVariantList ViewerWindow::historyHooks() const
{
    // Read on every opening, so hooks edited in the settings appear at once.
    QVariantList result;
    const auto hooks = ExportHookStore::enabledHooks();
    result.reserve(hooks.size());
    for (const auto &hook : hooks) {
        result.append(QVariantMap{{u"id"_s, hook.id}, {u"name"_s, hook.name}, {u"icon"_s, hook.iconName}});
    }
    return result;
}

bool ViewerWindow::event(QEvent *event)
{
    if (event->type() == QEvent::ApplicationPaletteChange) {
        updateColor();
    }
    if (event->type() == QEvent::Drop) {
        m_dropModifiers = static_cast<QDropEvent *>(event)->modifiers();
    }
    if (m_mode == Viewer && event->type() == QEvent::Close && !SpectacleCore::instance()->quitApproved()) {
        // The window closes only once every tab is saved or discarded; the core closes it then.
        event->ignore();
        SpectacleCore::instance()->requestQuit();
        return true;
    }
    // Save window state when the window closes
    if (m_mode == Viewer && (event->type() == QEvent::Hide || event->type() == QEvent::Close)) {
        KConfigGroup configGroup(KSharedConfig::openConfig(), u"ViewerWindow"_s);
        KWindowConfig::saveWindowSize(this, configGroup);
    }
    return SpectacleWindow::event(event);
}

void ViewerWindow::resizeEvent(QResizeEvent *event)
{
    SpectacleWindow::resizeEvent(event);
    if (auto rootItem = rootObject()) {
        // sometimes rootObject size doesn't keep up with the window size
        rootItem->setSize(this->size());
    }
}

#include "moc_ViewerWindow.cpp"
