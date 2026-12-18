/*
 *  SPDX-FileCopyrightText: 2015 Boudhayan Gupta <bgupta@kde.org>
 *
 *  SPDX-License-Identifier: LGPL-2.0-or-later
 */

#ifndef SETTINGSDIALOG_H
#define SETTINGSDIALOG_H

#include <KConfigDialog>

class ExportHooksOptionsPage;
class GeneralOptionsPage;
class ImageSaveOptionsPage;
class VideoSaveOptionsPage;
class ShortcutsOptionsPage;
class QWindow;

class SettingsDialog : public KConfigDialog
{
    Q_OBJECT

public:
    explicit SettingsDialog(QWidget *parent = nullptr);
    ~SettingsDialog() override;

    enum class Page { General, Shortcuts, Hooks };
    static void openPage(Page page, QWindow *parent);

protected:
    QSize sizeHint() const override;
    void showEvent(QShowEvent *event) override;

private:
    bool hasChanged() override;
    bool isDefault() override;
    void updateSettings() override;
    void updateWidgets() override;
    void updateWidgetsDefault() override;

    GeneralOptionsPage *const m_generalPage;
    ImageSaveOptionsPage *const m_imagesPage;
    VideoSaveOptionsPage *const m_videosPage;
    ShortcutsOptionsPage *const m_shortcutsPage;
    ExportHooksOptionsPage *const m_exportHooksPage;
    KPageWidgetItem *m_generalItem;
    KPageWidgetItem *m_shortcutsItem;
    KPageWidgetItem *m_hooksItem;
};

#endif // SETTINGSDIALOG_H
