/* This file is part of Spectacle, the KDE screenshot utility
 * SPDX-FileCopyrightText: 2019 David Redondo <kde@david-redondo.de>
 * SPDX-FileCopyrightText: 2015 Boudhayan Gupta <bgupta@kde.org>
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#include "ExportManager.h"
#include "DebugUtils.h"
#include "ImageMetaData.h"
#include "settings.h"

#include <QApplication>
#include <QBuffer>
#include <QClipboard>
#include <QColorSpace>
#include <QDir>
#include <QDirIterator>
#include <QFileDialog>
#include <QImageWriter>
#include <QLocale>
#include <QLockFile>
#include <QMimeData>
#include <QMimeDatabase>
#include <QPainter>
#include <QPrinter>
#include <QRandomGenerator>
#include <QRegularExpression>
#include <QRegularExpressionMatch>
#include <QSaveFile>
#include <QString>
#include <QTemporaryDir>
#include <QTemporaryFile>
#include <QTimer>
#include <QtConcurrent/QtConcurrentRun>

#include <KIO/DeleteJob>
#include <KIO/FileCopyJob>
#include <KIO/ListJob>
#include <KIO/MkpathJob>
#include <KIO/StatJob>
#include <KRecentDocument>
#include <KSharedConfig>
#include <KSystemClipboard>
#include <Prison/ImageScanner>
#include <Prison/ScanResult>

#include <algorithm>
#include <filesystem>
#include <utility>

#ifdef Q_OS_LINUX
#include <cerrno>
#include <fcntl.h>
#include <stdio.h>
#endif
#ifdef Q_OS_UNIX
#include <unistd.h>
#endif

using namespace Qt::StringLiterals;

ExportManager::ExportManager(QObject *parent)
    : QObject(parent)
{
    connect(this, &ExportManager::imageExported, this, [](Actions actions, const QUrl &url) {
        if (actions & AnySave) {
            Settings::setLastImageSaveLocation(url);
        }
    });
}

ExportManager::~ExportManager() = default;

ExportManager *ExportManager::instance()
{
    static ExportManager instance;
    // Ensure the SystemClipboard is instantiated early enough
    KSystemClipboard::instance();
    return &instance;
}

void ExportManager::updateTimestamp()
{
    m_timestamp = QDateTime::currentDateTime();
}

void ExportManager::setTimestamp(const QDateTime &timestamp)
{
    m_timestamp = timestamp;
}

QDateTime ExportManager::timestamp() const
{
    return m_timestamp;
}

// native file save helpers

// The local path a save location refers to. Naming never creates directories; only a real
// write does (see localSave), so copying to the clipboard never touches the library.
static QString saveLocationPath(const QUrl &saveUrl)
{
    return QDir::cleanPath(saveUrl.isRelative() ? saveUrl.toString() : saveUrl.toLocalFile());
}

static QString ensureDefaultLocationExists(const QUrl &saveUrl)
{
    const QString savePath = saveLocationPath(saveUrl);
    QDir savePathDir(savePath);
    if (!(savePathDir.exists())) {
        savePathDir.mkpath(u"."_s);
    }
    return savePath;
}

QString ExportManager::defaultSaveLocation()
{
    return ensureDefaultLocationExists(Settings::imageSaveLocation());
}

QString ExportManager::defaultVideoSaveLocation()
{
    return ensureDefaultLocationExists(Settings::videoSaveLocation());
}

QUrl ExportManager::getAutosaveFilename(const ExportTarget &target) const
{
    const QString baseDir = saveLocationPath(Settings::imageSaveLocation());
    const QDir baseDirPath(baseDir);
    const QString filename =
        formattedFilename(Settings::imageFilenameTemplate(), target.timestamp, ImageMetaData::windowTitle(target.image), Settings::imageSaveLocation());
    const QString fullpath = autoIncrementFilename(baseDirPath.filePath(filename), Settings::preferredImageFormat().toLower(), &ExportManager::isFileExists);

    return QUrl::fromLocalFile(fullpath);
}

static const QStringList s_temporaryDirPatterns{u"Spectacle.??????"_s, u"Spectacular.??????"_s};
// "<recording>.keep" exists while a temporary folder may hold the only copy of that recording.
// Such a folder is never removed automatically, so a recording that could not be saved survives
// quitting and later launches.
static constexpr auto s_keepSuffix = ".keep"_L1;

static bool holdsRecording(const QString &path)
{
    return QDirIterator(path, {u"*"_s + s_keepSuffix}, QDir::Files | QDir::Hidden, QDirIterator::Subdirectories).hasNext();
}

QUrl ExportManager::tempVideoUrl(const QString &filename)
{
    const auto format = static_cast<VideoPlatform::Format>(Settings::preferredVideoFormat());
    auto extension = VideoPlatform::extensionForFormat(format);
    QString baseDir = defaultVideoSaveLocation();
    const QDir baseDirPath(baseDir);
    QString filepath = autoIncrementFilename(baseDirPath.filePath(filename), extension, &ExportManager::isFileExists);

    auto tempDir = temporaryDir();
    if (!tempDir) {
        return {};
    }

    if (!baseDir.isEmpty() && !baseDir.endsWith(u'/')) {
        baseDir += u'/';
    }
    const QString relativePath = filepath.right(filepath.size() - baseDir.size());
    filepath = tempDir->path() + u'/' + relativePath;
    // An earlier recording that could not be saved may still occupy the name.
    for (int suffix = 1; QFileInfo::exists(filepath); ++suffix) {
        const QFileInfo info(tempDir->path() + u'/' + relativePath);
        filepath = info.path() + u'/' + info.completeBaseName() + u'-' + QString::number(suffix) + u'.' + info.suffix();
    }
    // Marked before anything is recorded, so no later failure can leave it unprotected.
    QFile marker(filepath + s_keepSuffix);
    if (!QDir().mkpath(QFileInfo(filepath).path()) || !marker.open(QIODevice::WriteOnly)) {
        Q_EMIT errorMessage(i18nc("@info", "Cannot record: the temporary folder %1 is not writable.", tempDir->path()));
        return {};
    }
    return QUrl::fromLocalFile(filepath);
}

// Empties a locked temporary folder, then releases the lock and removes the folder. Deleting the
// lock file while it is held would make the release complain, and unlocking first would let
// another instance claim the folder mid-removal.
static void removeLockedDir(const QString &path, QLockFile &lock)
{
    QDir dir(path);
    const auto entries = dir.entryInfoList(QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot);
    for (const auto &entry : entries) {
        if (entry.fileName() == u"lockfile"_s) {
            continue;
        }
        if (entry.isDir() && !entry.isSymLink()) {
            QDir(entry.filePath()).removeRecursively();
        } else {
            QFile::remove(entry.filePath());
        }
    }
    lock.unlock();
    QDir().rmdir(path);
}

void ExportManager::removeStaleTemporaryDirs()
{
    const auto filters = QDir::Filter::Dirs | QDir::NoDotAndDotDot | QDir::CaseSensitive | QDir::NoSymLinks;
    const auto now = QDateTime::currentDateTime();
    for (const auto &name : QDir::temp().entryList(s_temporaryDirPatterns, filters)) {
        QDir dir(QDir::temp().filePath(name));
        // Another instance creates its folder a moment before it locks it, so young folders stay.
        if (QFileInfo(dir.path()).lastModified().secsTo(now) < 60 || holdsRecording(dir.path())) {
            continue;
        }
        QLockFile lockFile(dir.filePath(u"lockfile"_s));
        // The lock is held while the folder empties, so its owner cannot come back mid-removal.
        if (lockFile.tryLock()) {
            removeLockedDir(dir.path(), lockFile);
        }
    }
}

const QTemporaryDir *ExportManager::temporaryDir()
{
    if (!m_tempDir) {
        m_tempDir = std::make_unique<QTemporaryDir>(QDir::tempPath() + u"/Spectacle.XXXXXX"_s);
        m_tempDir->setAutoRemove(false);
        if (m_tempDir->isValid()) {
            m_tempDirLock = std::make_unique<QLockFile>(m_tempDir->filePath(u"lockfile"_s));
            m_tempDirLock->setStaleLockTime(0);
            m_tempDirLock->tryLock();
        }
    }
    return m_tempDir->isValid() ? m_tempDir.get() : nullptr;
}

QString ExportManager::truncatedFilename(QString const &filename)
{
    QString result = filename;
    constexpr auto maxFilenameLength = 255;
    constexpr auto maxExtensionLength = 5; // For example, ".jpeg"
    constexpr auto maxCounterLength = 20; // std::numeric_limits<quint64>::max() == 18446744073709551615
    constexpr auto maxLength = maxFilenameLength - maxCounterLength - maxExtensionLength;
    result.truncate(maxLength);
    return result;
}

inline static void removePlaceholderAndSeparators(const QString &placeholder, QString &string)
{
    if (string.isEmpty() || placeholder.isEmpty()) {
        return;
    }
    using QRE = QRegularExpression;
    // Exclude word characters from being counted as separators.
    // NOTE: The parentheses are for a raw string literal, not a regex capture group.
    static constexpr auto wordSymbol = uR"(\p{L}\p{M}\p{N})";
    // Match 1 or more separator characters.
    // Exclude dir separators because we don't want to accidentally mess up folder layouts.
    // Exclude potential ends of tokens to protect tokens before the placeholder.
    static const auto separatorsBefore = u"[^%1/>]+"_s.arg(wordSymbol);
    // Exclude potential beginnings of tokens to protect tokens after the placeholder.
    static const auto separatorsAfter = u"[^%1/<]+"_s.arg(wordSymbol);

    // You can use the same placeholder multiple times with different combinations of dirs,
    // separator chars, other characters or just text. Because of that, we need to match all of
    // these. I don't want to make a massive regex because that would be a PITA to read and debug.

    const auto beforeAndAfter = u"%1?%2%3?"_s.arg(separatorsBefore, placeholder, separatorsAfter);
    const QRE wholeString(u"^%1$"_s.arg(beforeAndAfter));
    if (string.contains(wholeString)) {
        // Replace placeholder with default screenshot name.
        string.replace(placeholder, u"Screenshot"_s);
        return; // We parsed the whole string already.
    }
    const QRE betweenDirs(u"/%1/"_s.arg(beforeAndAfter));
    string.replace(betweenDirs, u"/"_s);
    // Remove these first so that text before the placeholder is more likely to be preserved.
    const QRE after(placeholder % separatorsAfter);
    string.remove(after);
    //
    const QRE before(separatorsBefore % placeholder);
    string.remove(before);
    // Just remove the placeholder if none of the other matches work.
    string.remove(placeholder);
}

static QStringView significantDigits(QStringView digits)
{
    while (digits.startsWith(u'0')) {
        digits = digits.sliced(1);
    }
    return digits;
}

// A repeated counter must match the same number even when its fields touch. A regex
// backreference lets the matcher retry the split instead of rejecting a greedy first match.
static QString counterPattern(const QStringList &prefixes, const QList<qsizetype> &widths)
{
    const auto [smallest, largest] = std::minmax_element(widths.cbegin(), widths.cend());
    if (*smallest == *largest) {
        // One field, or identical padding throughout: match the whole padded field once.
        QString result = prefixes.first() + u"([1-9][0-9]{%1,}|[0-9]{%2})"_s.arg(*largest - 1).arg(*largest);
        for (qsizetype i = 1; i < prefixes.size(); ++i) {
            result += prefixes.at(i) + u"\\g{1}"_s;
        }
        return result;
    }

    // With mixed padding each possible significant length fixes all the leading zeroes.
    // PCRE's branch-reset group keeps the significant digits in capture 1 in every branch.
    QString result = prefixes.first() + u"(?|"_s;
    for (qsizetype length = 1; length <= *largest; ++length) {
        if (length > 1) {
            result += u'|';
        }
        for (qsizetype i = 0; i < widths.size(); ++i) {
            if (i) {
                result += prefixes.at(i);
            }
            if (widths.at(i) > length) {
                result += QString(widths.at(i) - length, u'0');
            }
            if (i) {
                result += u"\\g{1}"_s;
            } else {
                result += (length == *largest ? u"([1-9][0-9]{%1,})"_s : u"([1-9][0-9]{%1})"_s).arg(length - 1);
            }
        }
    }
    result += u')';
    return result;
}

// Build from the last template segment, before substituting this capture's date and title.
static QRegularExpression numberingPattern(const QString &segment, const QDateTime &timestamp)
{
    static const QRegularExpression tokenRE(u"<([^<>/]+)>"_s);
    // Digits each numeric token can produce. Fixed widths keep a neighbouring counter from absorbing
    // date digits: with <yyyy><#>, "20262113" must read as year 2026, counter 2113.
    static const QHash<QString, QString> numericTokens{
        {u"d"_s, u"\\d{1,2}"_s},
        {u"dd"_s, u"\\d{2}"_s},
        {u"M"_s, u"\\d{1,2}"_s},
        {u"MM"_s, u"\\d{2}"_s},
        {u"yy"_s, u"\\d{2}"_s},
        {u"yyyy"_s, u"\\d{4}"_s},
        {u"H"_s, u"\\d{1,2}"_s},
        {u"HH"_s, u"\\d{2}"_s},
        {u"h"_s, u"\\d{1,2}"_s},
        {u"hh"_s, u"\\d{2}"_s},
        {u"m"_s, u"\\d{1,2}"_s},
        {u"mm"_s, u"\\d{2}"_s},
        {u"s"_s, u"\\d{1,2}"_s},
        {u"ss"_s, u"\\d{2}"_s},
        {u"z"_s, u"\\d{1,3}"_s},
        {u"zz"_s, u"\\d{1,3}"_s}, // same as <z> in Qt 6
        {u"zzz"_s, u"\\d{3}"_s},
    };
    QString pattern;
    QStringList prefixes;
    QList<qsizetype> widths;
    qsizetype position = 0;
    for (auto it = tokenRE.globalMatch(segment); it.hasNext();) {
        const auto match = it.next();
        const QString key = match.captured(1);
        const bool isTitle = key == u"title"_s;
        const bool isCounter = key.count(u'#') == key.size();
        const bool isDateTime = std::any_of(ExportManager::filenamePlaceholders.cbegin(), ExportManager::filenamePlaceholders.cend(), [&key](const auto &p) {
            return p.base == key && p.flags.testAnyFlags(ExportManager::Placeholder::Date | ExportManager::Placeholder::Time);
        });
        if (!isTitle && !isCounter && !(isDateTime && timestamp.isValid())) {
            continue; // Not a placeholder: it stays in the name literally.
        }
        pattern += QRegularExpression::escape(segment.mid(position, match.capturedStart() - position));
        position = match.capturedEnd();
        if (isTitle) {
            pattern += u".+?"_s;
        } else if (isCounter) {
            prefixes.append(std::move(pattern));
            pattern.clear();
            widths.append(key.size());
        } else if (key == u"UnixTime") {
            // With no delimiter the split is ambiguous; use this timestamp's decimal width.
            const QStringView view(segment);
            const bool adjacent = view.first(match.capturedStart()).endsWith(u"#>") || view.sliced(match.capturedEnd()).startsWith(u"<#");
            pattern += adjacent ? u"-?[0-9]{%1}"_s.arg(QString::number(qAbs(timestamp.toSecsSinceEpoch())).size()) : u"-?[0-9]+"_s;
        } else {
            pattern += numericTokens.value(key, u".+?"_s);
        }
    }
    pattern += QRegularExpression::escape(segment.mid(position));
    if (widths.isEmpty()) {
        return {};
    }
    // QLocale emits localized digits in date fields; counters explicitly use [0-9].
    const QString fullPattern = u'^' + counterPattern(prefixes, widths) + pattern + u"(?:\\.[^./]+)?$"_s;
    return QRegularExpression(fullPattern, QRegularExpression::UseUnicodePropertiesOption);
}

// One pattern for names written with a window title, one for names written without one, since
// an absent title also takes the separators around it.
static QList<QRegularExpression> numberingPatterns(const QString &nameTemplate, const QDateTime &timestamp)
{
    QStringList segments{nameTemplate.section(u'/', -1, -1, QString::SectionSkipEmpty)};
    if (nameTemplate.contains(u"<title>"_s)) {
        QString untitled = nameTemplate;
        removePlaceholderAndSeparators(u"<title>"_s, untitled);
        const QString segment = untitled.section(u'/', -1, -1, QString::SectionSkipEmpty);
        if (segment != segments.first()) {
            segments.append(segment);
        }
    }
    QList<QRegularExpression> patterns;
    for (const auto &segment : std::as_const(segments)) {
        auto pattern = numberingPattern(segment, timestamp);
        if (!pattern.pattern().isEmpty() && pattern.isValid()) {
            patterns.append(std::move(pattern));
        }
    }
    return patterns;
}

static QString nextFileNumber(const QDir &directory, const QList<QRegularExpression> &patterns)
{
    // Compare significant decimal digits directly: the template does not cap counter width.
    QString highest;
    const auto consider = [&](const QString &name) {
        for (const auto &pattern : patterns) {
            const auto digits = significantDigits(pattern.matchView(name).capturedView(1));
            if (!digits.isEmpty()) {
                if (digits.size() > highest.size() || (digits.size() == highest.size() && digits > QStringView(highest))) {
                    highest = digits.toString();
                }
                return true;
            }
        }
        return false;
    };
    if (!patterns.isEmpty()) {
        const auto files = directory.entryList(QDir::Files | QDir::Hidden, QDir::Unsorted);
        static const QRegularExpression collisionSuffix(u"-[0-9]+(?=(?:\\.[^./]+)?$)"_s);
        for (const auto &name : files) {
            // Prefer an exact template match: in Page-3-12, "3" may be part of the title.
            if (!consider(name)) {
                const auto suffix = collisionSuffix.match(name);
                if (suffix.hasMatch()) {
                    consider(QString(name).remove(suffix.capturedStart(), suffix.capturedLength()));
                }
            }
        }
    }

    for (qsizetype i = highest.size(); i > 0; --i) {
        if (highest.at(i - 1) != u'9') {
            highest[i - 1] = QChar(highest.at(i - 1).unicode() + 1);
            return highest;
        }
        highest[i - 1] = u'0';
    }
    highest.prepend(u'1');
    return highest;
}

QString ExportManager::formattedFilename(const QString &nameTemplate, const QDateTime &timestamp, const QString &windowTitle, const QUrl &saveLocation)
{
    if (nameTemplate.isEmpty()) {
        return u"Screenshot"_s;
    }
    QString result = nameTemplate;
    QString baseDir = saveLocation.isValid() ? saveLocationPath(saveLocation) : QString{};

    QString title = windowTitle;
    title.replace(u'/', u'_'); // POSIX doesn't allow "/" in filenames
    if (title.isEmpty()) {
        removePlaceholderAndSeparators(u"<title>"_s, result);
    }

    // Remove duplicate dir separators.
    // These could come from user mistakes or empty placeholders being removed.
    result.replace(QRegularExpression(u"/+"_s), u"/"_s);

    if (timestamp.isValid()) {
        const auto &locale = QLocale::system();
        // QDateTime can still be valid when timezone is invalid.
        const bool validTimeZone = timestamp.timeZone().isValid();
        for (auto it = filenamePlaceholders.cbegin(); it != filenamePlaceholders.cend(); ++it) {
            if (it->flags.testFlags(Placeholder::IsQDateTime)) {
                int tCount = 0;
                // KDE BUG: https://bugs.kde.org/show_bug.cgi?id=493191
                // QT BUG: https://bugreports.qt.io/browse/QTBUG-129696
                // QCalendarBackend::dateTimeToString crashes when timezone is
                // unset and we try to use the timezone.
                if (!validTimeZone && (tCount = it->base.count(u't')) && tCount == it->base.size()) {
                    removePlaceholderAndSeparators(it->token, result);
                } else {
                    result.replace(it->token, locale.toString(timestamp, it->base));
                }
            }
        }
        // Manual interpretation
        // `h` and `hh` in QDateTime::toString or QLocale::toString
        // are only 12 hour when paired with an AM/PM display in the same toString call,
        // so we have to get the 12 hour format for `<h>` and `<hh>` manually.
        result.replace("<h>"_L1, timestamp.toString(u"hAP"_s).chopped(2));
        result.replace("<hh>"_L1, timestamp.toString(u"hhAP"_s).chopped(2));
        result.replace("<UnixTime>"_L1, QString::number(timestamp.toSecsSinceEpoch()));
    }

    // Remove leading and trailing '/'
    while (result.startsWith(u'/')) {
        result.remove(0, 1);
    }
    while (result.endsWith(u'/')) {
        result.chop(1);
    }

    static const QRegularExpression paddingRE(u"<(#+)>"_s);
    QRegularExpressionMatchIterator it = paddingRE.globalMatch(result);
    if (it.hasNext()) {
        QList<QRegularExpressionMatch> matches;
        while (it.hasNext()) {
            matches.push_back(it.next());
        }
        if (result.contains(u'/')) {
            const auto subdirectory = result.section(u'/', 0, -2).replace(u"<title>"_s, title);
            baseDir = QDir(baseDir).filePath(subdirectory);
        }
        const QString next = nextFileNumber(QDir(baseDir), numberingPatterns(nameTemplate, timestamp));
        for (const auto &match : matches) {
            result.replace(match.captured(), next.rightJustified(match.capturedLength(1), u'0'));
        }
    }
    // A window title is literal data, not another source of date or counter placeholders.
    result.replace(u"<title>"_s, title);

    if (result.isEmpty()) {
        result = u"Screenshot"_s;
    }
    return truncatedFilename(result);
}

QUrl ExportManager::suggestedImageSaveUrl(const QDateTime &dateTime, const QString &windowTitle, const QUrl &directory)
{
    const QString filename =
        formattedFilename(Settings::imageFilenameTemplate(), dateTime, windowTitle, directory) + u'.' + Settings::preferredImageFormat().toLower();
    if (directory.isLocalFile()) {
        return QUrl::fromLocalFile(QDir(directory.toLocalFile()).filePath(filename));
    }
    QUrl result = directory;
    QString path = result.path();
    if (!path.endsWith(u'/')) {
        path += u'/';
    }
    result.setPath(path + filename);
    return result;
}

QString ExportManager::autoIncrementFilename(const QString &baseName, const QString &extension, FileNameAlreadyUsedCheck isFileNameUsed) const
{
    const qsizetype start = baseName.lastIndexOf(u'/') + 1;
    const QString stem = baseName.first(start) + truncatedFilename(baseName.sliced(start));
    QString result = stem + u'.' + extension;
    if (!((this->*isFileNameUsed)(QUrl::fromLocalFile(result)))) {
        return result;
    }

    for (quint64 i = 1; i < std::numeric_limits<quint64>::max(); i++) {
        result = stem + u'-' + QString::number(i) + u'.' + extension;
        if (!((this->*isFileNameUsed)(QUrl::fromLocalFile(result)))) {
            return result;
        }
    }

    // unlikely this will ever happen, but just in case we've run
    // out of numbers

    return stem + u"-OVERFLOW-"_s + QString::number(QRandomGenerator::global()->bounded(10000)) + u'.' + extension;
}

QString ExportManager::imageFileSuffix(const QUrl &url) const
{
    QMimeDatabase mimedb;
    const QString type = mimedb.mimeTypeForUrl(url).preferredSuffix();

    if (type.isEmpty()) {
        return Settings::self()->preferredImageFormat().toLower();
    }
    return type;
}

QImage scaledImageFromSubGeometry(const QImage &image)
{
    const auto subGeometryList = ImageMetaData::subGeometryList(image);
    if (subGeometryList.empty()) {
        return image;
    }
    const auto imageDpr = image.devicePixelRatio();
    const bool hasIntImageDpr = fmod(imageDpr, 1) == 0;
    const QRectF canvasRect{ImageMetaData::logicalXY(image), image.deviceIndependentSize()};
    qreal maxIntersectingDpr = 1;
    bool allIntIntersectingDprs = hasIntImageDpr;
    QSet<qreal> dprSet; // set of unique device pixel ratios
    for (auto it = subGeometryList.cbegin(); it != subGeometryList.cend(); ++it) {
        const auto rect = ImageMetaData::rectFromSubGeometryPropertyMap(*it);
        const auto dpr = it->value(ImageMetaData::Keys::SubGeometryProperty::DevicePixelRatio);
        if (!rect.intersects(canvasRect)) {
            continue;
        }
        allIntIntersectingDprs = allIntIntersectingDprs && fmod(dpr, 1) == 0;
        maxIntersectingDpr = std::max(maxIntersectingDpr, dpr);
        dprSet.insert(dpr);
    }
    const bool invalidDpr = maxIntersectingDpr <= 0;
    const bool fastScale = !invalidDpr && fmod(imageDpr, maxIntersectingDpr) == 0;
    if (invalidDpr || maxIntersectingDpr == imageDpr //
        || (dprSet.size() > 1 && !fastScale && !allIntIntersectingDprs)) {
        Log::debug() << "Unscaled:" << "imageDpr" << imageDpr << "maxIntersectingDpr" << maxIntersectingDpr << "allIntIntersectingDprs"
                     << allIntIntersectingDprs << "fastScale" << fastScale;
        return image;
    }
    const qreal scale = maxIntersectingDpr / imageDpr;
    Log::debug() << "Scaled:" << "imageDpr" << imageDpr << "maxIntersectingDpr" << maxIntersectingDpr << "allIntIntersectingDprs" << allIntIntersectingDprs
                 << "fastScale" << fastScale << "scale" << scale;
    return image.transformed(QTransform::fromScale(scale, scale), //
                             fastScale ? Qt::FastTransformation : Qt::SmoothTransformation);
}

QImage ExportManager::exportedImage(const QImage &image)
{
    const QImage scaled = scaledImageFromSubGeometry(image);
    if (scaled.textKeys().isEmpty()) {
        return scaled;
    }
    // A read-only pixel view has its own metadata. Retain a shallow QImage handle for
    // the lifetime of the view, including asynchronous clipboard and drag consumers.
    auto owner = std::make_unique<QImage>(scaled);
    QImage pixels(scaled.constBits(), scaled.width(), scaled.height(), scaled.bytesPerLine(), scaled.format(), [](void *data) {
        delete static_cast<QImage *>(data);
    }, owner.get());
    if (pixels.isNull()) {
        return {};
    }
    owner.release();
    if (scaled.colorCount()) {
        pixels.setColorTable(scaled.colorTable());
    }
    pixels.setDotsPerMeterX(scaled.dotsPerMeterX());
    pixels.setDotsPerMeterY(scaled.dotsPerMeterY());
    pixels.setDevicePixelRatio(scaled.devicePixelRatio());
    pixels.setColorSpace(scaled.colorSpace());
    return pixels;
}

bool ExportManager::writeImage(QIODevice *device, const QByteArray &suffix, const QImage &image, QByteArrayView encodedImage)
{
    if (!encodedImage.isNull()) {
        return device->write(encodedImage.data(), encodedImage.size()) == encodedImage.size();
    }

    // In the documentation for QImageWriter, it is a bit ambiguous what "format" means.
    // From looking at how QImageWriter handles the built-in supported formats internally,
    // "format" basically means the file extension, not the mimetype.
    QImageWriter imageWriter(device, suffix);
    if (imageWriter.supportsOption(QImageIOHandler::Quality)) {
        imageWriter.setQuality(Settings::imageCompressionQuality());
    }
    /** Set compression 50 if the format is png. Otherwise if no compression value is specified
     *  it will fallback to using quality (QTBUG-43618) and produce huge files.
     *  See also qpnghandler.cpp#n1075. The other formats that do compression seem to have it
     *  enabled by default and only disabled if compression is set to 0, also any value except 0
     *  has the same effect for them.
     */
    if (suffix == "png") {
        imageWriter.setCompression(50);
    }
    if (!(imageWriter.canWrite())) {
        Q_EMIT errorMessage(i18nc("%1 is an error message", "QImageWriter cannot write image: %1", imageWriter.errorString()));
        return false;
    }
    // Scale image to original scale if possible.
    // This is done here because we need the highest resolution version in the rest of the app.
    return imageWriter.write(exportedImage(image));
}

