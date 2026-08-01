/* SPDX-FileCopyrightText: 2026 Alexandra Shayna Kömmerling
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#include "HooksMenu.h"
#include "CaptureWindow.h"
#include "ExportHooks.h"
#include "Gui/InlineMessageModel.h"
#include "SpectacleCore.h"
#include "WidgetWindowUtils.h"

#include <KLocalizedString>

#include <QAction>

#include <utility>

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

bool HooksMenu::hasHooks() const
{
    return !m_hookActions.isEmpty();
}

void HooksMenu::rebuildHooks()
{
    const bool hadHooks = hasHooks();
    qDeleteAll(std::exchange(m_hookActions, {}));

    const auto hooks = ExportHookStore::enabledHooks();
    for (const auto &hook : hooks) {
        auto action = new QAction(QIcon::fromTheme(hook.iconName.isEmpty() ? u"system-run"_s : hook.iconName), hook.name, this);
        connect(action, &QAction::triggered, this, [this, hook] {
            auto captureWindow = qobject_cast<CaptureWindow *>(getWidgetTransientParent(this));
            if (captureWindow && !captureWindow->accept()) {
                return;
            }
            const auto target = SpectacleCore::instance()->exportTarget();
            QUrl url = !target.dirty ? target.saveUrl : QUrl();
            if (url.isEmpty() || !url.isLocalFile()) {
                url = ExportManager::instance()->tempSave(target);
            }
            if (!url.isLocalFile()) {
                return;
            }
            ExportHookRunner::instance()->run(hook, url.toLocalFile());
        });
        addAction(action);
        m_hookActions.append(action);
    }

    if (hadHooks != hasHooks()) {
        Q_EMIT hooksChanged();
    }
}
