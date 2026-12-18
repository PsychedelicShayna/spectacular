/*
 * SPDX-FileCopyrightText: 2026 Alexandra Shayna Kömmerling
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#include "HistoryThumbnailProvider.h"

#include "HistoryStore.h"

#include <KFileItem>
#include <KIO/PreviewJob>

#include <QImageReader>
#include <QPointer>
#include <QQuickTextureFactory>

namespace
{
class HistoryThumbnailResponse : public QQuickImageResponse
{
public:
    QQuickTextureFactory *textureFactory() const override
    {
        return QQuickTextureFactory::textureFactoryForImage(m_image);
    }

    void complete(const QImage &image)
    {
        m_image = image;
        Q_EMIT finished();
    }

private:
    QImage m_image;
};
}

HistoryThumbnailProvider::HistoryThumbnailProvider(HistoryStore *store)
    : m_store(store)
{
}

QQuickImageResponse *HistoryThumbnailProvider::requestImageResponse(const QString &id, const QSize &requestedSize)
{
    auto response = new HistoryThumbnailResponse;
    const QPointer guardedResponse(response);
    const QString historyId = id.section(u'/', 0, 0);
    const QSize size = requestedSize.isValid() ? requestedSize : QSize(256, 256);

    QMetaObject::invokeMethod(
        m_store,
        [store = m_store, guardedResponse, historyId, size] {
            if (!guardedResponse) {
                return;
            }
            const auto record = store->findById(historyId);
            if (!record || !record->isAvailable()) {
                QMetaObject::invokeMethod(guardedResponse, [guardedResponse] {
                    if (guardedResponse) {
                        guardedResponse->complete({});
                    }
                });
                return;
            }

            const QUrl url = record->url;
            auto job = KIO::filePreview(KFileItemList{KFileItem(url)}, size);
            // The library can be edited in place twice within the same timestamp tick.
            // Let the revisioned QML URL own caching, not a second cache keyed by path.
            job->setScaleType(KIO::PreviewJob::Scaled);
            job->setIgnoreMaximumSize(true);
            QObject::connect(job, &KIO::PreviewJob::generated, guardedResponse, [guardedResponse](const KFileItem &, const QImage &image) {
                if (guardedResponse) {
                    guardedResponse->complete(image);
                }
            });
            QObject::connect(job, &KIO::PreviewJob::failed, guardedResponse, [guardedResponse, url, size](const KFileItem &) {
                if (!guardedResponse) {
                    return;
                }
                QImageReader reader(url.toLocalFile());
                reader.setAutoTransform(true);
                const QImage image = reader.read();
                guardedResponse->complete(image.scaled(size, Qt::KeepAspectRatio, Qt::SmoothTransformation));
            });
        },
        Qt::QueuedConnection);
    return response;
}
