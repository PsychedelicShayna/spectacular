/* SPDX-FileCopyrightText: 2026 Alexandra Shayna Kömmerling
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#pragma once

#include "SpectacleMenu.h"

#include <QQmlEngine>

class HooksMenu : public SpectacleMenu
{
    Q_OBJECT
    QML_ELEMENT
    QML_SINGLETON
    Q_PROPERTY(bool hasHooks READ hasHooks NOTIFY hooksChanged)

public:
    static HooksMenu *instance();

    static HooksMenu *create(QQmlEngine *engine, QJSEngine *)
    {
        auto inst = instance();
        Q_ASSERT(inst);
        Q_ASSERT(inst->thread() == engine->thread());
        QJSEngine::setObjectOwnership(inst, QJSEngine::CppOwnership);
        return inst;
    }

    bool hasHooks() const;

Q_SIGNALS:
    void hooksChanged();

private:
    explicit HooksMenu(QWidget *parent = nullptr);
    ~HooksMenu();

    Q_SLOT void rebuildHooks();

    QList<QAction *> m_hookActions;
};
