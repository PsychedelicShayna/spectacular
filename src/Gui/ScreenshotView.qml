/*
 * SPDX-FileCopyrightText: 2022 Noah Davis <noahadvs@gmail.com>
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

import QtQuick
import QtQuick.Controls as QQC
import io.github.psychedelicshayna.spectacular
import org.kde.kirigami as Kirigami
import org.kollage

// The editor's canvas view. It is only loaded in edit mode; the viewer shows a read-only
// preview instead.
//
// The content item is exactly the canvas at the current zoom, so a content coordinate times
// 1/zoom is a canvas coordinate. The margins let the canvas be panned until only a tenth of
// it is left in view, whatever its size. Panning is middle-drag and the wheel; there is no
// pan tool. Can't use ScrollView because it prevents mice from dragging the view.
EmptyPage {
    id: root

    // The tab's own document. While a capture waits in the overlay, SpectacleCore's current
    // annotation document is the capture's; this view must never show or edit it.
    readonly property AnnotationDocument document: SpectacleCore.currentSession ? SpectacleCore.currentSession.document : null
    readonly property rect canvasRect: document ? document.canvasRect : Qt.rect(0, 0, 0, 0)
    readonly property bool viewportReady: flickable.width > 0 && flickable.height > 0 && canvasRect.width > 0 && canvasRect.height > 0
    // Small images are shown at their own size rather than enlarged; huge ones no smaller
    // than the zoom floor, so the first zoom-out never enlarges them.
    readonly property real fitZoom: viewportReady ? Math.max(minZoom, Math.min(1, flickable.width / canvasRect.width, flickable.height / canvasRect.height)) : 1
    readonly property real minZoom: 0.01
    readonly property real maxZoom: 8
    readonly property real currentZoom: annotationEditor.scale

    // The session whose zoom and position this view currently shows. It changes only when a
    // restore completes, so a tab switch can never write one tab's position into another.
    property DocumentSession viewSession: null
    property bool restoringViewState: false
    property bool viewStateRestorePending: false
    // The canvas origin last shown, so growth to the left or top can be compensated.
    property point shownCanvasOrigin: Qt.point(0, 0)

    // `document` is the document the insertion was made in: SpectacleCore.insertImage takes it.
    signal imageInsertRequested(url url, point center, AnnotationDocument document)

    // The viewport size the current position was made for. While the actual size differs, a
    // resize is settling and the offsets are not yet meaningful.
    property size shownViewportSize: Qt.size(0, 0)
    property bool resizePending: false

    function clampContentX(x) {
        return Math.max(-flickable.leftMargin, Math.min(x, flickable.contentWidth - flickable.width + flickable.rightMargin));
    }

    function clampContentY(y) {
        return Math.max(-flickable.topMargin, Math.min(y, flickable.contentHeight - flickable.height + flickable.bottomMargin));
    }

    // The session remembers the canvas point at the viewport centre, in canvas pixels, so a tab
    // shown again in a differently sized window comes back centred on the same spot.
    function viewCentre() {
        return Qt.point((flickable.contentX + flickable.width / 2) / annotationEditor.scale,
                        (flickable.contentY + flickable.height / 2) / annotationEditor.scale);
    }

    // `centre` may be a live reference to the session's property, which the first write below
    // can replace through writeViewState; read both coordinates before moving anything.
    function showCentre(centre) {
        const x = clampContentX(centre.x * annotationEditor.scale - flickable.width / 2);
        const y = clampContentY(centre.y * annotationEditor.scale - flickable.height / 2);
        flickable.contentX = x;
        flickable.contentY = y;
    }

    // The zoom is remembered once the user has chosen a view, by zooming or by panning; until
    // then the view keeps following fitZoom and session.zoom stays at 0. `moved` marks an offset
    // change nobody but the user makes: restores, resizes and refits suppress these writes.
    function writeViewState(moved) {
        if (restoringViewState || resizePending || !viewSession || viewSession.document !== annotationEditor.document)
            return;
        if (flickable.width !== shownViewportSize.width || flickable.height !== shownViewportSize.height)
            return;
        if (viewSession.zoom > 0 || moved === true)
            viewSession.zoom = annotationEditor.scale;
        viewSession.viewportPosition = viewCentre();
    }

    function restoreViewState() {
        const session = SpectacleCore.currentSession;
        if (!session || session.document !== annotationEditor.document) {
            restoreTimer.stop();
            restoringViewState = false;
            viewSession = null;
            viewStateRestorePending = false;
            return;
        }
        // Defer until geometry exists rather than baking in a zero scale.
        if (!viewportReady) {
            viewStateRestorePending = true;
            return;
        }
        viewStateRestorePending = false;
        // A restore positions the view from scratch; a resize still pending for the previous
        // position would otherwise move it again afterwards.
        resizeTimer.stop();
        resizePending = false;
        restoringViewState = true;
        viewSession = null;
        const remembered = session.zoom > 0;
        annotationEditor.scale = remembered ? Math.max(minZoom, Math.min(session.zoom, maxZoom)) : fitZoom;
        // The margins follow the new content size only after this frame's bindings settle, and
        // the Flickable snaps an offset outside its old bounds; position once they have.
        restoreTimer.session = session;
        restoreTimer.remembered = remembered;
        restoreTimer.restart();
    }

    function finishRestore(session, remembered) {
        if (!session || SpectacleCore.currentSession !== session || session.document !== annotationEditor.document) {
            restoringViewState = false;
            return;
        }
        if (remembered) {
            showCentre(session.viewportPosition);
        } else {
            flickable.contentX = -(flickable.width - flickable.contentWidth) / 2;
            flickable.contentY = -(flickable.height - flickable.contentHeight) / 2;
        }
        shownCanvasOrigin = Qt.point(canvasRect.x, canvasRect.y);
        shownViewportSize = Qt.size(flickable.width, flickable.height);
        viewSession = session;
        restoringViewState = false;
        writeViewState();
    }

    // A resized viewport keeps the canvas point at its centre in place. The Flickable adjusts
    // its offsets while the size settles, so the remembered centre is applied once it has.
    function keepCentreOnResize() {
        if (!viewSession || restoringViewState || resizePending)
            return;
        resizePending = true;
        resizeTimer.restart();
    }

    function finishResize() {
        if (!viewSession || viewSession.document !== annotationEditor.document) {
            resizePending = false;
            return;
        }
        shownViewportSize = Qt.size(flickable.width, flickable.height);
        // Still pending while both offsets move, so neither write saves a half-moved view.
        showCentre(viewSession.viewportPosition);
        resizePending = false;
        writeViewState();
    }

    // Until the user picks a zoom, the scale follows fitZoom: through the edit-mode reveal, window
    // resizes and canvas growth. The remembered centre is shown again once the size settles.
    onFitZoomChanged: {
        if (!viewportReady)
            return;
        if (restoringViewState) {
            if (restoreTimer.session && restoreTimer.session.zoom <= 0)
                annotationEditor.scale = fitZoom;
            return;
        }
        if (!viewSession || viewSession.zoom > 0 || viewSession.document !== annotationEditor.document)
            return;
        // Pending first, so the offsets the new scale moves are not saved as the centre.
        keepCentreOnResize();
        annotationEditor.scale = fitZoom;
    }

    // The deferred steps above run from timers the view owns rather than Qt.callLater: a
    // timer's handler is not evaluated once the view's QML context is gone (the editor view is
    // destroyed on mode switches and at shutdown), while a queued call would still run.
    Timer {
        id: restoreTimer

        property DocumentSession session: null
        property bool remembered: false

        interval: 0
        onTriggered: root.finishRestore(session, remembered)
    }

    Timer {
        id: resizeTimer

        interval: 0
        onTriggered: root.finishResize()
    }

    // The keyboard and toolbar insertion point: the centre of the part of the canvas in view,
    // or the canvas point nearest the viewport centre when none of it is. Content coordinates
    // are canvas coordinates times the zoom, with the canvas at [0, contentWidth].
    function visibleDocumentCenter() {
        const left = Math.max(flickable.contentX, 0);
        const right = Math.min(flickable.contentX + flickable.width, flickable.contentWidth);
        const top = Math.max(flickable.contentY, 0);
        const bottom = Math.min(flickable.contentY + flickable.height, flickable.contentHeight);
        let x;
        let y;
        if (left < right && top < bottom) {
            x = (left + right) / 2;
            y = (top + bottom) / 2;
        } else {
            x = Math.max(0, Math.min(flickable.contentX + flickable.width / 2, flickable.contentWidth));
            y = Math.max(0, Math.min(flickable.contentY + flickable.height / 2, flickable.contentHeight));
        }
        const scenePoint = flickable.mapToItem(null, x - flickable.contentX, y - flickable.contentY);
        return Utils.sceneToDocumentPoint(scenePoint, annotationEditor);
    }

    function visibleDocumentSize() {
        return Qt.size(flickable.width / annotationEditor.scale, flickable.height / annotationEditor.scale);
    }

    function pasteImage() {
        return SpectacleCore.pasteImage(annotationEditor.document, visibleDocumentCenter());
    }

    function insertImage(url) {
        imageInsertRequested(url, visibleDocumentCenter(), annotationEditor.document);
    }

    function pasteEmbedded() {
        return SpectacleCore.pasteEmbedded(annotationEditor.document, visibleDocumentCenter(), visibleDocumentSize());
    }

    function embedImageFile(url) {
        return SpectacleCore.embedImageFile(annotationEditor.document, url, visibleDocumentCenter(), visibleDocumentSize());
    }

    // Zooms keeping the canvas point under (viewX, viewY), in viewport coordinates, in place.
    // Every caller is a user zoom, which ends following fitZoom for this session.
    function zoomToPercent(zoom, viewX = flickable.width / 2, viewY = flickable.height / 2) {
        const oldZoom = annotationEditor.scale;
        const newZoom = Math.max(minZoom, Math.min(zoom, maxZoom));
        if (newZoom === oldZoom || !viewportReady)
            return;
        const canvasX = (viewX + flickable.contentX) / oldZoom;
        const canvasY = (viewY + flickable.contentY) / oldZoom;
        if (viewSession && viewSession.document === annotationEditor.document)
            viewSession.zoom = newZoom;
        annotationEditor.scale = newZoom;
        flickable.contentX = clampContentX(canvasX * newZoom - viewX);
        flickable.contentY = clampContentY(canvasY * newZoom - viewY);
        writeViewState();
    }

    function zoomIn() {
        zoomToPercent(currentZoom * 1.1);
    }

    function zoomOut() {
        zoomToPercent(currentZoom / 1.1);
    }

    onViewportReadyChanged: {
        if (viewportReady && viewStateRestorePending)
            restoreViewState();
    }
    leftPadding: mirrored && verticalScrollBar.visible ? verticalScrollBar.width : 0
    rightPadding: !mirrored && verticalScrollBar.visible ? verticalScrollBar.width : 0
    bottomPadding: horizontalScrollBar.visible ? horizontalScrollBar.height : 0
    Component.onCompleted: restoreViewState()

    // D24: one tone derived from the canvas border, with a faint checkerboard tiled from
    // image://voidtile so it needs no shader.
    background: Rectangle {
        color: annotationEditor.voidTone

        Image {
            anchors.fill: parent
            fillMode: Image.Tile
            horizontalAlignment: Image.AlignLeft
            verticalAlignment: Image.AlignTop
            cache: true
            smooth: false
            source: "image://voidtile/" + annotationEditor.voidTone.toString().slice(1, 7)
        }
    }

    Connections {
        // The switch reaches this view after the document binding has already changed, so the
        // flickable may have moved meanwhile; writeViewState ignores it until the restore.
        function onCurrentSessionChanged() {
            root.restoreViewState();
        }

        target: SpectacleCore
    }

    Connections {
        // A canvas that grows to the left or top moves every canvas coordinate; shift the view
        // and the remembered centre by the same amount so the existing content stays where it
        // is on screen, also when a refit is still waiting to show that centre.
        function onCanvasRectChanged() {
            const rect = root.document.canvasRect;
            if (root.viewSession && root.viewSession.document === root.document && !root.restoringViewState) {
                const dx = root.shownCanvasOrigin.x - rect.x;
                const dy = root.shownCanvasOrigin.y - rect.y;
                const centre = root.viewSession.viewportPosition;
                root.viewSession.viewportPosition = Qt.point(centre.x + dx, centre.y + dy);
                flickable.contentX += dx * annotationEditor.scale;
                flickable.contentY += dy * annotationEditor.scale;
                root.writeViewState();
            }
            root.shownCanvasOrigin = Qt.point(rect.x, rect.y);
        }

        target: root.document
        ignoreUnknownSignals: true
    }

    Kirigami.Chip {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.top
        anchors.topMargin: Kirigami.Units.largeSpacing
        z: 2
        closable: false
        checkable: false
        visible: annotationEditor.overlapCycleTotal > 1
        text: i18nc("@info overlapping objects under the cursor", "%1 of %2", annotationEditor.overlapCycleCurrent, annotationEditor.overlapCycleTotal)
    }

    AnnotationOptions {
        id: wheelOptions

        document: root.document
    }

    ColourWheelPopup {
        id: colourWheel

        anchors.fill: parent
        colourCapableTool: wheelOptions.wheelEnabled
        onColourPicked: (colour) => wheelOptions.pickWheel(colour)
    }

    contentItem: Flickable {
        id: flickable

        clip: true
        interactive: false
        boundsBehavior: Flickable.StopAtBounds
        contentWidth: root.canvasRect.width * annotationEditor.scale
        contentHeight: root.canvasRect.height * annotationEditor.scale
        leftMargin: Math.max(0, width - contentWidth * 0.1)
        rightMargin: leftMargin
        topMargin: Math.max(0, height - contentHeight * 0.1)
        bottomMargin: topMargin
        onContentXChanged: root.writeViewState(true)
        onContentYChanged: root.writeViewState(true)
        onWidthChanged: root.keepCentreOnResize()
        onHeightChanged: root.keepCentreOnResize()

        Kirigami.WheelHandler {
            target: flickable
            keyNavigationEnabled: true
            scrollFlickableTarget: true
            horizontalStepSize: dprRound(Application.styleHints.wheelScrollLines * 20)
            verticalStepSize: dprRound(Application.styleHints.wheelScrollLines * 20)
            onWheel: (wheel) => {
                if (wheel.modifiers !== Qt.ControlModifier)
                    return;
                // A notch (120) zooms by exactly 10 %; finer wheels and touchpads zoom in
                // proportion to how far they turned.
                let delta = wheel.angleDelta.y !== 0 ? wheel.angleDelta.y : wheel.angleDelta.x;
                if (delta === 0)
                    delta = wheel.pixelDelta.y !== 0 ? wheel.pixelDelta.y : wheel.pixelDelta.x;
                if (delta !== 0)
                    root.zoomToPercent(root.currentZoom * Math.pow(1.1, delta / 120), wheel.x, wheel.y);
                wheel.accepted = true;
            }
        }

        PinchHandler {
            acceptedButtons: Qt.LeftButton
            target: null
            // The handler lives in the content item; zoomToPercent wants viewport coordinates.
            onScaleChanged: (delta) => {
                const point = flickable.mapFromItem(null, centroid.scenePosition);
                root.zoomToPercent(root.currentZoom * delta, point.x, point.y);
            }
        }

        AnnotationEditor {
            id: annotationEditor

            implicitWidth: root.canvasRect.width
            implicitHeight: root.canvasRect.height
            transformOrigin: Item.TopLeft
            document: root.document
            Keys.forwardTo: cropTool
            Keys.priority: Keys.AfterItem
        }

        // Ctrl+Shift+left drag hands the composition to another application. The press is
        // taken before the annotation tools see it, so the gesture never draws or moves.
        MouseArea {
            property point pressPosition
            property bool dragStarted: false

            anchors.fill: parent
            acceptedButtons: Qt.LeftButton
            z: 4
            // Once the press is ours, the Flickable must not turn the drag into a pan.
            preventStealing: true
            onPressed: (mouse) => {
                mouse.accepted = mouse.modifiers === (Qt.ControlModifier | Qt.ShiftModifier);
                pressPosition = Qt.point(mouse.x, mouse.y);
                dragStarted = false;
            }
            onPositionChanged: (mouse) => {
                if (dragStarted || Math.hypot(mouse.x - pressPosition.x, mouse.y - pressPosition.y) < Application.styleHints.startDragDistance)
                    return;
                dragStarted = true;
                contextWindow.startDrag();
            }
        }

        DropArea {
            id: imageDropArea

            anchors.fill: annotationEditor
            transformOrigin: annotationEditor.transformOrigin
            scale: annotationEditor.scale
            // Only one file can be inserted or embedded; anything else falls through to the
            // window, which opens files as tabs. Only a copy is ever made, so a source that
            // offers no copy is refused rather than told its file was moved.
            onEntered: (drag) => {
                if (!drag.hasUrls || drag.urls.length !== 1 || !drag.urls[0].toString().startsWith("file:")
                        || !(drag.supportedActions & Qt.CopyAction)
                        || drag.formats.indexOf("application/x-spectacular-shown-image") >= 0)
                    drag.accepted = false;
                else
                    drag.accept(Qt.CopyAction);
            }
            onDropped: (drop) => {
                if (!drop.hasUrls || drop.urls.length !== 1 || !drop.urls[0].toString().startsWith("file:")
                        || !(drop.supportedActions & Qt.CopyAction))
                    return ;

                const scenePoint = imageDropArea.mapToItem(null, drop.x, drop.y);
                const point = Utils.sceneToDocumentPoint(scenePoint, annotationEditor);
                if (contextWindow.dropHasShift()) {
                    if (SpectacleCore.embedImageFile(annotationEditor.document, drop.urls[0], point, root.visibleDocumentSize()))
                        drop.accept(Qt.CopyAction);
                } else {
                    root.imageInsertRequested(drop.urls[0], point, annotationEditor.document);
                    drop.accept(Qt.CopyAction);
                }
            }
        }

        CropTool {
            id: cropTool

            anchors.fill: annotationEditor
            transformOrigin: annotationEditor.transformOrigin
            scale: annotationEditor.scale
            viewport: annotationEditor
            active: root.document?.tool.type === AnnotationTool.CropTool
        }

        AnimatedLoader {
            parent: flickable
            anchors.centerIn: parent
            state: cropTool.item && !cropTool.item.activeFocus && cropTool.item.opacity === 0 ? "active" : "inactive"

            sourceComponent: Kirigami.Heading {
                id: cropToolHelp

                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
                text: i18nc("@info crop tool explanation", "Click and drag to make a selection.\nDouble click the selection to accept and crop.\nRight click to clear the selection.")
                padding: cropToolHelpMetrics.height - cropToolHelpMetrics.descent
                leftPadding: cropToolHelpMetrics.height
                rightPadding: cropToolHelpMetrics.height

                FontMetrics {
                    id: cropToolHelpMetrics

                    font: cropToolHelp.font
                }

                background: FloatingBackground {
                    color: Qt.rgba(palette.window.r, palette.window.g, palette.window.b, 0.9)
                    radius: cropToolHelpMetrics.height
                }
            }
        }

        // Instant transition. Null doesn't do this.
        rebound: Transition {
        }

        QQC.ScrollBar.vertical: QQC.ScrollBar {
            id: verticalScrollBar

            parent: root
            z: 1
            anchors.right: parent.right
            y: root.topPadding
            height: root.availableHeight
            active: horizontalScrollBar.active
        }

        QQC.ScrollBar.horizontal: QQC.ScrollBar {
            id: horizontalScrollBar

            parent: root
            z: 1
            x: root.leftPadding
            anchors.bottom: parent.bottom
            width: root.availableWidth
            active: verticalScrollBar.active
        }
    }

    // Middle-drag pans everywhere. The area belongs to the viewport, not the content it
    // moves, so its coordinates stay still while it scrolls.
    MouseArea {
        property point lastPosition

        parent: flickable
        anchors.fill: parent
        z: 5
        acceptedButtons: Qt.MiddleButton
        cursorShape: pressed ? Qt.ClosedHandCursor : undefined
        preventStealing: true
        onPressed: (mouse) => {
            lastPosition = Qt.point(mouse.x, mouse.y);
        }
        onPositionChanged: (mouse) => {
            flickable.contentX = root.clampContentX(flickable.contentX - (mouse.x - lastPosition.x));
            flickable.contentY = root.clampContentY(flickable.contentY - (mouse.y - lastPosition.y));
            lastPosition = Qt.point(mouse.x, mouse.y);
        }
    }

    // Plain right-click with a colour tool opens the quick colour wheel at the cursor.
    // Shift+right-drag and the other modified clicks belong to the canvas.
    MouseArea {
        parent: flickable
        anchors.fill: parent
        z: 5
        acceptedButtons: Qt.RightButton
        enabled: wheelOptions.wheelEnabled
        onPressed: (mouse) => {
            if (mouse.modifiers !== Qt.NoModifier) {
                mouse.accepted = false;
                return;
            }
            const point = mapToItem(colourWheel, mouse.x, mouse.y);
            colourWheel.open(point.x, point.y);
        }
    }
}
