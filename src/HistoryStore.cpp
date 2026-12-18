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
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QUuid>

#include <algorithm>
#include <array>
#include <cstring>
#include <filesystem>
#include <utility>
using namespace Qt::StringLiterals;

static bool fileExists(const QUrl &url)
{
    const QFileInfo file(url.toLocalFile());
    return url.isLocalFile() && file.isFile() && file.isReadable();
}

static bool accessibleDirectory(const QFileInfo &directory)
{
    return directory.isDir() && directory.isReadable() && directory.isExecutable();
}

static bool confirmedMissing(const QString &path)
{
    // isFile() also fails for an offline mount, denied lookup or I/O error.
    // Never prune those, or a symlink whose target is temporarily unavailable.
    const QFileInfo file(path);
    std::error_code error;
    const auto status = std::filesystem::symlink_status(file.filesystemFilePath(), error);
    return status.type() == std::filesystem::file_type::not_found && accessibleDirectory(QFileInfo(file.absolutePath()));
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
    case RevisionRole:
        return m_revisions.value(record->id);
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
        {RevisionRole, "historyRevision"},
    };
}

void HistoryModel::invalidateFile(const QString &id)
{
    ++m_revisions[id];
    const int row = rowOf(id);
    if (row >= 0) {
        const auto item = index(row);
        Q_EMIT dataChanged(item, item, {RevisionRole, AvailableRole});
        if (row == m_currentIndex) {
            Q_EMIT currentIndexChanged();
        }
    }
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
        if (!fileExists(record->url)) {
            m_store->fail(i18nc("@info", "Could not run the hook: %1 is unavailable.", record->url.toLocalFile()));
            return;
        }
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
    // The initial read, any v1 transfer, and pruning form one locked update.
    pruneMissing();
    m_model = std::make_unique<HistoryModel>(this);
    watchLibrary();
    m_directoryTimer.setSingleShot(true);
    m_directoryTimer.setInterval(200); // Coalesce delete/recreate and atomic replacement events.
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, [this](const QString &path) {
        m_changedDirectories.insert(path);
        if (!m_directoryTimer.isActive()) {
            m_directoryTimer.start();
        }
    });
    connect(&m_directoryTimer, &QTimer::timeout, this, &HistoryStore::rescanDirectories);
    connect(Settings::self(), &Settings::imageSaveLocationChanged, this, [this] {
        watchLibrary();
    });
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
    std::optional<HistoryRecord> saved;
    bool replaced = false;
    const bool success = update([&](QList<HistoryRecord> &records, QString &error) {
        const QUrl canonical = canonicalUrl(url);
        if (!fileExists(canonical)) {
            error = i18nc("@info", "Could not add the image to history: %1 is not a local file.", url.toDisplayString(QUrl::PreferLocalFile));
            return false;
        }
        const auto existing = std::find_if(records.cbegin(), records.cend(), [&canonical](const auto &record) {
            return record.url == canonical;
        });
        replaced = existing != records.cend();
        if (replaced) {
            // Only a new capture changes the ordering. Saving edits just invalidates the pixels.
            if (origin != HistoryRecord::Origin::Capture || !timestamp.isValid()
                || (existing->origin == origin && existing->timestamp == timestamp)) {
                saved = *existing;
                return false;
            }
            saved = records.takeAt(existing - records.cbegin());
        } else {
            saved.emplace();
            saved->id = QUuid::createUuid().toString(QUuid::WithoutBraces);
            saved->url = canonical;
        }
        saved->origin = origin;
        saved->timestamp = timestamp.isValid() ? timestamp : QDateTime::currentDateTime();
        saved->title = title.isEmpty() ? canonical.fileName() : title;
        records.prepend(*saved);
        return true;
    });
    if (!success) {
        return std::nullopt;
    }
    if (replaced) {
        m_model->invalidateFile(saved->id);
    }
    return saved;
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
        // QFile::moveToTrash can link into the trash but leave an unremovable
        // original behind. Inaccessible storage is not an implicit forget.
        if (!confirmedMissing(path)
            && (!fileExists(record->url) || !QFileInfo(QFileInfo(path).absolutePath()).isWritable() || !QFile::moveToTrash(path)
                || !confirmedMissing(path))) {
            error = i18nc("@info", "Could not move %1 to the trash.", path);
            return false;
        }
        records.removeAt(record - records.cbegin());
        removed = true;
        return true;
    });
    return updated && removed;
}

