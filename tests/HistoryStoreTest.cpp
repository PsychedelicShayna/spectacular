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
    void competingAddsAndForgetKeepFreshRecords();
    void staleTrashCannotRemoveAReplacementEntry();
    void stalePruneCannotResurrectForgottenEntries();
    void competingCanonicalUrlsReuseTheFreshId();
    void loadedAliasesAreDeduplicated();
    void savingToTheSameUrlRefreshesThumbnails();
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
    void indexCorruptedWhileRunningIsNeverOverwritten();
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

void HistoryStoreTest::competingAddsAndForgetKeepFreshRecords()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    HistoryStore first(root.path());
    HistoryStore second(root.path());
    const auto added = first.addFile(HistoryRecord::Origin::Capture,
                                     QUrl::fromLocalFile(writeImage(root.filePath(u"first.png"_s), Qt::red)),
                                     {},
                                     QDateTime::fromMSecsSinceEpoch(1000));
    const auto competing = second.addFile(HistoryRecord::Origin::Capture,
                                          QUrl::fromLocalFile(writeImage(root.filePath(u"second.png"_s), Qt::blue)),
                                          {},
                                          QDateTime::fromMSecsSinceEpoch(2000));
    QVERIFY(added && competing);
    QCOMPARE(second.model()->rowCount(), 2);
    QVERIFY(second.findById(added->id));

    first.model()->forget(0);
    QCOMPARE(first.model()->rowCount(), 1);
    QCOMPARE(first.model()->currentUrl(), competing->url);
    QVERIFY(QFileInfo::exists(added->url.toLocalFile()));

    const auto third = second.addFile(HistoryRecord::Origin::Capture,
                                      QUrl::fromLocalFile(writeImage(root.filePath(u"third.png"_s), Qt::green)),
                                      {},
                                      QDateTime::fromMSecsSinceEpoch(3000));
    QVERIFY(third);
    QCOMPARE(second.model()->currentUrl(), competing->url);
    QCOMPARE(second.model()->currentIndex(), 1);
    QVERIFY(!second.findById(added->id));

    HistoryStore reloaded(root.path());
    QCOMPARE(reloaded.records().size(), 2);
    QCOMPARE(reloaded.records().at(0).id, third->id);
    QCOMPARE(reloaded.records().at(1).id, competing->id);
}

void HistoryStoreTest::staleTrashCannotRemoveAReplacementEntry()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    const QString path = writeImage(root.filePath(u"capture.png"_s), Qt::red);
    const QUrl url = QUrl::fromLocalFile(path);
    HistoryStore first(root.path());
    const auto original = first.addFile(HistoryRecord::Origin::Capture, url, {});
    QVERIFY(original);
    HistoryStore stale(root.path());
    QVERIFY(first.forget(original->id));
    const auto replacement = first.addFile(HistoryRecord::Origin::Capture, url, {});
    QVERIFY(replacement);
    QVERIFY(replacement->id != original->id);

    QVERIFY(stale.model()->recordAt(0));
    QVERIFY(!stale.moveToTrash(stale.model()->recordAt(0)->id));
    QVERIFY(QFileInfo::exists(path));
    QCOMPARE(stale.model()->rowCount(), 1);
    QCOMPARE(stale.model()->recordAt(0)->id, replacement->id);

    const auto competing = first.addFile(HistoryRecord::Origin::Capture,
                                         QUrl::fromLocalFile(writeImage(root.filePath(u"other.png"_s), Qt::blue)),
                                         {});
    QVERIFY(competing);
    stale.model()->moveToTrash(0);
    QVERIFY(!QFileInfo::exists(path));
    QCOMPARE(stale.model()->rowCount(), 1);
    QCOMPARE(stale.model()->currentUrl(), competing->url);
    HistoryStore reloaded(root.path());
    QCOMPARE(reloaded.records().size(), 1);
    QCOMPARE(reloaded.records().constFirst().id, competing->id);
}

void HistoryStoreTest::stalePruneCannotResurrectForgottenEntries()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    HistoryStore first(root.path());
    const auto forgotten = first.addFile(HistoryRecord::Origin::Capture,
                                         QUrl::fromLocalFile(writeImage(root.filePath(u"forgotten.png"_s), Qt::red)),
                                         {});
    const auto missing = first.addFile(HistoryRecord::Origin::Capture,
                                       QUrl::fromLocalFile(writeImage(root.filePath(u"missing.png"_s), Qt::blue)),
                                       {});
    QVERIFY(forgotten && missing);
    HistoryStore stale(root.path());
    QVERIFY(first.forget(forgotten->id));
    const auto competing = first.addFile(HistoryRecord::Origin::Capture,
                                         QUrl::fromLocalFile(writeImage(root.filePath(u"other.png"_s), Qt::green)),
                                         {});
    QVERIFY(competing);
    QVERIFY(QFile::remove(missing->url.toLocalFile()));
    stale.pruneMissing();
    QCOMPARE(stale.model()->rowCount(), 1);
    QCOMPARE(stale.model()->currentUrl(), competing->url);
    HistoryStore reloaded(root.path());
    QCOMPARE(reloaded.records().size(), 1);
    QCOMPARE(reloaded.records().constFirst().id, competing->id);
}

