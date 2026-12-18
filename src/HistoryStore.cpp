/*
 * SPDX-FileCopyrightText: 2026 Alexandra Shayna Kömmerling
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#include "HistoryStore.h"

#include "settings.h"

#include <KLocalizedString>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUuid>

#include <algorithm>
#include <utility>
using namespace Qt::StringLiterals;

HistoryModel::HistoryModel(HistoryStore *store)
    : QAbstractListModel(store)
    , m_store(store)
{
    rebuildRows();
    setCurrentIndex(0);
    connect(Settings::self(), &Settings::includeNonCaptureHistoryChanged, this, &HistoryModel::refresh);
}

int HistoryModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_rows.size();
}

QVariant HistoryModel::data(const QModelIndex &index, int role) const
{
    const auto record = recordAt(index.row());
    if (!record || index.parent().isValid()) {
        return {};
    }
    switch (role) {
    case IdRole:
        return record->id;
    case UrlRole:
        return record->url;
    case OriginRole:
        return HistoryStore::originName(record->origin);
    case TimestampRole:
        return record->timestamp;
    case TitleRole:
        return record->title;
    case ManagedRole:
        return record->managed;
    case AvailableRole:
        return QFileInfo::exists(record->url.toLocalFile());
    default:
        return {};
    }
}

QHash<int, QByteArray> HistoryModel::roleNames() const
{
    return {
        {IdRole, "historyId"},
        {UrlRole, "historyUrl"},
        {OriginRole, "historyOrigin"},
        {TimestampRole, "historyTimestamp"},
        {TitleRole, "historyTitle"},
        {ManagedRole, "historyManaged"},
        {AvailableRole, "historyAvailable"},
    };
}

int HistoryModel::currentIndex() const
{
    return m_currentIndex;
}

void HistoryModel::setCurrentIndex(int index)
{
    const int bounded = index >= 0 && index < m_rows.size() ? index : -1;
    if (m_currentIndex == bounded) {
        return;
    }
    m_currentIndex = bounded;
    const auto record = recordAt(bounded);
    m_currentId = record ? record->id : QString();
    Q_EMIT currentIndexChanged();
}

QUrl HistoryModel::currentUrl() const
{
    const auto record = recordAt(m_currentIndex);
    return record ? record->url : QUrl();
}

QString HistoryModel::currentTitle() const
{
    const auto record = recordAt(m_currentIndex);
    return record ? record->title : QString();
}

bool HistoryModel::currentAvailable() const
{
    const auto record = recordAt(m_currentIndex);
    return record && QFileInfo::exists(record->url.toLocalFile());
}

const HistoryRecord *HistoryModel::recordAt(int row) const
{
    if (row < 0 || row >= m_rows.size()) {
        return nullptr;
    }
    return &m_store->m_records.at(m_rows.at(row));
}

void HistoryModel::refresh()
{
    beginResetModel();
    rebuildRows();
    endResetModel();
    Q_EMIT countChanged();
    Q_EMIT currentIndexChanged();
}

void HistoryModel::rebuildRows()
{
    // publish() has already replaced the records, so the previous row number
    // cannot tell us which file was selected. An explicit -1 is the active tab.
    m_rows.clear();
    const bool includeExternal = Settings::includeNonCaptureHistory();
    for (int index = 0; index < m_store->m_records.size(); ++index) {
        if (includeExternal || m_store->m_records.at(index).origin == HistoryRecord::Origin::Capture) {
            m_rows.append(index);
        }
    }
    m_currentIndex = -1;
    for (int row = 0; row < m_rows.size(); ++row) {
        if (!m_currentId.isEmpty() && m_store->m_records.at(m_rows.at(row)).id == m_currentId) {
            m_currentIndex = row;
            break;
        }
    }
    if (m_currentIndex < 0) {
        m_currentId.clear();
    }
}

HistoryStore::HistoryStore(const QString &dataRoot, QObject *parent)
    : QObject(parent)
{
    const QString root = dataRoot.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) : dataRoot;
    m_historyPath = QDir(root).filePath(u"history"_s);
    m_filesPath = QDir(m_historyPath).filePath(u"files"_s);
    m_indexPath = QDir(m_historyPath).filePath(u"index.json"_s);
    QDir().mkpath(m_filesPath);
    load();
    m_model = std::make_unique<HistoryModel>(this);
}

HistoryModel *HistoryStore::model() const
{
    return m_model.get();
}

const QList<HistoryRecord> &HistoryStore::records() const
{
    return m_records;
}

QString HistoryStore::initializationError() const
{
    return m_initializationError;
}

std::optional<HistoryRecord> HistoryStore::addCapture(const QImage &image, const QString &title, const QDateTime &timestamp)
{
    if (image.isNull()) {
        fail(i18nc("@info", "the captured image is empty"));
        return std::nullopt;
    }

    HistoryRecord record;
    record.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    record.url = QUrl::fromLocalFile(QDir(m_filesPath).filePath(record.id + u".png"_s));
    record.origin = HistoryRecord::Origin::Capture;
    record.timestamp = timestamp.isValid() ? timestamp : QDateTime::currentDateTime();
    record.title = title.isEmpty() ? i18nc("@title:history", "Capture") : title;
    record.managed = true;

    QSaveFile imageFile(record.url.toLocalFile());
    if (!imageFile.open(QIODevice::WriteOnly) || !image.save(&imageFile, "PNG") || !imageFile.commit()) {
        imageFile.cancelWriting();
        QFile::remove(record.url.toLocalFile());
        fail(i18nc("@info", "could not write the managed capture file"));
        return std::nullopt;
    }

    auto staged = m_records;
    staged.prepend(record);
    QString error;
    if (!commit(staged, &error)) {
        QFile::remove(record.url.toLocalFile());
        fail(error);
        return std::nullopt;
    }
    publish(std::move(staged));
    return record;
}

std::optional<HistoryRecord> HistoryStore::addExternal(HistoryRecord::Origin origin, const QUrl &url, const QString &title, const QDateTime &timestamp)
{
    const QUrl canonicalUrl = canonicalExternalUrl(url);
    if (canonicalUrl.isEmpty()) {
        fail(i18nc("@info", "the image URL is not a local file"));
        return std::nullopt;
    }
    for (const auto &record : std::as_const(m_records)) {
        if (!record.managed && record.url == canonicalUrl) {
            return record;
        }
    }

    HistoryRecord record;
    record.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    record.url = canonicalUrl;
    record.origin = origin;
    record.timestamp = timestamp.isValid() ? timestamp : QDateTime::currentDateTime();
    record.title = title.isEmpty() ? canonicalUrl.fileName() : title;
    record.managed = false;

    auto staged = m_records;
    staged.prepend(record);
    QString error;
    if (!commit(staged, &error)) {
        fail(error);
        return std::nullopt;
    }
    publish(std::move(staged));
    return record;
}

bool HistoryStore::updateExternal(const QString &id, const QUrl &url, const QString &title)
{
    const QUrl canonicalUrl = canonicalExternalUrl(url);
    if (canonicalUrl.isEmpty()) {
        fail(i18nc("@info", "the image URL is not a local file"));
        return false;
    }

    auto staged = m_records;
    auto iterator = std::find_if(staged.begin(), staged.end(), [&id](const auto &record) {
        return record.id == id;
    });
    if (iterator == staged.end() || iterator->managed) {
        return false;
    }
    iterator->url = canonicalUrl;
    iterator->title = title.isEmpty() ? canonicalUrl.fileName() : title;

    QString error;
    if (!commit(staged, &error)) {
        fail(error);
        return false;
    }
    publish(std::move(staged));
    return true;
}

const HistoryRecord *HistoryStore::findById(const QString &id) const
{
    const auto iterator = std::find_if(m_records.cbegin(), m_records.cend(), [&id](const auto &record) {
        return record.id == id;
    });
    return iterator == m_records.cend() ? nullptr : &*iterator;
}

QString HistoryStore::originName(HistoryRecord::Origin origin)
{
    switch (origin) {
    case HistoryRecord::Origin::Capture:
        return u"Capture"_s;
    case HistoryRecord::Origin::OpenedFile:
        return u"OpenedFile"_s;
    case HistoryRecord::Origin::BlankCanvas:
        return u"BlankCanvas"_s;
    }
    return {};
}

std::optional<HistoryRecord::Origin> HistoryStore::originFromName(const QString &name)
{
    if (name == u"Capture"_s) {
        return HistoryRecord::Origin::Capture;
    }
    if (name == u"OpenedFile"_s) {
        return HistoryRecord::Origin::OpenedFile;
    }
    if (name == u"BlankCanvas"_s) {
        return HistoryRecord::Origin::BlankCanvas;
    }
    return std::nullopt;
}

QUrl HistoryStore::canonicalExternalUrl(const QUrl &url)
{
    if (!url.isLocalFile()) {
        return {};
    }
    const QFileInfo info(url.toLocalFile());
    const QString path = info.canonicalFilePath().isEmpty() ? info.absoluteFilePath() : info.canonicalFilePath();
    return QUrl::fromLocalFile(path);
}

bool HistoryStore::load()
{
    QFile file(m_indexPath);
    if (!file.exists()) {
        return true;
    }
    auto rejectIndex = [this](const QString &detail) {
        m_writable = false;
        m_initializationError = i18nc("@info", "Could not load image history: %1. The existing index will not be overwritten.", detail);
        return false;
    };
    if (!file.open(QIODevice::ReadOnly)) {
        return rejectIndex(file.errorString());
    }
    QJsonParseError parseError;
    const auto document = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (parseError.error != QJsonParseError::NoError || !document.isObject()) {
        return rejectIndex(parseError.errorString());
    }
    const auto object = document.object();
    if (object.value(u"version"_s).toInt() != 1 || !object.value(u"records"_s).isArray()) {
        return rejectIndex(i18nc("@info", "the history index has an unsupported format"));
    }

    QList<HistoryRecord> loaded;
    for (const auto &value : object.value(u"records"_s).toArray()) {
        const auto entry = value.toObject();
        const auto origin = originFromName(entry.value(u"origin"_s).toString());
        const auto timestamp = QDateTime::fromString(entry.value(u"timestamp"_s).toString(), Qt::ISODateWithMs);
        const auto url = QUrl(entry.value(u"url"_s).toString());
        const auto id = entry.value(u"id"_s).toString();
        if (!origin || id.isEmpty() || !url.isLocalFile() || !timestamp.isValid()) {
            return rejectIndex(i18nc("@info", "the history index contains an invalid record"));
        }
        loaded.append({id, url, *origin, timestamp, entry.value(u"title"_s).toString(), entry.value(u"managed"_s).toBool()});
    }
    m_records = std::move(loaded);
    return true;
}

bool HistoryStore::commit(const QList<HistoryRecord> &records, QString *error) const
{
    if (!m_writable) {
        if (error) {
            *error = i18nc("@info", "the existing history index could not be loaded safely");
        }
        return false;
    }
    QJsonArray entries;
    for (const auto &record : records) {
        entries.append(QJsonObject{
            {u"id"_s, record.id},
            {u"url"_s, record.url.toString(QUrl::FullyEncoded)},
            {u"origin"_s, originName(record.origin)},
            {u"timestamp"_s, record.timestamp.toUTC().toString(Qt::ISODateWithMs)},
            {u"title"_s, record.title},
            {u"managed"_s, record.managed},
        });
    }
    const QJsonDocument document(QJsonObject{{u"version"_s, 1}, {u"records"_s, entries}});
    QSaveFile file(m_indexPath);
    if (!file.open(QIODevice::WriteOnly) || file.write(document.toJson(QJsonDocument::Indented)) < 0 || !file.commit()) {
        if (error) {
            *error = file.errorString();
        }
        file.cancelWriting();
        return false;
    }
    return true;
}

void HistoryStore::publish(QList<HistoryRecord> records)
{
    m_records = std::move(records);
    if (m_model) {
        m_model->refresh();
    }
}

void HistoryStore::fail(const QString &detail)
{
    Q_EMIT errorMessage(i18nc("@info", "Could not add image to history: %1", detail));
}
