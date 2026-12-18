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
    void insidePromotesScope();
    void outsideSnapsToWindow();
    void movingBetweenWindowsKeepsWindowScope();
    void allScreensLoopsBackToWindow();
    void monitorToWindowOnAnotherMonitor();
    void missingWindowFallsBackToMonitor();
    void sharedEdgesBelongToTheNextScreen();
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
    const auto fallback = resolveCaptureScope(CaptureScopeKind::Window, {20, 20}, {}, {0, 0, 100, 100}, state);
    QVERIFY(fallback.available);
    QCOMPARE(fallback.scope, CaptureScopeKind::AllScreens);
}

void CaptureScopeTest::insidePromotesScope()
{
    FrozenCaptureState state;
    state.monitors = {{0, 0, 100, 100}, {100, 0, 100, 100}};
    const QRectF screens(0, 0, 200, 100);

    auto result = resolveCaptureScope(CaptureScopeKind::Window, {20, 20}, {10, 10, 40, 40}, screens, state);
    QVERIFY(result.available);
    QCOMPARE(result.scope, CaptureScopeKind::Monitor);
    QCOMPARE(result.rect, QRectF(0, 0, 100, 100));

    result = resolveCaptureScope(CaptureScopeKind::Monitor, {20, 20}, result.rect, screens, state);
    QVERIFY(result.available);
    QCOMPARE(result.scope, CaptureScopeKind::AllScreens);
    QCOMPARE(result.rect, screens);
}

void CaptureScopeTest::outsideSnapsToWindow()
{
    FrozenCaptureState state;
    state.windows = {{1, 0, {120, 10, 40, 40}, {}, true}};
    state.monitors = {{0, 0, 100, 100}, {100, 0, 100, 100}};

    const auto result = resolveCaptureScope(CaptureScopeKind::Window, {130, 20}, {10, 10, 40, 40}, {0, 0, 200, 100}, state);
    QVERIFY(result.available);
    QCOMPARE(result.scope, CaptureScopeKind::Window);
    QCOMPARE(result.rect, QRectF(120, 10, 40, 40));
}

void CaptureScopeTest::movingBetweenWindowsKeepsWindowScope()
{
    FrozenCaptureState state;
    state.windows = {
        {2, 0, {120, 10, 40, 40}, {}, true},
        {1, 0, {10, 10, 40, 40}, {}, true},
    };
    state.monitors = {{0, 0, 200, 100}};

    const auto result = resolveCaptureScope(CaptureScopeKind::Window, {130, 20}, {10, 10, 40, 40}, {0, 0, 200, 100}, state);
    QVERIFY(result.available);
    QCOMPARE(result.scope, CaptureScopeKind::Window);
    QCOMPARE(result.rect, QRectF(120, 10, 40, 40));
}

void CaptureScopeTest::allScreensLoopsBackToWindow()
{
    FrozenCaptureState state;
    state.windows = {{1, 0, {20, 10, 40, 40}, {}, true}};
    state.monitors = {{0, 0, 100, 100}};

    const auto result = resolveCaptureScope(CaptureScopeKind::AllScreens, {30, 20}, {0, 0, 100, 100}, {0, 0, 100, 100}, state);
    QVERIFY(result.available);
    QCOMPARE(result.scope, CaptureScopeKind::Window);
    QCOMPARE(result.rect, QRectF(20, 10, 40, 40));
}

void CaptureScopeTest::monitorToWindowOnAnotherMonitor()
{
    FrozenCaptureState state;
    state.windows = {{1, 0, {120, 10, 40, 40}, {}, true}};
    state.monitors = {{0, 0, 100, 100}, {100, 0, 100, 100}};

    const auto result = resolveCaptureScope(CaptureScopeKind::Monitor, {130, 20}, {0, 0, 100, 100}, {0, 0, 200, 100}, state);
    QVERIFY(result.available);
    QCOMPARE(result.scope, CaptureScopeKind::Window);
    QCOMPARE(result.rect, QRectF(120, 10, 40, 40));
}

void CaptureScopeTest::missingWindowFallsBackToMonitor()
{
    FrozenCaptureState state;
    state.monitors = {{0, 0, 100, 100}, {100, 0, 100, 100}};

    const auto result = resolveCaptureScope(CaptureScopeKind::Region, {150, 50}, {10, 10, 20, 20}, {0, 0, 200, 100}, state);
    QVERIFY(result.available);
    QCOMPARE(result.scope, CaptureScopeKind::Monitor);
    QCOMPARE(result.rect, QRectF(100, 0, 100, 100));
}

void CaptureScopeTest::sharedEdgesBelongToTheNextScreen()
{
    FrozenCaptureState state;
    state.monitors = {{0, 0, 100, 100}, {100, 0, 100, 100}, {0, 100, 100, 100}};
    const QRectF screens(0, 0, 200, 200);
    const auto right = resolveCaptureScope(CaptureScopeKind::Monitor, {100, 50}, state.monitors[0], screens, state);
    QCOMPARE(right.scope, CaptureScopeKind::Monitor);
    QCOMPARE(right.rect, state.monitors[1]);
    const auto below = resolveCaptureScope(CaptureScopeKind::Monitor, {50, 100}, state.monitors[0], screens, state);
    QCOMPARE(below.rect, state.monitors[2]);

    state.windows = {{1, 0, state.monitors[0], {}, true}, {2, 0, state.monitors[1], {}, true}};
    const auto window = resolveCaptureScope(CaptureScopeKind::Window, {100, 50}, state.monitors[0], screens, state);
    QCOMPARE(window.scope, CaptureScopeKind::Window);
    QCOMPARE(window.rect, state.monitors[1]);
}

QTEST_MAIN(CaptureScopeTest)

#include "CaptureScopeTest.moc"
