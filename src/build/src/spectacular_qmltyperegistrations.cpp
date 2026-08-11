/****************************************************************************
** Generated QML type registration code
**
** WARNING! All changes made in this file will be lost!
*****************************************************************************/

#include <QtQml/qqml.h>
#include <QtQml/qqmlmoduleregistration.h>

#if __has_include(<CaptureModeModel.h>)
#include <CaptureModeModel.h>
#endif
#if __has_include(<DocumentSession.h>)
#include <DocumentSession.h>
#endif
#if __has_include(<ExportMenu.h>)
#include <ExportMenu.h>
#endif
#if __has_include(<Geometry.h>)
#include <Geometry.h>
#endif
#if __has_include(<HelpMenu.h>)
#include <HelpMenu.h>
#endif
#if __has_include(<HooksMenu.h>)
#include <HooksMenu.h>
#endif
#if __has_include(<ImagePlatform.h>)
#include <ImagePlatform.h>
#endif
#if __has_include(<InlineMessageModel.h>)
#include <InlineMessageModel.h>
#endif
#if __has_include(<OptionsMenu.h>)
#include <OptionsMenu.h>
#endif
#if __has_include(<RecordingModeMenu.h>)
#include <RecordingModeMenu.h>
#endif
#if __has_include(<RecordingModeModel.h>)
#include <RecordingModeModel.h>
#endif
#if __has_include(<ScreenshotModeMenu.h>)
#include <ScreenshotModeMenu.h>
#endif
#if __has_include(<Selection.h>)
#include <Selection.h>
#endif
#if __has_include(<SelectionEditor.h>)
#include <SelectionEditor.h>
#endif
#if __has_include(<SpectacleCore.h>)
#include <SpectacleCore.h>
#endif
#if __has_include(<TextContextMenu.h>)
#include <TextContextMenu.h>
#endif
#if __has_include(<VideoFormatModel.h>)
#include <VideoFormatModel.h>
#endif
#if __has_include(<VideoPlatform.h>)
#include <VideoPlatform.h>
#endif
#if __has_include(<settings.h>)
#include <settings.h>
#endif

