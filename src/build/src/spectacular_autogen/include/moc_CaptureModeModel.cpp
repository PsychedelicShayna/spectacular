/****************************************************************************
** Meta object code from reading C++ file 'CaptureModeModel.h'
**
** Created by: The Qt Meta Object Compiler version 69 (Qt 6.11.1)
**
** WARNING! All changes made in this file will be lost!
*****************************************************************************/

#include "../../../../CaptureModeModel.h"
#include <QtCore/qmetatype.h>

#include <QtCore/qtmochelpers.h>

#include <memory>

#include <QtCore/qxptype_traits.h>
#if !defined(Q_MOC_OUTPUT_REVISION)
#error "The header file 'CaptureModeModel.h' doesn't include <QObject>."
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
struct qt_meta_tag_ZN16CaptureModeModelE_t {
};
} // unnamed namespace

template<>
constexpr inline auto CaptureModeModel::qt_create_metaobjectdata<qt_meta_tag_ZN16CaptureModeModelE_t>()
{
    namespace QMC = QtMocConstants;
    QtMocHelpers::StringRefStorage qt_stringData{"CaptureModeModel",
                                                 "QML.Element",
                                                 "auto",
                                                 "QML.Singleton",
                                                 "true",
                                                 "captureModesChanged",
                                                 "",
                                                 "countChanged",
                                                 "count",
                                                 "CaptureMode",
                                                 "RectangularRegion",
                                                 "AllScreens",
                                                 "AllScreensScaled",
                                                 "CurrentScreen",
                                                 "ActiveWindow",
                                                 "WindowUnderCursor",
                                                 "FullScreen"};

    QtMocHelpers::UintData qt_methods{
        // Signal 'captureModesChanged'
        QtMocHelpers::SignalData<void()>(5, 6, QMC::AccessPublic, QMetaType::Void),
        // Signal 'countChanged'
        QtMocHelpers::SignalData<void()>(7, 6, QMC::AccessPublic, QMetaType::Void),
    };
    QtMocHelpers::UintData qt_properties{
        // property 'count'
        QtMocHelpers::PropertyData<int>(8, QMetaType::Int, QMC::DefaultPropertyFlags | QMC::Final, 1),
    };
    QtMocHelpers::UintData qt_enums{
        // enum 'CaptureMode'
        QtMocHelpers::EnumData<enum CaptureMode>(9, 9, QMC::EnumFlags{})
            .add({
                {10, CaptureMode::RectangularRegion},
                {11, CaptureMode::AllScreens},
                {12, CaptureMode::AllScreensScaled},
                {13, CaptureMode::CurrentScreen},
                {14, CaptureMode::ActiveWindow},
                {15, CaptureMode::WindowUnderCursor},
                {16, CaptureMode::FullScreen},
            }),
    };
    QtMocHelpers::UintData qt_constructors{};
    QtMocHelpers::ClassInfos qt_classinfo({
        {1, 2},
        {3, 4},
    });
    return QtMocHelpers::metaObjectData<CaptureModeModel, void>(QMC::MetaObjectFlag{},
                                                                qt_stringData,
                                                                qt_methods,
                                                                qt_properties,
                                                                qt_enums,
                                                                qt_constructors,
                                                                qt_classinfo);
}
Q_CONSTINIT const QMetaObject CaptureModeModel::staticMetaObject = {{QMetaObject::SuperData::link<QAbstractListModel::staticMetaObject>(),
                                                                     qt_staticMetaObjectStaticContent<qt_meta_tag_ZN16CaptureModeModelE_t>.stringdata,
                                                                     qt_staticMetaObjectStaticContent<qt_meta_tag_ZN16CaptureModeModelE_t>.data,
                                                                     qt_static_metacall,
                                                                     nullptr,
                                                                     qt_staticMetaObjectRelocatingContent<qt_meta_tag_ZN16CaptureModeModelE_t>.metaTypes,
                                                                     nullptr}};

void CaptureModeModel::qt_static_metacall(QObject *_o, QMetaObject::Call _c, int _id, void **_a)
{
    auto *_t = static_cast<CaptureModeModel *>(_o);
    if (_c == QMetaObject::InvokeMetaMethod) {
        switch (_id) {
        case 0:
            _t->captureModesChanged();
            break;
        case 1:
            _t->countChanged();
            break;
        default:;
        }
    }
    if (_c == QMetaObject::IndexOfMethod) {
        if (QtMocHelpers::indexOfMethod<void (CaptureModeModel::*)()>(_a, &CaptureModeModel::captureModesChanged, 0))
            return;
        if (QtMocHelpers::indexOfMethod<void (CaptureModeModel::*)()>(_a, &CaptureModeModel::countChanged, 1))
            return;
    }
    if (_c == QMetaObject::ReadProperty) {
        void *_v = _a[0];
        switch (_id) {
        case 0:
            *reinterpret_cast<int *>(_v) = _t->rowCount();
            break;
        default:
            break;
        }
    }
}

const QMetaObject *CaptureModeModel::metaObject() const
{
    return QObject::d_ptr->metaObject ? QObject::d_ptr->dynamicMetaObject() : &staticMetaObject;
}

void *CaptureModeModel::qt_metacast(const char *_clname)
{
    if (!_clname)
        return nullptr;
    if (!strcmp(_clname, qt_staticMetaObjectStaticContent<qt_meta_tag_ZN16CaptureModeModelE_t>.strings))
        return static_cast<void *>(this);
    return QAbstractListModel::qt_metacast(_clname);
}

int CaptureModeModel::qt_metacall(QMetaObject::Call _c, int _id, void **_a)
{
    _id = QAbstractListModel::qt_metacall(_c, _id, _a);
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
void CaptureModeModel::captureModesChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 0, nullptr);
}

// SIGNAL 1
void CaptureModeModel::countChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 1, nullptr);
}
QT_WARNING_POP
