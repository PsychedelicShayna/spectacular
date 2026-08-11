/****************************************************************************
** Meta object code from reading C++ file 'CaptureWindow.h'
**
** Created by: The Qt Meta Object Compiler version 69 (Qt 6.11.1)
**
** WARNING! All changes made in this file will be lost!
*****************************************************************************/

#include "../../../../Gui/CaptureWindow.h"
#include <QtCore/QList>
#include <QtCore/qmetatype.h>

#include <QtCore/qtmochelpers.h>

#include <memory>

#include <QtCore/qxptype_traits.h>
#if !defined(Q_MOC_OUTPUT_REVISION)
#error "The header file 'CaptureWindow.h' doesn't include <QObject>."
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
struct qt_meta_tag_ZN13CaptureWindowE_t {
};
} // unnamed namespace

template<>
constexpr inline auto CaptureWindow::qt_create_metaobjectdata<qt_meta_tag_ZN13CaptureWindowE_t>()
{
    namespace QMC = QtMocConstants;
    QtMocHelpers::StringRefStorage qt_stringData{"CaptureWindow",
                                                 "screenToFollowChanged",
                                                 "",
                                                 "maxDevicePixelRatioChanged",
                                                 "allExposed",
                                                 "accept",
                                                 "cancel",
                                                 "save",
                                                 "saveAs",
                                                 "copyImage",
                                                 "copyLocation",
                                                 "screenToFollow",
                                                 "QScreen*",
                                                 "maxDevicePixelRatio",
                                                 "captureWindows",
                                                 "QList<CaptureWindow*>"};

    QtMocHelpers::UintData qt_methods{
        // Signal 'screenToFollowChanged'
        QtMocHelpers::SignalData<void()>(1, 2, QMC::AccessPublic, QMetaType::Void),
        // Signal 'maxDevicePixelRatioChanged'
        QtMocHelpers::SignalData<void()>(3, 2, QMC::AccessPublic, QMetaType::Void),
        // Signal 'allExposed'
        QtMocHelpers::SignalData<void()>(4, 2, QMC::AccessPublic, QMetaType::Void),
        // Slot 'accept'
        QtMocHelpers::SlotData<bool()>(5, 2, QMC::AccessPublic, QMetaType::Bool),
        // Slot 'cancel'
        QtMocHelpers::SlotData<void()>(6, 2, QMC::AccessPublic, QMetaType::Void),
        // Slot 'save'
        QtMocHelpers::SlotData<void()>(7, 2, QMC::AccessPublic, QMetaType::Void),
        // Slot 'saveAs'
        QtMocHelpers::SlotData<void()>(8, 2, QMC::AccessPublic, QMetaType::Void),
        // Slot 'copyImage'
        QtMocHelpers::SlotData<void()>(9, 2, QMC::AccessPublic, QMetaType::Void),
        // Slot 'copyLocation'
        QtMocHelpers::SlotData<void()>(10, 2, QMC::AccessPublic, QMetaType::Void),
    };
    QtMocHelpers::UintData qt_properties{
        // property 'screenToFollow'
        QtMocHelpers::PropertyData<QScreen *>(11, 0x80000000 | 12, QMC::DefaultPropertyFlags | QMC::EnumOrFlag | QMC::Final, 0),
        // property 'maxDevicePixelRatio'
        QtMocHelpers::PropertyData<qreal>(13, QMetaType::QReal, QMC::DefaultPropertyFlags | QMC::Final, 1),
        // property 'captureWindows'
        QtMocHelpers::PropertyData<QList<CaptureWindow *>>(14, 0x80000000 | 15, QMC::DefaultPropertyFlags | QMC::EnumOrFlag | QMC::Constant | QMC::Final),
    };
    QtMocHelpers::UintData qt_enums{};
    return QtMocHelpers::metaObjectData<CaptureWindow, qt_meta_tag_ZN13CaptureWindowE_t>(QMC::MetaObjectFlag{},
                                                                                         qt_stringData,
                                                                                         qt_methods,
                                                                                         qt_properties,
                                                                                         qt_enums);
}
Q_CONSTINIT const QMetaObject CaptureWindow::staticMetaObject = {{QMetaObject::SuperData::link<SpectacleWindow::staticMetaObject>(),
                                                                  qt_staticMetaObjectStaticContent<qt_meta_tag_ZN13CaptureWindowE_t>.stringdata,
                                                                  qt_staticMetaObjectStaticContent<qt_meta_tag_ZN13CaptureWindowE_t>.data,
                                                                  qt_static_metacall,
                                                                  nullptr,
                                                                  qt_staticMetaObjectRelocatingContent<qt_meta_tag_ZN13CaptureWindowE_t>.metaTypes,
                                                                  nullptr}};

