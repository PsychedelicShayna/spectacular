/*
 * SPDX-FileCopyrightText: 2026 Alexandra Shayna Kömmerling
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#include "ImagePlacement.h"

#include <QImage>
#include <QTest>

#include <cmath>

class ImagePlacementTest : public QObject
{
    Q_OBJECT

private:
    static QImage makeImage(int width, int height, qreal dpr)
    {
        QImage image(width, height, QImage::Format_ARGB32_Premultiplied);
        image.setDevicePixelRatio(dpr);
        return image;
    }

    static bool onPixelGrid(qreal value, qreal dpr)
    {
        const qreal pixels = value * dpr;
        return qFuzzyCompare(1.0 + pixels, 1.0 + std::round(pixels));
    }

private Q_SLOTS:
    void hiDpiSourceKeepsEveryPixelInLowDpiDocument()
    {
        // A @2x source would be 260x170 if its own ratio counted; one source pixel per
        // document pixel keeps all 520x340 of them.
        const QImage source = makeImage(520, 340, 2.0);
        const QRectF canvas(0, 0, 320, 240);

        const QRectF rect = imagePlacementRect(source.size(), 1.0, canvas.center());

        QCOMPARE(rect.size(), QSizeF(520, 340));
        QCOMPARE(rect.center(), canvas.center());
    }

    void lowDpiSourceIsExpressedInHiDpiDocumentUnits()
    {
        const QImage source = makeImage(400, 200, 1.0);

        const QRectF rect = imagePlacementRect(source.size(), 2.0, QPointF(100, 100));

        QCOMPARE(rect.size(), QSizeF(200, 100));
        QCOMPARE(rect.topLeft(), QPointF(0, 50));
    }

    void missingDocumentRatioCountsAsOne()
    {
        const QRectF rect = imagePlacementRect(QSize(40, 20), 0.0, QPointF(50, 50));

        QCOMPARE(rect, QRectF(30, 40, 40, 20));
    }

    void originSnapsToFractionalPixelGrid()
    {
        // 3x3 source pixels are 2x2 units at 1.5; centred on 10.3 the origin would be 9.3,
        // which is 13.95 document pixels. It lands on pixel 14 instead.
        const qreal dpr = 1.5;
        const QRectF rect = imagePlacementRect(QSize(3, 3), dpr, QPointF(10.3, 10.3));

        QCOMPARE(rect.size(), QSizeF(2, 2));
        QVERIFY(onPixelGrid(rect.x(), dpr));
        QVERIFY(onPixelGrid(rect.y(), dpr));
        QVERIFY(qFuzzyCompare(rect.x() * dpr, 14.0));
        QVERIFY(qFuzzyCompare(rect.y() * dpr, 14.0));
    }

    void snappingKeepsSizeAndIsStable()
    {
        const qreal dpr = 1.5;
        const QRectF snapped = snapToPixelGrid(QRectF(0.4, 0.9, 7.25, 3.5), dpr);

        QCOMPARE(snapped.size(), QSizeF(7.25, 3.5));
        QVERIFY(onPixelGrid(snapped.x(), dpr));
        QVERIFY(onPixelGrid(snapped.y(), dpr));
        // Placement snaps once in imagePlacementRect and again in SpectacleCore::placeImage.
        QCOMPARE(snapToPixelGrid(snapped, dpr), snapped);
    }

    void largerImageAsksToFit()
    {
        const QRectF canvas(0, 0, 320, 240);
        const QRectF rect = imagePlacementRect(makeImage(520, 340, 2.0).size(), 1.0, canvas.center());

        QVERIFY(imageExceeds(rect.size(), canvas));
        // One axis is enough.
        QVERIFY(imageExceeds(QSizeF(321, 10), canvas));
        QVERIFY(imageExceeds(QSizeF(10, 241), canvas));
    }

    void smallerImageDoesNotAskToFit()
    {
        const QRectF canvas(0, 0, 320, 240);
        const QRectF rect = imagePlacementRect(QSize(100, 80), 1.0, canvas.center());

        QVERIFY(!imageExceeds(rect.size(), canvas));
        QVERIFY(!imageExceeds(canvas.size(), canvas));
    }
};

QTEST_GUILESS_MAIN(ImagePlacementTest)

#include "ImagePlacementTest.moc"
