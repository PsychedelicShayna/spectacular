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
#include <QLockFile>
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

static bool lockIndex(QLockFile &lock)
{
    // A live owner's migration may take longer than QLockFile's age-based stale limit.
    // Disable that limit, but keep its dead-process detection.
    lock.setStaleLockTime(0);
    return lock.tryLock(5000);
}

static bool normalizeUrls(QList<HistoryRecord> &records)
{
    bool changed = false;
    for (qsizetype index = 0; index < records.size(); ++index) {
        const QUrl canonical = HistoryStore::canonicalUrl(records.at(index).url);
        if (records.at(index).url != canonical) {
            records[index].url = canonical;
            changed = true;
        }
    }
    QSet<QUrl> seen;
    seen.reserve(records.size());
    const auto duplicates = records.removeIf([&seen](const auto &record) {
        if (seen.contains(record.url)) {
            return true;
        }
        seen.insert(record.url);
        return false;
    });
    return changed || duplicates > 0;
}

static bool removeMissing(QList<HistoryRecord> &records)
{
    return records.removeIf([](const auto &record) {
        return !fileExists(record.url);
    }) > 0;
}

static bool sameRecords(const QList<HistoryRecord> &left, const QList<HistoryRecord> &right)
{
    return std::equal(left.cbegin(), left.cend(), right.cbegin(), right.cend(), [](const auto &a, const auto &b) {
        return a.id == b.id && a.url == b.url && a.origin == b.origin && a.timestamp == b.timestamp && a.title == b.title;
    });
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
    if (!index.isValid() || index.model() != this || index.column() != 0) {
        return {};
    }
    const auto record = recordAt(index.row());
    if (!record) {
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
        const QString id = record->id;
        Q_EMIT openInTabRequested(id);
    }
}

void HistoryModel::copyImage(int row)
{
    if (const auto record = recordAt(row)) {
        const QString id = record->id;
        Q_EMIT copyImageRequested(id);
    }
}

void HistoryModel::copyPath(int row)
{
    if (const auto record = recordAt(row)) {
        const QString id = record->id;
        Q_EMIT copyPathRequested(id);
    }
}

void HistoryModel::showInFolder(int row)
{
    if (const auto record = recordAt(row)) {
        const QString id = record->id;
        Q_EMIT showInFolderRequested(id);
    }
}

void HistoryModel::runHook(int row, const QString &hookId)
{
    if (const auto record = recordAt(row)) {
        const QString id = record->id;
        Q_EMIT runHookRequested(id, hookId);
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
    watchLibrary();
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, [this] {
        // File saves (and the lock file if this is also the history directory) can
        // trigger this signal without anything to prune.
        if (std::any_of(m_records.cbegin(), m_records.cend(), [](const auto &record) { return !fileExists(record.url); })) {
            pruneMissing();
        } else {
            watchLibrary();
        }
    });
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
    const QString canonical = info.canonicalFilePath();
    const QString path = canonical.isEmpty() ? info.absoluteFilePath() : canonical;
    return QUrl::fromLocalFile(path);
}

