/*
 *  SPDX-License-Identifier: GPL-2.0-only OR LGPL-2.0-only OR LicenseRef-KDE-Accepted-GPL
 */

#include <KSystemClipboard>
#include <QApplication>
#include <QColorSpace>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QLocale>
#include <QMimeData>
#include <QProcess>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QUuid>

#include "ExportManager.h"
#include "ImageMetaData.h"

using namespace Qt::StringLiterals;

class FilenameTest : public QObject
{
    Q_OBJECT

public:
    static void initMain();

private:
    ExportManager *mExportManager;
    QDateTime timestamp;
    QString defaultTitle;

private Q_SLOTS:

    void initTestCase();
    void testStrings();
    void testDateTokens();
    void testWindowTitle();
    void testNumbering();
    void testNumberingAcrossDates_data();
    void testNumberingAcrossDates();
    void testCombined();
    void testWrittenImageUsesSourceScaleWithoutMetadata();
    void testTemporaryFileFollowsTabRevision();
    void testFailedSaveReportsOnlyFailure();
    void testExportedPixelsRetainTheirStorage();
    void testClipboardNameBelongsToTarget();
    void testConcurrentAutosave_data();
    void testConcurrentAutosave();
    void testFailedSaveWithSuccessfulCopy();
    void testHistorySaveAsSuggestsCopy();
};

void FilenameTest::initMain()
{
    // Exercise the real clipboard and recent-file paths without touching the desktop.
    static QTemporaryDir sandbox;
    if (!sandbox.isValid()) {
        qFatal("Cannot create filename test sandbox");
    }
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QCoreApplication::setAttribute(Qt::AA_DontUseNativeDialogs);
    qputenv("XDG_CONFIG_HOME", QFile::encodeName(sandbox.filePath(u"config"_s)));
    qputenv("XDG_DATA_HOME", QFile::encodeName(sandbox.filePath(u"data"_s)));
    qputenv("XDG_CACHE_HOME", QFile::encodeName(sandbox.filePath(u"cache"_s)));
    qputenv("TMPDIR", QFile::encodeName(sandbox.path()));
}

void FilenameTest::initTestCase()
{
    mExportManager = ExportManager::instance();
    timestamp = QDateTime::fromString(u"2019-03-22T20:43:25Z"_s, Qt::ISODate);
    Settings::setImageSaveLocation(QUrl::fromLocalFile(QDir::tempPath()));
    mExportManager->setTimestamp(timestamp);
    defaultTitle = u"Spectacle"_s;
}

void FilenameTest::testStrings()
{
    QCOMPARE(mExportManager->formattedFilename(u"Screenshot"_s), u"Screenshot"_s);
    // empty string produces Screenshot per default
    QCOMPARE(mExportManager->formattedFilename({}), u"Screenshot"_s);
    // not a placeholder
    QCOMPARE(mExportManager->formattedFilename(u"<"_s), u"<"_s);
    QCOMPARE(mExportManager->formattedFilename(u">"_s), u">"_s);
    QCOMPARE(mExportManager->formattedFilename(u"<>"_s), u"<>"_s);
    QCOMPARE(mExportManager->formattedFilename(u"<notaplaceholder>"_s), u"<notaplaceholder>"_s);
}

void FilenameTest::testDateTokens()
{
    const auto &placeholders = mExportManager->filenamePlaceholders;
    const auto &locale = QLocale::system();
    for (auto it = placeholders.cbegin(); it != placeholders.cend(); ++it) {
        using Flag = ExportManager::Placeholder::Flag;
        if (it->flags.testFlag(Flag::IsQDateTime)) {
            QCOMPARE(mExportManager->formattedFilename(it->token, timestamp), locale.toString(timestamp, it->base));
        }
    }
    QCOMPARE(mExportManager->formattedFilename(u"<h>"_s, timestamp), u"8"_s);
    QCOMPARE(mExportManager->formattedFilename(u"<hh>"_s, timestamp), u"08"_s);
    QCOMPARE(mExportManager->formattedFilename(u"<UnixTime>"_s, timestamp), QString::number(timestamp.toSecsSinceEpoch()));
}

