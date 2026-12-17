/*
 * SPDX-FileCopyrightText: 2026 Alexandra Shayna Kömmerling
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#include "VoidTileProvider.h"

#include <QPainter>

using namespace Qt::StringLiterals;

VoidTileProvider::VoidTileProvider()
    : QQuickImageProvider(QQuickImageProvider::Image)
{
}

QColor VoidTileProvider::secondTone(const QColor &tone)
{
    constexpr qreal step = 0.04;
    const auto hsl = tone.toHsl();
    const qreal lightness = hsl.lightnessF();
    const qreal shifted = lightness >= step ? lightness - step : lightness + step;
    return QColor::fromHslF(hsl.hslHueF(), hsl.hslSaturationF(), shifted);
}

QImage VoidTileProvider::requestImage(const QString &id, QSize *size, const QSize &requestedSize)
{
    Q_UNUSED(requestedSize)
    // The id is a bare hex colour; QColor wants the leading '#'.
    QColor tone(u"#"_s + id);
    if (!tone.isValid()) {
        tone = QColor(48, 48, 48);
    }

    QImage tile(SquareSize * 2, SquareSize * 2, QImage::Format_RGB32);
    tile.fill(tone);
    QPainter painter(&tile);
    const QColor second = secondTone(tone);
    painter.fillRect(SquareSize, 0, SquareSize, SquareSize, second);
    painter.fillRect(0, SquareSize, SquareSize, SquareSize, second);
    painter.end();

    if (size) {
        *size = tile.size();
    }
    return tile;
}
