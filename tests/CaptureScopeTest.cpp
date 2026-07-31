// SPDX-FileCopyrightText: 2026 Alexandra Shayna Kömmerling
// SPDX-License-Identifier: LGPL-2.1-or-later

#include "Gui/CaptureScope.h"

#include <QTest>

class CaptureScopeTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void topmostFrozenWindowWins();
    void transientFamilyUsesFrozenUnion();
    void unavailableWindowFallsThrough();
    void monitorUsesRegionThenPointer();
    void allScreensUsesExplicitBounds();
};

void CaptureScopeTest::topmostFrozenWindowWins()
{
    FrozenCaptureState state;
    state.windows = {
        {2, 0, {20, 20, 40, 40}, {22, 22, 36, 36}, true},
        {1, 0, {0, 0, 100, 100}, {2, 2, 96, 96}, true},
    };

    const auto result = resolveCaptureScope(CaptureScopeKind::Window, {30, 30}, {}, {0, 0, 200, 100}, state);
    QVERIFY(result.available);
    QCOMPARE(result.scope, CaptureScopeKind::Window);
    QCOMPARE(result.rect, QRectF(20, 20, 40, 40));
}

void CaptureScopeTest::transientFamilyUsesFrozenUnion()
{
    FrozenCaptureState state;
    state.windows = {
        {11, 10, {80, 10, 40, 30}, {82, 12, 36, 26}, true},
        {10, 0, {10, 10, 80, 70}, {12, 12, 76, 66}, true},
    };

    const auto result = resolveCaptureScope(CaptureScopeKind::Window, {100, 20}, {}, {0, 0, 200, 100}, state);
    QVERIFY(result.available);
    QCOMPARE(result.rect, QRectF(10, 10, 110, 70));
}

void CaptureScopeTest::unavailableWindowFallsThrough()
{
    FrozenCaptureState state;
    state.windows = {
        {2, 0, {0, 0, 100, 100}, {}, false},
        {1, 0, {0, 0, 100, 100}, {}, true},
    };

    const auto result = resolveCaptureScope(CaptureScopeKind::Window, {20, 20}, {}, {0, 0, 100, 100}, state);
    QVERIFY(result.available);
    QCOMPARE(result.rect, QRectF(0, 0, 100, 100));

    state.windows[1].available = false;
    QVERIFY(!resolveCaptureScope(CaptureScopeKind::Window, {20, 20}, {}, {0, 0, 100, 100}, state).available);
}

void CaptureScopeTest::monitorUsesRegionThenPointer()
{
    FrozenCaptureState state;
    state.monitors = {{0, 0, 100, 100}, {100, 0, 100, 100}};

    auto result = resolveCaptureScope(CaptureScopeKind::Monitor, {150, 50}, {10, 10, 20, 20}, {0, 0, 200, 100}, state);
    QVERIFY(result.available);
    QCOMPARE(result.rect, QRectF(0, 0, 100, 100));

    result = resolveCaptureScope(CaptureScopeKind::Monitor, {150, 50}, {}, {0, 0, 200, 100}, state);
    QVERIFY(result.available);
    QCOMPARE(result.rect, QRectF(100, 0, 100, 100));
}

void CaptureScopeTest::allScreensUsesExplicitBounds()
{
    const QRectF screens(-100, 0, 300, 100);
    const auto result = resolveCaptureScope(CaptureScopeKind::AllScreens, {}, {}, screens, {});
    QVERIFY(result.available);
    QCOMPARE(result.scope, CaptureScopeKind::AllScreens);
    QCOMPARE(result.rect, screens);
}

QTEST_MAIN(CaptureScopeTest)

#include "CaptureScopeTest.moc"
