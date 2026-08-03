/*
 *  SPDX-FileCopyrightText: 2022 Marco Martin <mart@kde.org>
 *
 *  SPDX-License-Identifier: LGPL-2.0-or-later
 */

import QtQuick
import QtQuick.Layouts
import io.github.psychedelicshayna.spectacular
import org.kollage

AnnotationViewport {
    id: root

    // Capture mode represents cropping as NoTool; document editing uses CropTool.
    property bool captureMode: false

    function activateSelectionSlot() {
        const cropTool = captureMode ? AnnotationTool.NoTool : AnnotationTool.CropTool;
        document.tool.type = document.tool.type === cropTool ? AnnotationTool.SelectTool : cropTool;
    }

    document: SpectacleCore.annotationDocument
    viewportRect: Qt.rect(0, 0, width, height)
    onPressedChanged: {
        if (pressed) {
            if (textTool.shouldShow)
                textTool.forceActiveFocus(Qt.MouseFocusReason);

        }
    }

    Item {
        x: -root.viewportRect.x
        y: -root.viewportRect.y
        transformOrigin: Item.TopLeft

        TextTool {
            id: textTool

            viewport: root
        }

        AnnotationSelectionTool {
            id: selectionTool

            viewport: root
        }

        HoverOutline {
            viewport: root
            hidden: selectionTool.hovered || selectionTool.dragging
        }

    }

    Shortcut {
        enabled: root.enabled && !textTool.shouldShow
        sequence: "1"
        onActivated: root.activateSelectionSlot()
    }

    ToolShortcut {
        sequence: "2"
        tool: AnnotationTool.RectangleTool
    }

    ToolShortcut {
        sequence: "4"
        tool: AnnotationTool.EllipseTool
    }

    ToolShortcut {
        sequence: "5"
        tool: AnnotationTool.ArrowTool
    }

    ToolShortcut {
        sequence: "6"
        tool: AnnotationTool.LineTool
    }

    ToolShortcut {
        sequence: "7"
        tool: AnnotationTool.FreehandTool
    }

    ToolShortcut {
        sequence: "8"
        tool: AnnotationTool.TextTool
    }

    ToolShortcut {
        sequence: "9"
        tool: AnnotationTool.ImageTool
    }

    ToolShortcut {
        sequence: "C"
        tool: AnnotationTool.CropTool
    }

    ToolShortcut {
        sequence: "S"
        tool: AnnotationTool.SelectTool
    }

    ToolShortcut {
        sequence: "F"
        tool: AnnotationTool.FreehandTool
    }

    ToolShortcut {
        sequence: "H"
        tool: AnnotationTool.HighlighterTool
    }

    ToolShortcut {
        sequence: "L"
        tool: AnnotationTool.LineTool
    }

    ToolShortcut {
        sequence: "A"
        tool: AnnotationTool.ArrowTool
    }

    ToolShortcut {
        sequence: "R"
        tool: AnnotationTool.RectangleTool
    }

    ToolShortcut {
        sequence: "E"
        tool: AnnotationTool.EllipseTool
    }

    ToolShortcut {
        sequence: "P"
        tool: AnnotationTool.PixelateTool
    }

    ToolShortcut {
        sequence: "B"
        tool: AnnotationTool.BlurTool
    }

    ToolShortcut {
        sequence: "T"
        tool: AnnotationTool.TextTool
    }

    ToolShortcut {
        sequence: "N"
        tool: AnnotationTool.NumberTool
    }

    Shortcut {
        enabled: root.enabled
        sequences: [StandardKey.Undo]
        onActivated: root.document.undo()
    }

    Shortcut {
        enabled: root.enabled
        sequences: [StandardKey.Redo]
        onActivated: root.document.redo()
    }

    component ToolShortcut: Shortcut {
        required property int tool

        enabled: root.enabled && !textTool.shouldShow
        onActivated: root.document.tool.type = tool
    }

}
