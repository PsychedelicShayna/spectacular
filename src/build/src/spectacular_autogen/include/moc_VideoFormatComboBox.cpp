/****************************************************************************
** Meta object code from reading C++ file 'VideoFormatComboBox.h'
**
** Created by: The Qt Meta Object Compiler version 69 (Qt 6.11.1)
**
** WARNING! All changes made in this file will be lost!
*****************************************************************************/

#include "../../../../Gui/SettingsDialog/VideoFormatComboBox.h"
#include <QtCore/qmetatype.h>

#include <QtCore/qtmochelpers.h>

#include <memory>

#include <QtCore/qxptype_traits.h>
#if !defined(Q_MOC_OUTPUT_REVISION)
#error "The header file 'VideoFormatComboBox.h' doesn't include <QObject>."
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
struct qt_meta_tag_ZN19VideoFormatComboBoxE_t {
};
} // unnamed namespace

template<>
constexpr inline auto VideoFormatComboBox::qt_create_metaobjectdata<qt_meta_tag_ZN19VideoFormatComboBoxE_t>()
{
    namespace QMC = QtMocConstants;
    QtMocHelpers::StringRefStorage qt_stringData{"VideoFormatComboBox", "currentFormatChanged", "", "currentFormat", "VideoPlatform::Format"};

    QtMocHelpers::UintData qt_methods{
        // Signal 'currentFormatChanged'
        QtMocHelpers::SignalData<void()>(1, 2, QMC::AccessPublic, QMetaType::Void),
    };
    QtMocHelpers::UintData qt_properties{
        // property 'currentFormat'
        QtMocHelpers::PropertyData<VideoPlatform::Format>(3, 0x80000000 | 4, QMC::DefaultPropertyFlags | QMC::Writable | QMC::EnumOrFlag | QMC::StdCppSet, 0),
    };
    QtMocHelpers::UintData qt_enums{};
    return QtMocHelpers::metaObjectData<VideoFormatComboBox, qt_meta_tag_ZN19VideoFormatComboBoxE_t>(QMC::MetaObjectFlag{},
                                                                                                     qt_stringData,
                                                                                                     qt_methods,
                                                                                                     qt_properties,
                                                                                                     qt_enums);
}
Q_CONSTINIT static const QMetaObject::SuperData qt_meta_extradata_ZN19VideoFormatComboBoxE[] = {QMetaObject::SuperData::link<VideoPlatform::staticMetaObject>(),
                                                                                                nullptr};

Q_CONSTINIT const QMetaObject VideoFormatComboBox::staticMetaObject = {{QMetaObject::SuperData::link<QComboBox::staticMetaObject>(),
                                                                        qt_staticMetaObjectStaticContent<qt_meta_tag_ZN19VideoFormatComboBoxE_t>.stringdata,
                                                                        qt_staticMetaObjectStaticContent<qt_meta_tag_ZN19VideoFormatComboBoxE_t>.data,
                                                                        qt_static_metacall,
                                                                        qt_meta_extradata_ZN19VideoFormatComboBoxE,
                                                                        qt_staticMetaObjectRelocatingContent<qt_meta_tag_ZN19VideoFormatComboBoxE_t>.metaTypes,
                                                                        nullptr}};

void VideoFormatComboBox::qt_static_metacall(QObject *_o, QMetaObject::Call _c, int _id, void **_a)
{
    auto *_t = static_cast<VideoFormatComboBox *>(_o);
    if (_c == QMetaObject::InvokeMetaMethod) {
        switch (_id) {
        case 0:
            _t->currentFormatChanged();
            break;
        default:;
        }
    }
    if (_c == QMetaObject::IndexOfMethod) {
        if (QtMocHelpers::indexOfMethod<void (VideoFormatComboBox::*)()>(_a, &VideoFormatComboBox::currentFormatChanged, 0))
            return;
    }
    if (_c == QMetaObject::ReadProperty) {
        void *_v = _a[0];
        switch (_id) {
        case 0:
            *reinterpret_cast<VideoPlatform::Format *>(_v) = _t->currentFormat();
            break;
        default:
            break;
        }
    }
    if (_c == QMetaObject::WriteProperty) {
        void *_v = _a[0];
        switch (_id) {
        case 0:
            _t->setCurrentFormat(*reinterpret_cast<VideoPlatform::Format *>(_v));
            break;
        default:
            break;
        }
    }
}

const QMetaObject *VideoFormatComboBox::metaObject() const
{
    return QObject::d_ptr->metaObject ? QObject::d_ptr->dynamicMetaObject() : &staticMetaObject;
}

void *VideoFormatComboBox::qt_metacast(const char *_clname)
{
    if (!_clname)
        return nullptr;
    if (!strcmp(_clname, qt_staticMetaObjectStaticContent<qt_meta_tag_ZN19VideoFormatComboBoxE_t>.strings))
        return static_cast<void *>(this);
    return QComboBox::qt_metacast(_clname);
}

int VideoFormatComboBox::qt_metacall(QMetaObject::Call _c, int _id, void **_a)
{
    _id = QComboBox::qt_metacall(_c, _id, _a);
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
    if (_c == QMetaObject::ReadProperty || _c == QMetaObject::WriteProperty || _c == QMetaObject::ResetProperty || _c == QMetaObject::BindableProperty
        || _c == QMetaObject::RegisterPropertyMetaType) {
        qt_static_metacall(this, _c, _id, _a);
        _id -= 1;
    }
    return _id;
}

// SIGNAL 0
void VideoFormatComboBox::currentFormatChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 0, nullptr);
}
QT_WARNING_POP
