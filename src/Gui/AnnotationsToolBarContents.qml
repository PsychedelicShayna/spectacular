/* SPDX-FileCopyrightText: 2022 Noah Davis <noahadvs@gmail.com>
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

import QtQuick
import QtQuick.Templates as T
import QtQuick.Controls as QQC
import io.github.psychedelicshayna.spectacular
import org.kollage

ButtonGrid {
    id: root
    property bool showUndoRedo: true
    property int buttonFocusPolicy: Qt.StrongFocus
    property bool showNoneButton: false
    property alias checkedButton: toolGroup.checkedButton
    property bool isFullscreenCapture: false

    readonly property AnnotationTool tool: SpectacleCore.annotationDocument.tool
    readonly property int toolType: tool?.type ?? AnnotationTool.NoTool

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

    QQC.ButtonGroup {
        id: toolGroup
        exclusive: true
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
        Binding on x {
            value: root.mirrored ?
                -root.parent.leftPadding - tooltip.width
                : (tooltip.target ? tooltip.target.width + root.parent.rightPadding : 0)
            when: root.flow === Grid.TopToBottom && tooltip.target
            restoreMode: Binding.RestoreBindingOrValue
        }
        Binding on y {
            value: tooltip.target ? // target check needed to prevent warnings
                dprRound((tooltip.target.height - tooltip.height) / 2) : 0
            when: root.flow === Grid.TopToBottom && tooltip.target
            restoreMode: Binding.RestoreBindingOrValue
        }
    }

    component ToolButton: QQC.ToolButton {
        id: button
        property string extraHelp: ""
        focusPolicy: root.buttonFocusPolicy
        display: root.displayMode
        checkable: true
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
    }

    component GroupToolButton: ToolButton {
        id: groupButton
        required property var members
        property int leaderIndex: 0
        readonly property int activeIndex: {
            for (let index = 0; index < members.length; ++index) {
                if (members[index].tool === root.toolType) {
                    return index;
                }
            }
            return leaderIndex;
        }
        readonly property var activeMember: members[activeIndex]

        text: activeMember.text
        icon.name: activeMember.icon
        extraHelp: activeMember.extraHelp ?? ""
        enabled: members.some(member => member.enabled ?? true)
        checked: members.some(member => member.tool === root.toolType)
        onClicked: {
            if (activeMember.enabled ?? true) {
                root.tool.type = activeMember.tool;
            }
        }
        onPressAndHold: groupPopup.open()

        Canvas {
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            anchors.margins: 3
            width: 7
            height: 7
            opacity: groupButton.enabled ? 0.75 : 0.35
            onPaint: {
                const context = getContext("2d");
                context.reset();
                context.fillStyle = groupButton.palette.buttonText;
                context.beginPath();
                context.moveTo(width, 0);
                context.lineTo(width, height);
                context.lineTo(0, height);
                context.closePath();
                context.fill();
            }

            MouseArea {
                anchors.fill: parent
                anchors.margins: -5
                onClicked: groupPopup.open()
            }
        }

        QQC.Popup {
            id: groupPopup
            parent: groupButton
            x: root.flow === Grid.TopToBottom ? groupButton.width : 0
            y: root.flow === Grid.TopToBottom ? 0 : groupButton.height
            padding: 2
            closePolicy: QQC.Popup.CloseOnEscape | QQC.Popup.CloseOnPressOutside

            contentItem: Column {
                Repeater {
                    model: groupButton.members
                    delegate: QQC.ToolButton {
                        required property var modelData
                        width: implicitWidth
                        display: QQC.AbstractButton.TextBesideIcon
                        text: modelData.text
                        icon.name: modelData.icon
                        enabled: modelData.enabled ?? true
                        highlighted: modelData.tool === root.toolType
                        onClicked: {
                            root.tool.type = modelData.tool;
                            groupPopup.close();
                        }
                    }
                }
            }
        }
    }

    // Used in the image viewer where one might want to drag and drop or pan around a viewport
    Loader {
        active: root.showNoneButton
        visible: active
        sourceComponent: ToolButton {
            QQC.ButtonGroup.group: toolGroup
            text: i18nc("@action:intoolbar no tool, to allow dragging", "None")
            icon.name: "transform-browse"
            onClicked: root.tool.type = AnnotationTool.NoTool
            // Crop represents NoTool during fullscreen captures.
            checked: root.toolType === AnnotationTool.NoTool && !root.isFullscreenCapture
        }
    }
    GroupToolButton {
        QQC.ButtonGroup.group: toolGroup
        leaderIndex: root.isFullscreenCapture ? 0 : 1
        members: [
            {
                text: i18nc("@action:intoolbar crop image tool", "Crop"),
                icon: "transform-crop",
                tool: root.isFullscreenCapture ? AnnotationTool.NoTool : AnnotationTool.CropTool
            },
            {
                text: i18nc("@action:intoolbar select annotation tool", "Select"),
                icon: "edit-select",
                tool: AnnotationTool.SelectTool,
                enabled: SpectacleCore.annotationDocument.undoStackDepth > 0
            }
        ]
    }
    GroupToolButton {
        id: shapeButton
        QQC.ButtonGroup.group: toolGroup
        members: [
            {
                text: i18nc("@action:intoolbar rectangle tool", "Rectangle"),
                icon: "draw-rectangle",
                tool: AnnotationTool.RectangleTool,
                extraHelp: i18nc("@info:tooltip",
                    "Shift: Snap to diagonal movements\nControl: Resize from center")
            },
            {
                text: i18nc("@action:intoolbar ellipse tool", "Ellipse"),
                icon: "draw-ellipse",
                tool: AnnotationTool.EllipseTool,
                extraHelp: i18nc("@info:tooltip",
                    "Shift: Snap to diagonal movements\nControl: Resize from center")
            }
        ]
    }
    ToolButton {
        QQC.ButtonGroup.group: toolGroup
        text: i18nc("@action:intoolbar arrow line tool", "Arrow")
        extraHelp: lineButton.extraHelp
        icon.name: "draw-arrow"
        checked: root.toolType === AnnotationTool.ArrowTool
        onClicked: root.tool.type = AnnotationTool.ArrowTool
    }
    ToolButton {
        id: lineButton
        QQC.ButtonGroup.group: toolGroup
        text: i18nc("@action:intoolbar straight line tool", "Line")
        extraHelp: i18nc("@info:tooltip", "Shift: Snap to 45 degree increments")
        icon.name: "draw-line"
        checked: root.toolType === AnnotationTool.LineTool
        onClicked: root.tool.type = AnnotationTool.LineTool
    }
    ToolButton {
        id: freehandButton
        QQC.ButtonGroup.group: toolGroup
        text: i18nc("@action:intoolbar freehand line tool", "Freehand")
        extraHelp: i18nc("@info:tooltip", "Shift: Snap to straight lines")
        icon.name: "draw-freehand"
        checked: root.toolType === AnnotationTool.FreehandTool
        onClicked: root.tool.type = AnnotationTool.FreehandTool
    }
    ToolButton {
        QQC.ButtonGroup.group: toolGroup
        text: i18nc("@action:intoolbar text tool", "Text")
        icon.name: "draw-text"
        checked: root.toolType === AnnotationTool.TextTool
        onClicked: root.tool.type = AnnotationTool.TextTool
    }
    ToolButton {
        QQC.ButtonGroup.group: toolGroup
        text: i18nc("@action:intoolbar image tool", "Image")
        icon.name: "insert-image"
        checked: root.toolType === AnnotationTool.ImageTool
        onClicked: root.tool.type = AnnotationTool.ImageTool
    }
    ToolButton {
        QQC.ButtonGroup.group: toolGroup
        text: i18nc("@action:intoolbar number stamp tool", "Number")
        icon.name: "draw-number"
        checked: root.toolType === AnnotationTool.NumberTool
        onClicked: root.tool.type = AnnotationTool.NumberTool
    }
    ToolButton {
        QQC.ButtonGroup.group: toolGroup
        text: i18nc("@action:intoolbar highlighter line tool", "Highlighter")
        extraHelp: freehandButton.extraHelp
        icon.name: "draw-highlight"
        checked: root.toolType === AnnotationTool.HighlighterTool
        onClicked: root.tool.type = AnnotationTool.HighlighterTool
    }
    ToolButton {
        QQC.ButtonGroup.group: toolGroup
        text: i18nc("@action:intoolbar pixelate tool", "Pixelate")
        extraHelp: shapeButton.activeMember.extraHelp
        icon.name: "pixelate"
        checked: root.toolType === AnnotationTool.PixelateTool
        onClicked: root.tool.type = AnnotationTool.PixelateTool
    }
    ToolButton {
        QQC.ButtonGroup.group: toolGroup
        text: i18nc("@action:intoolbar blur tool", "Blur")
        extraHelp: shapeButton.activeMember.extraHelp
        icon.name: "blur"
        checked: root.toolType === AnnotationTool.BlurTool
        onClicked: root.tool.type = AnnotationTool.BlurTool
    }
}