void HistoryStore::pruneMissing()
{
    pruneDirectories({});
}

void HistoryStore::pruneDirectories(const QSet<QString> &directories)
{
    update([&directories](QList<HistoryRecord> &records, QString &) {
        return records.removeIf([&directories](const auto &record) {
            const QFileInfo file(record.url.toLocalFile());
            return (directories.isEmpty() || directories.contains(file.absolutePath())) && confirmedMissing(file.filePath());
        }) > 0;
    });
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

struct HistoryStore::Index {
    QList<HistoryRecord> records;
    QSet<QString> managedIds;
    bool legacy = false;
};

bool HistoryStore::load(Index &index, QString &error) const
{
    QFile file(m_indexPath);
    auto rejectIndex = [&error](const QString &detail) {
        error = i18nc("@info", "Could not load image history: %1. The existing index will not be overwritten.", detail);
        return false;
    };
    if (!file.open(QIODevice::ReadOnly)) {
        if (confirmedMissing(m_indexPath)) {
            return true;
        }
        return rejectIndex(file.errorString());
    }
    QJsonParseError parseError;
    const auto document = QJsonDocument::fromJson(file.readAll(), &parseError);
    if (file.error() != QFile::NoError) {
        return rejectIndex(file.errorString());
    }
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

    index.legacy = version == 1;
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
            return rejectIndex(i18nc("@info", "the history index contains an invalid record"));
        }
        ids.insert(id);
        if (version == 1 && entry.value(u"managed"_s).toBool()) {
            index.managedIds.insert(id);
        }
        index.records.append({id, url, *origin, timestamp, entry.value(u"title"_s).toString()});
    }
    return true;
}

void HistoryStore::rescanDirectories()
{
    const auto changed = std::exchange(m_changedDirectories, {});
    // A peer may have added the deleted file since our last refresh. QSaveFile
    // makes this read atomic. Take the lock and read again only for mutations,
    // so creating/removing a lock file cannot keep waking the watcher.
    Index index;
    QString error;
    if (load(index, error) && !index.legacy) {
        const bool deletion = std::any_of(index.records.cbegin(), index.records.cend(), [&changed](const HistoryRecord &record) {
            const QFileInfo file(record.url.toLocalFile());
            return changed.contains(file.absolutePath()) && confirmedMissing(file.filePath());
        });
        if (deletion) {
            pruneDirectories(changed);
        } else if (index.records != m_records) {
            publish(std::move(index.records));
        }
    }
    watchLibrary(changed);
}

static bool writeJson(const QString &path, const QJsonObject &object, QString &error)
{
    QSaveFile file(path);
    const auto json = QJsonDocument(object).toJson();
    if (!file.open(QIODevice::WriteOnly) || file.write(json) != json.size() || !file.commit()) {
        error = file.errorString();
        return false;
    }
    return true;
}

static bool identicalFiles(const QFileInfo &source, const QFileInfo &target)
{
    if (!source.isFile() || source.isSymLink() || !target.isFile() || target.isSymLink() || source.size() != target.size()) {
        return false;
    }
    QFile left(source.filePath());
    QFile right(target.filePath());
    if (!left.open(QIODevice::ReadOnly) || !right.open(QIODevice::ReadOnly)) {
        return false;
    }
    std::array<char, 32 * 1024> a, b;
    while (true) {
        const qint64 count = left.read(a.data(), a.size());
        if (count < 0 || count != right.read(b.data(), b.size()) || std::memcmp(a.data(), b.data(), count) != 0) {
            return false;
        }
        if (count == 0) {
            return true;
        }
    }
}

