/*
 * SPDX-FileCopyrightText: 2026 Alexandra Shayna Kömmerling
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#include "HistoryStore.h"

#include "ExportManager.h"
#include "ImageMetaData.h"
#include "settings.h"

#include <KLocalizedString>

#include <QColorSpace>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include <QRegularExpression>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTemporaryFile>
#include <QUuid>

#include <algorithm>
#include <array>
#include <cerrno>
#include <cstring>
#include <fcntl.h>
#include <filesystem>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>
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

// Device numbers are assigned anew on boot. Use the filesystem's own ID
// and the directory inode: an empty mount point isn't evidence of deletion.
static QString directoryVolume(int fd)
{
    struct stat info;
    struct statvfs volume;
    if (::faccessat(fd, ".", R_OK | X_OK, 0) != 0 || ::fstat(fd, &info) != 0 || ::fstatvfs(fd, &volume) != 0 || volume.f_fsid == 0) {
        return {};
    }
    return QString::number(volume.f_fsid, 16) + u':' + QString::number(info.st_ino, 16);
}

static QString directoryVolume(const QString &directory)
{
    const int fd = ::open(QFile::encodeName(directory).constData(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (fd < 0) {
        return {};
    }
    const auto volume = directoryVolume(fd);
    ::close(fd);
    return volume;
}

static bool normalizeUrls(QList<HistoryRecord> &records)
{
    bool changed = false;
    QSet<QUrl> seen;
    seen.reserve(records.size());
    QSet<QString> duplicateIds;
    for (qsizetype index = 0; index < records.size(); ++index) {
        const auto &record = records.at(index);
        // A replacement mount can expose a symlink or another indexed file
        // at this path. Neither can change the identity of the offline row.
        if (!record.volume.isEmpty() && !record.isAvailable()) {
            continue;
        }
        const QUrl canonical = HistoryStore::canonicalUrl(record.url);
        if (!record.volume.isEmpty() && record.url != canonical && directoryVolume(QFileInfo(canonical.toLocalFile()).absolutePath()) != record.volume) {
            continue;
        }
        if (seen.contains(canonical)) {
            duplicateIds.insert(record.id);
            continue;
        }
        seen.insert(canonical);
        if (record.url != canonical) {
            records[index].url = canonical;
            changed = true;
        }
    }
    if (!duplicateIds.isEmpty()) {
        records.removeIf([&duplicateIds](const auto &record) {
            return duplicateIds.contains(record.id);
        });
    }
    return changed || !duplicateIds.isEmpty();
}

static bool missingOnOriginalStorage(const HistoryRecord &record)
{
    const QFileInfo file(record.url.toLocalFile());
    if (record.volume.isEmpty() || !confirmedMissing(file.filePath())) {
        return false;
    }
    // Pin the directory while checking both its identity and the missing name.
    // An intervening mount swap must never validate a lookup on a different disk.
    const int fd = ::open(QFile::encodeName(file.absolutePath()).constData(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (fd < 0) {
        return false;
    }
    struct stat info;
    const auto name = QFile::encodeName(file.fileName());
    const bool missing = directoryVolume(fd) == record.volume && ::fstatat(fd, name.constData(), &info, AT_SYMLINK_NOFOLLOW) != 0 && errno == ENOENT;
    ::close(fd);
    return missing;
}

static size_t indexStamp(const QString &path)
{
    struct stat info;
    if (::stat(QFile::encodeName(path).constData(), &info) != 0) {
        return 0;
    }
    return qHashMulti(0, info.st_ino, info.st_size, info.st_mtim.tv_sec, info.st_mtim.tv_nsec);
}

bool HistoryRecord::isAvailable() const
{
    return fileExists(url) && (volume.isEmpty() || volume == directoryVolume(QFileInfo(url.toLocalFile()).absolutePath()));
}

static bool lockIndex(QLockFile &lock)
{
    // Local dead owners are detected by PID. Give remote owners a finite but
    // generous lease, without blocking the GUI for seconds on contention.
    lock.setStaleLockTime(24 * 60 * 60 * 1000);
    return lock.tryLock(250);
}

HistoryModel::HistoryModel(HistoryStore *store)
    : QAbstractListModel(store)
    , m_store(store)
{
    rebuildRows({});
    connect(Settings::self(), &Settings::includeNonCaptureHistoryChanged, this, [this] {
        refresh();
    });
    m_previewTimer.setSingleShot(true);
    m_previewTimer.setInterval(100);
    connect(&m_previewWatcher, &QFileSystemWatcher::fileChanged, this, [this] {
        m_previewTimer.start();
    });
    connect(&m_previewTimer, &QTimer::timeout, this, [this] {
        const auto id = m_previewId;
        watchPreview(id); // An atomic replacement drops the old inode's watch.
        if (!id.isEmpty() && m_store->findById(id)) {
            invalidateFile(id);
        }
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
        return record->isAvailable();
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

void HistoryModel::watchPreview(const QString &id)
{
    if (m_previewId != id) {
        m_previewTimer.stop();
        m_previewId = id;
    }
    const auto record = id.isEmpty() ? nullptr : m_store->findById(id);
    const QString path = record && record->isAvailable() ? record->url.toLocalFile() : QString();
    const auto watched = m_previewWatcher.files();
    if (watched.contains(path)) {
        return;
    }
    if (!watched.isEmpty()) {
        m_previewWatcher.removePaths(watched);
    }
    if (!path.isEmpty()) {
        m_previewWatcher.addPath(path);
    }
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
    return record && record->isAvailable();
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
        if (!record->isAvailable()) {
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

void HistoryModel::copyAndEject(int row)
{
    if (const auto record = recordAt(row)) {
        const QString id = record->id;
        Q_EMIT copyAndEjectRequested(id);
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
    // Inotify need not announce an unmount or a rename of a watched
    // directory itself. Check directory identities, not every image.
    connect(&m_mountTimer, &QTimer::timeout, this, [this] {
        for (auto it = m_directoryVolumes.cbegin(); it != m_directoryVolumes.cend(); ++it) {
            if (directoryVolume(it.key()) != it.value()) {
                m_changedDirectories.insert(it.key());
            }
        }
        if (!m_changedDirectories.isEmpty() && !m_directoryTimer.isActive()) {
            m_directoryTimer.start();
        }
    });
    m_mountTimer.start(2000);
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
            if (!existing->isAvailable()) {
                error = i18nc("@info", "The indexed image belongs to unavailable storage: %1", canonical.toLocalFile());
                return false;
            }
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
        saved->volume = directoryVolume(QFileInfo(canonical.toLocalFile()).absolutePath());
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
        const bool missing = confirmedMissing(path);
        if ((missing && !missingOnOriginalStorage(*record))
            || (!missing && (!record->isAvailable() || !QFileInfo(QFileInfo(path).absolutePath()).isWritable() || !QFile::moveToTrash(path)
                             || !confirmedMissing(path)))) {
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
        QHash<QString, QString> volumes;
        bool learnedVolume = false;
        QSet<QString> missing;
        for (qsizetype i = 0; i < records.size(); ++i) {
            const auto &record = records.at(i);
            const QFileInfo file(record.url.toLocalFile());
            const auto directory = file.absolutePath();
            if (!directories.isEmpty() && !directories.contains(directory)) {
                continue;
            }
            if (record.volume.isEmpty()) {
                // Pre-witness rows cannot prove a deletion until the image has
                // actually been observed. Never learn from an empty mount point.
                if (file.isFile() && file.isReadable()) {
                    if (!volumes.contains(directory)) {
                        volumes.insert(directory, directoryVolume(directory));
                    }
                    const auto volume = volumes.value(directory);
                    if (!volume.isEmpty()) {
                        records[i].volume = volume;
                        learnedVolume = true;
                    }
                }
            } else if (missingOnOriginalStorage(record)) {
                missing.insert(record.id);
            }
        }
        if (!missing.isEmpty()) {
            records.removeIf([&missing](const HistoryRecord &record) {
                return missing.contains(record.id);
            });
        }
        return learnedVolume || !missing.isEmpty();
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
        index.records.append({id, url, *origin, timestamp, entry.value(u"title"_s).toString(), entry.value(u"volume"_s).toString()});
    }
    return true;
}

void HistoryStore::rescanDirectories()
{
    const auto events = std::exchange(m_changedDirectories, {});
    QSet<QString> changed;
    for (auto it = m_directoryVolumes.cbegin(); it != m_directoryVolumes.cend(); ++it) {
        if (events.contains(it.key()) || (it.value().isEmpty() && !directoryVolume(it.key()).isEmpty())) {
            changed.insert(it.key());
        }
    }
    // Sample before opening: an intervening peer rename must leave the stamp
    // stale rather than associate the peer's stamp with our older JSON.
    const auto stamp = indexStamp(m_indexPath);
    if (stamp != m_indexStamp) {
        Index index;
        QString error;
        if (load(index, error) && !index.legacy) {
            m_indexStamp = stamp;
            if (index.records != m_records) {
                publish(std::move(index.records));
            }
        }
    }
    if (changed.isEmpty()) {
        return;
    }
    const bool needsWrite = std::any_of(m_records.cbegin(), m_records.cend(), [&changed](const HistoryRecord &record) {
        const QFileInfo file(record.url.toLocalFile());
        return changed.contains(file.absolutePath())
            && (record.volume.isEmpty() ? file.isFile() && !directoryVolume(file.absolutePath()).isEmpty() : missingOnOriginalStorage(record));
    });
    if (needsWrite) {
        pruneDirectories(changed);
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

// An I/O failure is not proof that a prepared transfer differs from its source.
static std::optional<bool> identicalFiles(const QFileInfo &source, const QFileInfo &target)
{
    if (!source.isFile() || source.isSymLink() || !target.isFile() || target.isSymLink() || source.size() != target.size()) {
        return false;
    }
    QFile left(source.filePath());
    QFile right(target.filePath());
    if (!left.open(QIODevice::ReadOnly) || !right.open(QIODevice::ReadOnly)) {
        return std::nullopt;
    }
    std::array<char, 32 * 1024> a, b;
    while (true) {
        const qint64 count = left.read(a.data(), a.size());
        const qint64 other = right.read(b.data(), b.size());
        if (count < 0 || other < 0) {
            return std::nullopt;
        }
        if (count != other || std::memcmp(a.data(), b.data(), count) != 0) {
            return false;
        }
        if (count == 0) {
            return true;
        }
    }
}

static bool matchesLegacySave(const QString &source, const QString &target)
{
    QImageReader reader(target, "PNG");
    const QImage saved = reader.read();
    bool hasX = false;
    bool hasY = false;
    saved.text(ImageMetaData::Keys::logicalX).toDouble(&hasX);
    saved.text(ImageMetaData::Keys::logicalY).toDouble(&hasY);
    if (saved.isNull() || !hasX || !hasY) {
        return false;
    }
    const QImage managed(source, "PNG");
    if (managed.isNull() || managed.size() != saved.size() || managed.colorSpace() != saved.colorSpace()) {
        return false;
    }
    const auto keys = managed.textKeys();
    for (const auto &key : keys) {
        if (managed.text(key) != saved.text(key)) {
            return false;
        }
    }
    return managed.format() == saved.format() ? managed == saved
                                              : managed.convertToFormat(QImage::Format_RGBA8888) == saved.convertToFormat(QImage::Format_RGBA8888);
}

static QString existingAutoSave(const QFileInfo &source, const QDir &directory, const QDateTime &timestamp, const QSet<QUrl> &claimed)
{
    // A v1 auto-save was separately encoded with logical coordinates. Only
    // pair a unique, unclaimed timestamped name with a matching v1 image.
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
        if (!name.match(file.fileName()).hasMatch()) {
            continue;
        }
        if (!match.isEmpty() || claimed.contains(HistoryStore::canonicalUrl(QUrl::fromLocalFile(file.filePath())))) {
            return {}; // Ambiguous: preserve both files and migrate separately.
        }
        match = file.filePath();
    }
    return !match.isEmpty() && matchesLegacySave(source.filePath(), match) ? match : QString();
}

static QString fileInode(const QString &path)
{
    struct stat info;
    if (::lstat(QFile::encodeName(path).constData(), &info) != 0 || !S_ISREG(info.st_mode)) {
        return {};
    }
    return QString::number(info.st_ino, 16);
}

static bool stageCopy(const QString &source, QTemporaryFile &staged)
{
    QFile input(source);
    if (!input.open(QIODevice::ReadOnly) || !staged.open()) {
        return false;
    }
    std::array<char, 64 * 1024> buffer;
    while (true) {
        const auto count = input.read(buffer.data(), buffer.size());
        if (count < 0 || staged.write(buffer.data(), count) != count) {
            return false;
        }
        if (count == 0) {
            return staged.flush() && ::fsync(staged.handle()) == 0;
        }
    }
}

static bool matchesPublication(const QJsonObject &intent, const QString &path)
{
    const auto inode = intent.value(u"inode"_s).toString();
    const auto volume = intent.value(u"volume"_s).toString();
    return !inode.isEmpty() && !volume.isEmpty() && inode == fileInode(path) && volume == directoryVolume(QFileInfo(path).absolutePath());
}

static bool matchesManagedSource(const QJsonObject &intent, const QFileInfo &source)
{
    const auto inode = intent.value(u"sourceInode"_s).toString();
    const auto volume = intent.value(u"sourceVolume"_s).toString();
    return !inode.isEmpty() && !volume.isEmpty() && inode == fileInode(source.filePath()) && volume == directoryVolume(source.absolutePath());
}

bool HistoryStore::migrateManagedFiles(Index &index, QString &error) const
{
    // Keep the v2 entries schema unchanged. This short-lived journal records
    // v1 ownership across a partial migration and the commit/unlink boundary:
    // An empty object is a pending transfer; a prepared publication records
    // its URL, volume and inode before the destination becomes visible.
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
    const bool canMove = !files.isSymLink() && accessibleDirectory(files) && files.isWritable() && !libraryPath.isEmpty();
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
    struct Copy {
        QString id;
        QString source;
        QString target;
    };
    QList<Copy> copies;
    QSet<QString> committedDestinations;
    // Oldest first so <#> numbering follows capture order.
    for (auto record = staged.rbegin(); record != staged.rend(); ++record) {
        const QString &id = record->id;
        const auto uuid = QUuid::fromString(id);
        if (record->origin != HistoryRecord::Origin::Capture || uuid.isNull() || id != uuid.toString(QUuid::WithoutBraces)
            || (index.legacy ? !index.managedIds.contains(id) : !previous.value(id).isObject())) {
            continue;
        }
        const QFileInfo source(QDir(m_filesPath).filePath(id + u".png"_s));
        auto intent = previous.value(id).toObject();
        const QString prior = intent.value(u"url"_s).toString();
        // A v2 retry may already have resolved a symlink in the history root.
        // Do not resolve files/ itself: it may be offline.
        if (record->url != QUrl::fromLocalFile(source.filePath())
            && (index.legacy || resolvedHistory.isEmpty() || record->url != QUrl::fromLocalFile(resolvedHistory + u"/files/"_s + source.fileName()))) {
            if (!index.legacy && !prior.isEmpty() && record->url == QUrl(prior)) {
                pending.insert(id, intent); // An earlier v2 commit still needs cleanup.
                if (record->isAvailable() && matchesPublication(intent, record->url.toLocalFile())) {
                    committedDestinations.insert(id);
                }
            }
            continue;
        }
        if (source.isSymLink() || files.isSymLink()) {
            continue;
        }
        pending.insert(id, intent);
        if (!canMove || !source.isFile() || !source.isReadable() || !record->isAvailable()) {
            continue;
        }
        const auto sourceInode = fileInode(source.filePath());
        const auto sourceVolume = directoryVolume(source.absolutePath());
        if (sourceInode.isEmpty() || sourceVolume.isEmpty() || (!prior.isEmpty() && !matchesManagedSource(intent, source))) {
            continue;
        }
        const auto interrupted = QUrl(prior);
        if (interrupted.isLocalFile()) {
            const auto expected = intent.value(u"volume"_s).toString();
            const auto current = directoryVolume(QFileInfo(interrupted.toLocalFile()).absolutePath());
            if (current.isEmpty() || (!expected.isEmpty() && expected != current)
                || (!fileExists(interrupted) && (expected.isEmpty() || !confirmedMissing(interrupted.toLocalFile())))) {
                continue;
            }
        }
        const QString library = QDir().mkpath(libraryPath) ? QFileInfo(libraryPath).canonicalFilePath() : QString();
        if (library.isEmpty() || library == files.canonicalFilePath()) {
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
        if (interrupted.isLocalFile() && matchesPublication(intent, interrupted.toLocalFile()) && !claimed.contains(canonicalUrl(interrupted))
            && QFileInfo(interrupted.toLocalFile()).absoluteDir() == directory) {
            const auto identical = identicalFiles(source, QFileInfo(interrupted.toLocalFile()));
            if (!identical.has_value()) {
                continue;
            }
            if (*identical) {
                target = interrupted.toLocalFile();
            }
        }
        if (prior.isEmpty() && capturesPerSecond.value(timestamp.toSecsSinceEpoch()) == 1) {
            target = existingAutoSave(source, directory, timestamp, claimed);
            if (!target.isEmpty()) {
                intent = {{u"url"_s, QUrl::fromLocalFile(target).toString(QUrl::FullyEncoded)},
                          {u"volume"_s, directoryVolume(directory.path())},
                          {u"sourceInode"_s, sourceInode},
                          {u"sourceVolume"_s, sourceVolume},
                          {u"inode"_s, fileInode(target)}};
            }
        }
        if (target.isEmpty()) {
            target = base + u".png"_s;
            for (int suffix = 1; QFileInfo::exists(target) || claimed.contains(QUrl::fromLocalFile(target)); ++suffix) {
                target = u"%1-%2.png"_s.arg(base).arg(suffix);
            }
            QTemporaryFile stagedFile(directory.filePath(u".spectacular-migration-XXXXXX"_s));
            if (!stageCopy(source.filePath(), stagedFile)) {
                continue;
            }
            intent = {{u"url"_s, QUrl::fromLocalFile(target).toString(QUrl::FullyEncoded)},
                      {u"volume"_s, directoryVolume(directory.path())},
                      {u"sourceInode"_s, sourceInode},
                      {u"sourceVolume"_s, sourceVolume},
                      {u"inode"_s, fileInode(stagedFile.fileName())}};
            if (!matchesPublication(intent, stagedFile.fileName())) {
                continue;
            }
            prepared.insert(id, intent);
            if (!writeJson(journal.fileName(), prepared, error)) {
                break;
            }
            if (ExportManager::publishNewFile(stagedFile, target)) {
                continue;
            }
            copies.append({id, source.filePath(), target});
        }
        if (!matchesPublication(intent, target)) {
            pending.insert(id, intent);
            continue;
        }
        record->url = QUrl::fromLocalFile(target);
        record->volume = intent.value(u"volume"_s).toString();
        committedDestinations.insert(id);
        record->title = QFileInfo(target).fileName();
        claimed.insert(canonicalUrl(record->url));
        pending.insert(id, intent);
    }

    if (!error.isEmpty() || (!pending.isEmpty() && pending != prepared && !writeJson(journal.fileName(), pending, error))
        || ((index.legacy || staged != index.records) && !commit(staged, error))) {
        // Never roll back an existing auto-save or a destination since changed by someone else.
        for (const auto &[id, source, target] : std::as_const(copies)) {
            if (matchesPublication(prepared.value(id).toObject(), target) && identicalFiles(QFileInfo(source), QFileInfo(target)) == true) {
                QFile::remove(target);
            }
        }
        return false;
    }
    index.records = std::move(staged);
    const auto beforeCleanup = pending.size();
    // Another row (including a symlink alias) may still own the old URL.
    claimed.clear();
    if (!pending.isEmpty()) {
        for (const auto &record : std::as_const(index.records)) {
            claimed.insert(canonicalUrl(record.url));
            if (committedDestinations.contains(record.id) && !record.isAvailable()) {
                committedDestinations.remove(record.id);
            }
        }
    }
    for (auto it = pending.begin(); it != pending.end();) {
        const auto intent = it.value().toObject();
        const auto target = QUrl(intent.value(u"url"_s).toString());
        const QFileInfo source(QDir(m_filesPath).filePath(it.key() + u".png"_s));
        if (!committedDestinations.contains(it.key())) {
            ++it;
            continue;
        }
        const QFileInfo destination(target.toLocalFile());
        if (confirmedMissing(source.filePath()) || claimed.contains(canonicalUrl(QUrl::fromLocalFile(source.filePath())))
            || (!files.isSymLink() && matchesManagedSource(intent, source) && target.isLocalFile() && matchesPublication(intent, destination.filePath())
                && (identicalFiles(source, destination) == true || matchesLegacySave(source.filePath(), destination.filePath()))
                && QFile::remove(source.filePath()))) {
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
            {u"volume"_s, record.volume},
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
            if (error.isEmpty()) {
                m_indexStamp = indexStamp(m_indexPath);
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
    QSet<QString> currentIds;
    for (const auto &record : std::as_const(m_records)) {
        currentIds.insert(record.id);
        directories.insert(QFileInfo(record.url.toLocalFile()).absolutePath());
    }
    QSet<QString> wanted{m_historyPath};
    QHash<QString, QString> volumes;
    for (const auto &directory : std::as_const(directories)) {
        volumes.insert(directory, directoryVolume(directory));
        QFileInfo current(directory);
        // Watch an ancestor only while the directory is unavailable.
        while (!accessibleDirectory(current) && current.absoluteFilePath() != current.absolutePath()) {
            current = QFileInfo(current.absolutePath());
        }
        if (accessibleDirectory(current)) {
            wanted.insert(current.absoluteFilePath());
        }
    }
    QSet<QString> unavailable = m_unavailable & currentIds;
    for (const auto &record : std::as_const(m_records)) {
        const auto directory = QFileInfo(record.url.toLocalFile()).absolutePath();
        if (!changed.isEmpty() && !changed.contains(directory)) {
            continue;
        }
        if ((!record.volume.isEmpty() && record.volume != volumes.value(directory)) || !fileExists(record.url)) {
            unavailable.insert(record.id);
        } else {
            unavailable.remove(record.id);
        }
    }
    const auto watched = m_watcher.directories();
    for (const auto &path : watched) {
        if (!wanted.contains(path) || volumes.value(path) != m_directoryVolumes.value(path)) {
            m_watcher.removePath(path);
        } else {
            wanted.remove(path);
        }
    }
    for (const auto &path : std::as_const(wanted)) {
        m_watcher.addPath(path);
    }
    m_directoryVolumes = std::move(volumes);
    m_model->watchPreview(m_model->m_previewId);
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
