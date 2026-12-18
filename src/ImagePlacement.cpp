/* SPDX-FileCopyrightText: 2026 Alexandra Shayna Kömmerling
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#include "ImagePlacement.h"

#include <QtMath>

static qreal effectiveDpr(qreal documentDpr)
{
    return documentDpr > 0 ? documentDpr : 1.0;
}

QRectF snapToPixelGrid(const QRectF &rect, qreal documentDpr)
{
    // The image stays sharp and a fitted canvas does not gain a pixel, at fractional ratios too.
    const qreal dpr = effectiveDpr(documentDpr);
    const QPointF topLeft(qRound(rect.x() * dpr) / dpr, qRound(rect.y() * dpr) / dpr);
    return QRectF(topLeft, rect.size());
}

QRectF imagePlacementRect(const QSize &sourcePixels, qreal documentDpr, const QPointF &center)
{
    const QSizeF size = QSizeF(sourcePixels) / effectiveDpr(documentDpr);
    return snapToPixelGrid(QRectF(center - QPointF(size.width() / 2, size.height() / 2), size), documentDpr);
}

bool imageExceeds(const QSizeF &size, const QRectF &bounds)
{
    return size.width() > bounds.width() || size.height() > bounds.height();
}
