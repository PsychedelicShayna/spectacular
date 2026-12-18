/*
 * SPDX-FileCopyrightText: 2026 Alexandra Shayna Kömmerling
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#include "HistoryStore.h"
#include "settings.h"

#include <QDir>
#include <QFile>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

class HistoryStoreTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void init();
    void capturePersistsNewestFirst();
    void refreshPreservesViewerSubject();
    void externalOriginsAreFilteredWithoutDeletion();
    void missingExternalFileRemainsIndexed();
    void externalRecordDeduplicatesAndUpdates();
    void failedIndexCommitDoesNotPublishOrLeakCapture();
    void corruptIndexIsNeverOverwritten();
};

void HistoryStoreTest::init()
{
    Settings::setIncludeNonCaptureHistory(false);
}

void HistoryStoreTest::capturePersistsNewestFirst()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    QImage red(20, 10, QImage::Format_ARGB32_Premultiplied);
    red.fill(Qt::red);
    QImage blue(12, 8, QImage::Format_ARGB32_Premultiplied);
    blue.fill(Qt::blue);

    QString firstId;
    QString secondId;
    {
        HistoryStore store(root.path());
        const auto first = store.addCapture(red, QStringLiteral("First"), QDateTime::fromMSecsSinceEpoch(1000));
        const auto second = store.addCapture(blue, QStringLiteral("Second"), QDateTime::fromMSecsSinceEpoch(2000));
        QVERIFY(first);
        QVERIFY(second);
        firstId = first->id;
        secondId = second->id;
        QVERIFY(QFileInfo::exists(first->url.toLocalFile()));
        QVERIFY(QFileInfo::exists(second->url.toLocalFile()));
        QCOMPARE(store.model()->rowCount(), 2);
        QCOMPARE(store.model()->data(store.model()->index(0), HistoryModel::IdRole).toString(), secondId);
    }

    HistoryStore reloaded(root.path());
    QCOMPARE(reloaded.records().size(), 2);
    QCOMPARE(reloaded.records().at(0).id, secondId);
    QCOMPARE(reloaded.records().at(1).id, firstId);
    QCOMPARE(reloaded.model()->currentIndex(), 0);
}

void HistoryStoreTest::refreshPreservesViewerSubject()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    HistoryStore store(root.path());
    auto model = store.model();
    QImage image(10, 10, QImage::Format_RGB32);
    image.fill(Qt::red);
    const auto first = store.addCapture(image, QStringLiteral("First"), QDateTime::fromMSecsSinceEpoch(1000));
    QVERIFY(first);
    model->setCurrentIndex(0);
    QVERIFY(store.addCapture(image, QStringLiteral("Second"), QDateTime::fromMSecsSinceEpoch(2000)));
    QCOMPARE(model->currentUrl(), first->url);
    QCOMPARE(model->currentIndex(), 1);

    model->setCurrentIndex(-1);
    model->refresh();
    QCOMPARE(model->currentIndex(), -1);
    QVERIFY(model->currentUrl().isEmpty());
}

void HistoryStoreTest::externalOriginsAreFilteredWithoutDeletion()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    const QString filePath = root.filePath(QStringLiteral("opened.png"));
    QImage image(4, 4, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::green);
    QVERIFY(image.save(filePath));

    HistoryStore store(root.path());
    const auto record = store.addExternal(HistoryRecord::Origin::OpenedFile, QUrl::fromLocalFile(filePath), QStringLiteral("Opened"));
    QVERIFY(record);
    QCOMPARE(store.records().size(), 1);
    QCOMPARE(store.model()->rowCount(), 0);

    Settings::setIncludeNonCaptureHistory(true);
    QCOMPARE(store.model()->rowCount(), 1);
    Settings::setIncludeNonCaptureHistory(false);
    QCOMPARE(store.model()->rowCount(), 0);
    QCOMPARE(store.records().size(), 1);
}

void HistoryStoreTest::missingExternalFileRemainsIndexed()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    const QString filePath = root.filePath(QStringLiteral("temporary.png"));
    QImage image(4, 4, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::yellow);
    QVERIFY(image.save(filePath));

    Settings::setIncludeNonCaptureHistory(true);
    HistoryStore store(root.path());
    QVERIFY(store.addExternal(HistoryRecord::Origin::BlankCanvas, QUrl::fromLocalFile(filePath), QStringLiteral("Blank")));
    QVERIFY(QFile::remove(filePath));
    QCOMPARE(store.model()->rowCount(), 1);
    QCOMPARE(store.model()->data(store.model()->index(0), HistoryModel::AvailableRole).toBool(), false);

    HistoryStore reloaded(root.path());
    QCOMPARE(reloaded.records().size(), 1);
    QCOMPARE(reloaded.model()->data(reloaded.model()->index(0), HistoryModel::AvailableRole).toBool(), false);
}

void HistoryStoreTest::externalRecordDeduplicatesAndUpdates()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    const QString firstPath = root.filePath(QStringLiteral("first.png"));
    const QString secondPath = root.filePath(QStringLiteral("second.png"));
    QImage image(2, 2, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::cyan);
    QVERIFY(image.save(firstPath));
    QVERIFY(image.save(secondPath));

    HistoryStore store(root.path());
    const auto first = store.addExternal(HistoryRecord::Origin::OpenedFile, QUrl::fromLocalFile(firstPath), QStringLiteral("First"));
    const auto duplicate = store.addExternal(HistoryRecord::Origin::OpenedFile, QUrl::fromLocalFile(firstPath), QStringLiteral("Duplicate"));
    QVERIFY(first);
    QVERIFY(duplicate);
    QCOMPARE(duplicate->id, first->id);
    QCOMPARE(store.records().size(), 1);

    QVERIFY(store.updateExternal(first->id, QUrl::fromLocalFile(secondPath), QStringLiteral("Second")));
    QCOMPARE(store.records().size(), 1);
    QCOMPARE(store.records().constFirst().url, QUrl::fromLocalFile(QFileInfo(secondPath).canonicalFilePath()));
    QCOMPARE(store.records().constFirst().title, QStringLiteral("Second"));
}

void HistoryStoreTest::failedIndexCommitDoesNotPublishOrLeakCapture()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    HistoryStore store(root.path());
    const QString indexPath = root.filePath(QStringLiteral("history/index.json"));
    QVERIFY(QDir().mkpath(indexPath));

    QImage image(3, 3, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::magenta);
    QSignalSpy errors(&store, &HistoryStore::errorMessage);
    QVERIFY(!store.addCapture(image, QStringLiteral("Rejected"), QDateTime::currentDateTime()));
    QCOMPARE(errors.size(), 1);
    QVERIFY(store.records().isEmpty());
    QCOMPARE(QDir(root.filePath(QStringLiteral("history/files"))).entryList(QDir::Files | QDir::NoDotAndDotDot).size(), 0);
}

void HistoryStoreTest::corruptIndexIsNeverOverwritten()
{
    QTemporaryDir root;
    QVERIFY(root.isValid());
    const QString historyPath = root.filePath(QStringLiteral("history"));
    QVERIFY(QDir().mkpath(historyPath));
    const QString indexPath = QDir(historyPath).filePath(QStringLiteral("index.json"));
    QFile index(indexPath);
    QVERIFY(index.open(QIODevice::WriteOnly));
    const QByteArray corrupt("{ definitely not json");
    QCOMPARE(index.write(corrupt), corrupt.size());
    index.close();

    HistoryStore store(root.path());
    QVERIFY(!store.initializationError().isEmpty());
    const QString externalPath = root.filePath(QStringLiteral("external.png"));
    QImage image(2, 2, QImage::Format_ARGB32_Premultiplied);
    image.fill(Qt::black);
    QVERIFY(image.save(externalPath));
    QVERIFY(!store.addExternal(HistoryRecord::Origin::OpenedFile, QUrl::fromLocalFile(externalPath), QStringLiteral("No overwrite")));

    QVERIFY(index.open(QIODevice::ReadOnly));
    QCOMPARE(index.readAll(), corrupt);
}

QTEST_GUILESS_MAIN(HistoryStoreTest)
#include "HistoryStoreTest.moc"