void HistoryStoreTest::competingCanonicalUrlsReuseTheFreshId()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    Settings::setIncludeNonCaptureHistory(true);
    const auto path = writeImage(root.filePath(u"shared.png"_s), Qt::green);
    const auto canonical = QUrl::fromLocalFile(path);
    const auto alias = QUrl::fromLocalFile(QFileInfo(path).absolutePath() + u"/./shared.png"_s);
    HistoryStore first(root.path());
    HistoryStore second(root.path());
    const auto added = first.addFile(HistoryRecord::Origin::OpenedFile, canonical, u"Original"_s);
    QVERIFY(added);
    const auto duplicate = second.addFile(HistoryRecord::Origin::OpenedFile, alias, u"Duplicate"_s);
    QVERIFY(duplicate);
    QCOMPARE(duplicate->id, added->id);
    QCOMPARE(duplicate->title, added->title);
    QCOMPARE(second.model()->currentUrl(), canonical);
    QCOMPARE(second.model()->rowCount(), 1);
    QCOMPARE(readIndex(root.path()).value(u"entries"_s).toArray().size(), 1);
}

void HistoryStoreTest::loadedAliasesAreDeduplicated()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    const auto path = writeImage(root.filePath(u"shared.png"_s), Qt::red);
    const auto canonical = QUrl::fromLocalFile(path);
    QString newestId;
    {
        HistoryStore store(root.path());
        const auto added = store.addFile(HistoryRecord::Origin::Capture, canonical, {}, QDateTime::fromMSecsSinceEpoch(2000));
        QVERIFY(added);
        newestId = added->id;
    }

    auto index = readIndex(root.path());
    const auto existing = index.value(u"entries"_s).toArray().at(0).toObject();
    auto newest = existing;
    newest[u"url"_s] = QUrl::fromLocalFile(QFileInfo(path).absolutePath() + u"/./shared.png"_s).toString();
    auto older = existing;
    older[u"id"_s] = u"older"_s;
    older[u"timestamp"_s] = QDateTime::fromMSecsSinceEpoch(1000).toUTC().toString(Qt::ISODateWithMs);
    index[u"entries"_s] = QJsonArray{newest, older};
    QFile file(root.filePath(u"history/index.json"_s));
    QVERIFY(file.open(QIODevice::WriteOnly));
    const auto bytes = QJsonDocument(index).toJson();
    QCOMPARE(file.write(bytes), bytes.size());
    file.close();

    HistoryStore reloaded(root.path());
    QCOMPARE(reloaded.model()->rowCount(), 1);
    QCOMPARE(reloaded.model()->recordAt(0)->id, newestId);
    QCOMPARE(reloaded.model()->currentUrl(), canonical);
    QCOMPARE(readIndex(root.path()).value(u"entries"_s).toArray().size(), 1);
}

void HistoryStoreTest::savingToTheSameUrlRefreshesThumbnails()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    Settings::setIncludeNonCaptureHistory(true);
    const QString path = writeImage(root.filePath(u"capture.png"_s), Qt::red);
    const QUrl url = QUrl::fromLocalFile(path);
    HistoryStore store(root.path());
    const auto original = store.addFile(HistoryRecord::Origin::OpenedFile, url, {});
    QVERIFY(original);
    QSignalSpy resets(store.model(), &QAbstractItemModel::modelReset);

    QCOMPARE(writeImage(path, Qt::blue), path);
    const auto saved = store.addFile(HistoryRecord::Origin::OpenedFile, url, {});
    QVERIFY(saved);
    QCOMPARE(saved->id, original->id);
    QCOMPARE(saved->timestamp, original->timestamp);
    QCOMPARE(resets.size(), 1);
    QCOMPARE(store.model()->rowCount(), 1);
    QCOMPARE(store.model()->currentUrl(), url);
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
    const auto original = store.addFile(HistoryRecord::Origin::Capture, QUrl::fromLocalFile(path), {});
    QVERIFY(original);
    const QString indexPath = root.filePath(u"history/index.json"_s);
    const auto before = readIndex(root.path());
    QVERIFY(QFile::setPermissions(indexPath, QFile::ReadOwner));
    QSignalSpy errors(&store, &HistoryStore::errorMessage);
    const QString second = writeImage(root.filePath(u"second.png"_s), Qt::blue);
    const auto added = store.addFile(HistoryRecord::Origin::Capture, QUrl::fromLocalFile(second), {});
    QVERIFY(QFile::setPermissions(indexPath, QFile::ReadOwner | QFile::WriteOwner));
    QVERIFY(!added);
    QCOMPARE(errors.size(), 1);
    QCOMPARE(store.model()->rowCount(), 1);
    QCOMPARE(store.model()->currentUrl(), original->url);
    QCOMPARE(readIndex(root.path()), before);
    QVERIFY(QFileInfo::exists(second));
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

void HistoryStoreTest::indexCorruptedWhileRunningIsNeverOverwritten()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    const QString path = writeImage(root.filePath(u"capture.png"_s), Qt::red);
    HistoryStore store(root.path());
    const auto original = store.addFile(HistoryRecord::Origin::Capture, QUrl::fromLocalFile(path), {});
    QVERIFY(original);
    QFile index(root.filePath(u"history/index.json"_s));
    QVERIFY(index.open(QIODevice::WriteOnly));
    const QByteArray corrupt("{ definitely not json");
    QCOMPARE(index.write(corrupt), corrupt.size());
    index.close();

    QVERIFY(!store.moveToTrash(original->id));
    QVERIFY(!store.forget(original->id));
    QVERIFY(QFileInfo::exists(path));
    QCOMPARE(store.model()->rowCount(), 1);
    QVERIFY(index.open(QIODevice::ReadOnly));
    QCOMPARE(index.readAll(), corrupt);
}

QTEST_GUILESS_MAIN(HistoryStoreTest)
#include "HistoryStoreTest.moc"
