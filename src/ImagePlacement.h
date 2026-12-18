/* SPDX-FileCopyrightText: 2026 Alexandra Shayna Kömmerling
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#pragma once

#include <QPointF>
#include <QRectF>
#include <QSize>
#include <QSizeF>

// Where an image placed into an annotation document lands, kept apart from SpectacleCore so
// the maths can be tested without the application around it. A document ratio of zero or
// less, as an empty document reports, counts as 1.

// The rectangle's origin moved onto the document's pixel grid; the size is kept.
QRectF snapToPixelGrid(const QRectF &rect, qreal documentDpr);

// One source pixel per document pixel, centred on `center` and snapped to the grid. Only the
// source's pixel size counts: its own device pixel ratio (an @2x file, a HiDPI clipboard) is
// deliberately ignored.
QRectF imagePlacementRect(const QSize &sourcePixels, qreal documentDpr, const QPointF &center);

// Whether an image of `size` is wider or taller than `bounds`, and so needs the fit question.
bool imageExceeds(const QSizeF &size, const QRectF &bounds);
