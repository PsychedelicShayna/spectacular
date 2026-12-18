/*
 *  SPDX-FileCopyrightText: 2025 Jhair Paris <dev@jhairparis.com>
 *
 *  SPDX-License-Identifier: LGPL-2.0-or-later
 */

#include "OcrManager.h"
#include "settings.h"
#include "spectacle_debug.h"

#include <QApplication>
#include <QLocale>
#include <QPointer>
#include <QRegularExpression>
#include <QScopedValueRollback>

#include <KLocalizedString>

#include <tesseract/baseapi.h>
#include <tesseract/ocrclass.h>
#include <tesseract/resultiterator.h>

#include <algorithm>
#include <optional>
#include <utility>
#include <vector>

using namespace Qt::StringLiterals;

struct OcrEngine {
    explicit OcrEngine(QStringList codes)
        : languages(std::move(codes))
    {
    }

    const QStringList languages;
    tesseract::TessBaseAPI api;
};

namespace
{
std::optional<QString> processImage(const QImage &image, tesseract::TessBaseAPI &api, const std::atomic<quint64> &liveEpoch, quint64 epoch);
}

OcrManager *OcrManager::s_instance = nullptr;

OcrManager::OcrManager(QObject *parent)
    : QObject(parent)
    , m_worker(new QObject)
    , m_timeoutTimer(new QTimer(this))
{
    m_timeoutTimer->setSingleShot(true);
    m_timeoutTimer->setInterval(30000);

    connect(m_timeoutTimer, &QTimer::timeout, this, [this]() {
        qCWarning(SPECTACLE_LOG) << "OCR recognition timed out";
        // Stop the worker too, or the next request would wait behind this one.
        m_liveEpoch = 0;
        finishRecognition(m_pendingEpoch, {}, false);
    });

    m_worker->moveToThread(&m_workerThread);
    connect(&m_workerThread, &QThread::finished, m_worker, &QObject::deleteLater);
    m_workerThread.start();

    connect(Settings::self(), &Settings::ocrLanguagesChanged, this, [this]() {
        if (!m_configSyncSuspended) {
            applyConfiguredLanguages(Settings::ocrLanguages(), false);
        }
    });

    QTimer::singleShot(0, this, &OcrManager::initializeTesseract);
}

OcrManager::~OcrManager()
{
    m_timeoutTimer->stop();
    m_workerThread.requestInterruption();
    m_workerThread.quit();
    m_workerThread.wait();
}

OcrManager *OcrManager::instance()
{
    if (!s_instance) {
        s_instance = new OcrManager(qApp);
    }
    return s_instance;
}

bool OcrManager::isAvailable() const
{
    return bool(m_engine);
}

OcrManager::OcrStatus OcrManager::status() const
{
    return m_status;
}

QMap<QString, QString> OcrManager::availableLanguagesWithNames() const
{
    QMap<QString, QString> result;
    for (const QString &langCode : m_availableLanguages) {
        result[langCode] = m_languageNames.value(langCode, langCode);
    }
    return result;
}

bool OcrManager::setLanguagesByCode(const QStringList &languageCodes)
{
    return applyConfiguredLanguages(languageCodes, true);
}

QString OcrManager::currentLanguageCode() const
{
    return m_engine ? m_engine->languages.join(u'+') : QString();
}

void OcrManager::setConfigSyncSuspended(bool suspended)
{
    if (m_configSyncSuspended == suspended) {
        return;
    }

    m_configSyncSuspended = suspended;

    if (!m_configSyncSuspended) {
        applyConfiguredLanguages(Settings::ocrLanguages(), false);
    }
}

bool OcrManager::isConfigSyncSuspended() const
{
    return m_configSyncSuspended;
}

void OcrManager::recognizeText(const QImage &image)
{
    recognize(image, {});
}

void OcrManager::recognizeTextWithLanguage(const QImage &image, const QString &languageCode)
{
    recognize(image, languageCode);
}

