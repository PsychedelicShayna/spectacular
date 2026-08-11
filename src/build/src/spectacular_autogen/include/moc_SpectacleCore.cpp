/****************************************************************************
** Meta object code from reading C++ file 'SpectacleCore.h'
**
** Created by: The Qt Meta Object Compiler version 69 (Qt 6.11.1)
**
** WARNING! All changes made in this file will be lost!
*****************************************************************************/

#include "../../../../SpectacleCore.h"
#include <QtCore/qmetatype.h>

#include <QtCore/qtmochelpers.h>

#include <memory>

#include <QtCore/qxptype_traits.h>
#if !defined(Q_MOC_OUTPUT_REVISION)
#error "The header file 'SpectacleCore.h' doesn't include <QObject>."
#elif Q_MOC_OUTPUT_REVISION != 69
#error "This file was generated using the moc from 6.11.1. It"
#error "cannot be used with the include files from this version of Qt."
#error "(The moc has changed too much.)"
#endif

#ifndef Q_CONSTINIT
#define Q_CONSTINIT
#endif

QT_WARNING_PUSH
QT_WARNING_DISABLE_DEPRECATED
QT_WARNING_DISABLE_GCC("-Wuseless-cast")
namespace
{
struct qt_meta_tag_ZN13SpectacleCoreE_t {
};
} // unnamed namespace

