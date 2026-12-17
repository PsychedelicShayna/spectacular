/*
 *  SPDX-License-Identifier: GPL-2.0-only OR LGPL-2.0-only OR LicenseRef-KDE-Accepted-GPL
 */

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QTemporaryDir>
#include <QSignalSpy>
#include <QTest>
#include <QUuid>

#include "ExportManager.h"
#include "ImageMetaData.h"

using namespace Qt::StringLiterals;

class FilenameTest : public QObject
{
    Q_OBJECT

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
};

void FilenameTest::initTestCase()
{
    mExportManager = ExportManager::instance();
    timestamp = QDateTime::fromString(u"2019-03-22T20:43:25Z"_s, Qt::ISODate);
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
}

void FilenameTest::testNumbering()
{
    QString BaseName = u"spectacle_test_" + QUuid::createUuid().toString();
    QCOMPARE(mExportManager->formattedFilename(BaseName + u"_<#>"_s), BaseName + u"_1"_s);
    QCOMPARE(mExportManager->formattedFilename(BaseName + u"_<##>"_s), BaseName + u"_01"_s);
    QCOMPARE(mExportManager->formattedFilename(BaseName + u"_<###>"_s), BaseName + u"_001"_s);
    QCOMPARE(mExportManager->formattedFilename(BaseName + u"_<####>"_s), BaseName + u"_0001"_s);
    QCOMPARE(mExportManager->formattedFilename(BaseName + u"_<#>_<##>_<###>"_s), BaseName + u"_1_01_001"_s);

    const auto saveLocation = Settings::imageSaveLocation();
    QFile file(QDir(mExportManager->defaultSaveLocation()).filePath(BaseName + u"_3.png"_s));
    file.open(QIODevice::WriteOnly);
    file.close();
    QCOMPARE(mExportManager->formattedFilename(BaseName + u"_<#>"_s, {}, {}, saveLocation), BaseName + u"_4"_s);
    file.remove();
    file.setFileName(QDir(mExportManager->defaultSaveLocation()).filePath(BaseName + u"_0008"_s));
    file.open(QIODevice::WriteOnly);
    file.close();
    QCOMPARE(mExportManager->formattedFilename(BaseName + u"_<####>"_s, {}, {}, saveLocation), BaseName + u"_0009"_s);
    file.remove();
    file.setFileName(QDir(mExportManager->defaultSaveLocation()).filePath(BaseName + u"_7_07_007"_s));
    file.open(QIODevice::WriteOnly);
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
    QTest::newRow("unrelated names are ignored") << u"2113_other_2026-12-01_10-00-00.png"_s << flamesnip << QString() << u"1_flamesnip_"_s;
    QTest::newRow("title before counter, title present") << u"Editor_2113.png"_s << u"<title>_<#>"_s << u"Editor"_s << u"Editor_2114"_s;
    QTest::newRow("title before counter, title absent") << u"2113.png"_s << u"<title>_<#>"_s << QString() << u"2114"_s;
    QTest::newRow("month names and padding") << u"0041_Mar_x.png"_s << u"<####>_<MMM>_x"_s << QString() << u"0042_"_s;
    QTest::newRow("counter right after a compact date") << u"20252113.png"_s << u"<yyyy><#>"_s << QString() << u"20262114"_s;
    QTest::newRow("counter right before a compact date") << u"21132025.png"_s << u"<#><yyyy>"_s << QString() << u"21142026"_s;
    QTest::newRow("counter between date and time") << u"20251201211310.png"_s << u"<yyyy><MM><dd><#><HH>"_s << QString() << u"202612172114"_s;
    QTest::newRow("counter before short milliseconds") << u"2113_1.png"_s << u"<#>_<zz>"_s << QString() << u"2114_"_s;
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

QTEST_GUILESS_MAIN(FilenameTest)

#include "FilenameTest.moc"