void FilenameTest::testWindowTitle()
{
    enum : std::size_t {
        WithTitle,
        WithoutTitle,
        ArraySize,
    };
    static const QMap<QString, std::array<QString, ArraySize>> comparisons{
        {u"<title>"_s, {u"Spectacle"_s, u"Screenshot"_s}}, // Empty String produces Screenshot
        {u"_<title>_"_s, {u"_Spectacle_"_s, u"_Screenshot_"_s}},
        {u"Before<title>After"_s, {u"BeforeSpectacleAfter"_s, u"BeforeAfter"_s}},
        {u"Before_<title>_After"_s, {u"Before_Spectacle_After"_s, u"Before_After"_s}},
        {u"Before_<title>"_s, {u"Before_Spectacle"_s, u"Before"_s}},
        {u"<title>_After"_s, {u"Spectacle_After"_s, u"After"_s}},
        {u"<mm><title><ss>"_s, {u"43Spectacle25"_s, u"4325"_s}},
        {u"<mm>_<title>_<ss>"_s, {u"43_Spectacle_25"_s, u"43_25"_s}},
        {u"<mm>/<title>/<title>/<ss>"_s, {u"43/Spectacle/Spectacle/25"_s, u"43/25"_s}},
        {u"<mm>_<title>/<title>_<ss>"_s, {u"43_Spectacle/Spectacle_25"_s, u"43/25"_s}},
        {u"<mm>_/<title>/_<ss>"_s, {u"43_/Spectacle/_25"_s, u"43_/_25"_s}},
        {u"<mm>_/_<title>_/_<ss>"_s, {u"43_/_Spectacle_/_25"_s, u"43_/_25"_s}},
        {u"<mm>_/_<title>/_<ss>"_s, {u"43_/_Spectacle/_25"_s, u"43_/_25"_s}},
        {u"<mm>_/<title>_/_<ss>"_s, {u"43_/Spectacle_/_25"_s, u"43_/_25"_s}},
        {u"<mm>_<title>_/_<title>_/_<title>_<ss>"_s, {u"43_Spectacle_/_Spectacle_/_Spectacle_25"_s, u"43_/_25"_s}},
    };
    for (auto it = comparisons.cbegin(); it != comparisons.cend(); ++it) {
        QCOMPARE(mExportManager->formattedFilename(it.key(), timestamp, defaultTitle), it.value()[WithTitle]);
    }
    for (auto it = comparisons.cbegin(); it != comparisons.cend(); ++it) {
        QCOMPARE(mExportManager->formattedFilename(it.key(), timestamp), it.value()[WithoutTitle]);
    }
    QTemporaryDir library;
    QVERIFY(library.isValid());
    QCOMPARE(mExportManager->formattedFilename(u"<title>_<#>"_s, timestamp, u"Page <yyyy> <#>"_s, QUrl::fromLocalFile(library.path())),
             u"Page <yyyy> <#>_1"_s);
}

void FilenameTest::testNumbering()
{
    QString BaseName = u"spectacle_test_" + QUuid::createUuid().toString();
    QCOMPARE(mExportManager->formattedFilename(BaseName + u"_<#>"_s), BaseName + u"_1"_s);
    QCOMPARE(mExportManager->formattedFilename(BaseName + u"_<##>"_s), BaseName + u"_01"_s);
    QCOMPARE(mExportManager->formattedFilename(BaseName + u"_<###>"_s), BaseName + u"_001"_s);
    QCOMPARE(mExportManager->formattedFilename(BaseName + u"_<####>"_s), BaseName + u"_0001"_s);
    QCOMPARE(mExportManager->formattedFilename(BaseName + u"_<#>_<##>_<###>"_s), BaseName + u"_1_01_001"_s);

    QTemporaryDir library;
    QVERIFY(library.isValid());
    const auto saveLocation = QUrl::fromLocalFile(library.path());
    QFile file(library.filePath(BaseName + u"_3.png"_s));
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.close();
    QCOMPARE(mExportManager->formattedFilename(BaseName + u"_<#>"_s, {}, {}, saveLocation), BaseName + u"_4"_s);
    file.remove();
    file.setFileName(library.filePath(BaseName + u"_0008"_s));
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.close();
    QCOMPARE(mExportManager->formattedFilename(BaseName + u"_<####>"_s, {}, {}, saveLocation), BaseName + u"_0009"_s);
    file.remove();
    file.setFileName(library.filePath(BaseName + u"_7_07_007"_s));
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.close();
    QCOMPARE(mExportManager->formattedFilename(BaseName + u"_<#>_<##>_<###>"_s, {}, {}, saveLocation), BaseName + u"_8_08_008"_s);
    file.remove();
}

