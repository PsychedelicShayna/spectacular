/****************************************************************************
** Meta object code from reading C++ file 'DocumentSession.h'
**
** Created by: The Qt Meta Object Compiler version 69 (Qt 6.11.1)
**
** WARNING! All changes made in this file will be lost!
*****************************************************************************/

#include "../../../../DocumentSession.h"
#include <QtCore/qmetatype.h>

#include <QtCore/qtmochelpers.h>

#include <memory>

#include <QtCore/qxptype_traits.h>
#if !defined(Q_MOC_OUTPUT_REVISION)
#error "The header file 'DocumentSession.h' doesn't include <QObject>."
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
struct qt_meta_tag_ZN15DocumentSessionE_t {
};
} // unnamed namespace

template<>
constexpr inline auto DocumentSession::qt_create_metaobjectdata<qt_meta_tag_ZN15DocumentSessionE_t>()
{
    namespace QMC = QtMocConstants;
    QtMocHelpers::StringRefStorage qt_stringData{"DocumentSession",
                                                 "QML.Element",
                                                 "auto",
                                                 "QML.Creatable",
                                                 "false",
                                                 "QML.UncreatableReason",
                                                 "Document sessions are owned by Spectacular",
                                                 "saveUrlChanged",
                                                 "",
                                                 "suggestedSaveUrlChanged",
                                                 "historyIdChanged",
                                                 "titleChanged",
                                                 "revisionChanged",
                                                 "dirtyChanged",
                                                 "zoomChanged",
                                                 "viewportPositionChanged",
                                                 "origin",
                                                 "DocumentOrigin",
                                                 "document",
                                                 "AnnotationDocument*",
                                                 "sourceUrl",
                                                 "QUrl",
                                                 "saveUrl",
                                                 "suggestedSaveUrl",
                                                 "historyId",
                                                 "title",
                                                 "timestamp",
                                                 "revision",
                                                 "dirty",
                                                 "zoom",
                                                 "viewportPosition",
                                                 "QPointF",
                                                 "Capture",
                                                 "OpenedFile",
                                                 "BlankCanvas",
                                                 "HistoryFile"};

    QtMocHelpers::UintData qt_methods{
        // Signal 'saveUrlChanged'
        QtMocHelpers::SignalData<void()>(7, 8, QMC::AccessPublic, QMetaType::Void),
        // Signal 'suggestedSaveUrlChanged'
        QtMocHelpers::SignalData<void()>(9, 8, QMC::AccessPublic, QMetaType::Void),
        // Signal 'historyIdChanged'
        QtMocHelpers::SignalData<void()>(10, 8, QMC::AccessPublic, QMetaType::Void),
        // Signal 'titleChanged'
        QtMocHelpers::SignalData<void()>(11, 8, QMC::AccessPublic, QMetaType::Void),
        // Signal 'revisionChanged'
        QtMocHelpers::SignalData<void()>(12, 8, QMC::AccessPublic, QMetaType::Void),
        // Signal 'dirtyChanged'
        QtMocHelpers::SignalData<void()>(13, 8, QMC::AccessPublic, QMetaType::Void),
        // Signal 'zoomChanged'
        QtMocHelpers::SignalData<void()>(14, 8, QMC::AccessPublic, QMetaType::Void),
        // Signal 'viewportPositionChanged'
        QtMocHelpers::SignalData<void()>(15, 8, QMC::AccessPublic, QMetaType::Void),
    };
    QtMocHelpers::UintData qt_properties{
        // property 'origin'
        QtMocHelpers::PropertyData<enum DocumentOrigin>(16, 0x80000000 | 17, QMC::DefaultPropertyFlags | QMC::EnumOrFlag | QMC::Constant | QMC::Final),
        // property 'document'
        QtMocHelpers::PropertyData<AnnotationDocument *>(18, 0x80000000 | 19, QMC::DefaultPropertyFlags | QMC::EnumOrFlag | QMC::Constant | QMC::Final),
        // property 'sourceUrl'
        QtMocHelpers::PropertyData<QUrl>(20, 0x80000000 | 21, QMC::DefaultPropertyFlags | QMC::EnumOrFlag | QMC::Constant | QMC::Final),
        // property 'saveUrl'
        QtMocHelpers::PropertyData<QUrl>(22, 0x80000000 | 21, QMC::DefaultPropertyFlags | QMC::EnumOrFlag | QMC::Final, 0),
        // property 'suggestedSaveUrl'
        QtMocHelpers::PropertyData<QUrl>(23, 0x80000000 | 21, QMC::DefaultPropertyFlags | QMC::Writable | QMC::EnumOrFlag | QMC::StdCppSet | QMC::Final, 1),
        // property 'historyId'
        QtMocHelpers::PropertyData<QString>(24, QMetaType::QString, QMC::DefaultPropertyFlags | QMC::Final, 2),
        // property 'title'
        QtMocHelpers::PropertyData<QString>(25, QMetaType::QString, QMC::DefaultPropertyFlags | QMC::Final, 3),
        // property 'timestamp'
        QtMocHelpers::PropertyData<QDateTime>(26, QMetaType::QDateTime, QMC::DefaultPropertyFlags | QMC::Constant | QMC::Final),
        // property 'revision'
        QtMocHelpers::PropertyData<quint64>(27, QMetaType::ULongLong, QMC::DefaultPropertyFlags | QMC::Final, 4),
        // property 'dirty'
        QtMocHelpers::PropertyData<bool>(28, QMetaType::Bool, QMC::DefaultPropertyFlags | QMC::Final, 5),
        // property 'zoom'
        QtMocHelpers::PropertyData<qreal>(29, QMetaType::QReal, QMC::DefaultPropertyFlags | QMC::Writable | QMC::StdCppSet | QMC::Final, 6),
        // property 'viewportPosition'
        QtMocHelpers::PropertyData<QPointF>(30, 0x80000000 | 31, QMC::DefaultPropertyFlags | QMC::Writable | QMC::EnumOrFlag | QMC::StdCppSet | QMC::Final, 7),
    };
    QtMocHelpers::UintData qt_enums{
        // enum 'DocumentOrigin'
        QtMocHelpers::EnumData<enum DocumentOrigin>(17, 17, QMC::EnumIsScoped)
            .add({
                {32, DocumentOrigin::Capture},
                {33, DocumentOrigin::OpenedFile},
                {34, DocumentOrigin::BlankCanvas},
                {35, DocumentOrigin::HistoryFile},
            }),
    };
    QtMocHelpers::UintData qt_constructors{};
    QtMocHelpers::ClassInfos qt_classinfo({
        {1, 2},
        {3, 4},
        {5, 6},
    });
    return QtMocHelpers::metaObjectData<DocumentSession, void>(QMC::MetaObjectFlag{},
                                                               qt_stringData,
                                                               qt_methods,
                                                               qt_properties,
                                                               qt_enums,
                                                               qt_constructors,
                                                               qt_classinfo);
}
Q_CONSTINIT const QMetaObject DocumentSession::staticMetaObject = {{QMetaObject::SuperData::link<QObject::staticMetaObject>(),
                                                                    qt_staticMetaObjectStaticContent<qt_meta_tag_ZN15DocumentSessionE_t>.stringdata,
                                                                    qt_staticMetaObjectStaticContent<qt_meta_tag_ZN15DocumentSessionE_t>.data,
                                                                    qt_static_metacall,
                                                                    nullptr,
                                                                    qt_staticMetaObjectRelocatingContent<qt_meta_tag_ZN15DocumentSessionE_t>.metaTypes,
                                                                    nullptr}};

