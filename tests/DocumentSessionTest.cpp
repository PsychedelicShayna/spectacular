/*
 * SPDX-FileCopyrightText: 2026 Alexandra Shayna Kömmerling
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#include "DocumentSession.h"

#include <QSignalSpy>
#include <QTest>

class DocumentSessionTest : public QObject
{
    Q_OBJECT

private:
    static std::unique_ptr<AnnotationDocument> makeDocument(const QColor &color = Qt::red)
    {
        auto document = std::make_unique<AnnotationDocument>();
        QImage image(8, 8, QImage::Format_ARGB32_Premultiplied);
        image.fill(color);
        document->setBaseImage(image);
        document->setModified(false);
        return document;
    }

private Q_SLOTS:
    void preservesAutoJoinDefaultForNewDocuments()
    {
        auto document = makeDocument();
        QVERIFY(!document->autoJoinEnabled());

        DocumentSession session(DocumentSession::DocumentOrigin::OpenedFile, std::move(document));
        QVERIFY(!session.document()->autoJoinEnabled());
    }

    void originDefinesInitialDirtyState()
    {
        DocumentSession opened(DocumentSession::DocumentOrigin::OpenedFile, makeDocument());
        DocumentSession capture(DocumentSession::DocumentOrigin::Capture, makeDocument());
        DocumentSession canvas(DocumentSession::DocumentOrigin::BlankCanvas, makeDocument());
        DocumentSession history(DocumentSession::DocumentOrigin::HistoryFile, makeDocument());

        QVERIFY(!opened.dirty());
        QVERIFY(capture.dirty());
        QVERIFY(canvas.dirty());
        QVERIFY(!history.dirty());

        capture.markClean(capture.revision());
        canvas.markClean(canvas.revision());
        QVERIFY(!capture.dirty());
        QVERIFY(!canvas.dirty());
    }

    void staleSaveCannotCleanNewerRevision()
    {
        DocumentSession session(DocumentSession::DocumentOrigin::Capture, makeDocument());
        const quint64 capturedRevision = session.revision();

        QImage changed(8, 8, QImage::Format_ARGB32_Premultiplied);
        changed.fill(Qt::blue);
        session.document()->setBaseImage(changed);

        QVERIFY(session.revision() > capturedRevision);
        session.markClean(capturedRevision);
        QVERIFY(session.dirty());

        session.markClean(session.revision());
        QVERIFY(!session.dirty());
    }

    void modelOwnsSourceAndSaveDestinations()
    {
        DocumentSessionModel model;
        const QUrl source = QUrl::fromLocalFile(QStringLiteral("/tmp/source.png"));
        const QUrl destination = QUrl::fromLocalFile(QStringLiteral("/tmp/destination.png"));
        auto session = new DocumentSession(DocumentSession::DocumentOrigin::OpenedFile, makeDocument(), source, source, {}, QStringLiteral("source.png"));
        model.append(session);

        QCOMPARE(model.rowCount(), 1);
        QCOMPARE(model.findByOwnedUrl(source), session);
        QCOMPARE(model.findByOwnedUrl(source, session), nullptr);

        QSignalSpy changed(&model, &QAbstractItemModel::dataChanged);
        session->setSaveUrl(destination);
        QCOMPARE(session->title(), QStringLiteral("destination.png"));
        QCOMPARE(model.findByOwnedUrl(destination), session);
        QVERIFY(!changed.isEmpty());

        QVERIFY(model.remove(session));
        QCOMPARE(model.rowCount(), 0);
    }

    void suggestedPathIsIndependentUntilWritten()
    {
        DocumentSession session(DocumentSession::DocumentOrigin::Capture, makeDocument());
        const QUrl suggested = QUrl::fromLocalFile(QStringLiteral("/default/Screenshot.png"));
        session.setSuggestedSaveUrl(suggested);

        QCOMPARE(session.suggestedSaveUrl(), suggested);
        QVERIFY(session.saveUrl().isEmpty());
    }

    void saveAsPrefersWrittenThenSuggestedPath()
    {
        DocumentSession session(DocumentSession::DocumentOrigin::Capture, makeDocument());
        const QUrl suggested = QUrl::fromLocalFile(QStringLiteral("/default/Screenshot.png"));
        const QUrl written = QUrl::fromLocalFile(QStringLiteral("/chosen/renamed.png"));
        session.setSuggestedSaveUrl(suggested);

        QCOMPARE(session.saveDialogUrl(), suggested);
        session.setSaveUrl(written);
        QCOMPARE(session.saveDialogUrl(), written);
    }

    void savedTabPropagatesItsDirectoryToNewCapture()
    {
        DocumentSession session(DocumentSession::DocumentOrigin::Capture, makeDocument());
        session.setSuggestedSaveUrl(QUrl::fromLocalFile(QStringLiteral("/default/Screenshot.png")));
        session.setSaveUrl(QUrl::fromLocalFile(QStringLiteral("/chosen/renamed.png")));

        QCOMPARE(DocumentSessionModel::suggestedDirectoryForNewSession(&session, QUrl::fromLocalFile(QStringLiteral("/default"))),
                 QUrl::fromLocalFile(QStringLiteral("/chosen")));
    }

    void switchingTabsSwitchesInheritedDirectory()
    {
        DocumentSession first(DocumentSession::DocumentOrigin::Capture, makeDocument());
        DocumentSession second(DocumentSession::DocumentOrigin::Capture, makeDocument());
        first.setSaveUrl(QUrl::fromLocalFile(QStringLiteral("/one/a.png")));
        second.setSaveUrl(QUrl::fromLocalFile(QStringLiteral("/two/b.png")));
        const QUrl fallback = QUrl::fromLocalFile(QStringLiteral("/default"));

        QCOMPARE(DocumentSessionModel::suggestedDirectoryForNewSession(&first, fallback), QUrl::fromLocalFile(QStringLiteral("/one")));
        QCOMPARE(DocumentSessionModel::suggestedDirectoryForNewSession(&second, fallback), QUrl::fromLocalFile(QStringLiteral("/two")));
    }

    void unsavedTabDoesNotPropagateSuggestedDirectory()
    {
        DocumentSession session(DocumentSession::DocumentOrigin::Capture, makeDocument());
        session.setSuggestedSaveUrl(QUrl::fromLocalFile(QStringLiteral("/unwritten/Screenshot.png")));
        const QUrl fallback = QUrl::fromLocalFile(QStringLiteral("/default"));

        QCOMPARE(DocumentSessionModel::suggestedDirectoryForNewSession(&session, fallback), fallback);
    }
};

QTEST_GUILESS_MAIN(DocumentSessionTest)

#include "DocumentSessionTest.moc"
