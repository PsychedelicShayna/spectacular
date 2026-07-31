/* SPDX-FileCopyrightText: 2026 Alexandra Shayna Kömmerling
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#pragma once

#include "ExportHooks.h"

#include <QWidget>

class QListWidget;
class QPushButton;

/**
 * Editor for the ordered list of external export commands.
 */
class ExportHooksOptionsPage : public QWidget
{
    Q_OBJECT

public:
    explicit ExportHooksOptionsPage(QWidget *parent = nullptr);

    bool isModified() const;
    bool isDefault() const;

    void saveChanges();
    void resetChanges();
    void applyDefaults();

Q_SIGNALS:
    void hooksChanged();

private:
    void rebuildList();
    void updateButtonStates();
    void setHooks(const QList<ExportHook> &hooks);
    bool editHook(ExportHook &hook);
    void addHook();
    void editCurrentHook();
    void removeCurrentHook();
    void moveCurrentHook(int offset);

    QListWidget *const m_list;
    QPushButton *const m_addButton;
    QPushButton *const m_editButton;
    QPushButton *const m_removeButton;
    QPushButton *const m_moveUpButton;
    QPushButton *const m_moveDownButton;
    QList<ExportHook> m_hooks;
    QList<ExportHook> m_savedHooks;
};
