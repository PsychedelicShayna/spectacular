/*
 * SPDX-FileCopyrightText: 2026 Alexandra Shayna Kömmerling
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#include "DocumentSession.h"

#include <QFileInfo>

// Sessions and their model live on the GUI thread. Zero denotes an export without a tab.
static quint64 nextSessionId = 1;

CaptureMetadata CaptureMetadata::fromImage(const QImage &image)
{
    return {ImageMetaData::windowTitle(image), ImageMetaData::logicalXY(image), ImageMetaData::subGeometryList(image)};
}

QImage CaptureMetadata::render(const AnnotationDocument &document, const CaptureMetadata &metadata)
{
    QImage image = document.renderToImage();
    const QPointF position = metadata.origin + document.canvasRect().topLeft();
    ImageMetaData::setLogicalXY(image, position.x(), position.y());
    if (!metadata.windowTitle.isEmpty()) {
        ImageMetaData::setWindowTitle(image, metadata.windowTitle);
    }
    ImageMetaData::setSubGeometryList(image, metadata.subGeometry);
    return image;
}

DocumentSession::DocumentSession(DocumentOrigin origin,
                                 std::unique_ptr<AnnotationDocument> document,
                                 const QUrl &sourceUrl,
                                 const QUrl &saveUrl,
                                 const QString &historyId,
                                 const QString &title,
                                 const QDateTime &timestamp,
                                 QObject *parent)
    : QObject(parent)
    , m_sessionId(nextSessionId++)
    , m_origin(origin)
    , m_document(std::move(document))
    , m_sourceUrl(sourceUrl)
    , m_saveUrl(saveUrl)
    , m_historyId(historyId)
    , m_title(title)
    , m_timestamp(timestamp)
    , m_baseDirty(saveUrl.isEmpty() && (origin == DocumentOrigin::Capture || origin == DocumentOrigin::BlankCanvas))
{
    Q_ASSERT(m_document);
    if (m_title.isEmpty()) {
        const auto url = m_saveUrl.isEmpty() ? m_sourceUrl : m_saveUrl;
        m_title = url.isLocalFile() ? QFileInfo(url.toLocalFile()).fileName() : QStringLiteral("Untitled");
    }

    connect(m_document.get(), &AnnotationDocument::modifiedChanged, this, &DocumentSession::dirtyChanged);
    m_transformEdited = m_document->transformActive();
    const auto advanceRevision = [this] {
        ++m_revision;
        Q_EMIT revisionChanged();
    };
    connect(m_document.get(), &AnnotationDocument::repaintNeeded, this, [this, advanceRevision] {
        if (m_document->transformActive()) {
            m_transformEdited = true;
        }
        advanceRevision();
    });
    // A close decision covers the preview too. Entering a transform need not repaint, and
    // consecutive geometry changes can share a repaint or fall entirely outside the canvas.
    connect(m_document.get(), &AnnotationDocument::transformActiveChanged, this, [this, advanceRevision] {
        m_transformEdited = false;
        advanceRevision();
    });
    connect(m_document.get(), &AnnotationDocument::selectionGeometryChanged, this, [this, advanceRevision] {
        if (m_document->transformActive()) {
            m_transformEdited = true;
            advanceRevision();
        }
    });
}

bool DocumentSession::commitTransformForSave()
{
    if (!m_document->transformActive()) {
        return true;
    }
    // Kollage returns false both for an untouched transform and for a rejected edit (e.g.
    // canvas growth failed). Never write the old pixels or close the tab in the latter case.
    const bool needsCommit = m_transformEdited || m_document->placementActive();
    return m_document->commitSelectionTransform() || !needsCommit;
}

quint64 DocumentSession::sessionId() const
{
    return m_sessionId;
}

QUrl DocumentSession::ownedUrl() const
{
    return m_saveUrl.isEmpty() ? m_sourceUrl : m_saveUrl;
}

DocumentSession::DocumentOrigin DocumentSession::origin() const
{
    return m_origin;
}

AnnotationDocument *DocumentSession::document() const
{
    return m_document.get();
}

QUrl DocumentSession::sourceUrl() const
{
    return m_sourceUrl;
}

QUrl DocumentSession::saveUrl() const
{
    return m_saveUrl;
}

QUrl DocumentSession::suggestedSaveUrl() const
{
    return m_suggestedSaveUrl;
}

void DocumentSession::setRequestedOutput(const QUrl &url)
{
    m_requestedOutput = url;
    setSuggestedSaveUrl(url);
}

QUrl DocumentSession::saveDestination() const
{
    return m_saveUrl.isEmpty() ? m_requestedOutput : m_saveUrl;
}

QUrl DocumentSession::saveDialogUrl() const
{
    return m_saveUrl.isEmpty() ? m_suggestedSaveUrl : m_saveUrl;
}

QString DocumentSession::historyId() const
{
    return m_historyId;
}

QString DocumentSession::title() const
{
    return m_title;
}

QDateTime DocumentSession::timestamp() const
{
    return m_timestamp;
}

quint64 DocumentSession::revision() const
{
    return m_revision;
}

bool DocumentSession::dirty() const
{
    return m_baseDirty || m_document->isModified();
}

qreal DocumentSession::zoom() const
{
    return m_zoom;
}

QPointF DocumentSession::viewportPosition() const
{
    return m_viewportPosition;
}

void DocumentSession::setSaveUrl(const QUrl &url)
{
    if (m_saveUrl == url) {
        return;
    }
    m_saveUrl = url;
    m_requestedOutput.clear();
    Q_EMIT saveUrlChanged();
    const QString fileName = url.fileName();
    if (!fileName.isEmpty()) {
        setTitle(fileName);
    }
}

void DocumentSession::setSuggestedSaveUrl(const QUrl &url)
{
    if (m_suggestedSaveUrl == url) {
        return;
    }
    m_suggestedSaveUrl = url;
    Q_EMIT suggestedSaveUrlChanged();
}

void DocumentSession::setHistoryId(const QString &id)
{
    if (m_historyId == id) {
        return;
    }
    m_historyId = id;
    Q_EMIT historyIdChanged();
}

void DocumentSession::setTitle(const QString &title)
{
    if (m_title == title) {
        return;
    }
    m_title = title;
    Q_EMIT titleChanged();
}

void DocumentSession::setZoom(qreal zoom)
{
    if (qFuzzyCompare(m_zoom, zoom)) {
        return;
    }
    m_zoom = zoom;
    Q_EMIT zoomChanged();
}

void DocumentSession::setViewportPosition(const QPointF &position)
{
    if (m_viewportPosition == position) {
        return;
    }
    m_viewportPosition = position;
    Q_EMIT viewportPositionChanged();
}

void DocumentSession::markClean(quint64 revision)
{
    if (revision != m_revision) {
        return;
    }
    const bool documentWasModified = m_document->isModified();
    const bool wasDirty = dirty();
    m_baseDirty = false;
    m_document->setModified(false);
    if (wasDirty && !dirty() && !documentWasModified) {
        Q_EMIT dirtyChanged();
    }
}

void DocumentSession::setCaptureMetadata(const CaptureMetadata &metadata)
{
    m_captureMetadata = metadata;
}

QImage DocumentSession::renderImage() const
{
    return CaptureMetadata::render(*m_document, m_captureMetadata);
}

DocumentSessionModel::DocumentSessionModel(QObject *parent)
    : QAbstractListModel(parent)
{
}

int DocumentSessionModel::rowCount(const QModelIndex &parent) const
{
    return parent.isValid() ? 0 : m_sessions.size();
}

QVariant DocumentSessionModel::data(const QModelIndex &index, int role) const
{
    auto session = at(index.row());
    if (!session || index.parent().isValid()) {
        return {};
    }
    switch (role) {
    case SessionRole:
        return QVariant::fromValue(session);
    case TitleRole:
        return session->title();
    case DirtyRole:
        return session->dirty();
    case OriginRole:
        return QVariant::fromValue(session->origin());
    case SourceUrlRole:
        return session->sourceUrl();
    case SaveUrlRole:
        return session->saveUrl();
    case TimestampRole:
        return session->timestamp();
    default:
        return {};
    }
}

QHash<int, QByteArray> DocumentSessionModel::roleNames() const
{
    return {
        {SessionRole, "session"},
        {TitleRole, "title"},
        {DirtyRole, "dirty"},
        {OriginRole, "origin"},
        {SourceUrlRole, "sourceUrl"},
        {SaveUrlRole, "saveUrl"},
        {TimestampRole, "timestamp"},
    };
}

DocumentSession *DocumentSessionModel::at(int index) const
{
    return index >= 0 && index < m_sessions.size() ? m_sessions.at(index) : nullptr;
}

DocumentSession *DocumentSessionModel::sessionById(quint64 id) const
{
    for (auto session : m_sessions) {
        if (session->sessionId() == id) {
            return session;
        }
    }
    qWarning() << "Ignoring operation for closed document" << id;
    return nullptr;
}

int DocumentSessionModel::indexOf(const DocumentSession *session) const
{
    return m_sessions.indexOf(const_cast<DocumentSession *>(session));
}

DocumentSession *DocumentSessionModel::findBySourceUrl(const QUrl &url) const
{
    for (auto session : m_sessions) {
        if (!url.isEmpty() && session->sourceUrl() == url) {
            return session;
        }
    }
    return nullptr;
}

DocumentSession *DocumentSessionModel::findByOwnedUrl(const QUrl &url, const DocumentSession *except) const
{
    for (auto session : m_sessions) {
        if (session != except && !url.isEmpty() && session->ownedUrl() == url) {
            return session;
        }
    }
    return nullptr;
}

QUrl DocumentSessionModel::suggestedDirectoryForNewSession(const DocumentSession *activeSession, const QUrl &globalDefaultDirectory)
{
    if (!activeSession || activeSession->saveUrl().isEmpty()) {
        return globalDefaultDirectory.adjusted(QUrl::StripTrailingSlash);
    }
    return activeSession->saveUrl().adjusted(QUrl::RemoveFilename | QUrl::StripTrailingSlash);
}

DocumentSession *DocumentSessionModel::append(DocumentSession *session)
{
    Q_ASSERT(session);
    const int row = m_sessions.size();
    beginInsertRows({}, row, row);
    session->setParent(this);
    m_sessions.append(session);
    endInsertRows();

    const auto update = [this, session] {
        const int row = indexOf(session);
        if (row >= 0) {
            Q_EMIT dataChanged(index(row), index(row));
        }
    };
    connect(session, &DocumentSession::titleChanged, this, update);
    connect(session, &DocumentSession::dirtyChanged, this, update);
    connect(session, &DocumentSession::saveUrlChanged, this, update);
    return session;
}

bool DocumentSessionModel::remove(DocumentSession *session)
{
    const int row = indexOf(session);
    if (row < 0) {
        return false;
    }
    beginRemoveRows({}, row, row);
    m_sessions.removeAt(row);
    endRemoveRows();
    session->deleteLater();
    return true;
}