// Do not use QFile::rename's copy fallback: even on a collision the winner's file
// must never be replaced. The staging file is on the same filesystem as the library.
std::error_code ExportManager::publishNewFile(QTemporaryFile &staged, const QString &destination)
{
#ifdef Q_OS_LINUX
    const auto from = QFile::encodeName(staged.fileName());
    const auto to = QFile::encodeName(destination);
    if (::renameat2(AT_FDCWD, from.constData(), AT_FDCWD, to.constData(), RENAME_NOREPLACE) == 0) {
        staged.setAutoRemove(false);
        return {};
    }
    if (errno != ENOSYS && errno != EINVAL && errno != EOPNOTSUPP) {
        return {errno, std::generic_category()};
    }
#endif
    // Hard-link creation is also atomic and exclusive. Auto-removal drops the staging link.
    std::error_code error;
    std::filesystem::create_hard_link(staged.filesystemFileName(), QFileInfo(destination).filesystemFilePath(), error);
    return error;
}

bool ExportManager::localSave(QUrl &url, const QString &suffix, const ExportTarget &target, QByteArrayView encodedImage, bool automatic)
{
    // Create save directory if it doesn't exist
    const QUrl dirPath(url.adjusted(QUrl::RemoveFilename));
    const QDir dir(dirPath.path());

    if (!dir.mkpath(u"."_s)) {
        Q_EMIT errorMessage(xi18nc("@info",
                                   "Cannot save screenshot because creating "
                                   "the directory failed:<nl/><filename>%1</filename>",
                                   dirPath.path()));
        return false;
    }

    if (automatic) {
        QTemporaryFile staged(dir.filePath(u".spectacular-XXXXXX"_s));
        if (!staged.open() || !writeImage(&staged, suffix.toLatin1(), target.image, encodedImage) || !staged.flush()) {
            Q_EMIT errorMessage(i18n("Cannot save screenshot. Error while writing file."));
            return false;
        }
#ifdef Q_OS_UNIX
        // Match QSaveFile::commit's best-effort disk sync before publication.
        (void)::fsync(staged.handle());
#endif
        for (;;) {
            const auto error = publishNewFile(staged, url.toLocalFile());
            if (!error) {
                return true;
            }
            if (error != std::errc::file_exists) {
                Q_EMIT errorMessage(i18n("Cannot save screenshot. Error while writing file."));
                return false;
            }
            // Re-scan the template so a racing <#> advances the counter, not just a suffix.
            url = getAutosaveFilename(target);
            if (target.destinationAllowed && !target.destinationAllowed(url)) {
                return false;
            }
        }
    }

    QSaveFile outputFile(url.toLocalFile());

    if (!outputFile.open(QFile::WriteOnly)) {
        Q_EMIT errorMessage(i18n("Cannot save screenshot. Error while opening file."));
        return false;
    }
    if (!writeImage(&outputFile, suffix.toLatin1(), target.image, encodedImage) || !outputFile.commit()) {
        Q_EMIT errorMessage(i18n("Cannot save screenshot. Error while writing file."));
        return false;
    }
    return true;
}

