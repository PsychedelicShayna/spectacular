/* SPDX-FileCopyrightText: 2025 Noah Davis <noahadvs@gmail.com>
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

import org.kde.kirigami as Kirigami
import io.github.psychedelicshayna.spectacular

Kirigami.Action {
    // We don't use this in video mode because you can't copy raw video to the
    // clipboard, or at least not elegantly.
    // Otherwise it copies the viewer subject: a previewed history file or the active tab.
    enabled: !SpectacleCore.videoMode && (SpectacleCore.viewerSubjectIsHistory || SpectacleCore.currentSession !== null)
    icon.name: "edit-copy"
    text: i18nc("@action", "Copy")
    onTriggered: contextWindow.copyImage()
}