static QString existingAutoSave(const QFileInfo &source, const QDir &directory, const QDateTime &timestamp, const QSet<QUrl> &claimed)
{
    // v1 did not store an auto-save URL. Only associate a unique byte-for-byte
    // match named for this exact second. Never infer identity from decoded pixels.
    QString pattern = Settings::imageFilenameTemplate();
    if (!pattern.contains(u"<UnixTime>"_s)
        && !(pattern.contains(u"<yyyy>"_s) && pattern.contains(u"<MM>"_s) && pattern.contains(u"<dd>"_s)
             && pattern.contains(u"<HH>"_s) && pattern.contains(u"<mm>"_s) && pattern.contains(u"<ss>"_s))) {
        return {};
    }
    const QString counter = u"\uE000"_s;
    pattern.replace(QRegularExpression(u"<#+>"_s), counter);
    const auto rendered = ExportManager::formattedFilename(pattern, timestamp).section(u'/', -1);
    QString expression = QRegularExpression::escape(rendered);
    expression.replace(QRegularExpression::escape(counter), u"[0-9]+"_s);
    const QRegularExpression name(QRegularExpression::anchoredPattern(expression + u"(?:-[0-9]+)?\\.png"_s));
    QString match;
    const auto files = directory.entryInfoList({u"*.png"_s}, QDir::Files | QDir::NoSymLinks, QDir::Unsorted);
    for (const auto &file : files) {
        if (!name.match(file.fileName()).hasMatch() || claimed.contains(QUrl::fromLocalFile(file.filePath())) || !identicalFiles(source, file)) {
            continue;
        }
        if (!match.isEmpty()) {
            return {}; // Ambiguous: preserve both files and migrate separately.
        }
        match = file.filePath();
    }
    return match;
}