void OcrManager::recognize(const QImage &image, const QString &languageCode)
{
    if (m_pendingEpoch != 0) {
        qCWarning(SPECTACLE_LOG) << "Cannot start OCR: text extraction already running";
        return;
    }

    if (!isAvailable() || image.isNull()) {
        qCWarning(SPECTACLE_LOG) << "Cannot start OCR: unavailable engine or invalid image";
        Q_EMIT textRecognized({}, {}, false);
        return;
    }

    auto engine = m_engine;
    if (!languageCode.isEmpty()) {
        engine = engineForLanguages({languageCode});
    } else if (m_usingRecoveryEngine) {
        // Retry the saved selection rather than silently recognizing with the recovery language.
        if (applyConfiguredLanguages(Settings::ocrLanguages(), false)) {
            engine = m_engine;
        } else {
            engine.reset();
        }
    }
    if (!engine) {
        Q_EMIT textRecognized({}, {}, false);
        return;
    }

    const auto epoch = ++m_epoch;
    m_pendingEpoch = epoch;
    m_liveEpoch = epoch;
    m_pendingLanguages = engine->languages;

    // Published engines are never reinitialized. The queued job owns its engine,
    // and only this worker thread uses published engines for recognition.
    QMetaObject::invokeMethod(
        m_worker,
        [this, epoch, image, engine = std::move(engine)]() {
            if (m_liveEpoch != epoch) {
                return;
            }
            // The timeout covers this request's own work, not time spent queued behind another.
            QMetaObject::invokeMethod(this, [this, epoch] { startTimeout(epoch); }, Qt::QueuedConnection);
            auto result = processImage(image, engine->api, m_liveEpoch, epoch);
            if (QThread::currentThread()->isInterruptionRequested() || m_liveEpoch != epoch) {
                return;
            }
            QMetaObject::invokeMethod(
                this,
                [this, epoch, result = std::move(result)]() {
                    finishRecognition(epoch, result ? *result : QString(), result.has_value());
                },
                Qt::QueuedConnection);
        },
        Qt::QueuedConnection);
    setStatus(OcrStatus::Processing);
}

void OcrManager::startTimeout(quint64 epoch)
{
    if (epoch != 0 && epoch == m_pendingEpoch) {
        m_timeoutTimer->start();
    }
}

void OcrManager::finishRecognition(quint64 epoch, const QString &text, bool success)
{
    if (epoch == 0 || epoch != m_pendingEpoch) {
        return;
    }

    m_timeoutTimer->stop();
    m_pendingEpoch = 0;
    m_liveEpoch = 0;
    const auto languages = std::exchange(m_pendingLanguages, {});
    m_status = success ? OcrStatus::Ready : OcrStatus::Error;

    // Deliver the result before notifying status observers that they can start
    // another request. A result observer may already have started one directly.
    const QPointer<OcrManager> guard(this);
    Q_EMIT textRecognized(text, success ? languages : QStringList(), success);
    if (guard && m_epoch == epoch) {
        Q_EMIT statusChanged(m_status);
    }
}

bool OcrManager::applyConfiguredLanguages(const QStringList &languageCodes, bool save)
{
    auto engine = engineForLanguages(languageCodes);
    if (!engine) {
        return false;
    }

    if (save) {
        const auto previous = Settings::ocrLanguages();
        const QScopedValueRollback suspended(m_configSyncSuspended, true);
        Settings::setOcrLanguages(engine->languages);
        if (!Settings::self()->save()) {
            Settings::setOcrLanguages(previous);
            qCWarning(SPECTACLE_LOG) << "Failed to save OCR languages:" << engine->languages;
            return false;
        }
    }

    const bool wasAvailable = isAvailable();
    if (!wasAvailable) {
        setupAvailableLanguages(*engine);
    }
    m_engine = std::move(engine);
    m_usingRecoveryEngine = false;
    if (!wasAvailable) {
        setStatus(OcrStatus::Ready);
    }
    return true;
}

