/****************************************************************************
** Meta object code from reading C++ file 'ExportMenu.h'
**
** Created by: The Qt Meta Object Compiler version 69 (Qt 6.11.1)
**
** WARNING! All changes made in this file will be lost!
*****************************************************************************/

#include "../../../../Gui/ExportMenu.h"
#include <QtCore/qmetatype.h>

#include <QtCore/qtmochelpers.h>

#include <memory>

#include <QtCore/qxptype_traits.h>
#if !defined(Q_MOC_OUTPUT_REVISION)
#error "The header file 'ExportMenu.h' doesn't include <QObject>."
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
struct qt_meta_tag_ZN10ExportMenuE_t {
};
} // unnamed namespace

template<>
constexpr inline auto ExportMenu::qt_create_metaobjectdata<qt_meta_tag_ZN10ExportMenuE_t>()
{
    namespace QMC = QtMocConstants;
    QtMocHelpers::StringRefStorage qt_stringData{"ExportMenu",
                                                 "QML.Element",
                                                 "auto",
                                                 "QML.Singleton",
                                                 "true",
                                                 "imageShared",
                                                 "",
                                                 "error",
                                                 "message",
                                                 "openPrintDialog",
                                                 "onImageChanged",
                                                 "openScreenshotsFolder",
                                                 "buildOcrLanguageSubmenu",
                                                 "triggerExtraction",
                                                 "languageCode"};

    QtMocHelpers::UintData qt_methods{
        // Signal 'imageShared'
        QtMocHelpers::SignalData<void(int, const QString &)>(5,
                                                             6,
                                                             QMC::AccessPublic,
                                                             QMetaType::Void,
                                                             {{
                                                                 {QMetaType::Int, 7},
                                                                 {QMetaType::QString, 8},
                                                             }}),
        // Slot 'openPrintDialog'
        QtMocHelpers::SlotData<void()>(9, 6, QMC::AccessPublic, QMetaType::Void),
        // Slot 'onImageChanged'
        QtMocHelpers::SlotData<void()>(10, 6, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'openScreenshotsFolder'
        QtMocHelpers::SlotData<void()>(11, 6, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'buildOcrLanguageSubmenu'
        QtMocHelpers::SlotData<void()>(12, 6, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'triggerExtraction'
        QtMocHelpers::SlotData<void(const QString &)>(13,
                                                      6,
                                                      QMC::AccessPrivate,
                                                      QMetaType::Void,
                                                      {{
                                                          {QMetaType::QString, 14},
                                                      }}),
    };
    QtMocHelpers::UintData qt_properties{};
    QtMocHelpers::UintData qt_enums{};
    QtMocHelpers::UintData qt_constructors{};
    QtMocHelpers::ClassInfos qt_classinfo({
        {1, 2},
        {3, 4},
    });
    return QtMocHelpers::metaObjectData<ExportMenu, void>(QMC::MetaObjectFlag{},
                                                          qt_stringData,
                                                          qt_methods,
                                                          qt_properties,
                                                          qt_enums,
                                                          qt_constructors,
                                                          qt_classinfo);
}
Q_CONSTINIT const QMetaObject ExportMenu::staticMetaObject = {{QMetaObject::SuperData::link<SpectacleMenu::staticMetaObject>(),
                                                               qt_staticMetaObjectStaticContent<qt_meta_tag_ZN10ExportMenuE_t>.stringdata,
                                                               qt_staticMetaObjectStaticContent<qt_meta_tag_ZN10ExportMenuE_t>.data,
                                                               qt_static_metacall,
                                                               nullptr,
                                                               qt_staticMetaObjectRelocatingContent<qt_meta_tag_ZN10ExportMenuE_t>.metaTypes,
                                                               nullptr}};

void ExportMenu::qt_static_metacall(QObject *_o, QMetaObject::Call _c, int _id, void **_a)
{
    auto *_t = static_cast<ExportMenu *>(_o);
    if (_c == QMetaObject::InvokeMetaMethod) {
        switch (_id) {
        case 0:
            _t->imageShared((*reinterpret_cast<std::add_pointer_t<int>>(_a[1])), (*reinterpret_cast<std::add_pointer_t<QString>>(_a[2])));
            break;
        case 1:
            _t->openPrintDialog();
            break;
        case 2:
            _t->onImageChanged();
            break;
        case 3:
            _t->openScreenshotsFolder();
            break;
        case 4:
            _t->buildOcrLanguageSubmenu();
            break;
        case 5:
            _t->triggerExtraction((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])));
            break;
        default:;
        }
    }
    if (_c == QMetaObject::IndexOfMethod) {
        if (QtMocHelpers::indexOfMethod<void (ExportMenu::*)(int, const QString &)>(_a, &ExportMenu::imageShared, 0))
            return;
    }
}

const QMetaObject *ExportMenu::metaObject() const
{
    return QObject::d_ptr->metaObject ? QObject::d_ptr->dynamicMetaObject() : &staticMetaObject;
}

void *ExportMenu::qt_metacast(const char *_clname)
{
    if (!_clname)
        return nullptr;
    if (!strcmp(_clname, qt_staticMetaObjectStaticContent<qt_meta_tag_ZN10ExportMenuE_t>.strings))
        return static_cast<void *>(this);
    return SpectacleMenu::qt_metacast(_clname);
}

int ExportMenu::qt_metacall(QMetaObject::Call _c, int _id, void **_a)
{
    _id = SpectacleMenu::qt_metacall(_c, _id, _a);
    if (_id < 0)
        return _id;
    if (_c == QMetaObject::InvokeMetaMethod) {
        if (_id < 6)
            qt_static_metacall(this, _c, _id, _a);
        _id -= 6;
    }
    if (_c == QMetaObject::RegisterMethodArgumentMetaType) {
        if (_id < 6)
            *reinterpret_cast<QMetaType *>(_a[0]) = QMetaType();
        _id -= 6;
    }
    return _id;
}

// SIGNAL 0
void ExportMenu::imageShared(int _t1, const QString &_t2)
{
    QMetaObject::activate<void>(this, &staticMetaObject, 0, nullptr, _t1, _t2);
}
QT_WARNING_POP
