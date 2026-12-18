/*
 *  SPDX-FileCopyrightText: 2025 Jhair Paris <dev@jhairparis.com>
 *
 *  SPDX-License-Identifier: LGPL-2.0-or-later
 */

#pragma once

#include <QImage>
#include <QMap>
#include <QObject>
#include <QString>
#include <QStringList>
#include <QThread>
#include <QTimer>

#include <atomic>
#include <memory>

struct OcrEngine;

/**
 * This class uses Tesseract OCR engine to extract text from images.
 * It recognizes text asynchronously on a dedicated worker thread.
 */
class OcrManager : public QObject
{
    Q_OBJECT

public:
    static constexpr int MAX_OCR_LANGUAGES = 4;
    static constexpr int MIN_OCR_LANGUAGES = 1;
    enum class OcrStatus {
        Ready = 0,
        Processing = 1,
        Error = 2
    };
    Q_ENUM(OcrStatus)

    explicit OcrManager(QObject *parent = nullptr);
    ~OcrManager() override;

    static OcrManager *instance();

    /**
     * @brief Check if OCR engine is available and properly initialized
     * @return true if OCR is available, false otherwise
     */
    bool isAvailable() const;

    /**
     * @brief Get the current OCR processing status
     * @return Current status of the OCR engine
     */
    OcrStatus status() const;

    /**
     * @brief Get a map of available languages with human-readable names
     * @return QMap where key is language code and value is display name
     */
    QMap<QString, QString> availableLanguagesWithNames() const;

    /**
     * @brief Set multiple languages for OCR processing
     * @param languageCodes List of language codes to use (e.g., ["eng", "spa", "fra"])
     * @return true if the complete language selection was applied and saved
     */
    bool setLanguagesByCode(const QStringList &languageCodes);

    /**
     * @brief Get the current language code
     * @return Current language code (e.g., "eng", "spa")
     */
    QString currentLanguageCode() const;
    void setConfigSyncSuspended(bool suspended);
    bool isConfigSyncSuspended() const;

public Q_SLOTS:
    /**
     * @brief Extract text from an image asynchronously
     * @param image The image to process
     *
     * This method processes the image in a background thread and emits
     * textRecognized() signal when complete.
     */
    void recognizeText(const QImage &image);

    /**
     * @brief Extract text from an image using a temporary language selection
     * @param image The image to process
     * @param languageCode The one-off language code to use (e.g. "eng")
     *
     * The provided language is applied only for this recognition request and
     * does not persist the user's saved configuration.
     */
    void recognizeTextWithLanguage(const QImage &image, const QString &languageCode);

Q_SIGNALS:
    /**
     * @brief Emitted when text recognition is complete
     * @param text The recognized text
     * @param languageCodes List of language codes used for recognition (e.g., ["eng", "spa"])
     * @param success true if recognition was successful
     */
    void textRecognized(const QString &text, const QStringList &languageCodes, bool success);

    /**
     * @brief Emitted when OCR status changes
     * @param status New status
     */
    void statusChanged(OcrStatus status);

private:
    void finishRecognition(quint64 epoch, const QString &text, bool success);
    void startTimeout(quint64 epoch);

    void recognize(const QImage &image, const QString &languageCode);
    void initializeTesseract();
    void setStatus(OcrStatus status);
    bool applyConfiguredLanguages(const QStringList &languageCodes, bool save);
    std::shared_ptr<OcrEngine> engineForLanguages(const QStringList &languageCodes) const;
    void setupAvailableLanguages(OcrEngine &engine);
    QString tesseractLangName(const QString &tesseractCode) const;

    static OcrManager *s_instance;

    std::shared_ptr<OcrEngine> m_engine;
    QObject *m_worker;
    QThread m_workerThread;
    QTimer *m_timeoutTimer;

    OcrStatus m_status = OcrStatus::Error;
    quint64 m_epoch = 0;
    quint64 m_pendingEpoch = 0;
    // The request the worker may still spend time on; the worker's Tesseract monitor reads it.
    std::atomic<quint64> m_liveEpoch = 0;
    QStringList m_pendingLanguages;
    QStringList m_availableLanguages;
    QMap<QString, QString> m_languageNames;
    bool m_configSyncSuspended = false;
    bool m_usingRecoveryEngine = false;
};
