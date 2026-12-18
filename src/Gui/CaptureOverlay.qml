/* SPDX-FileCopyrightText: 2022 Noah Davis <noahadvs@gmail.com>
 * SPDX-FileCopyrightText: 2022 Marco Martin <mart@kde.org>
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

import QtQuick
import QtQuick.Window
import QtQuick.Layouts
import QtQuick.Shapes
import QtQuick.Controls as QQC
import org.kde.kirigami as Kirigami
import io.github.psychedelicshayna.spectacular
import org.kollage

/**
 * This page is shown when using the rectangular region capture mode.
 *
 * - There is a `contextWindow` context property that can be used to
 * access the instance of the CaptureWindow.
 * - There is a `SelectionEditor` singleton instance that can be used to
 * access the instance of SelectionEditor instantiated by contextWindow.
 * - There is a `Selection` singleton instance that can be used to
 * access the size and position of the selected area set by SelectionEditor.
 */
MouseArea {
    // This needs to be a mousearea in orcer for the proper mouse events to be correctly filtered
    id: root
    readonly property rect viewportRect: Geometry.mapFromPlatformRect(screenToFollow.geometry, screenToFollow.devicePixelRatio)
    // The document's canvas starts at the desktop union's origin, which is negative when a
    // monitor sits left of or above the primary one.
    readonly property rect documentViewportRect: Qt.rect(viewportRect.x - SelectionEditor.screensRect.x,
                                                         viewportRect.y - SelectionEditor.screensRect.y,
                                                         viewportRect.width, viewportRect.height)
    // Only the overlay under the pointer carries the editor, toolbars and magnifier; the
    // others show the frozen desktop, dimming and the selection.
    readonly property bool interactive: contextWindow.interactive
    // The magnifier and size label follow the pointer itself: during a drag that crosses
    // monitors the pointer leaves the interactive screen, which keeps the editor until release.
    readonly property bool pointerHere: {
        const p = SelectionEditor.mousePosition
        return p.x >= viewportRect.x && p.x < viewportRect.x + viewportRect.width
            && p.y >= viewportRect.y && p.y < viewportRect.y + viewportRect.height
    }
    readonly property bool showsPointerFeedback: SelectionEditor.dragLocation !== SelectionEditor.None
        ? pointerHere : interactive
    readonly property AnnotationDocument document: annotationsLoader.item?.document ?? null
    readonly property bool wholeCanvasScope: SelectionEditor.scope === SelectionEditor.AllScreens
    readonly property bool emptyRegion: SelectionEditor.scope === SelectionEditor.Region
        && SelectionEditor.selection.empty
    readonly property bool layoutUsesCanvas: root.wholeCanvasScope || root.emptyRegion
    readonly property size rawSelectionSize: {
        const logicalSize = root.layoutUsesCanvas
            ? Qt.size(SelectionEditor.screensRect.width, SelectionEditor.screensRect.height)
            : SelectionEditor.selection.size
        const scale = () => {
            if (Geometry.rectContains(root.viewportRect, SelectionEditor.selection.rect)) {
                return contextWindow.devicePixelRatio
            } else if (!SpectacleCore.videoMode) {
                return SpectacleCore.annotationDocument.imageDpr
            }
            // The scale for KWin's region screencasting raw size is the largest of the overlapped screen scales.
            // If you have 3 screens (125%, 100%, 175% scales) and the region overlaps the 125% and 100% screens,
            // the recording will use the logical selection size times 1.25 for its raw size.
            let dpr = 0
            for (let window of contextWindow.captureWindows) {
                if (Geometry.rectIntersects(SelectionEditor.selection.rect, window.logicalX, window.logicalY, window.width, window.height)) {
                    dpr = Math.max(dpr, window.devicePixelRatio)
                }
            }
            return dpr
        }
        return Geometry.rawSize(logicalSize, scale())
    }

    focus: true
    acceptedButtons: Qt.LeftButton | Qt.RightButton
    hoverEnabled: true
    LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
    LayoutMirroring.childrenInherit: true
    anchors.fill: parent

    enabled: !SpectacleCore.videoPlatform.isRecording
    // Tools that carry a colour open the quick colour wheel on right-click. Crop keeps
    // right-click for scope cycling. Eraser has a stroke width but no colour.
    readonly property bool colourCapableTool: {
        const tool = root.document?.tool
        if (!tool) {
            return false
        }
        const options = tool.options
        return (options & (AnnotationTool.FillOption | AnnotationTool.FontOption)) !== 0
            || ((options & AnnotationTool.StrokeOption) !== 0 && tool.type !== AnnotationTool.EraserTool)
    }
    readonly property bool editingText: contextWindow.activeFocusItem instanceof TextEdit
        || contextWindow.activeFocusItem instanceof TextInput
    // False while a popup or dialog holds the keyboard; they live outside this item.
    readonly property bool focusInOverlay: {
        let item = contextWindow.activeFocusItem
        if (!item) {
            return true
        }
        while (item && item !== root) {
            item = item.parent
        }
        return item === root
    }
    property QtObject rasterizePrompt: null

    onInteractiveChanged: if (!interactive) {
        paintMessageTimer.stop()
        paintMessage.visible = false
    }

    onPressed: (mouse) => {
        if (mouse.button === Qt.RightButton && mouse.modifiers === Qt.NoModifier
            && root.interactive && root.colourCapableTool) {
            colourWheel.item?.open(mouse.x, mouse.y)
        }
    }

    AnimatedLoader {
        id: annotationsLoader
        anchors.fill: parent
        state: !SpectacleCore.videoMode ? "active" : "inactive"
        animationDuration: Kirigami.Units.veryLongDuration
        sourceComponent: root.interactive ? editorComponent : passiveViewportComponent
    }
    Component {
        id: editorComponent
        AnnotationEditor {
            document: SpectacleCore.annotationDocument
            viewportRect: root.documentViewportRect
            captureMode: true
            // Its shortcuts would otherwise act behind the rasterize question, or on keys typed
            // into one of our dialogs or menus. Text being edited keeps the editor enabled.
            enabled: !root.rasterizePrompt && !(contextWindow.keyboardElsewhere && !root.editingText)
        }
    }
    Component {
        id: passiveViewportComponent
        AnnotationViewport {
            document: SpectacleCore.annotationDocument
            viewportRect: root.documentViewportRect
            enabled: false
        }
    }

    component ToolButton : TtToolButton {
        focusPolicy: Qt.NoFocus
    }

    component ToolBarSizeLabel: SizeLabel {
        height: QmlUtils.iconTextButtonHeight
        size: root.rawSelectionSize
        leftPadding: Kirigami.Units.mediumSpacing + QmlUtils.fontMetrics.descent
        rightPadding: leftPadding
    }

    component Overlay: Rectangle {
        color: Settings.useLightMaskColor ? "white" : "black"
        opacity: if (SpectacleCore.videoPlatform.isRecording
            || (annotationsLoader.visible
                && root.layoutUsesCanvas
                && root.document && (!root.document.tool.isNoTool
                                     || root.document.undoStackDepth > 0))) {
            return 0
        } else if (root.layoutUsesCanvas) {
            return 0.25
        } else {
            return 0.5
        }
        LayoutMirroring.enabled: false
        Behavior on opacity {
            NumberAnimation {
                duration: Kirigami.Units.longDuration
                easing.type: Easing.OutCubic
            }
        }
    }
    Overlay { // top / full overlay when nothing selected
        id: topOverlay
        anchors.top: parent.top
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: selectionRectangle.visible ? selectionRectangle.top : parent.bottom
    }
    Overlay { // bottom
        id: bottomOverlay
        anchors.left: parent.left
        anchors.top: selectionRectangle.visible ? selectionRectangle.bottom : undefined
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        visible: selectionRectangle.visible && height > 0
    }
    Overlay { // left
        anchors {
            left: topOverlay.left
            top: topOverlay.bottom
            right: selectionRectangle.visible ? selectionRectangle.left : undefined
            bottom: bottomOverlay.top
        }
        visible: selectionRectangle.visible && height > 0 && width > 0
    }
    Overlay { // right
        anchors {
            left: selectionRectangle.visible ? selectionRectangle.right : undefined
            top: topOverlay.bottom
            right: topOverlay.right
            bottom: bottomOverlay.top
        }
        visible: selectionRectangle.visible && height > 0 && width > 0
    }

    AnimatedLoader {
        anchors.centerIn: parent
        visible: opacity > 0 && !SpectacleCore.videoPlatform.isRecording
        // Only where the pointer is, and only while there is no selection to act on.
        state: root.interactive && root.emptyRegion && topOverlay.opacity > 0 ? "active" : "inactive"
        sourceComponent: Kirigami.Heading {
            id: cropToolHelp
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            text: i18nc("@info basic crop tool explanation", "Click and drag to make a selection.")
            padding: cropToolHelpMetrics.height - cropToolHelpMetrics.descent
            leftPadding: cropToolHelpMetrics.height
            rightPadding: cropToolHelpMetrics.height
            background: FloatingBackground {
                radius: cropToolHelpMetrics.height
                color: Qt.alpha(palette.window, 0.9)
            }
            FontMetrics {
                id: cropToolHelpMetrics
                font: cropToolHelp.font
            }
        }
    }


    DashedOutline {
        id: selectionRectangle
        // We need to be a bit careful about staying out of the recorded area
        function roundPos(value: real) : real {
            return SpectacleCore.videoPlatform.isRecording ? dprFloor(value - (strokeWidth + 1 / contextWindow.devicePixelRatio)) : dprRound(value - strokeWidth)
        }
        function roundSize(value: real) : real {
            return SpectacleCore.videoPlatform.isRecording ? dprCeil(value + (strokeWidth + 1 / contextWindow.devicePixelRatio)) : dprRound(value + strokeWidth)
        }
        pathHints: ShapePath.PathLinear
        dashSvgPath: SpectacleCore.videoPlatform.isRecording ? svgPath : ""
        visible: !SelectionEditor.selection.empty
            && Geometry.rectIntersects(Qt.rect(x,y,width,height), Qt.rect(0,0,parent.width, parent.height))
        enabled: root.document?.tool.isNoTool || SpectacleCore.videoMode
        strokeWidth: dprRound(1)
        strokeColor: if (enabled) {
            return palette.active.highlight
        } else if (Settings.useLightMaskColor) {
            return "black"
        } else {
            return "white"
        }
        dashColor: SpectacleCore.videoPlatform.isRecording ? palette.active.base : strokeColor
        // We need to be a bit careful about staying out of the recorded area
        x: roundPos(SelectionEditor.selection.x - root.viewportRect.x)
        y: roundPos(SelectionEditor.selection.y - root.viewportRect.y)
        width: roundSize(SelectionEditor.selection.right - root.viewportRect.x) - x
        height: roundSize(SelectionEditor.selection.bottom - root.viewportRect.y) - y
    }

    Item {
        x: -root.viewportRect.x
        y: -root.viewportRect.y
        enabled: selectionRectangle.enabled
        component SelectionHandle: Handle {
            // Window, Monitor and All Screens selections cannot be resized; a drag draws a region.
            visible: enabled && selectionRectangle.visible && SelectionEditor.scope === SelectionEditor.Region
                && SelectionEditor.dragLocation === SelectionEditor.None
                && Geometry.rectIntersects(Qt.rect(x,y,width,height), root.viewportRect)
            fillColor: selectionRectangle.strokeColor
        }

        SelectionHandle {
            edges: Qt.TopEdge | Qt.LeftEdge
            x: SelectionEditor.handlesRect.x
            y: SelectionEditor.handlesRect.y
        }
        SelectionHandle {
            edges: Qt.LeftEdge
            x: SelectionEditor.handlesRect.x
            y: SelectionEditor.handlesRect.y + SelectionEditor.handlesRect.height/2 - height/2
        }
        SelectionHandle {
            edges: Qt.LeftEdge | Qt.BottomEdge
            x: SelectionEditor.handlesRect.x
            y: SelectionEditor.handlesRect.y + SelectionEditor.handlesRect.height - height
        }
        SelectionHandle {
            edges: Qt.TopEdge
            x: SelectionEditor.handlesRect.x + SelectionEditor.handlesRect.width/2 - width/2
            y: SelectionEditor.handlesRect.y
        }
        SelectionHandle {
            edges: Qt.BottomEdge
            x: SelectionEditor.handlesRect.x + SelectionEditor.handlesRect.width/2 - width/2
            y: SelectionEditor.handlesRect.y + SelectionEditor.handlesRect.height - height
        }
        SelectionHandle {
            edges: Qt.RightEdge
            x: SelectionEditor.handlesRect.x + SelectionEditor.handlesRect.width - width
            y: SelectionEditor.handlesRect.y + SelectionEditor.handlesRect.height/2 - height/2
        }
        SelectionHandle {
            edges: Qt.TopEdge | Qt.RightEdge
            x: SelectionEditor.handlesRect.x + SelectionEditor.handlesRect.width - width
            y: SelectionEditor.handlesRect.y
        }
        SelectionHandle {
            edges: Qt.RightEdge | Qt.BottomEdge
            x: SelectionEditor.handlesRect.x + SelectionEditor.handlesRect.width - width
            y: SelectionEditor.handlesRect.y + SelectionEditor.handlesRect.height - height
        }
    }

        QQC.Label {
            id: scopeLabel
            anchors.horizontalCenter: parent.horizontalCenter
            // Sit below the annotations toolbar, and the options bar hanging under it, when it is
            // docked at the top of this screen.
            readonly property real toolBarTop: atbLoader.y + screensRectItem.y
            y: atbLoader.visible && toolBarTop < root.height / 4
                ? toolBarTop + atbLoader.height + (atbLoader.item?.extentBelow ?? 0) + Kirigami.Units.smallSpacing
                : Kirigami.Units.largeSpacing
            visible: root.interactive
            z: 3
            text: i18nc("@info capture scope", "Scope: %1", SelectionEditor.scopeLabel)
            leftPadding: Kirigami.Units.mediumSpacing
            rightPadding: leftPadding
            topPadding: Kirigami.Units.smallSpacing
            bottomPadding: topPadding
            background: FloatingBackground {
                color: Qt.alpha(palette.window, 0.9)
            }
        }
    Item { // separate item because it needs to be above the stuff defined above
        id: screensRectItem
        readonly property bool allowToolbars: {
            let emptyHovered = (root.containsMouse || annotationsLoader.item?.hovered) && root.layoutUsesCanvas
            let menuVisible = ExportMenu.visible
            menuVisible |= OptionsMenu.visible
            menuVisible |= HelpMenu.visible
            menuVisible |= ScreenshotModeMenu.visible
            menuVisible |= RecordingModeMenu.visible
            let pressed = SelectionEditor.dragLocation || annotationsLoader.item?.anyPressed
            return !SpectacleCore.videoPlatform.isRecording && !pressed
                && (emptyHovered || !root.layoutUsesCanvas || menuVisible)
        }
        width: SelectionEditor.screensRect.width
        height: SelectionEditor.screensRect.height
        x: -root.viewportRect.x
        y: -root.viewportRect.y


        // Toolbars stay on the overlay under the pointer, inside its own screen.
        function getScreenForEdge(unusedYEdge) {
            return root.viewportRect
        }

        function getDominantScreenRect() {
            return root.viewportRect
        }

        function constrainToRect(proposedX, itemWidth, boundaryRect, padding) {
            const minX = boundaryRect.x + padding;
            const maxX = boundaryRect.x + boundaryRect.width - itemWidth - padding;
            return Math.max(minX, Math.min(proposedX, maxX));
        }
            

        // Magnifier
        Loader {
            id: magnifierLoader
            readonly property point targetPoint: {
                // Without this guard every hover sample re-evaluates the lens geometry even
                // while it is hidden, and its sourceRect change schedules a fullscreen frame.
                if (!active || !SelectionEditor.showMagnifier) {
                    return Qt.point(0, 0)
                }
                if (SelectionEditor.magnifierLocation === SelectionEditor.FollowMouse) {
                    return SelectionEditor.mousePosition
                } else {
                    let x = -width
                    let y = -height
                    if (SelectionEditor.magnifierLocation === SelectionEditor.TopLeft
                        || SelectionEditor.magnifierLocation === SelectionEditor.Left
                        || SelectionEditor.magnifierLocation === SelectionEditor.BottomLeft) {
                        x = SelectionEditor.selection.left
                    } else if (SelectionEditor.magnifierLocation === SelectionEditor.TopRight
                        || SelectionEditor.magnifierLocation === SelectionEditor.Right
                        || SelectionEditor.magnifierLocation === SelectionEditor.BottomRight) {
                        x = SelectionEditor.selection.right
                    } else if (SelectionEditor.magnifierLocation === SelectionEditor.Top
                        || SelectionEditor.magnifierLocation === SelectionEditor.Bottom) {
                        if (SelectionEditor.dragLocation !== SelectionEditor.None) {
                            x = SelectionEditor.mousePosition.x
                        } else {
                            x = SelectionEditor.selection.horizontalCenter
                        }
                    }
                    if (SelectionEditor.magnifierLocation === SelectionEditor.TopLeft
                        || SelectionEditor.magnifierLocation === SelectionEditor.Top
                        || SelectionEditor.magnifierLocation === SelectionEditor.TopRight) {
                        y = SelectionEditor.selection.top
                    } else if (SelectionEditor.magnifierLocation === SelectionEditor.BottomLeft
                        || SelectionEditor.magnifierLocation === SelectionEditor.Bottom
                        || SelectionEditor.magnifierLocation === SelectionEditor.BottomRight) {
                        y = SelectionEditor.selection.bottom
                    } else if (SelectionEditor.magnifierLocation === SelectionEditor.Left
                        || SelectionEditor.magnifierLocation === SelectionEditor.Right) {
                        if (SelectionEditor.dragLocation !== SelectionEditor.None) {
                            y = SelectionEditor.mousePosition.y
                        } else {
                            y = SelectionEditor.selection.verticalCenter
                        }
                    }
                    return Qt.point(x, y)
                }
            }
            readonly property rect rect: {
                let margin = Kirigami.Units.gridUnit
                let x = targetPoint.x + margin
                let y = targetPoint.y + margin
                if (SelectionEditor.magnifierLocation !== SelectionEditor.FollowMouse) {
                    if (SelectionEditor.magnifierLocation === SelectionEditor.TopLeft
                        || SelectionEditor.magnifierLocation === SelectionEditor.Left
                        || SelectionEditor.magnifierLocation === SelectionEditor.BottomLeft) {
                        x = targetPoint.x - width - margin
                    } else if (SelectionEditor.magnifierLocation === SelectionEditor.TopRight
                        || SelectionEditor.magnifierLocation === SelectionEditor.Right
                        || SelectionEditor.magnifierLocation === SelectionEditor.BottomRight) {
                        x = targetPoint.x + margin
                    } else if (SelectionEditor.magnifierLocation === SelectionEditor.Top
                        || SelectionEditor.magnifierLocation === SelectionEditor.Bottom) {
                        x = targetPoint.x - width / 2
                    }

                    if (SelectionEditor.magnifierLocation === SelectionEditor.TopLeft
                        || SelectionEditor.magnifierLocation === SelectionEditor.Top
                        || SelectionEditor.magnifierLocation === SelectionEditor.TopRight) {
                        y = targetPoint.y - width - margin
                    } else if (SelectionEditor.magnifierLocation === SelectionEditor.BottomLeft
                        || SelectionEditor.magnifierLocation === SelectionEditor.Bottom
                        || SelectionEditor.magnifierLocation === SelectionEditor.BottomRight) {
                        y = targetPoint.y + margin
                    } else if (SelectionEditor.magnifierLocation === SelectionEditor.Left
                        || SelectionEditor.magnifierLocation === SelectionEditor.Right) {
                        y = targetPoint.y - height / 2
                    }
                }
                // Kept on this screen: the screen that shows the lens is the one the pointer is on.
                return Geometry.rectBounded(dprRound(x), dprRound(y), width, height, root.viewportRect)
            }
            x: rect.x
            y: rect.y
            z: 100
            visible: active
                && SelectionEditor.showMagnifier
                && SelectionEditor.magnifierLocation !== SelectionEditor.None
                && Geometry.rectIntersects(rect, root.viewportRect)
            active: root.showsPointerFeedback
                && !SpectacleCore.videoMode
                && Settings.showMagnifier !== Settings.ShowMagnifierNever
                && SelectionEditor.showMagnifier
                && annotationsLoader.item !== null
                && (root.document?.tool.isNoTool ?? false)
            sourceComponent: Magnifier {
                viewport: annotationsLoader.item
                targetPoint: magnifierLoader.targetPoint
            }
        }

        AnimatedLoader {
            id: sizeLabelLoader
            z: 100
            state: SelectionEditor.dragLocation && Geometry.rectIntersects(root.viewportRect, SelectionEditor.selection.rect)
                && Geometry.rectContains(root.viewportRect, x, y, width, height)
                ? "active" : "inactive"
            active: root.showsPointerFeedback && (SelectionEditor.dragLocation || visible)
            height: {
                let h = dprRound(implicitHeight)
                return h + h % 2
            }
            width: dprCeil(implicitWidth)
            // The label follows the pointer only during a drag and keeps its place while it
            // fades out, so plain hover never re-evaluates it.
            Binding on x {
                when: SelectionEditor.dragLocation !== SelectionEditor.None
                restoreMode: Binding.RestoreNone
                value: {
                    if (SelectionEditor.dragLocation === SelectionEditor.None) {
                        return 0 // unused while the Binding is off
                    }
                    let x = SelectionEditor.mousePosition.x + Kirigami.Units.gridUnit
                    if (x + sizeLabelLoader.width > root.viewportRect.right) {
                        x -= Kirigami.Units.gridUnit * 2 + sizeLabelLoader.width
                    }
                    return dprRound(x)
                }
            }
            Binding on y {
                when: SelectionEditor.dragLocation !== SelectionEditor.None
                restoreMode: Binding.RestoreNone
                value: {
                    if (SelectionEditor.dragLocation === SelectionEditor.None) {
                        return 0 // unused while the Binding is off
                    }
                    let y = SelectionEditor.mousePosition.y - sizeLabelLoader.height / 2
                    if (y < root.viewportRect.top) {
                        y += sizeLabelLoader.height / 2
                    } else if (y + sizeLabelLoader.height > root.viewportRect.bottom) {
                        y -= sizeLabelLoader.height / 2
                    }
                    return dprRound(y)
                }
            }
            sourceComponent: SizeLabel {
                size: root.rawSelectionSize
                padding: Kirigami.Units.smallSpacing
                leftPadding: QmlUtils.fontMetrics.descent + padding
                rightPadding: leftPadding
                background: FloatingBackground {
                    color: Qt.alpha(palette.window, 0.9)
                }
            }
        }

        Connections {
            target: SelectionEditor.selection
            function onRectChanged() {
                if (!SelectionEditor.selection.empty) {
                    if (mainToolBar.rememberPosition) {
                        mainToolBar.z = 0
                        mainToolBar.rememberPosition = false
                    }
                    if (ftbLoader.item?.rememberPosition) {
                        ftbLoader.z = 0
                        ftbLoader.item.rememberPosition = false
                    }
                    if (atbLoader.item?.rememberPosition) {
                        atbLoader.z = 0
                        atbLoader.item.rememberPosition = false
                    }
                }
            }
        }

        // Main ToolBar
        FloatingToolBar {
            id: mainToolBar
            readonly property rect rect: Qt.rect(x, y, width, height)
            property bool rememberPosition: false
            property alias dragging: mtbDragHandler.active
            Binding on x {
                value: Math.max(root.viewportRect.x + mainToolBar.leftPadding, // min value
                        Math.min(dprRound(root.viewportRect.x + (root.width - mainToolBar.width) / 2),
                                root.viewportRect.x + root.width - mainToolBar.width - mainToolBar.rightPadding)) // max value
                when: screensRectItem.allowToolbars && !mainToolBar.rememberPosition
                restoreMode: Binding.RestoreNone
            }
            Binding on y {
                value: dprRound(root.viewportRect.y + root.height - mainToolBar.height - mainToolBar.bottomPadding)
                when: screensRectItem.allowToolbars && !mainToolBar.rememberPosition
                restoreMode: Binding.RestoreNone
            }
            visible: root.interactive && opacity > 0 && !SpectacleCore.videoPlatform.isRecording
            opacity: screensRectItem.allowToolbars
                && (mainToolBar.rememberPosition
                    || root.layoutUsesCanvas
                    || (!Geometry.rectIntersects(mainToolBar.rect, ftbLoader.rect)
                        && !Geometry.rectIntersects(mainToolBar.rect, SelectionEditor.handlesRect)))
            Behavior on opacity {
                NumberAnimation {
                    duration: Kirigami.Units.longDuration
                    easing.type: Easing.OutCubic
                }
            }
            focusPolicy: Qt.NoFocus
            contentItem: ButtonGrid {
                spacing: parent.spacing
                Loader {
                    id: mtbImageVideoContentLoader
                    visible: root.layoutUsesCanvas
                    active: visible
                    sourceComponent: SpectacleCore.videoMode ? videoToolBarComponent : imageMainToolBarComponent
                }
                QQC.ToolSeparator {
                    visible: mtbImageVideoContentLoader.visible
                    height: QmlUtils.iconTextButtonHeight
                }
                ScreenshotModeMenuButton {
                    focusPolicy: Qt.NoFocus
                }
                RecordingModeMenuButton {
                    focusPolicy: Qt.NoFocus
                }
                OptionsMenuButton {
                    focusPolicy: Qt.NoFocus
                }
            }

            HoverHandler {
                target: mainToolBar
                margin: mainToolBar.padding
                cursorShape: enabled ?
                    (mtbDragHandler.active ? Qt.ClosedHandCursor : Qt.OpenHandCursor)
                    : undefined
            }
            DragHandler { // parent is contentItem and parent is a read-only property
                id: mtbDragHandler
                target: mainToolBar
                acceptedButtons: Qt.LeftButton
                margin: mainToolBar.padding
                xAxis.minimum: root.viewportRect.x
                xAxis.maximum: root.viewportRect.x + root.width - mainToolBar.width
                yAxis.minimum: root.viewportRect.y
                yAxis.maximum: root.viewportRect.y + root.height - mainToolBar.height
                onActiveChanged: if (active) {
                    mainToolBar.z = 2
                    atbLoader.z = atbLoader.z > ftbLoader.z ? 1 : 0
                    ftbLoader.z = atbLoader.z < ftbLoader.z ? 1 : 0
                    if (!mainToolBar.rememberPosition) {
                        mainToolBar.rememberPosition = true
                    }
                }
            }
        }

        Component {
            id: imageMainToolBarComponent
            ButtonGrid {
                spacing: parent.parent.spacing
                ToolBarSizeLabel {}
                ToolButton {
                    display: TtToolButton.TextBesideIcon
                    visible: action.enabled
                    action: AcceptAction {}
                }
                ToolButton {
                    display: TtToolButton.TextBesideIcon
                    visible: action.enabled
                    action: CancelAction {}
                }
                ToolButton {
                    display: TtToolButton.IconOnly
                    visible: action.enabled
                    action: SaveAction {}
                }
                ToolButton {
                    display: TtToolButton.IconOnly
                    visible: action.enabled
                    action: SaveAsAction {}
                }
                ToolButton {
                    display: TtToolButton.IconOnly
                    visible: action.enabled
                    action: CopyImageAction {}
                }
                 
                ToolButton {
                    display: TtToolButton.IconOnly
                    visible: !SpectacleCore.videoMode && SpectacleCore.ocrAvailable
                    action: OcrAction {}
                }
                 
                ExportMenuButton {
                    focusPolicy: Qt.NoFocus
                }
            }
        }
        Component {
            id: imageFinalizerToolBarComponent
            ButtonGrid {
                spacing: parent.parent.spacing
                ToolBarSizeLabel {}
                ToolButton {
                    visible: action.enabled
                    action: AcceptAction {}
                }
                ToolButton {
                    visible: action.enabled
                    action: CancelAction {}
                }
                ToolButton {
                    visible: action.enabled
                    action: SaveAction {}
                }
                ToolButton {
                    visible: action.enabled
                    action: SaveAsAction {}
                }
                ToolButton {
                    visible: action.enabled
                    action: CopyImageAction {}
                }
                 
                ToolButton {
                    visible: !SpectacleCore.videoMode && SpectacleCore.ocrAvailable
                    action: OcrAction {}
                }
                 
                ExportMenuButton {
                    focusPolicy: Qt.NoFocus
                }
            }
        }
        Component {
            id: videoToolBarComponent
            ButtonGrid {
                spacing: parent.parent.spacing
                ToolBarSizeLabel {}
                ToolButton {
                    display: TtToolButton.TextBesideIcon
                    visible: action.enabled
                    action: RecordAction {}
                }
                ToolButton {
                    display: TtToolButton.TextBesideIcon
                    visible: action.enabled
                    action: CancelAction {}
                }
            }
        }

        Loader {
            id: atbLoader
            readonly property rect rect: Qt.rect(x, y, width, height)
            visible: root.interactive && annotationsLoader.visible
            active: visible
            z: 2
            sourceComponent: FloatingToolBar {
                id: annotationsToolBar
                property bool rememberPosition: false
                // How far the options bar reaches below this toolbar.
                readonly property real extentBelow: otbLoader.visible && otbLoader.y > 0
                    ? Math.max(0, otbLoader.y + otbLoader.height - height) : 0

                readonly property rect bounds: root.layoutUsesCanvas
                    ? screensRectItem.getDominantScreenRect()
                    : screensRectItem.getScreenForEdge(SelectionEditor.selection.top)

                readonly property int valignment: {
                    const spaceAbove = SelectionEditor.handlesRect.top - bounds.top
                    const neededSpace = height + annotationsToolBar.bottomPadding

                    if (spaceAbove >= neededSpace || root.layoutUsesCanvas) {
                        return Qt.AlignTop
                    } else {
                        return Qt.AlignBottom
                    }
                }
                property alias dragging: dragHandler.active
                visible: opacity > 0
                opacity: screensRectItem.allowToolbars && Geometry.rectIntersects(atbLoader.rect, root.viewportRect)
                Behavior on opacity {
                    NumberAnimation {
                        duration: Kirigami.Units.longDuration
                        easing.type: Easing.OutCubic
                    }
                }
                // Can't use layer.enabled to improve opacity animation because
                // that makes the options toolbar invisible
                focusPolicy: Qt.NoFocus
                contentItem: AnnotationsToolBarContents {
                    id: annotationsContents
                    spacing: parent.spacing
                    displayMode: QQC.AbstractButton.IconOnly
                    focusPolicy: Qt.NoFocus
                    isFullscreenCapture: true
                }

                topLeftRadius: otbLoader.visible
                    && otbLoader.x === 0
                    && (annotationsToolBar.valignment & Qt.AlignTop)
                    && !SelectionEditor.selection.empty ? 0 : radius
                topRightRadius: otbLoader.visible
                    && otbLoader.x === width - otbLoader.width
                    && (annotationsToolBar.valignment & Qt.AlignTop)
                    && !SelectionEditor.selection.empty? 0 : radius
                bottomLeftRadius: otbLoader.visible
                    && otbLoader.x === 0
                    && ((annotationsToolBar.valignment & Qt.AlignBottom)
                    || SelectionEditor.selection.empty) ? 0 : radius
                bottomRightRadius: otbLoader.visible
                    && otbLoader.x === width - otbLoader.width
                    && ((annotationsToolBar.valignment & Qt.AlignBottom)
                    || SelectionEditor.selection.empty) ? 0 : radius

                Binding {
                    property: "x"
                    target: atbLoader
                    value: {
                        const v = SelectionEditor.selection.empty ? (root.width - annotationsToolBar.width) / 2 + root.viewportRect.x
                                                    : SelectionEditor.selection.horizontalCenter - annotationsToolBar.width / 2
                        return screensRectItem.constrainToRect(
                            dprRound(v), 
                            annotationsToolBar.width, 
                            annotationsToolBar.bounds, 
                            annotationsToolBar.leftPadding
                        );
                    }
                    when: screensRectItem.allowToolbars && !annotationsToolBar.rememberPosition
                    restoreMode: Binding.RestoreNone
                }
                Binding {
                    property: "y"
                    target: atbLoader
                    value: {
                        let v = 0

                        if (SelectionEditor.selection.empty) {
                            v = root.viewportRect.y + annotationsToolBar.topPadding
                        } else if (annotationsToolBar.valignment & Qt.AlignTop) {
                            v = SelectionEditor.handlesRect.top - annotationsToolBar.height - annotationsToolBar.bottomPadding
                        } else if (annotationsToolBar.valignment & Qt.AlignBottom) {
                            v = Math.max(SelectionEditor.selection.top, SelectionEditor.handlesRect.top + Kirigami.Units.gridUnit)
                                + annotationsToolBar.topPadding
                        } else {
                            v = (root.height - annotationsToolBar.height) / 2 - parent.y
                        }
                        const minY = annotationsToolBar.bounds.top + annotationsToolBar.topPadding;
                        const maxY = annotationsToolBar.bounds.bottom - annotationsToolBar.height - annotationsToolBar.bottomPadding;
                        
                        return Math.max(minY, Math.min(dprRound(v), maxY));
                    }
                    when: screensRectItem.allowToolbars && !annotationsToolBar.rememberPosition
                    restoreMode: Binding.RestoreNone
                }

                // Exists purely for cosmetic reasons to make the border of
                // optionsToolBar that meets annotationsToolBar look better
                Rectangle {
                    id: borderBg
                    z: -1
                    visible: otbLoader.visible
                    opacity: otbLoader.opacity
                    parent: annotationsToolBar
                    x: otbLoader.x + annotationsToolBar.background.border.width
                    y: (annotationsToolBar.valignment & Qt.AlignTop)
                        && !SelectionEditor.selection.empty
                        ? otbLoader.y + otbLoader.height : otbLoader.y
                    width: otbLoader.width - annotationsToolBar.background.border.width * 2
                    height: dprRound(1)
                    color: annotationsToolBar.background.color
                }

                HoverHandler {
                    enabled: dragHandler.enabled
                    target: annotationsToolBar
                    margin: annotationsToolBar.padding
                    cursorShape: enabled ?
                        (dragHandler.active ? Qt.ClosedHandCursor : Qt.OpenHandCursor)
                        : undefined
                }
                DragHandler { // parented to contentItem
                    id: dragHandler
                    target: atbLoader
                    acceptedButtons: Qt.LeftButton
                    margin: annotationsToolBar.padding
                    xAxis.minimum: root.viewportRect.x
                    xAxis.maximum: root.viewportRect.x + root.width - annotationsToolBar.width
                    yAxis.minimum: root.viewportRect.y
                    yAxis.maximum: root.viewportRect.y + root.height - annotationsToolBar.height
                    onActiveChanged: if (active) {
                        mainToolBar.z = mainToolBar.z > ftbLoader.z ? 1 : 0
                        atbLoader.z = 2
                        ftbLoader.z = mainToolBar.z < ftbLoader.z ? 1 : 0
                        if (!annotationsToolBar.rememberPosition) {
                            annotationsToolBar.rememberPosition = true
                        }
                    }
                }

                // HACK: Ugly fix for BUG: 515304 as Qt attempts to optimise —
                // if there are no children outside the bounds of the item, then
                // it won't handle any input outside its bounds, but this is
                // determined once only and does not update if say, a loader
                // child loaded, such as our otbLoader.
                // Might be be dropped if QTBUG-145591 is accepted & resolved.
                MouseArea {
                    parent: annotationsToolBar
                    // Be outside the parents bounds
                    x: -10
                    y: -10
                    width: 1
                    height: 1
                    // Meet the condition for handling pointer events
                    acceptedButtons: Qt.ExtraButton24
                }

                AnimatedLoader {
                    id: otbLoader
                    parent: annotationsToolBar
                    x: {
                        let targetX = annotationsContents.x
                        const checkedButton = annotationsContents.checkedButton
                        if (checkedButton) {
                            targetX += checkedButton.x + (checkedButton.width - width) / 2
                        }
                        return Math.max(0, // min value
                                Math.min(contextWindow.dprRound(targetX),
                                        parent.width - width)) // max value
                    }
                    y: (annotationsToolBar.valignment & Qt.AlignTop)
                        && !SelectionEditor.selection.empty
                        ? -otbLoader.height + borderBg.height
                        : otbLoader.height - borderBg.height
                    state: if (root.document?.tool.options !== AnnotationTool.NoOptions
                                || (root.document?.tool.type === AnnotationTool.SelectTool
                                    && root.document?.selectedItem.options !== AnnotationTool.NoOptions)
                    ) {
                        return "active"
                    } else {
                        return "inactive"
                    }
                    sourceComponent: FloatingToolBar {
                        focusPolicy: Qt.NoFocus
                        contentItem: AnnotationOptionsToolBarContents {
                            spacing: parent.spacing
                            displayMode: QQC.AbstractButton.IconOnly
                            focusPolicy: Qt.NoFocus
                        }
                        topLeftRadius: ((annotationsToolBar.valignment & Qt.AlignBottom) || SelectionEditor.selection.empty) && otbLoader.x >= 0 ? 0 : radius
                        topRightRadius: ((annotationsToolBar.valignment & Qt.AlignBottom) || SelectionEditor.selection.empty) && otbLoader.x + width <= annotationsToolBar.width ? 0 : radius
                        bottomLeftRadius: (annotationsToolBar.valignment & Qt.AlignTop) && !SelectionEditor.selection.empty && otbLoader.x >= 0 ? 0 : radius
                        bottomRightRadius: (annotationsToolBar.valignment & Qt.AlignTop) && !SelectionEditor.selection.empty && otbLoader.x + width <= annotationsToolBar.width ? 0 : radius
                    }
                }
            }
        }

        // Finalizer ToolBar
        Loader {
            id: ftbLoader
            readonly property rect rect: Qt.rect(x, y, width, height)
            // With All Screens the main toolbar already carries these actions; showing both stacks them.
            visible: root.interactive && !SpectacleCore.videoPlatform.isRecording && !SelectionEditor.selection.empty
                && !root.wholeCanvasScope
            active: visible
            sourceComponent: FloatingToolBar {
                id: toolBar
                property bool rememberPosition: false
                property alias dragging: dragHandler.active

                readonly property rect bounds: SelectionEditor.selection.empty 
                    ? screensRectItem.getDominantScreenRect()
                    : screensRectItem.getScreenForEdge(SelectionEditor.selection.bottom)

                readonly property int valignment: {
                    const spaceBelow = bounds.bottom - SelectionEditor.handlesRect.bottom
                    const neededSpace = height + toolBar.topPadding
                    
                    if (SelectionEditor.selection.empty || spaceBelow >= neededSpace) {
                        return Qt.AlignBottom
                    } else {
                        return Qt.AlignTop
                    }
                }
                Binding {
                    property: "x"
                    target: ftbLoader
                    value: {
                        const v = SelectionEditor.selection.empty ? (root.width - toolBar.width) / 2 + root.viewportRect.x
                                                    : SelectionEditor.selection.horizontalCenter - toolBar.width / 2
                        return screensRectItem.constrainToRect(
                            dprRound(v), 
                            toolBar.width, 
                            toolBar.bounds, 
                            toolBar.leftPadding
                        );
                    }
                    when: screensRectItem.allowToolbars && !toolBar.rememberPosition
                    restoreMode: Binding.RestoreNone
                }
                Binding {
                    property: "y"
                    target: ftbLoader
                    value: {
                        let v = 0
                         
                        if (SelectionEditor.selection.empty) {
                            v = root.viewportRect.y + root.height - toolBar.height - toolBar.bottomPadding
                        } else if (toolBar.valignment & Qt.AlignBottom) {
                            v = SelectionEditor.handlesRect.bottom + toolBar.topPadding
                        } else if (toolBar.valignment & Qt.AlignTop) {
                            v = Math.min(SelectionEditor.selection.bottom, SelectionEditor.handlesRect.bottom - Kirigami.Units.gridUnit)
                                - toolBar.height - toolBar.bottomPadding
                        } else {
                            v = (toolBar.height / 2) - toolBar.parent.y
                        }

                        const minY = toolBar.bounds.top + toolBar.topPadding;
                        const maxY = toolBar.bounds.bottom - toolBar.height - toolBar.bottomPadding;
                        return Math.max(minY, Math.min(dprRound(v), maxY));
                    }
                    when: screensRectItem.allowToolbars && !toolBar.rememberPosition
                    restoreMode: Binding.RestoreNone
                }
                visible: opacity > 0
                opacity: screensRectItem.allowToolbars && Geometry.rectIntersects(ftbLoader.rect, root.viewportRect)
                Behavior on opacity {
                    NumberAnimation {
                        duration: Kirigami.Units.longDuration
                        easing.type: Easing.OutCubic
                    }
                }
                focusPolicy: Qt.NoFocus
                contentItem: Loader {
                    sourceComponent: SpectacleCore.videoMode ? videoToolBarComponent : imageFinalizerToolBarComponent
                }

                HoverHandler {
                    enabled: dragHandler.enabled
                    target: toolBar
                    margin: toolBar.padding
                    cursorShape: enabled ?
                        (dragHandler.active ? Qt.ClosedHandCursor : Qt.OpenHandCursor)
                        : undefined
                }
                DragHandler { // parent is contentItem and parent is a read-only property
                    id: dragHandler
                    target: ftbLoader
                    acceptedButtons: Qt.LeftButton
                    margin: toolBar.padding
                    xAxis.minimum: root.viewportRect.x
                    xAxis.maximum: root.viewportRect.x + root.width - toolBar.width
                    yAxis.minimum: root.viewportRect.y
                    yAxis.maximum: root.viewportRect.y + root.height - toolBar.height
                    onActiveChanged: if (active) {
                        mainToolBar.z = mainToolBar.z > atbLoader.z ? 1 : 0
                        atbLoader.z = mainToolBar.z < atbLoader.z ? 1 : 0
                        ftbLoader.z = 2
                        if (!toolBar.rememberPosition) {
                            toolBar.rememberPosition = true
                        }
                    }
                }
            }
        }
    }

    // FIXME: This shortcut only exists here because spectacle interprets "Ctrl+Shift+,"
    // as "Ctrl+Shift+<" for some reason unless we use a QML Shortcut.
    Shortcut {
        sequences: [StandardKey.Preferences]
        enabled: !root.rasterizePrompt && !contextWindow.keyboardElsewhere
        onActivated: contextWindow.showPreferencesDialog()
    }

    // The editor consumes Escape to deselect, so it would otherwise take two presses to leave.
    // Text editing, transforms, popups and dialogs keep their own Escape.
    Shortcut {
        sequences: [StandardKey.Cancel]
        enabled: root.interactive && root.focusInOverlay && !root.editingText && !root.rasterizePrompt
            && !contextWindow.keyboardElsewhere && !(root.document?.transformActive ?? false)
        onActivated: contextWindow.cancel()
    }

    // Loaded only where the editor is, so handing the editor to another screen closes it.
    Loader {
        id: colourWheel
        anchors.fill: parent
        active: root.interactive
        sourceComponent: ColourWheelPopup {
            colourCapableTool: root.colourCapableTool
            onColourPicked: (colour) => {
                const tool = root.document?.tool
                if (!tool) {
                    return
                }
                if (tool.options & AnnotationTool.StrokeOption)
                    tool.strokeColor = colour
                if (tool.options & AnnotationTool.FillOption)
                    tool.fillColor = colour
                if (tool.options & AnnotationTool.FontOption)
                    tool.fontColor = colour
            }
        }
    }

    QQC.Label {
        id: paintMessage
        anchors.horizontalCenter: parent.horizontalCenter
        y: scopeLabel.y + scopeLabel.height + Kirigami.Units.smallSpacing
        z: 3
        visible: false
        leftPadding: Kirigami.Units.mediumSpacing
        rightPadding: leftPadding
        topPadding: Kirigami.Units.smallSpacing
        bottomPadding: topPadding
        background: FloatingBackground {
            color: Qt.alpha(palette.window, 0.9)
        }
        function show(reason) {
            switch (reason) {
            case AnnotationDocument.LayerHidden:
                text = i18nc("@info", "This layer is hidden. Show it to paint on it.")
                break
            case AnnotationDocument.LayerContentLocked:
                text = i18nc("@info", "This layer's content is locked. Unlock it to paint on it.")
                break
            case AnnotationDocument.NoRasterLayer:
                text = i18nc("@info", "There is no paint layer to erase.")
                break
            default:
                text = i18nc("@info", "This layer cannot be painted on.")
                break
            }
            visible = true
            paintMessageTimer.restart()
        }
        Timer {
            id: paintMessageTimer
            interval: 4000
            onTriggered: paintMessage.visible = false
        }
    }

    // Only the interactive overlay answers the document, so each refusal is reported once.
    Connections {
        target: root.interactive ? root.document : null
        function onRasterizeRequired(layerId) {
            if (!root.rasterizePrompt) {
                root.rasterizePrompt = rasterizePromptComponent.createObject(root, {
                    document: root.document,
                    layerId: layerId,
                })
            }
        }
        function onPaintRejected(layerId, reason) {
            paintMessage.show(reason)
        }
        function onSelectionChanged() {
            paintMessage.visible = false
        }
    }

    Component {
        id: rasterizePromptComponent
        QQC.Dialog {
            id: prompt
            property AnnotationDocument document
            property var layerId
            parent: QQC.Overlay.overlay
            anchors.centerIn: parent
            width: Kirigami.Units.gridUnit * 18
            modal: true
            focus: true
            closePolicy: QQC.Popup.CloseOnEscape
            title: i18nc("@title:window", "Rasterize Layer")
            standardButtons: QQC.Dialog.Yes | QQC.Dialog.No
            // Enter answers Yes, Escape answers No.
            contentItem: QQC.Label {
                focus: true
                wrapMode: Text.Wrap
                text: i18nc("@info", "This is not a raster layer. Rasterize it?")
                Keys.onReturnPressed: prompt.accept()
                Keys.onEnterPressed: prompt.accept()
            }
            // The answer applies to the layer that refused the stroke, even if the
            // selection changes behind the dialog.
            onAccepted: if (document && document === root.document) document.rasterizeLayer(layerId)
            onClosed: {
                contextWindow.holdInteraction(false)
                root.rasterizePrompt = null
                destroy()
            }
            Component.onCompleted: {
                contextWindow.holdInteraction(true)
                open()
            }
        }
    }

    // CaptureWindow focuses the overlay under the pointer; the others only stay on top.
    Connections {
        target: contextWindow
        function onVisibilityChanged(visibility) {
            if (visibility !== Window.Hidden && visibility !== Window.Minimized) {
                contextWindow.raise()
            }
        }
    }
}
