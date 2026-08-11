/****************************************************************************
** Meta object code from reading C++ file 'OcrManager.h'
**
** Created by: The Qt Meta Object Compiler version 69 (Qt 6.11.1)
**
** WARNING! All changes made in this file will be lost!
*****************************************************************************/

#include "../../../../OcrManager.h"
#include <QtCore/qmetatype.h>

#include <QtCore/qtmochelpers.h>

#include <memory>

#include <QtCore/qxptype_traits.h>
#if !defined(Q_MOC_OUTPUT_REVISION)
#error "The header file 'OcrManager.h' doesn't include <QObject>."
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
struct qt_meta_tag_ZN9OcrWorkerE_t {
};
} // unnamed namespace

template<>
constexpr inline auto OcrWorker::qt_create_metaobjectdata<qt_meta_tag_ZN9OcrWorkerE_t>()
{
    namespace QMC = QtMocConstants;
    QtMocHelpers::StringRefStorage
        qt_stringData{"OcrWorker", "imageProcessed", "", "text", "success", "processImage", "QImage", "image", "TessBaseAPI*", "tesseract"};

    QtMocHelpers::UintData qt_methods{
        // Signal 'imageProcessed'
        QtMocHelpers::SignalData<void(const QString &, bool)>(1,
                                                              2,
                                                              QMC::AccessPublic,
                                                              QMetaType::Void,
                                                              {{
                                                                  {QMetaType::QString, 3},
                                                                  {QMetaType::Bool, 4},
                                                              }}),
        // Slot 'processImage'
        QtMocHelpers::SlotData<void(const QImage &, TessBaseAPI *)>(5,
                                                                    2,
                                                                    QMC::AccessPublic,
                                                                    QMetaType::Void,
                                                                    {{
                                                                        {0x80000000 | 6, 7},
                                                                        {0x80000000 | 8, 9},
                                                                    }}),
    };
    QtMocHelpers::UintData qt_properties{};
    QtMocHelpers::UintData qt_enums{};
    return QtMocHelpers::metaObjectData<OcrWorker, qt_meta_tag_ZN9OcrWorkerE_t>(QMC::MetaObjectFlag{}, qt_stringData, qt_methods, qt_properties, qt_enums);
}
Q_CONSTINIT const QMetaObject OcrWorker::staticMetaObject = {{QMetaObject::SuperData::link<QObject::staticMetaObject>(),
                                                              qt_staticMetaObjectStaticContent<qt_meta_tag_ZN9OcrWorkerE_t>.stringdata,
                                                              qt_staticMetaObjectStaticContent<qt_meta_tag_ZN9OcrWorkerE_t>.data,
                                                              qt_static_metacall,
                                                              nullptr,
                                                              qt_staticMetaObjectRelocatingContent<qt_meta_tag_ZN9OcrWorkerE_t>.metaTypes,
                                                              nullptr}};

void OcrWorker::qt_static_metacall(QObject *_o, QMetaObject::Call _c, int _id, void **_a)
{
    auto *_t = static_cast<OcrWorker *>(_o);
    if (_c == QMetaObject::InvokeMetaMethod) {
        switch (_id) {
        case 0:
            _t->imageProcessed((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])), (*reinterpret_cast<std::add_pointer_t<bool>>(_a[2])));
            break;
        case 1:
            _t->processImage((*reinterpret_cast<std::add_pointer_t<QImage>>(_a[1])), (*reinterpret_cast<std::add_pointer_t<TessBaseAPI *>>(_a[2])));
            break;
        default:;
        }
    }
    if (_c == QMetaObject::IndexOfMethod) {
        if (QtMocHelpers::indexOfMethod<void (OcrWorker::*)(const QString &, bool)>(_a, &OcrWorker::imageProcessed, 0))
            return;
    }
}

const QMetaObject *OcrWorker::metaObject() const
{
    return QObject::d_ptr->metaObject ? QObject::d_ptr->dynamicMetaObject() : &staticMetaObject;
}

