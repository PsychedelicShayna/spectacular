/* SPDX-FileCopyrightText: 2025 Noah Davis <noahadvs@gmail.com>
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

import org.kde.kirigami as Kirigami
import io.github.psychedelicshayna.spectacular

Kirigami.Action {
    // We don't use this in video mode because the video is already
    // automatically saved and you can't edit the video.
    // A previewed history file is already on disk and unedited; only Save As applies.
    enabled: !SpectacleCore.videoMode && SpectacleCore.currentSession !== null
        && !(SpectacleCore.historyVisible && SpectacleCore.viewerSubjectIsHistory)
    icon.name: "document-save"
    text: i18nc("@action", "Save")
    onTriggered: contextWindow.save()
}