void FilenameTest::testNumberingAcrossDates_data()
{
    QTest::addColumn<QString>("existing");
    QTest::addColumn<QString>("nameTemplate");
    QTest::addColumn<QString>("windowTitle");
    QTest::addColumn<QString>("expectedPrefix");

    const auto flamesnip = u"<#>_flamesnip_<yyyy>-<MM>-<dd>_<HH>-<mm>-<ss>"_s;
    QTest::newRow("flamesnip index continues on another day") << u"2113_flamesnip_2026-12-01_10-00-00.png"_s << flamesnip << QString() << u"2114_flamesnip_"_s;
    QTest::newRow("auto-increment suffix still counts") << u"2113_flamesnip_2026-12-01_10-00-00-1.png"_s << flamesnip << QString() << u"2114_flamesnip_"_s;
    QTest::newRow("localized date and time") << u"2113_flamesnip_٢٠٢٦-١٢-٠١_١٠-٠٠-٠٠.png"_s << flamesnip << QString() << u"2114_flamesnip_"_s;
    QTest::newRow("localized counter ignored") << u"٢١١٣_flamesnip_٢٠٢٦-١٢-٠١_١٠-٠٠-٠٠.png"_s << flamesnip << QString() << u"1_flamesnip_"_s;
    QTest::newRow("counter past machine integer range") << u"18446744073709551615_x.png"_s << u"<#>_x"_s << QString() << u"18446744073709551616_x"_s;
    QTest::newRow("counter grows past padding") << u"999_x.png"_s << u"<###>_x"_s << QString() << u"1000_x"_s;
    QTest::newRow("numeric title ending") << u"Page-3-12.png"_s << u"<title>-<#>"_s << u"New"_s << u"New-13"_s;
    QTest::newRow("disagreeing repeated counters") << u"43_007.png"_s << u"<#>_<###>"_s << QString() << u"1_001"_s;
    QTest::newRow("unrelated overpadded fields") << u"00043_00043.png"_s << u"<#>_<###>"_s << QString() << u"1_001"_s;
    QTest::newRow("padding cannot borrow a date digit") << u"12025.png"_s << u"<##><yyyy>"_s << QString() << u"01"_s;
    QTest::newRow("padding next to unpadded day") << u"0131.png"_s << u"<##><d>"_s << QString() << u"02"_s;
    QTest::newRow("outer separators trimmed before scanning") << u"7.png"_s << u"/<#>/"_s << QString() << u"8"_s;
    QTest::newRow("adjacent repeated fields") << u"1212.png"_s << u"<#><#>"_s << QString() << u"1313"_s;
    QTest::newRow("adjacent mixed widths") << u"12341234.png"_s << u"<#><###>"_s << QString() << u"12351235"_s;
    QTest::newRow("adjacent mixed padding") << u"0077.png"_s << u"<###><#>"_s << QString() << u"0088"_s;
    QTest::newRow("unrelated names are ignored") << u"2113_other_2026-12-01_10-00-00.png"_s << flamesnip << QString() << u"1_flamesnip_"_s;
    QTest::newRow("title before counter, title present") << u"Editor_2113.png"_s << u"<title>_<#>"_s << u"Editor"_s << u"Editor_2114"_s;
    QTest::newRow("title before counter, title absent") << u"2113.png"_s << u"<title>_<#>"_s << QString() << u"2114"_s;
    QTest::newRow("month names and padding") << u"0041_Mar_x.png"_s << u"<####>_<MMM>_x"_s << QString() << u"0042_"_s;
    QTest::newRow("counter right after a compact date") << u"20252113.png"_s << u"<yyyy><#>"_s << QString() << u"20262114"_s;
    QTest::newRow("counter right before a compact date") << u"21132025.png"_s << u"<#><yyyy>"_s << QString() << u"21142026"_s;
    QTest::newRow("counter between date and time") << u"20251201211310.png"_s << u"<yyyy><MM><dd><#><HH>"_s << QString() << u"202612172114"_s;
    QTest::newRow("counter before short milliseconds") << u"2113_1.png"_s << u"<#>_<zz>"_s << QString() << u"2114_"_s;
    QTest::newRow("counter after Unix time") << u"17672256002113.png"_s << u"<UnixTime><#>"_s << QString()
                                             << QString::number(QDateTime::fromString(u"2026-12-17T09:30:15"_s, Qt::ISODate).toSecsSinceEpoch()) + u"2114"_s;
    QTest::newRow("counter before Unix time") << u"21131767225600.png"_s << u"<#><UnixTime>"_s << QString() << u"2114"_s;
}

