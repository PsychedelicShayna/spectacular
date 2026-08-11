/****************************************************************************
** Meta object code from reading C++ file 'ImagePlatformXcb.h'
**
** Created by: The Qt Meta Object Compiler version 69 (Qt 6.11.1)
**
** WARNING! All changes made in this file will be lost!
*****************************************************************************/

#include "../../../../Platforms/ImagePlatformXcb.h"
#include <QtCore/qmetatype.h>

#include <QtCore/qtmochelpers.h>

#include <memory>

#include <QtCore/qxptype_traits.h>
#if !defined(Q_MOC_OUTPUT_REVISION)
#error "The header file 'ImagePlatformXcb.h' doesn't include <QObject>."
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
struct qt_meta_tag_ZN16ImagePlatformXcbE_t {
};
} // unnamed namespace

template<>
constexpr inline auto ImagePlatformXcb::qt_create_metaobjectdata<qt_meta_tag_ZN16ImagePlatformXcbE_t>()
{
    namespace QMC = QtMocConstants;
    QtMocHelpers::StringRefStorage qt_stringData{"ImagePlatformXcb",
                                                 "doGrab",
                                                 "",
                                                 "ImagePlatform::ShutterMode",
                                                 "shutterMode",
                                                 "ImagePlatform::GrabMode",
                                                 "grabMode",
                                                 "includePointer",
                                                 "includeDecorations",
                                                 "includeShadow",
                                                 "updateSupportedGrabModes",
                                                 "doGrabNow",
                                                 "doGrabOnClick"};

    QtMocHelpers::UintData qt_methods{
        // Slot 'doGrab'
        QtMocHelpers::SlotData<void(ImagePlatform::ShutterMode, ImagePlatform::GrabMode, bool, bool, bool)>(1,
                                                                                                            2,
                                                                                                            QMC::AccessPublic,
                                                                                                            QMetaType::Void,
                                                                                                            {{
                                                                                                                {0x80000000 | 3, 4},
                                                                                                                {0x80000000 | 5, 6},
                                                                                                                {QMetaType::Bool, 7},
                                                                                                                {QMetaType::Bool, 8},
                                                                                                                {QMetaType::Bool, 9},
                                                                                                            }}),
        // Slot 'updateSupportedGrabModes'
        QtMocHelpers::SlotData<void()>(10, 2, QMC::AccessPrivate, QMetaType::Void),
        // Slot 'doGrabNow'
        QtMocHelpers::SlotData<void(ImagePlatform::GrabMode, bool, bool, bool)>(11,
                                                                                2,
                                                                                QMC::AccessPrivate,
                                                                                QMetaType::Void,
                                                                                {{
                                                                                    {0x80000000 | 5, 6},
                                                                                    {QMetaType::Bool, 7},
                                                                                    {QMetaType::Bool, 8},
                                                                                    {QMetaType::Bool, 9},
                                                                                }}),
        // Slot 'doGrabOnClick'
        QtMocHelpers::SlotData<void(ImagePlatform::GrabMode, bool, bool, bool)>(12,
                                                                                2,
                                                                                QMC::AccessPrivate,
                                                                                QMetaType::Void,
                                                                                {{
                                                                                    {0x80000000 | 5, 6},
                                                                                    {QMetaType::Bool, 7},
                                                                                    {QMetaType::Bool, 8},
                                                                                    {QMetaType::Bool, 9},
                                                                                }}),
    };
    QtMocHelpers::UintData qt_properties{};
    QtMocHelpers::UintData qt_enums{};
    return QtMocHelpers::metaObjectData<ImagePlatformXcb, qt_meta_tag_ZN16ImagePlatformXcbE_t>(QMC::MetaObjectFlag{},
                                                                                               qt_stringData,
                                                                                               qt_methods,
                                                                                               qt_properties,
                                                                                               qt_enums);
}
Q_CONSTINIT const QMetaObject ImagePlatformXcb::staticMetaObject = {{QMetaObject::SuperData::link<ImagePlatform::staticMetaObject>(),
                                                                     qt_staticMetaObjectStaticContent<qt_meta_tag_ZN16ImagePlatformXcbE_t>.stringdata,
                                                                     qt_staticMetaObjectStaticContent<qt_meta_tag_ZN16ImagePlatformXcbE_t>.data,
                                                                     qt_static_metacall,
                                                                     nullptr,
                                                                     qt_staticMetaObjectRelocatingContent<qt_meta_tag_ZN16ImagePlatformXcbE_t>.metaTypes,
                                                                     nullptr}};

void ImagePlatformXcb::qt_static_metacall(QObject *_o, QMetaObject::Call _c, int _id, void **_a)
{
    auto *_t = static_cast<ImagePlatformXcb *>(_o);
    if (_c == QMetaObject::InvokeMetaMethod) {
        switch (_id) {
        case 0:
            _t->doGrab((*reinterpret_cast<std::add_pointer_t<ImagePlatform::ShutterMode>>(_a[1])),
                       (*reinterpret_cast<std::add_pointer_t<ImagePlatform::GrabMode>>(_a[2])),
                       (*reinterpret_cast<std::add_pointer_t<bool>>(_a[3])),
                       (*reinterpret_cast<std::add_pointer_t<bool>>(_a[4])),
                       (*reinterpret_cast<std::add_pointer_t<bool>>(_a[5])));
            break;
        case 1:
            _t->updateSupportedGrabModes();
            break;
        case 2:
            _t->doGrabNow((*reinterpret_cast<std::add_pointer_t<ImagePlatform::GrabMode>>(_a[1])),
                          (*reinterpret_cast<std::add_pointer_t<bool>>(_a[2])),
                          (*reinterpret_cast<std::add_pointer_t<bool>>(_a[3])),
                          (*reinterpret_cast<std::add_pointer_t<bool>>(_a[4])));
            break;
        case 3:
            _t->doGrabOnClick((*reinterpret_cast<std::add_pointer_t<ImagePlatform::GrabMode>>(_a[1])),
                              (*reinterpret_cast<std::add_pointer_t<bool>>(_a[2])),
                              (*reinterpret_cast<std::add_pointer_t<bool>>(_a[3])),
                              (*reinterpret_cast<std::add_pointer_t<bool>>(_a[4])));
            break;
        default:;
        }
    }
}

const QMetaObject *ImagePlatformXcb::metaObject() const
{
    return QObject::d_ptr->metaObject ? QObject::d_ptr->dynamicMetaObject() : &staticMetaObject;
}

void *ImagePlatformXcb::qt_metacast(const char *_clname)
{
    if (!_clname)
        return nullptr;
    if (!strcmp(_clname, qt_staticMetaObjectStaticContent<qt_meta_tag_ZN16ImagePlatformXcbE_t>.strings))
        return static_cast<void *>(this);
    return ImagePlatform::qt_metacast(_clname);
}

int ImagePlatformXcb::qt_metacall(QMetaObject::Call _c, int _id, void **_a)
{
    _id = ImagePlatform::qt_metacall(_c, _id, _a);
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
