/*
 * SPDX-FileCopyrightText: 2026 Alexandra Shayna Kömmerling
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#include "HistoryStore.h"
#include "settings.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>
#include <QUuid>

using namespace Qt::StringLiterals;

class HistoryStoreTest : public QObject
{
    Q_OBJECT

private:
    static QString writeImage(const QString &path, const QColor &color)
    {
        QImage image(6, 4, QImage::Format_ARGB32_Premultiplied);
        image.fill(color);
        QDir().mkpath(QFileInfo(path).absolutePath());
        return image.save(path, "PNG") ? QFileInfo(path).canonicalFilePath() : QString();
    }

    static QByteArray hashOf(const QString &path)
    {
        QFile file(path);
        if (!file.open(QIODevice::ReadOnly)) {
            return {};
        }
        return QCryptographicHash::hash(file.readAll(), QCryptographicHash::Sha256);
    }

    static QJsonObject readIndex(const QString &root)
    {
        QFile file(QDir(root).filePath(u"history/index.json"_s));
        if (!file.open(QIODevice::ReadOnly)) {
            return {};
        }
        return QJsonDocument::fromJson(file.readAll()).object();
    }

private Q_SLOTS:
    void init();
    void filesPersistNewestFirstWithoutDuplicates();
    void nonCaptureOriginsAreFilteredWithoutDeletion();
    void captureWrittenOverIndexedFileReplacesItsEntry();
    void missingFilesArePrunedOnLoad();
    void externalDeletionIsPrunedWhileRunning();
    void forgetKeepsTheFile();
    void moveToTrashRemovesFileAndEntry();
    void failedTrashKeepsTheEntry();
    void selectionFollowsItsEntryAcrossChanges();
    void migratesManagedVersion1FilesIntoTheLibrary();
    void unmovableSourcesKeepTheirUrls();
    void failedMigrationKeepsVersion1Untouched();
    void failedIndexCommitDoesNotPublish();
    void corruptIndexIsNeverOverwritten();
};

void HistoryStoreTest::init()
{
    Settings::setIncludeNonCaptureHistory(false);
}

void HistoryStoreTest::filesPersistNewestFirstWithoutDuplicates()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    const QString first = writeImage(root.filePath(u"library/first.png"_s), Qt::red);
    const QString second = writeImage(root.filePath(u"library/second.png"_s), Qt::blue);

    QString firstId;
    QString secondId;
    {
        HistoryStore store(root.path());
        const auto firstRecord = store.addFile(HistoryRecord::Origin::Capture, QUrl::fromLocalFile(first), {}, QDateTime::fromMSecsSinceEpoch(1000));
        const auto secondRecord = store.addFile(HistoryRecord::Origin::Capture, QUrl::fromLocalFile(second), {}, QDateTime::fromMSecsSinceEpoch(2000));
        QVERIFY(firstRecord);
        QVERIFY(secondRecord);
        firstId = firstRecord->id;
        secondId = secondRecord->id;
        QCOMPARE(firstRecord->title, u"first.png"_s);

        const auto again = store.addFile(HistoryRecord::Origin::Capture, QUrl::fromLocalFile(first), {});
        QVERIFY(again);
        QCOMPARE(again->id, firstId);
        QCOMPARE(store.model()->rowCount(), 2);
    }

    HistoryStore reloaded(root.path());
    QCOMPARE(reloaded.records().size(), 2);
    QCOMPARE(reloaded.records().at(0).id, secondId);
    QCOMPARE(reloaded.records().at(1).url, QUrl::fromLocalFile(first));
    QCOMPARE(readIndex(root.path()).value(u"version"_s).toInt(), 2);
    QVERIFY(!QFileInfo::exists(root.filePath(u"history/files"_s)));
}

void HistoryStoreTest::nonCaptureOriginsAreFilteredWithoutDeletion()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    const QString path = writeImage(root.filePath(u"opened.png"_s), Qt::green);

    HistoryStore store(root.path());
    QVERIFY(store.addFile(HistoryRecord::Origin::OpenedFile, QUrl::fromLocalFile(path), u"Opened"_s));
    QCOMPARE(store.records().size(), 1);
    QCOMPARE(store.model()->rowCount(), 0);

    Settings::setIncludeNonCaptureHistory(true);
    QCOMPARE(store.model()->rowCount(), 1);
    Settings::setIncludeNonCaptureHistory(false);
    QCOMPARE(store.model()->rowCount(), 0);
    QCOMPARE(store.records().size(), 1);
}

void HistoryStoreTest::captureWrittenOverIndexedFileReplacesItsEntry()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    const QString opened = writeImage(root.filePath(u"shared.png"_s), Qt::green);
    const QString other = writeImage(root.filePath(u"other.png"_s), Qt::blue);
    HistoryStore store(root.path());
    const auto openedRecord = store.addFile(HistoryRecord::Origin::OpenedFile, QUrl::fromLocalFile(opened), {}, QDateTime::fromMSecsSinceEpoch(1000));
    QVERIFY(openedRecord);
    QVERIFY(store.addFile(HistoryRecord::Origin::Capture, QUrl::fromLocalFile(other), {}, QDateTime::fromMSecsSinceEpoch(2000)));
    QCOMPARE(store.model()->rowCount(), 1); // the opened file is filtered out

    // A new capture saved to the opened file's path (`-r -o shared.png`) is a capture now.
    const auto captured = QDateTime::fromMSecsSinceEpoch(3000);
    const auto replaced = store.addFile(HistoryRecord::Origin::Capture, QUrl::fromLocalFile(opened), {}, captured);
    QVERIFY(replaced);
    QCOMPARE(replaced->id, openedRecord->id);
    QCOMPARE(store.records().size(), 2);
    QCOMPARE(store.records().at(0).id, openedRecord->id);
    QCOMPARE(store.records().at(0).origin, HistoryRecord::Origin::Capture);
    QCOMPARE(store.records().at(0).timestamp, captured);
    QCOMPARE(store.model()->rowCount(), 2);

    // Saving the same capture again keeps its entry where it is.
    QVERIFY(store.addFile(HistoryRecord::Origin::Capture, QUrl::fromLocalFile(other), {}, QDateTime::fromMSecsSinceEpoch(2000)));
    QCOMPARE(store.records().at(0).id, openedRecord->id);
}

void HistoryStoreTest::missingFilesArePrunedOnLoad()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    const QString kept = writeImage(root.filePath(u"kept.png"_s), Qt::yellow);
    const QString gone = writeImage(root.filePath(u"gone.png"_s), Qt::cyan);
    {
        HistoryStore store(root.path());
        QVERIFY(store.addFile(HistoryRecord::Origin::Capture, QUrl::fromLocalFile(kept), {}));
        QVERIFY(store.addFile(HistoryRecord::Origin::Capture, QUrl::fromLocalFile(gone), {}));
    }
    QVERIFY(QFile::remove(gone));

    HistoryStore reloaded(root.path());
    QCOMPARE(reloaded.records().size(), 1);
    QCOMPARE(reloaded.records().constFirst().url, QUrl::fromLocalFile(kept));
    QCOMPARE(readIndex(root.path()).value(u"entries"_s).toArray().size(), 1);
}

void HistoryStoreTest::externalDeletionIsPrunedWhileRunning()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    const QString path = writeImage(root.filePath(u"library/capture.png"_s), Qt::magenta);
    HistoryStore store(root.path());
    QVERIFY(store.addFile(HistoryRecord::Origin::Capture, QUrl::fromLocalFile(path), {}));
    QCOMPARE(store.model()->rowCount(), 1);

    QVERIFY(QFile::remove(path));
    QTRY_COMPARE(store.model()->rowCount(), 0);
    QVERIFY(store.records().isEmpty());
}

void HistoryStoreTest::forgetKeepsTheFile()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    const QString path = writeImage(root.filePath(u"capture.png"_s), Qt::black);
    HistoryStore store(root.path());
    QVERIFY(store.addFile(HistoryRecord::Origin::Capture, QUrl::fromLocalFile(path), {}));

    store.model()->forget(0);
    QCOMPARE(store.model()->rowCount(), 0);
    QVERIFY(QFileInfo::exists(path));
}

void HistoryStoreTest::moveToTrashRemovesFileAndEntry()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    const QString path = writeImage(root.filePath(u"capture.png"_s), Qt::darkRed);
    HistoryStore store(root.path());
    QVERIFY(store.addFile(HistoryRecord::Origin::Capture, QUrl::fromLocalFile(path), {}));

    store.model()->moveToTrash(0);
    QVERIFY(!QFileInfo::exists(path));
    QCOMPARE(store.model()->rowCount(), 0);
}

void HistoryStoreTest::failedTrashKeepsTheEntry()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    const QString directory = root.filePath(u"locked"_s);
    const QString path = writeImage(QDir(directory).filePath(u"capture.png"_s), Qt::darkBlue);
    HistoryStore store(root.path());
    QVERIFY(store.addFile(HistoryRecord::Origin::Capture, QUrl::fromLocalFile(path), {}));
    QSignalSpy errors(&store, &HistoryStore::errorMessage);

    // A file in a read-only directory cannot be moved anywhere.
    QVERIFY(QFile::setPermissions(directory, QFile::ReadOwner | QFile::ExeOwner));
    store.model()->moveToTrash(0);
    QFile::setPermissions(directory, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);

    QVERIFY(QFileInfo::exists(path));
    QCOMPARE(store.model()->rowCount(), 1);
    QCOMPARE(errors.size(), 1);
}

void HistoryStoreTest::selectionFollowsItsEntryAcrossChanges()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    const QString first = writeImage(root.filePath(u"first.png"_s), Qt::red);
    const QString second = writeImage(root.filePath(u"second.png"_s), Qt::blue);
    HistoryStore store(root.path());
    QVERIFY(store.addFile(HistoryRecord::Origin::Capture, QUrl::fromLocalFile(first), {}));
    QCOMPARE(store.model()->currentUrl(), QUrl::fromLocalFile(first));

    QVERIFY(store.addFile(HistoryRecord::Origin::Capture, QUrl::fromLocalFile(second), {}));
    QCOMPARE(store.model()->currentIndex(), 1);
    QCOMPARE(store.model()->currentUrl(), QUrl::fromLocalFile(first));

    store.model()->forget(1);
    QCOMPARE(store.model()->currentUrl(), QUrl::fromLocalFile(second));
    store.model()->forget(0);
    QCOMPARE(store.model()->rowCount(), 0);
    QCOMPARE(store.model()->currentIndex(), -1);
}

void HistoryStoreTest::migratesManagedVersion1FilesIntoTheLibrary()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    const QString library = root.filePath(u"Pictures"_s);
    QVERIFY(QDir().mkpath(library));
    QVERIFY(!writeImage(QDir(library).filePath(u"2113_flamesnip_2026-12-01_10-00-00.png"_s), Qt::gray).isEmpty());
    Settings::setImageSaveLocation(QUrl::fromLocalFile(library));
    Settings::setImageFilenameTemplate(u"<#>_flamesnip_<yyyy>-<MM>-<dd>_<HH>-<mm>-<ss>"_s);

    const QString files = root.filePath(u"history/files"_s);
    const QString olderId = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const QString newerId = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const QString strayId = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const QString older = writeImage(QDir(files).filePath(olderId + u".png"_s), Qt::red);
    const QString newer = writeImage(QDir(files).filePath(newerId + u".png"_s), Qt::blue);
    // Marked managed, but not one of the copies version 1 wrote: it must never be moved.
    const QString stray = writeImage(root.filePath(u"elsewhere/"_s + strayId + u".png"_s), Qt::green);
    const QString opened = writeImage(root.filePath(u"opened.png"_s), Qt::yellow);
    const QByteArray olderHash = hashOf(older);
    const QByteArray newerHash = hashOf(newer);

    auto entry = [](const QString &id, const QString &path, const QString &origin, const QString &time, bool managed) {
        return QJsonObject{{u"id"_s, id},
                           {u"url"_s, QUrl::fromLocalFile(path).toString()},
                           {u"origin"_s, origin},
                           {u"timestamp"_s, time},
                           {u"title"_s, u"Capture"_s},
                           {u"managed"_s, managed}};
    };
    const QJsonArray records{
        entry(newerId, newer, u"Capture"_s, u"2026-08-03T10:00:02.000Z"_s, true),
        entry(strayId, stray, u"Capture"_s, u"2026-08-03T10:00:01.500Z"_s, true),
        entry(u"opened"_s, opened, u"OpenedFile"_s, u"2026-08-03T10:00:01.000Z"_s, false),
        entry(olderId, older, u"Capture"_s, u"2026-08-03T10:00:00.000Z"_s, true),
    };
    QFile index(root.filePath(u"history/index.json"_s));
    QVERIFY(index.open(QIODevice::WriteOnly));
    index.write(QJsonDocument(QJsonObject{{u"version"_s, 1}, {u"records"_s, records}}).toJson());
    index.close();

    HistoryStore store(root.path());
    QVERIFY(store.initializationError().isEmpty());
    QCOMPARE(store.records().size(), 4);

    const auto migratedOlder = store.findById(olderId);
    const auto migratedNewer = store.findById(newerId);
    QVERIFY(migratedOlder && migratedNewer);
    // Oldest first continues the existing <#> sequence.
    QVERIFY2(migratedOlder->url.fileName().startsWith(u"2114_flamesnip_2026-08-03_"_s), qPrintable(migratedOlder->url.fileName()));
    QVERIFY2(migratedNewer->url.fileName().startsWith(u"2115_flamesnip_2026-08-03_"_s), qPrintable(migratedNewer->url.fileName()));
    QCOMPARE(QFileInfo(migratedOlder->url.toLocalFile()).absolutePath(), QFileInfo(library).canonicalFilePath());
    QCOMPARE(hashOf(migratedOlder->url.toLocalFile()), olderHash);
    QCOMPARE(hashOf(migratedNewer->url.toLocalFile()), newerHash);
    QCOMPARE(migratedOlder->timestamp, QDateTime::fromString(u"2026-08-03T10:00:00.000Z"_s, Qt::ISODateWithMs));

    QCOMPARE(store.findById(strayId)->url, QUrl::fromLocalFile(stray));
    QVERIFY(QFileInfo::exists(stray));
    QCOMPARE(store.findById(u"opened"_s)->url, QUrl::fromLocalFile(opened));
    QVERIFY(!QFileInfo::exists(older));
    QVERIFY(!QFileInfo::exists(files));

    const auto saved = readIndex(root.path());
    QCOMPARE(saved.value(u"version"_s).toInt(), 2);
    QCOMPARE(saved.value(u"entries"_s).toArray().size(), 4);

    HistoryStore reloaded(root.path());
    QCOMPARE(reloaded.findById(olderId)->url, migratedOlder->url);
}

void HistoryStoreTest::failedMigrationKeepsVersion1Untouched()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    const QString library = root.filePath(u"Pictures"_s);
    Settings::setImageSaveLocation(QUrl::fromLocalFile(library));
    Settings::setImageFilenameTemplate(u"Screenshot_<yyyy><MM><dd>_<HH><mm><ss>"_s);

    const QString id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const QString source = writeImage(root.filePath(u"history/files/"_s + id + u".png"_s), Qt::red);
    const QJsonArray records{QJsonObject{{u"id"_s, id},
                                         {u"url"_s, QUrl::fromLocalFile(source).toString()},
                                         {u"origin"_s, u"Capture"_s},
                                         {u"timestamp"_s, u"2026-08-03T10:00:00.000Z"_s},
                                         {u"title"_s, u"Capture"_s},
                                         {u"managed"_s, true}}};
    const QString historyDir = root.filePath(u"history"_s);
    QFile index(QDir(historyDir).filePath(u"index.json"_s));
    QVERIFY(index.open(QIODevice::WriteOnly));
    const QByteArray version1 = QJsonDocument(QJsonObject{{u"version"_s, 1}, {u"records"_s, records}}).toJson();
    index.write(version1);
    index.close();

    // The index cannot be replaced: the migration must leave everything as it was.
    QVERIFY(QFile::setPermissions(historyDir, QFile::ReadOwner | QFile::ExeOwner));
    HistoryStore store(root.path());
    QFile::setPermissions(historyDir, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);

    QVERIFY(!store.initializationError().isEmpty());
    QCOMPARE(store.records().constFirst().url, QUrl::fromLocalFile(source));
    QVERIFY(QFileInfo::exists(source));
    QCOMPARE(QDir(library).entryList(QDir::Files).size(), 0);
    QVERIFY(index.open(QIODevice::ReadOnly));
    QCOMPARE(index.readAll(), version1);
}

void HistoryStoreTest::unmovableSourcesKeepTheirUrls()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    const QString library = root.filePath(u"Pictures"_s);
    Settings::setImageSaveLocation(QUrl::fromLocalFile(library));
    Settings::setImageFilenameTemplate(u"Screenshot_<yyyy><MM><dd>_<HH><mm><ss>"_s);

    const QString id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const QString files = root.filePath(u"history/files"_s);
    const QString source = writeImage(QDir(files).filePath(id + u".png"_s), Qt::red);
    const QJsonArray records{QJsonObject{{u"id"_s, id},
                                         {u"url"_s, QUrl::fromLocalFile(source).toString()},
                                         {u"origin"_s, u"Capture"_s},
                                         {u"timestamp"_s, u"2026-08-03T10:00:00.000Z"_s},
                                         {u"title"_s, u"Capture"_s},
                                         {u"managed"_s, true}}};
    QFile index(root.filePath(u"history/index.json"_s));
    QVERIFY(index.open(QIODevice::WriteOnly));
    index.write(QJsonDocument(QJsonObject{{u"version"_s, 1}, {u"records"_s, records}}).toJson());
    index.close();

    // The index can be rewritten, but the old copies cannot be removed from files/.
    QVERIFY(QFile::setPermissions(files, QFile::ReadOwner | QFile::ExeOwner));
    HistoryStore store(root.path());
    QFile::setPermissions(files, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);

    QCOMPARE(store.records().constFirst().url, QUrl::fromLocalFile(source));
    QVERIFY(QFileInfo::exists(source));
    QCOMPARE(QDir(library).entryList(QDir::Files).size(), 0);
    QCOMPARE(readIndex(root.path()).value(u"version"_s).toInt(), 2);
}

void HistoryStoreTest::failedIndexCommitDoesNotPublish()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    const QString path = writeImage(root.filePath(u"capture.png"_s), Qt::magenta);
    HistoryStore store(root.path());
    QVERIFY(QDir().mkpath(root.filePath(u"history/index.json"_s)));
    QSignalSpy errors(&store, &HistoryStore::errorMessage);
    QVERIFY(!store.addFile(HistoryRecord::Origin::Capture, QUrl::fromLocalFile(path), {}));
    QCOMPARE(errors.size(), 1);
    QVERIFY(store.records().isEmpty());
    QVERIFY(QFileInfo::exists(path));
}

void HistoryStoreTest::corruptIndexIsNeverOverwritten()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    const QString historyPath = root.filePath(u"history"_s);
    QVERIFY(QDir().mkpath(historyPath));
    QFile index(QDir(historyPath).filePath(u"index.json"_s));
    QVERIFY(index.open(QIODevice::WriteOnly));
    const QByteArray corrupt("{ definitely not json");
    QCOMPARE(index.write(corrupt), corrupt.size());
    index.close();

    HistoryStore store(root.path());
    QVERIFY(!store.initializationError().isEmpty());
    const QString path = writeImage(root.filePath(u"external.png"_s), Qt::black);
    QVERIFY(!store.addFile(HistoryRecord::Origin::OpenedFile, QUrl::fromLocalFile(path), u"No overwrite"_s));

    QVERIFY(index.open(QIODevice::ReadOnly));
    QCOMPARE(index.readAll(), corrupt);
}

QTEST_GUILESS_MAIN(HistoryStoreTest)
#include "HistoryStoreTest.moc"
