/*
 * SPDX-FileCopyrightText: 2026 Alexandra Shayna Kömmerling
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#include "ExportHooks.h"

#include <KConfigGroup>
#include <KLocalizedString>

#include <QCoreApplication>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QTemporaryFile>
#include <QTest>

#include <utility>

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
    void delayedHookCopiesLeasedFile();
    void missingProgramCleansUp_data();
    void missingProgramCleansUp();
    void nonZeroExitReportsCodeAndStandardError();
    void crashCleansUp_data();
    void crashCleansUp();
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
    ExportHookStore::save({shown, hidden});

    const auto enabled = ExportHookStore::enabledHooks();
    QCOMPARE(enabled.size(), 1);
    QCOMPARE(enabled.first().id, shown.id);

    const auto all = ExportHookStore::load();
    QCOMPARE(all.size(), 2);
    QCOMPARE(all.at(0).id, shown.id);
    QCOMPARE(all.at(1).id, hidden.id);
}

void ExportHooksTest::delayedHookCopiesLeasedFile()
{
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    auto lease = std::make_shared<QTemporaryFile>(dir.filePath(u"source file.XXXXXX"_s));
    QVERIFY(lease->open());
    const auto source = lease->fileName();
    const QByteArray contents("hook\0payload", 12);
    QCOMPARE(lease->write(contents), contents.size());
    lease->close();

    const auto destination = dir.filePath(u"copied file"_s);
    auto *runner = ExportHookRunner::instance();
    QSignalSpy spy(runner, &ExportHookRunner::failed);
    const ExportHook hook{u"copy"_s,
                          u"Copy"_s,
                          u"sh"_s,
                          {u"-c"_s, u"sleep 0.1; exec cp \"$1\" \"$2\""_s, u"copy"_s, u"{file}"_s, destination},
                          {},
                          true};
    runner->run(hook, source, {}, std::move(lease));
    QVERIFY(QFile::exists(source));
    QTRY_VERIFY(!QFile::exists(source));
    QCOMPARE(spy.count(), 0);

    QFile copied(destination);
    QVERIFY(copied.open(QIODevice::ReadOnly));
    QCOMPARE(copied.readAll(), contents);
}

void ExportHooksTest::missingProgramCleansUp_data()
{
    QTest::addColumn<bool>("sessionLive");
    QTest::newRow("unbound") << true;
    QTest::newRow("stale") << false;
}

void ExportHooksTest::missingProgramCleansUp()
{
    QFETCH(bool, sessionLive);
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    auto lease = std::make_shared<QTemporaryFile>(dir.filePath(u"source.XXXXXX"_s));
    QVERIFY(lease->open());
    const auto source = lease->fileName();
    lease->close();

    auto *runner = ExportHookRunner::instance();
    QSignalSpy spy(runner, &ExportHookRunner::failed);
    const ExportHook hook{u"missing"_s, u"Absent"_s, dir.filePath(u"no-such-hook"_s), {}, {}, true};
    std::function<bool()> isLive;
    if (!sessionLive) {
        isLive = [] { return false; };
    }
    runner->run(hook, source, std::move(isLive), std::move(lease));

    QTRY_VERIFY(!QFile::exists(source));
    QCOMPARE(spy.count(), sessionLive ? 1 : 0);
    if (sessionLive) {
        const auto message = spy.first().first().toString();
        QVERIFY(message.contains(u"could not start"_s));
        QVERIFY(message.contains(u"Absent"_s));
    }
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

void ExportHooksTest::crashCleansUp_data()
{
    QTest::addColumn<bool>("sessionLive");
    QTest::newRow("live") << true;
    QTest::newRow("closed-after-launch") << false;
}

void ExportHooksTest::crashCleansUp()
{
    QFETCH(bool, sessionLive);
    QTemporaryDir dir;
    QVERIFY(dir.isValid());
    auto lease = std::make_shared<QTemporaryFile>(dir.filePath(u"source.XXXXXX"_s));
    QVERIFY(lease->open());
    const auto source = lease->fileName();
    lease->close();

    auto *runner = ExportHookRunner::instance();
    QSignalSpy spy(runner, &ExportHookRunner::failed);
    const ExportHook hook{u"crash"_s, u"Crash Test"_s, u"sh"_s, {u"-c"_s, u"echo crash-detail >&2; kill -TERM \"$$\""_s}, {}, true};
    auto live = std::make_shared<bool>(true);
    runner->run(hook, source, [live] { return *live; }, std::move(lease));
    *live = sessionLive;

    QTRY_VERIFY(!QFile::exists(source));
    QCOMPARE(spy.count(), sessionLive ? 1 : 0);
    if (sessionLive) {
        const auto message = spy.first().first().toString();
        QVERIFY(message.contains(u"Crash Test"_s));
        QVERIFY(message.contains(u"crashed"_s));
        QVERIFY(message.contains(u"crash-detail"_s));
    }
}

int main(int argc, char *argv[])
{
    QTemporaryDir configDir;
    if (!configDir.isValid()) {
        qCritical("Could not create an isolated export hook config directory");
        return 1;
    }
    const auto configPath = QFile::encodeName(configDir.path());
    if (!qputenv("XDG_CONFIG_HOME", configPath) || !qputenv("XDG_CONFIG_DIRS", configPath)) {
        qCritical("Could not set the isolated export hook config paths");
        return 1;
    }
    QCoreApplication app(argc, argv);
    KLocalizedString::setLanguages({u"en_US"_s});
    ExportHooksTest test;
    return QTest::qExec(&test, argc, argv);
}

#include "ExportHooksTest.moc"
