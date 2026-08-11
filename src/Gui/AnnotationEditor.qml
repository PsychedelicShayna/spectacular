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

    // Slot 1 leads with what the mode is for: cropping the capture, or selecting objects
    // while editing. Pressing it again cycles to the other member of the pair.
    function activateSelectionSlot() {
        const cropTool = captureMode ? AnnotationTool.NoTool : AnnotationTool.CropTool;
        const primary = captureMode ? cropTool : AnnotationTool.SelectTool;
        const secondary = captureMode ? AnnotationTool.SelectTool : cropTool;
        document.tool.type = document.tool.type === primary ? secondary : primary;
    }

    // Rectangle and ellipse are the same gesture with a different outline, so they share
    // a slot and cycle, the way crop and select do.
    function activateShapeSlot() {
        document.tool.type = document.tool.type === AnnotationTool.RectangleTool
            ? AnnotationTool.EllipseTool
            : AnnotationTool.RectangleTool;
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
        enabled: root.enabled && !textTool.shouldShow && document && document.selectedItem.hasSelection
        sequence: "Ctrl+T"
        onActivated: {
            if (!document)
                return;
            document.tool.type = AnnotationTool.SelectTool;
            if (document.transformActive)
                document.commitSelectionTransform();
            else
                document.beginSelectionTransform();
        }
    }

    Shortcut {
        enabled: root.enabled && !textTool.shouldShow
        sequence: "1"
        onActivated: root.activateSelectionSlot()
    }

    Shortcut {
        enabled: root.enabled && !textTool.shouldShow
        sequence: "2"
        onActivated: root.activateShapeSlot()
    }

    ToolShortcut {
        sequence: "3"
        tool: AnnotationTool.ArrowTool
    }

    ToolShortcut {
        sequence: "4"
        tool: AnnotationTool.LineTool
    }

    ToolShortcut {
        sequence: "5"
        tool: AnnotationTool.FreehandTool
    }

    ToolShortcut {
        sequence: "6"
        tool: AnnotationTool.TextTool
    }

    ToolShortcut {
        sequence: "7"
        tool: AnnotationTool.ImageTool
    }

    ToolShortcut {
        sequence: "8"
        tool: AnnotationTool.NumberTool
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
