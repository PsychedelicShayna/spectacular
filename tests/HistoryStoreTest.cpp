/*
 * SPDX-FileCopyrightText: 2026 Alexandra Shayna Kömmerling
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#include "HistoryStore.h"
#include "ImageMetaData.h"
#include "settings.h"

#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QImage>
#include <QImageWriter>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLockFile>
#include <QSaveFile>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <QUuid>

#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>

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

    static QString writeLegacyCapture(const QTemporaryDir &root, const QString &id, const QColor &color)
    {
        const QString path = writeImage(root.filePath(u"history/files/"_s + id + u".png"_s), color);
        const QJsonObject entry{{u"id"_s, id},
                                {u"url"_s, QUrl::fromLocalFile(path).toString()},
                                {u"origin"_s, u"Capture"_s},
                                {u"timestamp"_s, u"2026-08-03T10:00:00.000Z"_s},
                                {u"title"_s, u"Capture"_s},
                                {u"managed"_s, true}};
        QFile index(root.filePath(u"history/index.json"_s));
        const auto json = QJsonDocument(QJsonObject{{u"version"_s, 1}, {u"records"_s, QJsonArray{entry}}}).toJson();
        if (!index.open(QIODevice::WriteOnly) || index.write(json) != json.size()) {
            return {};
        }
        return path;
    }

    static QByteArray migrationJournal(const QString &id, const QString &target, const QString &source)
    {
        const auto dir = QFile::encodeName(QFileInfo(target).absolutePath());
        struct stat file, parent;
        struct statvfs volume;
        if (::stat(QFile::encodeName(target).constData(), &file) || ::stat(dir.constData(), &parent) || ::statvfs(dir.constData(), &volume)) {
            return {};
        }
        const auto sourceDir = QFile::encodeName(QFileInfo(source).absolutePath());
        struct stat original, sourceParent;
        struct statvfs sourceVolume;
        if (::stat(QFile::encodeName(source).constData(), &original) || ::stat(sourceDir.constData(), &sourceParent)
            || ::statvfs(sourceDir.constData(), &sourceVolume)) {
            return {};
        }
        const QJsonObject intent{{u"url"_s, QUrl::fromLocalFile(target).toString(QUrl::FullyEncoded)},
                                 {u"volume"_s, QString(QString::number(volume.f_fsid, 16) + u':' + QString::number(parent.st_ino, 16))},
                                 {u"sourceInode"_s, QString::number(original.st_ino, 16)},
                                 {u"sourceVolume"_s, QString(QString::number(sourceVolume.f_fsid, 16) + u':' + QString::number(sourceParent.st_ino, 16))},
                                 {u"inode"_s, QString::number(file.st_ino, 16)}};
        return QJsonDocument(QJsonObject{{id, intent}}).toJson();
    }

    static bool writeLegacyAutoSave(const QString &path, const QString &source)
    {
        QImage image(source);
        ImageMetaData::setLogicalXY(image, 0, 0);
        QImageWriter writer(path, "PNG");
        writer.setQuality(90);
        writer.setCompression(50);
        return writer.write(image);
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
    void rewritingAnImageInvalidatesOnlyItsThumbnail();
    void previewFollowsAtomicAndInPlaceRewrites();
    void concurrentStoresMutateTheLatestIndex();
    void indexLockGuardsWrites();
    void unknownIndexChangesAreNotOverwritten();
    void unavailableDirectorySurvivesUntilReconnected();
    void emptyMountPointDoesNotProveDeletion();
    void mismatchedFilesystemRetainsRows();
    void unknownVolumeIsLearnedOnlyFromAnExistingFile();
    void watcherPrunesFilesKnownOnlyToAnotherWriter();
    void missingFilesArePrunedOnLoad();
    void externalDeletionIsPrunedWhileRunning();
    void forgetKeepsTheFile();
    void moveToTrashRemovesFileAndEntry();
    void failedTrashKeepsTheEntry();
    void selectionFollowsItsEntryAcrossChanges();
    void migratesManagedVersion1FilesIntoTheLibrary();
    void migrationPreservesOpenedAliasesOfTheSourceAndDestination();
    void migrationReusesOnlyAnUnambiguousExactCapture();
    void migrationDoesNotMergeSameSecondCaptures();
    void interruptedCopyReusesItsPlannedDestination();
    void interruptedCopyDoesNotClaimAReplacement();
    void interruptedCleanupRetriesWithoutRecopying();
    void inaccessibleLegacyDirectorySurvivesPruning();
    void offlineLegacyDirectoryRetainsMigrationOwnership();
    void retryFindsCanonicalSourceThroughDataRootAlias();
    void unmovableSourcesKeepTheirUrls();
    void failedMigrationKeepsVersion1Untouched();
    void failedIndexCommitDoesNotPublish();
    void corruptIndexIsNeverOverwritten();
    void indexCorruptedWhileRunningIsNeverOverwritten();
};

void HistoryStoreTest::init()
{
    Settings::setImageSaveLocation(QUrl::fromLocalFile(QDir::home().filePath(u"Pictures"_s)));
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
    if (!QFile::supportsMoveToTrash()) {
        QSKIP("Qt was built without trash support");
    }
    // The trash lives under the test's own data directory; it has to exist first.
    const auto data = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    QVERIFY(QDir().mkpath(data));
    QTemporaryDir root(QDir(data).filePath(u"stale-trash-XXXXXX"_s));
    QVERIFY(root.isValid());
    const QString path = writeImage(root.filePath(u"replacement.png"_s), Qt::red);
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
    QSignalSpy changes(store.model(), &QAbstractItemModel::dataChanged);
    const auto row = store.model()->index(0);
    const int revision = row.data(HistoryModel::RevisionRole).toInt();

    QCOMPARE(writeImage(path, Qt::blue), path);
    const auto saved = store.addFile(HistoryRecord::Origin::OpenedFile, url, {});
    QVERIFY(saved);
    QCOMPARE(saved->id, original->id);
    QCOMPARE(saved->timestamp, original->timestamp);
    QVERIFY(resets.isEmpty());
    QCOMPARE(changes.size(), 1);
    QCOMPARE(changes.first().at(0).toModelIndex(), row);
    QVERIFY(row.data(HistoryModel::RevisionRole).toInt() > revision);
    QCOMPARE(store.model()->rowCount(), 1);
    QCOMPARE(store.model()->currentUrl(), url);
}

void HistoryStoreTest::rewritingAnImageInvalidatesOnlyItsThumbnail()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    const auto first = QUrl::fromLocalFile(writeImage(root.filePath(u"first.png"_s), Qt::red));
    const auto second = QUrl::fromLocalFile(writeImage(root.filePath(u"second.png"_s), Qt::green));
    const auto timestamp = QDateTime::fromMSecsSinceEpoch(1000);
    HistoryStore store(root.path());
    const auto saved = store.addFile(HistoryRecord::Origin::Capture, first, {}, timestamp);
    QVERIFY(saved);
    QVERIFY(store.addFile(HistoryRecord::Origin::Capture, second, {}, timestamp.addSecs(1)));
    auto model = store.model();
    const auto revision = [model](int row) {
        return model->data(model->index(row), HistoryModel::RevisionRole).toInt();
    };
    const int original = revision(1);
    const int untouched = revision(0);
    QSignalSpy changed(model, &QAbstractItemModel::dataChanged);
    QVERIFY(!writeImage(first.toLocalFile(), Qt::blue).isEmpty());
    QVERIFY(store.addFile(HistoryRecord::Origin::Capture, first, {}, timestamp));
    QVERIFY(!changed.isEmpty());
    QCOMPARE(changed.last().at(0).toModelIndex().row(), 1);
    QCOMPARE(model->recordAt(1)->id, saved->id);
    QCOMPARE(model->currentIndex(), 1);
    const int rewritten = revision(1);
    QVERIFY(rewritten > original);
    QCOMPARE(revision(0), untouched);

    QVERIFY(!writeImage(first.toLocalFile(), Qt::black).isEmpty());
    QVERIFY(store.addFile(HistoryRecord::Origin::Capture, first, u"Replacement"_s, timestamp.addSecs(2)));
    QCOMPARE(model->currentIndex(), 0);
    QCOMPARE(model->recordAt(0)->id, saved->id);
    QCOMPARE(model->recordAt(0)->title, u"Replacement"_s);
    QVERIFY(revision(0) > rewritten);
    QCOMPARE(revision(1), untouched);
    QVERIFY(!readIndex(root.path()).value(u"entries"_s).toArray().first().toObject().contains(u"revision"_s));
}

void HistoryStoreTest::concurrentStoresMutateTheLatestIndex()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    const auto first = QUrl::fromLocalFile(writeImage(root.filePath(u"library/first.png"_s), Qt::red));
    const auto second = QUrl::fromLocalFile(writeImage(root.filePath(u"library/second.png"_s), Qt::green));
    const auto third = QUrl::fromLocalFile(writeImage(root.filePath(u"library/third.png"_s), Qt::blue));
    HistoryStore a(root.path());
    const auto old = a.addFile(HistoryRecord::Origin::Capture, first, {});
    QVERIFY(old);
    HistoryStore b(root.path());
    const auto added = b.addFile(HistoryRecord::Origin::Capture, second, {});
    QVERIFY(added);
    QVERIFY(QFile::remove(first.toLocalFile()));
    QTRY_VERIFY(!a.findById(old->id));
    QVERIFY(a.findById(added->id));
    QCOMPARE(a.model()->currentUrl(), second);

    // B's stale view still includes the deleted file. Adding must not resurrect it,
    // and forgetting through A must keep the new entry B has just committed.
    const auto latest = b.addFile(HistoryRecord::Origin::Capture, third, {});
    QVERIFY(latest);
    QVERIFY(!b.findById(old->id));
    QVERIFY(a.forget(added->id));
    HistoryStore reloaded(root.path());
    QCOMPARE(reloaded.records().size(), 1);
    QCOMPARE(reloaded.records().first().id, latest->id);
    QVERIFY(QFileInfo::exists(second.toLocalFile()));
}

void HistoryStoreTest::indexLockGuardsWrites()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    HistoryStore store(root.path());
    const auto path = QUrl::fromLocalFile(writeImage(root.filePath(u"new.png"_s), Qt::red));
    QLockFile lock(root.filePath(u"history/index.json.lock"_s));
    QVERIFY(lock.tryLock());
    QSignalSpy errors(&store, &HistoryStore::errorMessage);
    QVERIFY(!store.addFile(HistoryRecord::Origin::Capture, path, {}));
    QCOMPARE(errors.size(), 1);
    QVERIFY(store.records().isEmpty());
    QVERIFY(!QFileInfo::exists(root.filePath(u"history/index.json"_s)));
    lock.unlock();
    QVERIFY(store.addFile(HistoryRecord::Origin::Capture, path, {}));
}

void HistoryStoreTest::unknownIndexChangesAreNotOverwritten()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    HistoryStore store(root.path());
    const auto first = QUrl::fromLocalFile(writeImage(root.filePath(u"first.png"_s), Qt::red));
    const auto saved = store.addFile(HistoryRecord::Origin::Capture, first, {});
    QVERIFY(saved);
    QFile index(root.filePath(u"history/index.json"_s));
    QVERIFY(index.open(QIODevice::WriteOnly | QIODevice::Truncate));
    const QByteArray corrupt("not an index");
    QCOMPARE(index.write(corrupt), corrupt.size());
    index.close();
    QVERIFY(!store.moveToTrash(saved->id));
    QVERIFY(QFileInfo::exists(first.toLocalFile()));
    QVERIFY(!store.forget(saved->id));
    QVERIFY(index.open(QIODevice::ReadOnly));
    QCOMPARE(index.readAll(), corrupt);
}

void HistoryStoreTest::watcherPrunesFilesKnownOnlyToAnotherWriter()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    const QDir library(root.filePath(u"Pictures"_s));
    QVERIFY(QDir().mkpath(library.path()));
    Settings::setImageSaveLocation(QUrl::fromLocalFile(library.path()));
    HistoryStore watching(root.path());
    const QString path = writeImage(library.filePath(u"new.png"_s), Qt::blue);
    {
        HistoryStore writer(root.path());
        QVERIFY(writer.addFile(HistoryRecord::Origin::Capture, QUrl::fromLocalFile(path), {}));
    }
    QCOMPARE(readIndex(root.path()).value(u"entries"_s).toArray().size(), 1);
    QVERIFY(QFile::remove(path));
    QTRY_COMPARE(readIndex(root.path()).value(u"entries"_s).toArray().size(), 0);
    QVERIFY(watching.records().isEmpty());
}

void HistoryStoreTest::unavailableDirectorySurvivesUntilReconnected()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    const QString library = root.filePath(u"library"_s);
    const QString offline = root.filePath(u"offline"_s);
    const QString path = writeImage(QDir(library).filePath(u"capture.png"_s), Qt::green);
    Settings::setImageSaveLocation(QUrl::fromLocalFile(library));
    {
        HistoryStore store(root.path());
        QVERIFY(store.addFile(HistoryRecord::Origin::Capture, QUrl::fromLocalFile(path), {}));
    }
    QVERIFY(QDir().rename(library, offline));
    HistoryStore reloaded(root.path());
    QCOMPARE(reloaded.model()->rowCount(), 1);
    QVERIFY(!reloaded.model()->currentAvailable());
    QCOMPARE(readIndex(root.path()).value(u"entries"_s).toArray().size(), 1);
    QSignalSpy hooks(reloaded.model(), &HistoryModel::runHookRequested);
    QSignalSpy errors(&reloaded, &HistoryStore::errorMessage);
    reloaded.model()->runHook(0, u"unavailable"_s);
    QVERIFY(hooks.isEmpty());
    QCOMPARE(errors.size(), 1);
    QVERIFY(!reloaded.moveToTrash(reloaded.records().first().id));
    QCOMPARE(reloaded.model()->rowCount(), 1);
    QCOMPARE(errors.size(), 2);
    QSignalSpy available(reloaded.model(), &HistoryModel::currentIndexChanged);
    QVERIFY(QDir().rename(offline, library));
    QTRY_VERIFY(!available.isEmpty());
    QVERIFY(reloaded.model()->currentAvailable());
    available.clear();
    QVERIFY(QDir().rename(library, offline));
    QTRY_VERIFY(!available.isEmpty());
    QVERIFY(!reloaded.model()->currentAvailable());
    QCOMPARE(reloaded.model()->rowCount(), 1);
    available.clear();
    QVERIFY(QDir().rename(offline, library));
    QTRY_VERIFY(!available.isEmpty());
    QVERIFY(reloaded.model()->currentAvailable());
    QVERIFY(QFile::remove(path));
    QTRY_COMPARE(reloaded.model()->rowCount(), 0);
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
    if (!QFile::supportsMoveToTrash()) {
        QSKIP("Qt was built without trash support");
    }
    const auto data = QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation);
    QVERIFY(data.startsWith(QDir::homePath() + u'/'));
    QVERIFY(QDir().mkpath(data));
    QTemporaryDir root(QDir(data).filePath(u"trash-test-XXXXXX"_s));
    QVERIFY(root.isValid());
    const QString path = writeImage(root.filePath(u"capture.png"_s), Qt::darkRed);
    HistoryStore store(root.path());
    QVERIFY(store.addFile(HistoryRecord::Origin::Capture, QUrl::fromLocalFile(path), {}));

    store.model()->moveToTrash(0);
    QVERIFY(!QFileInfo::exists(path));
    QCOMPARE(store.model()->rowCount(), 0);
    QVERIFY(QFileInfo::exists(QDir(data).filePath(u"Trash/files/capture.png"_s)));
}

void HistoryStoreTest::failedTrashKeepsTheEntry()
{
    if (geteuid() == 0) {
        QSKIP("Root bypasses directory permission restrictions");
    }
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

void HistoryStoreTest::migrationPreservesOpenedAliasesOfTheSourceAndDestination()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    const QString id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const QString source = writeLegacyCapture(root, id, Qt::red);
    QVERIFY(!source.isEmpty());
    const auto digest = hashOf(source);
    const auto library = root.filePath(u"Pictures"_s);
    Settings::setImageSaveLocation(QUrl::fromLocalFile(library));
    Settings::setImageFilenameTemplate(u"<#>_shot_<UnixTime>"_s);
    QVERIFY(QDir().mkpath(library));

    auto legacy = readIndex(root.path());
    auto records = legacy.value(u"records"_s).toArray();
    auto opened = records.first().toObject();
    const auto alias = root.filePath(u"history/files/./"_s + id + u".png"_s);
    opened.insert(u"id"_s, u"opened"_s);
    opened.insert(u"url"_s, QUrl::fromLocalFile(alias).toString());
    opened.insert(u"origin"_s, u"OpenedFile"_s);
    opened.insert(u"managed"_s, false);
    records.prepend(opened);

    // Even a matching v1 auto-save cannot be adopted by a second
    // history ID when the first ID claims the library file through an alias.
    const auto timestamp = QDateTime::fromString(opened.value(u"timestamp"_s).toString(), Qt::ISODateWithMs);
    const auto name = u"1_shot_%1.png"_s.arg(timestamp.toSecsSinceEpoch());
    const auto existing = QDir(library).filePath(name);
    QVERIFY(writeLegacyAutoSave(existing, source));
    const auto existingDigest = hashOf(existing);
    QVERIFY(existingDigest != digest);
    opened.insert(u"id"_s, u"existing"_s);
    opened.insert(u"url"_s, QUrl::fromLocalFile(library + u"/./"_s + name).toString());
    records.prepend(opened);
    legacy.insert(u"records"_s, records);
    QFile index(root.filePath(u"history/index.json"_s));
    QVERIFY(index.open(QIODevice::WriteOnly));
    const auto json = QJsonDocument(legacy).toJson();
    QCOMPARE(index.write(json), json.size());
    index.close();

    HistoryStore store(root.path());
    QVERIFY(store.initializationError().isEmpty());
    QVERIFY(store.findById(id));
    QVERIFY(store.findById(u"opened"_s));
    QVERIFY(store.findById(u"existing"_s));
    QCOMPARE(store.findById(u"existing"_s)->url, QUrl::fromLocalFile(existing));
    QCOMPARE(hashOf(existing), existingDigest);
    const auto migrated = store.findById(id)->url.toLocalFile();
    QCOMPARE(QFileInfo(migrated).absolutePath(), library);
    QVERIFY(migrated != existing);
    QCOMPARE(hashOf(migrated), digest);
    QCOMPARE(store.findById(u"opened"_s)->url, QUrl::fromLocalFile(source));
    QCOMPARE(hashOf(source), digest);
    QVERIFY(!QFileInfo::exists(root.filePath(u"history/migration.json"_s)));
    HistoryStore reloaded(root.path());
    QCOMPARE(reloaded.records(), store.records());
    QCOMPARE(hashOf(source), digest);
}

void HistoryStoreTest::previewFollowsAtomicAndInPlaceRewrites()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    const auto path = writeImage(root.filePath(u"preview.png"_s), Qt::cyan);
    HistoryStore store(root.path());
    const auto record = store.addFile(HistoryRecord::Origin::Capture, QUrl::fromLocalFile(path), {});
    QVERIFY(record);
    auto *model = store.model();
    model->watchPreview(record->id);
    const auto revision = [model] {
        return model->index(0).data(HistoryModel::RevisionRole).toInt();
    };
    const auto first = revision();
    QSaveFile file(path);
    QVERIFY(file.open(QIODevice::WriteOnly));
    QImage replacement(6, 4, QImage::Format_ARGB32_Premultiplied);
    replacement.fill(Qt::red);
    QVERIFY(replacement.save(&file, "PNG"));
    QVERIFY(file.commit());
    QTRY_VERIFY(revision() > first);
    const auto second = revision();
    QVERIFY(!writeImage(path, Qt::yellow).isEmpty());
    QTRY_VERIFY(revision() > second);
    QCOMPARE(model->recordAt(0)->id, record->id);
}

void HistoryStoreTest::emptyMountPointDoesNotProveDeletion()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    const QString library = root.filePath(u"mount"_s);
    const QString offline = root.filePath(u"unmounted"_s);
    const auto path = writeImage(QDir(library).filePath(u"shot.png"_s), Qt::green);
    Settings::setImageSaveLocation(QUrl::fromLocalFile(library));
    QString id;
    {
        HistoryStore store(root.path());
        auto saved = store.addFile(HistoryRecord::Origin::Capture, QUrl::fromLocalFile(path), {});
        QVERIFY(saved);
        id = saved->id;
        QVERIFY(!saved->volume.isEmpty());
    }
    // Like an unmount, expose an accessible empty directory at the same path.
    QVERIFY(QDir().rename(library, offline));
    QVERIFY(QDir().mkpath(library));
    {
        HistoryStore store(root.path());
        QVERIFY(store.findById(id));
        QVERIFY(!store.model()->currentAvailable());
        store.pruneMissing();
        QVERIFY(store.findById(id));
        // A different file of the same name on the exposed directory is not ours.
        QVERIFY(!writeImage(path, Qt::blue).isEmpty());
        QVERIFY(!store.model()->currentAvailable());
        QVERIFY(!store.moveToTrash(id));
        QVERIFY(QFile::remove(path));
        QCOMPARE(readIndex(root.path()).value(u"entries"_s).toArray().size(), 1);
    }
    const auto foreign = writeImage(root.filePath(u"foreign.png"_s), Qt::blue);
    QVERIFY(QFile::link(foreign, path));
    {
        HistoryStore store(root.path());
        QVERIFY(store.findById(id));
        QCOMPARE(store.findById(id)->url, QUrl::fromLocalFile(path));
        QVERIFY(!store.model()->currentAvailable());
    }
    QVERIFY(QFile::remove(path));
    QVERIFY(QDir().rmdir(library));
    QVERIFY(QDir().rename(offline, library));
    HistoryStore restored(root.path());
    QVERIFY(restored.model()->currentAvailable());
    QCOMPARE(restored.records().first().id, id);
    QVERIFY(QFile::remove(path));
    // The original directory is back, but resolving a new symlink would
    // strand the row's volume witness against a different directory.
    QVERIFY(QFile::link(foreign, path));
    {
        HistoryStore linked(root.path());
        QVERIFY(linked.findById(id));
        QCOMPARE(linked.findById(id)->url, QUrl::fromLocalFile(path));
    }
    QVERIFY(QFile::remove(path));
    QTRY_COMPARE(restored.model()->rowCount(), 0);
}

void HistoryStoreTest::unknownVolumeIsLearnedOnlyFromAnExistingFile()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    const auto path = writeImage(root.filePath(u"library/old.png"_s), Qt::red);
    {
        HistoryStore store(root.path());
        QVERIFY(store.addFile(HistoryRecord::Origin::Capture, QUrl::fromLocalFile(path), {}));
    }
    auto index = readIndex(root.path());
    auto old = index.value(u"entries"_s).toArray().first().toObject();
    old.remove(u"volume"_s);
    index.insert(u"entries"_s, QJsonArray{old});
    QFile file(root.filePath(u"history/index.json"_s));
    QVERIFY(file.open(QIODevice::WriteOnly));
    const auto json = QJsonDocument(index).toJson();
    QCOMPARE(file.write(json), json.size());
    file.close();
    QVERIFY(QFile::remove(path));
    HistoryStore reloaded(root.path());
    QCOMPARE(reloaded.records().size(), 1);
    QVERIFY(reloaded.records().first().volume.isEmpty());
    QVERIFY(!writeImage(path, Qt::red).isEmpty());
    QTRY_VERIFY(!reloaded.records().first().volume.isEmpty());
    QVERIFY(QFile::remove(path));
    QTRY_COMPARE(reloaded.model()->rowCount(), 0);
}

void HistoryStoreTest::mismatchedFilesystemRetainsRows()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    const auto path = writeImage(root.filePath(u"mount/image.png"_s), Qt::blue);
    {
        HistoryStore store(root.path());
        QVERIFY(store.addFile(HistoryRecord::Origin::Capture, QUrl::fromLocalFile(path), {}));
    }
    // Model the mount-root inode (often 2) being the same on both filesystems.
    // Only the persisted filesystem ID differs from the now-visible directory.
    auto index = readIndex(root.path());
    auto entry = index.value(u"entries"_s).toArray().first().toObject();
    auto volume = entry.value(u"volume"_s).toString();
    QVERIFY(volume.contains(u':'));
    volume[0] = volume.at(0) == u'1' ? u'2' : u'1';
    entry.insert(u"volume"_s, volume);
    index.insert(u"entries"_s, QJsonArray{entry});
    QFile file(root.filePath(u"history/index.json"_s));
    QVERIFY(file.open(QIODevice::WriteOnly));
    const auto json = QJsonDocument(index).toJson();
    QCOMPARE(file.write(json), json.size());
    file.close();
    QVERIFY(QFile::remove(path));
    HistoryStore reloaded(root.path());
    QCOMPARE(reloaded.records().size(), 1);
    QCOMPARE(reloaded.records().first().volume, volume);
    QVERIFY(!reloaded.model()->currentAvailable());
    QCOMPARE(readIndex(root.path()), index);
}

void HistoryStoreTest::migrationReusesOnlyAnUnambiguousExactCapture()
{
    // v1's plain hidden PNG and auto-save have different bytes. Reject other
    // timestamps and files with the same pixels but no v1 position metadata.
    const qint64 captured = QDateTime::fromString(u"2026-08-03T10:00:00.000Z"_s, Qt::ISODateWithMs).toSecsSinceEpoch();
    enum class Fixture { LegacySave, OtherMetadata, OtherPixels, Ambiguous };
    for (const auto fixture : {Fixture::LegacySave, Fixture::OtherMetadata, Fixture::OtherPixels, Fixture::Ambiguous}) {
        const bool hasMatchingSave = fixture == Fixture::LegacySave;
        QTemporaryDir root;
        QVERIFY(root.isValid());
        const QString id = QUuid::createUuid().toString(QUuid::WithoutBraces);
        const QString source = writeLegacyCapture(root, id, Qt::red);
        QVERIFY(!source.isEmpty());
        const QDir library(root.filePath(u"Pictures"_s));
        Settings::setImageSaveLocation(QUrl::fromLocalFile(library.path()));
        Settings::setImageFilenameTemplate(u"<#>_shot_<UnixTime>"_s);
        QVERIFY(QDir().mkpath(library.path()));
        const QString other = library.filePath(u"7_shot_%1.png"_s.arg(captured - 1));
        QVERIFY(writeLegacyAutoSave(other, source));
        const QString candidate = library.filePath(u"8_shot_%1.png"_s.arg(captured));
        if (fixture == Fixture::OtherPixels) {
            const auto otherSource = writeImage(root.filePath(u"blue.png"_s), Qt::blue);
            QVERIFY(writeLegacyAutoSave(candidate, otherSource));
        } else if (fixture != Fixture::OtherMetadata) {
            QVERIFY(writeLegacyAutoSave(candidate, source));
            if (fixture == Fixture::Ambiguous) {
                QVERIFY(writeLegacyAutoSave(library.filePath(u"8_shot_%1-1.png"_s.arg(captured)), source));
            }
        } else {
            QImage samePixels(source);
            samePixels.setText(u"Comment"_s, u"A different file"_s);
            QVERIFY(samePixels.save(candidate));
        }
        const auto candidateHash = hashOf(candidate);
        const auto sourceHash = hashOf(source);
        QVERIFY(candidateHash != sourceHash);
        HistoryStore store(root.path());
        QVERIFY(store.initializationError().isEmpty());
        QVERIFY(!QFileInfo::exists(source));
        const auto record = store.findById(id);
        QVERIFY(record);
        QCOMPARE(record->url.toLocalFile(), hasMatchingSave ? candidate : library.filePath(u"9_shot_%1.png"_s.arg(captured)));
        QCOMPARE(hashOf(record->url.toLocalFile()), hasMatchingSave ? candidateHash : sourceHash);
        QVERIFY(QFileInfo::exists(other));
        QCOMPARE(hashOf(candidate), candidateHash);
        QCOMPARE(library.entryList(QDir::Files).size(), hasMatchingSave ? 2 : (fixture == Fixture::Ambiguous ? 4 : 3));
    }
}

void HistoryStoreTest::migrationDoesNotMergeSameSecondCaptures()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    const QString id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const QString source = writeLegacyCapture(root, id, Qt::red);
    const QString otherId = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const QString otherSource = root.filePath(u"history/files/"_s + otherId + u".png"_s);
    QVERIFY(QFile::copy(source, otherSource));
    auto legacy = readIndex(root.path());
    auto records = legacy.value(u"records"_s).toArray();
    auto second = records.first().toObject();
    second.insert(u"id"_s, otherId);
    second.insert(u"url"_s, QUrl::fromLocalFile(otherSource).toString());
    second.insert(u"timestamp"_s, u"2026-08-03T10:00:00.900Z"_s);
    records.prepend(second);
    legacy.insert(u"records"_s, records);
    QFile index(root.filePath(u"history/index.json"_s));
    QVERIFY(index.open(QIODevice::WriteOnly));
    const auto json = QJsonDocument(legacy).toJson();
    QCOMPARE(index.write(json), json.size());
    index.close();

    const QDir library(root.filePath(u"Pictures"_s));
    Settings::setImageSaveLocation(QUrl::fromLocalFile(library.path()));
    Settings::setImageFilenameTemplate(u"shot_<UnixTime>"_s);
    QVERIFY(QDir().mkpath(library.path()));
    const auto time = QDateTime::fromString(u"2026-08-03T10:00:00.000Z"_s, Qt::ISODateWithMs);
    const QString candidate = library.filePath(u"shot_%1.png"_s.arg(time.toSecsSinceEpoch()));
    QVERIFY(writeLegacyAutoSave(candidate, source));
    HistoryStore store(root.path());
    QCOMPARE(store.records().size(), 2);
    QCOMPARE(store.records().first().id, otherId);
    QVERIFY(store.findById(id)->url != store.findById(otherId)->url);
    QVERIFY(store.findById(id)->url.toLocalFile() != candidate);
    QVERIFY(store.findById(otherId)->url.toLocalFile() != candidate);
    QCOMPARE(library.entryList(QDir::Files).size(), 3);
}

void HistoryStoreTest::interruptedCopyReusesItsPlannedDestination()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    const QString id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const QString source = writeLegacyCapture(root, id, Qt::red);
    const QDir library(root.filePath(u"Pictures"_s));
    Settings::setImageSaveLocation(QUrl::fromLocalFile(library.path()));
    Settings::setImageFilenameTemplate(u"<#>_shot"_s);
    QVERIFY(QDir().mkpath(library.path()));
    const QString target = library.filePath(u"1_shot.png"_s);
    QVERIFY(QFile::copy(source, target));
    QFile pending(root.filePath(u"history/migration.json"_s));
    QVERIFY(pending.open(QIODevice::WriteOnly));
    const auto journal = migrationJournal(id, target, source);
    QVERIFY(!journal.isEmpty());
    QCOMPARE(pending.write(journal), journal.size());
    pending.close();
    // The first retry cannot see its source; the second cannot inspect the
    // prepared destination. Neither may drop the destination or delete the source.
    const auto files = root.filePath(u"history/files"_s);
    const auto offline = root.filePath(u"offline"_s);
    QVERIFY(QDir().rename(files, offline));
    {
        HistoryStore retry(root.path());
        QVERIFY(retry.findById(id));
        QCOMPARE(retry.findById(id)->url, QUrl::fromLocalFile(source));
        QCOMPARE(readIndex(root.path()).value(u"version"_s).toInt(), 2);
        QVERIFY(pending.open(QIODevice::ReadOnly));
        QCOMPARE(QJsonDocument::fromJson(pending.readAll()), QJsonDocument::fromJson(journal));
        pending.close();
    }
    QVERIFY(QDir().rename(offline, files));
    QVERIFY(QDir().rename(library.path(), offline));
    {
        HistoryStore retry(root.path());
        QVERIFY(retry.findById(id));
        QCOMPARE(retry.findById(id)->url, QUrl::fromLocalFile(source));
        QVERIFY(QFileInfo::exists(source));
        QVERIFY(!library.exists());
    }
    // A bare mount point is accessible but is not the prepared volume.
    QVERIFY(QDir().mkpath(library.path()));
    {
        HistoryStore retry(root.path());
        QVERIFY(retry.findById(id));
        QCOMPARE(retry.findById(id)->url, QUrl::fromLocalFile(source));
        QVERIFY(library.entryList(QDir::Files).isEmpty());
    }
    QVERIFY(QDir().rmdir(library.path()));
    QVERIFY(QDir().rename(offline, library.path()));
    HistoryStore store(root.path());
    QCOMPARE(store.findById(id)->url, QUrl::fromLocalFile(target));
    QVERIFY(!QFileInfo::exists(source));
    QVERIFY(!pending.exists());
    QCOMPARE(library.entryList(QDir::Files).size(), 1);
}

void HistoryStoreTest::interruptedCopyDoesNotClaimAReplacement()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    const auto id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const auto source = writeLegacyCapture(root, id, Qt::red);
    const QDir library(root.filePath(u"Pictures"_s));
    Settings::setImageSaveLocation(QUrl::fromLocalFile(library.path()));
    Settings::setImageFilenameTemplate(u"<#>_shot"_s);
    QVERIFY(QDir().mkpath(library.path()));
    const auto target = library.filePath(u"1_shot.png"_s);
    QVERIFY(QFile::copy(source, target));
    const auto journal = migrationJournal(id, target, source);
    QVERIFY(!journal.isEmpty());
    QFile pending(root.filePath(u"history/migration.json"_s));
    QVERIFY(pending.open(QIODevice::WriteOnly));
    QCOMPARE(pending.write(journal), journal.size());
    pending.close();
    // Preserve the old inode while a peer publishes an independently owned,
    // byte-identical PNG at the previously planned path.
    QVERIFY(QFile::rename(target, root.filePath(u"original.png"_s)));
    QVERIFY(QFile::copy(source, target));
    HistoryStore store(root.path());
    QVERIFY(store.findById(id));
    QCOMPARE(store.findById(id)->url, QUrl::fromLocalFile(library.filePath(u"2_shot.png"_s)));
    QVERIFY(QFileInfo::exists(target));
    QCOMPARE(library.entryList(QDir::Files).size(), 2);
}

void HistoryStoreTest::interruptedCleanupRetriesWithoutRecopying()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    const QString id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const QString source = writeLegacyCapture(root, id, Qt::red);
    QVERIFY(!source.isEmpty());
    const QDir library(root.filePath(u"Pictures"_s));
    Settings::setImageSaveLocation(QUrl::fromLocalFile(library.path()));
    Settings::setImageFilenameTemplate(u"<#>_shot"_s);
    QUrl committed;
    {
        HistoryStore store(root.path());
        QVERIFY(store.findById(id));
        committed = store.findById(id)->url;
    }
    // Recreate the boundary after committing v2 but before removing the managed
    // original. Ownership comes from the migration, not a guessed UUID filename.
    QVERIFY(QDir().mkpath(root.filePath(u"history/files"_s)));
    QVERIFY(QFile::copy(committed.toLocalFile(), source));
    const QString stray = writeImage(root.filePath(u"history/files/unrelated.png"_s), Qt::blue);
    QFile pending(root.filePath(u"history/migration.json"_s));
    QVERIFY(pending.open(QIODevice::WriteOnly));
    const auto journal = migrationJournal(id, committed.toLocalFile(), source);
    QVERIFY(!journal.isEmpty());
    QCOMPARE(pending.write(journal), journal.size());
    pending.close();
    HistoryStore reloaded(root.path());
    QCOMPARE(reloaded.findById(id)->url, committed);
    QVERIFY(!QFileInfo::exists(source));
    QVERIFY(!pending.exists());
    QVERIFY(QFileInfo::exists(stray));
    // A new file at the old UUID path must not be deleted during recovery.
    QVERIFY(!writeImage(source, Qt::black).isEmpty());
    QVERIFY(pending.open(QIODevice::WriteOnly));
    QCOMPARE(pending.write(journal), journal.size());
    pending.close();
    HistoryStore changed(root.path());
    QCOMPARE(changed.findById(id)->url, committed);
    QVERIFY(QFileInfo::exists(source));
    QVERIFY(hashOf(source) != hashOf(committed.toLocalFile()));
    QCOMPARE(library.entryList(QDir::Files).size(), 1);
}

void HistoryStoreTest::retryFindsCanonicalSourceThroughDataRootAlias()
{
    QTemporaryDir root;
    QTemporaryDir links;
    QVERIFY(root.isValid());
    QVERIFY(links.isValid());
    const auto id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const auto source = writeLegacyCapture(root, id, Qt::blue);
    QVERIFY(!source.isEmpty());
    const auto journal = root.filePath(u"history/migration.json"_s);
    // No transfer is possible when the library is the old storage directory.
    Settings::setImageSaveLocation(QUrl::fromLocalFile(root.filePath(u"history/files"_s)));
    Settings::setImageFilenameTemplate(u"<#>_shot"_s);
    {
        HistoryStore store(root.path());
        QVERIFY(store.findById(id));
        QCOMPARE(store.findById(id)->url, QUrl::fromLocalFile(source));
        QVERIFY(QFileInfo::exists(journal));
    }
    const auto alias = links.filePath(u"data"_s);
    QVERIFY(QFile::link(root.path(), alias));
    const auto library = root.filePath(u"Pictures"_s);
    Settings::setImageSaveLocation(QUrl::fromLocalFile(library));
    const auto files = root.filePath(u"history/files"_s);
    const auto offline = root.filePath(u"offline"_s);
    QVERIFY(QDir().rename(files, offline));
    {
        HistoryStore unavailable(alias);
        QVERIFY(unavailable.findById(id));
        QCOMPARE(unavailable.findById(id)->url, QUrl::fromLocalFile(source));
        QVERIFY(QFileInfo::exists(journal));
    }
    QVERIFY(QDir().rename(offline, files));
    HistoryStore reloaded(alias);
    QVERIFY(reloaded.findById(id));
    QCOMPARE(QFileInfo(reloaded.findById(id)->url.toLocalFile()).absolutePath(), library);
    QVERIFY(!QFileInfo::exists(source));
    QVERIFY(!QFileInfo::exists(journal));
}

void HistoryStoreTest::offlineLegacyDirectoryRetainsMigrationOwnership()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    const auto id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const auto source = writeLegacyCapture(root, id, Qt::blue);
    const auto files = root.filePath(u"history/files"_s);
    const auto offline = root.filePath(u"offline"_s);
    const auto library = root.filePath(u"Pictures"_s);
    Settings::setImageSaveLocation(QUrl::fromLocalFile(library));
    Settings::setImageFilenameTemplate(u"Screenshot_<UnixTime>"_s);
    QVERIFY(QDir().rename(files, offline));
    {
        HistoryStore store(root.path());
        QCOMPARE(store.records().size(), 1);
        QCOMPARE(store.records().first().url, QUrl::fromLocalFile(source));
        QVERIFY(!store.model()->currentAvailable());
        QCOMPARE(readIndex(root.path()).value(u"version"_s).toInt(), 2);
    }
    QVERIFY(QDir().rename(offline, files));
    HistoryStore reloaded(root.path());
    QVERIFY(reloaded.findById(id));
    QCOMPARE(QFileInfo(reloaded.findById(id)->url.toLocalFile()).absolutePath(), library);
    QVERIFY(!QFileInfo::exists(files));
}

void HistoryStoreTest::inaccessibleLegacyDirectorySurvivesPruning()
{
    if (geteuid() == 0) {
        QSKIP("Root bypasses directory permission restrictions");
    }
    QTemporaryDir root;
    QVERIFY(root.isValid());
    const QString id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const QString source = writeLegacyCapture(root, id, Qt::red);
    QVERIFY(!source.isEmpty());
    const QString files = root.filePath(u"history/files"_s);
    const QString library = root.filePath(u"Pictures"_s);
    Settings::setImageSaveLocation(QUrl::fromLocalFile(library));
    Settings::setImageFilenameTemplate(u"Screenshot_<UnixTime>"_s);
    QVERIFY(QFile::setPermissions(files, QFile::ReadOwner));
    HistoryStore store(root.path());
    const bool available = store.model()->currentAvailable();
    QVERIFY(QFile::setPermissions(files, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner));
    QVERIFY(!available);
    QVERIFY(store.findById(id));
    QCOMPARE(store.findById(id)->url, QUrl::fromLocalFile(source));
    QCOMPARE(readIndex(root.path()).value(u"entries"_s).toArray().size(), 1);
    HistoryStore reloaded(root.path());
    QVERIFY(reloaded.findById(id));
    QCOMPARE(QFileInfo(reloaded.findById(id)->url.toLocalFile()).absolutePath(), library);
    QVERIFY(!QFileInfo::exists(files));
}

void HistoryStoreTest::failedMigrationKeepsVersion1Untouched()
{
    if (geteuid() == 0) {
        QSKIP("Root bypasses directory permission restrictions");
    }
    QTemporaryDir root;
    QVERIFY(root.isValid());
    const QString library = root.filePath(u"Pictures"_s);
    Settings::setImageSaveLocation(QUrl::fromLocalFile(library));
    Settings::setImageFilenameTemplate(u"Screenshot_<yyyy><MM><dd>_<HH><mm><ss>"_s);

    const QString id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const QString source = writeLegacyCapture(root, id, Qt::red);
    QVERIFY(!source.isEmpty());
    const QString historyDir = root.filePath(u"history"_s);
    QFile index(QDir(historyDir).filePath(u"index.json"_s));
    QVERIFY(index.open(QIODevice::ReadOnly));
    const auto version1 = index.readAll();
    index.close();

    // Only the existing index is read-only. QSaveFile refuses to replace it,
    // but the lock, migration journal and destination copy must all succeed.
    QVERIFY(index.setPermissions(QFile::ReadOwner));
    HistoryStore store(root.path());
    QVERIFY(index.setPermissions(QFile::ReadOwner | QFile::WriteOwner));
    QFile journal(QDir(historyDir).filePath(u"migration.json"_s));
    QVERIFY(journal.open(QIODevice::ReadOnly));
    const auto intent = QJsonDocument::fromJson(journal.readAll()).object().value(id).toObject();
    const auto prepared = QUrl(intent.value(u"url"_s).toString());
    QVERIFY(!intent.value(u"inode"_s).toString().isEmpty());
    QVERIFY(!intent.value(u"volume"_s).toString().isEmpty());
    QVERIFY(prepared.isLocalFile());
    QCOMPARE(QFileInfo(prepared.toLocalFile()).absolutePath(), library);
    QVERIFY(!QFileInfo::exists(prepared.toLocalFile()));

    QVERIFY(!store.initializationError().isEmpty());
    QCOMPARE(store.records().constFirst().url, QUrl::fromLocalFile(source));
    QVERIFY(QFileInfo::exists(source));
    QCOMPARE(QDir(library).entryList(QDir::Files).size(), 0);
    QVERIFY(index.open(QIODevice::ReadOnly));
    QCOMPARE(index.readAll(), version1);
}

void HistoryStoreTest::unmovableSourcesKeepTheirUrls()
{
    if (geteuid() == 0) {
        QSKIP("Root bypasses directory permission restrictions");
    }
    QTemporaryDir root;
    QVERIFY(root.isValid());
    const QString library = root.filePath(u"Pictures"_s);
    Settings::setImageSaveLocation(QUrl::fromLocalFile(library));
    Settings::setImageFilenameTemplate(u"Screenshot_<yyyy><MM><dd>_<HH><mm><ss>"_s);

    const QString id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    const QString files = root.filePath(u"history/files"_s);
    const QString source = writeLegacyCapture(root, id, Qt::red);
    QVERIFY(!source.isEmpty());

    // The index can be rewritten, but the old copies cannot be removed from files/.
    QVERIFY(QFile::setPermissions(files, QFile::ReadOwner | QFile::ExeOwner));
    HistoryStore store(root.path());
    QFile::setPermissions(files, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);

    QCOMPARE(store.records().constFirst().url, QUrl::fromLocalFile(source));
    QVERIFY(QFileInfo::exists(source));
    QCOMPARE(QDir(library).entryList(QDir::Files).size(), 0);
    QCOMPARE(readIndex(root.path()).value(u"version"_s).toInt(), 2);

    // A normal v2 write must not discard the pending transfer.
    const auto other = QUrl::fromLocalFile(writeImage(root.filePath(u"other.png"_s), Qt::cyan));
    QVERIFY(store.addFile(HistoryRecord::Origin::Capture, other, {}));
    HistoryStore reloaded(root.path());
    QCOMPARE(reloaded.records().size(), 2);
    QCOMPARE(QFileInfo(reloaded.findById(id)->url.toLocalFile()).absolutePath(), library);
    QVERIFY(!QFileInfo::exists(files));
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

int main(int argc, char **argv)
{
    // QFile::moveToTrash and the Settings singleton must never reach the user's
    // trash or configuration, including during application initialization.
    QTemporaryDir home;
    if (!home.isValid()) {
        return 1;
    }
    qputenv("HOME", QFile::encodeName(home.path()));
    qputenv("XDG_DATA_HOME", QFile::encodeName(home.filePath(u".qttest/share"_s)));
    qputenv("XDG_CONFIG_HOME", QFile::encodeName(home.filePath(u"config"_s)));
    QStandardPaths::setTestModeEnabled(true);
    if (!QStandardPaths::writableLocation(QStandardPaths::GenericDataLocation).startsWith(home.path() + u'/')) {
        return 1;
    }
    QCoreApplication app(argc, argv);
    HistoryStoreTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "HistoryStoreTest.moc"
