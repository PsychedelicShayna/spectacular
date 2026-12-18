/* SPDX-FileCopyrightText: 2026 Alexandra Shayna Kömmerling
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

#include "ExportHooksOptionsPage.h"

#include <KLocalizedString>

#include <QCheckBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QIcon>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QProcess>
#include <QPushButton>
#include <QUuid>
#include <QVBoxLayout>

using namespace Qt::StringLiterals;

namespace
{
/// Renders parsed arguments back into an editable command line.
QString displayArguments(const QStringList &arguments)
{
    QStringList quoted;
    quoted.reserve(arguments.size());
    for (const auto &argument : arguments) {
        if (argument.contains(u' ') || argument.contains(u'"')) {
            quoted.append(u'"' + QString(argument).replace(u'"', u"\\\""_s) + u'"');
        } else {
            quoted.append(argument);
        }
    }
    return quoted.join(u' ');
}
}

ExportHooksOptionsPage::ExportHooksOptionsPage(QWidget *parent)
    : QWidget(parent)
    , m_list(new QListWidget(this))
    , m_addButton(new QPushButton(QIcon::fromTheme(u"list-add"_s), i18nc("@action:button", "Add…"), this))
    , m_editButton(new QPushButton(QIcon::fromTheme(u"document-edit"_s), i18nc("@action:button", "Edit…"), this))
    , m_removeButton(new QPushButton(QIcon::fromTheme(u"list-remove"_s), i18nc("@action:button", "Remove"), this))
    , m_moveUpButton(new QPushButton(QIcon::fromTheme(u"go-up"_s), i18nc("@action:button", "Move Up"), this))
    , m_moveDownButton(new QPushButton(QIcon::fromTheme(u"go-down"_s), i18nc("@action:button", "Move Down"), this))
{
    auto description = new QLabel(
        i18nc("@info", "Export runs these commands with the exported file. Use %1 in an argument to place the file path.", ExportHook::filePlaceholder),
        this);
    description->setWordWrap(true);

    auto buttonColumn = new QVBoxLayout;
    buttonColumn->addWidget(m_addButton);
    buttonColumn->addWidget(m_editButton);
    buttonColumn->addWidget(m_removeButton);
    buttonColumn->addSpacing(m_addButton->sizeHint().height() / 2);
    buttonColumn->addWidget(m_moveUpButton);
    buttonColumn->addWidget(m_moveDownButton);
    buttonColumn->addStretch();

    auto row = new QHBoxLayout;
    row->addWidget(m_list, 1);
    row->addLayout(buttonColumn);

    auto layout = new QVBoxLayout(this);
    layout->addWidget(description);
    layout->addLayout(row, 1);

    connect(m_addButton, &QPushButton::clicked, this, &ExportHooksOptionsPage::addHook);
    connect(m_editButton, &QPushButton::clicked, this, &ExportHooksOptionsPage::editCurrentHook);
    connect(m_removeButton, &QPushButton::clicked, this, &ExportHooksOptionsPage::removeCurrentHook);
    connect(m_moveUpButton, &QPushButton::clicked, this, [this] {
        moveCurrentHook(-1);
    });
    connect(m_moveDownButton, &QPushButton::clicked, this, [this] {
        moveCurrentHook(1);
    });
    connect(m_list, &QListWidget::currentRowChanged, this, [this] {
        updateButtonStates();
    });
    connect(m_list, &QListWidget::itemDoubleClicked, this, &ExportHooksOptionsPage::editCurrentHook);
    connect(m_list, &QListWidget::itemChanged, this, [this](QListWidgetItem *item) {
        const int row = m_list->row(item);
        if (row < 0 || row >= m_hooks.size()) {
            return;
        }
        const bool enabled = item->checkState() == Qt::Checked;
        if (m_hooks[row].enabled == enabled) {
            return;
        }
        m_hooks[row].enabled = enabled;
        Q_EMIT hooksChanged();
    });

    resetChanges();
}

void ExportHooksOptionsPage::rebuildList()
{
    QSignalBlocker blocker(m_list);
    const int previousRow = m_list->currentRow();
    m_list->clear();
    for (const auto &hook : std::as_const(m_hooks)) {
        auto item = new QListWidgetItem(m_list);
        item->setText(i18nc("@item export hook, name and command", "%1 — %2", hook.name, hook.program));
        item->setIcon(hook.iconName.isEmpty() ? QIcon::fromTheme(u"system-run"_s) : QIcon::fromTheme(hook.iconName));
        item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
        item->setCheckState(hook.enabled ? Qt::Checked : Qt::Unchecked);
    }
    if (!m_hooks.isEmpty()) {
        m_list->setCurrentRow(std::clamp<int>(previousRow, 0, m_hooks.size() - 1));
    }
    updateButtonStates();
}

void ExportHooksOptionsPage::updateButtonStates()
{
    const int row = m_list->currentRow();
    const bool hasSelection = row >= 0 && row < m_hooks.size();
    m_editButton->setEnabled(hasSelection);
    m_removeButton->setEnabled(hasSelection);
    m_moveUpButton->setEnabled(hasSelection && row > 0);
    m_moveDownButton->setEnabled(hasSelection && row < m_hooks.size() - 1);
}

void ExportHooksOptionsPage::setHooks(const QList<ExportHook> &hooks)
{
    m_hooks = hooks;
    rebuildList();
}

bool ExportHooksOptionsPage::editHook(ExportHook &hook)
{
    QDialog dialog(this);
    dialog.setWindowTitle(hook.name.isEmpty() ? i18nc("@title:window", "Add Export Hook") : i18nc("@title:window", "Edit Export Hook"));

    auto nameEdit = new QLineEdit(hook.name, &dialog);
    auto programEdit = new QLineEdit(hook.program, &dialog);
    auto argumentsEdit = new QLineEdit(displayArguments(hook.arguments), &dialog);
    auto iconEdit = new QLineEdit(hook.iconName, &dialog);
    auto enabledBox = new QCheckBox(i18nc("@option:check", "Show in the Export menu"), &dialog);
    enabledBox->setChecked(hook.enabled);

    argumentsEdit->setPlaceholderText(i18nc("@info:placeholder", "--upload %1", ExportHook::filePlaceholder));

    auto buttons = new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel, &dialog);
    auto okButton = buttons->button(QDialogButtonBox::Ok);
    const auto validate = [nameEdit, programEdit, okButton] {
        okButton->setEnabled(!nameEdit->text().trimmed().isEmpty() && !programEdit->text().trimmed().isEmpty());
    };
    connect(nameEdit, &QLineEdit::textChanged, &dialog, validate);
    connect(programEdit, &QLineEdit::textChanged, &dialog, validate);
    connect(buttons, &QDialogButtonBox::accepted, &dialog, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &dialog, &QDialog::reject);
    validate();

    auto form = new QFormLayout(&dialog);
    form->addRow(i18nc("@label:textbox", "Name:"), nameEdit);
    form->addRow(i18nc("@label:textbox", "Program:"), programEdit);
    form->addRow(i18nc("@label:textbox", "Arguments:"), argumentsEdit);
    form->addRow(i18nc("@label:textbox", "Icon name:"), iconEdit);
    form->addRow(QString{}, enabledBox);
    form->addRow(buttons);

    if (dialog.exec() != QDialog::Accepted) {
        return false;
    }

    hook.name = nameEdit->text().trimmed();
    hook.program = programEdit->text().trimmed();
    hook.arguments = QProcess::splitCommand(argumentsEdit->text());
    hook.iconName = iconEdit->text().trimmed();
    hook.enabled = enabledBox->isChecked();
    return hook.isValid();
}

void ExportHooksOptionsPage::addHook()
{
    ExportHook hook;
    hook.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    if (!editHook(hook)) {
        return;
    }
    m_hooks.append(hook);
    rebuildList();
    m_list->setCurrentRow(m_hooks.size() - 1);
    Q_EMIT hooksChanged();
}

void ExportHooksOptionsPage::editCurrentHook()
{
    const int row = m_list->currentRow();
    if (row < 0 || row >= m_hooks.size()) {
        return;
    }
    ExportHook hook = m_hooks.at(row);
    if (!editHook(hook)) {
        return;
    }
    m_hooks[row] = hook;
    rebuildList();
    m_list->setCurrentRow(row);
    Q_EMIT hooksChanged();
}

void ExportHooksOptionsPage::removeCurrentHook()
{
    const int row = m_list->currentRow();
    if (row < 0 || row >= m_hooks.size()) {
        return;
    }
    m_hooks.removeAt(row);
    rebuildList();
    Q_EMIT hooksChanged();
}

void ExportHooksOptionsPage::moveCurrentHook(int offset)
{
    const int row = m_list->currentRow();
    const int target = row + offset;
    if (row < 0 || row >= m_hooks.size() || target < 0 || target >= m_hooks.size()) {
        return;
    }
    m_hooks.move(row, target);
    rebuildList();
    m_list->setCurrentRow(target);
    Q_EMIT hooksChanged();
}

bool ExportHooksOptionsPage::isModified() const
{
    if (m_hooks.size() != m_savedHooks.size()) {
        return true;
    }
    for (int i = 0; i < m_hooks.size(); ++i) {
        const auto &current = m_hooks.at(i);
        const auto &saved = m_savedHooks.at(i);
        if (current.id != saved.id //
            || current.name != saved.name //
            || current.program != saved.program //
            || current.arguments != saved.arguments //
            || current.iconName != saved.iconName //
            || current.enabled != saved.enabled) {
            return true;
        }
    }
    return false;
}

bool ExportHooksOptionsPage::isDefault() const
{
    return m_hooks.isEmpty();
}

void ExportHooksOptionsPage::saveChanges()
{
    ExportHookStore::save(m_hooks);
    m_savedHooks = m_hooks;
}

void ExportHooksOptionsPage::resetChanges()
{
    m_savedHooks = ExportHookStore::load();
    setHooks(m_savedHooks);
}

void ExportHooksOptionsPage::applyDefaults()
{
    setHooks({});
}

#include "moc_ExportHooksOptionsPage.cpp"