void FilenameTest::testNumberingAcrossDates()
{
    QFETCH(QString, existing);
    QFETCH(QString, nameTemplate);
    QFETCH(QString, windowTitle);
    QFETCH(QString, expectedPrefix);

    QTemporaryDir library;
    QVERIFY(library.isValid());
    QFile file(library.filePath(existing));
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.close();

    const auto later = QDateTime::fromString(u"2026-12-17T09:30:15"_s, Qt::ISODate);
    const auto name = mExportManager->formattedFilename(nameTemplate, later, windowTitle, QUrl::fromLocalFile(library.path()));
    QVERIFY2(name.startsWith(expectedPrefix), qPrintable(name));
}

void FilenameTest::testCombined()
{
    static const auto filenameTemplate = u"App_<title>/Date_<yyyy><MM><dd>_Time_<hh>:<mm>:<ss><AP><notaplaceholder>"_s;
    QCOMPARE(mExportManager->formattedFilename(filenameTemplate, timestamp, defaultTitle), u"App_Spectacle/Date_20190322_Time_08:43:25PM<notaplaceholder>"_s);
    QCOMPARE(mExportManager->formattedFilename(filenameTemplate, timestamp), u"App/Date_20190322_Time_08:43:25PM<notaplaceholder>"_s);
}

void FilenameTest::testWrittenImageUsesSourceScaleWithoutMetadata()
{
    // A 2x render of a region that lies only on a 1x screen is written at 1x, and the
    // capture metadata that decided this stays out of the file.
    QImage image(200, 100, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::red);
    image.setDevicePixelRatio(2);
    ImageMetaData::setLogicalXY(image, 0, 0);
    ImageMetaData::setWindowTitle(image, u"Private window title"_s);
    ImageMetaData::setSubGeometryList(image, {ImageMetaData::subGeometryPropertyMap(QRectF(0, 0, 100, 50), 1.0)});

    ExportManager::ExportTarget target;
    target.image = image;
    target.timestamp = timestamp;
    const QUrl url = mExportManager->tempSave(target);
    QVERIFY(url.isLocalFile());

    const QImage written(url.toLocalFile());
    QCOMPARE(written.size(), QSize(100, 50));
    QVERIFY2(written.textKeys().isEmpty(), qPrintable(written.textKeys().join(u", "_s)));
}

