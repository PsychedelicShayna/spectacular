/* SPDX-FileCopyrightText: 2021 Vlad Zahorodnii <vlad.zahorodnii@kde.org>
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#pragma once

#include <QImage>
#include <QVariantMap>

class QFile;

namespace KWinImage
{
QRectF imageGeometry(const QImage &image);
QImage combinedImage(const QList<QImage> &images);
bool readImagePixels(QFile &file, QImage &image, const QVariantMap &metadata);
}
