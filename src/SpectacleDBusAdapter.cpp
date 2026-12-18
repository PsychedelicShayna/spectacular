/* This file is part of Spectacle, the KDE screenshot utility
 * SPDX-FileCopyrightText: 2015 Boudhayan Gupta <bgupta@kde.org>
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#include "SpectacleDBusAdapter.h"
#include "Platforms/ImagePlatform.h"
#include "settings.h"

SpectacleDBusAdapter::SpectacleDBusAdapter(SpectacleCore *parent)
    : QDBusAbstractAdaptor(parent)
{
    setAutoRelaySignals(false);
}

inline SpectacleCore *SpectacleDBusAdapter::parent() const
{
    return static_cast<SpectacleCore *>(QObject::parent());
}

// A capture overlay holding drawings is never replaced from outside it. Callers wait for a result
// signal, so a refused request reports one.
static const auto s_drawingsKept = QStringLiteral("The capture overlay holds drawings");

void SpectacleDBusAdapter::FullScreen(int includeMousePointer)
{
    if (parent()->protectAnnotatedOverlay()) {
        Q_EMIT ScreenshotFailed(s_drawingsKept);
        return;
    }
    parent()->takeNewScreenshot(CaptureModeModel::AllScreens, 0, (includeMousePointer == -1) ? Settings::includePointer() : includeMousePointer, true);
}

void SpectacleDBusAdapter::CurrentScreen(int includeMousePointer)
{
    if (parent()->protectAnnotatedOverlay()) {
        Q_EMIT ScreenshotFailed(s_drawingsKept);
        return;
    }
    parent()->takeNewScreenshot(CaptureModeModel::CurrentScreen, 0, (includeMousePointer == -1) ? Settings::includePointer() : includeMousePointer, true);
}

void SpectacleDBusAdapter::ActiveWindow(int includeWindowDecorations, int includeMousePointer, int includeWindowShadow)
{
    if (parent()->protectAnnotatedOverlay()) {
        Q_EMIT ScreenshotFailed(s_drawingsKept);
        return;
    }
    parent()->takeNewScreenshot(CaptureModeModel::ActiveWindow,
                                0,
                                (includeMousePointer == -1) ? Settings::includePointer() : includeMousePointer,
                                includeWindowDecorations == -1 ? Settings::includeDecorations() : includeWindowDecorations,
                                includeWindowShadow == -1 ? Settings::includeShadow() : includeWindowShadow);
}

void SpectacleDBusAdapter::WindowUnderCursor(int includeWindowDecorations, int includeMousePointer, int includeWindowShadow)
{
    if (parent()->protectAnnotatedOverlay()) {
        Q_EMIT ScreenshotFailed(s_drawingsKept);
        return;
    }
    parent()->takeNewScreenshot(CaptureModeModel::WindowUnderCursor,
                                0,
                                (includeMousePointer == -1) ? Settings::includePointer() : includeMousePointer,
                                includeWindowDecorations == -1 ? Settings::includeDecorations() : includeWindowDecorations,
                                includeWindowShadow == -1 ? Settings::includeShadow() : includeWindowShadow);
}

void SpectacleDBusAdapter::RectangularRegion(int includeMousePointer)
{
    if (parent()->protectAnnotatedOverlay()) {
        Q_EMIT ScreenshotFailed(s_drawingsKept);
        return;
    }
    parent()->takeNewScreenshot(CaptureModeModel::RectangularRegion,
                                0,
                                (includeMousePointer == -1) ? Settings::includePointer() : includeMousePointer,
                                false);
}

void SpectacleDBusAdapter::RecordRegion(int includeMousePointer)
{
    if (parent()->protectAnnotatedOverlay()) {
        Q_EMIT RecordingFailed(s_drawingsKept);
        return;
    }
    parent()->startRecording(VideoPlatform::Region, includeMousePointer == -1 ? Settings::videoIncludePointer() : includeMousePointer);
}

void SpectacleDBusAdapter::RecordScreen(int includeMousePointer)
{
    if (parent()->protectAnnotatedOverlay()) {
        Q_EMIT RecordingFailed(s_drawingsKept);
        return;
    }
    parent()->startRecording(VideoPlatform::Screen, includeMousePointer == -1 ? Settings::videoIncludePointer() : includeMousePointer);
}

void SpectacleDBusAdapter::RecordWindow(int includeMousePointer)
{
    if (parent()->protectAnnotatedOverlay()) {
        Q_EMIT RecordingFailed(s_drawingsKept);
        return;
    }
    parent()->startRecording(VideoPlatform::Window, includeMousePointer == -1 ? Settings::videoIncludePointer() : includeMousePointer);
}

void SpectacleDBusAdapter::OpenWithoutScreenshot()
{
    parent()->initGuiNoScreenshot();
}

#include "moc_SpectacleDBusAdapter.cpp"
