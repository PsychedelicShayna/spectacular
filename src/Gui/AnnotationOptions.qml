/* SPDX-FileCopyrightText: 2026 Alexandra Shayna Kömmerling
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

import QtQuick
import io.github.psychedelicshayna.spectacular
import org.kollage

/* The one place that decides what the annotation option controls edit.
 *
 * - A single selected smart object is edited under every tool: its properties win over the
 *   tool's defaults. A raster or image layer has no properties, so the tool's defaults show.
 * - A multiple selection is never edited through its primary member; the tool's defaults show.
 * - Nothing selected: the tool's defaults for the next object.
 * - While a transform session is open, the selected object is not edited at all: the session
 *   owns its preview, and committing the preview would record the unfinished transform.
 *
 * Reading a value never writes anything. Writes to an object go through the selection wrapper
 * and become undo steps: discrete edits (a toggle, a preset, a hex value, a released drag) are
 * committed at once, continuous ones (typing, spin box auto-repeat, a drag) after a short pause.
 * A waiting commit belongs to the wrapper of the document it was made in and is committed there
 * before that document stops being the edited one, before the tool changes, when the host asks
 * for pending edits (SpectacleCore.pendingEditsFlushRequested) and when this object goes away.
 * A transform starting commits it itself (AnnotationDocument::beginSelectionTransform).
 */
