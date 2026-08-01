/* SPDX-FileCopyrightText: 2026 Alexandra Shayna Kömmerling
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

import QtQuick
import org.kde.kirigami as Kirigami
import io.github.psychedelicshayna.spectacular

TtToolButton {
    // FIXME: make hooks actually work with videos
    visible: !SpectacleCore.videoMode && HooksMenu.hasHooks
    enabled: HooksMenu.hasHooks
    icon.name: "system-run"
    text: i18nc("@action", "Hooks")
    down: pressed || HooksMenu.visible
    Accessible.role: Accessible.ButtonMenu
    onPressed: HooksMenu.popup(this)
}