template<>
constexpr inline auto SpectacleCore::qt_create_metaobjectdata<qt_meta_tag_ZN13SpectacleCoreE_t>()
{
    namespace QMC = QtMocConstants;
    QtMocHelpers::StringRefStorage qt_stringData{"SpectacleCore",
                                                 "QML.Element",
                                                 "auto",
                                                 "QML.Singleton",
                                                 "true",
                                                 "currentSessionChanged",
                                                 "",
                                                 "historyVisibleChanged",
                                                 "screenCaptureUrlChanged",
                                                 "captureTimeRemainingChanged",
                                                 "captureProgressChanged",
                                                 "allDone",
                                                 "dbusScreenshotFailed",
                                                 "message",
                                                 "dbusRecordingFailed",
                                                 "videoModeChanged",
                                                 "videoMode",
                                                 "currentVideoChanged",
                                                 "QUrl",
                                                 "currentVideo",
                                                 "recordedTimeChanged",
                                                 "ocrStatusChanged",
                                                 "activate",
                                                 "arguments",
                                                 "workingDirectory",
                                                 "takeNewScreenshot",
                                                 "captureMode",
                                                 "timeout",
                                                 "includePointer",
                                                 "includeDecorations",
                                                 "includeShadow",
                                                 "cancelScreenshot",
                                                 "showErrorMessage",
                                                 "saveAndCloseSession",
                                                 "index",
                                                 "ocrAvailableLanguages",
                                                 "QVariantMap",
                                                 "startOcrExtraction",
                                                 "languageCode",
                                                 "openImage",
                                                 "url",
                                                 "createBlankCanvas",
                                                 "width",
                                                 "height",
                                                 "QColor",
                                                 "background",
                                                 "pasteImage",
                                                 "QPointF",
                                                 "center",
                                                 "QSizeF",
                                                 "visibleViewport",
                                                 "insertImage",
                                                 "pasteEmbedded",
                                                 "embedImageFile",
                                                 "closeSession",
                                                 "discard",
                                                 "openSelectedHistory",
                                                 "startRecording",
                                                 "VideoPlatform::RecordingMode",
                                                 "mode",
                                                 "withPointer",
                                                 "finishRecording",
                                                 "timeFromMilliseconds",
                                                 "milliseconds",
                                                 "imagePlatform",
                                                 "ImagePlatform*",
                                                 "videoPlatform",
                                                 "VideoPlatform*",
                                                 "screenCaptureUrl",
                                                 "captureTimeRemaining",
                                                 "captureProgress",
                                                 "recordedTime",
                                                 "documents",
                                                 "DocumentSessionModel*",
                                                 "currentSession",
                                                 "DocumentSession*",
                                                 "currentSessionIndex",
                                                 "annotationDocument",
                                                 "AnnotationDocument*",
                                                 "history",
                                                 "HistoryModel*",
                                                 "historyVisible",
                                                 "ocrAvailable",
                                                 "ocrStatus",
                                                 "OcrManager::OcrStatus"};

    QtMocHelpers::UintData qt_methods{
        // Signal 'currentSessionChanged'
        QtMocHelpers::SignalData<void()>(5, 6, QMC::AccessPublic, QMetaType::Void),
        // Signal 'historyVisibleChanged'
        QtMocHelpers::SignalData<void()>(7, 6, QMC::AccessPublic, QMetaType::Void),
        // Signal 'screenCaptureUrlChanged'
        QtMocHelpers::SignalData<void()>(8, 6, QMC::AccessPublic, QMetaType::Void),
        // Signal 'captureTimeRemainingChanged'
        QtMocHelpers::SignalData<void()>(9, 6, QMC::AccessPublic, QMetaType::Void),
        // Signal 'captureProgressChanged'
        QtMocHelpers::SignalData<void()>(10, 6, QMC::AccessPublic, QMetaType::Void),
        // Signal 'allDone'
        QtMocHelpers::SignalData<void()>(11, 6, QMC::AccessPublic, QMetaType::Void),
        // Signal 'dbusScreenshotFailed'
        QtMocHelpers::SignalData<void(const QString &)>(12,
                                                        6,
                                                        QMC::AccessPublic,
                                                        QMetaType::Void,
                                                        {{
                                                            {QMetaType::QString, 13},
                                                        }}),
        // Signal 'dbusRecordingFailed'
        QtMocHelpers::SignalData<void(const QString &)>(14,
                                                        6,
                                                        QMC::AccessPublic,
                                                        QMetaType::Void,
                                                        {{
                                                            {QMetaType::QString, 13},
                                                        }}),
        // Signal 'videoModeChanged'
        QtMocHelpers::SignalData<void(bool)>(15,
                                             6,
                                             QMC::AccessPublic,
                                             QMetaType::Void,
                                             {{
                                                 {QMetaType::Bool, 16},
                                             }}),
        // Signal 'currentVideoChanged'
        QtMocHelpers::SignalData<void(const QUrl &)>(17,
                                                     6,
                                                     QMC::AccessPublic,
                                                     QMetaType::Void,
                                                     {{
                                                         {0x80000000 | 18, 19},
                                                     }}),
        // Signal 'recordedTimeChanged'
        QtMocHelpers::SignalData<void()>(20, 6, QMC::AccessPublic, QMetaType::Void),
        // Signal 'ocrStatusChanged'
        QtMocHelpers::SignalData<void()>(21, 6, QMC::AccessPublic, QMetaType::Void),
        // Slot 'activate'
        QtMocHelpers::SlotData<void(const QStringList &, const QString &)>(22,
                                                                           6,
                                                                           QMC::AccessPublic,
                                                                           QMetaType::Void,
                                                                           {{
                                                                               {QMetaType::QStringList, 23},
                                                                               {QMetaType::QString, 24},
                                                                           }}),
        // Slot 'takeNewScreenshot'
        QtMocHelpers::SlotData<void(int, int, bool, bool, bool)>(25,
                                                                 6,
                                                                 QMC::AccessPublic,
                                                                 QMetaType::Void,
                                                                 {{
                                                                     {QMetaType::Int, 26},
                                                                     {QMetaType::Int, 27},
                                                                     {QMetaType::Bool, 28},
                                                                     {QMetaType::Bool, 29},
                                                                     {QMetaType::Bool, 30},
                                                                 }}),
        // Slot 'takeNewScreenshot'
        QtMocHelpers::SlotData<void(int, int, bool, bool)>(25,
                                                           6,
                                                           QMC::AccessPublic | QMC::MethodCloned,
                                                           QMetaType::Void,
                                                           {{
                                                               {QMetaType::Int, 26},
                                                               {QMetaType::Int, 27},
                                                               {QMetaType::Bool, 28},
                                                               {QMetaType::Bool, 29},
                                                           }}),
        // Slot 'takeNewScreenshot'
        QtMocHelpers::SlotData<void(int, int, bool)>(25,
                                                     6,
                                                     QMC::AccessPublic | QMC::MethodCloned,
                                                     QMetaType::Void,
                                                     {{
                                                         {QMetaType::Int, 26},
                                                         {QMetaType::Int, 27},
                                                         {QMetaType::Bool, 28},
                                                     }}),
        // Slot 'takeNewScreenshot'
        QtMocHelpers::SlotData<void(int, int)>(25,
                                               6,
                                               QMC::AccessPublic | QMC::MethodCloned,
                                               QMetaType::Void,
                                               {{
                                                   {QMetaType::Int, 26},
                                                   {QMetaType::Int, 27},
                                               }}),
        // Slot 'takeNewScreenshot'
        QtMocHelpers::SlotData<void(int)>(25,
                                          6,
                                          QMC::AccessPublic | QMC::MethodCloned,
                                          QMetaType::Void,
                                          {{
                                              {QMetaType::Int, 26},
                                          }}),
        // Slot 'takeNewScreenshot'
        QtMocHelpers::SlotData<void()>(25, 6, QMC::AccessPublic | QMC::MethodCloned, QMetaType::Void),
        // Slot 'cancelScreenshot'
        QtMocHelpers::SlotData<void()>(31, 6, QMC::AccessPublic, QMetaType::Void),
        // Slot 'showErrorMessage'
        QtMocHelpers::SlotData<void(const QString &)>(32,
                                                      6,
                                                      QMC::AccessPublic,
                                                      QMetaType::Void,
                                                      {{
                                                          {QMetaType::QString, 13},
                                                      }}),
        // Method 'saveAndCloseSession'
        QtMocHelpers::MethodData<void(int)>(33,
                                            6,
                                            QMC::AccessPublic,
                                            QMetaType::Void,
                                            {{
                                                {QMetaType::Int, 34},
                                            }}),
        // Method 'ocrAvailableLanguages'
        QtMocHelpers::MethodData<QVariantMap() const>(35, 6, QMC::AccessPublic, 0x80000000 | 36),
        // Method 'startOcrExtraction'
        QtMocHelpers::MethodData<bool(const QString &)>(37,
                                                        6,
                                                        QMC::AccessPublic,
                                                        QMetaType::Bool,
                                                        {{
                                                            {QMetaType::QString, 38},
                                                        }}),
        // Method 'startOcrExtraction'
        QtMocHelpers::MethodData<bool()>(37, 6, QMC::AccessPublic | QMC::MethodCloned, QMetaType::Bool),
        // Method 'openImage'
        QtMocHelpers::MethodData<bool(const QUrl &)>(39,
                                                     6,
                                                     QMC::AccessPublic,
                                                     QMetaType::Bool,
                                                     {{
                                                         {0x80000000 | 18, 40},
                                                     }}),
        // Method 'createBlankCanvas'
        QtMocHelpers::MethodData<bool(int, int, const QColor &)>(41,
                                                                 6,
                                                                 QMC::AccessPublic,
                                                                 QMetaType::Bool,
                                                                 {{
                                                                     {QMetaType::Int, 42},
                                                                     {QMetaType::Int, 43},
                                                                     {0x80000000 | 44, 45},
                                                                 }}),
        // Method 'pasteImage'
        QtMocHelpers::MethodData<bool(const QPointF &, const QSizeF &)>(46,
                                                                        6,
                                                                        QMC::AccessPublic,
                                                                        QMetaType::Bool,
                                                                        {{
                                                                            {0x80000000 | 47, 48},
                                                                            {0x80000000 | 49, 50},
                                                                        }}),
        // Method 'insertImage'
        QtMocHelpers::MethodData<bool(const QUrl &, const QPointF &, const QSizeF &)>(51,
                                                                                      6,
                                                                                      QMC::AccessPublic,
                                                                                      QMetaType::Bool,
                                                                                      {{
                                                                                          {0x80000000 | 18, 40},
                                                                                          {0x80000000 | 47, 48},
                                                                                          {0x80000000 | 49, 50},
                                                                                      }}),
        // Method 'pasteEmbedded'
        QtMocHelpers::MethodData<bool(const QPointF &, const QSizeF &)>(52,
                                                                        6,
                                                                        QMC::AccessPublic,
                                                                        QMetaType::Bool,
                                                                        {{
                                                                            {0x80000000 | 47, 48},
                                                                            {0x80000000 | 49, 50},
                                                                        }}),
        // Method 'embedImageFile'
        QtMocHelpers::MethodData<bool(const QUrl &, const QPointF &, const QSizeF &)>(53,
                                                                                      6,
                                                                                      QMC::AccessPublic,
                                                                                      QMetaType::Bool,
                                                                                      {{
                                                                                          {0x80000000 | 18, 40},
                                                                                          {0x80000000 | 47, 48},
                                                                                          {0x80000000 | 49, 50},
                                                                                      }}),
        // Method 'closeSession'
        QtMocHelpers::MethodData<bool(int, bool)>(54,
                                                  6,
                                                  QMC::AccessPublic,
                                                  QMetaType::Bool,
                                                  {{
                                                      {QMetaType::Int, 34},
                                                      {QMetaType::Bool, 55},
                                                  }}),
        // Method 'closeSession'
        QtMocHelpers::MethodData<bool(int)>(54,
                                            6,
                                            QMC::AccessPublic | QMC::MethodCloned,
                                            QMetaType::Bool,
                                            {{
                                                {QMetaType::Int, 34},
                                            }}),
        // Method 'openSelectedHistory'
        QtMocHelpers::MethodData<bool()>(56, 6, QMC::AccessPublic, QMetaType::Bool),
        // Method 'startRecording'
        QtMocHelpers::MethodData<void(VideoPlatform::RecordingMode, bool)>(57,
                                                                           6,
                                                                           QMC::AccessPublic,
                                                                           QMetaType::Void,
                                                                           {{
                                                                               {0x80000000 | 58, 59},
                                                                               {QMetaType::Bool, 60},
                                                                           }}),
        // Method 'startRecording'
        QtMocHelpers::MethodData<void(VideoPlatform::RecordingMode)>(57,
                                                                     6,
                                                                     QMC::AccessPublic | QMC::MethodCloned,
                                                                     QMetaType::Void,
                                                                     {{
                                                                         {0x80000000 | 58, 59},
                                                                     }}),
        // Method 'finishRecording'
        QtMocHelpers::MethodData<void()>(61, 6, QMC::AccessPublic, QMetaType::Void),
        // Method 'timeFromMilliseconds'
        QtMocHelpers::MethodData<QString(qint64) const>(62,
                                                        6,
                                                        QMC::AccessPublic,
                                                        QMetaType::QString,
                                                        {{
                                                            {QMetaType::LongLong, 63},
                                                        }}),
    };
    QtMocHelpers::UintData qt_properties{
        // property 'imagePlatform'
        QtMocHelpers::PropertyData<ImagePlatform *>(64, 0x80000000 | 65, QMC::DefaultPropertyFlags | QMC::EnumOrFlag | QMC::Constant | QMC::Final),
        // property 'videoPlatform'
        QtMocHelpers::PropertyData<VideoPlatform *>(66, 0x80000000 | 67, QMC::DefaultPropertyFlags | QMC::EnumOrFlag | QMC::Constant | QMC::Final),
        // property 'screenCaptureUrl'
        QtMocHelpers::PropertyData<QUrl>(68, 0x80000000 | 18, QMC::DefaultPropertyFlags | QMC::EnumOrFlag | QMC::Final, 2),
        // property 'captureTimeRemaining'
        QtMocHelpers::PropertyData<int>(69, QMetaType::Int, QMC::DefaultPropertyFlags | QMC::Final, 3),
        // property 'captureProgress'
        QtMocHelpers::PropertyData<qreal>(70, QMetaType::QReal, QMC::DefaultPropertyFlags | QMC::Final, 4),
        // property 'recordedTime'
        QtMocHelpers::PropertyData<QString>(71, QMetaType::QString, QMC::DefaultPropertyFlags, 10),
        // property 'videoMode'
        QtMocHelpers::PropertyData<bool>(16, QMetaType::Bool, QMC::DefaultPropertyFlags | QMC::Writable | QMC::StdCppSet, 8),
        // property 'currentVideo'
        QtMocHelpers::PropertyData<QUrl>(19, 0x80000000 | 18, QMC::DefaultPropertyFlags | QMC::EnumOrFlag, 9),
        // property 'documents'
        QtMocHelpers::PropertyData<DocumentSessionModel *>(72, 0x80000000 | 73, QMC::DefaultPropertyFlags | QMC::EnumOrFlag | QMC::Constant | QMC::Final),
        // property 'currentSession'
        QtMocHelpers::PropertyData<DocumentSession *>(74, 0x80000000 | 75, QMC::DefaultPropertyFlags | QMC::EnumOrFlag | QMC::Final, 0),
        // property 'currentSessionIndex'
        QtMocHelpers::PropertyData<int>(76, QMetaType::Int, QMC::DefaultPropertyFlags | QMC::Writable | QMC::StdCppSet | QMC::Final, 0),
        // property 'annotationDocument'
        QtMocHelpers::PropertyData<AnnotationDocument *>(77, 0x80000000 | 78, QMC::DefaultPropertyFlags | QMC::EnumOrFlag | QMC::Final, 0),
        // property 'history'
        QtMocHelpers::PropertyData<HistoryModel *>(79, 0x80000000 | 80, QMC::DefaultPropertyFlags | QMC::EnumOrFlag | QMC::Constant | QMC::Final),
        // property 'historyVisible'
        QtMocHelpers::PropertyData<bool>(81, QMetaType::Bool, QMC::DefaultPropertyFlags | QMC::Writable | QMC::StdCppSet | QMC::Final, 1),
        // property 'ocrAvailable'
        QtMocHelpers::PropertyData<bool>(82, QMetaType::Bool, QMC::DefaultPropertyFlags | QMC::Final, 11),
        // property 'ocrStatus'
        QtMocHelpers::PropertyData<OcrManager::OcrStatus>(83, 0x80000000 | 84, QMC::DefaultPropertyFlags | QMC::EnumOrFlag | QMC::Final, 11),
    };
    QtMocHelpers::UintData qt_enums{};
    QtMocHelpers::UintData qt_constructors{};
    QtMocHelpers::ClassInfos qt_classinfo({
        {1, 2},
        {3, 4},
    });
    return QtMocHelpers::metaObjectData<SpectacleCore, void>(QMC::MetaObjectFlag{},
                                                             qt_stringData,
                                                             qt_methods,
                                                             qt_properties,
                                                             qt_enums,
                                                             qt_constructors,
                                                             qt_classinfo);
}
Q_CONSTINIT static const QMetaObject::SuperData qt_meta_extradata_ZN13SpectacleCoreE[] = {QMetaObject::SuperData::link<OcrManager::staticMetaObject>(),
                                                                                          nullptr};

