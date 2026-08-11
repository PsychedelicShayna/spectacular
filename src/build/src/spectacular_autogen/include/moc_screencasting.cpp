/****************************************************************************
** Meta object code from reading C++ file 'screencasting.h'
**
** Created by: The Qt Meta Object Compiler version 69 (Qt 6.11.1)
**
** WARNING! All changes made in this file will be lost!
*****************************************************************************/

#include "../../../../Platforms/screencasting.h"
#include <QtCore/qmetatype.h>

#include <QtCore/qtmochelpers.h>

#include <memory>

#include <QtCore/qxptype_traits.h>
#if !defined(Q_MOC_OUTPUT_REVISION)
#error "The header file 'screencasting.h' doesn't include <QObject>."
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
struct qt_meta_tag_ZN19ScreencastingStreamE_t {
};
} // unnamed namespace

template<>
constexpr inline auto ScreencastingStream::qt_create_metaobjectdata<qt_meta_tag_ZN19ScreencastingStreamE_t>()
{
    namespace QMC = QtMocConstants;
    QtMocHelpers::StringRefStorage qt_stringData{"ScreencastingStream", "created", "", "nodeid", "failed", "error", "closed"};

    QtMocHelpers::UintData qt_methods{
        // Signal 'created'
        QtMocHelpers::SignalData<void(quint32)>(1,
                                                2,
                                                QMC::AccessPublic,
                                                QMetaType::Void,
                                                {{
                                                    {QMetaType::UInt, 3},
                                                }}),
        // Signal 'failed'
        QtMocHelpers::SignalData<void(const QString &)>(4,
                                                        2,
                                                        QMC::AccessPublic,
                                                        QMetaType::Void,
                                                        {{
                                                            {QMetaType::QString, 5},
                                                        }}),
        // Signal 'closed'
        QtMocHelpers::SignalData<void()>(6, 2, QMC::AccessPublic, QMetaType::Void),
    };
    QtMocHelpers::UintData qt_properties{};
    QtMocHelpers::UintData qt_enums{};
    return QtMocHelpers::metaObjectData<ScreencastingStream, qt_meta_tag_ZN19ScreencastingStreamE_t>(QMC::MetaObjectFlag{},
                                                                                                     qt_stringData,
                                                                                                     qt_methods,
                                                                                                     qt_properties,
                                                                                                     qt_enums);
}
Q_CONSTINIT const QMetaObject ScreencastingStream::staticMetaObject = {{QMetaObject::SuperData::link<QObject::staticMetaObject>(),
                                                                        qt_staticMetaObjectStaticContent<qt_meta_tag_ZN19ScreencastingStreamE_t>.stringdata,
                                                                        qt_staticMetaObjectStaticContent<qt_meta_tag_ZN19ScreencastingStreamE_t>.data,
                                                                        qt_static_metacall,
                                                                        nullptr,
                                                                        qt_staticMetaObjectRelocatingContent<qt_meta_tag_ZN19ScreencastingStreamE_t>.metaTypes,
                                                                        nullptr}};

void ScreencastingStream::qt_static_metacall(QObject *_o, QMetaObject::Call _c, int _id, void **_a)
{
    auto *_t = static_cast<ScreencastingStream *>(_o);
    if (_c == QMetaObject::InvokeMetaMethod) {
        switch (_id) {
        case 0:
            _t->created((*reinterpret_cast<std::add_pointer_t<quint32>>(_a[1])));
            break;
        case 1:
            _t->failed((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])));
            break;
        case 2:
            _t->closed();
            break;
        default:;
        }
    }
    if (_c == QMetaObject::IndexOfMethod) {
        if (QtMocHelpers::indexOfMethod<void (ScreencastingStream::*)(quint32)>(_a, &ScreencastingStream::created, 0))
            return;
        if (QtMocHelpers::indexOfMethod<void (ScreencastingStream::*)(const QString &)>(_a, &ScreencastingStream::failed, 1))
            return;
        if (QtMocHelpers::indexOfMethod<void (ScreencastingStream::*)()>(_a, &ScreencastingStream::closed, 2))
            return;
    }
}

const QMetaObject *ScreencastingStream::metaObject() const
{
    return QObject::d_ptr->metaObject ? QObject::d_ptr->dynamicMetaObject() : &staticMetaObject;
}

void *ScreencastingStream::qt_metacast(const char *_clname)
{
    if (!_clname)
        return nullptr;
    if (!strcmp(_clname, qt_staticMetaObjectStaticContent<qt_meta_tag_ZN19ScreencastingStreamE_t>.strings))
        return static_cast<void *>(this);
    return QObject::qt_metacast(_clname);
}

int ScreencastingStream::qt_metacall(QMetaObject::Call _c, int _id, void **_a)
{
    _id = QObject::qt_metacall(_c, _id, _a);
    if (_id < 0)
        return _id;
    if (_c == QMetaObject::InvokeMetaMethod) {
        if (_id < 3)
            qt_static_metacall(this, _c, _id, _a);
        _id -= 3;
    }
    if (_c == QMetaObject::RegisterMethodArgumentMetaType) {
        if (_id < 3)
            *reinterpret_cast<QMetaType *>(_a[0]) = QMetaType();
        _id -= 3;
    }
    return _id;
}

