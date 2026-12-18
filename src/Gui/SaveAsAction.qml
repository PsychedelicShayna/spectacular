/* SPDX-FileCopyrightText: 2025 Noah Davis <noahadvs@gmail.com>
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

import org.kde.kirigami as Kirigami
import io.github.psychedelicshayna.spectacular

Kirigami.Action {
    // A recording can only be saved elsewhere once it has finished and been written;
    // until then the previous recording's file must not stand in for it.
    readonly property bool recordingDone: SpectacleCore.currentVideo.toString() !== ""
        && SpectacleCore.videoPlatform.recordingState !== VideoPlatform.RecordingState.Recording
        && SpectacleCore.videoPlatform.recordingState !== VideoPlatform.RecordingState.Rendering

    enabled: SpectacleCore.videoMode ? recordingDone
        : !SpectacleCore.historyVisible || SpectacleCore.history.currentAvailable
            || (SpectacleCore.history.currentIndex < 0 && SpectacleCore.currentSession !== null)
    icon.name: "document-save-as"
    text: i18nc("@action", "Save As…")
    onTriggered: contextWindow.saveAs()
}