void FilenameTest::testTemporaryFileFollowsTabRevision()
{
    QImage image(10, 10, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::blue);
    ExportManager::ExportTarget target;
    target.image = image;
    target.timestamp = timestamp;
    target.sessionId = 4242;
    target.revision = 1;
    target.suggestedSaveUrl = QUrl::fromLocalFile(u"/pictures/12_flamesnip_2026-12-17_16-55-41.png"_s);

    auto reader = mExportManager->tempLease(target);
    QVERIFY(reader);
    const QString firstPath = reader->fileName();
    // Dropped or shared copies carry the tab's own name, never a freshly numbered one.
    QCOMPARE(QFileInfo(firstPath).fileName(), u"12_flamesnip_2026-12-17_16-55-41.png"_s);
    // The same revision is shared, not written again.
    QCOMPARE(mExportManager->tempSave(target).toLocalFile(), firstPath);

    // While a consumer still reads revision 1, revision 2 gets no second file and the first stays.
    target.revision = 2;
    QSignalSpy errors(mExportManager, &ExportManager::errorMessage);
    QVERIFY(!mExportManager->tempLease(target));
    QCOMPARE(errors.count(), 1);
    QVERIFY(QFile::exists(firstPath));

    // Once it is done, the new revision replaces the old file.
    reader.reset();
    const QString secondPath = mExportManager->tempSave(target).toLocalFile();
    QVERIFY(!secondPath.isEmpty());
    QVERIFY(!QFile::exists(firstPath));

    // Save As renames the tab without a new revision; the next copy follows the new name.
    target.saveUrl = QUrl::fromLocalFile(u"/pictures/renamed.jpg"_s);
    const QString renamedPath = mExportManager->tempSave(target).toLocalFile();
    QCOMPARE(QFileInfo(renamedPath).fileName(), u"renamed.png"_s);
    QVERIFY(!QFile::exists(secondPath));
    QCOMPARE(mExportManager->tempSave(target).toLocalFile(), renamedPath);

    // Closing the tab removes its file.
    mExportManager->releaseTemporaryFile(target.sessionId);
    QVERIFY(!QFile::exists(renamedPath));
}

void FilenameTest::testFailedSaveReportsOnlyFailure()
{
    QImage image(10, 10, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::green);
    ExportManager::ExportTarget target;
    target.image = image;
    target.timestamp = timestamp;
    target.sessionId = 7;
    target.revision = 3;
    int completions = 0;
    bool reportedSaved = true;
    QUrl reportedUrl = QUrl(u"file:///placeholder"_s);
    target.completion = [&](bool saved, const QUrl &url) {
        ++completions;
        reportedSaved = saved;
        reportedUrl = url;
    };
    QSignalSpy exported(mExportManager, &ExportManager::imageTargetExported);
    QSignalSpy failed(mExportManager, &ExportManager::imageTargetExportFailed);
    QSignalSpy finished(mExportManager, &ExportManager::imageExported);

    // A folder that cannot be created: the tab must stay unsaved and nothing may report success.
    mExportManager->exportImage(target, ExportManager::Save, QUrl::fromLocalFile(u"/proc/spectacular-test/never.png"_s));

    QCOMPARE(completions, 1);
    QVERIFY(!reportedSaved);
    QVERIFY(reportedUrl.isEmpty());
    QCOMPARE(exported.count(), 0);
    QCOMPARE(finished.count(), 0);
    QCOMPARE(failed.count(), 1);
    QCOMPARE(failed.constFirst().at(0).toULongLong(), 7ULL);
    QCOMPARE(failed.constFirst().at(1).toULongLong(), 3ULL);
}

void FilenameTest::testExportedPixelsRetainTheirStorage()
{
    QImage source(32, 24, QImage::Format_ARGB32_Premultiplied);
    source.fill(Qt::blue);
    source.setDevicePixelRatio(2);
    source.setColorSpace(QColorSpace::SRgb);
    source.setText(u"Comment"_s, u"Private capture"_s);
    auto pixels = ExportManager::exportedImage(source);
    QVERIFY(pixels.textKeys().isEmpty());
    QCOMPARE(pixels.devicePixelRatio(), source.devicePixelRatio());
    QCOMPARE(pixels.colorSpace(), source.colorSpace());
    source.fill(Qt::red);
    source = {};
    QCOMPARE(pixels.pixelColor(0, 0), QColor(Qt::blue));
}

