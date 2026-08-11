/*
 * SPDX-FileCopyrightText: 2022 Noah Davis <noahadvs@gmail.com>
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

import QtQuick
import QtQuick.Controls as QQC
import io.github.psychedelicshayna.spectacular
import org.kde.kirigami as Kirigami
import org.kollage

// Can't use ScrollView because ScrollView prevents mice from being able to drag the view
EmptyPage {
    id: root

    // The Flickable has no size until the first layout pass, and a document may
    // not have a canvas yet. Restoring view state before both are true would
    // compute a fit zoom of 0 and permanently scale the editor to nothing.
    readonly property bool viewportReady: flickable.width > 0 && flickable.height > 0 && SpectacleCore.annotationDocument !== null && SpectacleCore.annotationDocument.canvasRect.width > 0 && SpectacleCore.annotationDocument.canvasRect.height > 0
    readonly property real fitZoom: viewportReady ? Math.min(flickable.width / SpectacleCore.annotationDocument.canvasRect.width, flickable.height / SpectacleCore.annotationDocument.canvasRect.height) : 1
    readonly property real minZoom: Math.min(fitZoom * 0.1, 0.1)
    readonly property real maxZoom: Math.max(minZoom, 8)
    readonly property real currentZoom: annotationEditor.scale
    property bool restoringViewState: false
    property bool viewStateRestorePending: false

    background: Rectangle {
        color: annotationEditor.voidTone
    }

    function restoreViewState() {
        const session = SpectacleCore.currentSession;
        if (!session) {
            viewStateRestorePending = false;
            return ;
        }
        // Defer until geometry exists rather than baking in a zero scale.
        if (!viewportReady) {
            viewStateRestorePending = true;
            return ;
        }
        viewStateRestorePending = false;
        restoringViewState = true;
        annotationEditor.scale = session.zoom > 0 ? Math.max(root.minZoom, Math.min(session.zoom, root.maxZoom)) : root.fitZoom;
        flickable.contentX = session.viewportPosition.x;
        flickable.contentY = session.viewportPosition.y;
        Qt.callLater(() => {
            return restoringViewState = false;
        });
    }

    function visibleDocumentCenter() {
        const sceneCenter = flickable.mapToItem(null, flickable.width / 2, flickable.height / 2);
        return Utils.sceneToDocumentPoint(sceneCenter, annotationEditor);
    }

    function visibleDocumentSize() {
        return Qt.size(flickable.width / annotationEditor.scale, flickable.height / annotationEditor.scale);
    }

    function pasteImage() {
        return SpectacleCore.pasteImage(visibleDocumentCenter(), visibleDocumentSize());
    }

    function insertImage(url) {
        return SpectacleCore.insertImage(url, visibleDocumentCenter(), visibleDocumentSize());
    }

    function pasteEmbedded() {
        return SpectacleCore.pasteEmbedded(visibleDocumentCenter(), visibleDocumentSize());
    }

    function embedImageFile(url) {
        return SpectacleCore.embedImageFile(url, visibleDocumentCenter(), visibleDocumentSize());
    }

    function zoomToPercent(percent, center = flickable.mapToItem(flickable.contentItem, flickable.width / 2, flickable.height / 2)) {
        const oldW = SpectacleCore.annotationDocument.canvasRect.width * annotationEditor.scale;
        const oldH = SpectacleCore.annotationDocument.canvasRect.height * annotationEditor.scale;
        annotationEditor.scale = Math.max(root.minZoom, Math.min(percent, root.maxZoom));
        if (SpectacleCore.currentSession)
            SpectacleCore.currentSession.zoom = annotationEditor.scale;

        const w = SpectacleCore.annotationDocument.canvasRect.width * annotationEditor.scale;
        const h = SpectacleCore.annotationDocument.canvasRect.height * annotationEditor.scale;
        if (center.x !== 0) {
            const min = flickable.width - Math.max(w, flickable.contentItem.width);
            const target = dprRound(flickable.contentItem.x + center.x + (-center.x * w / oldW));
            flickable.contentX = -Math.max(min, Math.min(target, 0)); // max
        }
        if (center.y !== 0) {
            const min = flickable.height - Math.max(h, flickable.contentItem.height);
            const target = dprRound(flickable.contentItem.y + center.y + (-center.y * h / oldH));
            flickable.contentY = -Math.max(min, Math.min(target, 0)); // max
        }
        flickable.returnToBounds();
    }

    function zoomIn(centerPos = flickable.mapToItem(flickable.contentItem, flickable.width / 2, flickable.height / 2)) {
        let stepSize = 1;
        if (currentZoom < 1)
            stepSize = 0.25;
        else if (currentZoom < 2)
            stepSize = 0.5;
        zoomToPercent(currentZoom - (currentZoom % stepSize) + stepSize, centerPos);
    }

    function zoomOut(centerPos = flickable.mapToItem(flickable.contentItem, flickable.width / 2, flickable.height / 2)) {
        let inverseRemainder = 1 - (currentZoom % 1);
        let stepSize = 1;
        if (currentZoom <= 1)
            stepSize = 0.25;
        else if (currentZoom <= 2)
            stepSize = 0.5;
        zoomToPercent(currentZoom + (inverseRemainder % stepSize) - stepSize, centerPos);
    }

    onViewportReadyChanged: {
        if (viewportReady && viewStateRestorePending) {
            restoreViewState();
        }
    }
    leftPadding: mirrored && verticalScrollBar.visible ? verticalScrollBar.width : 0
    rightPadding: !mirrored && verticalScrollBar.visible ? verticalScrollBar.width : 0
    bottomPadding: horizontalScrollBar.visible ? horizontalScrollBar.height : 0
    Component.onCompleted: Qt.callLater(root.restoreViewState)

    Rectangle {
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.top
        anchors.topMargin: 12
        z: 2
        width: cycleLabel.implicitWidth + 20
        height: cycleLabel.implicitHeight + 10
        radius: height / 2
        color: "#cc202020"
        visible: annotationEditor.overlapCycleTotal > 1

        Text {
            id: cycleLabel

            anchors.centerIn: parent
            color: "white"
            text: qsTr("%1 of %2").arg(annotationEditor.overlapCycleCurrent).arg(annotationEditor.overlapCycleTotal)
        }

    }

    Connections {
        function onCurrentSessionChanged() {
            Qt.callLater(root.restoreViewState);
        }

        target: SpectacleCore
    }

    contentItem: Flickable {
        id: flickable

        clip: true
        interactive: SpectacleCore.annotationDocument.tool.type === AnnotationTool.NoTool
        boundsBehavior: Flickable.StopAtBounds
        leftMargin: width / 2
        rightMargin: width / 2
        topMargin: height / 2
        bottomMargin: height / 2
        contentWidth: Math.max(width, SpectacleCore.annotationDocument.canvasRect.width * annotationEditor.scale)
        contentHeight: Math.max(height, SpectacleCore.annotationDocument.canvasRect.height * annotationEditor.scale)

        // The void belongs behind the whole viewport, not just the content item; the
        // content excludes the Flickable's margins, so panning into them showed the bare
        // page underneath and the canvas appeared to sit in two different voids.
        onContentXChanged: {
            if (!root.restoringViewState && SpectacleCore.currentSession)
                SpectacleCore.currentSession.viewportPosition = Qt.point(contentX, contentY);

        }
        onContentYChanged: {
            if (!root.restoringViewState && SpectacleCore.currentSession)
                SpectacleCore.currentSession.viewportPosition = Qt.point(contentX, contentY);

        }

        Kirigami.WheelHandler {
            property point angleDelta: Qt.point(0, 0)

            target: flickable
            keyNavigationEnabled: true
            scrollFlickableTarget: true
            horizontalStepSize: dprRound(Application.styleHints.wheelScrollLines * 20)
            verticalStepSize: dprRound(Application.styleHints.wheelScrollLines * 20)
            onWheel: (wheel) => {
                if (wheel.modifiers & Qt.ControlModifier && scrollFlickableTarget) {
                    // apparently it's impossible to add points to each other directly in QML
                    angleDelta.x += wheel.angleDelta.x;
                    angleDelta.y += wheel.angleDelta.y;
                    if (angleDelta.x >= 120 || angleDelta.y >= 120) {
                        angleDelta = Qt.point(0, 0);
                        const centerPos = flickable.mapToItem(flickable.contentItem, wheel.x, wheel.y);
                        root.zoomIn(centerPos);
                    } else if (angleDelta.x <= -120 || angleDelta.y <= -120) {
                        angleDelta = Qt.point(0, 0);
                        const centerPos = flickable.mapToItem(flickable.contentItem, wheel.x, wheel.y);
                        root.zoomOut(centerPos);
                    }
                    wheel.accepted = true;
                }
            }
        }

        PinchHandler {
            id: pinchHandler

            acceptedButtons: Qt.LeftButton
            target: null
            // No 2 finger drag because it's difficult to make without the
            // viewport moving in janky ways. The viewport still moves in janky
            // ways near edges, but it's not as bad as with 2 finger drag.
            onScaleChanged: (delta) => {
                root.zoomToPercent(root.currentZoom * delta);
            }
        }

        MouseArea {
            z: -1
            anchors.fill: annotationEditor
            transformOrigin: annotationEditor.transformOrigin
            scale: annotationEditor.scale
            enabled: flickable.interactive && (flickable.contentItem.width > flickable.width || flickable.contentItem.height > flickable.height)
            cursorShape: enabled ? (containsPress || flickable.dragging ? Qt.ClosedHandCursor : Qt.OpenHandCursor) : undefined
        }

        AnnotationEditor {
            id: annotationEditor

            x: dprRound((flickable.contentItem.width - SpectacleCore.annotationDocument.canvasRect.width * scale) / 2)
            y: dprRound((flickable.contentItem.height - SpectacleCore.annotationDocument.canvasRect.height * scale) / 2)
            implicitWidth: SpectacleCore.annotationDocument.canvasRect.width
            implicitHeight: SpectacleCore.annotationDocument.canvasRect.height
            transformOrigin: Item.TopLeft
            scale: root.fitZoom
            visible: true
            enabled: true
            document: SpectacleCore.annotationDocument
            Keys.forwardTo: cropTool
            Keys.priority: Keys.AfterItem
        }


        DragHandler {
            id: canvasDragHandler

            target: null
            acceptedButtons: Qt.LeftButton
            acceptedModifiers: SpectacleCore.annotationDocument.tool.type === AnnotationTool.NoTool ? Qt.NoModifier : Qt.ShiftModifier
            onActiveChanged: {
                if (active)
                    contextWindow.startDrag();

            }
        }

        DragHandler {
            target: null
            enabled: SpectacleCore.annotationDocument.tool.type !== AnnotationTool.NoTool
            acceptedButtons: Qt.LeftButton
            acceptedModifiers: Qt.ControlModifier | Qt.ShiftModifier
            onActiveChanged: {
                if (active)
                    contextWindow.startDrag();

            }
        }

        MouseArea {
            property point lastPosition

            anchors.fill: parent
            acceptedButtons: Qt.MiddleButton
            cursorShape: pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor
            preventStealing: true
            z: 3
            onPressed: (mouse) => {
                // The handler rides inside the content it pans, so its local coordinates
                // shift by exactly the amount we scroll. Track the cursor in scene space
                // instead, or every drag feeds itself and the view jitters.
                lastPosition = mapToItem(null, mouse.x, mouse.y);
                mouse.accepted = true;
            }
            onPositionChanged: (mouse) => {
                const scenePosition = mapToItem(null, mouse.x, mouse.y);
                const dx = scenePosition.x - lastPosition.x;
                const dy = scenePosition.y - lastPosition.y;
                flickable.contentX = Math.max(-flickable.leftMargin,
                    Math.min(flickable.contentWidth - flickable.width + flickable.rightMargin,
                        flickable.contentX - dx));
                flickable.contentY = Math.max(-flickable.topMargin,
                    Math.min(flickable.contentHeight - flickable.height + flickable.bottomMargin,
                        flickable.contentY - dy));
                lastPosition = scenePosition;
            }
        }

        // Flameshot-style quick palette. Crop keeps right-click for capture scope cycling,
        // so the wheel only arms itself for tools that actually carry a colour.
        MouseArea {
            anchors.fill: parent
            acceptedButtons: Qt.RightButton
            z: 3
            enabled: colourWheel.colourCapableTool
            onPressed: (mouse) => {
                const point = mapToItem(root, mouse.x, mouse.y);
                colourWheel.open(point.x, point.y);
                mouse.accepted = true;
            }
        }

        ColourWheelPopup {
            id: colourWheel

            parent: root
            colourCapableTool: SpectacleCore.annotationDocument
                && SpectacleCore.annotationDocument.tool.type !== AnnotationTool.CropTool
                && SpectacleCore.annotationDocument.tool.type !== AnnotationTool.NoTool
            onColourPicked: (colour) => {
                const document = SpectacleCore.annotationDocument;
                if (document.tool.options & AnnotationTool.StrokeOption)
                    document.tool.strokeColor = colour;
                if (document.tool.options & AnnotationTool.FillOption)
                    document.tool.fillColor = colour;
                if (document.tool.options & AnnotationTool.FontOption)
                    document.tool.fontColor = colour;
            }
        }

        DropArea {
            id: imageDropArea

            anchors.fill: annotationEditor
            transformOrigin: annotationEditor.transformOrigin
            scale: annotationEditor.scale
            onDropped: (drop) => {
                if (!drop.hasUrls || drop.urls.length !== 1)
                    return ;

                const scenePoint = imageDropArea.mapToItem(null, drop.x, drop.y);
                const point = Utils.sceneToDocumentPoint(scenePoint, annotationEditor);
                const inserted = drop.modifiers & Qt.ShiftModifier
                    ? SpectacleCore.embedImageFile(drop.urls[0], point, root.visibleDocumentSize())
                    : SpectacleCore.insertImage(drop.urls[0], point, root.visibleDocumentSize());
                if (inserted)
                    drop.acceptProposedAction();

            }
        }

        CropTool {
            id: cropTool

            anchors.fill: annotationEditor
            transformOrigin: annotationEditor.transformOrigin
            scale: annotationEditor.scale
            viewport: annotationEditor
            active: SpectacleCore.annotationDocument.tool.type === AnnotationTool.CropTool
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

}
