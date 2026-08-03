/* SPDX-FileCopyrightText: 2026 Alexandra Shayna Kömmerling
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#include "CaptureScope.h"

#include <QSet>

namespace
{
const FrozenWindow *windowById(const FrozenCaptureState &state, quint32 id)
{
    for (const auto &window : state.windows) {
        if (window.id == id) {
            return &window;
        }
    }
    return nullptr;
}

quint32 rootTransientId(const FrozenCaptureState &state, const FrozenWindow &window)
{
    quint32 result = window.id;
    quint32 parent = window.transientFor;
    QSet<quint32> visited{result};
    while (parent != 0 && !visited.contains(parent)) {
        const auto parentWindow = windowById(state, parent);
        if (!parentWindow || !parentWindow->available) {
            break;
        }
        visited.insert(parent);
        result = parent;
        parent = parentWindow->transientFor;
    }
    return result;
}

bool belongsToTransientRoot(const FrozenCaptureState &state, const FrozenWindow &window, quint32 rootId)
{
    if (window.id == rootId) {
        return true;
    }
    quint32 parent = window.transientFor;
    QSet<quint32> visited{window.id};
    while (parent != 0 && !visited.contains(parent)) {
        if (parent == rootId) {
            return true;
        }
        visited.insert(parent);
        const auto parentWindow = windowById(state, parent);
        if (!parentWindow) {
            return false;
        }
        parent = parentWindow->transientFor;
    }
    return false;
}

CaptureScopeResolution resolveWindow(const QPointF &pointer, const FrozenCaptureState &state)
{
    for (const auto &window : state.windows) {
        const auto hitRect = window.frameRect.isEmpty() ? window.clientRect : window.frameRect;
        if (!window.available || hitRect.isEmpty() || !hitRect.contains(pointer)) {
            continue;
        }
        const auto rootId = rootTransientId(state, window);
        QRectF bounds;
        for (const auto &candidate : state.windows) {
            if (!candidate.available || !belongsToTransientRoot(state, candidate, rootId)) {
                continue;
            }
            const auto rect = candidate.frameRect.isEmpty() ? candidate.clientRect : candidate.frameRect;
            bounds = bounds.isEmpty() ? rect : bounds.united(rect);
        }
        return {CaptureScopeKind::Window, bounds, !bounds.isEmpty()};
    }
    return {CaptureScopeKind::Window, {}, false};
}

CaptureScopeResolution resolveMonitor(const QPointF &pointer, const FrozenCaptureState &state)
{
    for (const auto &monitor : state.monitors) {
        if (monitor.contains(pointer)) {
            return {CaptureScopeKind::Monitor, monitor, true};
        }
    }
    return {CaptureScopeKind::Monitor, {}, false};
}

CaptureScopeResolution resolvePointer(const QPointF &pointer, const QRectF &screensRect, const FrozenCaptureState &state)
{
    auto result = resolveWindow(pointer, state);
    if (result.available) {
        return result;
    }

    result = resolveMonitor(pointer, state);
    if (result.available) {
        return result;
    }

    return {CaptureScopeKind::AllScreens, screensRect, !screensRect.isEmpty()};
}
}

CaptureScopeResolution
resolveCaptureScope(CaptureScopeKind scope, const QPointF &pointer, const QRectF &region, const QRectF &screensRect, const FrozenCaptureState &state)
{
    const bool inside = !region.isEmpty() && region.normalized().contains(pointer);
    if (!inside || scope == CaptureScopeKind::Region || scope == CaptureScopeKind::AllScreens) {
        return resolvePointer(pointer, screensRect, state);
    }

    if (scope == CaptureScopeKind::Window) {
        const auto monitor = resolveMonitor(pointer, state);
        if (monitor.available) {
            return monitor;
        }
    }

    return {CaptureScopeKind::AllScreens, screensRect, !screensRect.isEmpty()};
}
