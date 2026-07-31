/*
 * SPDX-FileCopyrightText: 2026 Alexandra Shayna Kömmerling
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#include "ExportHooks.h"

#include <KConfigGroup>

#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTest>

using namespace Qt::StringLiterals;

class ExportHooksTest : public QObject
{
    Q_OBJECT

private:
    KSharedConfig::Ptr config() const;

    QTemporaryDir m_configDir;

private Q_SLOTS:
    void placeholderIsSubstitutedInPlace();
    void pathIsAppendedWithoutPlaceholder();
    void storeRoundTripsOrderAndFields();
    void storeDropsRemovedAndInvalidHooks();
    void enabledHooksAreFilteredWithoutDeletion();
    void successfulRunReportsNothing();
    void missingProgramReportsStartFailure();
    void nonZeroExitReportsCodeAndStandardError();
};

KSharedConfig::Ptr ExportHooksTest::config() const
{
    return KSharedConfig::openConfig(m_configDir.filePath(u"hookstestrc"_s), KConfig::SimpleConfig);
}

void ExportHooksTest::placeholderIsSubstitutedInPlace()
{
    const auto resolved = ExportHook::resolveArguments({u"--upload"_s, u"file={file}"_s, u"--quiet"_s}, u"/tmp/shot.png"_s);
    QCOMPARE(resolved, QStringList({u"--upload"_s, u"file=/tmp/shot.png"_s, u"--quiet"_s}));
}

void ExportHooksTest::pathIsAppendedWithoutPlaceholder()
{
    QCOMPARE(ExportHook::resolveArguments({u"--upload"_s}, u"/tmp/shot.png"_s), QStringList({u"--upload"_s, u"/tmp/shot.png"_s}));
    QCOMPARE(ExportHook::resolveArguments({}, u"/tmp/shot.png"_s), QStringList({u"/tmp/shot.png"_s}));
}

void ExportHooksTest::storeRoundTripsOrderAndFields()
{
    ExportHook first{u"id-1"_s, u"Upload"_s, u"curl"_s, {u"-F"_s, u"file=@{file}"_s}, u"cloud-upload"_s, true};
    ExportHook second{u"id-2"_s, u"Mail"_s, u"mailer"_s, {}, {}, false};
    ExportHookStore::save(config(), {first, second});

    const auto loaded = ExportHookStore::load(config());
    QCOMPARE(loaded.size(), 2);
    QCOMPARE(loaded.at(0).id, first.id);
    QCOMPARE(loaded.at(0).name, first.name);
    QCOMPARE(loaded.at(0).program, first.program);
    QCOMPARE(loaded.at(0).arguments, first.arguments);
    QCOMPARE(loaded.at(0).iconName, first.iconName);
    QVERIFY(loaded.at(0).enabled);
    QCOMPARE(loaded.at(1).id, second.id);
    QVERIFY(!loaded.at(1).enabled);

    ExportHookStore::save(config(), {second, first});
    const auto reordered = ExportHookStore::load(config());
    QCOMPARE(reordered.size(), 2);
    QCOMPARE(reordered.at(0).id, second.id);
    QCOMPARE(reordered.at(1).id, first.id);
}

void ExportHooksTest::storeDropsRemovedAndInvalidHooks()
{
    ExportHook keep{u"keep"_s, u"Keep"_s, u"true"_s, {}, {}, true};
    ExportHook drop{u"drop"_s, u"Drop"_s, u"false"_s, {}, {}, true};
    ExportHookStore::save(config(), {keep, drop});
    QCOMPARE(ExportHookStore::load(config()).size(), 2);

    ExportHookStore::save(config(), {keep});
    const auto loaded = ExportHookStore::load(config());
    QCOMPARE(loaded.size(), 1);
    QCOMPARE(loaded.at(0).id, keep.id);
    QVERIFY(!config()->group(u"ExportHook/drop"_s).exists());

    ExportHook nameless{u"bad-1"_s, {}, u"true"_s, {}, {}, true};
    ExportHook programless{u"bad-2"_s, u"No program"_s, {}, {}, {}, true};
    ExportHookStore::save(config(), {keep, nameless, programless});
    QCOMPARE(ExportHookStore::load(config()).size(), 1);
}

void ExportHooksTest::enabledHooksAreFilteredWithoutDeletion()
{
    ExportHook shown{u"on"_s, u"Shown"_s, u"true"_s, {}, {}, true};
    ExportHook hidden{u"off"_s, u"Hidden"_s, u"true"_s, {}, {}, false};
    ExportHookStore::save(config(), {shown, hidden});

    const auto all = ExportHookStore::load(config());
    QCOMPARE(all.size(), 2);

    int enabled = 0;
    for (const auto &hook : all) {
        enabled += hook.enabled ? 1 : 0;
    }
    QCOMPARE(enabled, 1);
}

void ExportHooksTest::successfulRunReportsNothing()
{
    QSignalSpy spy(ExportHookRunner::instance(), &ExportHookRunner::failed);
    ExportHookRunner::instance()->run({u"ok"_s, u"True"_s, u"true"_s, {}, {}, true}, u"/tmp/shot.png"_s);
    QVERIFY(!spy.wait(2000));
    QCOMPARE(spy.count(), 0);
}

void ExportHooksTest::missingProgramReportsStartFailure()
{
    QSignalSpy spy(ExportHookRunner::instance(), &ExportHookRunner::failed);
    ExportHookRunner::instance()->run({u"missing"_s, u"Absent"_s, u"spectacular-nonexistent-hook"_s, {}, {}, true}, u"/tmp/shot.png"_s);
    QVERIFY(spy.wait(5000));
    QCOMPARE(spy.count(), 1);
    QVERIFY(spy.first().first().toString().contains(u"could not start"_s));
    QVERIFY(spy.first().first().toString().contains(u"Absent"_s));
}

void ExportHooksTest::nonZeroExitReportsCodeAndStandardError()
{
    QSignalSpy spy(ExportHookRunner::instance(), &ExportHookRunner::failed);
    const ExportHook hook{u"fail"_s, u"Failing"_s, u"sh"_s, {u"-c"_s, u"echo out; echo boom >&2; exit 3"_s}, {}, true};
    ExportHookRunner::instance()->run(hook, u"/tmp/shot.png"_s);
    QVERIFY(spy.wait(5000));
    QCOMPARE(spy.count(), 1);
    const auto message = spy.first().first().toString();
    QVERIFY(message.contains(u"Failing"_s));
    QVERIFY(message.contains(u"3"_s));
    QVERIFY(message.contains(u"boom"_s));
}

QTEST_MAIN(ExportHooksTest)

#include "ExportHooksTest.moc"
