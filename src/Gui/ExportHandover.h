/* SPDX-FileCopyrightText: 2026 Alexandra Shayna Kömmerling
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#pragma once

#include "ExportManager.h"

#include <QColorSpace>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QImageReader>
#include <QUrl>

#include <memory>

// Handing an export target to another application as a file: a drag, a hook or Open With.
namespace ExportHandover
{

// Reads exactly the named file. Given a file name, QImageReader retries "<name>.<suffix>"
// siblings when the file cannot be opened, which would hand over another image.
inline QImage readExactFile(const QString &path, QString *error = nullptr)
{
    QFile file(path);
    if (!QFileInfo(path).isFile() || !file.open(QIODevice::ReadOnly)) {
        if (error) {
            *error = file.errorString();
        }
        return {};
    }
    // Given a QFile, Qt still takes its suffix as a hint and falls back to the content.
    QImageReader reader(&file);
    reader.setAutoTransform(true);
    const QImage image = reader.read();
    if (image.isNull() && error) {
        *error = reader.errorString();
    }
    return image;
}

// Whether two images hold the same colours. When their formats differ, both are widened to
// 16-bit straight alpha, which holds every integer format without loss and keeps the colour
// of transparent pixels; floating-point formats are never treated as equal across formats.
inline bool samePixels(const QImage &a, const QImage &b)
{
    if (a.size() != b.size() || a.colorSpace() != b.colorSpace()) {
        return false;
    }
    if (a.format() == b.format()) {
        return a == b;
    }
    const auto isFloat = [](const QImage &image) {
        return image.pixelFormat().typeInterpretation() == QPixelFormat::FloatingPoint;
    };
    if (isFloat(a) || isFloat(b)) {
        return false;
    }
    return a.convertToFormat(QImage::Format_RGBA64) == b.convertToFormat(QImage::Format_RGBA64);
}

struct File {
    QUrl url;
    // Holds a staged copy until the receiver is done with it; null for the subject's own file.
    std::shared_ptr<QFile> lease;
    // The exported pixels the file holds.
    QImage pixels;
};

// The file holding exactly the target's exported pixels. With reuseOwnFile, a clean target's
// own file is handed over, but only while it still decodes to those pixels: it may have been
// replaced on disk or saved lossily. Otherwise the pixels are staged as a temporary PNG.
// An empty url means nothing could be staged.
inline File stage(const ExportManager::ExportTarget &target, bool reuseOwnFile)
{
    File result;
    result.pixels = ExportManager::exportedImage(target.image);
    if (result.pixels.isNull()) {
        return result;
    }
    if (reuseOwnFile && !target.dirty && target.saveUrl.isLocalFile()) {
        const QImage file = readExactFile(target.saveUrl.toLocalFile());
        if (samePixels(file, result.pixels)) {
            result.url = target.saveUrl;
            return result;
        }
    }
    result.lease = ExportManager::instance()->tempLease(target);
    if (result.lease) {
        result.url = QUrl::fromLocalFile(result.lease->fileName());
    }
    return result;
}

}
