/*
 * SPDX-FileCopyrightText: 2026 Alexandra Shayna Kömmerling
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#pragma once

#include <QAbstractListModel>
#include <QDateTime>
#include <QImage>
#include <QUrl>

#include <memory>
#include <optional>

class HistoryStore;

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
    bool managed = false;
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
        ManagedRole,
        AvailableRole,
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
    void refresh();

Q_SIGNALS:
    void countChanged();
    void currentIndexChanged();

private:
    void rebuildRows();

    HistoryStore *const m_store;
    QList<int> m_rows;
    int m_currentIndex = -1;
    QString m_currentId;
};

class HistoryStore : public QObject
{
    Q_OBJECT

public:
    explicit HistoryStore(const QString &dataRoot = {}, QObject *parent = nullptr);

    HistoryModel *model() const;
    const QList<HistoryRecord> &records() const;

    std::optional<HistoryRecord> addCapture(const QImage &image, const QString &title, const QDateTime &timestamp);
    std::optional<HistoryRecord>
    addExternal(HistoryRecord::Origin origin, const QUrl &url, const QString &title, const QDateTime &timestamp = QDateTime::currentDateTime());
    bool updateExternal(const QString &id, const QUrl &url, const QString &title);
    const HistoryRecord *findById(const QString &id) const;
    QString initializationError() const;

Q_SIGNALS:
    void errorMessage(const QString &message);

private:
    friend class HistoryModel;

    static QString originName(HistoryRecord::Origin origin);
    static std::optional<HistoryRecord::Origin> originFromName(const QString &name);
    static QUrl canonicalExternalUrl(const QUrl &url);
    bool load();
    bool commit(const QList<HistoryRecord> &records, QString *error) const;
    void publish(QList<HistoryRecord> records);
    void fail(const QString &detail);

    QString m_historyPath;
    QString m_filesPath;
    QString m_indexPath;
    QList<HistoryRecord> m_records;
    std::unique_ptr<HistoryModel> m_model;
    bool m_writable = true;
    QString m_initializationError;
};