void CaptureWindow::qt_static_metacall(QObject *_o, QMetaObject::Call _c, int _id, void **_a)
{
    auto *_t = static_cast<CaptureWindow *>(_o);
    if (_c == QMetaObject::InvokeMetaMethod) {
        switch (_id) {
        case 0:
            _t->screenToFollowChanged();
            break;
        case 1:
            _t->maxDevicePixelRatioChanged();
            break;
        case 2:
            _t->allExposed();
            break;
        case 3: {
            bool _r = _t->accept();
            if (_a[0])
                *reinterpret_cast<bool *>(_a[0]) = std::move(_r);
        } break;
        case 4:
            _t->cancel();
            break;
        case 5:
            _t->save();
            break;
        case 6:
            _t->saveAs();
            break;
        case 7:
            _t->copyImage();
            break;
        case 8:
            _t->copyLocation();
            break;
        default:;
        }
    }
    if (_c == QMetaObject::IndexOfMethod) {
        if (QtMocHelpers::indexOfMethod<void (CaptureWindow::*)()>(_a, &CaptureWindow::screenToFollowChanged, 0))
            return;
        if (QtMocHelpers::indexOfMethod<void (CaptureWindow::*)()>(_a, &CaptureWindow::maxDevicePixelRatioChanged, 1))
            return;
        if (QtMocHelpers::indexOfMethod<void (CaptureWindow::*)()>(_a, &CaptureWindow::allExposed, 2))
            return;
    }
    if (_c == QMetaObject::RegisterPropertyMetaType) {
        switch (_id) {
        default:
            *reinterpret_cast<int *>(_a[0]) = -1;
            break;
        case 2:
            *reinterpret_cast<int *>(_a[0]) = qRegisterMetaType<QList<CaptureWindow *>>();
            break;
        case 0:
            *reinterpret_cast<int *>(_a[0]) = qRegisterMetaType<QScreen *>();
            break;
        }
    }
    if (_c == QMetaObject::ReadProperty) {
        void *_v = _a[0];
        switch (_id) {
        case 0:
            *reinterpret_cast<QScreen **>(_v) = _t->screenToFollow();
            break;
        case 1:
            *reinterpret_cast<qreal *>(_v) = _t->maxDevicePixelRatio();
            break;
        case 2:
            *reinterpret_cast<QList<CaptureWindow *> *>(_v) = _t->instances();
            break;
        default:
            break;
        }
    }
}

const QMetaObject *CaptureWindow::metaObject() const
{
    return QObject::d_ptr->metaObject ? QObject::d_ptr->dynamicMetaObject() : &staticMetaObject;
}

void *CaptureWindow::qt_metacast(const char *_clname)
{
    if (!_clname)
        return nullptr;
    if (!strcmp(_clname, qt_staticMetaObjectStaticContent<qt_meta_tag_ZN13CaptureWindowE_t>.strings))
        return static_cast<void *>(this);
    return SpectacleWindow::qt_metacast(_clname);
}

int CaptureWindow::qt_metacall(QMetaObject::Call _c, int _id, void **_a)
{
    _id = SpectacleWindow::qt_metacall(_c, _id, _a);
    if (_id < 0)
        return _id;
    if (_c == QMetaObject::InvokeMetaMethod) {
        if (_id < 9)
            qt_static_metacall(this, _c, _id, _a);
        _id -= 9;
    }
    if (_c == QMetaObject::RegisterMethodArgumentMetaType) {
        if (_id < 9)
            *reinterpret_cast<QMetaType *>(_a[0]) = QMetaType();
        _id -= 9;
    }
    if (_c == QMetaObject::ReadProperty || _c == QMetaObject::WriteProperty || _c == QMetaObject::ResetProperty || _c == QMetaObject::BindableProperty
        || _c == QMetaObject::RegisterPropertyMetaType) {
        qt_static_metacall(this, _c, _id, _a);
        _id -= 3;
    }
    return _id;
}

// SIGNAL 0
void CaptureWindow::screenToFollowChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 0, nullptr);
}

// SIGNAL 1
void CaptureWindow::maxDevicePixelRatioChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 1, nullptr);
}

// SIGNAL 2
void CaptureWindow::allExposed()
{
    QMetaObject::activate(this, &staticMetaObject, 2, nullptr);
}
QT_WARNING_POP