#if !defined(QT_STATIC)
#define Q_QMLTYPE_EXPORT Q_DECL_EXPORT
#else
#define Q_QMLTYPE_EXPORT
#endif
Q_QMLTYPE_EXPORT void qml_register_types_io_github_psychedelicshayna_spectacular()
{
    qmlRegisterModule("io.github.psychedelicshayna.spectacular", 254, 0);
    QT_WARNING_PUSH QT_WARNING_DISABLE_DEPRECATED qmlRegisterTypesAndRevisions<CaptureModeModel>("io.github.psychedelicshayna.spectacular", 254);
    qmlRegisterAnonymousType<QAbstractItemModel, 254>("io.github.psychedelicshayna.spectacular", 254);
    qmlRegisterEnum<CaptureModeModel::CaptureMode>("CaptureModeModel::CaptureMode");
    qmlRegisterTypesAndRevisions<DocumentSession>("io.github.psychedelicshayna.spectacular", 254);
    qmlRegisterEnum<DocumentSession::DocumentOrigin>("DocumentSession::DocumentOrigin");
    qmlRegisterTypesAndRevisions<DocumentSessionModel>("io.github.psychedelicshayna.spectacular", 254);
    qmlRegisterEnum<DocumentSessionModel::Role>("DocumentSessionModel::Role");
    qmlRegisterTypesAndRevisions<ExportMenu>("io.github.psychedelicshayna.spectacular", 254);
    qmlRegisterTypesAndRevisions<Geometry>("io.github.psychedelicshayna.spectacular", 254);
    qmlRegisterTypesAndRevisions<HelpMenu>("io.github.psychedelicshayna.spectacular", 254);
    qmlRegisterTypesAndRevisions<HooksMenu>("io.github.psychedelicshayna.spectacular", 254);
    qmlRegisterTypesAndRevisions<ImagePlatform>("io.github.psychedelicshayna.spectacular", 254);
    qmlRegisterEnum<ImagePlatform::GrabModes>("ImagePlatform::GrabModes");
    qmlRegisterEnum<ImagePlatform::GrabMode>("ImagePlatform::GrabMode");
    qmlRegisterEnum<ImagePlatform::ShutterModes>("ImagePlatform::ShutterModes");
    qmlRegisterEnum<ImagePlatform::ShutterMode>("ImagePlatform::ShutterMode");
    qmlRegisterTypesAndRevisions<InlineMessageModel>("io.github.psychedelicshayna.spectacular", 254);
    qmlRegisterEnum<InlineMessageModel::CustomRoles>("InlineMessageModel::CustomRoles");
    qmlRegisterEnum<InlineMessageModel::InlineMessageType>("InlineMessageModel::InlineMessageType");
    QMetaType::fromType<KConfigSkeleton *>().id();
    QMetaType::fromType<KCoreConfigSkeleton *>().id();
    qmlRegisterEnum<KCoreConfigSkeleton::DisambiguateConstructor>("KCoreConfigSkeleton::DisambiguateConstructor");
    qmlRegisterTypesAndRevisions<OptionsMenu>("io.github.psychedelicshayna.spectacular", 254);
    QMetaType::fromType<QMenu *>().id();
    QMetaType::fromType<QWidget *>().id();
    qmlRegisterTypesAndRevisions<RecordingModeMenu>("io.github.psychedelicshayna.spectacular", 254);
    qmlRegisterTypesAndRevisions<RecordingModeModel>("io.github.psychedelicshayna.spectacular", 254);
    qmlRegisterTypesAndRevisions<ScreenshotModeMenu>("io.github.psychedelicshayna.spectacular", 254);
    qmlRegisterTypesAndRevisions<Selection>("io.github.psychedelicshayna.spectacular", 254);
    qmlRegisterTypesAndRevisions<SelectionEditor>("io.github.psychedelicshayna.spectacular", 254);
    qmlRegisterEnum<SelectionEditor::Location>("SelectionEditor::Location");
    qmlRegisterEnum<SelectionEditor::Scope>("SelectionEditor::Scope");
    qmlRegisterTypesAndRevisions<Settings>("io.github.psychedelicshayna.spectacular", 254);
    qmlRegisterEnum<Settings::EnumLaunchAction>("Settings::EnumLaunchAction");
    qmlRegisterEnum<Settings::EnumPrintKeyRunningAction>("Settings::EnumPrintKeyRunningAction");
    qmlRegisterEnum<Settings::EnumClipboardGroup>("Settings::EnumClipboardGroup");
    qmlRegisterEnum<Settings::EnumShowMagnifier>("Settings::EnumShowMagnifier");
    qmlRegisterEnum<Settings::EnumRememberSelectionRect>("Settings::EnumRememberSelectionRect");
    qmlRegisterTypesAndRevisions<SpectacleCore>("io.github.psychedelicshayna.spectacular", 254);
    QMetaType::fromType<SpectacleMenu *>().id();
    qmlRegisterTypesAndRevisions<TextContextMenu>("io.github.psychedelicshayna.spectacular", 254);
    qmlRegisterTypesAndRevisions<VideoFormatModel>("io.github.psychedelicshayna.spectacular", 254);
    qmlRegisterTypesAndRevisions<VideoPlatform>("io.github.psychedelicshayna.spectacular", 254);
    qmlRegisterEnum<VideoPlatform::RecordingMode>("VideoPlatform::RecordingMode");
    qmlRegisterEnum<VideoPlatform::RecordingState>("VideoPlatform::RecordingState");
    qmlRegisterEnum<VideoPlatform::Format>("VideoPlatform::Format");
    QT_WARNING_POP
    qmlRegisterModule("io.github.psychedelicshayna.spectacular", 254, 254);
}

static const QQmlModuleRegistration iogithubpsychedelicshaynaspectacularRegistration("io.github.psychedelicshayna.spectacular",
                                                                                     qml_register_types_io_github_psychedelicshayna_spectacular);
