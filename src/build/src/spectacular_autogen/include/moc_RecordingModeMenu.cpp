/****************************************************************************
** Meta object code from reading C++ file 'RecordingModeMenu.h'
**
** Created by: The Qt Meta Object Compiler version 69 (Qt 6.11.1)
**
** WARNING! All changes made in this file will be lost!
*****************************************************************************/

#include "../../../../Gui/RecordingModeMenu.h"
#include <QtCore/qmetatype.h>

#include <QtCore/qtmochelpers.h>

#include <memory>

#include <QtCore/qxptype_traits.h>
#if !defined(Q_MOC_OUTPUT_REVISION)
#error "The header file 'RecordingModeMenu.h' doesn't include <QObject>."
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
struct qt_meta_tag_ZN17RecordingModeMenuE_t {
};
} // unnamed namespace

template<>
constexpr inline auto RecordingModeMenu::qt_create_metaobjectdata<qt_meta_tag_ZN17RecordingModeMenuE_t>()
{
    namespace QMC = QtMocConstants;
    QtMocHelpers::StringRefStorage qt_stringData{"RecordingModeMenu", "QML.Element", "auto", "QML.Singleton", "true"};

    QtMocHelpers::UintData qt_methods{};
    QtMocHelpers::UintData qt_properties{};
    QtMocHelpers::UintData qt_enums{};
    QtMocHelpers::UintData qt_constructors{};
    QtMocHelpers::ClassInfos qt_classinfo({
        {1, 2},
        {3, 4},
    });
    return QtMocHelpers::metaObjectData<RecordingModeMenu, void>(QMC::MetaObjectFlag{},
                                                                 qt_stringData,
                                                                 qt_methods,
                                                                 qt_properties,
                                                                 qt_enums,
                                                                 qt_constructors,
                                                                 qt_classinfo);
}
Q_CONSTINIT const QMetaObject RecordingModeMenu::staticMetaObject = {{QMetaObject::SuperData::link<SpectacleMenu::staticMetaObject>(),
                                                                      qt_staticMetaObjectStaticContent<qt_meta_tag_ZN17RecordingModeMenuE_t>.stringdata,
                                                                      qt_staticMetaObjectStaticContent<qt_meta_tag_ZN17RecordingModeMenuE_t>.data,
                                                                      qt_static_metacall,
                                                                      nullptr,
                                                                      qt_staticMetaObjectRelocatingContent<qt_meta_tag_ZN17RecordingModeMenuE_t>.metaTypes,
                                                                      nullptr}};

void RecordingModeMenu::qt_static_metacall(QObject *_o, QMetaObject::Call _c, int _id, void **_a)
{
    auto *_t = static_cast<RecordingModeMenu *>(_o);
    (void)_t;
    (void)_c;
    (void)_id;
    (void)_a;
}

const QMetaObject *RecordingModeMenu::metaObject() const
{
    return QObject::d_ptr->metaObject ? QObject::d_ptr->dynamicMetaObject() : &staticMetaObject;
}

void *RecordingModeMenu::qt_metacast(const char *_clname)
{
    if (!_clname)
        return nullptr;
    if (!strcmp(_clname, qt_staticMetaObjectStaticContent<qt_meta_tag_ZN17RecordingModeMenuE_t>.strings))
        return static_cast<void *>(this);
    return SpectacleMenu::qt_metacast(_clname);
}

int RecordingModeMenu::qt_metacall(QMetaObject::Call _c, int _id, void **_a)
{
    _id = SpectacleMenu::qt_metacall(_c, _id, _a);
    return _id;
}
QT_WARNING_POP