void DocumentSession::qt_static_metacall(QObject *_o, QMetaObject::Call _c, int _id, void **_a)
{
    auto *_t = static_cast<DocumentSession *>(_o);
    if (_c == QMetaObject::InvokeMetaMethod) {
        switch (_id) {
        case 0:
            _t->saveUrlChanged();
            break;
        case 1:
            _t->suggestedSaveUrlChanged();
            break;
        case 2:
            _t->historyIdChanged();
            break;
        case 3:
            _t->titleChanged();
            break;
        case 4:
            _t->revisionChanged();
            break;
        case 5:
            _t->dirtyChanged();
            break;
        case 6:
            _t->zoomChanged();
            break;
        case 7:
            _t->viewportPositionChanged();
            break;
        default:;
        }
    }
    if (_c == QMetaObject::IndexOfMethod) {
        if (QtMocHelpers::indexOfMethod<void (DocumentSession::*)()>(_a, &DocumentSession::saveUrlChanged, 0))
            return;
        if (QtMocHelpers::indexOfMethod<void (DocumentSession::*)()>(_a, &DocumentSession::suggestedSaveUrlChanged, 1))
            return;
        if (QtMocHelpers::indexOfMethod<void (DocumentSession::*)()>(_a, &DocumentSession::historyIdChanged, 2))
            return;
        if (QtMocHelpers::indexOfMethod<void (DocumentSession::*)()>(_a, &DocumentSession::titleChanged, 3))
            return;
        if (QtMocHelpers::indexOfMethod<void (DocumentSession::*)()>(_a, &DocumentSession::revisionChanged, 4))
            return;
        if (QtMocHelpers::indexOfMethod<void (DocumentSession::*)()>(_a, &DocumentSession::dirtyChanged, 5))
            return;
        if (QtMocHelpers::indexOfMethod<void (DocumentSession::*)()>(_a, &DocumentSession::zoomChanged, 6))
            return;
        if (QtMocHelpers::indexOfMethod<void (DocumentSession::*)()>(_a, &DocumentSession::viewportPositionChanged, 7))
            return;
    }
    if (_c == QMetaObject::RegisterPropertyMetaType) {
        switch (_id) {
        default:
            *reinterpret_cast<int *>(_a[0]) = -1;
            break;
        case 1:
            *reinterpret_cast<int *>(_a[0]) = qRegisterMetaType<AnnotationDocument *>();
            break;
        }
    }
    if (_c == QMetaObject::ReadProperty) {
        void *_v = _a[0];
        switch (_id) {
        case 0:
            *reinterpret_cast<enum DocumentOrigin *>(_v) = _t->origin();
            break;
        case 1:
            *reinterpret_cast<AnnotationDocument **>(_v) = _t->document();
            break;
        case 2:
            *reinterpret_cast<QUrl *>(_v) = _t->sourceUrl();
            break;
        case 3:
            *reinterpret_cast<QUrl *>(_v) = _t->saveUrl();
            break;
        case 4:
            *reinterpret_cast<QUrl *>(_v) = _t->suggestedSaveUrl();
            break;
        case 5:
            *reinterpret_cast<QString *>(_v) = _t->historyId();
            break;
        case 6:
            *reinterpret_cast<QString *>(_v) = _t->title();
            break;
        case 7:
            *reinterpret_cast<QDateTime *>(_v) = _t->timestamp();
            break;
        case 8:
            *reinterpret_cast<quint64 *>(_v) = _t->revision();
            break;
        case 9:
            *reinterpret_cast<bool *>(_v) = _t->dirty();
            break;
        case 10:
            *reinterpret_cast<qreal *>(_v) = _t->zoom();
            break;
        case 11:
            *reinterpret_cast<QPointF *>(_v) = _t->viewportPosition();
            break;
        default:
            break;
        }
    }
    if (_c == QMetaObject::WriteProperty) {
        void *_v = _a[0];
        switch (_id) {
        case 4:
            _t->setSuggestedSaveUrl(*reinterpret_cast<QUrl *>(_v));
            break;
        case 10:
            _t->setZoom(*reinterpret_cast<qreal *>(_v));
            break;
        case 11:
            _t->setViewportPosition(*reinterpret_cast<QPointF *>(_v));
            break;
        default:
            break;
        }
    }
}