void OcrManager::initializeTesseract()
{
    if (isAvailable()) {
        return;
    }

    const auto savedLanguages = Settings::ocrLanguages();
    if (applyConfiguredLanguages(savedLanguages, false)) {
        return;
    }

    // Keep settings and explicit-language recognition usable without pretending
    // that the saved selection loaded or overwriting it in the configuration.
    const QStringList recoveryLanguages{u"eng"_s};
    if (savedLanguages != recoveryLanguages) {
        if (auto recoveryEngine = engineForLanguages(recoveryLanguages)) {
            setupAvailableLanguages(*recoveryEngine);
            m_engine = std::move(recoveryEngine);
            m_usingRecoveryEngine = true;
            setStatus(OcrStatus::Ready);
        }
    }
}

void OcrManager::setStatus(OcrStatus status)
{
    if (m_status == status) {
        return;
    }

    m_status = status;
    Q_EMIT statusChanged(status);
}

std::shared_ptr<OcrEngine> OcrManager::engineForLanguages(const QStringList &languageCodes) const
{
    QStringList languages = languageCodes;
    languages.removeDuplicates();
    if (languages.isEmpty() || languages.size() > MAX_OCR_LANGUAGES) {
        qCWarning(SPECTACLE_LOG) << "Invalid number of OCR languages:" << languages;
        return {};
    }
    if (m_engine && m_engine->languages == languages) {
        return m_engine;
    }

    // Tesseract parses '+' and '~' as operators, and supports language codes
    // from subdirectories (e.g. script/Latin).
    static const QRegularExpression languagePattern(u"\\A[A-Za-z0-9_-]+(?:/[A-Za-z0-9_-]+)*\\z"_s);
    for (const QString &code : languages) {
        if (code == u"osd"_s || !languagePattern.match(code).hasMatch()) {
            qCWarning(SPECTACLE_LOG) << "Invalid OCR language:" << code;
            return {};
        }
    }

    try {
        auto engine = std::make_shared<OcrEngine>(std::move(languages));
        const auto combined = engine->languages.join(u'+').toUtf8();
        if (engine->api.Init(nullptr, combined.constData()) != 0) {
            qCWarning(SPECTACLE_LOG) << "Failed to load OCR languages:" << engine->languages;
            return {};
        }

        // Init can succeed even when some of its requested languages failed.
        std::vector<std::string> loaded;
        engine->api.GetLoadedLanguagesAsVector(&loaded);
        for (const QString &code : engine->languages) {
            if (std::find(loaded.cbegin(), loaded.cend(), code.toStdString()) == loaded.cend()) {
                qCWarning(SPECTACLE_LOG) << "Tesseract did not load requested OCR language:" << code;
                return {};
            }
        }
        engine->api.SetPageSegMode(tesseract::PSM_AUTO);
        return engine;
    } catch (const std::exception &e) {
        qCWarning(SPECTACLE_LOG) << "Exception while loading OCR languages:" << e.what();
        return {};
    }
}

void OcrManager::setupAvailableLanguages(OcrEngine &engine)
{
    std::vector<std::string> languages;
    try {
        engine.api.GetAvailableLanguagesAsVector(&languages);
    } catch (const std::exception &e) {
        qCWarning(SPECTACLE_LOG) << "Unable to enumerate OCR languages:" << e.what();
    }

    m_availableLanguages.reserve(languages.size());
    for (const auto &entry : languages) {
        m_availableLanguages.append(QString::fromUtf8(entry));
    }

    for (const QString &langCode : std::as_const(m_availableLanguages)) {
        if (langCode == u"osd"_s) {
            m_languageNames.insert(langCode, i18nc("@item:inlistbox", "Orientation and Script Detection"));
            continue;
        }

        const QString displayName = tesseractLangName(langCode);
        m_languageNames.insert(langCode, displayName);
    }

    qCDebug(SPECTACLE_LOG) << "Detected OCR languages:" << m_availableLanguages;
}