bool ExportManager::remoteSave(const QUrl &url, const QString &suffix, const QImage &image, QByteArrayView encodedImage)
{
    // Check if remote save directory exists
    const QUrl dirPath(url.adjusted(QUrl::RemoveFilename));
    KIO::ListJob *listJob = KIO::listDir(dirPath);
    listJob->exec();

    if (listJob->error() != KJob::NoError) {
        // Create remote save directory
        KIO::MkpathJob *mkpathJob = KIO::mkpath(dirPath, QUrl(defaultSaveLocation()));
        mkpathJob->exec();

        if (mkpathJob->error() != KJob::NoError) {
            Q_EMIT errorMessage(xi18nc("@info",
                                       "Cannot save screenshot because creating the "
                                       "remote directory failed:<nl/><filename>%1</filename>",
                                       dirPath.path()));
            return false;
        }
    }

    QTemporaryFile tmpFile;

    if (tmpFile.open()) {
        if (!writeImage(&tmpFile, suffix.toLatin1(), image, encodedImage) || !tmpFile.flush()) {
            Q_EMIT errorMessage(i18n("Cannot save screenshot. Error while writing temporary local file."));
            return false;
        }
        tmpFile.close();

        KIO::FileCopyJob *uploadJob = KIO::file_copy(QUrl::fromLocalFile(tmpFile.fileName()), url);
        uploadJob->exec();

        if (uploadJob->error() != KJob::NoError) {
            Q_EMIT errorMessage(i18n("Unable to save image. Could not upload file to remote location."));
            return false;
        }
        return true;
    }

    return false;
}

