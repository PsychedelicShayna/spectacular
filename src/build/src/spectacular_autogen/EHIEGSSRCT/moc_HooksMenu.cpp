/****************************************************************************
** Meta object code from reading C++ file 'HooksMenu.h'
**
** Created by: The Qt Meta Object Compiler version 69 (Qt 6.11.1)
**
** WARNING! All changes made in this file will be lost!
*****************************************************************************/

#include "../../../../Gui/HooksMenu.h"
#include <QtCore/qmetatype.h>

#include <QtCore/qtmochelpers.h>

#include <memory>

#include <QtCore/qxptype_traits.h>
#if !defined(Q_MOC_OUTPUT_REVISION)
#error "The header file 'HooksMenu.h' doesn't include <QObject>."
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
struct qt_meta_tag_ZN9HooksMenuE_t {
};
} // unnamed namespace

template<>
constexpr inline auto HooksMenu::qt_create_metaobjectdata<qt_meta_tag_ZN9HooksMenuE_t>()
{
    namespace QMC = QtMocConstants;
    QtMocHelpers::StringRefStorage qt_stringData{"HooksMenu", "QML.Element", "auto", "QML.Singleton", "true", "hooksChanged", "", "rebuildHooks", "hasHooks"};

    QtMocHelpers::UintData qt_methods{
        // Signal 'hooksChanged'
        QtMocHelpers::SignalData<void()>(5, 6, QMC::AccessPublic, QMetaType::Void),
        // Slot 'rebuildHooks'
        QtMocHelpers::SlotData<void()>(7, 6, QMC::AccessPrivate, QMetaType::Void),
    };
    QtMocHelpers::UintData qt_properties{
        // property 'hasHooks'
        QtMocHelpers::PropertyData<bool>(8, QMetaType::Bool, QMC::DefaultPropertyFlags, 0),
    };
    QtMocHelpers::UintData qt_enums{};
    QtMocHelpers::UintData qt_constructors{};
    QtMocHelpers::ClassInfos qt_classinfo({
        {1, 2},
        {3, 4},
    });
    return QtMocHelpers::metaObjectData<HooksMenu, void>(QMC::MetaObjectFlag{},
                                                         qt_stringData,
                                                         qt_methods,
                                                         qt_properties,
                                                         qt_enums,
                                                         qt_constructors,
                                                         qt_classinfo);
}
Q_CONSTINIT const QMetaObject HooksMenu::staticMetaObject = {{QMetaObject::SuperData::link<SpectacleMenu::staticMetaObject>(),
                                                              qt_staticMetaObjectStaticContent<qt_meta_tag_ZN9HooksMenuE_t>.stringdata,
                                                              qt_staticMetaObjectStaticContent<qt_meta_tag_ZN9HooksMenuE_t>.data,
                                                              qt_static_metacall,
                                                              nullptr,
                                                              qt_staticMetaObjectRelocatingContent<qt_meta_tag_ZN9HooksMenuE_t>.metaTypes,
                                                              nullptr}};

void HooksMenu::qt_static_metacall(QObject *_o, QMetaObject::Call _c, int _id, void **_a)
{
    auto *_t = static_cast<HooksMenu *>(_o);
    if (_c == QMetaObject::InvokeMetaMethod) {
        switch (_id) {
        case 0:
            _t->hooksChanged();
            break;
        case 1:
            _t->rebuildHooks();
            break;
        default:;
        }
    }
    if (_c == QMetaObject::IndexOfMethod) {
        if (QtMocHelpers::indexOfMethod<void (HooksMenu::*)()>(_a, &HooksMenu::hooksChanged, 0))
            return;
    }
    if (_c == QMetaObject::ReadProperty) {
        void *_v = _a[0];
        switch (_id) {
        case 0:
            *reinterpret_cast<bool *>(_v) = _t->hasHooks();
            break;
        default:
            break;
        }
    }
}

const QMetaObject *HooksMenu::metaObject() const
{
    return QObject::d_ptr->metaObject ? QObject::d_ptr->dynamicMetaObject() : &staticMetaObject;
}

void *HooksMenu::qt_metacast(const char *_clname)
{
    if (!_clname)
        return nullptr;
    if (!strcmp(_clname, qt_staticMetaObjectStaticContent<qt_meta_tag_ZN9HooksMenuE_t>.strings))
        return static_cast<void *>(this);
    return SpectacleMenu::qt_metacast(_clname);
}

int HooksMenu::qt_metacall(QMetaObject::Call _c, int _id, void **_a)
{
    _id = SpectacleMenu::qt_metacall(_c, _id, _a);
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
    if (_c == QMetaObject::ReadProperty || _c == QMetaObject::WriteProperty || _c == QMetaObject::ResetProperty || _c == QMetaObject::BindableProperty
        || _c == QMetaObject::RegisterPropertyMetaType) {
        qt_static_metacall(this, _c, _id, _a);
        _id -= 1;
    }
    return _id;
}

// SIGNAL 0
void HooksMenu::hooksChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 0, nullptr);
}
QT_WARNING_POP
