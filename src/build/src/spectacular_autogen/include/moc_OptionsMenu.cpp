/****************************************************************************
** Meta object code from reading C++ file 'OptionsMenu.h'
**
** Created by: The Qt Meta Object Compiler version 69 (Qt 6.11.1)
**
** WARNING! All changes made in this file will be lost!
*****************************************************************************/

#include "../../../../Gui/OptionsMenu.h"
#include <QtCore/qmetatype.h>
#include <QtGui/qtextcursor.h>

#include <QtCore/qtmochelpers.h>

#include <memory>

#include <QtCore/qxptype_traits.h>
#if !defined(Q_MOC_OUTPUT_REVISION)
#error "The header file 'OptionsMenu.h' doesn't include <QObject>."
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
struct qt_meta_tag_ZN11OptionsMenuE_t {
};
} // unnamed namespace

template<>
constexpr inline auto OptionsMenu::qt_create_metaobjectdata<qt_meta_tag_ZN11OptionsMenuE_t>()
{
    namespace QMC = QtMocConstants;
    QtMocHelpers::StringRefStorage qt_stringData{"OptionsMenu", "QML.Element", "auto", "QML.Singleton", "true", "showPreferencesDialog", ""};

    QtMocHelpers::UintData qt_methods{
        // Slot 'showPreferencesDialog'
        QtMocHelpers::SlotData<void()>(5, 6, QMC::AccessPublic, QMetaType::Void),
    };
    QtMocHelpers::UintData qt_properties{};
    QtMocHelpers::UintData qt_enums{};
    QtMocHelpers::UintData qt_constructors{};
    QtMocHelpers::ClassInfos qt_classinfo({
        {1, 2},
        {3, 4},
    });
    return QtMocHelpers::metaObjectData<OptionsMenu, void>(QMC::MetaObjectFlag{},
                                                           qt_stringData,
                                                           qt_methods,
                                                           qt_properties,
                                                           qt_enums,
                                                           qt_constructors,
                                                           qt_classinfo);
}
Q_CONSTINIT const QMetaObject OptionsMenu::staticMetaObject = {{QMetaObject::SuperData::link<SpectacleMenu::staticMetaObject>(),
                                                                qt_staticMetaObjectStaticContent<qt_meta_tag_ZN11OptionsMenuE_t>.stringdata,
                                                                qt_staticMetaObjectStaticContent<qt_meta_tag_ZN11OptionsMenuE_t>.data,
                                                                qt_static_metacall,
                                                                nullptr,
                                                                qt_staticMetaObjectRelocatingContent<qt_meta_tag_ZN11OptionsMenuE_t>.metaTypes,
                                                                nullptr}};

void OptionsMenu::qt_static_metacall(QObject *_o, QMetaObject::Call _c, int _id, void **_a)
{
    auto *_t = static_cast<OptionsMenu *>(_o);
    if (_c == QMetaObject::InvokeMetaMethod) {
        switch (_id) {
        case 0:
            _t->showPreferencesDialog();
            break;
        default:;
        }
    }
    (void)_a;
}

const QMetaObject *OptionsMenu::metaObject() const
{
    return QObject::d_ptr->metaObject ? QObject::d_ptr->dynamicMetaObject() : &staticMetaObject;
}

void *OptionsMenu::qt_metacast(const char *_clname)
{
    if (!_clname)
        return nullptr;
    if (!strcmp(_clname, qt_staticMetaObjectStaticContent<qt_meta_tag_ZN11OptionsMenuE_t>.strings))
        return static_cast<void *>(this);
    return SpectacleMenu::qt_metacast(_clname);
}

int OptionsMenu::qt_metacall(QMetaObject::Call _c, int _id, void **_a)
{
    _id = SpectacleMenu::qt_metacall(_c, _id, _a);
    if (_id < 0)
        return _id;
    if (_c == QMetaObject::InvokeMetaMethod) {
        if (_id < 1)
            qt_static_metacall(this, _c, _id, _a);
        _id -= 1;
    }
    if (_c == QMetaObject::RegisterMethodArgumentMetaType) {
        if (_id < 1)
            *reinterpret_cast<QMetaType *>(_a[0]) = QMetaType();
        _id -= 1;
    }
    return _id;
}
QT_WARNING_POP