std::shared_ptr<QFile> ExportManager::tempLease(const ExportTarget &target)
{
    if (target.image.isNull()) {
        Q_EMIT errorMessage(i18n("Cannot save an empty screenshot image."));
        return {};
    }
    // The copy carries the name the tab's file has or would get when saved (Save As renames a
    // tab without changing its revision). Only a subject without one formats the template.
    const QUrl ownUrl = !target.saveUrl.isEmpty() ? target.saveUrl : target.suggestedSaveUrl;
    const QString ownName = ownUrl.fileName().isEmpty() ? QString() : QFileInfo(ownUrl.fileName()).completeBaseName();
    // A tab's file stays valid until its revision or name changes; other subjects are told apart by pixels.
    const quint64 version = target.sessionId ? target.revision : quint64(target.image.cacheKey());
    if (const auto slot = m_temporaryFiles.constFind(target.sessionId); slot != m_temporaryFiles.cend()) {
        const bool sameName = ownName.isEmpty() || QFileInfo(slot->file->fileName()).completeBaseName() == ownName;
        if (slot->version == version && sameName && slot->file->exists()) {
            return slot->file;
        }
        // One file per tab: while a hook or drop target still reads the previous copy, no
        // second copy is written next to it.
        if (slot->file.use_count() > 1) {
            Q_EMIT errorMessage(i18n("The previous copy of this image is still being used by another program. Try again when it has finished."));
            return {};
        }
        m_temporaryFiles.erase(slot);
    }

    if (auto tempDir = temporaryDir()) {
        // Each file has a folder of its own, so it carries exactly that name.
        const QString folder = tempDir->filePath(QString::number(++m_temporaryFileCount));
        const QString baseName = !ownName.isEmpty() ? ownName
                                                    : QUrl::fromLocalFile(formattedFilename(Settings::imageFilenameTemplate(),
                                                                                            target.timestamp,
                                                                                            ImageMetaData::windowTitle(target.image),
                                                                                            Settings::imageSaveLocation()))
                                                          .fileName();
        const QString path = folder + u'/' + baseName + u".png"_s;
        QSaveFile file(path);
        if (QDir().mkpath(folder) && file.open(QFile::WriteOnly) && writeImage(&file, "png", target.image) && file.commit()) {
            // Consumers that get the file's URL should treat it as read-only; it is hidden from other users.
            QFile::setPermissions(path, QFile::ReadUser);
            std::shared_ptr<QFile> lease(new QFile(path), [folder](QFile *file) {
                file->remove();
                QDir().rmdir(folder);
                delete file;
            });
            m_temporaryFiles.insert(target.sessionId, {version, lease});
            return lease;
        }
        QDir(folder).removeRecursively();
    }

    Q_EMIT errorMessage(i18n("Cannot save screenshot. Error while writing temporary local file."));
    return {};
}

