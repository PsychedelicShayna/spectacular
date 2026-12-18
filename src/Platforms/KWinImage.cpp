/* SPDX-FileCopyrightText: 2021 Vlad Zahorodnii <vlad.zahorodnii@kde.org>
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#include "KWinImage.h"
#include "ImageMetaData.h"

#include <QDataStream>
#include <QFile>
#include <QPainter>

#include <algorithm>
#include <cmath>
#include <cstring>
#include <limits>

using namespace Qt::StringLiterals;

namespace KWinImage
{
QRectF imageGeometry(const QImage &image)
{
    return {ImageMetaData::logicalXY(image), image.deviceIndependentSize()};
}

QImage combinedImage(const QList<QImage> &images)
{
    if (images.empty()) {
        return {};
    }
    if (images.size() == 1) {
        return images.constFirst();
    }
    QRectF imageRect;
    qreal maxDpr = 0;
    ImageMetaData::SubGeometryList geometryList;
    geometryList.reserve(images.size());
    for (const auto &image : images) {
        const auto dpr = image.devicePixelRatio();
        const auto rect = imageGeometry(image);
        maxDpr = std::max(maxDpr, dpr);
        imageRect |= rect;
        geometryList << ImageMetaData::subGeometryPropertyMap(rect, dpr);
    }
    static const auto finalFormat = QImage::Format_RGBA8888_Premultiplied;
    const bool allSameDpr = std::all_of(images.cbegin(), images.cend(), [maxDpr](const QImage &i){
        return i.devicePixelRatio() == maxDpr;
    });
    // With mixed scaling, use an integer DPR so integer-DPR sources remain crisp.
    const auto finalDpr = allSameDpr ? maxDpr : std::ceil(maxDpr);
    const auto pixelSize = imageRect.size() * finalDpr;
    constexpr auto maxDimension = std::numeric_limits<int>::max();
    if (!(pixelSize.width() <= maxDimension && pixelSize.height() <= maxDimension)) {
        return {};
    }
    QImage finalImage{pixelSize.toSize(), finalFormat};
    if (finalImage.isNull()) {
        return {};
    }
    finalImage.fill(Qt::transparent);
    QPainter painter(&finalImage);
    const auto origin = imageRect.topLeft();
    for (const auto &image : images) {
        const auto rect = imageGeometry(image);
        const auto target = QRectF{(rect.topLeft() - origin) * finalDpr, rect.size() * finalDpr}.toRect();
        if (target.size() == image.size()) {
            painter.drawImage(target, image);
        } else {
            const auto dpr = image.devicePixelRatio();
            const auto interpolation = std::floor(dpr) == dpr ? Qt::FastTransformation : Qt::SmoothTransformation;
            const auto scaled = image.scaled(target.size(), Qt::IgnoreAspectRatio, interpolation);
            if (scaled.isNull()) {
                return {};
            }
            painter.drawImage(target, scaled);
        }
    }
    painter.end();
    // Paint in physical pixels, then record the global logical coordinate space.
    finalImage.setDevicePixelRatio(finalDpr);
    ImageMetaData::setLogicalXY(finalImage, origin.x(), origin.y());
    ImageMetaData::setSubGeometryList(finalImage, geometryList);
    return finalImage;
}

bool readImagePixels(QFile &file, QImage &image, const QVariantMap &metadata)
{
    const qint64 imageStride = image.bytesPerLine();
    bool ok;
    const qint64 sourceStride = metadata.value(u"stride"_s, imageStride).toLongLong(&ok);
    const qint64 pixelBytesPerRow = (qint64(image.width()) * image.depth() + 7) / 8;
    if (!ok || sourceStride < pixelBytesPerRow) {
        return false;
    }

    const auto imageBytes = image.sizeInBytes();
    auto *bits = reinterpret_cast<char *>(image.bits());
    std::memset(bits, 0, imageBytes);
    QDataStream stream(&file);
    if (sourceStride == imageStride) {
        return stream.readRawData(bits, imageBytes) == imageBytes && stream.status() == QDataStream::Ok;
    }

    // The compositor's row alignment can differ from QImage's. Consume the
    // entire source row without copying excess padding into the next row.
    const auto bytesToRead = std::min(sourceStride, imageStride);
    const auto padding = sourceStride - bytesToRead;
    for (int row = 0; row < image.height(); ++row) {
        if (stream.readRawData(bits + row * imageStride, bytesToRead) != bytesToRead
            || (padding > 0 && stream.skipRawData(padding) != padding)) {
            return false;
        }
    }
    return stream.status() == QDataStream::Ok;
}
}
