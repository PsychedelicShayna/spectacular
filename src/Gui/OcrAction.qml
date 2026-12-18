/* 
 *  SPDX-FileCopyrightText: 2025 Jhair Paris <dev@jhairparis.com>
 *
 *  SPDX-License-Identifier: LGPL-2.0-or-later
 */

import org.kde.kirigami as Kirigami
import io.github.psychedelicshayna.spectacular

Kirigami.Action {
    property bool imageAvailable: true // The capture overlay supplies its region on activation.
    // Always listed so the bar's layout is stable; disabled while text extraction is unavailable.
    tooltip: SpectacleCore.ocrAvailable ? "" : i18nc("@info:tooltip", "Text extraction is not available. Install Tesseract and its language data to use it.")
    // 1 is OcrManager::OcrStatus::Processing, which QML cannot name.
    enabled: imageAvailable && !SpectacleCore.videoMode && SpectacleCore.ocrAvailable && SpectacleCore.ocrStatus !== 1
    icon.name: "document-scan"
    text: i18nc("@action", "Extract Text")
    onTriggered: SpectacleCore.startOcrExtraction()
}