QUrl ExportManager::tempSave(const ExportTarget &target)
{
    const auto lease = tempLease(target);
    return lease ? QUrl::fromLocalFile(lease->fileName()) : QUrl();
}

void ExportManager::releaseTemporaryFile(quint64 sessionId)
{
    m_temporaryFiles.remove(sessionId);
}

void ExportManager::releaseTemporaryFiles()
{
    m_temporaryFiles.clear();
    // A recording that could not be saved stays where the error message said it is.
    if (m_tempDir && m_tempDir->isValid() && !holdsRecording(m_tempDir->path())) {
        removeLockedDir(m_tempDir->path(), *m_tempDirLock);
        m_tempDirLock.reset();
        m_tempDir.reset();
    }
}

bool ExportManager::save(QUrl &url, const ExportTarget &target, QByteArrayView encodedImage, bool automatic)
{
    if (!(url.isValid())) {
        Q_EMIT errorMessage(i18n("Cannot save screenshot. The save filename is invalid."));
        return false;
    }

    const QString suffix = imageFileSuffix(url);
    bool saveSucceded = false;
    if (url.isLocalFile()) {
        saveSucceded = localSave(url, suffix, target, encodedImage, automatic);
    } else {
        saveSucceded = remoteSave(url, suffix, target.image, encodedImage);
    }
    if (saveSucceded) {
        KRecentDocument::add(url, QGuiApplication::desktopFileName());
    }
    return saveSucceded;
}

