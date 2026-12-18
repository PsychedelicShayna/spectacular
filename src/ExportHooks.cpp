/* SPDX-FileCopyrightText: 2026 Alexandra Shayna Kömmerling
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#include "ExportHooks.h"

#include "settings.h"

#include <KConfigGroup>
#include <KLocalizedString>

#include <QCoreApplication>
#include <QEventLoopLocker>
#include <QProcess>
#include <QUuid>

#include <optional>
#include <utility>

using namespace Qt::StringLiterals;

namespace
{
constexpr qint64 s_maxRetainedStandardError = 64 * 1024;
constexpr auto s_orderGroup = "ExportHooks"_L1;
constexpr auto s_orderKey = "Order"_L1;

QString hookGroup(const QString &id)
{
    return u"ExportHook/" % id;
}

struct HookRun {
    // Keep the named file and the application loop alive while the child can use the path.
    std::shared_ptr<QFile> lease;
    std::optional<QEventLoopLocker> loopLock{std::in_place};
    QByteArray standardError;
    QString name;
    std::function<bool()> isLive;
};
}

const QLatin1String ExportHook::filePlaceholder{"{file}"};

bool ExportHook::isValid() const
{
    return !name.isEmpty() && !program.isEmpty();
}

QStringList ExportHook::resolveArguments(const QStringList &arguments, const QString &filePath)
{
    QStringList resolved;
    resolved.reserve(arguments.size() + 1);
    bool substituted = false;
    for (const auto &argument : arguments) {
        if (argument.contains(filePlaceholder)) {
            substituted = true;
            resolved.append(QString(argument).replace(filePlaceholder, filePath));
        } else {
            resolved.append(argument);
        }
    }
    if (!substituted) {
        resolved.append(filePath);
    }
    return resolved;
}

QList<ExportHook> ExportHookStore::load(const KSharedConfig::Ptr &config)
{
    QList<ExportHook> hooks;
    if (!config) {
        return hooks;
    }
    const auto order = config->group(s_orderGroup).readEntry(s_orderKey, QStringList{});
    hooks.reserve(order.size());
    for (const auto &id : order) {
        const auto group = config->group(hookGroup(id));
        if (!group.exists()) {
            continue;
        }
        ExportHook hook;
        hook.id = id;
        hook.name = group.readEntry("Name", QString{});
        hook.program = group.readEntry("Program", QString{});
        hook.arguments = group.readEntry("Arguments", QStringList{});
        hook.iconName = group.readEntry("IconName", QString{});
        hook.enabled = group.readEntry("Enabled", true);
        if (!hook.isValid()) {
            continue;
        }
        hooks.append(hook);
    }
    return hooks;
}

void ExportHookStore::save(const KSharedConfig::Ptr &config, const QList<ExportHook> &hooks)
{
    if (!config) {
        return;
    }
    const auto previous = config->group(s_orderGroup).readEntry(s_orderKey, QStringList{});
    QStringList order;
    order.reserve(hooks.size());
    for (const auto &hook : hooks) {
        if (!hook.isValid()) {
            continue;
        }
        const QString id = hook.id.isEmpty() ? QUuid::createUuid().toString(QUuid::WithoutBraces) : hook.id;
        order.append(id);
        auto group = config->group(hookGroup(id));
        group.writeEntry("Name", hook.name);
        group.writeEntry("Program", hook.program);
        group.writeEntry("Arguments", hook.arguments);
        group.writeEntry("IconName", hook.iconName);
        group.writeEntry("Enabled", hook.enabled);
    }
    for (const auto &id : previous) {
        if (!order.contains(id)) {
            config->deleteGroup(hookGroup(id));
        }
    }
    config->group(s_orderGroup).writeEntry(s_orderKey, order);
    config->sync();
}

QList<ExportHook> ExportHookStore::load()
{
    return load(Settings::self()->sharedConfig());
}

void ExportHookStore::save(const QList<ExportHook> &hooks)
{
    save(Settings::self()->sharedConfig(), hooks);
}

QList<ExportHook> ExportHookStore::enabledHooks()
{
    QList<ExportHook> enabled;
    const auto hooks = load();
    for (const auto &hook : hooks) {
        if (hook.enabled) {
            enabled.append(hook);
        }
    }
    return enabled;
}

ExportHookRunner::ExportHookRunner(QObject *parent)
    : QObject(parent)
{
}

ExportHookRunner *ExportHookRunner::instance()
{
    static ExportHookRunner self;
    return &self;
}

void ExportHookRunner::run(const ExportHook &hook, const QString &filePath, std::function<bool()> isLive, std::shared_ptr<QFile> lease)
{
    if (!hook.isValid() || filePath.isEmpty()) {
        return;
    }

    auto process = new QProcess(this);
    auto run = std::make_shared<HookRun>();
    run->lease = std::move(lease);
    run->name = hook.name;
    run->isLive = std::move(isLive);
    process->setProgram(hook.program);
    process->setArguments(ExportHook::resolveArguments(hook.arguments, filePath));
    process->setStandardOutputFile(QProcess::nullDevice());

    // Explicit quit can override an application locker. Release it before the application is destroyed.
    connect(QCoreApplication::instance(), &QCoreApplication::aboutToQuit, process, [run] {
        run->loopLock.reset();
    });
    const auto drainStandardError = [process, run] {
        auto &standardError = run->standardError;
        standardError.append(process->readAllStandardError());
        const auto excess = standardError.size() - s_maxRetainedStandardError;
        if (excess > 0) {
            standardError.remove(0, excess);
        }
    };
    connect(process, &QProcess::readyReadStandardError, process, drainStandardError);
    connect(process, &QProcess::errorOccurred, this, [this, process, run](QProcess::ProcessError error) {
        // A crash also emits errorOccurred, but finished is the terminal notification for it.
        if (error != QProcess::FailedToStart) {
            return;
        }
        if (!run->isLive || run->isLive()) {
            Q_EMIT failed(i18nc("@info", "Export hook “%1” could not start: %2", run->name, process->errorString()));
        }
        process->deleteLater();
    });
    connect(process, &QProcess::finished, this, [this, process, run, drainStandardError](int exitCode, QProcess::ExitStatus status) {
        if ((status == QProcess::CrashExit || exitCode != 0) && (!run->isLive || run->isLive())) {
            drainStandardError();
            const auto detail = QString::fromLocal8Bit(run->standardError).trimmed();
            if (status == QProcess::CrashExit) {
                Q_EMIT failed(i18nc("@info", "Export hook “%1” crashed: %2", run->name, detail));
            } else {
                Q_EMIT failed(i18nc("@info", "Export hook “%1” failed with exit code %2: %3", run->name, QString::number(exitCode), detail));
            }
        }
        process->deleteLater();
    });

    process->start();
}

#include "moc_ExportHooks.cpp"