// SIGNAL 0
void ScreencastingStream::created(quint32 _t1)
{
    QMetaObject::activate<void>(this, &staticMetaObject, 0, nullptr, _t1);
}

// SIGNAL 1
void ScreencastingStream::failed(const QString &_t1)
{
    QMetaObject::activate<void>(this, &staticMetaObject, 1, nullptr, _t1);
}

// SIGNAL 2
void ScreencastingStream::closed()
{
    QMetaObject::activate(this, &staticMetaObject, 2, nullptr);
}
namespace
{
struct qt_meta_tag_ZN13ScreencastingE_t {
};
} // unnamed namespace

template<>
constexpr inline auto Screencasting::qt_create_metaobjectdata<qt_meta_tag_ZN13ScreencastingE_t>()
{
    namespace QMC = QtMocConstants;
    QtMocHelpers::StringRefStorage
        qt_stringData{"Screencasting", "initialized", "", "removed", "sourcesChanged", "CursorMode", "Hidden", "Embedded", "Metadata"};

    QtMocHelpers::UintData qt_methods{
        // Signal 'initialized'
        QtMocHelpers::SignalData<void()>(1, 2, QMC::AccessPublic, QMetaType::Void),
        // Signal 'removed'
        QtMocHelpers::SignalData<void()>(3, 2, QMC::AccessPublic, QMetaType::Void),
        // Signal 'sourcesChanged'
        QtMocHelpers::SignalData<void()>(4, 2, QMC::AccessPublic, QMetaType::Void),
    };
    QtMocHelpers::UintData qt_properties{};
    QtMocHelpers::UintData qt_enums{
        // enum 'CursorMode'
        QtMocHelpers::EnumData<enum CursorMode>(5, 5, QMC::EnumFlags{})
            .add({
                {6, CursorMode::Hidden},
                {7, CursorMode::Embedded},
                {8, CursorMode::Metadata},
            }),
    };
    return QtMocHelpers::metaObjectData<Screencasting, qt_meta_tag_ZN13ScreencastingE_t>(QMC::MetaObjectFlag{},
                                                                                         qt_stringData,
                                                                                         qt_methods,
                                                                                         qt_properties,
                                                                                         qt_enums);
}
Q_CONSTINIT const QMetaObject Screencasting::staticMetaObject = {{QMetaObject::SuperData::link<QObject::staticMetaObject>(),
                                                                  qt_staticMetaObjectStaticContent<qt_meta_tag_ZN13ScreencastingE_t>.stringdata,
                                                                  qt_staticMetaObjectStaticContent<qt_meta_tag_ZN13ScreencastingE_t>.data,
                                                                  qt_static_metacall,
                                                                  nullptr,
                                                                  qt_staticMetaObjectRelocatingContent<qt_meta_tag_ZN13ScreencastingE_t>.metaTypes,
                                                                  nullptr}};

void Screencasting::qt_static_metacall(QObject *_o, QMetaObject::Call _c, int _id, void **_a)
{
    auto *_t = static_cast<Screencasting *>(_o);
    if (_c == QMetaObject::InvokeMetaMethod) {
        switch (_id) {
        case 0:
            _t->initialized();
            break;
        case 1:
            _t->removed();
            break;
        case 2:
            _t->sourcesChanged();
            break;
        default:;
        }
    }
    if (_c == QMetaObject::IndexOfMethod) {
        if (QtMocHelpers::indexOfMethod<void (Screencasting::*)()>(_a, &Screencasting::initialized, 0))
            return;
        if (QtMocHelpers::indexOfMethod<void (Screencasting::*)()>(_a, &Screencasting::removed, 1))
            return;
        if (QtMocHelpers::indexOfMethod<void (Screencasting::*)()>(_a, &Screencasting::sourcesChanged, 2))
            return;
    }
}

const QMetaObject *Screencasting::metaObject() const
{
    return QObject::d_ptr->metaObject ? QObject::d_ptr->dynamicMetaObject() : &staticMetaObject;
}

void *Screencasting::qt_metacast(const char *_clname)
{
    if (!_clname)
        return nullptr;
    if (!strcmp(_clname, qt_staticMetaObjectStaticContent<qt_meta_tag_ZN13ScreencastingE_t>.strings))
        return static_cast<void *>(this);
    return QObject::qt_metacast(_clname);
}

int Screencasting::qt_metacall(QMetaObject::Call _c, int _id, void **_a)
{
    _id = QObject::qt_metacall(_c, _id, _a);
    if (_id < 0)
        return _id;
    if (_c == QMetaObject::InvokeMetaMethod) {
        if (_id < 3)
            qt_static_metacall(this, _c, _id, _a);
        _id -= 3;
    }
    if (_c == QMetaObject::RegisterMethodArgumentMetaType) {
        if (_id < 3)
            *reinterpret_cast<QMetaType *>(_a[0]) = QMetaType();
        _id -= 3;
    }
    return _id;
}

// SIGNAL 0
void Screencasting::initialized()
{
    QMetaObject::activate(this, &staticMetaObject, 0, nullptr);
}

// SIGNAL 1
void Screencasting::removed()
{
    QMetaObject::activate(this, &staticMetaObject, 1, nullptr);
}

// SIGNAL 2
void Screencasting::sourcesChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 2, nullptr);
}
QT_WARNING_POP
