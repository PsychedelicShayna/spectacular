/* This file is part of Spectacle, the KDE screenshot utility
 * SPDX-FileCopyrightText: 2019 Boudhayan Gupta <bgupta@kde.org>
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#pragma once

#include <QColor>
#include <QEventLoopLocker>
#include <QObject>
#include <QPointer>
#include <QQmlEngine>
#include <QQuickItem>
#include <QTimer>
#include <QVariantAnimation>

class QMessageBox;

#include "CaptureModeModel.h"
#include "CommandLineOptions.h"
#include "DocumentSession.h"
#include "ExportManager.h"
#include "Gui/CaptureWindow.h"
#include "Gui/ViewerWindow.h"
#include "HistoryStore.h"
#include "OcrManager.h"
#include "Platforms/PlatformLoader.h"
#include "RecordingModeModel.h"
#include "VideoFormatModel.h"
#include "settings.h"

#include <Kollage/AnnotationDocument>

#include <array>
#include <memory>
#include <optional>

class SpectacleCore : public QObject
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON

    Q_PROPERTY(ImagePlatform *imagePlatform READ imagePlatform CONSTANT FINAL)
    Q_PROPERTY(VideoPlatform *videoPlatform READ videoPlatform CONSTANT FINAL)
    Q_PROPERTY(QUrl screenCaptureUrl READ screenCaptureUrl NOTIFY screenCaptureUrlChanged FINAL)
    Q_PROPERTY(int captureTimeRemaining READ captureTimeRemaining NOTIFY captureTimeRemainingChanged FINAL)
    Q_PROPERTY(qreal captureProgress READ captureProgress NOTIFY captureProgressChanged FINAL)
    Q_PROPERTY(QString recordedTime READ recordedTime NOTIFY recordedTimeChanged)
    Q_PROPERTY(bool videoMode READ videoMode WRITE setVideoMode NOTIFY videoModeChanged)
    Q_PROPERTY(QUrl currentVideo READ currentVideo NOTIFY currentVideoChanged)
    Q_PROPERTY(DocumentSessionModel *documents READ documents CONSTANT FINAL)
    Q_PROPERTY(DocumentSession *currentSession READ currentSession NOTIFY currentSessionChanged FINAL)
    Q_PROPERTY(int currentSessionIndex READ currentSessionIndex WRITE setCurrentSessionIndex NOTIFY currentSessionChanged FINAL)
    Q_PROPERTY(AnnotationDocument *annotationDocument READ annotationDocument NOTIFY currentSessionChanged FINAL)
    /// Bound by the viewer's properties panel while its delayed commit is outstanding.
    Q_PROPERTY(bool viewerEditPending MEMBER m_viewerEditPending FINAL)
    Q_PROPERTY(HistoryModel *history READ history CONSTANT FINAL)
    Q_PROPERTY(bool historyVisible READ historyVisible WRITE setHistoryVisible NOTIFY historyVisibleChanged FINAL)
    // The image viewer mode previews: a history file after its thumbnail was clicked, else the active tab.
    Q_PROPERTY(QUrl viewerSubjectUrl READ viewerSubjectUrl NOTIFY viewerSubjectChanged FINAL)
    Q_PROPERTY(bool viewerSubjectIsHistory READ viewerSubjectIsHistory NOTIFY viewerSubjectChanged FINAL)
    Q_PROPERTY(bool viewerSubjectAvailable READ viewerSubjectAvailable NOTIFY viewerSubjectChanged FINAL)
    Q_PROPERTY(QUrl historyPreviewSource READ historyPreviewSource NOTIFY viewerSubjectChanged FINAL)
    Q_PROPERTY(bool historyPreviewLoading MEMBER m_historyPreviewLoading NOTIFY viewerSubjectChanged FINAL)
    Q_PROPERTY(bool ocrAvailable READ ocrAvailable NOTIFY ocrStatusChanged FINAL)
    Q_PROPERTY(OcrManager::OcrStatus ocrStatus READ ocrStatus NOTIFY ocrStatusChanged FINAL)

public:
    enum class StartMode {
        Gui = 0,
        DBus = 1,
        Background = 2,
    };

    ~SpectacleCore() noexcept override;

    static SpectacleCore *instance();

    ImagePlatform *imagePlatform() const;
    VideoPlatform *videoPlatform() const;

    AnnotationDocument *annotationDocument() const;
    DocumentSessionModel *documents() const;
    DocumentSession *currentSession() const;
    int currentSessionIndex() const;
    void setCurrentSessionIndex(int index);
    HistoryModel *history() const;
    bool historyVisible() const;
    void setHistoryVisible(bool visible);
    QUrl viewerSubjectUrl() const;
    bool viewerSubjectIsHistory() const;
    bool viewerSubjectAvailable() const;
    QUrl historyPreviewSource() const;
    Q_INVOKABLE void previewHistory(int row);
    Q_INVOKABLE void previewActiveTab();
    Q_INVOKABLE void stepViewerSubject(int delta);
    /// Copies the viewer subject's saved capture, moves its file to the trash and closes its tabs.
    /// A subject with unsaved changes, or one that is not a saved capture, is refused inline.
    Q_INVOKABLE void copyAndEject();
    /// What Copy, Save, Export, Hooks and OCR act on: the viewer subject in viewer mode, else the active tab.
    /// Explicit saves accept the subject's live transform before taking the snapshot.
    ExportManager::ExportTarget exportTarget(ExportManager::Actions actions = {});
    /// Whether there is anything for those actions to act on, without rendering it.
    Q_INVOKABLE bool hasExportSubject() const;
    /**
     * Accepts the overlay selection and returns the tab it opened, so an export chosen in the
     * overlay acts on that capture. Nothing when there was no selection or no tab was opened.
     */
    std::optional<ExportManager::ExportTarget> acceptOverlayForExport(ExportManager::Actions actions = {});

    QUrl screenCaptureUrl() const;
    void setScreenCaptureUrl(const QUrl &url);
    // Used when setting the URL from CLI
    void setScreenCaptureUrl(const QString &filePath);

    int captureTimeRemaining() const;
    /// Closes one tab, asking first if it has unsaved changes.
    Q_INVOKABLE void requestCloseSession(quint64 sessionId);
    /// Closes the window and every tab, asking once if any has unsaved changes.
    Q_INVOKABLE void requestQuit();
    /// True once every tab was saved or discarded for a quit, so the window may close.
    bool quitApproved() const;
    qreal captureProgress() const;

    QString recordedTime() const;

    bool videoMode() const;
    void setVideoMode(bool enabled);

    QUrl currentVideo() const;

    bool ocrAvailable() const;
    OcrManager::OcrStatus ocrStatus() const;
    Q_INVOKABLE QVariantMap ocrAvailableLanguages() const;
    Q_INVOKABLE bool startOcrExtraction(const QString &languageCode = QString());
    Q_INVOKABLE bool openImage(const QUrl &url);
    Q_INVOKABLE bool createBlankCanvas(int width, int height, const QColor &background);
    Q_INVOKABLE bool pasteImage(AnnotationDocument *document, const QPointF &center);
    Q_INVOKABLE bool insertImage(AnnotationDocument *document, const QUrl &url, const QPointF &center);
    // The capture overlay's answers to the D34 question for an image larger than the capture:
    // Yes accepts the capture as Enter does and places the image full size in the new tab,
    // No scales it to fit the capture. Both refuse a document or layer that is not the
    // question's own.
    Q_INVOKABLE bool acceptCaptureAndPlace(AnnotationDocument *document, quint64 layerId);
    Q_INVOKABLE bool scaleToCapture(AnnotationDocument *document, quint64 layerId);
    Q_INVOKABLE bool pasteEmbedded(AnnotationDocument *document, const QPointF &center, const QSizeF &visibleViewport);
    Q_INVOKABLE bool embedImageFile(AnnotationDocument *document, const QUrl &url, const QPointF &center, const QSizeF &visibleViewport);
    Q_INVOKABLE bool openSelectedHistory();

    void initGuiNoScreenshot();

    Q_INVOKABLE void startRecording(VideoPlatform::RecordingMode mode, bool withPointer = Settings::videoIncludePointer());
    Q_INVOKABLE void finishRecording();

    Q_INVOKABLE QString timeFromMilliseconds(qint64 milliseconds) const;

    ExportManager::Actions autoExportActions() const;

    void activateAction(const QString &actionName, const QVariant &parameter);
    /// Brings an overlay holding drawings back to the front instead of letting a request from
    /// outside it replace them. True when the request must be refused.
    bool protectAnnotatedOverlay();

    static SpectacleCore *create(QQmlEngine *engine, QJSEngine *)
    {
        auto inst = instance();
        Q_ASSERT(inst);
        Q_ASSERT(inst->thread() == engine->thread());

        if (s_qmlEngine) {
            Q_ASSERT(engine == s_qmlEngine);
        } else {
            s_qmlEngine = engine;
        }

        QJSEngine::setObjectOwnership(inst, QJSEngine::CppOwnership);
        return inst;
    }