QString OcrManager::tesseractLangName(const QString &tesseractCode) const
{
    static const QMap<QString, QString> tesseractToIsoMap = {
        {u"afr"_s, u"af"_s},        {u"ara"_s, u"ar"_s},      {u"aze"_s, u"az"_s},     {u"aze_cyrl"_s, u"az"_s}, {u"bel"_s, u"be"_s},
        {u"ben"_s, u"bn"_s},        {u"bul"_s, u"bg"_s},      {u"cat"_s, u"ca"_s},     {u"ces"_s, u"cs"_s},      {u"chi_sim"_s, u"zh_CN"_s},
        {u"chi_tra"_s, u"zh_TW"_s}, {u"cym"_s, u"cy"_s},      {u"dan"_s, u"da"_s},     {u"dan_frak"_s, u"da"_s}, {u"deu"_s, u"de"_s},
        {u"deu_frak"_s, u"de"_s},   {u"deu_latf"_s, u"de"_s}, {u"ell"_s, u"el"_s},     {u"eng"_s, u"en"_s},      {u"epo"_s, u"eo"_s},
        {u"est"_s, u"et"_s},        {u"eus"_s, u"eu"_s},      {u"fas"_s, u"fa"_s},     {u"fin"_s, u"fi"_s},      {u"fra"_s, u"fr"_s},
        {u"frk"_s, u"de"_s},        {u"gla"_s, u"gd"_s},      {u"gle"_s, u"ga"_s},     {u"glg"_s, u"gl"_s},      {u"heb"_s, u"he"_s},
        {u"hin"_s, u"hi"_s},        {u"hrv"_s, u"hr"_s},      {u"hun"_s, u"hu"_s},     {u"ind"_s, u"id"_s},      {u"isl"_s, u"is"_s},
        {u"ita"_s, u"it"_s},        {u"ita_old"_s, u"it"_s},  {u"jpn"_s, u"ja"_s},     {u"kor"_s, u"ko"_s},      {u"kor_vert"_s, u"ko"_s},
        {u"lav"_s, u"lv"_s},        {u"lit"_s, u"lt"_s},      {u"nld"_s, u"nl"_s},     {u"nor"_s, u"no"_s},      {u"pol"_s, u"pl"_s},
        {u"por"_s, u"pt"_s},        {u"ron"_s, u"ro"_s},      {u"rus"_s, u"ru"_s},     {u"slk"_s, u"sk"_s},      {u"slk_frak"_s, u"sk"_s},
        {u"slv"_s, u"sl"_s},        {u"spa"_s, u"es"_s},      {u"spa_old"_s, u"es"_s}, {u"srp"_s, u"sr"_s},      {u"srp_latn"_s, u"sr"_s},
        {u"swe"_s, u"sv"_s},        {u"tur"_s, u"tr"_s},      {u"ukr"_s, u"uk"_s},     {u"vie"_s, u"vi"_s},      {u"amh"_s, u"am"_s},
        {u"asm"_s, u"as"_s},        {u"bod"_s, u"bo"_s},      {u"dzo"_s, u"dz"_s},     {u"guj"_s, u"gu"_s},      {u"kan"_s, u"kn"_s},
        {u"kat"_s, u"ka"_s},        {u"kat_old"_s, u"ka"_s},  {u"kaz"_s, u"kk"_s},     {u"khm"_s, u"km"_s},      {u"kir"_s, u"ky"_s},
        {u"lao"_s, u"lo"_s},        {u"mal"_s, u"ml"_s},      {u"mar"_s, u"mr"_s},     {u"mya"_s, u"my"_s},      {u"nep"_s, u"ne"_s},
        {u"ori"_s, u"or"_s},        {u"pan"_s, u"pa"_s},      {u"sin"_s, u"si"_s},     {u"tam"_s, u"ta"_s},      {u"tel"_s, u"te"_s},
        {u"tha"_s, u"th"_s},        {u"urd"_s, u"ur"_s},      {u"bos"_s, u"bs"_s},     {u"bre"_s, u"br"_s},      {u"cos"_s, u"co"_s},
        {u"fao"_s, u"fo"_s},        {u"fil"_s, u"tl"_s},      {u"fry"_s, u"fy"_s},     {u"hat"_s, u"ht"_s},      {u"hye"_s, u"hy"_s},
        {u"iku"_s, u"iu"_s},        {u"jav"_s, u"jv"_s},      {u"kmr"_s, u"ku"_s},     {u"kur"_s, u"ku"_s},      {u"lat"_s, u"la"_s},
        {u"ltz"_s, u"lb"_s},        {u"mkd"_s, u"mk"_s},      {u"mlt"_s, u"mt"_s},     {u"mon"_s, u"mn"_s},      {u"mri"_s, u"mi"_s},
        {u"msa"_s, u"ms"_s},        {u"oci"_s, u"oc"_s},      {u"pus"_s, u"ps"_s},     {u"que"_s, u"qu"_s},      {u"san"_s, u"sa"_s},
        {u"snd"_s, u"sd"_s},        {u"sqi"_s, u"sq"_s},      {u"sun"_s, u"su"_s},     {u"swa"_s, u"sw"_s},      {u"tat"_s, u"tt"_s},
        {u"tgk"_s, u"tg"_s},        {u"tgl"_s, u"tl"_s},      {u"tir"_s, u"ti"_s},     {u"ton"_s, u"to"_s},      {u"uig"_s, u"ug"_s},
        {u"uzb"_s, u"uz"_s},        {u"uzb_cyrl"_s, u"uz"_s}, {u"yid"_s, u"yi"_s},     {u"yor"_s, u"yo"_s},
    };

    if (tesseractCode == u"equ"_s) {
        return i18n("Math/Equation Detection");
    }
    if (tesseractCode == u"osd"_s) {
        return i18n("Orientation and Script Detection");
    }

    const QString isoCode = tesseractToIsoMap.value(tesseractCode);
    if (!isoCode.isEmpty()) {
        QLocale locale(isoCode);
        QString name = locale.nativeLanguageName();

        if (!name.isEmpty()) {
            name[0] = name[0].toUpper();
            return name;
        }

        QString languageName = QLocale::languageToString(locale.language());
        if (!languageName.isEmpty()) {
            languageName[0] = languageName[0].toUpper();
            return languageName;
        }
    }

    return tesseractCode;
}