bool ExportManager::isFileExists(const QUrl &url) const
{
    if (!(url.isValid())) {
        return false;
    }
    if (url.isLocalFile()) {
        const QFileInfo file(url.toLocalFile());
        return file.exists() || file.isSymLink();
    }
    // Using StatJob instead of QFileInfo::exists() is necessary for checking non-local URLs.
    KIO::StatJob *existsJob = KIO::stat(url, KIO::StatJob::DestinationSide, KIO::StatNoDetails, KIO::HideProgressInfo);

    existsJob->exec();

    return (existsJob->error() == KJob::NoError);
}

void ExportManager::exportImage(const ExportTarget &target, ExportManager::Actions actions, QUrl url)
{
    m_timestamp = target.timestamp;
    if (target.image.isNull() && actions & (Save | SaveAs | CopyImage)) {
        Q_EMIT errorMessage(i18n("Cannot save an empty screenshot image."));
        Q_EMIT imageTargetExportFailed(target.sessionId, target.revision);
        if (target.completion) {
            target.completion(false, {});
        }
        return;
    }

    if (actions & SaveAs) {
        QStringList supportedFilters;

        const auto mimeTypes = QImageWriter::supportedMimeTypes();
        supportedFilters.reserve(mimeTypes.count());
        for (const auto &mimeType : mimeTypes) {
            supportedFilters.append(QString::fromUtf8(mimeType).trimmed());
        }

        const QString filenameExtension = Settings::preferredImageFormat().toLower();
        const QString mimetype = QMimeDatabase().mimeTypeForFile(u"~/fakefile."_s + filenameExtension, QMimeDatabase::MatchExtension).name();
        auto dialog = new QFileDialog();
        dialog->setAcceptMode(QFileDialog::AcceptSave);
        dialog->setFileMode(QFileDialog::AnyFile);
        QUrl initialUrl = url.isValid() ? url : (!target.saveUrl.isEmpty() ? target.saveUrl : target.suggestedSaveUrl);
        if (!target.sessionId && target.saveUrl.isLocalFile() && initialUrl == target.saveUrl) {
            // A history preview is read-only. Keep its directory, but start with a new name.
            const QFileInfo source(target.saveUrl.toLocalFile());
            const auto base = source.dir().filePath(source.completeBaseName() + u"-copy"_s);
            initialUrl = QUrl::fromLocalFile(autoIncrementFilename(base, filenameExtension, &ExportManager::isFileExists));
        }
        QUrl dirUrl = initialUrl.adjusted(QUrl::RemoveFilename);
        if (!dirUrl.isValid() || dirUrl.isEmpty()) {
            const QUrl lastSaveAs = Settings::lastImageSaveAsLocation();
            dirUrl = lastSaveAs.isValid() && !lastSaveAs.isEmpty() ? lastSaveAs.adjusted(QUrl::RemoveFilename) : Settings::imageSaveLocation();
        }
        dialog->setDirectoryUrl(dirUrl);
        const QString suggestedFilename = initialUrl.fileName().isEmpty()
            ? formattedFilename(Settings::imageFilenameTemplate(), m_timestamp, ImageMetaData::windowTitle(target.image), dirUrl) + u'.' + filenameExtension
            : initialUrl.fileName();
        dialog->selectFile(suggestedFilename);
        dialog->setDefaultSuffix(u"."_s + filenameExtension);
        dialog->setMimeTypeFilters(supportedFilters);
        dialog->selectMimeTypeFilter(mimetype);

        connect(dialog, &QFileDialog::finished, this, [this, target, actions, dialog](int result) mutable {
            dialog->deleteLater();
            const bool accepted = result == QDialog::Accepted;
            const auto selectedUrl = dialog->selectedUrls().value(0, QUrl());
            // The dialog does not block editing: write what the document holds now, and nothing
            // at all if its tab was closed meanwhile.
            ExportTarget current = target.refresh ? target.refresh() : target;
            if (!accepted || selectedUrl.fileName().isEmpty() || current.image.isNull()) {
                if (accepted && current.image.isNull()) {
                    qWarning() << "Ignoring Save As for a closed document" << target.sessionId;
                }
                Q_EMIT imageTargetExportFailed(target.sessionId, target.revision);
                if (target.completion) {
                    target.completion(false, {});
                }
                return;
            }
            current.completion = [completion = target.completion](bool saved, const QUrl &url) {
                if (saved) {
                    Settings::setLastImageSaveAsLocation(url);
                }
                if (completion) {
                    completion(saved, url);
                }
            };
            actions.setFlag(SaveAs, false);
            actions.setFlag(Save, true);
            exportImage(current, actions, selectedUrl);
        });
        dialog->open();
        return;
    }

    const auto preferredFormat = Settings::preferredImageFormat().toLower();
    QByteArray sharedImageData;
    bool hasSharedImageData = false;
    const bool saveRequested = actions.testAnyFlags(AnySave);
    bool saved = false;
    bool success = false;
    if (saveRequested) {
        const bool automatic = !url.isValid();
        if (automatic) {
            url = getAutosaveFilename(target);
        }
        if (target.destinationAllowed && !target.destinationAllowed(url)) {
            Q_EMIT imageTargetExportFailed(target.sessionId, target.revision);
            if (target.completion) {
                target.completion(false, {});
            }
            return;
        }

        const QString saveFormat = imageFileSuffix(url);
        const QString canonicalPreferredFormat =
            QMimeDatabase().mimeTypeForFile(u"image."_s + preferredFormat, QMimeDatabase::MatchExtension).preferredSuffix();
        if (actions & CopyImage && (saveFormat == preferredFormat || saveFormat == canonicalPreferredFormat)) {
            QBuffer buffer(&sharedImageData);
            if (buffer.open(QIODevice::WriteOnly)) {
                hasSharedImageData = writeImage(&buffer, saveFormat.toLatin1(), target.image);
            }
        }

        const QByteArrayView encodedImage = hasSharedImageData ? QByteArrayView(sharedImageData) : QByteArrayView();
        saved = success = save(url, target, encodedImage, automatic);
        if (!saved) {
            Q_EMIT imageTargetExportFailed(target.sessionId, target.revision);
            actions.setFlag(Save, false);
            actions.setFlag(SaveAs, false);
            // Nothing was written there, so nothing may point at it.
            url.clear();
        }
    }

    if (actions & CopyImage) {
        if (!url.isValid() && !target.dirty && !target.saveUrl.isEmpty()) {
            url = target.saveUrl;
        }
        auto data = new QMimeData();
        // TODO: Maybe copy a temp file URL instead? That way we could reliably
        // paste as the preferred format without decompression. The issue with
        // that is that some apps like Discord won't copy temp files when in a
        // Flatpak even if you use KUrlMimeData::exportUrlsToPortal().
        const auto image = exportedImage(target.image);
        QByteArray encodedImage;
        if (hasSharedImageData) {
            encodedImage = sharedImageData;
        } else {
            QBuffer buffer(&encodedImage);
            buffer.open(QIODevice::WriteOnly);
            QImageWriter writer(&buffer, preferredFormat.toLatin1());
            if (preferredFormat != u"png" && writer.supportsOption(QImageIOHandler::Quality)) {
                writer.setQuality(Settings::imageCompressionQuality());
            }
            writer.write(image);
        }
        // Set first so that it gets chosen first.
        data->setData(u"image/" + preferredFormat, encodedImage);
        // Use the standard way to set images to expose all the other formats.
        // We use the uncompressed image because lossy compressed formats will
        // decompress when turned into QImages and become 2-8x larger than their
        // compressed size.
        data->setImageData(image);
        // "x-kde-force-image-copy" is handled by Klipper.
        // It ensures that the image is copied to Klipper even with the
        // "Non-text selection: Never save in history" setting selected in Klipper.
        data->setData(u"x-kde-force-image-copy"_s, QByteArray());
        QString fileName = url.fileName();
        if (fileName.isEmpty()) {
            fileName = getAutosaveFilename(target).fileName();
        }
        fileName.truncate(fileName.lastIndexOf(u'.'));
        if (!fileName.isEmpty()) {
            fileName += u'.' + preferredFormat;
        }
        // "application/x-kde-suggestedfilename" is handled by KIO/PasteJob.
        // It should put a useful default filename in the paste dialog.
        data->setData(u"application/x-kde-suggestedfilename"_s, QFile::encodeName(fileName));
        KSystemClipboard::instance()->setMimeData(data, QClipboard::Clipboard);
        success = true;
    }

    if (actions & CopyPath
        // This behavior has no relation to the setting in the config UI,
        // but it was added to solve this feature request:
        // https://bugs.kde.org/show_bug.cgi?id=357423
        || (saved && Settings::clipboardGroup() == Settings::PostScreenshotCopyLocation)) {
        if (!url.isValid()) {
            // A clean file is its own location; anything else is shared through a temporary copy.
            url = !target.dirty && !target.saveUrl.isEmpty() ? target.saveUrl : tempSave(target);
        }
        if (url.isValid()) {
            // will be deleted for us by the platform's clipboard manager.
            auto data = new QMimeData();
            data->setText(url.isLocalFile() ? url.toLocalFile() : url.toString());
            KSystemClipboard::instance()->setMimeData(data, QClipboard::Clipboard);
            success = true;
        }
    }

    // The originating document learns the outcome before any window or quit reacts to it.
    if (success && (!saveRequested || saved)) {
        Q_EMIT imageTargetExported(actions, url, target.sessionId, target.revision);
    }
    if (target.completion) {
        target.completion(saveRequested ? saved : success, saved ? url : QUrl());
    }
    if (success) {
        // when copying to the clipboard, make sure the process stays long enough for transfer to be seen by klipper and start
        QSharedPointer<QEventLoopLocker> lock(new QEventLoopLocker);
        QTimer::singleShot(2000, [lock]() { });

        Q_EMIT imageExported(actions, url);
    }
}

