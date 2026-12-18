/* SPDX-FileCopyrightText: 2022 Noah Davis <noahadvs@gmail.com>
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

import QtQuick
import QtQuick.Layouts
import QtQuick.Templates as T
import QtQuick.Controls as QQC
import org.kde.kirigami as Kirigami
import io.github.psychedelicshayna.spectacular
import org.kollage

ButtonGrid {
    id: root
    property bool showUndoRedo: true
    property int buttonFocusPolicy: Qt.StrongFocus
    // The highlighted slot button, derived from the bindings rather than an exclusive
    // ButtonGroup: a group assigns `checked` directly and would break those bindings.
    readonly property Item checkedButton: {
        for (let index = 0; index < slotRepeater.count; ++index) {
            const button = slotRepeater.itemAt(index)
            if (button && button.checked) {
                return button
            }
        }
        return null
    }
    property bool isFullscreenCapture: false
    // The document the tools act on. The editor rail passes its tab's document; the capture
    // overlay keeps the core's current one.
    property var document: SpectacleCore.annotationDocument

    AnnotationTools {
        id: tools
        document: root.document
        captureMode: root.isFullscreenCapture
    }

    Loader {
        visible: active
        active: root.showUndoRedo
        sourceComponent: UndoRedoGroup {
            animationsEnabled: root.animationsEnabled
            buttonFocusPolicy: root.buttonFocusPolicy
            flow: root.flow
            spacing: root.spacing
        }
    }

    QQC.ToolTip {
        id: tooltip
        property T.AbstractButton target: null
        function shouldShow(target: T.AbstractButton) : bool {
            return target && (target.hovered || target.pressed)
                && target.display === QQC.ToolButton.IconOnly
        }
        parent: target || root
        text: {
            let name = target?.text ?? ""
            let extraHelp = target?.extraHelp ?? ""
            if (!extraHelp) {
                return name
            }
            extraHelp = extraHelp.replace(/\n/g, "<br>")
            // NOTE: We can't use CSS here because it's pretty broken in Qt Quick.
            // You either get the CSS as plain text in your output or rich text
            // formatting is just completely stopped.
            return `<html>${name}<br><font size="-1">${extraHelp}</font></html>`
        }
        visible: shouldShow(target)
        // Beside the button in a vertical bar, top-aligned with it. Centring on the tooltip's
        // own height re-entered its polish whenever the multi-line text was laid out.
        Binding on x {
            value: root.mirrored ?
                -(root.parent.leftPadding ?? 0) - tooltip.width
                : (tooltip.target ? tooltip.target.width + (root.parent.rightPadding ?? 0) : 0)
            when: root.flow === Grid.TopToBottom && tooltip.target
            restoreMode: Binding.RestoreBindingOrValue
        }
        Binding on y {
            value: 0
            when: root.flow === Grid.TopToBottom && tooltip.target
            restoreMode: Binding.RestoreBindingOrValue
        }
    }

    component SlotButton: QQC.ToolButton {
        id: button
        required property var modelData
        readonly property var slot: modelData
        readonly property bool grouped: slot.members.length > 1
        readonly property var shownMember: tools.shownMember(slot)
        readonly property string extraHelp: {
            const keys = [String(slot.number)].concat(shownMember.letters).join(", ")
            let help = i18nc("@info:tooltip %1 is a list of keys", "Shortcut: %1", keys)
            if (shownMember.extraHelp) {
                help += "\n" + shownMember.extraHelp
            }
            if (grouped) {
                help += "\n" + i18nc("@info:tooltip", "Right-click or press and hold for more tools")
            }
            return help
        }
        // The icon is centred; the number sits left of it and the triangle right of it.
        readonly property real iconExtent: Math.max(icon.width, icon.height, Kirigami.Units.iconSizes.smallMedium)
        readonly property real cornerMargin: Kirigami.Units.smallSpacing / 2
        readonly property real triangleSize: Kirigami.Units.smallSpacing + Kirigami.Units.smallSpacing / 2
        readonly property real cornerReserve: Math.max(numberLabel.implicitWidth, triangleSize) + cornerMargin * 2

        implicitWidth: Math.max(display === QQC.AbstractButton.IconOnly
                                    ? implicitHeight : implicitBackgroundWidth + leftInset + rightInset,
                                implicitContentWidth + leftPadding + rightPadding,
                                iconExtent + cornerReserve * 2)
        focusPolicy: root.buttonFocusPolicy
        display: root.displayMode
        checkable: true
        checked: tools.activeIndex(slot) >= 0
        text: shownMember.text
        icon.name: shownMember.icon
        // A click toggles `checked` and so replaces the binding; restore it, or keys that
        // change the tool later would no longer move the highlight here.
        onClicked: {
            tools.activate(shownMember)
            checked = Qt.binding(() => tools.activeIndex(slot) >= 0)
        }
        onPressAndHold: if (grouped) groupPopup.open()
        containmentMask: Item {
            parent: button
            readonly property rect rect: root.flow === Grid.TopToBottom ?
                Qt.rect(-root.x, -root.spacing / 2, parent.width + root.x * 2, parent.height + root.spacing)
                : Qt.rect(-root.spacing / 2, -root.y, parent.width + root.spacing, parent.height + root.y * 2)
            x: rect.x
            y: rect.y
            width: rect.width
            height: rect.height
        }
        Binding {
            target: tooltip
            property: "target"
            value: button
            when: tooltip.shouldShow(button)
            restoreMode: Binding.RestoreNone
        }

        // Takes the right button only, so left clicks still reach the button, and a
        // right-click never reaches what lies under the toolbar.
        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.RightButton
            onPressed: (mouse) => {
                if (button.grouped)
                    groupPopup.open()
            }
        }

        QQC.Label {
            id: numberLabel
            x: button.cornerMargin
            y: button.cornerMargin
            text: String(button.slot.number)
            font: Kirigami.Theme.smallFont
            color: button.palette.buttonText
            opacity: button.enabled ? 0.7 : 0.35
        }

        Canvas {
            x: button.width - width - button.cornerMargin
            y: button.height - height - button.cornerMargin
            width: button.triangleSize
            height: button.triangleSize
            visible: button.grouped
            opacity: button.enabled ? 0.75 : 0.35
            readonly property color fillColor: button.palette.buttonText
            onFillColorChanged: requestPaint()
            onPaint: {
                const context = getContext("2d");
                context.reset();
                context.fillStyle = fillColor;
                context.beginPath();
                context.moveTo(width, 0);
                context.lineTo(width, height);
                context.lineTo(0, height);
                context.closePath();
                context.fill();
            }
        }

        // Modal so a press outside only dismisses it, and focused so Escape closes only the
        // flyout instead of reaching the host's cancel shortcut.
        QQC.Popup {
            id: groupPopup
            parent: button
            focus: true
            modal: true
            dim: false
            x: root.flow === Grid.TopToBottom ? (root.mirrored ? -width : button.width) : 0
            y: root.flow === Grid.TopToBottom ? 0 : button.height
            margins: 0
            padding: Kirigami.Units.smallSpacing / 2
            closePolicy: QQC.Popup.CloseOnEscape | QQC.Popup.CloseOnPressOutside

            contentItem: ColumnLayout {
                spacing: 0
                Repeater {
                    model: button.grouped ? button.slot.members : []
                    delegate: QQC.ToolButton {
                        required property var modelData
                        Layout.fillWidth: true
                        display: QQC.AbstractButton.TextBesideIcon
                        focusPolicy: Qt.StrongFocus
                        text: modelData.text
                        icon.name: modelData.icon
                        highlighted: tools.matches(modelData)
                        onClicked: {
                            tools.activate(modelData);
                            groupPopup.close();
                        }
                    }
                }
            }
        }
    }

    Repeater {
        id: slotRepeater
        model: tools.toolSlots
        delegate: SlotButton {}
    }
}
