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
        const auto saved = QUrl::fromLocalFile(QStringLiteral("/library/capture.png"));
        DocumentSession history(DocumentSession::DocumentOrigin::Capture, makeDocument(), saved, saved);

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

    void closedSessionCannotBeResolvedOrReused()
    {
        DocumentSessionModel model;
        auto first = model.append(new DocumentSession(DocumentSession::DocumentOrigin::Capture, makeDocument()));
        const auto id = first->sessionId();
        auto second = model.append(new DocumentSession(DocumentSession::DocumentOrigin::Capture, makeDocument(Qt::blue)));
        QCOMPARE(model.sessionById(id), first);
        QVERIFY(model.remove(first));
        // remove() uses deleteLater: even before deferred deletion the old ID must be dead.
        QCOMPARE(model.sessionById(id), nullptr);
        QCOMPARE(model.sessionById(second->sessionId()), model.at(0));
        QVERIFY(second->sessionId() > id);
        auto third = model.append(new DocumentSession(DocumentSession::DocumentOrigin::Capture, makeDocument()));
        QVERIFY(third->sessionId() > second->sessionId());
        QCOMPARE(model.sessionById(id), nullptr);
    }

    void saveAsReleasesOriginalFile()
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
        QCOMPARE(session->sourceUrl(), source);
        QCOMPARE(model.findByOwnedUrl(source), nullptr);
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
        QVERIFY(session.saveDestination().isEmpty());
    }

    void explicitOutputStaysWithUnsavedCapture()
    {
        DocumentSession capture(DocumentSession::DocumentOrigin::Capture, makeDocument());
        const auto requested = QUrl::fromLocalFile(QStringLiteral("/requested/capture.png"));
        const auto fallback = QUrl::fromLocalFile(QStringLiteral("/default"));
        capture.setRequestedOutput(requested);
        QCOMPARE(capture.saveDestination(), requested);
        QCOMPARE(capture.saveDialogUrl(), requested);
        QVERIFY(capture.ownedUrl().isEmpty());
        QVERIFY(capture.dirty());
        QCOMPARE(DocumentSessionModel::suggestedDirectoryForNewSession(&capture, fallback), fallback);

        const auto written = QUrl::fromLocalFile(QStringLiteral("/other/renamed.png"));
        capture.setSaveUrl(written);
        QCOMPARE(capture.saveDestination(), written);
        QCOMPARE(capture.ownedUrl(), written);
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

    void captureRenderKeepsSourceGeometryAfterCrop()
    {
        QImage source(200, 100, QImage::Format_ARGB32_Premultiplied);
        source.fill(Qt::green);
        const ImageMetaData::SubGeometryList screens{
            ImageMetaData::subGeometryPropertyMap(QRectF(-1920, 0, 100, 100), 1.0),
            ImageMetaData::subGeometryPropertyMap(QRectF(-1820, 0, 100, 50), 2.0),
        };
        ImageMetaData::setLogicalXY(source, -1920, 0);
        ImageMetaData::setWindowTitle(source, QStringLiteral("Terminal"));
        ImageMetaData::setSubGeometryList(source, screens);

        auto document = std::make_unique<AnnotationDocument>();
        document->setBaseImage(source);
        // The overlay hands over a global rectangle; the document starts at the source origin.
        const QRectF selection(-1870, 10, 100, 50);
        document->cropCanvas(selection.translated(QPointF(1920, 0)));

        DocumentSession session(DocumentSession::DocumentOrigin::Capture, std::move(document));
        session.setCaptureMetadata(CaptureMetadata::fromImage(source));
        const QImage rendered = session.renderImage();

        QCOMPARE(rendered.size(), QSize(100, 50));
        QCOMPARE(ImageMetaData::logicalXY(rendered), QPointF(-1870, 10));
        QCOMPARE(ImageMetaData::windowTitle(rendered), QStringLiteral("Terminal"));
        QCOMPARE(ImageMetaData::subGeometryList(rendered), screens);
    }

    void openedFileTextIsNotCaptureMetadata()
    {
        // A fresh document whose only base is the fixture, so the render can only come from it.
        auto document = std::make_unique<AnnotationDocument>();
        QImage withText(8, 8, QImage::Format_ARGB32_Premultiplied);
        withText.fill(Qt::blue);
        ImageMetaData::setWindowTitle(withText, QStringLiteral("text chunk from a file"));
        withText.setText(QStringLiteral("Comment"), QStringLiteral("arbitrary text from a file"));
        document->setBaseImage(withText);

        DocumentSession session(DocumentSession::DocumentOrigin::OpenedFile, std::move(document));
        const QImage rendered = session.renderImage();
        QCOMPARE(rendered.pixelColor(0, 0), QColor(Qt::blue));
        QVERIFY(ImageMetaData::windowTitle(rendered).isEmpty());
        QVERIFY(rendered.text(QStringLiteral("Comment")).isEmpty());
        QVERIFY(ImageMetaData::subGeometryList(rendered).isEmpty());
        QCOMPARE(ImageMetaData::logicalXY(rendered), QPointF(0, 0));
    }
};

QTEST_GUILESS_MAIN(DocumentSessionTest)

#include "DocumentSessionTest.moc"