void ExportManager::scanQRCode(const ExportTarget &target)
{
    const QImage image = target.image;
    auto scan = [this, image, sessionId = target.sessionId, revision = target.revision] {
        const auto result = Prison::ImageScanner::scan(image);

        if (result.hasText()) {
            Q_EMIT qrCodeScanned(result.text(), sessionId, revision);
        } else if (result.hasBinaryData()) {
            Q_EMIT qrCodeScanned(result.binaryData(), sessionId, revision);
        }
    };
    auto future = QtConcurrent::run(scan);
}

void ExportManager::exportVideo(ExportManager::Actions actions, const QUrl &inputUrl, QUrl outputUrl)
{
    // input can be empty or nonexistent, but not if we're saving
    const auto &inputFile = inputUrl.toLocalFile();
    const auto &inputName = inputUrl.fileName();
    if ((inputName.isEmpty() || !QFileInfo::exists(inputFile)) && actions & (Save | SaveAs)) {
        Q_EMIT errorMessage(i18nc("@info:shell", "Failed to export video: Temporary file URL must be an existing local file"));
        return;
    }

    // output can be empty, but not invalid or with an empty name when not empty and saving
    const auto &outputName = outputUrl.fileName();
    if (!outputUrl.isEmpty() && (!outputUrl.isValid() || outputName.isEmpty()) && actions & (Save | SaveAs)) {
        Q_EMIT errorMessage(xi18nc("@info:shell, %1 is a file path",
                                   "Failed to export video: Output file URL must be a valid URL with a file name. The recording was kept at <filename>%1</filename>",
                                   inputFile));
        return;
    }

    if (actions & SaveAs) {
        QMimeDatabase mimeDatabase;
        // construct the file name
        const auto &extension = inputName.mid(inputName.lastIndexOf(u'.'));
        const auto &mimetype = mimeDatabase.mimeTypeForFile(inputName, QMimeDatabase::MatchExtension).name();
        auto dialog = new QFileDialog();
        dialog->setAcceptMode(QFileDialog::AcceptSave);
        dialog->setFileMode(QFileDialog::AnyFile);
        const auto outputDir = outputUrl.adjusted(QUrl::RemoveFilename);
        if (!outputDir.isValid()) {
            dialog->setDirectoryUrl(Settings::self()->lastVideoSaveAsLocation().adjusted(QUrl::RemoveFilename));
        } else {
            dialog->setDirectoryUrl(outputUrl);
        }
        dialog->setDefaultSuffix(extension);
        dialog->selectFile(!outputName.isEmpty() ? outputName : inputName);
        dialog->setMimeTypeFilters({mimetype});
        dialog->selectMimeTypeFilter(mimetype);

        // Don't use exec() like the QFileDialog docs show.
        // It can cause a race condition that leads to a crash when the QML environment is being destroyed.
        connect(dialog, &QFileDialog::finished, this, [actions, inputUrl, outputUrl, dialog](int result) mutable {
            dialog->deleteLater();
            const bool accepted = result == QDialog::Accepted;
            const auto &selectedUrl = dialog->selectedUrls().value(0, QUrl());
            if (accepted && !selectedUrl.fileName().isEmpty()) {
                outputUrl = selectedUrl;
            }
            // Replace SaveAs with Save since we will definitely be using this URL.
            actions.setFlag(SaveAs, false);
            actions.setFlag(Save, accepted);
            Settings::setLastVideoSaveAsLocation(outputUrl);
            // restart the export now that we've done the save as action
            ExportManager::instance()->exportVideo(actions, inputUrl, outputUrl);
        });
        dialog->open();
        return;
    }

    bool inputFromTemp = temporaryDir() && inputFile.startsWith(m_tempDir->path());
    if (!outputUrl.isValid()) {
        if (actions & AnySave && inputFromTemp) {
            // Use the temp url without the temp dir as the new url, if necessary
            const auto &tempDirPath = m_tempDir->path() + u'/';
            const auto &reducedPath = inputFile.right(inputFile.size() - tempDirPath.size());
            outputUrl = Settings::videoSaveLocation().adjusted(QUrl::StripTrailingSlash);
            outputUrl.setPath(outputUrl.path() + u'/' + reducedPath);
        } else {
            outputUrl = inputUrl;
        }
    }

    // When the input is the output, it should still count as a successful save
    bool saved = inputUrl == outputUrl;
    if (actions & AnySave && !saved) {
        const auto &saveDirUrl = outputUrl.adjusted(QUrl::RemoveFilename);
        bool saveDirExists = false;
        if (saveDirUrl.isLocalFile()) {
            saveDirExists = QFileInfo::exists(saveDirUrl.toLocalFile());
        } else {
            KIO::ListJob *listJob = KIO::listDir(saveDirUrl);
            listJob->exec();
            saveDirExists = listJob->error() == KJob::NoError;
        }
        if (!saveDirExists) {
            KIO::MkpathJob *mkpathJob = KIO::mkpath(saveDirUrl);
            mkpathJob->exec();
            saveDirExists = mkpathJob->error() == KJob::NoError;
        }
        if (saveDirExists) {
            if (inputFromTemp) {
                auto fileMoveJob = KIO::file_move(inputUrl, outputUrl);
                fileMoveJob->exec();
                saved = fileMoveJob->error() == KJob::NoError;
            } else {
                auto fileCopyJob = KIO::file_copy(inputUrl, outputUrl);
                fileCopyJob->exec();
                saved = fileCopyJob->error() == KJob::NoError;
            }
        }
        if (!saved) {
            actions.setFlag(AnySave, false);
            Q_EMIT errorMessage(xi18nc("@info, %1 is the destination, %2 where the recording was kept",
                                       "Unable to save recording. Could not move file to location: %1<nl/>The recording was kept at <filename>%2</filename>",
                                       outputUrl.toDisplayString(QUrl::PreferLocalFile),
                                       inputFile));
            return;
        }
    }
    // The recording has left the temporary folder, so it no longer needs protecting there.
    if (saved && inputFromTemp && inputUrl != outputUrl) {
        QFile::remove(inputFile + s_keepSuffix);
    }

    bool copiedPath = false;
    if (actions & CopyPath
        // This behavior has no relation to the setting in the config UI,
        // but it was added to solve this feature request:
        // https://bugs.kde.org/show_bug.cgi?id=357423
        || (saved && Settings::clipboardGroup() == Settings::PostScreenshotCopyLocation)) {
        // will be deleted for us by the platform's clipboard manager.
        auto data = new QMimeData();
        data->setText(outputUrl.isLocalFile() ? outputUrl.toLocalFile() : outputUrl.toString());
        KSystemClipboard::instance()->setMimeData(data, QClipboard::Clipboard);
        copiedPath = true;
    }

    if (saved || copiedPath) {
        Q_EMIT videoExported(actions, outputUrl);
    }
}