std::optional<HistoryRecord> HistoryStore::addFile(HistoryRecord::Origin origin, const QUrl &url, const QString &title, const QDateTime &timestamp)
{
    std::optional<HistoryRecord> record;
    const bool updated = update([&](auto &records, QString &error) {
        const QUrl canonical = canonicalUrl(url);
        if (!fileExists(canonical)) {
            error = i18nc("@info", "%1 is not a local file.", url.toDisplayString(QUrl::PreferLocalFile));
            return false;
        }
        auto existing = std::find_if(records.cbegin(), records.cend(), [&canonical](const auto &other) {
            return other.url == canonical;
        });
        if (existing != records.cend()) {
            record = *existing;
            // A new capture written over an indexed file keeps the ID, but takes the
            // new capture time and origin. Re-saving the same capture or file keeps its place.
            const bool replacedByCapture = origin == HistoryRecord::Origin::Capture && timestamp.isValid()
                && (record->origin != HistoryRecord::Origin::Capture || record->timestamp != timestamp);
            if (replacedByCapture) {
                record->origin = origin;
                record->timestamp = timestamp;
                records.erase(existing);
                records.prepend(*record);
            }
            return replacedByCapture;
        }

        record = HistoryRecord{
            QUuid::createUuid().toString(QUuid::WithoutBraces),
            canonical,
            origin,
            timestamp.isValid() ? timestamp : QDateTime::currentDateTime(),
            title.isEmpty() ? canonical.fileName() : title,
        };
        records.prepend(*record);
        return true;
    }, true); // The URL may be unchanged even when the image pixels were replaced.
    if (!updated) {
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
    bool removed = false;
    const bool updated = update([id, &removed](auto &records, QString &) {
        removed = records.removeIf([&id](const auto &record) {
            return record.id == id;
        }) > 0;
        return removed;
    });
    return updated && removed;
}

bool HistoryStore::moveToTrash(const QString &id)
{
    bool removed = false;
    const bool updated = update([id, &removed](auto &records, QString &error) {
        const auto record = std::find_if(records.cbegin(), records.cend(), [&id](const auto &other) {
            return other.id == id;
        });
        if (record == records.cend()) {
            return false;
        }
        const QString path = record->url.toLocalFile();
        if (QFileInfo::exists(path)) {
            // QFile::moveToTrash can report success while the original survives (it links the file into
            // the trash and ignores a failed removal), so a file that cannot leave its folder is refused.
            const bool removable = QFileInfo(QFileInfo(path).absolutePath()).isWritable();
            if (!removable || !QFile::moveToTrash(path) || QFileInfo::exists(path)) {
                error = i18nc("@info", "Could not move %1 to the trash.", path);
                return false;
            }
        }
        records.erase(record);
        removed = true;
        return true;
    });
    return updated && removed;
}

void HistoryStore::pruneMissing()
{
    // No need to try again on every watcher notification after rejecting an invalid index.
    if (m_writable) {
        update([](auto &records, QString &) {
            return removeMissing(records);
        });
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

void HistoryStore::load()
{
    QLockFile lock(m_indexPath + u".lock"_s);
    const bool locked = lockIndex(lock);
    if (!locked) {
        m_initializationError = i18nc("@info", "Could not lock the image history index.");
        if (lock.error() != QLockFile::PermissionError) {
            return;
        }
        // A read-only history directory can still supply a snapshot. Never migrate or
        // rewrite it without the lock, even if the index itself can be read.
    }

    QString error;
    auto index = readIndex(error);
    if (!index) {
        m_writable = false;
        m_initializationError = i18nc("@info", "Could not load image history: %1. The existing index will not be overwritten.", error);
        return;
    }
    m_records = std::move(index->records);
    if (!locked) {
        return;
    }
    if (index->needsMigration) {
        migrateManagedFiles(m_records, index->managedIds);
        return;
    }
    auto staged = m_records;
    const bool normalized = normalizeUrls(staged);
    const bool pruned = removeMissing(staged);
    if (normalized || pruned) {
        if (commit(staged, error)) {
            m_records = std::move(staged);
        } else {
            m_initializationError = i18nc("@info", "Could not update image history: %1", error);
        }
    }
}

std::optional<HistoryStore::Index> HistoryStore::readIndex(QString &error) const
{
    QFile file(m_indexPath);
    if (!file.exists()) {
        return Index{};
    }
    if (!file.open(QIODevice::ReadOnly)) {
        error = file.errorString();
        return std::nullopt;
    }
    QJsonParseError parseError;
    const auto document = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (file.error() != QFile::NoError) {
        error = file.errorString();
        return std::nullopt;
    }
    if (parseError.error != QJsonParseError::NoError) {
        error = parseError.errorString();
        return std::nullopt;
    }
    const auto object = document.object();
    const int version = object.value(u"version"_s).toInt();
    // Version 1 kept captures as hidden copies under files/ and listed them in "records".
    const auto entriesKey = version == 1 ? u"records"_s : u"entries"_s;
    if ((version != 1 && version != 2) || !object.value(entriesKey).isArray()) {
        error = i18nc("@info", "the history index has an unsupported format");
        return std::nullopt;
    }

    Index index;
    index.needsMigration = version == 1;
    const auto entries = object.value(entriesKey).toArray();
    index.records.reserve(entries.size());
    QSet<QString> ids;
    ids.reserve(entries.size());
    for (const auto &value : entries) {
        const auto entry = value.toObject();
        const auto origin = originFromName(entry.value(u"origin"_s).toString());
        const auto timestamp = QDateTime::fromString(entry.value(u"timestamp"_s).toString(), Qt::ISODateWithMs);
        const auto url = QUrl(entry.value(u"url"_s).toString());
        const auto id = entry.value(u"id"_s).toString();
        if (!origin || id.isEmpty() || ids.contains(id) || !url.isLocalFile() || !timestamp.isValid()) {
            error = i18nc("@info", "the history index contains an invalid record");
            return std::nullopt;
        }
        ids.insert(id);
        if (index.needsMigration && entry.value(u"managed"_s).toBool()) {
            index.managedIds.insert(id);
        }
        index.records.append({id, url, *origin, timestamp, entry.value(u"title"_s).toString()});
    }
    return index;
}

void HistoryStore::migrateManagedFiles(QList<HistoryRecord> &records, const QSet<QString> &managedIds)
{
    auto staged = records;
    QStringList copies;
    QSet<QString> sources;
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
            sources.insert(source.canonicalFilePath());
            record->url = QUrl::fromLocalFile(target);
            record->title = QFileInfo(target).fileName();
        }
    }

    normalizeUrls(staged);
    removeMissing(staged);
    QString error;
    if (!commit(staged, error)) {
        // Nothing was committed, so the version 1 index and its files stay authoritative.
        for (const auto &copy : std::as_const(copies)) {
            QFile::remove(copy);
        }
        m_initializationError = i18nc("@info", "Could not move image history into the screenshot folder: %1", error);
        return;
    }
    records = std::move(staged);
    // A separate record may still refer to an original path (e.g. a formerly non-canonical URL).
    for (const auto &record : std::as_const(records)) {
        sources.remove(record.url.toLocalFile());
    }
    for (const auto &source : std::as_const(sources)) {
        QFile::remove(source);
    }
    QDir().rmdir(m_filesPath); // Succeeds only when nothing is left behind.
}

bool HistoryStore::commit(const QList<HistoryRecord> &records, QString &error) const
{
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
        error = file.errorString();
        file.cancelWriting();
        return false;
    }
    return true;
}

template<typename Change>
bool HistoryStore::update(Change &&change, bool refresh)
{
    if (!m_writable) {
        fail(i18nc("@info", "Could not update image history: the existing index could not be loaded safely."));
        return false;
    }

    QString error;
    QLockFile lock(m_indexPath + u".lock"_s);
    auto reportError = [&] {
        lock.unlock();
        fail(i18nc("@info", "Could not update image history: %1", error));
        return false;
    };
    if (!lockIndex(lock)) {
        error = i18nc("@info", "could not lock the history index");
        return reportError();
    }
    auto index = readIndex(error);
    if (!index) {
        return reportError();
    }
    if (index->needsMigration) {
        error = i18nc("@info", "the history index has not been migrated");
        return reportError();
    }
    const bool changed = change(index->records, error);
    if (!error.isEmpty() || (changed && !commit(index->records, error))) {
        return reportError();
    }

    // Don't emit model signals with the interprocess lock held.
    lock.unlock();
    if (changed || !sameRecords(index->records, m_records)) {
        m_model->refresh([this, &index] {
            m_records = std::move(index->records);
        });
    } else if (refresh) {
        m_model->refresh();
    }
    // A removed directory drops out of the watcher; a newly created library joins it.
    watchLibrary();
    return true;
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
