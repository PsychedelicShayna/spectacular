/*
 * SPDX-FileCopyrightText: 2026 Alexandra Shayna Kömmerling
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#pragma once

#include "ImageMetaData.h"

#include <Kollage/AnnotationDocument>

#include <QAbstractListModel>
#include <QDateTime>
#include <QPointF>
#include <QUrl>
#include <qqmlregistration.h>

#include <memory>

/**
 * Screen geometry a capture came from. Opened files carry none: arbitrary text chunks from a file
 * on disk must not turn into filename titles or export scaling.
 */
struct CaptureMetadata {
    QString windowTitle;
    /// Global logical position of the document's origin (the source image's top left).
    QPointF origin;
    ImageMetaData::SubGeometryList subGeometry;

    static CaptureMetadata fromImage(const QImage &image);
    /// Renders document with the metadata of the part of the capture its canvas now covers.
    static QImage render(const AnnotationDocument &document, const CaptureMetadata &metadata);
};

class DocumentSession : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("Document sessions are owned by Spectacular")
    Q_PROPERTY(quint64 sessionId READ sessionId CONSTANT FINAL)
    Q_PROPERTY(DocumentOrigin origin READ origin CONSTANT FINAL)
    Q_PROPERTY(AnnotationDocument *document READ document CONSTANT FINAL)
    Q_PROPERTY(QUrl sourceUrl READ sourceUrl CONSTANT FINAL)
    Q_PROPERTY(QUrl saveUrl READ saveUrl NOTIFY saveUrlChanged FINAL)
    Q_PROPERTY(QUrl suggestedSaveUrl READ suggestedSaveUrl WRITE setSuggestedSaveUrl NOTIFY suggestedSaveUrlChanged FINAL)
    Q_PROPERTY(QString historyId READ historyId NOTIFY historyIdChanged FINAL)
    Q_PROPERTY(QString title READ title NOTIFY titleChanged FINAL)
    Q_PROPERTY(QDateTime timestamp READ timestamp CONSTANT FINAL)
    Q_PROPERTY(quint64 revision READ revision NOTIFY revisionChanged FINAL)
    Q_PROPERTY(bool dirty READ dirty NOTIFY dirtyChanged FINAL)
    Q_PROPERTY(qreal zoom READ zoom WRITE setZoom NOTIFY zoomChanged FINAL)
    Q_PROPERTY(QPointF viewportPosition READ viewportPosition WRITE setViewportPosition NOTIFY viewportPositionChanged FINAL)

public:
    enum class DocumentOrigin {
        Capture,
        OpenedFile,
        BlankCanvas,
    };
    Q_ENUM(DocumentOrigin)

    explicit DocumentSession(DocumentOrigin origin,
                             std::unique_ptr<AnnotationDocument> document,
                             const QUrl &sourceUrl = {},
                             const QUrl &saveUrl = {},
                             const QString &historyId = {},
                             const QString &title = {},
                             const QDateTime &timestamp = QDateTime::currentDateTime(),
                             QObject *parent = nullptr);

    quint64 sessionId() const;
    DocumentOrigin origin() const;
    AnnotationDocument *document() const;
    QUrl sourceUrl() const;
    QUrl saveUrl() const;
    // Save As transfers ownership to the new file; sourceUrl remains provenance only.
    QUrl ownedUrl() const;
    QUrl suggestedSaveUrl() const;
    // A command-line destination belongs to this capture, but is not an owned file until written.
    void setRequestedOutput(const QUrl &url);
    QUrl saveDestination() const;
    QUrl saveDialogUrl() const;
    QString historyId() const;
    QString title() const;
    QDateTime timestamp() const;
    quint64 revision() const;
    bool dirty() const;
    qreal zoom() const;
    QPointF viewportPosition() const;

    void setSaveUrl(const QUrl &url);
    void setSuggestedSaveUrl(const QUrl &url);
    void setHistoryId(const QString &id);
    void setTitle(const QString &title);
    void setZoom(qreal zoom);
    void setViewportPosition(const QPointF &position);
    void markClean(quint64 revision);
    /// Returns false if a placement or edited transform could not be recorded.
    bool commitTransformForSave();
    void setCaptureMetadata(const CaptureMetadata &metadata);
    /// The composed image to save, copy or share, carrying its capture metadata.
    QImage renderImage() const;

Q_SIGNALS:
    void saveUrlChanged();
    void suggestedSaveUrlChanged();
    void historyIdChanged();
    void titleChanged();
    void revisionChanged();
    void dirtyChanged();
    void zoomChanged();
    void viewportPositionChanged();

private:
    const quint64 m_sessionId;
    DocumentOrigin m_origin;
    std::unique_ptr<AnnotationDocument> m_document;
    QUrl m_sourceUrl;
    QUrl m_saveUrl;
    QUrl m_suggestedSaveUrl;
    QUrl m_requestedOutput;
    QString m_historyId;
    QString m_title;
    QDateTime m_timestamp;
    quint64 m_revision = 0;
    bool m_baseDirty = false;
    bool m_transformEdited = false;
    qreal m_zoom = 0;
    QPointF m_viewportPosition;
    CaptureMetadata m_captureMetadata;
};

class DocumentSessionModel : public QAbstractListModel
{
    Q_OBJECT
    QML_ELEMENT
    QML_UNCREATABLE("The document model is owned by Spectacular")

public:
    enum Role {
        SessionRole = Qt::UserRole + 1,
        TitleRole,
        DirtyRole,
        OriginRole,
        SourceUrlRole,
        SaveUrlRole,
        TimestampRole,
    };
    Q_ENUM(Role)

    explicit DocumentSessionModel(QObject *parent = nullptr);

    int rowCount(const QModelIndex &parent = {}) const override;
    QVariant data(const QModelIndex &index, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    DocumentSession *at(int index) const;
    Q_INVOKABLE DocumentSession *sessionById(quint64 id) const;
    int indexOf(const DocumentSession *session) const;
    DocumentSession *findBySourceUrl(const QUrl &url) const;
    DocumentSession *findByOwnedUrl(const QUrl &url, const DocumentSession *except = nullptr) const;
    static QUrl suggestedDirectoryForNewSession(const DocumentSession *activeSession, const QUrl &globalDefaultDirectory);
    DocumentSession *append(DocumentSession *session);
    bool remove(DocumentSession *session);

private:
    QList<DocumentSession *> m_sessions;
};