void ExportManager::doPrint(const ExportTarget &target, QPrinter *printer)
{
    QPainter painter;

    if (!(painter.begin(printer))) {
        Q_EMIT errorMessage(i18n("Printing failed. The printer failed to initialize."));
        return;
    }

    painter.setRenderHint(QPainter::LosslessImageRendering);

    QRect devRect(0, 0, printer->width(), printer->height());
    QImage image = target.image.scaled(devRect.size(), Qt::KeepAspectRatio, Qt::SmoothTransformation);
    QRect srcRect = image.rect();
    srcRect.moveCenter(devRect.center());

    painter.drawImage(srcRect.topLeft(), image);
    painter.end();
}

using enum ExportManager::Placeholder::Flag;
const QList<ExportManager::Placeholder> ExportManager::filenamePlaceholders{
    {Date | Extra | IsQDateTime, u"d"_s, ki18nc("filename placeholder description", "Day (1–31)")},
    {Date | IsQDateTime, u"dd"_s, ki18nc("filename placeholder description", "Day (01–31)")},
    {Date | Extra | IsQDateTime, u"ddd"_s, ki18nc("filename placeholder description", "Day (short name)")},
    {Date | Extra | IsQDateTime, u"dddd"_s, ki18nc("filename placeholder description", "Day (long name)")},
    {Date | Extra | IsQDateTime, u"M"_s, ki18nc("filename placeholder description", "Month (1–12)")},
    {Date | IsQDateTime, u"MM"_s, ki18nc("filename placeholder description", "Month (01–12)")},
    {Date | IsQDateTime, u"MMM"_s, ki18nc("filename placeholder description", "Month (short name)")},
    {Date | IsQDateTime, u"MMMM"_s, ki18nc("filename placeholder description", "Month (long name)")},
    {Date | IsQDateTime, u"yy"_s, ki18nc("filename placeholder description", "Year (2 digit)")},
    {Date | IsQDateTime, u"yyyy"_s, ki18nc("filename placeholder description", "Year (4 digit)")},
    {Time | Extra | IsQDateTime, u"H"_s, ki18nc("filename placeholder description", "Hour (0–23)")},
    {Time | IsQDateTime, u"HH"_s, ki18nc("filename placeholder description", "Hour (00–23)")},
    {Time | Extra, u"h"_s, ki18nc("filename placeholder description", "Hour (1–12)")},
    {Time, u"hh"_s, ki18nc("filename placeholder description", "Hour (01–12)")},
    {Time | Extra | IsQDateTime, u"m"_s, ki18nc("filename placeholder description", "Minute (0–59)")},
    {Time | IsQDateTime, u"mm"_s, ki18nc("filename placeholder description", "Minute (00–59)")},
    {Time | Extra | IsQDateTime, u"s"_s, ki18nc("filename placeholder description", "Second (0–59)")},
    {Time | IsQDateTime, u"ss"_s, ki18nc("filename placeholder description", "Second (00–59)")},
    {Time | Extra | IsQDateTime, u"z"_s, ki18nc("filename placeholder description", "Millisecond (0–999)")},
    {Time | Extra | IsQDateTime, u"zz"_s}, // same as `z`
    {Time | Extra | IsQDateTime, u"zzz"_s, ki18nc("filename placeholder description", "Millisecond (000–999)")},
    {Time | Extra | IsQDateTime, u"AP"_s, ki18nc("filename placeholder description", "AM/PM")},
    {Time | Extra | IsQDateTime, u"A"_s}, // same as `AP`
    {Time | Extra | IsQDateTime, u"ap"_s, ki18nc("filename placeholder description", "am/pm")},
    {Time | Extra | IsQDateTime, u"a"_s}, // same as `ap`
    {Time | IsQDateTime, u"Ap"_s, ki18nc("filename placeholder description", "AM/PM or am/pm (localized)")},
    {Time | Extra | IsQDateTime, u"aP"_s}, // same as `Ap`
    {Time | Extra | IsQDateTime, u"t"_s, ki18nc("filename placeholder description", "Timezone (short name)")},
    {Time | IsQDateTime, u"tt"_s, ki18nc("filename placeholder description", "Timezone offset (±0000)")},
    {Time | Extra | IsQDateTime, u"ttt"_s, ki18nc("filename placeholder description", "Timezone offset (±00:00)")},
    {Time | Extra | IsQDateTime, u"tttt"_s, ki18nc("filename placeholder description", "Timezone (long name)")},
    {Time | Extra, u"UnixTime"_s, ki18nc("filename placeholder description", "Seconds since the Unix epoch")},
    {Other, u"title"_s, ki18nc("filename placeholder description", "Window Title")},
    {Other, u"#"_s, ki18nc("filename placeholder description", "Sequential numbering, padded by inserting additional '#' characters")},
};

#include "moc_ExportManager.cpp"
