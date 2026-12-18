// SPDX-FileCopyrightText: 2026 Alexandra Shayna Kömmerling
// SPDX-License-Identifier: LGPL-2.0-or-later

#include "ImageMetaData.h"
#include "Platforms/KWinImage.h"

#include <QFile>
#include <QTest>

#include <unistd.h>

class KWinImageTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void negativeOriginAndPrimaryCrop();
    void monitorAbovePrimary();
    void readPipe_data();
    void readPipe();
};

void KWinImageTest::negativeOriginAndPrimaryCrop()
{
    // The primary is first in the results, but the left screen sets both minima.
    QImage primary(3, 2, QImage::Format_RGB32);
    primary.fill(Qt::red);
    primary.setPixelColor(2, 1, Qt::blue);
    ImageMetaData::setLogicalXY(primary, 0, 0);
    QImage left(6, 6, QImage::Format_RGB32);
    left.fill(Qt::green);
    left.setDevicePixelRatio(1.5);
    ImageMetaData::setLogicalXY(left, -4, -1);

    const auto desktop = KWinImage::combinedImage({primary, left});
    QCOMPARE(desktop.size(), QSize(14, 8));
    QCOMPARE(desktop.devicePixelRatio(), 2.0);
    QCOMPARE(ImageMetaData::logicalXY(desktop), QPointF(-4, -1));
    QCOMPARE(desktop.deviceIndependentSize(), QSizeF(7, 4));
    const auto screens = ImageMetaData::subGeometryList(desktop);
    QCOMPARE(screens.size(), 2);
    QCOMPARE(ImageMetaData::rectFromSubGeometryPropertyMap(screens[0]), QRectF(0, 0, 3, 2));
    QCOMPARE(ImageMetaData::rectFromSubGeometryPropertyMap(screens[1]), QRectF(-4, -1, 4, 4));
    QCOMPARE(screens[0].value(ImageMetaData::Keys::DevicePixelRatio), 1.0);
    QCOMPARE(screens[1].value(ImageMetaData::Keys::DevicePixelRatio), 1.5);

    QCOMPARE(desktop.pixelColor(0, 0), QColor(Qt::green));
    QCOMPARE(desktop.pixelColor(7, 2), QColor(Qt::green));
    QCOMPARE(desktop.pixelColor(8, 2), QColor(Qt::red));
    QCOMPARE(desktop.pixelColor(8, 1), QColor(Qt::transparent));
    QCOMPARE(desktop.pixelColor(13, 6), QColor(Qt::transparent));

    const auto local = ImageMetaData::documentRect(QRectF(0, 0, 3, 2), ImageMetaData::logicalXY(desktop));
    const auto dpr = desktop.devicePixelRatio();
    const auto crop = desktop.copy(QRectF(local.topLeft() * dpr, local.size() * dpr).toRect());
    QCOMPARE(crop.size(), QSize(6, 4));
    for (int y = 0; y < crop.height(); ++y) {
        for (int x = 0; x < crop.width(); ++x) {
            QCOMPARE(crop.pixelColor(x, y), primary.pixelColor(x / 2, y / 2));
        }
    }
}

void KWinImageTest::monitorAbovePrimary()
{
    QImage above(2, 2, QImage::Format_RGB32);
    above.fill(Qt::blue);
    ImageMetaData::setLogicalXY(above, 1, -2);
    QImage primary(4, 1, QImage::Format_RGB32);
    primary.fill(Qt::red);
    ImageMetaData::setLogicalXY(primary, 0, 0);

    const auto desktop = KWinImage::combinedImage({above, primary});
    QCOMPARE(desktop.size(), QSize(4, 3));
    QCOMPARE(ImageMetaData::logicalXY(desktop), QPointF(0, -2));
    QCOMPARE(desktop.pixelColor(0, 0), QColor(Qt::transparent));
    QCOMPARE(desktop.pixelColor(1, 0), QColor(Qt::blue));
    QCOMPARE(desktop.pixelColor(2, 1), QColor(Qt::blue));
    QCOMPARE(desktop.pixelColor(3, 1), QColor(Qt::transparent));
    QCOMPARE(desktop.pixelColor(2, 2), QColor(Qt::red));
}

void KWinImageTest::readPipe_data()
{
    QTest::addColumn<int>("stride");
    QTest::addColumn<QByteArray>("bytes");
    QTest::addColumn<bool>("complete");

    // Two RGB888 pixels, one per row. QImage aligns each row to four bytes.
    QTest::newRow("packed") << 3 << QByteArray::fromHex("ff0000 0000ff") << true;
    QTest::newRow("native") << 4 << QByteArray::fromHex("ff0000aa 0000ffbb") << true;
    QTest::newRow("extra-padding") << 5 << QByteArray::fromHex("ff0000aaaa 0000ffbbbb") << true;
    QTest::newRow("invalid-stride") << 2 << QByteArray::fromHex("ff0000 0000ff") << false;
    QTest::newRow("short-native") << 4 << QByteArray::fromHex("ff0000aa 0000ff") << false;
    QTest::newRow("short-pixel") << 3 << QByteArray::fromHex("ff0000 0000") << false;
    QTest::newRow("short-padding") << 5 << QByteArray::fromHex("ff0000aaaa 0000ffbb") << false;
}

void KWinImageTest::readPipe()
{
    QFETCH(int, stride);
    QFETCH(QByteArray, bytes);
    QFETCH(bool, complete);

    int fds[2];
    QVERIFY(::pipe(fds) == 0);
    QFile reader;
    QFile writer;
    QVERIFY(reader.open(fds[0], QIODevice::ReadOnly, QFileDevice::AutoCloseHandle));
    QVERIFY(writer.open(fds[1], QIODevice::WriteOnly, QFileDevice::AutoCloseHandle));
    QCOMPARE(writer.write(bytes), bytes.size());
    writer.close();

    QImage image(1, 2, QImage::Format_RGB888);
    QCOMPARE(KWinImage::readImagePixels(reader, image, {{QStringLiteral("stride"), stride}}), complete);
    if (complete) {
        QCOMPARE(image.pixelColor(0, 0), QColor(Qt::red));
        QCOMPARE(image.pixelColor(0, 1), QColor(Qt::blue));
    }
}

QTEST_APPLESS_MAIN(KWinImageTest)

#include "KWinImageTest.moc"