public Q_SLOTS:
    void activate(const QStringList &arguments, const QString &workingDirectory);
    void takeNewScreenshot(int captureMode = Settings::captureMode(),
                           int timeout = Settings::captureOnClick() ? -1 : Settings::captureDelay() * 1000,
                           bool includePointer = Settings::includePointer(),
                           bool includeDecorations = Settings::includeDecorations(),
                           bool includeShadow = Settings::includeShadow());
    void cancelScreenshot();
    void showErrorMessage(const QString &message);

Q_SIGNALS:
    void currentSessionChanged();
    void imageFitRequested(AnnotationDocument *document, quint64 layerId);
    /// The capture overlay showing `document` could not accept it; the overlay shows `reason`.
    void captureRefused(AnnotationDocument *document, const QString &reason);
    /// Panels commit edits they are still debouncing, before a document is saved or closed.
    void pendingEditsFlushRequested();
    void historyVisibleChanged();
    void viewerSubjectChanged();
    void screenCaptureUrlChanged();
    void captureTimeRemainingChanged();
    void captureProgressChanged();

    void allDone();
    void dbusScreenshotFailed(const QString &message);
    void dbusRecordingFailed(const QString &message);
    void videoModeChanged(bool videoMode);
    void currentVideoChanged(const QUrl &currentVideo);
    void recordedTimeChanged();
    void ocrStatusChanged();

