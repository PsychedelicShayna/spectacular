/* SPDX-FileCopyrightText: 2026 Alexandra Shayna Kömmerling
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import io.github.psychedelicshayna.spectacular
import org.kde.kirigami as Kirigami

/**
 * The application's primary action: start a capture in the selected mode.
 * The arrow opens a sticky menu that picks the mode and carries that mode's settings.
 */
RowLayout {
    id: root

    // Picking a mode is a preference, not a mode switch: video mode is only entered when a
    // recording actually starts, so choosing it here cannot tear down the editor.
    property bool recording: false
    // The recording area the primary button will use; picking one never starts a capture.
    property int recordingMode: -1

    spacing: 0

    signal captureRequested(bool recording, int recordingMode)

    TtToolButton {
        id: primaryButton

        display: TtToolButton.TextBesideIcon
        icon.name: root.recording ? "media-record" : "camera-photo"
        text: root.recording
            ? i18nc("@action:button start a screen recording", "New Recording")
            : i18nc("@action:button take a screenshot", "New Screenshot")
        onClicked: root.captureRequested(root.recording, root.recordingMode)
    }

    TtToolButton {
        id: arrowButton

        display: TtToolButton.IconOnly
        icon.name: "arrow-down"
        text: i18nc("@action:button", "Capture Options")
        down: pressed || modeMenu.visible
        // Re-clicking the arrow closes the menu, matching a normal split button.
        onClicked: modeMenu.visible ? modeMenu.close() : modeMenu.open()

        QQC.Popup {
            id: modeMenu

            // Sticky: choosing a mode or changing a setting must not dismiss the menu.
            closePolicy: QQC.Popup.CloseOnEscape | QQC.Popup.CloseOnPressOutsideParent
            // A menu may fall outside the window rather than be clipped by it.
            popupType: QQC.Popup.Window
            // Hang from the split button's left edge so the panel opens into the window.
            x: -primaryButton.width
            y: arrowButton.height
            padding: Kirigami.Units.smallSpacing

            contentItem: ColumnLayout {
                spacing: Kirigami.Units.smallSpacing

                QQC.RadioButton {
                    text: i18nc("@option:radio capture mode", "Screenshot")
                    checked: !root.recording
                    onClicked: root.recording = false
                }

                QQC.RadioButton {
                    text: i18nc("@option:radio capture mode", "Video Recording")
                    checked: root.recording
                    onClicked: root.recording = true
                }

                QQC.RadioButton {
                    text: i18nc("@option:radio capture mode", "GIF Recording")
                    // Not implemented yet; listed so the capture modes read as one family.
                    enabled: false
                }

                Kirigami.Separator {
                    Layout.fillWidth: true
                }

                Loader {
                    Layout.fillWidth: true
                    sourceComponent: root.recording ? recordingSettings : screenshotSettings
                }

                Component {
                    id: screenshotSettings

                    CaptureSettingsColumn {
                    }
                }

                Component {
                    id: recordingSettings

                    ColumnLayout {
                        spacing: Kirigami.Units.smallSpacing

                        Repeater {
                            model: RecordingModeModel

                            delegate: QQC.RadioButton {
                                required property var model
                                required property int index

                                text: model.display
                                checked: root.recordingMode === model.recordingMode
                                    || (root.recordingMode === -1 && index === 0)
                                onClicked: root.recordingMode = model.recordingMode
                            }
                        }

                        Kirigami.Separator {
                            Layout.fillWidth: true
                        }

                        RecordingSettingsColumn {
                            Layout.fillWidth: true
                        }
                    }
                }
            }
        }
    }
}
