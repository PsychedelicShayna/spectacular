/*
 * SPDX-FileCopyrightText: 2026 Alexandra Shayna Kömmerling
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#pragma once

#include <QQuickImageProvider>

/**
 * Serves `image://voidtile/<rrggbb>`: one 32×32 checkerboard tile of 16 px squares for the
 * area around the canvas. The first tone is the requested colour; the second differs from it
 * by 4 % lightness, darker unless that would clip. QML tiles it with `Image.Tile`, so the void
 * needs no shader and renders the same with every scene graph backend.
 */
class VoidTileProvider : public QQuickImageProvider
{
public:
    static constexpr int SquareSize = 16;

    VoidTileProvider();

    QImage requestImage(const QString &id, QSize *size, const QSize &requestedSize) override;

    static QColor secondTone(const QColor &tone);
};
