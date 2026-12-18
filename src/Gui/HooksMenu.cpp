/* SPDX-FileCopyrightText: 2026 Alexandra Shayna Kömmerling
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#include "HooksMenu.h"
#include "CaptureWindow.h"
#include "ExportHooks.h"
#include "Gui/InlineMessageModel.h"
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

    connect(ExportHookRunner::instance(), &ExportHookRunner::failed, this, [](const QString &message) {
        InlineMessageModel::instance()->push(InlineMessageModel::Error, message);
    });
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

    // Hooks run on an image; a recording on screen has none to give them.
    auto core = SpectacleCore::instance();
    const bool imageAvailable = !core->videoMode() && core->viewerImageAvailable();
    const auto hooks = ExportHookStore::enabledHooks();
    for (const auto &hook : hooks) {
        auto action = addAction(QIcon::fromTheme(hook.iconName.isEmpty() ? u"system-run"_s : hook.iconName), hook.name);
        action->setEnabled(imageAvailable);
        connect(action, &QAction::triggered, this, [this, hook] {
            auto captureWindow = qobject_cast<CaptureWindow *>(getWidgetTransientParent(this));
            if (captureWindow && !captureWindow->accept()) {
                return;
            }
            const auto target = SpectacleCore::instance()->exportTarget();
            if (target.image.isNull()) {
                return;
            }
            QUrl url = !target.dirty ? target.saveUrl : QUrl();
            if (url.isEmpty() || !url.isLocalFile()) {
                url = ExportManager::instance()->tempSave(target);
            }
            if (!url.isLocalFile()) {
                return;
            }
            ExportHookRunner::instance()->run(hook, url.toLocalFile());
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
