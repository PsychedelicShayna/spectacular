/* SPDX-FileCopyrightText: 2026 Alexandra Shayna Kömmerling
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#include "HooksMenu.h"
#include "CaptureWindow.h"
#include "ExportHooks.h"
#include "SettingsDialog/SettingsDialog.h"
#include "SpectacleCore.h"
#include "WidgetWindowUtils.h"

#include <KLocalizedString>

#include <QAction>

using namespace Qt::StringLiterals;

static HooksMenu *s_instance = nullptr;

HooksMenu::HooksMenu(QWidget *parent)
    : SpectacleMenu(parent)
{
    setTitle(i18nc("@title:menu", "Hooks"));
    setIcon(QIcon::fromTheme(u"system-run"_s));

    // Rebuilt on every opening so hooks edited in the settings appear without a restart.
    connect(this, &QMenu::aboutToShow, this, &HooksMenu::rebuildHooks);
    rebuildHooks();
}

HooksMenu::~HooksMenu()
{
    s_instance = nullptr;
}

HooksMenu *HooksMenu::instance()
{
    if (!s_instance && SpectacleCore::instance()) {
        s_instance = new HooksMenu;
        // We have to destroy this after SpectacleCore to ensure that destructors
        // are called. We don't just rely on smart pointers because they won't delete
        // the menus at the right time and cause a crash while quitting.
        connect(SpectacleCore::instance(), &QObject::destroyed, qApp, [] {
            if (s_instance) {
                delete s_instance;
            }
        });
    }
    return s_instance;
}

void HooksMenu::rebuildHooks()
{
    clear();

    // Hooks run on an image: the overlay's region, or a viewer subject whose pixels are loaded.
    auto core = SpectacleCore::instance();
    const bool hasSubject = !core->videoMode() && (qobject_cast<CaptureWindow *>(getWidgetTransientParent(this)) || core->viewerSubjectAvailable());
    const auto hooks = ExportHookStore::enabledHooks();
    for (const auto &hook : hooks) {
        auto action = addAction(QIcon::fromTheme(hook.iconName.isEmpty() ? u"system-run"_s : hook.iconName), hook.name);
        action->setEnabled(hasSubject);
        connect(action, &QAction::triggered, this, [this, hook] {
            auto core = SpectacleCore::instance();
            std::optional<ExportManager::ExportTarget> target;
            if (qobject_cast<CaptureWindow *>(getWidgetTransientParent(this))) {
                target = core->acceptOverlayForExport();
            } else if (core->viewerSubjectAvailable()) {
                target = core->exportTarget();
            }
            if (!target || target->image.isNull()) {
                return;
            }
            // A saved, unchanged file is handed over as it is; otherwise the hook reads a
            // temporary copy that stays until the hook has finished.
            std::shared_ptr<QFile> lease;
            QString path = !target->dirty && target->saveUrl.isLocalFile() ? target->saveUrl.toLocalFile() : QString();
            if (path.isEmpty()) {
                lease = ExportManager::instance()->tempLease(*target);
                if (!lease) {
                    return;
                }
                path = lease->fileName();
            }
            // A hook still running when its tab closes reports nothing about that tab.
            auto isLive = [sessionId = target->sessionId] {
                return !sessionId || SpectacleCore::instance()->documents()->sessionById(sessionId);
            };
            ExportHookRunner::instance()->run(hook, path, isLive, std::move(lease));
        });
    }

    if (!hooks.isEmpty()) {
        addSeparator();
    }
    auto configure = addAction(QIcon::fromTheme(u"configure"_s), i18nc("@action:inmenu", "Configure Hooks…"));
    connect(configure, &QAction::triggered, this, [this] {
        SettingsDialog::openPage(SettingsDialog::Page::Hooks, getWidgetTransientParent(this));
    });
}