void FilenameTest::testClipboardNameBelongsToTarget()
{
    QTemporaryDir library;
    QVERIFY(library.isValid());
    Settings::setImageSaveLocation(QUrl::fromLocalFile(library.path()));
    Settings::setImageFilenameTemplate(u"Capture_<#>"_s);
    Settings::setPreferredImageFormat(u"png"_s);
    ExportManager::ExportTarget saved;
    saved.image = QImage(4, 4, QImage::Format_RGB32);
    saved.image.fill(Qt::red);
    saved.timestamp = timestamp;
    const auto previous = QUrl::fromLocalFile(library.filePath(u"Capture_1.png"_s));
    mExportManager->exportImage(saved, ExportManager::Save, previous);
    QVERIFY(QFile::exists(previous.toLocalFile()));

    // A fresh, unsaved target can share the previous render's QImage cache key.
    ExportManager::ExportTarget copy;
    copy.image = saved.image;
    copy.timestamp = timestamp.addSecs(1);
    mExportManager->exportImage(copy, ExportManager::CopyImage);
    const auto data = KSystemClipboard::instance()->mimeData(QClipboard::Clipboard);
    QVERIFY(data);
    QCOMPARE(data->data(u"application/x-kde-suggestedfilename"_s), QByteArray("Capture_2.png"));
    QVERIFY(!QFile::exists(library.filePath(u"Capture_2.png"_s)));
}

void FilenameTest::testConcurrentAutosave_data()
{
    QTest::addColumn<QString>("nameTemplate");
    QTest::addColumn<QString>("first");
    QTest::addColumn<QString>("second");
    const auto seconds = QString::number(timestamp.toSecsSinceEpoch());
    QTest::newRow("timestamp") << u"<UnixTime>"_s << QString(seconds + u".png"_s) << QString(seconds + u"-1.png"_s);
    QTest::newRow("counter") << u"Shot_<#>"_s << u"Shot_1.png"_s << u"Shot_2.png"_s;
}

void FilenameTest::testConcurrentAutosave()
{
    QFETCH(QString, nameTemplate);
    QFETCH(QString, first);
    QFETCH(QString, second);
    QTemporaryDir library;
    QVERIFY(library.isValid());
    const bool peer = qEnvironmentVariableIsSet("SPECTACULAR_AUTOSAVE_TEST_PEER");
    const QDir directory(peer ? QDir::currentPath() : library.path());
    Settings::setImageSaveLocation(QUrl::fromLocalFile(directory.path()));
    Settings::setImageFilenameTemplate(nameTemplate);
    Settings::setPreferredImageFormat(u"png"_s);

    ExportManager::ExportTarget target;
    target.timestamp = timestamp;
    target.image = QImage(4, 4, QImage::Format_RGB32);
    target.image.fill(peer ? Qt::red : Qt::blue);
    QObject observer;
    QUrl saved;
    QUrl indexed;
    connect(mExportManager, &ExportManager::imageTargetExported, &observer, [&](ExportManager::Actions, const QUrl &url) {
        indexed = url;
    });
    connect(mExportManager, &ExportManager::imageExported, &observer, [&](ExportManager::Actions, const QUrl &url) {
        QCOMPARE(indexed, url);
        saved = url;
    });
    if (peer) {
        mExportManager->exportImage(target, ExportManager::Save);
        QCOMPARE(saved, QUrl::fromLocalFile(directory.filePath(first)));
        return;
    }

    // Run another real export after this process chooses a path but before it publishes.
    QProcess rival;
    auto environment = QProcessEnvironment::systemEnvironment();
    environment.insert(u"SPECTACULAR_AUTOSAVE_TEST_PEER"_s, u"1"_s);
    rival.setProcessEnvironment(environment);
    rival.setWorkingDirectory(directory.path());
    QStringList candidates;
    target.destinationAllowed = [&](const QUrl &url) {
        candidates.append(url.fileName());
        if (candidates.size() == 1) {
            rival.start(QCoreApplication::applicationFilePath(), {u"testConcurrentAutosave:"_s + QString::fromLatin1(QTest::currentDataTag())});
            return rival.waitForFinished() && rival.exitStatus() == QProcess::NormalExit && rival.exitCode() == 0;
        }
        return true;
    };
    mExportManager->exportImage(target, ExportManager::Save);
    const QByteArray rivalOutput = rival.readAllStandardOutput() + rival.readAllStandardError();
    QVERIFY2(rival.exitStatus() == QProcess::NormalExit && rival.exitCode() == 0, rivalOutput.constData());
    QCOMPARE(candidates, QStringList({first, second}));
    QCOMPARE(saved, QUrl::fromLocalFile(directory.filePath(second)));
    QCOMPARE(indexed, saved);
    QCOMPARE(QImage(directory.filePath(first)).pixelColor(0, 0), QColor(Qt::red));
    QCOMPARE(QImage(directory.filePath(second)).pixelColor(0, 0), QColor(Qt::blue));

    // Intentional saves still replace the named file.
    target.destinationAllowed = {};
    mExportManager->exportImage(target, ExportManager::Save, QUrl::fromLocalFile(directory.filePath(first)));
    QCOMPARE(QImage(directory.filePath(first)).pixelColor(0, 0), QColor(Qt::blue));
}

