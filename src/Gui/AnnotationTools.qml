/* SPDX-FileCopyrightText: 2026 Alexandra Shayna Kömmerling
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

import QtQuick
import org.kollage

// The one map of annotation tools to slots, numbers and letters. The editor's keyboard
// shortcuts and the toolbar buttons both go through it, so keys and buttons cannot disagree.
QtObject {
    id: root

    property AnnotationDocument document
    // Capture mode represents cropping as NoTool and leads slot 1 with it; editing a
    // document uses CropTool and leads slot 1 with Select.
    property bool captureMode: false

    readonly property var crop: ({
        text: i18nc("@action:intoolbar crop image tool", "Crop"),
        icon: "transform-crop",
        tool: captureMode ? AnnotationTool.NoTool : AnnotationTool.CropTool,
        letters: ["C"]
    })
    readonly property var select: ({
        text: i18nc("@action:intoolbar select annotation tool", "Select"),
        icon: "edit-select",
        tool: AnnotationTool.SelectTool,
        letters: ["V", "S"]
    })
    readonly property string shapeHelp: i18nc("@info:tooltip",
        "Shift: Snap to diagonal movements\nControl: Resize from center")
    readonly property string lineHelp: i18nc("@info:tooltip", "Shift: Snap to 45 degree increments")
    readonly property string strokeHelp: i18nc("@info:tooltip", "Shift: Snap to straight lines")

    // Visible button order equals number order; `0` is the tenth slot.
    readonly property var toolSlots: [
        { number: 1, members: captureMode ? [crop, select] : [select, crop] },
        { number: 2, members: [{
            text: i18nc("@action:intoolbar rectangle tool", "Rectangle"),
            icon: "draw-rectangle",
            tool: AnnotationTool.RectangleTool,
            letters: ["R"],
            extraHelp: shapeHelp
        }] },
        { number: 3, members: [{
            text: i18nc("@action:intoolbar diamond tool", "Diamond"),
            icon: "choice-rhomb",
            tool: AnnotationTool.DiamondTool,
            letters: ["D"],
            extraHelp: shapeHelp
        }] },
        { number: 4, members: [{
            text: i18nc("@action:intoolbar ellipse tool", "Ellipse"),
            icon: "draw-ellipse",
            tool: AnnotationTool.EllipseTool,
            letters: ["O"],
            extraHelp: shapeHelp
        }] },
        { number: 5, members: [{
            text: i18nc("@action:intoolbar arrow line tool", "Arrow"),
            icon: "draw-arrow",
            tool: AnnotationTool.ArrowTool,
            letters: ["A"],
            extraHelp: lineHelp
        }] },
        { number: 6, members: [{
            text: i18nc("@action:intoolbar straight line tool", "Line"),
            icon: "draw-line",
            tool: AnnotationTool.LineTool,
            letters: ["L"],
            extraHelp: lineHelp
        }] },
        { number: 7, members: [{
            text: i18nc("@action:intoolbar freehand line tool", "Pencil"),
            icon: "draw-freehand",
            tool: AnnotationTool.FreehandTool,
            letters: ["P"],
            extraHelp: strokeHelp
        }, {
            text: i18nc("@action:intoolbar highlighter line tool", "Highlighter"),
            icon: "draw-highlight",
            tool: AnnotationTool.HighlighterTool,
            letters: ["H"],
            extraHelp: strokeHelp
        }] },
        { number: 8, members: [{
            text: i18nc("@action:intoolbar text tool", "Text"),
            icon: "draw-text",
            tool: AnnotationTool.TextTool,
            orientation: AnnotationTool.HorizontalText,
            letters: ["T"]
        }, {
            text: i18nc("@action:intoolbar vertical text tool", "Vertical Text"),
            icon: "format-text-direction-vertical",
            tool: AnnotationTool.TextTool,
            orientation: AnnotationTool.VerticalText,
            letters: []
        }, {
            text: i18nc("@action:intoolbar number stamp tool", "Number"),
            icon: "draw-number",
            tool: AnnotationTool.NumberTool,
            letters: ["N"]
        }] },
        { number: 9, members: [{
            text: i18nc("@action:intoolbar image tool", "Image"),
            icon: "insert-image",
            tool: AnnotationTool.ImageTool,
            letters: ["I"],
            extraHelp: i18nc("@info:tooltip", "Click to place the image from the clipboard")
        }] },
        { number: 0, members: [{
            text: i18nc("@action:intoolbar eraser tool", "Eraser"),
            icon: "draw-eraser",
            tool: AnnotationTool.EraserTool,
            letters: ["E"]
        }, {
            text: i18nc("@action:intoolbar blur tool", "Blur"),
            icon: "blur",
            tool: AnnotationTool.BlurTool,
            letters: ["B"],
            extraHelp: shapeHelp
        }, {
            text: i18nc("@action:intoolbar pixelate tool", "Pixelate"),
            icon: "pixelate",
            tool: AnnotationTool.PixelateTool,
            letters: ["X"],
            extraHelp: shapeHelp
        }] }
    ]

    readonly property var letters: {
        let result = [];
        for (const slot of toolSlots) {
            for (const member of slot.members) {
                result = result.concat(member.letters);
            }
        }
        return result;
    }

    function matches(member: var) : bool {
        const tool = document?.tool;
        if (!tool || tool.type !== member.tool) {
            return false;
        }
        return member.orientation === undefined || tool.textOrientation === member.orientation;
    }

    // Index of the slot's active variant, or -1 when another slot is active.
    function activeIndex(slot: var) : int {
        return slot.members.findIndex(member => matches(member));
    }

    // The variant a slot's button shows and activates: the active one, else the first.
    function shownMember(slot: var) : var {
        const index = activeIndex(slot);
        return slot.members[index < 0 ? 0 : index];
    }

    function activate(member: var) {
        const tool = document?.tool;
        if (!tool) {
            return;
        }
        if (member.orientation !== undefined) {
            tool.textOrientation = member.orientation;
        }
        tool.type = member.tool;
    }

    // From another slot, select the slot's first variant; within the active slot, advance and wrap.
    function activateSlot(number: int) : bool {
        const slot = toolSlots.find(slot => slot.number === number);
        if (!slot || !document) {
            return false;
        }
        const index = activeIndex(slot);
        activate(slot.members[index < 0 ? 0 : (index + 1) % slot.members.length]);
        return true;
    }

    function activateLetter(letter: string) : bool {
        for (const slot of toolSlots) {
            const member = slot.members.find(member => member.letters.includes(letter));
            if (member) {
                if (!document) {
                    return false;
                }
                activate(member);
                return true;
            }
        }
        return false;
    }
}
