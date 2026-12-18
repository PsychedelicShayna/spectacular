/* SPDX-FileCopyrightText: 2026 Alexandra Shayna Kömmerling
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import io.github.psychedelicshayna.spectacular

/* D36: saturation/value square, hue strip, alpha strip, hex field and the colour wheel's ten
 * presets. The picker never writes `colour` itself; it reports edits, and the owner decides what
 * they change. `final` is false while a drag is still going and true when an edit is complete.
 */
ColumnLayout {
    id: root

    property color colour: "black"

    signal colourEdited(color colour, bool final)

    // Hue survives achromatic colours: dragging to grey or black keeps the strip where it was.
    property real hue: 0
    property real saturation: 0
    property real value: 0
    property real alpha: 1
    readonly property color pickedColour: Qt.hsva(hue, saturation, value, alpha)
    readonly property real stripHeight: Kirigami.Units.gridUnit
    readonly property real markerSize: Kirigami.Units.gridUnit * 0.75

    spacing: Kirigami.Units.smallSpacing

    function syncFromColour() {
        if (Qt.colorEqual(pickedColour, colour))
            return;
        if (colour.hsvHue >= 0)
            hue = colour.hsvHue;
        saturation = colour.hsvSaturation;
        value = colour.hsvValue;
        alpha = colour.a;
    }

    function report(final) {
        discardHexEdit();
        emitEdit(pickedColour, final);
    }

    // A colour picked any other way wins over hex digits typed but not yet confirmed; the
    // field shows the picked colour again, so losing focus later applies nothing stale.
    function discardHexEdit() {
        hexField.text = Qt.binding(() => root.hexName(root.pickedColour));
        if (hexField.activeFocus)
            hexField.focus = false;
    }

    // After a complete edit the picker shows what the owner actually holds, which is the old
    // colour again when the edit was refused (a locked object). The sync runs from a timer the
    // picker owns rather than Qt.callLater, so it never runs after the picker is gone.
    function emitEdit(c, final) {
        root.colourEdited(c, final);
        if (final)
            syncTimer.restart();
    }

    Timer {
        id: syncTimer

        interval: 0
        onTriggered: root.syncFromColour()
    }

    function hexByte(component) {
        return Math.round(component * 255).toString(16).padStart(2, "0");
    }

    // #rrggbb, or #rrggbbaa when not opaque. Qt's own #aarrggbb order is not what people type.
    function hexName(c) {
        const rgb = "#" + hexByte(c.r) + hexByte(c.g) + hexByte(c.b);
        return c.a < 1 ? rgb + hexByte(c.a) : rgb;
    }

    function parseHex(text) {
        const digits = text.replace(/^#/, "");
        if (!/^([0-9a-fA-F]{3}|[0-9a-fA-F]{6}|[0-9a-fA-F]{8})$/.test(digits))
            return null;
        const full = digits.length === 3 ? digits.replace(/./g, "$&$&") : digits;
        const component = (index) => parseInt(full.substr(index, 2), 16) / 255;
        return Qt.rgba(component(0), component(2), component(4), full.length === 8 ? component(6) : 1);
    }

    onColourChanged: syncFromColour()
    Component.onCompleted: syncFromColour()

    AnnotationOptions.Palette {
        id: colourPalette
    }

    // Saturation left to right, value top to bottom.
    Rectangle {
        id: svArea
        Layout.fillWidth: true
        Layout.preferredHeight: Math.round(width * 0.6)
        color: Qt.hsva(root.hue, 1, 1, 1)
        border.width: 1
        border.color: Qt.alpha(palette.windowText, 0.3)

        Rectangle {
            anchors.fill: parent
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0; color: "white" }
                GradientStop { position: 1; color: "transparent" }
            }
        }
        Rectangle {
            anchors.fill: parent
            gradient: Gradient {
                GradientStop { position: 0; color: "transparent" }
                GradientStop { position: 1; color: "black" }
            }
        }

        Rectangle {
            x: root.saturation * svArea.width - width / 2
            y: (1 - root.value) * svArea.height - height / 2
            width: root.markerSize
            height: width
            radius: width / 2
            color: Qt.hsva(root.hue, root.saturation, root.value, 1)
            border.width: 2
            border.color: colourPalette.contrastColour(color)
        }

        MouseArea {
            anchors.fill: parent
            enabled: root.enabled
            preventStealing: true
            cursorShape: Qt.CrossCursor
            function pick(mouse) {
                root.saturation = Math.max(0, Math.min(1, mouse.x / width));
                root.value = 1 - Math.max(0, Math.min(1, mouse.y / height));
            }
            onPressed: (mouse) => { pick(mouse); root.report(false); }
            onPositionChanged: (mouse) => { pick(mouse); root.report(false); }
            onReleased: root.report(true)
            onCanceled: root.report(true)
        }
    }

    component Strip: Item {
        id: strip
        required property real position
        signal moved(real position)
        signal finished()

        Layout.fillWidth: true
        Layout.preferredHeight: root.stripHeight

        Rectangle {
            x: strip.position * (strip.width - width)
            anchors.verticalCenter: parent.verticalCenter
            z: 1
            width: Math.round(root.stripHeight / 2)
            height: strip.height + 4
            radius: 2
            color: "transparent"
            border.width: 2
            border.color: colourPalette.contrastColour(root.pickedColour)
        }

        MouseArea {
            anchors.fill: parent
            enabled: root.enabled
            preventStealing: true
            function pick(mouse) {
                strip.moved(Math.max(0, Math.min(1, mouse.x / width)));
            }
            onPressed: (mouse) => pick(mouse)
            onPositionChanged: (mouse) => pick(mouse)
            onReleased: strip.finished()
            onCanceled: strip.finished()
        }
    }

    Strip {
        position: root.hue
        onMoved: (position) => { root.hue = Math.min(position, 0.999); root.report(false); }
        onFinished: root.report(true)

        Rectangle {
            anchors.fill: parent
            border.width: 1
            border.color: Qt.alpha(palette.windowText, 0.3)
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0 / 6; color: Qt.hsva(0 / 6, 1, 1, 1) }
                GradientStop { position: 1 / 6; color: Qt.hsva(1 / 6, 1, 1, 1) }
                GradientStop { position: 2 / 6; color: Qt.hsva(2 / 6, 1, 1, 1) }
                GradientStop { position: 3 / 6; color: Qt.hsva(3 / 6, 1, 1, 1) }
                GradientStop { position: 4 / 6; color: Qt.hsva(4 / 6, 1, 1, 1) }
                GradientStop { position: 5 / 6; color: Qt.hsva(5 / 6, 1, 1, 1) }
                GradientStop { position: 1; color: Qt.hsva(0, 1, 1, 1) }
            }
        }
    }

    Strip {
        id: alphaStrip
        position: root.alpha
        onMoved: (position) => { root.alpha = position; root.report(false); }
        onFinished: root.report(true)

        // Checkerboard so that transparency is visible, in the theme's own tones.
        Grid {
            id: checker
            readonly property real cell: Math.max(2, Math.round(root.stripHeight / 2))
            anchors.fill: parent
            clip: true
            columns: Math.ceil(width / cell)
            Repeater {
                model: checker.columns * 2
                Rectangle {
                    required property int index
                    width: checker.cell
                    height: checker.cell
                    color: (index % checker.columns + Math.floor(index / checker.columns)) % 2 === 0
                        ? palette.base : palette.mid
                }
            }
        }
        Rectangle {
            anchors.fill: parent
            border.width: 1
            border.color: Qt.alpha(palette.windowText, 0.3)
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0; color: Qt.hsva(root.hue, root.saturation, root.value, 0) }
                GradientStop { position: 1; color: Qt.hsva(root.hue, root.saturation, root.value, 1) }
            }
        }
    }

    RowLayout {
        Layout.fillWidth: true
        spacing: Kirigami.Units.smallSpacing

        QQC.Label {
            text: i18nc("@label:textbox colour as hexadecimal digits", "Hex:")
        }

        QQC.TextField {
            id: hexField
            Layout.fillWidth: true
            text: root.hexName(root.pickedColour)
            inputMethodHints: Qt.ImhNoPredictiveText
            validator: RegularExpressionValidator {
                regularExpression: /#?([0-9a-fA-F]{0,8})/
            }
            onEditingFinished: {
                const parsed = root.parseHex(text);
                if (parsed === null) {
                    text = Qt.binding(() => root.hexName(root.pickedColour));
                    return;
                }
                if (!Qt.colorEqual(parsed, root.pickedColour))
                    root.emitEdit(parsed, true);
                text = Qt.binding(() => root.hexName(root.pickedColour));
            }
            TextContextMenuConnection {
                target: hexField
            }
        }
    }

    GridLayout {
        Layout.fillWidth: true
        columns: 5
        columnSpacing: Kirigami.Units.smallSpacing
        rowSpacing: Kirigami.Units.smallSpacing

        Repeater {
            model: colourPalette.presets

            QQC.AbstractButton {
                id: presetButton
                required property color modelData

                Layout.fillWidth: true
                implicitHeight: Kirigami.Units.gridUnit * 1.5
                enabled: root.enabled
                focusPolicy: Qt.TabFocus
                hoverEnabled: true
                QQC.ToolTip.text: root.hexName(modelData)
                QQC.ToolTip.visible: hovered
                QQC.ToolTip.delay: Kirigami.Units.toolTipDelay
                Accessible.name: QQC.ToolTip.text

                contentItem: Item {}
                background: Rectangle {
                    color: presetButton.modelData
                    radius: Kirigami.Units.cornerRadius
                    border.width: presetButton.hovered || presetButton.visualFocus ? 2 : 1
                    border.color: presetButton.hovered || presetButton.visualFocus
                        ? palette.highlight
                        : Qt.alpha(palette.windowText, 0.4)
                }

                onClicked: {
                    root.discardHexEdit();
                    root.emitEdit(Qt.rgba(modelData.r, modelData.g, modelData.b, 1), true);
                }
            }
        }
    }
}
