/*
 *  SPDX-FileCopyrightText: 2022 Marco Martin <mart@kde.org>
 *
 *  SPDX-License-Identifier: LGPL-2.0-or-later
 */

import QtQuick
import QtQuick.Layouts
import org.kollage
import io.github.psychedelicshayna.spectacular

AnnotationViewport {
    id: root

    document: SpectacleCore.annotationDocument
    viewportRect: Qt.rect(0, 0, width, height)

    onPressedChanged: if (pressed) {
        if (textTool.shouldShow) {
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


    component ToolShortcut: Shortcut {
        required property int tool
        enabled: root.enabled && !textTool.shouldShow
        onActivated: root.document.tool.type = tool
    }

    ToolShortcut {
        sequences: ["1", "C"]
        tool: AnnotationTool.CropTool
    }
    ToolShortcut {
        sequences: ["2", "S"]
        tool: AnnotationTool.SelectTool
    }
    ToolShortcut {
        sequences: ["3", "F"]
        tool: AnnotationTool.FreehandTool
    }
    ToolShortcut {
        sequences: ["4", "H"]
        tool: AnnotationTool.HighlighterTool
    }
    ToolShortcut {
        sequences: ["5", "L"]
        tool: AnnotationTool.LineTool
    }
    ToolShortcut {
        sequences: ["6", "A"]
        tool: AnnotationTool.ArrowTool
    }
    ToolShortcut {
        sequences: ["7", "R"]
        tool: AnnotationTool.RectangleTool
    }
    ToolShortcut {
        sequences: ["8", "E"]
        tool: AnnotationTool.EllipseTool
    }
    ToolShortcut {
        sequences: ["9", "P"]
        tool: AnnotationTool.PixelateTool
    }
    ToolShortcut {
        sequences: ["0", "B"]
        tool: AnnotationTool.BlurTool
    }
    ToolShortcut {
        sequences: ["T"]
        tool: AnnotationTool.TextTool
    }
    ToolShortcut {
        sequences: ["N"]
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
}