bool HistoryStore::migrateManagedFiles(Index &index, QString &error) const
{
    // Keep the v2 entries schema unchanged. This short-lived journal records
    // v1 ownership across a partial migration and the commit/unlink boundary:
    // empty destination = not transferred; URL = remove only after index commit.
    QFile journal(QDir(m_historyPath).filePath(u"migration.json"_s));
    QJsonObject previous;
    if (journal.open(QIODevice::ReadOnly)) {
        const auto document = QJsonDocument::fromJson(journal.readAll());
        if (!document.isObject() || journal.error() != QFile::NoError) {
            error = i18nc("@info", "Could not read the image history migration record.");
            return false;
        }
        previous = document.object();
        journal.close();
    } else if (!confirmedMissing(journal.fileName())) {
        error = journal.errorString();
        return false;
    } else if (!index.legacy) {
        return true;
    }

    const auto libraryUrl = Settings::imageSaveLocation();
    const auto libraryPath = libraryUrl.isLocalFile() ? QDir::cleanPath(libraryUrl.toLocalFile()) : QString();
    const QFileInfo files(m_filesPath);
    const auto resolvedHistory = QFileInfo(m_historyPath).canonicalFilePath();
    const bool canMove = !files.isSymLink() && accessibleDirectory(files) && files.isWritable()
        && !libraryPath.isEmpty() && QDir().mkpath(libraryPath);
    const QString library = canMove ? QFileInfo(libraryPath).canonicalFilePath() : QString();
    QSet<QUrl> claimed;
    QHash<qint64, int> capturesPerSecond;
    for (const auto &record : std::as_const(index.records)) {
        claimed.insert(canonicalUrl(record.url));
        if (record.origin == HistoryRecord::Origin::Capture) {
            ++capturesPerSecond[record.timestamp.toSecsSinceEpoch()];
        }
    }

    auto staged = index.records;
    auto prepared = previous;
    QJsonObject pending;
    QList<std::pair<QString, QString>> copies;
    // Oldest first so <#> numbering follows capture order.
    for (auto record = staged.rbegin(); record != staged.rend(); ++record) {
        const QString &id = record->id;
        const auto uuid = QUuid::fromString(id);
        if (record->origin != HistoryRecord::Origin::Capture || uuid.isNull() || id != uuid.toString(QUuid::WithoutBraces)
            || (index.legacy ? !index.managedIds.contains(id) : !previous.value(id).isString())) {
            continue;
        }
        const QFileInfo source(QDir(m_filesPath).filePath(id + u".png"_s));
        const QString prior = previous.value(id).toString();
        // A v2 retry is already authorized by the journal. Resolve only the
        // history root: files/ itself can be offline while we read the index.
        if (record->url != QUrl::fromLocalFile(source.filePath())
            && (index.legacy || resolvedHistory.isEmpty() || record->url != QUrl::fromLocalFile(resolvedHistory + u"/files/"_s + source.fileName()))) {
            if (!index.legacy && !prior.isEmpty() && record->url == QUrl(prior)) {
                pending.insert(id, prior); // An earlier v2 commit still needs cleanup.
            }
            continue;
        }
        if (source.isSymLink() || files.isSymLink() || confirmedMissing(source.filePath())) {
            continue;
        }
        pending.insert(id, QString());
        if (library.isEmpty() || !source.isFile() || library == files.canonicalFilePath()) {
            continue;
        }
        const auto timestamp = record->timestamp.toLocalTime();
        const QString name = ExportManager::formattedFilename(Settings::imageFilenameTemplate(), timestamp, {}, QUrl::fromLocalFile(library));
        const QString base = QDir::cleanPath(QDir(library).filePath(name));
        const QDir directory = QFileInfo(base).absoluteDir();
        if (!base.startsWith(library + u'/') || !QDir().mkpath(directory.path()) || directory.canonicalPath() != directory.path()) {
            continue;
        }
        QString target;
        const auto interrupted = QUrl(prior);
        if (interrupted.isLocalFile() && !claimed.contains(canonicalUrl(interrupted)) && QFileInfo(interrupted.toLocalFile()).absoluteDir() == directory
            && identicalFiles(source, QFileInfo(interrupted.toLocalFile()))) {
            target = interrupted.toLocalFile();
        } else if (capturesPerSecond.value(timestamp.toSecsSinceEpoch()) == 1) {
            target = existingAutoSave(source, directory, timestamp, claimed);
        }
        if (target.isEmpty()) {
            target = base + u".png"_s;
            for (int suffix = 1; QFileInfo::exists(target) || claimed.contains(QUrl::fromLocalFile(target)); ++suffix) {
                target = u"%1-%2.png"_s.arg(base).arg(suffix);
            }
            // Write intent before copying: a crash between copying and the v2
            // commit must not allocate another counter on the next start.
            prepared.insert(id, QUrl::fromLocalFile(target).toString(QUrl::FullyEncoded));
            if (!writeJson(journal.fileName(), prepared, error)) {
                break;
            }
            if (!QFile::copy(source.filePath(), target)) {
                continue;
            }
            copies.append({source.filePath(), target});
        }
        record->url = QUrl::fromLocalFile(target);
        record->title = QFileInfo(target).fileName();
        claimed.insert(canonicalUrl(record->url));
        pending.insert(id, record->url.toString(QUrl::FullyEncoded));
    }

    if (!error.isEmpty() || (!pending.isEmpty() && pending != prepared && !writeJson(journal.fileName(), pending, error))
        || ((index.legacy || staged != index.records) && !commit(staged, error))) {
        // Never roll back an existing auto-save or a destination since changed by someone else.
        for (const auto &[source, target] : std::as_const(copies)) {
            if (identicalFiles(QFileInfo(source), QFileInfo(target))) {
                QFile::remove(target);
            }
        }
        return false;
    }
    index.records = std::move(staged);
    const auto beforeCleanup = pending.size();
    // A second entry (possibly an alias) can still own the old path. In that
    // case retire the cleanup request without deleting the indexed file.
    claimed.clear();
    if (!pending.isEmpty()) {
        for (const auto &record : std::as_const(index.records)) {
            claimed.insert(canonicalUrl(record.url));
        }
    }
    for (auto it = pending.begin(); it != pending.end();) {
        const auto target = QUrl(it.value().toString());
        const QFileInfo source(QDir(m_filesPath).filePath(it.key() + u".png"_s));
        if (confirmedMissing(source.filePath())
            || (target.isLocalFile() && claimed.contains(canonicalUrl(QUrl::fromLocalFile(source.filePath()))))
            || (!files.isSymLink() && target.isLocalFile() && source.filePath() != target.toLocalFile()
                && identicalFiles(source, QFileInfo(target.toLocalFile())) && QFile::remove(source.filePath()))) {
            it = pending.erase(it);
        } else {
            ++it;
        }
    }
    if (pending.isEmpty()) {
        if (journal.exists()) {
            journal.remove();
        }
    } else if (pending.size() != beforeCleanup && !writeJson(journal.fileName(), pending, error)) {
        return false;
    }
    if (!files.isSymLink()) {
        QDir().rmdir(m_filesPath); // Only succeeds for an empty directory.
    }
    return true;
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
    return writeJson(m_indexPath, {{u"version"_s, 2}, {u"entries"_s, entries}}, error);
}