void FilenameTest::testFailedSaveWithSuccessfulCopy()
{
    QTemporaryDir library;
    QVERIFY(library.isValid());
    Settings::setImageSaveLocation(QUrl::fromLocalFile(library.path()));
    QFile blocker(library.filePath(u"not-a-directory"_s));
    QVERIFY(blocker.open(QIODevice::WriteOnly));
    blocker.close();
    ExportManager::ExportTarget target;
    target.image = QImage(4, 4, QImage::Format_RGB32);
    target.image.fill(Qt::blue);
    target.timestamp = timestamp;
    QSignalSpy failed(mExportManager, &ExportManager::imageTargetExportFailed);
    QSignalSpy completed(mExportManager, &ExportManager::imageTargetExported);
    QSignalSpy exported(mExportManager, &ExportManager::imageExported);
    const auto url = QUrl::fromLocalFile(blocker.fileName() + u"/blocked.png"_s);
    mExportManager->exportImage(target, ExportManager::Save | ExportManager::CopyImage, url);
    QCOMPARE(failed.count(), 1);
    QCOMPARE(completed.count(), 0);
    QCOMPARE(exported.count(), 1);
    QVERIFY(exported.first().at(1).toUrl().isEmpty());
    const auto *data = KSystemClipboard::instance()->mimeData(QClipboard::Clipboard);
    QVERIFY(data && data->hasImage());
    QCOMPARE(qvariant_cast<QImage>(data->imageData()).pixelColor(0, 0), QColor(Qt::blue));
}

void FilenameTest::testHistorySaveAsSuggestsCopy()
{
    QTemporaryDir library;
    QVERIFY(library.isValid());
    Settings::setPreferredImageFormat(u"png"_s);
    ExportManager::ExportTarget history;
    history.image = QImage(4, 4, QImage::Format_RGB32);
    history.image.fill(Qt::red);
    history.saveUrl = QUrl::fromLocalFile(library.filePath(u"original.png"_s));
    QVERIFY(history.image.save(history.saveUrl.toLocalFile()));
    QVERIFY(history.image.save(library.filePath(u"original-copy.png"_s)));
    mExportManager->exportImage(history, ExportManager::SaveAs);
    auto *dialog = qobject_cast<QFileDialog *>(QApplication::activeModalWidget());
    QVERIFY(dialog);
    const auto selected = dialog->selectedUrls();
    dialog->reject();
    QCOMPARE(selected, QList<QUrl>{QUrl::fromLocalFile(library.filePath(u"original-copy-1.png"_s))});
}

QTEST_MAIN(FilenameTest)

#include "FilenameTest.moc"