Q_CONSTINIT const QMetaObject SpectacleCore::staticMetaObject = {{QMetaObject::SuperData::link<QObject::staticMetaObject>(),
                                                                  qt_staticMetaObjectStaticContent<qt_meta_tag_ZN13SpectacleCoreE_t>.stringdata,
                                                                  qt_staticMetaObjectStaticContent<qt_meta_tag_ZN13SpectacleCoreE_t>.data,
                                                                  qt_static_metacall,
                                                                  qt_meta_extradata_ZN13SpectacleCoreE,
                                                                  qt_staticMetaObjectRelocatingContent<qt_meta_tag_ZN13SpectacleCoreE_t>.metaTypes,
                                                                  nullptr}};

void SpectacleCore::qt_static_metacall(QObject *_o, QMetaObject::Call _c, int _id, void **_a)
{
    auto *_t = static_cast<SpectacleCore *>(_o);
    if (_c == QMetaObject::InvokeMetaMethod) {
        switch (_id) {
        case 0:
            _t->currentSessionChanged();
            break;
        case 1:
            _t->historyVisibleChanged();
            break;
        case 2:
            _t->screenCaptureUrlChanged();
            break;
        case 3:
            _t->captureTimeRemainingChanged();
            break;
        case 4:
            _t->captureProgressChanged();
            break;
        case 5:
            _t->allDone();
            break;
        case 6:
            _t->dbusScreenshotFailed((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])));
            break;
        case 7:
            _t->dbusRecordingFailed((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])));
            break;
        case 8:
            _t->videoModeChanged((*reinterpret_cast<std::add_pointer_t<bool>>(_a[1])));
            break;
        case 9:
            _t->currentVideoChanged((*reinterpret_cast<std::add_pointer_t<QUrl>>(_a[1])));
            break;
        case 10:
            _t->recordedTimeChanged();
            break;
        case 11:
            _t->ocrStatusChanged();
            break;
        case 12:
            _t->activate((*reinterpret_cast<std::add_pointer_t<QStringList>>(_a[1])), (*reinterpret_cast<std::add_pointer_t<QString>>(_a[2])));
            break;
        case 13:
            _t->takeNewScreenshot((*reinterpret_cast<std::add_pointer_t<int>>(_a[1])),
                                  (*reinterpret_cast<std::add_pointer_t<int>>(_a[2])),
                                  (*reinterpret_cast<std::add_pointer_t<bool>>(_a[3])),
                                  (*reinterpret_cast<std::add_pointer_t<bool>>(_a[4])),
                                  (*reinterpret_cast<std::add_pointer_t<bool>>(_a[5])));
            break;
        case 14:
            _t->takeNewScreenshot((*reinterpret_cast<std::add_pointer_t<int>>(_a[1])),
                                  (*reinterpret_cast<std::add_pointer_t<int>>(_a[2])),
                                  (*reinterpret_cast<std::add_pointer_t<bool>>(_a[3])),
                                  (*reinterpret_cast<std::add_pointer_t<bool>>(_a[4])));
            break;
        case 15:
            _t->takeNewScreenshot((*reinterpret_cast<std::add_pointer_t<int>>(_a[1])),
                                  (*reinterpret_cast<std::add_pointer_t<int>>(_a[2])),
                                  (*reinterpret_cast<std::add_pointer_t<bool>>(_a[3])));
            break;
        case 16:
            _t->takeNewScreenshot((*reinterpret_cast<std::add_pointer_t<int>>(_a[1])), (*reinterpret_cast<std::add_pointer_t<int>>(_a[2])));
            break;
        case 17:
            _t->takeNewScreenshot((*reinterpret_cast<std::add_pointer_t<int>>(_a[1])));
            break;
        case 18:
            _t->takeNewScreenshot();
            break;
        case 19:
            _t->cancelScreenshot();
            break;
        case 20:
            _t->showErrorMessage((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])));
            break;
        case 21:
            _t->saveAndCloseSession((*reinterpret_cast<std::add_pointer_t<int>>(_a[1])));
            break;
        case 22: {
            QVariantMap _r = _t->ocrAvailableLanguages();
            if (_a[0])
                *reinterpret_cast<QVariantMap *>(_a[0]) = std::move(_r);
        } break;
        case 23: {
            bool _r = _t->startOcrExtraction((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])));
            if (_a[0])
                *reinterpret_cast<bool *>(_a[0]) = std::move(_r);
        } break;
        case 24: {
            bool _r = _t->startOcrExtraction();
            if (_a[0])
                *reinterpret_cast<bool *>(_a[0]) = std::move(_r);
        } break;
        case 25: {
            bool _r = _t->openImage((*reinterpret_cast<std::add_pointer_t<QUrl>>(_a[1])));
            if (_a[0])
                *reinterpret_cast<bool *>(_a[0]) = std::move(_r);
        } break;
        case 26: {
            bool _r = _t->createBlankCanvas((*reinterpret_cast<std::add_pointer_t<int>>(_a[1])),
                                            (*reinterpret_cast<std::add_pointer_t<int>>(_a[2])),
                                            (*reinterpret_cast<std::add_pointer_t<QColor>>(_a[3])));
            if (_a[0])
                *reinterpret_cast<bool *>(_a[0]) = std::move(_r);
        } break;
        case 27: {
            bool _r = _t->pasteImage((*reinterpret_cast<std::add_pointer_t<QPointF>>(_a[1])), (*reinterpret_cast<std::add_pointer_t<QSizeF>>(_a[2])));
            if (_a[0])
                *reinterpret_cast<bool *>(_a[0]) = std::move(_r);
        } break;
        case 28: {
            bool _r = _t->insertImage((*reinterpret_cast<std::add_pointer_t<QUrl>>(_a[1])),
                                      (*reinterpret_cast<std::add_pointer_t<QPointF>>(_a[2])),
                                      (*reinterpret_cast<std::add_pointer_t<QSizeF>>(_a[3])));
            if (_a[0])
                *reinterpret_cast<bool *>(_a[0]) = std::move(_r);
        } break;
        case 29: {
            bool _r = _t->pasteEmbedded((*reinterpret_cast<std::add_pointer_t<QPointF>>(_a[1])), (*reinterpret_cast<std::add_pointer_t<QSizeF>>(_a[2])));
            if (_a[0])
                *reinterpret_cast<bool *>(_a[0]) = std::move(_r);
        } break;
        case 30: {
            bool _r = _t->embedImageFile((*reinterpret_cast<std::add_pointer_t<QUrl>>(_a[1])),
                                         (*reinterpret_cast<std::add_pointer_t<QPointF>>(_a[2])),
                                         (*reinterpret_cast<std::add_pointer_t<QSizeF>>(_a[3])));
            if (_a[0])
                *reinterpret_cast<bool *>(_a[0]) = std::move(_r);
        } break;
        case 31: {
            bool _r = _t->closeSession((*reinterpret_cast<std::add_pointer_t<int>>(_a[1])), (*reinterpret_cast<std::add_pointer_t<bool>>(_a[2])));
            if (_a[0])
                *reinterpret_cast<bool *>(_a[0]) = std::move(_r);
        } break;
        case 32: {
            bool _r = _t->closeSession((*reinterpret_cast<std::add_pointer_t<int>>(_a[1])));
            if (_a[0])
                *reinterpret_cast<bool *>(_a[0]) = std::move(_r);
        } break;
        case 33: {
            bool _r = _t->openSelectedHistory();
            if (_a[0])
                *reinterpret_cast<bool *>(_a[0]) = std::move(_r);
        } break;
        case 34:
            _t->startRecording((*reinterpret_cast<std::add_pointer_t<VideoPlatform::RecordingMode>>(_a[1])),
                               (*reinterpret_cast<std::add_pointer_t<bool>>(_a[2])));
            break;
        case 35:
            _t->startRecording((*reinterpret_cast<std::add_pointer_t<VideoPlatform::RecordingMode>>(_a[1])));
            break;
        case 36:
            _t->finishRecording();
            break;
        case 37: {
            QString _r = _t->timeFromMilliseconds((*reinterpret_cast<std::add_pointer_t<qint64>>(_a[1])));
            if (_a[0])
                *reinterpret_cast<QString *>(_a[0]) = std::move(_r);
        } break;
        default:;
        }
    }
    if (_c == QMetaObject::IndexOfMethod) {
        if (QtMocHelpers::indexOfMethod<void (SpectacleCore::*)()>(_a, &SpectacleCore::currentSessionChanged, 0))
            return;
        if (QtMocHelpers::indexOfMethod<void (SpectacleCore::*)()>(_a, &SpectacleCore::historyVisibleChanged, 1))
            return;
        if (QtMocHelpers::indexOfMethod<void (SpectacleCore::*)()>(_a, &SpectacleCore::screenCaptureUrlChanged, 2))
            return;
        if (QtMocHelpers::indexOfMethod<void (SpectacleCore::*)()>(_a, &SpectacleCore::captureTimeRemainingChanged, 3))
            return;
        if (QtMocHelpers::indexOfMethod<void (SpectacleCore::*)()>(_a, &SpectacleCore::captureProgressChanged, 4))
            return;
        if (QtMocHelpers::indexOfMethod<void (SpectacleCore::*)()>(_a, &SpectacleCore::allDone, 5))
            return;
        if (QtMocHelpers::indexOfMethod<void (SpectacleCore::*)(const QString &)>(_a, &SpectacleCore::dbusScreenshotFailed, 6))
            return;
        if (QtMocHelpers::indexOfMethod<void (SpectacleCore::*)(const QString &)>(_a, &SpectacleCore::dbusRecordingFailed, 7))
            return;
        if (QtMocHelpers::indexOfMethod<void (SpectacleCore::*)(bool)>(_a, &SpectacleCore::videoModeChanged, 8))
            return;
        if (QtMocHelpers::indexOfMethod<void (SpectacleCore::*)(const QUrl &)>(_a, &SpectacleCore::currentVideoChanged, 9))
            return;
        if (QtMocHelpers::indexOfMethod<void (SpectacleCore::*)()>(_a, &SpectacleCore::recordedTimeChanged, 10))
            return;
        if (QtMocHelpers::indexOfMethod<void (SpectacleCore::*)()>(_a, &SpectacleCore::ocrStatusChanged, 11))
            return;
    }
    if (_c == QMetaObject::RegisterPropertyMetaType) {
        switch (_id) {
        default:
            *reinterpret_cast<int *>(_a[0]) = -1;
            break;
        case 11:
            *reinterpret_cast<int *>(_a[0]) = qRegisterMetaType<AnnotationDocument *>();
            break;
        case 9:
            *reinterpret_cast<int *>(_a[0]) = qRegisterMetaType<DocumentSession *>();
            break;
        case 8:
            *reinterpret_cast<int *>(_a[0]) = qRegisterMetaType<DocumentSessionModel *>();
            break;
        case 12:
            *reinterpret_cast<int *>(_a[0]) = qRegisterMetaType<HistoryModel *>();
            break;
        case 0:
            *reinterpret_cast<int *>(_a[0]) = qRegisterMetaType<ImagePlatform *>();
            break;
        case 1:
            *reinterpret_cast<int *>(_a[0]) = qRegisterMetaType<VideoPlatform *>();
            break;
        }
    }
    if (_c == QMetaObject::ReadProperty) {
        void *_v = _a[0];
        switch (_id) {
        case 0:
            *reinterpret_cast<ImagePlatform **>(_v) = _t->imagePlatform();
            break;
        case 1:
            *reinterpret_cast<VideoPlatform **>(_v) = _t->videoPlatform();
            break;
        case 2:
            *reinterpret_cast<QUrl *>(_v) = _t->screenCaptureUrl();
            break;
        case 3:
            *reinterpret_cast<int *>(_v) = _t->captureTimeRemaining();
            break;
        case 4:
            *reinterpret_cast<qreal *>(_v) = _t->captureProgress();
            break;
        case 5:
            *reinterpret_cast<QString *>(_v) = _t->recordedTime();
            break;
        case 6:
            *reinterpret_cast<bool *>(_v) = _t->videoMode();
            break;
        case 7:
            *reinterpret_cast<QUrl *>(_v) = _t->currentVideo();
            break;
        case 8:
            *reinterpret_cast<DocumentSessionModel **>(_v) = _t->documents();
            break;
        case 9:
            *reinterpret_cast<DocumentSession **>(_v) = _t->currentSession();
            break;
        case 10:
            *reinterpret_cast<int *>(_v) = _t->currentSessionIndex();
            break;
        case 11:
            *reinterpret_cast<AnnotationDocument **>(_v) = _t->annotationDocument();
            break;
        case 12:
            *reinterpret_cast<HistoryModel **>(_v) = _t->history();
            break;
        case 13:
            *reinterpret_cast<bool *>(_v) = _t->historyVisible();
            break;
        case 14:
            *reinterpret_cast<bool *>(_v) = _t->ocrAvailable();
            break;
        case 15:
            *reinterpret_cast<OcrManager::OcrStatus *>(_v) = _t->ocrStatus();
            break;
        default:
            break;
        }
    }
    if (_c == QMetaObject::WriteProperty) {
        void *_v = _a[0];
        switch (_id) {
        case 6:
            _t->setVideoMode(*reinterpret_cast<bool *>(_v));
            break;
        case 10:
            _t->setCurrentSessionIndex(*reinterpret_cast<int *>(_v));
            break;
        case 13:
            _t->setHistoryVisible(*reinterpret_cast<bool *>(_v));
            break;
        default:
            break;
        }
    }
}