bool HistoryStore::update(const std::function<bool(QList<HistoryRecord> &, QString &)> &mutate)
{
    Index index;
    QString error;
    QLockFile lock(m_indexPath + u".lock"_s);
    if (!lockIndex(lock)) {
        if (!m_model && load(index, error)) {
            m_records = std::move(index.records); // Read-only startup; never mutate without the lock.
        }
        if (error.isEmpty()) {
            error = i18nc("@info", "Could not lock the image history index.");
        }
    } else {
        if (load(index, error)) {
            if ((!m_model || index.legacy) && !migrateManagedFiles(index, error)) {
                error = i18nc("@info", "Could not move image history into the screenshot folder: %1", error);
            }
            if (!m_model) {
                m_records = index.records;
            }
            if (error.isEmpty()) {
                // Decide legacy ownership using the original URLs before resolving
                // aliases. Retain the first (newest) record for each file.
                const bool normalized = (!m_model || index.legacy) && normalizeUrls(index.records);
                const bool changed = mutate(index.records, error);
                if (error.isEmpty() && (normalized || changed) && !commit(index.records, error)) {
                    error = i18nc("@info", "Could not update image history: %1", error);
                }
            }
        }
        lock.unlock(); // Qt model notifications can reenter the store.
    }
    if (!error.isEmpty()) {
        if (m_model) {
            fail(error);
        } else {
            m_initializationError = error;
        }
        return false;
    }
    if (index.records != m_records) {
        publish(std::move(index.records));
    }
    return true;
}

void HistoryStore::publish(QList<HistoryRecord> records)
{
    if (m_model) {
        m_model->refresh([this, &records] {
            m_records = std::move(records);
        });
        watchLibrary();
    } else {
        m_records = std::move(records);
    }
}

void HistoryStore::watchLibrary(const QSet<QString> &changed)
{
    QSet<QString> directories;
    const auto library = Settings::imageSaveLocation();
    if (library.isLocalFile()) {
        directories.insert(QDir::cleanPath(library.toLocalFile()));
    }
    QSet<QString> unavailable;
    QSet<QString> currentIds;
    for (const auto &record : std::as_const(m_records)) {
        currentIds.insert(record.id);
        directories.insert(QFileInfo(record.url.toLocalFile()).absolutePath());
        if (!fileExists(record.url)) {
            unavailable.insert(record.id);
        }
    }
    // Directory watches follow the inode across rename on Linux. Watch its
    // parent too; when the path disappears, watch the nearest reachable ancestor.
    QSet<QString> wanted;
    for (const auto &directory : std::as_const(directories)) {
        QFileInfo current(directory);
        if (accessibleDirectory(current)) {
            wanted.insert(directory);
            current = QFileInfo(current.absolutePath());
        }
        while (!accessibleDirectory(current) && current.absoluteFilePath() != current.absolutePath()) {
            current = QFileInfo(current.absolutePath());
        }
        if (accessibleDirectory(current)) {
            wanted.insert(current.absoluteFilePath());
        }
    }
    const auto watched = m_watcher.directories();
    for (const auto &path : watched) {
        if (!wanted.contains(path) || changed.contains(QFileInfo(path).absolutePath())) {
            m_watcher.removePath(path);
        } else {
            wanted.remove(path);
        }
    }
    for (const auto &path : std::as_const(wanted)) {
        m_watcher.addPath(path);
    }
    m_model->m_revisions.removeIf([&currentIds](auto it) {
        return !currentIds.contains(it.key());
    });
    const auto availabilityChanged = (unavailable - m_unavailable) | (m_unavailable - unavailable);
    m_unavailable = std::move(unavailable);
    for (const auto &id : availabilityChanged) {
        if (currentIds.contains(id)) {
            m_model->invalidateFile(id);
        }
    }
}

void HistoryStore::fail(const QString &message)
{
    Q_EMIT errorMessage(message);
}