void *OcrWorker::qt_metacast(const char *_clname)
{
    if (!_clname)
        return nullptr;
    if (!strcmp(_clname, qt_staticMetaObjectStaticContent<qt_meta_tag_ZN9OcrWorkerE_t>.strings))
        return static_cast<void *>(this);
    return QObject::qt_metacast(_clname);
}

int OcrWorker::qt_metacall(QMetaObject::Call _c, int _id, void **_a)
{
    _id = QObject::qt_metacall(_c, _id, _a);
    if (_id < 0)
        return _id;
    if (_c == QMetaObject::InvokeMetaMethod) {
        if (_id < 2)
            qt_static_metacall(this, _c, _id, _a);
        _id -= 2;
    }
    if (_c == QMetaObject::RegisterMethodArgumentMetaType) {
        if (_id < 2)
            *reinterpret_cast<QMetaType *>(_a[0]) = QMetaType();
        _id -= 2;
    }
    return _id;
}

// SIGNAL 0
void OcrWorker::imageProcessed(const QString &_t1, bool _t2)
{
    QMetaObject::activate<void>(this, &staticMetaObject, 0, nullptr, _t1, _t2);
}
namespace
{
struct qt_meta_tag_ZN10OcrManagerE_t {
};
} // unnamed namespace

template<>
constexpr inline auto OcrManager::qt_create_metaobjectdata<qt_meta_tag_ZN10OcrManagerE_t>()
{
    namespace QMC = QtMocConstants;
    QtMocHelpers::StringRefStorage qt_stringData{"OcrManager",
                                                 "textRecognized",
                                                 "",
                                                 "text",
                                                 "languageCodes",
                                                 "success",
                                                 "statusChanged",
                                                 "OcrStatus",
                                                 "status",
                                                 "recognizeText",
                                                 "QImage",
                                                 "image",
                                                 "recognizeTextWithLanguage",
                                                 "languageCode",
                                                 "handleRecognitionComplete",
                                                 "Ready",
                                                 "Processing",
                                                 "Error"};

    QtMocHelpers::UintData qt_methods{
        // Signal 'textRecognized'
        QtMocHelpers::SignalData<void(const QString &, const QStringList &, bool)>(1,
                                                                                   2,
                                                                                   QMC::AccessPublic,
                                                                                   QMetaType::Void,
                                                                                   {{
                                                                                       {QMetaType::QString, 3},
                                                                                       {QMetaType::QStringList, 4},
                                                                                       {QMetaType::Bool, 5},
                                                                                   }}),
        // Signal 'statusChanged'
        QtMocHelpers::SignalData<void(enum OcrStatus)>(6,
                                                       2,
                                                       QMC::AccessPublic,
                                                       QMetaType::Void,
                                                       {{
                                                           {0x80000000 | 7, 8},
                                                       }}),
        // Slot 'recognizeText'
        QtMocHelpers::SlotData<void(const QImage &)>(9,
                                                     2,
                                                     QMC::AccessPublic,
                                                     QMetaType::Void,
                                                     {{
                                                         {0x80000000 | 10, 11},
                                                     }}),
        // Slot 'recognizeTextWithLanguage'
        QtMocHelpers::SlotData<void(const QImage &, const QString &)>(12,
                                                                      2,
                                                                      QMC::AccessPublic,
                                                                      QMetaType::Void,
                                                                      {{
                                                                          {0x80000000 | 10, 11},
                                                                          {QMetaType::QString, 13},
                                                                      }}),
        // Slot 'handleRecognitionComplete'
        QtMocHelpers::SlotData<void(const QString &, bool)>(14,
                                                            2,
                                                            QMC::AccessPrivate,
                                                            QMetaType::Void,
                                                            {{
                                                                {QMetaType::QString, 3},
                                                                {QMetaType::Bool, 5},
                                                            }}),
    };
    QtMocHelpers::UintData qt_properties{};
    QtMocHelpers::UintData qt_enums{
        // enum 'OcrStatus'
        QtMocHelpers::EnumData<enum OcrStatus>(7, 7, QMC::EnumIsScoped)
            .add({
                {15, OcrStatus::Ready},
                {16, OcrStatus::Processing},
                {17, OcrStatus::Error},
            }),
    };
    return QtMocHelpers::metaObjectData<OcrManager, qt_meta_tag_ZN10OcrManagerE_t>(QMC::MetaObjectFlag{}, qt_stringData, qt_methods, qt_properties, qt_enums);
}
Q_CONSTINIT const QMetaObject OcrManager::staticMetaObject = {{QMetaObject::SuperData::link<QObject::staticMetaObject>(),
                                                               qt_staticMetaObjectStaticContent<qt_meta_tag_ZN10OcrManagerE_t>.stringdata,
                                                               qt_staticMetaObjectStaticContent<qt_meta_tag_ZN10OcrManagerE_t>.data,
                                                               qt_static_metacall,
                                                               nullptr,
                                                               qt_staticMetaObjectRelocatingContent<qt_meta_tag_ZN10OcrManagerE_t>.metaTypes,
                                                               nullptr}};