const QMetaObject *SpectacleCore::metaObject() const
{
    return QObject::d_ptr->metaObject ? QObject::d_ptr->dynamicMetaObject() : &staticMetaObject;
}

void *SpectacleCore::qt_metacast(const char *_clname)
{
    if (!_clname)
        return nullptr;
    if (!strcmp(_clname, qt_staticMetaObjectStaticContent<qt_meta_tag_ZN13SpectacleCoreE_t>.strings))
        return static_cast<void *>(this);
    return QObject::qt_metacast(_clname);
}

int SpectacleCore::qt_metacall(QMetaObject::Call _c, int _id, void **_a)
{
    _id = QObject::qt_metacall(_c, _id, _a);
    if (_id < 0)
        return _id;
    if (_c == QMetaObject::InvokeMetaMethod) {
        if (_id < 38)
            qt_static_metacall(this, _c, _id, _a);
        _id -= 38;
    }
    if (_c == QMetaObject::RegisterMethodArgumentMetaType) {
        if (_id < 38)
            *reinterpret_cast<QMetaType *>(_a[0]) = QMetaType();
        _id -= 38;
    }
    if (_c == QMetaObject::ReadProperty || _c == QMetaObject::WriteProperty || _c == QMetaObject::ResetProperty || _c == QMetaObject::BindableProperty
        || _c == QMetaObject::RegisterPropertyMetaType) {
        qt_static_metacall(this, _c, _id, _a);
        _id -= 16;
    }
    return _id;
}