const QMetaObject *DocumentSession::metaObject() const
{
    return QObject::d_ptr->metaObject ? QObject::d_ptr->dynamicMetaObject() : &staticMetaObject;
}

void *DocumentSession::qt_metacast(const char *_clname)
{
    if (!_clname)
        return nullptr;
    if (!strcmp(_clname, qt_staticMetaObjectStaticContent<qt_meta_tag_ZN15DocumentSessionE_t>.strings))
        return static_cast<void *>(this);
    return QObject::qt_metacast(_clname);
}

int DocumentSession::qt_metacall(QMetaObject::Call _c, int _id, void **_a)
{
    _id = QObject::qt_metacall(_c, _id, _a);
    if (_id < 0)
        return _id;
    if (_c == QMetaObject::InvokeMetaMethod) {
        if (_id < 8)
            qt_static_metacall(this, _c, _id, _a);
        _id -= 8;
    }
    if (_c == QMetaObject::RegisterMethodArgumentMetaType) {
        if (_id < 8)
            *reinterpret_cast<QMetaType *>(_a[0]) = QMetaType();
        _id -= 8;
    }
    if (_c == QMetaObject::ReadProperty || _c == QMetaObject::WriteProperty || _c == QMetaObject::ResetProperty || _c == QMetaObject::BindableProperty
        || _c == QMetaObject::RegisterPropertyMetaType) {
        qt_static_metacall(this, _c, _id, _a);
        _id -= 12;
    }
    return _id;
}