void OcrManager::qt_static_metacall(QObject *_o, QMetaObject::Call _c, int _id, void **_a)
{
    auto *_t = static_cast<OcrManager *>(_o);
    if (_c == QMetaObject::InvokeMetaMethod) {
        switch (_id) {
        case 0:
            _t->textRecognized((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])),
                               (*reinterpret_cast<std::add_pointer_t<QStringList>>(_a[2])),
                               (*reinterpret_cast<std::add_pointer_t<bool>>(_a[3])));
            break;
        case 1:
            _t->statusChanged((*reinterpret_cast<std::add_pointer_t<enum OcrStatus>>(_a[1])));
            break;
        case 2:
            _t->recognizeText((*reinterpret_cast<std::add_pointer_t<QImage>>(_a[1])));
            break;
        case 3:
            _t->recognizeTextWithLanguage((*reinterpret_cast<std::add_pointer_t<QImage>>(_a[1])), (*reinterpret_cast<std::add_pointer_t<QString>>(_a[2])));
            break;
        case 4:
            _t->handleRecognitionComplete((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])), (*reinterpret_cast<std::add_pointer_t<bool>>(_a[2])));
            break;
        default:;
        }
    }
    if (_c == QMetaObject::IndexOfMethod) {
        if (QtMocHelpers::indexOfMethod<void (OcrManager::*)(const QString &, const QStringList &, bool)>(_a, &OcrManager::textRecognized, 0))
            return;
        if (QtMocHelpers::indexOfMethod<void (OcrManager::*)(OcrStatus)>(_a, &OcrManager::statusChanged, 1))
            return;
    }
}

const QMetaObject *OcrManager::metaObject() const
{
    return QObject::d_ptr->metaObject ? QObject::d_ptr->dynamicMetaObject() : &staticMetaObject;
}

void *OcrManager::qt_metacast(const char *_clname)
{
    if (!_clname)
        return nullptr;
    if (!strcmp(_clname, qt_staticMetaObjectStaticContent<qt_meta_tag_ZN10OcrManagerE_t>.strings))
        return static_cast<void *>(this);
    return QObject::qt_metacast(_clname);
}

int OcrManager::qt_metacall(QMetaObject::Call _c, int _id, void **_a)
{
    _id = QObject::qt_metacall(_c, _id, _a);
    if (_id < 0)
        return _id;
    if (_c == QMetaObject::InvokeMetaMethod) {
        if (_id < 5)
            qt_static_metacall(this, _c, _id, _a);
        _id -= 5;
    }
    if (_c == QMetaObject::RegisterMethodArgumentMetaType) {
        if (_id < 5)
            *reinterpret_cast<QMetaType *>(_a[0]) = QMetaType();
        _id -= 5;
    }
    return _id;
}

// SIGNAL 0
void OcrManager::textRecognized(const QString &_t1, const QStringList &_t2, bool _t3)
{
    QMetaObject::activate<void>(this, &staticMetaObject, 0, nullptr, _t1, _t2, _t3);
}

// SIGNAL 1
void OcrManager::statusChanged(OcrStatus _t1)
{
    QMetaObject::activate<void>(this, &staticMetaObject, 1, nullptr, _t1);
}
QT_WARNING_POP
