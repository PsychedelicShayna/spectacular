/*
 * SPDX-FileCopyrightText: 2026 Alexandra Shayna Kömmerling
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#pragma once

#include <QAbstractListModel>
#include <QDateTime>
#include <QFileSystemWatcher>
#include <QHash>
#include <QSet>
#include <QTimer>
#include <QUrl>

#include <functional>
#include <memory>
#include <optional>

class HistoryStore;

/**
 * One image file the history knows about. History is an index of files on disk, mostly the
 * capture library; it never owns a copy of its own.
 */
struct HistoryRecord {
    enum class Origin {
        Capture,
        OpenedFile,
        BlankCanvas,
    };

    QString id;
    QUrl url;
    Origin origin = Origin::Capture;
    QDateTime timestamp;
    QString title;
    // Filesystem and directory identity observed while this URL was present.
    QString volume;

    bool isAvailable() const;

    bool operator==(const HistoryRecord &) const = default;
};

class HistoryModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(int count READ rowCount NOTIFY countChanged FINAL)
    Q_PROPERTY(int currentIndex READ currentIndex WRITE setCurrentIndex NOTIFY currentIndexChanged FINAL)
    Q_PROPERTY(QUrl currentUrl READ currentUrl NOTIFY currentIndexChanged FINAL)
    Q_PROPERTY(QString currentTitle READ currentTitle NOTIFY currentIndexChanged FINAL)
    Q_PROPERTY(bool currentAvailable READ currentAvailable NOTIFY currentIndexChanged FINAL)

public:
    enum Role {
        IdRole = Qt::UserRole + 1,
        UrlRole,
        OriginRole,
        TimestampRole,
        TitleRole,
        AvailableRole,
        RevisionRole,
    };
    Q_ENUM(Role)

    explicit HistoryModel(HistoryStore *store);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    int currentIndex() const;
    void setCurrentIndex(int index);
    QUrl currentUrl() const;
    QString currentTitle() const;
    bool currentAvailable() const;

    const HistoryRecord *recordAt(int row) const;
    int rowOf(const QString &id) const;
    void watchPreview(const QString &id);
    /// Rebuilds the rows; replaceRecords, when given, swaps the store's records in between.
    void refresh(const std::function<void()> &replaceRecords = {});

    // Thumbnail and preview actions. The shell acts on rows; the requests below are answered
    // by SpectacleCore, which owns tabs, the clipboard and hooks.
    Q_INVOKABLE void openInTab(int row);
    Q_INVOKABLE void copyImage(int row);
    Q_INVOKABLE void copyPath(int row);
    Q_INVOKABLE void showInFolder(int row);
    Q_INVOKABLE void runHook(int row, const QString &hookId);
    /// Removes the entry from history only; the file stays on disk.
    Q_INVOKABLE void forget(int row);
    /// Moves the file to the trash and removes its entry. On failure the entry stays.
    Q_INVOKABLE void moveToTrash(int row);
    /// Copies the image, then moves its file to the trash; refused while a tab has unsaved changes.
    Q_INVOKABLE void copyAndEject(int row);

Q_SIGNALS:
    void countChanged();
    void currentIndexChanged();
    void openInTabRequested(const QString &id);
    void showInFolderRequested(const QString &id);
    void copyImageRequested(const QString &id);
    void copyAndEjectRequested(const QString &id);
    void copyPathRequested(const QString &id);
    void runHookRequested(const QString &id, const QString &hookId);

private:
    friend class HistoryStore;
    void invalidateFile(const QString &id);
    void rebuildRows(const QString &selectedId);

    HistoryStore *const m_store;
    QList<int> m_rows;
    QHash<QString, int> m_revisions;
    QString m_previewId;
    QFileSystemWatcher m_previewWatcher;
    QTimer m_previewTimer;
    int m_currentIndex = -1;
};

class HistoryStore : public QObject
{
    Q_OBJECT

public:
    /// dataRoot defaults to the application data location; the index lives in <dataRoot>/history.
    explicit HistoryStore(const QString &dataRoot = {}, QObject *parent = nullptr);

    HistoryModel *model() const;
    const QList<HistoryRecord> &records() const;

    /**
     * Indexes an existing local file once per URL. Without a timestamp, an existing
     * record keeps its position. Pass the capture time when replacing the file with
     * a new capture so it appears first without losing its history ID. Rewriting a
     * file also invalidates its thumbnail without resetting unrelated rows.
     */
    std::optional<HistoryRecord>
    addFile(HistoryRecord::Origin origin, const QUrl &url, const QString &title, const QDateTime &timestamp = {});
    const HistoryRecord *findById(const QString &id) const;
    const HistoryRecord *findByUrl(const QUrl &url) const;
    bool forget(const QString &id);
    bool moveToTrash(const QString &id);
    /// Drops confirmed deletions, retaining entries on unavailable storage.
    void pruneMissing();
    QString initializationError() const;

    static QUrl canonicalUrl(const QUrl &url);

Q_SIGNALS:
    void errorMessage(const QString &message);

private:
    friend class HistoryModel;

    static QString originName(HistoryRecord::Origin origin);
    static std::optional<HistoryRecord::Origin> originFromName(const QString &name);
    struct Index;
    bool load(Index &index, QString &error) const;
    bool migrateManagedFiles(Index &index, QString &error) const;
    bool commit(const QList<HistoryRecord> &records, QString &error) const;
    void publish(QList<HistoryRecord> records);
    bool update(const std::function<bool(QList<HistoryRecord> &, QString &)> &mutate);
    void pruneDirectories(const QSet<QString> &directories);
    void rescanDirectories();
    void watchLibrary(const QSet<QString> &changed = {});
    void fail(const QString &message);

    QString m_historyPath;
    QString m_filesPath;
    QString m_indexPath;
    QList<HistoryRecord> m_records;
    std::unique_ptr<HistoryModel> m_model;
    QFileSystemWatcher m_watcher;
    QTimer m_directoryTimer;
    QTimer m_mountTimer;
    QHash<QString, QString> m_directoryVolumes;
    size_t m_indexStamp = 0;
    QSet<QString> m_changedDirectories;
    QSet<QString> m_unavailable;
    QString m_initializationError;
};
