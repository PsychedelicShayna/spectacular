/* This file is part of Spectacle, the KDE screenshot utility
 * SPDX-FileCopyrightText: 2015 Boudhayan Gupta <bgupta@kde.org>
 * SPDX-FileCopyrightText: 2019 David Redondo <kde@david-redondo.de>
 * SPDX-FileCopyrightText: 2020 Ahmad Samir <a.samirh78@gmail.com>
 * SPDX-FileCopyrightText: 2022 Noah Davis <noahadvs@gmail.com>
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#include "SpectacleWindow.h"

#include "ExportManager.h"
#include "Geometry.h"
#include "Gui/CaptureWindow.h"
#include "Gui/ExportMenu.h"
#include "Gui/HelpMenu.h"
#include "Gui/SettingsDialog/SettingsDialog.h"
#include "Gui/WidgetWindowUtils.h"
#include "SpectacleCore.h"

#include <QApplication>
#include <QColorDialog>
#include <QFontDialog>
#include <QPointer>

using namespace Qt::StringLiterals;
using G = Geometry;

namespace
{
// A transform session is a preview the user can still cancel. Anything written to disk
// has to carry what the user sees, so an open session is committed before saving.
void commitActiveTransform()
{
    auto core = SpectacleCore::instance();
    if (core->viewerSubjectIsHistory()) {
        return;
    }
    // exportTarget() renders the tab, not a pending capture in another window.
    auto session = core->currentSession();
    if (auto document = session ? session->document() : nullptr; document && document->transformActive()) {
        document->commitSelectionTransform();
    }
}

// The overlay edits a pending capture even when the viewer behind it is read-only.
AnnotationDocument *editableDocument(SpectacleWindow *window)
{
    auto core = SpectacleCore::instance();
    if (!window->isVisible() || core->videoMode()) {
        return nullptr;
    }
    auto document = core->annotationDocument();
    if (qobject_cast<CaptureWindow *>(window)) {
        return document;
    }
    auto session = core->currentSession();
    if (window != ViewerWindow::instance() || core->historyVisible() || !session || session->document() != document) {
        return nullptr;
    }
    return document;
}

enum class EditTarget { Canvas, ToolOrSelection };

template<typename Dialog, typename Value, typename Apply>
void bindEditDialog(SpectacleWindow *window, AnnotationDocument *document, Dialog *dialog, void (Dialog::*selected)(const Value &), EditTarget target, Apply apply)
{
    dialog->setAttribute(Qt::WA_DeleteOnClose);
    setWidgetTransientParent(dialog, window);
    if (window->flags().testFlag(Qt::WindowStaysOnTopHint)) {
        dialog->setWindowFlag(Qt::WindowStaysOnTopHint);
    }

    // Consume the connection before applying the choice: committing a property can
    // itself rebind the selected item, which must not reject an accepted dialog.
    const auto result = QObject::connect(dialog, selected, window, [window, origin = QPointer(document), apply](const Value &value) {
        if (origin && origin == editableDocument(window)) {
            apply(value);
        }
    }, Qt::SingleShotConnection);
    const auto retire = [dialog, result] {
        if (QObject::disconnect(result)) {
            dialog->reject();
        }
    };

    auto core = SpectacleCore::instance();
    QObject::connect(window, &QObject::destroyed, dialog, &QDialog::reject);
    QObject::connect(window, &QWindow::visibleChanged, dialog, retire);
    QObject::connect(document, &QObject::destroyed, dialog, retire);
    QObject::connect(core, &SpectacleCore::currentSessionChanged, dialog, [core, document, retire] {
        if (core->annotationDocument() != document) {
            retire();
        }
    });
    QObject::connect(core, &SpectacleCore::videoModeChanged, dialog, retire);
    if (window == ViewerWindow::instance()) {
        QObject::connect(core, &SpectacleCore::historyVisibleChanged, dialog, retire);
    }
    if (target == EditTarget::ToolOrSelection) {
        QObject::connect(document->tool(), &AnnotationTool::typeChanged, dialog, retire);
        QObject::connect(document, &AnnotationDocument::selectionChanged, dialog, retire);
        QObject::connect(document->selectedItemWrapper(), &SelectedItemWrapper::selectedItemChanged, dialog, retire);
    }
}

// Font and colour edits target the selected object when the user is editing it,
// and the tool's defaults otherwise.
bool prepareSelectionEdit(AnnotationDocument *document)
{
    auto tool = document->tool();
    auto wrapper = document->selectedItemWrapper();
    const bool selection = tool->type() == AnnotationTool::SelectTool
        || (tool->type() == AnnotationTool::TextTool && wrapper->options().testFlag(AnnotationTool::TextOption));
    // Flush a pending text/property edit before installing the rebind guard.
    // Otherwise its debounce timer can dismiss the newly opened dialog.
    if (selection && !document->transformActive()) {
        wrapper->commitChanges();
    }
    return selection;
}

bool isColorOption(int option)
{
    return option == AnnotationTool::StrokeOption || option == AnnotationTool::FillOption || option == AnnotationTool::FontOption;
}

template<typename Target>
QColor colorOf(const Target *target, int option)
{
    if (option == AnnotationTool::StrokeOption) {
        return target->strokeColor();
    }
    if (option == AnnotationTool::FillOption) {
        return target->fillColor();
    }
    return target->fontColor();
}

template<typename Target>
void setColorOf(Target *target, int option, const QColor &color)
{
    if (option == AnnotationTool::StrokeOption) {
        target->setStrokeColor(color);
    } else if (option == AnnotationTool::FillOption) {
        target->setFillColor(color);
    } else {
        target->setFontColor(color);
    }
}
}

QList<SpectacleWindow *> SpectacleWindow::s_spectacleWindowInstances = {};
bool SpectacleWindow::s_synchronizingVisibility = false;
bool SpectacleWindow::s_synchronizingTitle = false;
SpectacleWindow::TitlePreset SpectacleWindow::s_lastTitlePreset = Default;
QString SpectacleWindow::s_previousTitle = QGuiApplication::applicationDisplayName();

SpectacleWindow::SpectacleWindow(QQmlEngine *engine, QWindow *parent)
    : QQuickView(engine, parent)
    , m_context(new QQmlContext(engine->rootContext(), this))
{
    s_spectacleWindowInstances.append(this);

    connect(engine, &QQmlEngine::quit, QCoreApplication::instance(), &QCoreApplication::quit, Qt::QueuedConnection);
    connect(this, &QQuickView::statusChanged, this, [](QQuickView::Status status) {
        if (status == QQuickView::Error) {
            QCoreApplication::quit();
        }
    });
    connect(this, &SpectacleWindow::xChanged, this, &SpectacleWindow::logicalXChanged);
    connect(this, &SpectacleWindow::yChanged, this, &SpectacleWindow::logicalYChanged);

    setTextRenderType(QQuickWindow::NativeTextRendering);

    // set up QML
    setResizeMode(QQuickView::SizeRootObjectToView);
    m_context->setContextProperty(u"contextWindow"_s, this);
}

SpectacleWindow::~SpectacleWindow()
{
    s_spectacleWindowInstances.removeOne(this);
}

qreal SpectacleWindow::logicalX() const
{
    return G::mapFromPlatformValue(x(), devicePixelRatio());
}

qreal SpectacleWindow::logicalY() const
{
    return G::mapFromPlatformValue(y(), devicePixelRatio());
}

void SpectacleWindow::unminimize()
{
    setVisible(true);
    setWindowStates(windowStates().setFlag(Qt::WindowMinimized, false));
}

QList<SpectacleWindow *> SpectacleWindow::instances()
{
    return s_spectacleWindowInstances;
}

void SpectacleWindow::setVisibilityForAll(QWindow::Visibility visibility)
{
    if (s_synchronizingVisibility || s_spectacleWindowInstances.isEmpty()) {
        return;
    }
    s_synchronizingVisibility = true;
    for (auto window : std::as_const(s_spectacleWindowInstances)) {
        window->setVisibility(visibility);
    }
    s_synchronizingVisibility = false;
}

void SpectacleWindow::setVisibilityForCaptureWindows(QWindow::Visibility visibility)
{
    const auto captureWindows = CaptureWindow::instances();
    if (s_synchronizingVisibility || captureWindows.isEmpty()) {
        return;
    }
    s_synchronizingVisibility = true;
    for (auto window : captureWindows) {
        window->setVisibility(visibility);
    }
    s_synchronizingVisibility = false;
}

void SpectacleWindow::setTitleForAll(TitlePreset preset, const QString &fileName)
{
    setTitleForWindows(s_spectacleWindowInstances, preset, fileName, true);
}

void SpectacleWindow::setTitleForCaptureWindows(TitlePreset preset, const QString &fileName)
{
    const auto captureWindows = CaptureWindow::instances();
    QList<SpectacleWindow *> windows;
    windows.reserve(captureWindows.size());
    for (auto window : captureWindows) {
        windows.append(window);
    }
    setTitleForWindows(windows, preset, fileName, false);
}

void SpectacleWindow::setTitleForWindows(const QList<SpectacleWindow *> &windows, TitlePreset preset, const QString &fileName, bool updateBookkeeping)
{
    if (s_synchronizingTitle || windows.isEmpty()) {
        return;
    }
    s_synchronizingTitle = true;

    QString newTitle = titlePresetString(preset, fileName);

    if (!newTitle.isEmpty()) {
        if (updateBookkeeping) {
            if (s_lastTitlePreset != TitlePreset::Timer) {
                s_previousTitle = windows.constFirst()->title();
            }
            s_lastTitlePreset = preset;
        }

        for (auto window : windows) {
            window->setTitle(newTitle);
        }
    }

    s_synchronizingTitle = false;
}

void SpectacleWindow::closeAll()
{
    // counting down should prevent invalid memory access
    for (int i = s_spectacleWindowInstances.count() - 1; i >= 0; --i) {
        s_spectacleWindowInstances[i]->close();
    }
}

qreal SpectacleWindow::dprRound(qreal value) const
{
    return G::dprRound(value, devicePixelRatio());
}

QPointF SpectacleWindow::dprRound(const QPointF &point) const
{
    return G::dprRound(point, devicePixelRatio());
}

qreal SpectacleWindow::dprCeil(qreal value) const
{
    return G::dprCeil(value, devicePixelRatio());
}

qreal SpectacleWindow::dprFloor(qreal value) const
{
    return G::dprFloor(value, devicePixelRatio());
}

QString SpectacleWindow::baseFileName(const QUrl &url) const
{
    return url.fileName();
}

QString SpectacleWindow::titlePresetString(TitlePreset preset, const QString &fileName)
{
    if (preset == TitlePreset::Timer) {
        return i18ncp("@title:window", "%1 second", "%1 seconds", qCeil(SpectacleCore::instance()->captureTimeRemaining() / 1000.0));
    } else if (preset == TitlePreset::Unsaved) {
        return i18nc("@title:window Unsaved Screenshot", "Unsaved") + u"*"_s;
    } else if (preset == TitlePreset::Saved && !fileName.isEmpty()) {
        return fileName;
    } else if (preset == TitlePreset::Modified && !fileName.isEmpty()) {
        return fileName + u"*"_s;
    } else if (preset == TitlePreset::Previous && !s_previousTitle.isEmpty()) {
        return s_previousTitle;
    }
    return QGuiApplication::applicationDisplayName();
}

void SpectacleWindow::deleter(SpectacleWindow *window)
{
    s_spectacleWindowInstances.removeOne(window);
    window->deleteLater();
}

void SpectacleWindow::setSource(const QUrl &source, const QVariantMap &initialProperties)
{
    if (source.isEmpty()) {
        m_component.reset(nullptr);
        QQuickView::setSource(source);
        return;
    }

    m_component.reset(new QQmlComponent(engine(), source, this));
    auto *component = m_component.get();

    // Content is published once, when the component reaches a terminal state. The
    // asynchronous path owns copies of its inputs because the caller's are gone by then.
    auto publish = [this, component, source, initialProperties]() {
        QObject *object = nullptr;
        if (component->isReady()) {
            object = initialProperties.isEmpty() ? component->create(m_context.get())
                                                 : component->createWithInitialProperties(initialProperties, m_context.get());
        }
        setContent(source, component, object);
    };

    if (component->isLoading()) {
        connect(component, &QQmlComponent::statusChanged, this, [this, component, publish](QQmlComponent::Status status) {
            if (status == QQmlComponent::Loading || component != m_component.get()) {
                return;
            }
            disconnect(component, &QQmlComponent::statusChanged, this, nullptr);
            publish();
        });
        return;
    }
    publish();
}

bool SpectacleWindow::hasCompletedVideo()
{
    auto core = SpectacleCore::instance();
    const auto state = core->videoPlatform()->recordingState();
    return core->videoMode() && !core->currentVideo().isEmpty() && state != VideoPlatform::RecordingState::Recording
        && state != VideoPlatform::RecordingState::Rendering;
}

void SpectacleWindow::save()
{
    auto core = SpectacleCore::instance();
    // A previewed history file is already on disk and unedited; Save would only re-encode it
    // in place. Save As asks for an explicit destination instead. A tab shown in viewer mode
    // saves to its own file as in the editor.
    if (core->videoMode() || (core->historyVisible() && core->viewerSubjectIsHistory())) {
        return;
    }
    commitActiveTransform();
    ExportManager::instance()->exportImage(core->exportTarget(), ExportManager::Save | ExportManager::UserAction, core->outputUrl());
}

void SpectacleWindow::saveAs()
{
    auto core = SpectacleCore::instance();
    if (core->videoMode()) {
        if (hasCompletedVideo()) {
            ExportManager::instance()->exportVideo(ExportManager::SaveAs | ExportManager::UserAction, core->currentVideo());
        }
        return;
    }
    if (!core->viewerSubjectAvailable()) {
        return;
    }
    commitActiveTransform();
    ExportManager::instance()->exportImage(core->exportTarget(), ExportManager::SaveAs | ExportManager::UserAction);
}

void SpectacleWindow::copyImage()
{
    auto core = SpectacleCore::instance();
    if (core->videoMode() || !core->viewerSubjectAvailable()) {
        return;
    }
    ExportManager::instance()->exportImage(core->exportTarget(), ExportManager::CopyImage | ExportManager::UserAction);
}

void SpectacleWindow::copyLocation()
{
    auto core = SpectacleCore::instance();
    if (core->videoMode()) {
        if (hasCompletedVideo()) {
            ExportManager::instance()->exportVideo(ExportManager::CopyPath | ExportManager::UserAction, core->currentVideo());
        }
        return;
    }
    if (!core->viewerSubjectAvailable()) {
        return;
    }
    ExportManager::instance()->exportImage(core->exportTarget(), ExportManager::CopyPath | ExportManager::UserAction);
}

void SpectacleWindow::showPrintDialog()
{
    auto core = SpectacleCore::instance();
    if (this == ViewerWindow::instance() && (core->videoMode() || !core->viewerSubjectAvailable())) {
        return;
    }
    ExportMenu::instance()->openPrintDialog();
}

void SpectacleWindow::showPreferencesDialog()
{
    SettingsDialog::openPage(SettingsDialog::Page::General, this);
}

void SpectacleWindow::showShortcutsSettings()
{
    SettingsDialog::openPage(SettingsDialog::Page::Shortcuts, this);
}

void SpectacleWindow::showAboutDialog()
{
    HelpMenu::instance()->showAboutApplication(this);
}

void SpectacleWindow::showFontDialog()
{
    auto document = editableDocument(this);
    if (!document) {
        return;
    }
    auto tool = document->tool();
    auto wrapper = document->selectedItemWrapper();
    const bool selection = prepareSelectionEdit(document);
    auto dialog = new QFontDialog(selection ? wrapper->font() : tool->font());
    bindEditDialog(this, document, dialog, &QFontDialog::fontSelected, EditTarget::ToolOrSelection, [tool, wrapper, selection](const QFont &font) {
        QFont newFont = font;
        // Copied from stripRegularStyleName() in KFontChooserDialog.
        // For more details see:
        // https://bugreports.qt.io/browse/QTBUG-63792
        // https://bugs.kde.org/show_bug.cgi?id=378523
        if (newFont.weight() == QFont::Normal
            && (newFont.styleName() == "Regular"_L1 || newFont.styleName() == "Normal"_L1 || newFont.styleName() == "Book"_L1
                || newFont.styleName() == "Roman"_L1)) {
            newFont.setStyleName(QString());
        }
        if (tool->type() != AnnotationTool::SelectTool) {
            tool->setFont(newFont);
        }
        if (selection) {
            wrapper->setFont(newFont);
            wrapper->commitChanges();
        }
    });

    // BUG https://bugs.kde.org/show_bug.cgi?id=478155:
    // Workaround modal font dialog being unusable.
    // This should probably be fixed in the plasma-integration.
    dialog->setModal(false);
    dialog->show();
}

void SpectacleWindow::showColorDialog(int option)
{
    if (!isColorOption(option)) {
        qmlWarning(this) << "invalid option argument";
        return;
    }
    auto document = editableDocument(this);
    if (!document) {
        return;
    }
    auto tool = document->tool();
    auto wrapper = document->selectedItemWrapper();
    const bool selection = prepareSelectionEdit(document);
    auto dialog = new QColorDialog(selection ? colorOf(wrapper, option) : colorOf(tool, option));
    dialog->setOption(QColorDialog::ShowAlphaChannel);
    bindEditDialog(this, document, dialog, &QColorDialog::colorSelected, EditTarget::ToolOrSelection, [tool, wrapper, selection, option](const QColor &color) {
        if (tool->type() != AnnotationTool::SelectTool) {
            setColorOf(tool, option, color);
        }
        if (selection) {
            setColorOf(wrapper, option, color);
            wrapper->commitChanges();
        }
    });

    dialog->open();
}

void SpectacleWindow::showCanvasColorDialog()
{
    auto document = editableDocument(this);
    if (!document) {
        return;
    }

    auto dialog = new QColorDialog(document->canvasBackground());
    dialog->setOption(QColorDialog::ShowAlphaChannel);
    bindEditDialog(this, document, dialog, &QColorDialog::colorSelected, EditTarget::Canvas, [document](const QColor &color) {
        document->setCanvasBackground(color);
    });
    dialog->open();
}

void SpectacleWindow::mousePressEvent(QMouseEvent *event)
{
    m_pressedButtons = event->buttons();
    // QMenus need to be closed by hand when used from QML, see plasma-workspace/shellcorona.cpp
    if (auto popup = QApplication::activePopupWidget()) {
        popup->close();
        event->accept();
    } else {
        QQuickView::mousePressEvent(event);
    }
}

void SpectacleWindow::mouseReleaseEvent(QMouseEvent *event)
{
    m_pressedButtons = {};
    QQuickView::mouseReleaseEvent(event);
}

void SpectacleWindow::keyPressEvent(QKeyEvent *event)
{
    // Events need to be processed normally first for events to reach items
    QQuickView::keyPressEvent(event);
    if (event->isAccepted()) {
        return;
    }
    m_pressedKeys = event->key() | event->modifiers();
}

void SpectacleWindow::keyReleaseEvent(QKeyEvent *event)
{
    // Events need to be processed normally first for events to reach items
    QQuickView::keyReleaseEvent(event);
    if (event->isAccepted()) {
        return;
    }
    // Cancel defaults to Escape in QPlatformTheme.
    // Handling this here fixes https://bugs.kde.org/show_bug.cgi?id=428478
    if ((event->matches(QKeySequence::Quit) || event->matches(QKeySequence::Close) || event->matches(QKeySequence::Cancel))
        // We need to check if these were pressed previously or else pressing escape
        // in a dialog will quit spectacle when you release the escape key.
        && m_pressedKeys == (event->key() | event->modifiers())) {
        event->accept();
        auto spectacleCore = SpectacleCore::instance();
        spectacleCore->cancelScreenshot();
    } else if (event->matches(QKeySequence::Preferences)) {
        event->accept();
        showPreferencesDialog();
    } else if (event->matches(QKeySequence::New)) {
        event->accept();
        SpectacleCore::instance()->takeNewScreenshot();
    } else if (event->matches(QKeySequence::HelpContents)) {
        event->accept();
        HelpMenu::instance()->showAppHelp();
    }
    m_pressedKeys = {};
}

bool SpectacleWindow::event(QEvent *event)
{
    if (event->type() == QEvent::DevicePixelRatioChange) {
        Q_EMIT devicePixelRatioChanged();
    }
    return QQuickView::event(event);
}

#include "moc_SpectacleWindow.cpp"
