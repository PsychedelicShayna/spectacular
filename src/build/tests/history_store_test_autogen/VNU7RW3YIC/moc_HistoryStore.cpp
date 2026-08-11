/****************************************************************************
** Meta object code from reading C++ file 'HistoryStore.h'
**
** Created by: The Qt Meta Object Compiler version 69 (Qt 6.11.1)
**
** WARNING! All changes made in this file will be lost!
*****************************************************************************/

#include "../../../../HistoryStore.h"
#include <QtCore/qmetatype.h>

#include <QtCore/qtmochelpers.h>

#include <memory>

#include <QtCore/qxptype_traits.h>
#if !defined(Q_MOC_OUTPUT_REVISION)
#error "The header file 'HistoryStore.h' doesn't include <QObject>."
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
struct qt_meta_tag_ZN12HistoryModelE_t {
};
} // unnamed namespace

template<>
constexpr inline auto HistoryModel::qt_create_metaobjectdata<qt_meta_tag_ZN12HistoryModelE_t>()
{
    namespace QMC = QtMocConstants;
    QtMocHelpers::StringRefStorage qt_stringData{"HistoryModel",
                                                 "countChanged",
                                                 "",
                                                 "currentIndexChanged",
                                                 "count",
                                                 "currentIndex",
                                                 "currentUrl",
                                                 "QUrl",
                                                 "currentTitle",
                                                 "currentAvailable",
                                                 "Role",
                                                 "IdRole",
                                                 "UrlRole",
                                                 "OriginRole",
                                                 "TimestampRole",
                                                 "TitleRole",
                                                 "ManagedRole",
                                                 "AvailableRole"};

    QtMocHelpers::UintData qt_methods{
        // Signal 'countChanged'
        QtMocHelpers::SignalData<void()>(1, 2, QMC::AccessPublic, QMetaType::Void),
        // Signal 'currentIndexChanged'
        QtMocHelpers::SignalData<void()>(3, 2, QMC::AccessPublic, QMetaType::Void),
    };
    QtMocHelpers::UintData qt_properties{
        // property 'count'
        QtMocHelpers::PropertyData<int>(4, QMetaType::Int, QMC::DefaultPropertyFlags | QMC::Final, 0),
        // property 'currentIndex'
        QtMocHelpers::PropertyData<int>(5, QMetaType::Int, QMC::DefaultPropertyFlags | QMC::Writable | QMC::StdCppSet | QMC::Final, 1),
        // property 'currentUrl'
        QtMocHelpers::PropertyData<QUrl>(6, 0x80000000 | 7, QMC::DefaultPropertyFlags | QMC::EnumOrFlag | QMC::Final, 1),
        // property 'currentTitle'
        QtMocHelpers::PropertyData<QString>(8, QMetaType::QString, QMC::DefaultPropertyFlags | QMC::Final, 1),
        // property 'currentAvailable'
        QtMocHelpers::PropertyData<bool>(9, QMetaType::Bool, QMC::DefaultPropertyFlags | QMC::Final, 1),
    };
    QtMocHelpers::UintData qt_enums{
        // enum 'Role'
        QtMocHelpers::EnumData<enum Role>(10, 10, QMC::EnumFlags{})
            .add({
                {11, Role::IdRole},
                {12, Role::UrlRole},
                {13, Role::OriginRole},
                {14, Role::TimestampRole},
                {15, Role::TitleRole},
                {16, Role::ManagedRole},
                {17, Role::AvailableRole},
            }),
    };
    return QtMocHelpers::metaObjectData<HistoryModel, qt_meta_tag_ZN12HistoryModelE_t>(QMC::MetaObjectFlag{},
                                                                                       qt_stringData,
                                                                                       qt_methods,
                                                                                       qt_properties,
                                                                                       qt_enums);
}
Q_CONSTINIT const QMetaObject HistoryModel::staticMetaObject = {{QMetaObject::SuperData::link<QAbstractListModel::staticMetaObject>(),
                                                                 qt_staticMetaObjectStaticContent<qt_meta_tag_ZN12HistoryModelE_t>.stringdata,
                                                                 qt_staticMetaObjectStaticContent<qt_meta_tag_ZN12HistoryModelE_t>.data,
                                                                 qt_static_metacall,
                                                                 nullptr,
                                                                 qt_staticMetaObjectRelocatingContent<qt_meta_tag_ZN12HistoryModelE_t>.metaTypes,
                                                                 nullptr}};

