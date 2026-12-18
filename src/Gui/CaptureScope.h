/* SPDX-FileCopyrightText: 2026 Alexandra Shayna Kömmerling
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#pragma once

#include <QList>
#include <QRectF>
#include <QtTypes>

struct FrozenWindow {
    quint32 id = 0;
    quint32 transientFor = 0;
    QRectF frameRect;
    QRectF clientRect;
    bool available = false;

    bool operator==(const FrozenWindow &other) const = default;
};

struct FrozenCaptureState {
    // Topmost first.
    QList<FrozenWindow> windows;
    QList<QRectF> monitors;

    bool operator==(const FrozenCaptureState &other) const = default;
};

enum class CaptureScopeKind {
    Region,
    Window,
    Monitor,
    AllScreens,
};

struct CaptureScopeResolution {
    CaptureScopeKind scope = CaptureScopeKind::Region;
    QRectF rect;
    bool available = false;
};

CaptureScopeResolution
resolveCaptureScope(CaptureScopeKind scope, const QPointF &pointer, const QRectF &region, const QRectF &screensRect, const FrozenCaptureState &state);
