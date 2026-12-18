/* SPDX-FileCopyrightText: 2026 Alexandra Shayna Kömmerling
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

import QtQuick
import QtQml
import QtQuick.Controls as QQC
import QtQuick.Layouts
import io.github.psychedelicshayna.spectacular
import org.kde.kirigami as Kirigami

/**
 * The application's primary action: start a capture of the selected kind and mode.
 * The narrow arrow opens a sticky panel that picks the kind, the mode and its settings.
 * Kind and modes are stored in Settings so the choice survives a restart.
 */
RowLayout {
    id: root

    enum Kind { Screenshot, Video, Gif }

    // Narrow windows show the main part as an icon only.
    property bool compact: false
    readonly property real compactWidth: primaryButton.implicitHeight + arrowButton.implicitWidth

    readonly property bool videoAvailable: RecordingModeModel.count > 0
    // GIF capture needs a recording path that can pick its own format per capture.
    readonly property bool gifAvailable: false
    readonly property bool x11: Qt.platform.pluginName === "xcb"
    readonly property string videoUnavailableReason: x11
        ? i18nc("@info:tooltip", "Screen recording on X11 is not available yet")
        : i18nc("@info:tooltip", "Screen recording is not available")
    readonly property string gifUnavailableReason: x11
        ? i18nc("@info:tooltip", "Screen recording on X11 is not available yet")
        : i18nc("@info:tooltip", "GIF capture is not available yet")

    // A stored kind or mode the platform cannot provide falls back to a working one,
    // so the main button always does something.
    readonly property int kind: Settings.captureKind === CaptureSplitButton.Video && videoAvailable
        ? CaptureSplitButton.Video : CaptureSplitButton.Screenshot
    readonly property int captureMode: supported(captureModes, Settings.captureMode, CaptureModeModel.RectangularRegion)
    readonly property int recordingMode: supported(recordingModes, Settings.recordingMode, VideoPlatform.Region)

    signal captureRequested(bool recording, int captureMode, int recordingMode)

    // Choices are written at once: the capture shortcut may start a new process that
    // reads them before this one quits.
    function remember(key, value) {
        Settings[key] = value;
        Settings.save();
    }

    function supported(instantiator, wanted, preferred) {
        let fallback = -1;
        for (let i = 0; i < instantiator.count; ++i) {
            const mode = instantiator.objectAt(i)?.mode;
            if (mode === wanted)
                return wanted;
            if (mode === preferred || fallback === -1)
                fallback = mode;
        }
        return fallback;
    }

    spacing: 0

    Instantiator {
        id: captureModes
        model: CaptureModeModel
        delegate: QtObject {
            required property int captureMode
            readonly property int mode: captureMode
        }
    }

    Instantiator {
        id: recordingModes
        model: RecordingModeModel
        delegate: QtObject {
            required property int recordingMode
            readonly property int mode: recordingMode
        }
    }

    // A disabled control gets no hover events, so the reason it is disabled is shown
    // from a hover handler on a wrapper around it.
    component MenuRadio: Item {
        id: radioRoot

        property alias text: radio.text
        property alias checked: radio.checked
        property alias radioEnabled: radio.enabled
        property string disabledReason
        signal clicked()

        Layout.fillWidth: true
        implicitWidth: radio.implicitWidth
        implicitHeight: radio.implicitHeight

        QQC.RadioButton {
            id: radio
            anchors.fill: parent
            padding: Kirigami.Units.smallSpacing
            // The checked state always mirrors Settings; a click only reports the choice.
            checkable: false
            onClicked: radioRoot.clicked()
        }

        HoverHandler {
            id: radioHover
        }

        QQC.ToolTip.text: disabledReason
        QQC.ToolTip.visible: radioHover.hovered && !radio.enabled && disabledReason !== ""
        QQC.ToolTip.delay: Kirigami.Units.toolTipDelay
    }

    TtToolButton {
        id: primaryButton

        Layout.preferredWidth: root.compact ? implicitHeight : implicitWidth
        display: root.compact ? TtToolButton.IconOnly : TtToolButton.TextBesideIcon
        icon.name: root.kind === CaptureSplitButton.Video ? "media-record" : "camera-photo"
        text: root.kind === CaptureSplitButton.Video
            ? i18nc("@action:button start a screen recording", "New Recording")
            : i18nc("@action:button take a screenshot", "New Screenshot")
        onClicked: root.captureRequested(root.kind === CaptureSplitButton.Video, root.captureMode, root.recordingMode)
    }

    TtToolButton {
        id: arrowButton

        display: TtToolButton.IconOnly
        // The arrow is a narrow segment of the split button, not a peer button.
        implicitWidth: Kirigami.Units.iconSizes.small + Kirigami.Units.smallSpacing * 2
        width: implicitWidth
        icon.name: "arrow-down"
        icon.width: Kirigami.Units.iconSizes.small
        icon.height: Kirigami.Units.iconSizes.small
        text: i18nc("@action:button", "Capture Options")
        down: pressed || modeMenu.visible
        // Re-clicking the arrow closes the panel, matching a normal split button.
        onClicked: modeMenu.visible ? modeMenu.close() : modeMenu.open()

        QQC.Popup {
            id: modeMenu

            // Sticky: choosing a kind or mode, or changing a setting, keeps it open.
            // Only a press outside the arrow, or the arrow itself, closes it.
            closePolicy: QQC.Popup.CloseOnPressOutsideParent
            // A menu may fall outside the window rather than be clipped by it.
            popupType: QQC.Popup.Window
            // Hang from the split button's left edge so the panel opens into the window.
            x: -primaryButton.width
            y: arrowButton.height
            padding: Kirigami.Units.smallSpacing

            contentItem: ColumnLayout {
                spacing: Kirigami.Units.smallSpacing

                MenuRadio {
                    text: i18nc("@option:radio capture kind", "Screenshot")
                    checked: root.kind === CaptureSplitButton.Screenshot
                    onClicked: root.remember("captureKind", CaptureSplitButton.Screenshot)
                }

                MenuRadio {
                    text: i18nc("@option:radio capture kind", "Video recording")
                    checked: root.kind === CaptureSplitButton.Video
                    radioEnabled: root.videoAvailable
                    disabledReason: root.videoUnavailableReason
                    onClicked: root.remember("captureKind", CaptureSplitButton.Video)
                }

                MenuRadio {
                    text: i18nc("@option:radio capture kind", "GIF")
                    checked: false
                    radioEnabled: root.gifAvailable
                    disabledReason: root.gifUnavailableReason
                    onClicked: root.remember("captureKind", CaptureSplitButton.Gif)
                }

                Kirigami.Separator {
                    Layout.fillWidth: true
                }

                Loader {
                    Layout.fillWidth: true
                    sourceComponent: root.kind === CaptureSplitButton.Video ? recordingSettings : screenshotSettings
                }

                Component {
                    id: screenshotSettings

                    ColumnLayout {
                        spacing: Kirigami.Units.smallSpacing

                        Repeater {
                            model: CaptureModeModel

                            delegate: MenuRadio {
                                required property var model

                                text: model.display
                                checked: root.captureMode === model.captureMode
                                onClicked: root.remember("captureMode", model.captureMode)
                            }
                        }

                        Kirigami.Separator {
                            Layout.fillWidth: true
                        }

                        CaptureSettingsColumn {
                            Layout.fillWidth: true
                        }
                    }
                }

                Component {
                    id: recordingSettings

                    ColumnLayout {
                        spacing: Kirigami.Units.smallSpacing

                        Repeater {
                            model: RecordingModeModel

                            delegate: MenuRadio {
                                required property var model

                                text: model.display
                                checked: root.recordingMode === model.recordingMode
                                onClicked: root.remember("recordingMode", model.recordingMode)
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
