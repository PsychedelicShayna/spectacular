/*
 * SPDX-FileCopyrightText: 2026 Alexandra Shayna Kömmerling
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#pragma once

#include <QQuickAsyncImageProvider>

class HistoryStore;

class HistoryThumbnailProvider : public QQuickAsyncImageProvider
{
public:
    explicit HistoryThumbnailProvider(HistoryStore *store);

    QQuickImageResponse *requestImageResponse(const QString &id, const QSize &requestedSize) override;

private:
    HistoryStore *const m_store;
};