QtObject {
    id: root

    property AnnotationDocument document: null

    readonly property AnnotationTool tool: document ? document.tool : null
    readonly property SelectedItemWrapper selectedItem: document ? document.selectedItem : null

    readonly property int propertyMask: AnnotationTool.StrokeOption
        | AnnotationTool.FillOption
        | AnnotationTool.StrengthOption
        | AnnotationTool.FontOption
        | AnnotationTool.TextOption
        | AnnotationTool.NumberOption
        | AnnotationTool.ShadowOption

    // Bumped by every change that the lock and visibility queries below depend on, since those
    // are invokable functions with no notifier of their own.
    property int revision: 0

    readonly property bool multipleSelection: document ? document.multipleSelection : false
    readonly property int selectedLayerCount: document ? document.selectedLayerIds.length : 0
    readonly property bool hasSelection: selectedLayerCount > 0
    readonly property bool editsObject: selectedItem !== null
        && selectedItem.hasSelection
        && !multipleSelection
        && (selectedItem.options & propertyMask) !== 0
    readonly property int toolType: tool ? tool.type : AnnotationTool.NoTool
    // LayerModel roles (Kollage layerstore.h LayerModel::Role): LayerIdRole, then KindRole.
    readonly property int layerIdRole: Qt.UserRole + 1
    readonly property int kindRole: Qt.UserRole + 2
    // The kind of the single selected layer, or -1. Read from the layer model, since the
    // selection wrapper reports imported images and paint layers alike as `image`.
    readonly property int selectedLayerKind: {
        revision;
        if (!document || selectedLayerCount !== 1)
            return -1;
        const model = document.layerModel;
        const rows = model.rowCount();
        for (let row = 0; row < rows; ++row) {
            const index = model.index(row, 0);
            if (model.data(index, layerIdRole) == primaryLayerId)
                return model.data(index, kindRole);
        }
        return -1;
    }
    // An inserted image is an object too, but it has no style: under a shape or text tool it
    // shows as an object with only its transform controls, not as that tool's defaults. A
    // raster tool keeps showing its own defaults, since it may paint into the selection. A
    // paint layer is not an image object, so it never hides the tool's defaults.
    readonly property bool showsImageObject: !editsObject && !multipleSelection
        && selectedItem !== null && selectedItem.hasSelection
        && selectedLayerKind === LayerKind.Image
        && !(tool && tool.isRasterTool)
    readonly property bool showsObject: editsObject || showsImageObject
    readonly property bool eraser: !showsObject && toolType === AnnotationTool.EraserTool
    readonly property int options: editsObject ? selectedItem.options
        : showsImageObject ? 0 : (tool ? tool.options & propertyMask : 0)

    readonly property bool hasStroke: (options & AnnotationTool.StrokeOption) !== 0
    readonly property bool hasStrokeColour: hasStroke && !eraser
    readonly property bool hasFill: (options & AnnotationTool.FillOption) !== 0
    readonly property bool hasStrength: (options & AnnotationTool.StrengthOption) !== 0
    readonly property bool hasFont: (options & AnnotationTool.FontOption) !== 0
    readonly property bool hasNumber: (options & AnnotationTool.NumberOption) !== 0
    readonly property bool hasShadow: (options & AnnotationTool.ShadowOption) !== 0
    // Orientation is a property of text objects, and the default of the Text tool.
    readonly property bool hasTextOrientation: (options & AnnotationTool.TextOption) !== 0
    // The string itself only exists on an object.
    readonly property bool hasText: editsObject && (options & AnnotationTool.TextOption) !== 0
    readonly property bool hasStrokeLayers: toolType === AnnotationTool.FreehandTool
        || toolType === AnnotationTool.HighlighterTool
    readonly property bool hasProperties: options !== 0

    readonly property var primaryLayerId: document ? document.primaryLayerId : 0
    // D32: a property lock or a layer lock makes geometry and style read-only; a content lock or
    // a layer lock makes the text read-only.
    readonly property bool propertyLocked: {
        revision;
        return editsObject && (document.isPropertyLocked(primaryLayerId) || document.isLayerLocked(primaryLayerId));
    }
    readonly property bool contentLocked: {
        revision;
        return editsObject && (document.isContentLocked(primaryLayerId) || document.isLayerLocked(primaryLayerId));
    }
    readonly property bool canEditProperties: tool !== null && (!editsObject || (!propertyLocked && !transformActive))
    readonly property bool canEditText: hasText && !contentLocked && !transformActive

    readonly property color strokeColour: editsObject ? selectedItem.strokeColor : (tool ? tool.strokeColor : "transparent")
    readonly property int strokeWidth: editsObject ? selectedItem.strokeWidth : (tool ? tool.strokeWidth : 0)
    readonly property color fillColour: editsObject ? selectedItem.fillColor : (tool ? tool.fillColor : "transparent")
    readonly property real strength: editsObject ? selectedItem.strength : (tool ? tool.strength : 0)
    readonly property font font: editsObject ? selectedItem.font : (tool ? tool.font : Qt.application.font)
    readonly property color fontColour: editsObject ? selectedItem.fontColor : (tool ? tool.fontColor : "transparent")
    readonly property int number: editsObject ? selectedItem.number : (tool ? tool.number : 0)
    readonly property bool shadow: editsObject ? selectedItem.shadow : (tool ? tool.shadow : false)
    readonly property string text: hasText ? selectedItem.text : ""
    readonly property int textOrientation: editsObject ? selectedItem.textOrientation
        : (tool ? tool.textOrientation : AnnotationTool.HorizontalText)
    readonly property bool strokesAsLayers: document ? document.strokesAsLayers : false

    // The colour options shown, in the order a swatch row lists them.
    readonly property var colourOptions: {
        const list = [];
        if (hasStrokeColour)
            list.push(AnnotationTool.StrokeOption);
        if (hasFill)
            list.push(AnnotationTool.FillOption);
        if (hasFont)
            list.push(AnnotationTool.FontOption);
        return list;
    }

    // D31 entry point. The selection as a whole needs something to transform, and every
    // selected layer has to be movable: none is property- or layer-locked or hidden, which is
    // what AnnotationDocument::beginSelectionTransform demands. Which layer is primary does not
    // matter; an empty paint layer in the selection is simply left alone.
    readonly property bool transformActive: document ? document.transformActive : false
    readonly property bool placementActive: document ? document.placementActive : false
    readonly property bool canTransform: {
        revision;
        if (!document || placementActive)
            return false;
        if (transformActive)
            return true;
        const ids = document.selectedLayerIds;
        if (ids.length === 0)
            return false;
        const bounds = document.selectionBounds;
        if (bounds.width <= 0 && bounds.height <= 0)
            return false;
        for (let i = 0; i < ids.length; ++i) {
            const id = ids[i];
            if (document.isPropertyLocked(id) || document.isLayerLocked(id) || document.isLayerHidden(id))
                return false;
        }
        return true;
    }
    readonly property bool canRotate: canTransform && !transformActive

    // Whether a host has anything to show for the current state.
    readonly property bool hasControls: hasProperties || hasStrokeLayers || hasSelection

    // The colour wheel follows the panel's rule: it edits the first colour the panel shows, on
    // the selected object when the panel edits that, otherwise as the tool's default, and not
    // at all when the panel cannot edit (a locked object, an open transform). An eraser, blur or
    // pixelate tool has no colour.
    readonly property int wheelOption: canEditProperties && colourOptions.length > 0 ? colourOptions[0] : 0
    readonly property bool wheelEnabled: wheelOption !== 0

    function pickWheel(colour) {
        const option = wheelOption;
        if (option !== 0)
            setColour(option, colour, true);
    }

    function colourProperty(option) {
        switch (option) {
        case AnnotationTool.StrokeOption:
            return "strokeColor";
        case AnnotationTool.FillOption:
            return "fillColor";
        case AnnotationTool.FontOption:
            return "fontColor";
        }
        return "";
    }

    function colour(option) {
        switch (option) {
        case AnnotationTool.StrokeOption:
            return strokeColour;
        case AnnotationTool.FillOption:
            return fillColour;
        case AnnotationTool.FontOption:
            return fontColour;
        }
        return Qt.rgba(0, 0, 0, 0);
    }

    // `final` marks the end of an edit gesture: it is committed now instead of after a pause.
    function apply(name, value, final) {
        if (!canEditProperties)
            return;
        if (editsObject) {
            const item = selectedItem;
            item[name] = value;
            edited(item, final);
        } else {
            tool[name] = value;
        }
    }

    function setColour(option, colour, final) {
        const name = colourProperty(option);
        if (name !== "")
            apply(name, colour, final);
    }

    // The alpha a colour had when it was switched off, per option, so switching it back on
    // restores a translucent colour instead of making it opaque.
    property var alphaBeforeDisable: ({})

    function setColourEnabled(option, enabled) {
        const current = colour(option);
        let alpha = 0;
        if (enabled) {
            alpha = alphaBeforeDisable[option] ?? 1;
        } else if (current.a > 0) {
            alphaBeforeDisable[option] = current.a;
        }
        setColour(option, Qt.rgba(current.r, current.g, current.b, alpha), true);
    }

    function setStrokeWidth(value, final) {
        apply("strokeWidth", value, final);
    }

    function setStrength(value, final) {
        apply("strength", value, final);
    }

    // A new font built from the shown one, so that no read-only value is written back to.
    function fontWith(changes) {
        const current = font;
        const spec = {
            family: current.family,
            styleName: current.styleName,
            weight: current.weight,
            italic: current.italic,
            underline: current.underline,
            strikeout: current.strikeout
        };
        if (changes.pointSize === undefined) {
            if (current.pointSize > 0)
                spec.pointSize = current.pointSize;
            else
                spec.pixelSize = current.pixelSize;
        }
        for (const key in changes)
            spec[key] = changes[key];
        return Qt.font(spec);
    }

    function setFontFamily(family) {
        apply("font", fontWith({ family: family, styleName: "" }), true);
    }

    function setFontPointSize(value, final) {
        apply("font", fontWith({ pointSize: value }), final);
    }

    function setFontBold(bold) {
        apply("font", fontWith({ styleName: "", weight: bold ? Font.Bold : Font.Normal }), true);
    }

    function setFontItalic(italic) {
        apply("font", fontWith({ styleName: "", italic: italic }), true);
    }

    function setNumber(value, final) {
        apply("number", value, final);
    }

    function setShadow(enabled) {
        apply("shadow", enabled, true);
    }

    function setTextOrientation(orientation) {
        apply("textOrientation", orientation, true);
    }

    // The text is pushed into the object as it is typed, so nothing typed is lost when focus
    // leaves the field some other way than Enter; the undo step follows a pause or the end.
    function setText(value, final) {
        if (!canEditText)
            return;
        const item = selectedItem;
        item.text = value;
        edited(item, final);
    }

    function setStrokesAsLayers(enabled) {
        if (document)
            document.strokesAsLayers = enabled;
    }

    function toggleTransform() {
        if (!canTransform)
            return;
        if (transformActive) {
            document.commitSelectionTransform();
            return;
        }
        flush();
        // A tool change commits any transform, so the tool goes first.
        tool.type = AnnotationTool.SelectTool;
        document.beginSelectionTransform();
    }

    function rotate(clockwise) {
        if (!canRotate)
            return;
        flush();
        const rotation = clockwise
            ? Qt.matrix4x4(0, -1, 0, 0,
                           1,  0, 0, 0,
                           0,  0, 1, 0,
                           0,  0, 0, 1)
            : Qt.matrix4x4( 0, 1, 0, 0,
                          -1, 0, 0, 0,
                           0, 0, 1, 0,
                           0, 0, 0, 1);
        document.applySelectionTransform(rotation);
        document.commitSelectionTransform();
    }

    // `final`: true commits now, false commits after a pause, null holds the commit for the end
    // of a drag (which always reports a final edit) while still flushing it if the document,
    // tool or host needs settled state first.
    function edited(item, final) {
        if (commitTimer.item && commitTimer.item !== item)
            flush();
        if (final === true) {
            commitTimer.stop();
            commitTimer.item = null;
            item.commitChanges();
        } else {
            commitTimer.item = item;
            if (final === null)
                commitTimer.stop();
            else
                commitTimer.restart();
        }
    }

    // Commit whatever edit is still waiting, into the document it was made in.
    function flush() {
        const item = commitTimer.item;
        commitTimer.stop();
        commitTimer.item = null;
        if (item && item.hasSelection)
            item.commitChanges();
    }

    onDocumentChanged: flush()
    Component.onDestruction: flush()

    readonly property Timer commitTimer: Timer {
        // Guarded: it becomes null if its document is destroyed first.
        property SelectedItemWrapper item: null
        interval: 250
        onTriggered: root.flush()
    }

    readonly property Connections documentConnections: Connections {
        target: root.document
        function onSelectedItemWrapperChanged() {
            // The wrapper now holds a fresh copy of its item: the document committed any edit
            // before a user-driven selection change, and an undo meant to drop it. Either way
            // there is nothing left to commit.
            if (root.commitTimer.item === root.selectedItem) {
                root.commitTimer.stop();
                root.commitTimer.item = null;
            }
            ++root.revision;
        }
        function onSelectionChanged() {
            ++root.revision;
        }
        function onLayerLocksChanged() {
            ++root.revision;
        }
        function onLayerVisibilityChanged() {
            ++root.revision;
        }
        // A layer's kind changes when it is rasterized; the layer model rebuilds then too.
        function onUndoStackDepthChanged() {
            ++root.revision;
        }
        function onLayersReset() {
            ++root.revision;
        }
        // beginSelectionTransform has just committed any edit still waiting; committing the
        // wrapper again from here on would record the unfinished transform.
        function onTransformActiveChanged() {
            if (root.document.transformActive && root.commitTimer.item === root.selectedItem) {
                root.commitTimer.stop();
                root.commitTimer.item = null;
            }
        }
    }

    readonly property Connections toolConnections: Connections {
        target: root.tool
        function onTypeChanged() {
            root.flush();
        }
    }

    // Emitted by the session core before a document is saved, exported or closed. Builds whose
    // core lacks the signal simply never call this.
    readonly property Connections coreConnections: Connections {
        target: SpectacleCore
        ignoreUnknownSignals: true
        function onPendingEditsFlushRequested() {
            root.flush();
        }
    }

    // The ten colours of the colour wheel and the inline picker (D36), and the outline that keeps
    // a swatch visible on whatever it is drawn over.
    component Palette: QtObject {
        readonly property list<color> presets: [
            "#ef4444", "#f97316", "#facc15", "#22c55e", "#06b6d4",
            "#3b82f6", "#8b5cf6", "#ec4899", "#ffffff", "#000000"
        ]

        // Dark on light colours, light on dark ones. These outline arbitrary image content, so
        // they cannot come from the widget palette.
        function contrastColour(colour) {
            const luminance = 0.2126 * colour.r + 0.7152 * colour.g + 0.0722 * colour.b;
            return colour.a < 0.5 || luminance > 0.5 ? Qt.rgba(0, 0, 0, 0.75) : Qt.rgba(1, 1, 1, 0.9);
        }
    }
}
