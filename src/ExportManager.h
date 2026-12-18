/* This file is part of Spectacle, the KDE screenshot utility
 * SPDX-FileCopyrightText: 2015 Boudhayan Gupta <bgupta@kde.org>
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#pragma once

#include "settings.h"
#include <KLocalizedString>
#include <QByteArrayView>
#include <QDateTime>
class QLockFile;
class QIODevice;
#include <QMap>
#include <QObject>
class QPrinter;
#include <QPointer>
#include <QUrl>
#include <functional>
#include <system_error>
class DocumentSession;

class QTemporaryDir;
class QTemporaryFile;

class ExportManager : public QObject
{
    Q_OBJECT

    // singleton-ize the class

public:
    static ExportManager *instance();

private:
    explicit ExportManager(QObject *parent = nullptr);
    ~ExportManager() override;

    ExportManager(ExportManager const &) = delete;
    void operator=(ExportManager const &) = delete;

    // now the usual stuff

public:
    enum Action {
        NoActions = 0b00000,
        Save = 0b00001,
        SaveAs = 0b00010,
        CopyImage = 0b00100,
        CopyPath = 0b01000,
        UserAction = 0b10000,
        AnySave = Save | SaveAs,
        AnyAction = AnySave | CopyImage | CopyPath,
    };
    Q_DECLARE_FLAGS(Actions, Action)
    Q_FLAG(Action)

    struct ExportTarget {
        QImage image;
        QDateTime timestamp;
        QPointer<QObject> sessionObject;
        quint64 revision = 0;
        std::function<bool(const QUrl &)> destinationAllowed;
        QUrl saveUrl;
        QUrl suggestedSaveUrl;
        bool dirty = false;
    };

    static QString defaultSaveLocation();
    static QString defaultVideoSaveLocation();
    bool isFileExists(const QUrl &url) const;
    void setImage(const QImage &image);
    QImage image() const;
    void updateTimestamp();
    void setTimestamp(const QDateTime &timestamp);
    QDateTime timestamp() const;

    /// Apply capture scaling and strip private image text before sharing pixels.
    static QImage exportedImage(const QImage &image);

    /// Publish a flushed, auto-removing sibling without replacing an existing destination.
    /// On collision the staged file remains available for another attempt.
    static std::error_code publishNewFile(QTemporaryFile &staged, const QString &destination);

    /**
     * Returns a formatted filename using a template string.
     */
    static QString
    formattedFilename(const QString &nameTemplate, const QDateTime &dateTime = {}, const QString &windowTitle = {}, const QUrl &saveLocation = {});
    static QUrl suggestedImageSaveUrl(const QDateTime &dateTime, const QString &windowTitle, const QUrl &directory);

    /**
     * The URL to use for an automatically named and saved file.
     */
    QUrl getAutosaveFilename(const ExportTarget &target) const;

    /**
     * The URL to record a video with before it is exported.
     */
    QUrl tempVideoUrl(const QString &filename);

    const QTemporaryDir *temporaryDir();

    /**
     * Save a temporary screenshot file and return its URL.
     */
    QUrl tempSave();
    QUrl tempSave(const ExportTarget &target);

    struct Placeholder {
        enum Flag {
            Other = 0,
            Date = 1,
            Time = 1 << 1,
            Extra = 1 << 28, //< Placeholders that are extras are hidden by default.
            Hidden = 1 << 29, //< Placeholders that won't be shown
            IsQDateTime = 1 << 30, //< Can be put directly into QDateTime::toString.
        };
        using Flags = QFlags<Flag>;

        const Flags flags;
        const QString token;
        const QStringView base;
        // Placeholders with empty descriptions will not be visible in the config UI
        const KLocalizedString description;

        Placeholder(const Flags &flags, const QString &key, const KLocalizedString &description)
            : flags(flags)
            , token(u"<" % key % u">")
            , base(token.cbegin() + 1, key.size())
            , description(description)
        {
        }

        Placeholder(const Flags &flags, const QString &key)
            : flags(flags | Hidden)
            , token(u"<" % key % u">")
            , base(token.cbegin() + 1, key.size())
        {
        }
    };

    static const QList<Placeholder> filenamePlaceholders;

    /**
     * Export an image with the given actions using the given URL or an automatically generated URL.
     */
    void exportImage(ExportManager::Actions actions, QUrl url = {});
    void exportImage(const ExportTarget &target, ExportManager::Actions actions, QUrl url = {});

    /**
     * Export an video with the given actions using the given URL or an automatically generated URL.
     */
    void exportVideo(ExportManager::Actions actions, const QUrl &inputUrl, QUrl outputUrl = {});

    /**
     * Scan the current image for a QR code.
     */
    void scanQRCode();
    void scanQRCode(const ExportTarget &target);

    /**
     * Print the current image with the given printer.
     */
    void doPrint(QPrinter *printer);
    void doPrint(const ExportTarget &target, QPrinter *printer);

Q_SIGNALS:
    void imageChanged();

    void errorMessage(const QString &str);
    void imageExported(const ExportManager::Actions &actions, const QUrl &url = {});
    void imageTargetExported(const ExportManager::Actions &actions, const QUrl &url, QObject *sessionObject, quint64 revision);
    void videoExported(const ExportManager::Actions &actions, const QUrl &url = {});
    void imageTargetExportFailed(QObject *sessionObject, quint64 revision);
    void qrCodeScanned(const QVariant &content);

private:
    static QString truncatedFilename(const QString &filename);
    using FileNameAlreadyUsedCheck = bool (ExportManager::*)(const QUrl &) const;
    QString autoIncrementFilename(const QString &baseName, const QString &extension, FileNameAlreadyUsedCheck isFileNameUsed) const;
    QString imageFileSuffix(const QUrl &url) const;
    bool writeImage(QIODevice *device, const QByteArray &suffix, QByteArrayView encodedImage = {});
    bool save(QUrl &url, QByteArrayView encodedImage, const ExportTarget *automaticTarget);
    bool localSave(QUrl &url, const QString &suffix, QByteArrayView encodedImage, const ExportTarget *automaticTarget);
    bool remoteSave(const QUrl &url, const QString &suffix, QByteArrayView encodedImage);
    bool isTempFileAlreadyUsed(const QUrl &url) const;

    QImage m_saveImage;
    QDateTime m_timestamp;
    QUrl m_tempFile;
    std::unique_ptr<QLockFile> m_tempDirLock;
    std::unique_ptr<QTemporaryDir> m_tempDir;
    QList<QUrl> m_usedTempFileNames;
};

Q_DECLARE_OPERATORS_FOR_FLAGS(ExportManager::Actions)
Q_DECLARE_OPERATORS_FOR_FLAGS(ExportManager::Placeholder::Flags)