// SIGNAL 0
void DocumentSession::saveUrlChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 0, nullptr);
}

// SIGNAL 1
void DocumentSession::suggestedSaveUrlChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 1, nullptr);
}

// SIGNAL 2
void DocumentSession::historyIdChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 2, nullptr);
}

// SIGNAL 3
void DocumentSession::titleChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 3, nullptr);
}

// SIGNAL 4
void DocumentSession::revisionChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 4, nullptr);
}

// SIGNAL 5
void DocumentSession::dirtyChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 5, nullptr);
}

// SIGNAL 6
void DocumentSession::zoomChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 6, nullptr);
}

// SIGNAL 7
void DocumentSession::viewportPositionChanged()
{
    QMetaObject::activate(this, &staticMetaObject, 7, nullptr);
}
namespace
{
struct qt_meta_tag_ZN20DocumentSessionModelE_t {
};
} // unnamed namespace

template<>
constexpr inline auto DocumentSessionModel::qt_create_metaobjectdata<qt_meta_tag_ZN20DocumentSessionModelE_t>()
{
    namespace QMC = QtMocConstants;
    QtMocHelpers::StringRefStorage qt_stringData{"DocumentSessionModel",
                                                 "QML.Element",
                                                 "auto",
                                                 "QML.Creatable",
                                                 "false",
                                                 "QML.UncreatableReason",
                                                 "The document model is owned by Spectacular",
                                                 "Role",
                                                 "SessionRole",
                                                 "TitleRole",
                                                 "DirtyRole",
                                                 "OriginRole",
                                                 "SourceUrlRole",
                                                 "SaveUrlRole",
                                                 "TimestampRole"};

    QtMocHelpers::UintData qt_methods{};
    QtMocHelpers::UintData qt_properties{};
    QtMocHelpers::UintData qt_enums{
        // enum 'Role'
        QtMocHelpers::EnumData<enum Role>(7, 7, QMC::EnumFlags{})
            .add({
                {8, Role::SessionRole},
                {9, Role::TitleRole},
                {10, Role::DirtyRole},
                {11, Role::OriginRole},
                {12, Role::SourceUrlRole},
                {13, Role::SaveUrlRole},
                {14, Role::TimestampRole},
            }),
    };
    QtMocHelpers::UintData qt_constructors{};
    QtMocHelpers::ClassInfos qt_classinfo({
        {1, 2},
        {3, 4},
        {5, 6},
    });
    return QtMocHelpers::metaObjectData<DocumentSessionModel, void>(QMC::MetaObjectFlag{},
                                                                    qt_stringData,
                                                                    qt_methods,
                                                                    qt_properties,
                                                                    qt_enums,
                                                                    qt_constructors,
                                                                    qt_classinfo);
}
Q_CONSTINIT const QMetaObject DocumentSessionModel::staticMetaObject = {
    {QMetaObject::SuperData::link<QAbstractListModel::staticMetaObject>(),
     qt_staticMetaObjectStaticContent<qt_meta_tag_ZN20DocumentSessionModelE_t>.stringdata,
     qt_staticMetaObjectStaticContent<qt_meta_tag_ZN20DocumentSessionModelE_t>.data,
     qt_static_metacall,
     nullptr,
     qt_staticMetaObjectRelocatingContent<qt_meta_tag_ZN20DocumentSessionModelE_t>.metaTypes,
     nullptr}};

void DocumentSessionModel::qt_static_metacall(QObject *_o, QMetaObject::Call _c, int _id, void **_a)
{
    auto *_t = static_cast<DocumentSessionModel *>(_o);
    (void)_t;
    (void)_c;
    (void)_id;
    (void)_a;
}

const QMetaObject *DocumentSessionModel::metaObject() const
{
    return QObject::d_ptr->metaObject ? QObject::d_ptr->dynamicMetaObject() : &staticMetaObject;
}

void *DocumentSessionModel::qt_metacast(const char *_clname)
{
    if (!_clname)
        return nullptr;
    if (!strcmp(_clname, qt_staticMetaObjectStaticContent<qt_meta_tag_ZN20DocumentSessionModelE_t>.strings))
        return static_cast<void *>(this);
    return QAbstractListModel::qt_metacast(_clname);
}

int DocumentSessionModel::qt_metacall(QMetaObject::Call _c, int _id, void **_a)
{
    _id = QAbstractListModel::qt_metacall(_c, _id, _a);
    return _id;
}
QT_WARNING_POP