void HistoryModel::qt_static_metacall(QObject *_o, QMetaObject::Call _c, int _id, void **_a)
{
    auto *_t = static_cast<HistoryModel *>(_o);
    if (_c == QMetaObject::InvokeMetaMethod) {
        switch (_id) {
        case 0:
            _t->countChanged();
            break;
        case 1:
            _t->currentIndexChanged();
            break;
        default:;
        }
    }
    if (_c == QMetaObject::IndexOfMethod) {
        if (QtMocHelpers::indexOfMethod<void (HistoryModel::*)()>(_a, &HistoryModel::countChanged, 0))
            return;
        if (QtMocHelpers::indexOfMethod<void (HistoryModel::*)()>(_a, &HistoryModel::currentIndexChanged, 1))
            return;
    }
    if (_c == QMetaObject::ReadProperty) {
        void *_v = _a[0];
        switch (_id) {
        case 0:
            *reinterpret_cast<int *>(_v) = _t->rowCount();
            break;
        case 1:
            *reinterpret_cast<int *>(_v) = _t->currentIndex();
            break;
        case 2:
            *reinterpret_cast<QUrl *>(_v) = _t->currentUrl();
            break;
        case 3:
            *reinterpret_cast<QString *>(_v) = _t->currentTitle();
            break;
        case 4:
            *reinterpret_cast<bool *>(_v) = _t->currentAvailable();
            break;
        default:
            break;
        }
    }
    if (_c == QMetaObject::WriteProperty) {
        void *_v = _a[0];
        switch (_id) {
        case 1:
            _t->setCurrentIndex(*reinterpret_cast<int *>(_v));
            break;
        default:
            break;
        }
    }
}

const QMetaObject *HistoryModel::metaObject() const
{
    return QObject::d_ptr->metaObject ? QObject::d_ptr->dynamicMetaObject() : &staticMetaObject;
}

void *HistoryModel::qt_metacast(const char *_clname)
{
    if (!_clname)
        return nullptr;
    if (!strcmp(_clname, qt_staticMetaObjectStaticContent<qt_meta_tag_ZN12HistoryModelE_t>.strings))
        return static_cast<void *>(this);
    return QAbstractListModel::qt_metacast(_clname);
}

int HistoryModel::qt_metacall(QMetaObject::Call _c, int _id, void **_a)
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
        _id -= 5;
    }
    return _id;
}

// SIGNAL 0
void HistoryModel::countChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 0, nullptr);
}

// SIGNAL 1
void HistoryModel::currentIndexChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 1, nullptr);
}
namespace
{
struct qt_meta_tag_ZN12HistoryStoreE_t {
};
} // unnamed namespace

template<>
constexpr inline auto HistoryStore::qt_create_metaobjectdata<qt_meta_tag_ZN12HistoryStoreE_t>()
{
    namespace QMC = QtMocConstants;
    QtMocHelpers::StringRefStorage qt_stringData{"HistoryStore", "errorMessage", "", "message"};

    QtMocHelpers::UintData qt_methods{
        // Signal 'errorMessage'
        QtMocHelpers::SignalData<void(const QString &)>(1,
                                                        2,
                                                        QMC::AccessPublic,
                                                        QMetaType::Void,
                                                        {{
                                                            {QMetaType::QString, 3},
                                                        }}),
    };
    QtMocHelpers::UintData qt_properties{};
    QtMocHelpers::UintData qt_enums{};
    return QtMocHelpers::metaObjectData<HistoryStore, qt_meta_tag_ZN12HistoryStoreE_t>(QMC::MetaObjectFlag{},
                                                                                       qt_stringData,
                                                                                       qt_methods,
                                                                                       qt_properties,
                                                                                       qt_enums);
}
Q_CONSTINIT const QMetaObject HistoryStore::staticMetaObject = {{QMetaObject::SuperData::link<QObject::staticMetaObject>(),
                                                                 qt_staticMetaObjectStaticContent<qt_meta_tag_ZN12HistoryStoreE_t>.stringdata,
                                                                 qt_staticMetaObjectStaticContent<qt_meta_tag_ZN12HistoryStoreE_t>.data,
                                                                 qt_static_metacall,
                                                                 nullptr,
                                                                 qt_staticMetaObjectRelocatingContent<qt_meta_tag_ZN12HistoryStoreE_t>.metaTypes,
                                                                 nullptr}};

void HistoryStore::qt_static_metacall(QObject *_o, QMetaObject::Call _c, int _id, void **_a)
{
    auto *_t = static_cast<HistoryStore *>(_o);
    if (_c == QMetaObject::InvokeMetaMethod) {
        switch (_id) {
        case 0:
            _t->errorMessage((*reinterpret_cast<std::add_pointer_t<QString>>(_a[1])));
            break;
        default:;
        }
    }
    if (_c == QMetaObject::IndexOfMethod) {
        if (QtMocHelpers::indexOfMethod<void (HistoryStore::*)(const QString &)>(_a, &HistoryStore::errorMessage, 0))
            return;
    }
}

const QMetaObject *HistoryStore::metaObject() const
{
    return QObject::d_ptr->metaObject ? QObject::d_ptr->dynamicMetaObject() : &staticMetaObject;
}

void *HistoryStore::qt_metacast(const char *_clname)
{
    if (!_clname)
        return nullptr;
    if (!strcmp(_clname, qt_staticMetaObjectStaticContent<qt_meta_tag_ZN12HistoryStoreE_t>.strings))
        return static_cast<void *>(this);
    return QObject::qt_metacast(_clname);
}

int HistoryStore::qt_metacall(QMetaObject::Call _c, int _id, void **_a)
{
    _id = QObject::qt_metacall(_c, _id, _a);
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

// SIGNAL 0
void HistoryStore::errorMessage(const QString &_t1)
{
    QMetaObject::activate<void>(this, &staticMetaObject, 0, nullptr, _t1);
}
QT_WARNING_POP