private:
    explicit SpectacleCore(QObject *parent = nullptr);

    enum class ScreenCapture {
        Screenshot,
        Recording,
    };

    void takeNewScreenshot(ImagePlatform::GrabMode grabMode, int timeout, bool includePointer, bool includeDecorations, bool includeShadow);
    static QUrl canonicalLocalUrl(const QUrl &url);
    static QImage loadLocalImage(const QUrl &url, QString *error);
    static QUrl canonicalSaveUrl(const QUrl &url);
    bool saveDestinationAllowed(const QUrl &url, const DocumentSession *session);
    // The rectangle an accepted capture of the pending document would keep, in its canvas units.
    QRectF pendingCaptureRect() const;
    quint64 placeImage(AnnotationDocument *document, const QImage &image, const QRectF &targetRect);
    bool insertImage(AnnotationDocument *document, const QImage &image, const QPointF &center);
    bool embedImage(AnnotationDocument *document, const QImage &image, const QPointF &center, const QSizeF &visibleViewport);
    DocumentSession *appendSession(DocumentSession::DocumentOrigin origin,
                                   std::unique_ptr<AnnotationDocument> document,
                                   const QUrl &sourceUrl = {},
                                   const QUrl &saveUrl = {},
                                   const QString &historyId = {},
                                   const QString &title = {},
                                   const QDateTime &timestamp = QDateTime::currentDateTime(),
                                   const CaptureMetadata &metadata = {});
    void setCurrentSession(DocumentSession *session);
    void updateWindowTitle();
    void acceptCapture(std::unique_ptr<AnnotationDocument> document,
                       const CaptureMetadata &metadata,
                       ExportManager::Actions actions,
                       const QImage &placementImage = {},
                       bool textExtraction = false);
    DocumentSession *openHistoryRecord(const QString &id);
    const HistoryRecord *viewerHistoryRecord() const;
    void updateHistoryPreview();
    ExportManager::ExportTarget historyTarget(const HistoryRecord &record);
    ExportManager::ExportTarget sessionTarget(DocumentSession *session, bool forClose = false);
    void copyAndEjectHistory(const QString &id);
    void updateSessionHistoryAfterSave(DocumentSession *session, const QUrl &url);
    void removeSession(DocumentSession *session);
    void beginClose(const QList<quint64> &sessionIds, bool quit);
    void saveNextForClose();
    void abandonClose(const QString &reason = {});
    void finishClose();
    /// Ends a command-line or D-Bus request; open tabs keep the process running.
    void requestAllDone();
    /// Quits after Copy or Save when that is configured, unless other tabs hold unsaved work.
    void quitAfterExport(quint64 exportedSession, quint64 exportedRevision);
    /// Preserve the viewer's visibility across a chain of superseding capture requests.
    void beginCaptureRequest();
    /// Stops a pending delayed grab and closes an overlay that was never accepted.
    void retireCapture();
    /// After the overlay closes, gives X focus back to the editor the user was in, if nothing took it.
    void returnFocusToViewer();
    void hideViewerForCapture();
    void leaveVideoMode();
    void showViewerIfGuiMode(bool minimized = false, std::optional<QPointF> anchor = std::nullopt);
    void doNotify(ScreenCapture type, const ExportManager::Actions &actions, const QUrl &saveUrl);
    ImagePlatform::GrabMode toGrabMode(CaptureModeModel::CaptureMode captureMode, bool transientOnly) const;
    CaptureModeModel::CaptureMode toCaptureMode(ImagePlatform::GrabMode grabMode) const;
    bool isGuiNull() const;
    QQmlEngine *getQmlEngine();
    void initCaptureWindows(CaptureWindow::Mode mode);
    void initViewerWindow(ViewerWindow::Mode mode);
    void deleteCaptureWindows();
    void deleteWindows();
    void unityLauncherUpdate(const QVariantMap &properties) const;
    void setCurrentVideo(const QUrl &currentVideo);
    QUrl videoOutputUrl() const;
    bool performOcrExtraction(const QString &languageCode, const ExportManager::ExportTarget &target);

    static SpectacleCore *s_self;
    // A close or quit the user is being asked about or that is saving: the tabs it closes, and
    // for each unsaved one the revision the user was shown.
    struct CloseRequest {
        QList<quint64> sessionIds;
        QHash<quint64, quint64> unsavedRevisions;
        bool quit = false;
        bool discard = false;
    };
    std::optional<CloseRequest> m_closeRequest;
    QPointer<QMessageBox> m_closePrompt;
    bool m_quitApproved = false;
    bool m_viewerEditPending = false;
    // The tab and revision the last image export wrote, for "quit after save or copy".
    std::pair<quint64, quint64> m_lastExported;
    std::array<QMetaObject::Connection, 2> m_titleConnections;
    std::unique_ptr<DocumentSessionModel> m_documents;
    std::unique_ptr<HistoryStore> m_historyStore;
    QPointer<DocumentSession> m_currentSession;
    std::unique_ptr<AnnotationDocument> m_pendingDocument;
    // An image waiting for the D34 answer, and the one the overlay's Yes carries into the
    // accepted tab. Each names its document, so a replaced or destroyed capture drops it.
    struct PendingPlacement {
        QPointer<AnnotationDocument> document;
        quint64 layerId = 0;
        QImage image;
    };
    PendingPlacement m_fitPlacement;
    PendingPlacement m_placeAfterAccept;
    StartMode m_startMode = StartMode::Gui;
    bool m_returnToViewer = false;
    // A grab was requested from the platform and has not reported back yet.
    bool m_grabInFlight = false;
    // A recording was requested and has neither started nor failed yet.
    bool m_recordingStarting = false;
    // Bumped by every new or cancelled capture, so a countdown that already fired is ignored.
    quint64 m_captureGeneration = 0;
    QTimer m_grabTimer;
    // The tab an OCR run reads, 0 for a history file, while it runs.
    std::optional<std::pair<quint64, quint64>> m_ocrSubject;
    // The tab the overlay acceptance being run by acceptOverlayForExport() opened.
    quint64 m_acceptedSessionId = 0;
    // The language of a text extraction waiting for the overlay's acceptance.
    std::optional<QString> m_pendingOcr;
    bool m_historyVisible = false;
    // Set only while a capture is exported straight from the overlay without opening a tab.
    struct OverlayExport {
        bool failed = false;
        QString error;
        QString indexError;
    };
    OverlayExport *m_overlayExport = nullptr;
    // Keeps a windowless process with open tabs running after an overlay Copy or Save.
    std::unique_ptr<QEventLoopLocker> m_worksetLocker;
    // Whether the editor had keyboard focus when the capture started, so closing the overlay can
    // hand it back without taking focus from another application.
    bool m_viewerHadFocus = false;
    // The overlay that last had keyboard focus, which a refused request gives it back to.
    QPointer<CaptureWindow> m_lastFocusedCapture;
    // Windows the countdown minimized, hidden fully just before the grab.
    QList<QPointer<SpectacleWindow>> m_minimizedForCountdown;
    QString m_previewHistoryId;
    QImage m_historyPreview;
    QUrl m_historyPreviewUrl;
    int m_historyFileRevision = -1;
    quint64 m_historyPreviewRevision = 0;
    bool m_historyPreviewLoading = false;
    CaptureMetadata m_pendingMetadata;
    bool m_quitAfterOcr = false;
    QUrl m_screenCaptureUrl;
    std::unique_ptr<ImagePlatform> m_imagePlatform;
    std::unique_ptr<VideoPlatform> m_videoPlatform;
    std::unique_ptr<QQmlEngine> m_engine;
    std::unique_ptr<QVariantAnimation> m_delayAnimation;
    // Changes whenever the set of capture windows is created or destroyed.
    quint64 m_overlayId = 0;
    // The capture request the current capture windows belong to.
    quint64 m_overlayGeneration = 0;
    std::unique_ptr<QEventLoopLocker> m_eventLoopLocker;

    // Use ViewerWindow::instance() to get the viewer window.
    ViewerWindow::UniquePointer m_viewerWindow = {nullptr, nullptr};

    // Use CaptureWindow::instances() to get the capture windows.
    // Don't assume that this will never have entries that are null.
    // For some reason, removeIf/erase_if/find_if then erase doesn't work with QList/QList,
    // so we have to use std::vector. Something about use of a deleted unique_ptr function.
    std::vector<CaptureWindow::UniquePointer> m_captureWindows;

    std::array<bool, CommandLineOptions::TotalOptions> m_cliOptions = {};

    QUrl m_outputUrl;

    ImagePlatform::GrabMode m_lastGrabMode = ImagePlatform::GrabMode::NoGrabModes;
    bool m_lastIncludePointer = false; // cli default value
    bool m_lastIncludeDecorations = true; // cli default value
    bool m_lastIncludeShadow = true; // cli default value
    VideoPlatform::RecordingMode m_lastRecordingMode = VideoPlatform::NoRecordingModes;
    bool m_videoMode = false;
    QUrl m_currentVideo;

    static inline QQmlEngine *s_qmlEngine = nullptr;
};
