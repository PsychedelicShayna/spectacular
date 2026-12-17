/*
 * SPDX-FileCopyrightText: 2026 Alexandra Shayna Kömmerling
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#include "HistoryStore.h"

#include "ExportManager.h"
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

static bool fileExists(const QUrl &url)
{
    return url.isLocalFile() && QFileInfo(url.toLocalFile()).isFile();
}

HistoryModel::HistoryModel(HistoryStore *store)
    : QAbstractListModel(store)
    , m_store(store)
{
    rebuildRows({});
    connect(Settings::self(), &Settings::includeNonCaptureHistoryChanged, this, [this] {
        refresh();
    });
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
    case AvailableRole:
        return fileExists(record->url);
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
    return record && fileExists(record->url);
}

const HistoryRecord *HistoryModel::recordAt(int row) const
{
    if (row < 0 || row >= m_rows.size()) {
        return nullptr;
    }
    return &m_store->m_records.at(m_rows.at(row));
}

int HistoryModel::rowOf(const QString &id) const
{
    for (int row = 0; row < m_rows.size(); ++row) {
        if (m_store->m_records.at(m_rows.at(row)).id == id) {
            return row;
        }
    }
    return -1;
}

void HistoryModel::refresh(const std::function<void()> &replaceRecords)
{
    // Rows index into the store's records, so the selection is resolved before they change.
    const QString selectedId = recordAt(m_currentIndex) ? recordAt(m_currentIndex)->id : QString();
    beginResetModel();
    if (replaceRecords) {
        replaceRecords();
    }
    rebuildRows(selectedId);
    endResetModel();
    Q_EMIT countChanged();
    Q_EMIT currentIndexChanged();
}

void HistoryModel::rebuildRows(const QString &selectedId)
{
    m_rows.clear();
    const bool includeExternal = Settings::includeNonCaptureHistory();
    for (int index = 0; index < m_store->m_records.size(); ++index) {
        if (includeExternal || m_store->m_records.at(index).origin == HistoryRecord::Origin::Capture) {
            m_rows.append(index);
        }
    }
    m_currentIndex = selectedId.isEmpty() ? -1 : rowOf(selectedId);
    if (m_currentIndex < 0 && !m_rows.isEmpty()) {
        m_currentIndex = 0;
    }
}

void HistoryModel::openInTab(int row)
{
    if (const auto record = recordAt(row)) {
        Q_EMIT openInTabRequested(record->id);
    }
}

void HistoryModel::copyImage(int row)
{
    if (const auto record = recordAt(row)) {
        Q_EMIT copyImageRequested(record->id);
    }
}

void HistoryModel::copyPath(int row)
{
    if (const auto record = recordAt(row)) {
        Q_EMIT copyPathRequested(record->id);
    }
}

void HistoryModel::showInFolder(int row)
{
    if (const auto record = recordAt(row)) {
        Q_EMIT showInFolderRequested(record->id);
    }
}

void HistoryModel::runHook(int row, const QString &hookId)
{
    if (const auto record = recordAt(row)) {
        Q_EMIT runHookRequested(record->id, hookId);
    }
}

void HistoryModel::forget(int row)
{
    if (const auto record = recordAt(row)) {
        m_store->forget(record->id);
    }
}

void HistoryModel::moveToTrash(int row)
{
    if (const auto record = recordAt(row)) {
        m_store->moveToTrash(record->id);
    }
}

HistoryStore::HistoryStore(const QString &dataRoot, QObject *parent)
    : QObject(parent)
{
    const QString root = dataRoot.isEmpty() ? QStandardPaths::writableLocation(QStandardPaths::AppDataLocation) : dataRoot;
    m_historyPath = QDir(root).filePath(u"history"_s);
    m_filesPath = QDir(m_historyPath).filePath(u"files"_s);
    m_indexPath = QDir(m_historyPath).filePath(u"index.json"_s);
    QDir().mkpath(m_historyPath);
    load();
    m_model = std::make_unique<HistoryModel>(this);
    pruneMissing();
    watchLibrary();
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, &HistoryStore::pruneMissing);
    connect(Settings::self(), &Settings::imageSaveLocationChanged, this, &HistoryStore::watchLibrary);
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

QUrl HistoryStore::canonicalUrl(const QUrl &url)
{
    if (!url.isLocalFile()) {
        return {};
    }
    const QFileInfo info(url.toLocalFile());
    const QString path = info.canonicalFilePath().isEmpty() ? info.absoluteFilePath() : info.canonicalFilePath();
    return QUrl::fromLocalFile(path);
}

std::optional<HistoryRecord> HistoryStore::addFile(HistoryRecord::Origin origin, const QUrl &url, const QString &title, const QDateTime &timestamp)
{
    const QUrl canonical = canonicalUrl(url);
    if (!fileExists(canonical)) {
        fail(i18nc("@info", "Could not add the image to history: %1 is not a local file.", url.toDisplayString(QUrl::PreferLocalFile)));
        return std::nullopt;
    }
    if (const auto existing = findByUrl(canonical)) {
        // A new capture written over an indexed file replaces it: same entry, now a capture taken at
        // this time and listed first. Re-saving the same capture or file keeps its place.
        const bool replacedByCapture = origin == HistoryRecord::Origin::Capture && timestamp.isValid()
            && (existing->origin != HistoryRecord::Origin::Capture || existing->timestamp != timestamp);
        if (!replacedByCapture) {
            return *existing;
        }
        HistoryRecord record = *existing;
        record.origin = origin;
        record.timestamp = timestamp;
        auto staged = m_records;
        staged.removeIf([&record](const auto &other) {
            return other.id == record.id;
        });
        staged.prepend(record);
        if (!update(std::move(staged))) {
            return std::nullopt;
        }
        return record;
    }

    HistoryRecord record;
    record.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    record.url = canonical;
    record.origin = origin;
    record.timestamp = timestamp.isValid() ? timestamp : QDateTime::currentDateTime();
    record.title = title.isEmpty() ? canonical.fileName() : title;

    auto staged = m_records;
    staged.prepend(record);
    if (!update(std::move(staged))) {
        return std::nullopt;
    }
    return record;
}

const HistoryRecord *HistoryStore::findById(const QString &id) const
{
    const auto iterator = std::find_if(m_records.cbegin(), m_records.cend(), [&id](const auto &record) {
        return record.id == id;
    });
    return iterator == m_records.cend() ? nullptr : &*iterator;
}

const HistoryRecord *HistoryStore::findByUrl(const QUrl &url) const
{
    const QUrl canonical = canonicalUrl(url);
    const auto iterator = std::find_if(m_records.cbegin(), m_records.cend(), [&canonical](const auto &record) {
        return !canonical.isEmpty() && record.url == canonical;
    });
    return iterator == m_records.cend() ? nullptr : &*iterator;
}

bool HistoryStore::forget(const QString &id)
{
    auto staged = m_records;
    const auto removed = staged.removeIf([&id](const auto &record) {
        return record.id == id;
    });
    return removed > 0 && update(std::move(staged));
}

bool HistoryStore::moveToTrash(const QString &id)
{
    const auto record = findById(id);
    if (!record) {
        return false;
    }
    const QString path = record->url.toLocalFile();
    if (QFileInfo::exists(path)) {
        // QFile::moveToTrash can report success while the original survives (it links the file into
        // the trash and ignores a failed removal), so a file that cannot leave its folder is refused.
        const bool removable = QFileInfo(QFileInfo(path).absolutePath()).isWritable();
        if (!removable || !QFile::moveToTrash(path) || QFileInfo::exists(path)) {
            fail(i18nc("@info", "Could not move %1 to the trash.", path));
            return false;
        }
    }
    return forget(id);
}

void HistoryStore::pruneMissing()
{
    auto staged = m_records;
    const auto removed = staged.removeIf([](const auto &record) {
        return !fileExists(record.url);
    });
    if (removed > 0) {
        update(std::move(staged));
    } else {
        // A removed directory drops out of the watcher; a newly created library joins it.
        watchLibrary();
    }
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
    const int version = object.value(u"version"_s).toInt();
    // Version 1 kept captures as hidden copies under files/ and listed them in "records".
    const auto entriesKey = version == 1 ? u"records"_s : u"entries"_s;
    if ((version != 1 && version != 2) || !object.value(entriesKey).isArray()) {
        return rejectIndex(i18nc("@info", "the history index has an unsupported format"));
    }

    QList<HistoryRecord> loaded;
    QSet<QString> ids;
    QSet<QString> managedIds;
    for (const auto &value : object.value(entriesKey).toArray()) {
        const auto entry = value.toObject();
        const auto origin = originFromName(entry.value(u"origin"_s).toString());
        const auto timestamp = QDateTime::fromString(entry.value(u"timestamp"_s).toString(), Qt::ISODateWithMs);
        const auto url = QUrl(entry.value(u"url"_s).toString());
        const auto id = entry.value(u"id"_s).toString();
        if (!origin || id.isEmpty() || ids.contains(id) || !url.isLocalFile() || !timestamp.isValid()) {
            return rejectIndex(i18nc("@info", "the history index contains an invalid record"));
        }
        ids.insert(id);
        if (version == 1 && entry.value(u"managed"_s).toBool()) {
            managedIds.insert(id);
        }
        loaded.append({id, url, *origin, timestamp, entry.value(u"title"_s).toString()});
    }
    if (version == 1) {
        migrateManagedFiles(loaded, managedIds);
    }
    m_records = std::move(loaded);
    return true;
}

void HistoryStore::migrateManagedFiles(QList<HistoryRecord> &records, const QSet<QString> &managedIds)
{
    auto staged = records;
    QStringList copies;
    QStringList sources;
    const QUrl libraryUrl = Settings::imageSaveLocation();
    const QString libraryPath = libraryUrl.isLocalFile() ? QDir::cleanPath(libraryUrl.toLocalFile()) : QString();
    // A copy whose original cannot be removed afterwards would leave the hidden duplicate behind,
    // so read-only sources stay where they are and keep their URLs.
    const bool sourcesRemovable = QFileInfo(m_filesPath).isWritable();
    if (!managedIds.isEmpty() && sourcesRemovable && !libraryPath.isEmpty() && QDir().mkpath(libraryPath)) {
        const QString library = QFileInfo(libraryPath).canonicalFilePath();
        const QString files = QFileInfo(m_filesPath).canonicalFilePath();
        // Oldest first, so <#> numbering follows capture order.
        for (auto record = staged.rbegin(); record != staged.rend(); ++record) {
            const QFileInfo source(record->url.toLocalFile());
            // Only the copies version 1 itself wrote are moved: <files>/<uuid>.png, a regular file.
            const bool owned = managedIds.contains(record->id) && !QUuid::fromString(record->id).isNull() && source.isFile() && !source.isSymLink()
                && !files.isEmpty() && source.canonicalPath() == files && source.fileName() == record->id + u".png"_s;
            if (!owned) {
                continue;
            }
            const auto timestamp = record->timestamp.toLocalTime();
            const QString name = ExportManager::formattedFilename(Settings::imageFilenameTemplate(), timestamp, {}, QUrl::fromLocalFile(library));
            const QString base = QDir::cleanPath(QDir(library).filePath(name));
            if (!base.startsWith(library + u'/') || !QDir().mkpath(QFileInfo(base).absolutePath())) {
                continue;
            }
            QString target = base + u".png"_s;
            for (int suffix = 1; QFileInfo::exists(target); ++suffix) {
                target = u"%1-%2.png"_s.arg(base).arg(suffix);
            }
            if (!QFile::copy(source.filePath(), target)) {
                continue;
            }
            copies.append(target);
            sources.append(source.filePath());
            record->url = QUrl::fromLocalFile(target);
            record->title = QFileInfo(target).fileName();
        }
    }

    QString error;
    if (!commit(staged, &error)) {
        // Nothing was committed, so the version 1 index and its files stay authoritative.
        for (const auto &copy : std::as_const(copies)) {
            QFile::remove(copy);
        }
        m_initializationError = i18nc("@info", "Could not move image history into the screenshot folder: %1", error);
        return;
    }
    records = std::move(staged);
    for (const auto &source : std::as_const(sources)) {
        QFile::remove(source);
    }
    QDir().rmdir(m_filesPath); // Succeeds only when nothing is left behind.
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
        });
    }
    const QJsonDocument document(QJsonObject{{u"version"_s, 2}, {u"entries"_s, entries}});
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

bool HistoryStore::update(QList<HistoryRecord> records)
{
    QString error;
    if (!commit(records, &error)) {
        fail(i18nc("@info", "Could not update image history: %1", error));
        return false;
    }
    publish(std::move(records));
    return true;
}

void HistoryStore::publish(QList<HistoryRecord> records)
{
    if (m_model) {
        m_model->refresh([this, &records] {
            m_records = std::move(records);
        });
    } else {
        m_records = std::move(records);
    }
    watchLibrary();
}

void HistoryStore::watchLibrary()
{
    QStringList directories;
    const QUrl library = Settings::imageSaveLocation();
    if (library.isLocalFile() && QFileInfo(library.toLocalFile()).isDir()) {
        directories.append(QFileInfo(library.toLocalFile()).absoluteFilePath());
    }
    for (const auto &record : std::as_const(m_records)) {
        const QFileInfo parent(QFileInfo(record.url.toLocalFile()).absolutePath());
        if (parent.isDir() && !directories.contains(parent.absoluteFilePath())) {
            directories.append(parent.absoluteFilePath());
        }
    }
    const auto watched = m_watcher.directories();
    for (const auto &directory : watched) {
        if (!directories.contains(directory)) {
            m_watcher.removePath(directory);
        }
    }
    for (const auto &directory : std::as_const(directories)) {
        if (!watched.contains(directory)) {
            m_watcher.addPath(directory);
        }
    }
}

void HistoryStore::fail(const QString &message)
{
    Q_EMIT errorMessage(message);
}