namespace
{
std::optional<QString> processImage(const QImage &image, tesseract::TessBaseAPI &api, const std::atomic<quint64> &liveEpoch, quint64 epoch)
{
    struct Request {
        const std::atomic<quint64> &liveEpoch;
        quint64 epoch;
    } request{liveEpoch, epoch};
    const auto cancelled = [](void *data, int) {
        const auto request = static_cast<const Request *>(data);
        return QThread::currentThread()->isInterruptionRequested() || request->liveEpoch != request->epoch;
    };
    if (cancelled(&request, 0)) {
        return std::nullopt;
    }
    try {
        const QImage rgbImage = image.convertToFormat(QImage::Format_RGB888);
        if (rgbImage.isNull()) {
            return std::nullopt;
        }

        api.SetImage(rgbImage.constBits(), rgbImage.width(), rgbImage.height(), 3, rgbImage.bytesPerLine());
        // Tesseract polls this during word recognition; layout analysis before it cannot be stopped.
        tesseract::ETEXT_DESC monitor;
        monitor.cancel = cancelled;
        monitor.cancel_this = &request;
        if (api.Recognize(&monitor) != 0 || cancelled(&request, 0)) {
            return std::nullopt;
        }

        QStringList lines;
        const std::unique_ptr<tesseract::ResultIterator> iterator(api.GetIterator());

        if (iterator) {
            do {
                const std::unique_ptr<char[]> lineText(iterator->GetUTF8Text(tesseract::RIL_TEXTLINE));
                if (lineText) {
                    const QString line = QString::fromUtf8(lineText.get()).trimmed();
                    if (!line.isEmpty()) {
                        lines.append(line);
                    }
                }
            } while (iterator->Next(tesseract::RIL_TEXTLINE) != 0);
        }

        return lines.join(u'\n');
    } catch (const std::exception &e) {
        qCWarning(SPECTACLE_LOG) << "Exception in OCR worker:" << e.what();
        return std::nullopt;
    }
}
}

#include "moc_OcrManager.cpp"