// SIGNAL 0
void SpectacleCore::currentSessionChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 0, nullptr);
}

// SIGNAL 1
void SpectacleCore::historyVisibleChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 1, nullptr);
}

// SIGNAL 2
void SpectacleCore::screenCaptureUrlChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 2, nullptr);
}

// SIGNAL 3
void SpectacleCore::captureTimeRemainingChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 3, nullptr);
}

// SIGNAL 4
void SpectacleCore::captureProgressChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 4, nullptr);
}

// SIGNAL 5
void SpectacleCore::allDone()
{
    QMetaObject::activate(this, &staticMetaObject, 5, nullptr);
}

// SIGNAL 6
void SpectacleCore::dbusScreenshotFailed(const QString &_t1)
{
    QMetaObject::activate<void>(this, &staticMetaObject, 6, nullptr, _t1);
}

// SIGNAL 7
void SpectacleCore::dbusRecordingFailed(const QString &_t1)
{
    QMetaObject::activate<void>(this, &staticMetaObject, 7, nullptr, _t1);
}

// SIGNAL 8
void SpectacleCore::videoModeChanged(bool _t1)
{
    QMetaObject::activate<void>(this, &staticMetaObject, 8, nullptr, _t1);
}

// SIGNAL 9
void SpectacleCore::currentVideoChanged(const QUrl &_t1)
{
    QMetaObject::activate<void>(this, &staticMetaObject, 9, nullptr, _t1);
}

// SIGNAL 10
void SpectacleCore::recordedTimeChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 10, nullptr);
}

// SIGNAL 11
void SpectacleCore::ocrStatusChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 11, nullptr);
}
QT_WARNING_POP
