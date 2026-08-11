/****************************************************************************
** Meta object code from reading C++ file 'ViewerWindow.h'
**
** Created by: The Qt Meta Object Compiler version 69 (Qt 6.11.1)
**
** WARNING! All changes made in this file will be lost!
*****************************************************************************/

#include "../../../../Gui/ViewerWindow.h"
#include <QtCore/qmetatype.h>

#include <QtCore/qtmochelpers.h>

#include <memory>

#include <QtCore/qxptype_traits.h>
#if !defined(Q_MOC_OUTPUT_REVISION)
#error "The header file 'ViewerWindow.h' doesn't include <QObject>."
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
struct qt_meta_tag_ZN12ViewerWindowE_t {
};
} // unnamed namespace

template<>
constexpr inline auto ViewerWindow::qt_create_metaobjectdata<qt_meta_tag_ZN12ViewerWindowE_t>()
{
    namespace QMC = QtMocConstants;
    QtMocHelpers::StringRefStorage qt_stringData{"ViewerWindow", "updateColor", "", "updateMinimumSize", "startDrag", "startHistoryDrag", "QUrl", "url"};

    QtMocHelpers::UintData qt_methods{
        // Slot 'updateColor'
        QtMocHelpers::SlotData<void()>(1, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'updateMinimumSize'
        QtMocHelpers::SlotData<void()>(3, 2, QMC::AccessPrivate, QMetaType::Void),
        // Method 'startDrag'
        QtMocHelpers::MethodData<void()>(4, 2, QMC::AccessPublic, QMetaType::Void),
        // Method 'startHistoryDrag'
        QtMocHelpers::MethodData<void(const QUrl &)>(5,
                                                     2,
                                                     QMC::AccessPublic,
                                                     QMetaType::Void,
                                                     {{
                                                         {0x80000000 | 6, 7},
                                                     }}),
    };
    QtMocHelpers::UintData qt_properties{};
    QtMocHelpers::UintData qt_enums{};
    return QtMocHelpers::metaObjectData<ViewerWindow, qt_meta_tag_ZN12ViewerWindowE_t>(QMC::MetaObjectFlag{},
                                                                                       qt_stringData,
                                                                                       qt_methods,
                                                                                       qt_properties,
                                                                                       qt_enums);
}
Q_CONSTINIT const QMetaObject ViewerWindow::staticMetaObject = {{QMetaObject::SuperData::link<SpectacleWindow::staticMetaObject>(),
                                                                 qt_staticMetaObjectStaticContent<qt_meta_tag_ZN12ViewerWindowE_t>.stringdata,
                                                                 qt_staticMetaObjectStaticContent<qt_meta_tag_ZN12ViewerWindowE_t>.data,
                                                                 qt_static_metacall,
                                                                 nullptr,
                                                                 qt_staticMetaObjectRelocatingContent<qt_meta_tag_ZN12ViewerWindowE_t>.metaTypes,
                                                                 nullptr}};

void ViewerWindow::qt_static_metacall(QObject *_o, QMetaObject::Call _c, int _id, void **_a)
{
    auto *_t = static_cast<ViewerWindow *>(_o);
    if (_c == QMetaObject::InvokeMetaMethod) {
        switch (_id) {
        case 0:
            _t->updateColor();
            break;
        case 1:
            _t->updateMinimumSize();
            break;
        case 2:
            _t->startDrag();
            break;
        case 3:
            _t->startHistoryDrag((*reinterpret_cast<std::add_pointer_t<QUrl>>(_a[1])));
            break;
        default:;
        }
    }
}

const QMetaObject *ViewerWindow::metaObject() const
{
    return QObject::d_ptr->metaObject ? QObject::d_ptr->dynamicMetaObject() : &staticMetaObject;
}

void *ViewerWindow::qt_metacast(const char *_clname)
{
    if (!_clname)
        return nullptr;
    if (!strcmp(_clname, qt_staticMetaObjectStaticContent<qt_meta_tag_ZN12ViewerWindowE_t>.strings))
        return static_cast<void *>(this);
    return SpectacleWindow::qt_metacast(_clname);
}

int ViewerWindow::qt_metacall(QMetaObject::Call _c, int _id, void **_a)
{
    _id = SpectacleWindow::qt_metacall(_c, _id, _a);
    if (_id < 0)
        return _id;
    if (_c == QMetaObject::InvokeMetaMethod) {
        if (_id < 4)
            qt_static_metacall(this, _c, _id, _a);
        _id -= 4;
    }
    if (_c == QMetaObject::RegisterMethodArgumentMetaType) {
        if (_id < 4)
            *reinterpret_cast<QMetaType *>(_a[0]) = QMetaType();
        _id -= 4;
    }
    return _id;
}
QT_WARNING_POP
