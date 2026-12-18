/* SPDX-FileCopyrightText: 2026 Alexandra Shayna Kömmerling
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#pragma once

#include <KSharedConfig>

#include <QFile>
#include <QObject>
#include <QString>
#include <QStringList>

#include <functional>
#include <memory>

/**
 * One user-configured external command that can be run against an exported file.
 */
struct ExportHook {
    QString id;
    QString name;
    QString program;
    QStringList arguments;
    QString iconName;
    bool enabled = true;

    /// The literal placeholder replaced by the exported file path.
    static const QLatin1String filePlaceholder;

    /// True when the hook can be launched: it needs a name and a program.
    bool isValid() const;

    /**
     * Substitutes the file path into already separated arguments.
     * Arguments without the placeholder are passed through untouched; when no
     * argument contains it, the path becomes the final argument.
     */
    static QStringList resolveArguments(const QStringList &arguments, const QString &filePath);
};

/**
 * Reads and writes the ordered hook list in the application config.
 */
class ExportHookStore
{
public:
    static QList<ExportHook> load(const KSharedConfig::Ptr &config);
    static void save(const KSharedConfig::Ptr &config, const QList<ExportHook> &hooks);

    static QList<ExportHook> load();
    static void save(const QList<ExportHook> &hooks);
    static QList<ExportHook> enabledHooks();
};

/**
 * Runs hooks asynchronously, one child process per invocation.
 */
class ExportHookRunner : public QObject
{
    Q_OBJECT

public:
    static ExportHookRunner *instance();

    /// Keeps lease alive until the process finishes; an empty isLive leaves failures unbound.
    void run(const ExportHook &hook, const QString &filePath, std::function<bool()> isLive = {}, std::shared_ptr<QFile> lease = {});

Q_SIGNALS:
    void failed(const QString &message);

private:
    explicit ExportHookRunner(QObject *parent = nullptr);
};
