/* SPDX-FileCopyrightText: 2026 Alexandra Shayna Kömmerling
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

import QtQuick
import QtQuick.Controls as QQC
import io.github.psychedelicshayna.spectacular
import org.kde.kirigami as Kirigami

/**
 * Viewer mode's read-only picture of its subject: the active tab's composed image, or a
 * library file picked in the history grid. Nothing here edits. A left drag hands the
 * subject to another application, a middle drag pans, Ctrl+wheel zooms and the plain
 * wheel steps through the history.
 */
Item {
    id: root

    readonly property bool historySubject: SpectacleCore.viewerSubjectIsHistory
    // The tab provider renders on request, so every tab change or edit needs a new source.
    property int tabGeneration: 0
    // What the view shows; zoom and scroll reset only when this changes.
    property string subjectKey: ""
    readonly property Image image: historySubject ? historyImage : tabImage
    // A reload keeps the last size, so the layout and zoom hold while the new pixels decode.
    property size lastSize: Qt.size(0, 0)
    readonly property size subjectSize: image.status === Image.Ready ? Qt.size(image.implicitWidth, image.implicitHeight) : lastSize
    readonly property bool viewportReady: flickable.width > 0 && flickable.height > 0 && subjectSize.width > 0 && subjectSize.height > 0
    // An image smaller than the view is shown at its own size, not blown up.
    readonly property real fitZoom: viewportReady ? Math.min(1, flickable.width / subjectSize.width, flickable.height / subjectSize.height) : 1
    // 0 follows the view size; any explicit zoom holds until the subject changes.
    property real zoom: 0
    readonly property real currentZoom: zoom > 0 ? zoom : fitZoom
    readonly property real minZoom: 0.01
    readonly property real maxZoom: 8

    function zoomToPercent(value, anchor = Qt.point(flickable.width / 2, flickable.height / 2)) {
        const previous = currentZoom;
        const next = Math.max(minZoom, Math.min(value, maxZoom));
        if (!viewportReady || next === previous)
            return;
        // Keep the image point under the anchor where it is.
        const imageX = (flickable.contentX + anchor.x - picture.x) / previous;
        const imageY = (flickable.contentY + anchor.y - picture.y) / previous;
        zoom = next;
        flickable.contentX = Math.max(0, Math.min(picture.x + imageX * next - anchor.x, flickable.contentWidth - flickable.width));
        flickable.contentY = Math.max(0, Math.min(picture.y + imageY * next - anchor.y, flickable.contentHeight - flickable.height));
    }

    function zoomIn() {
        zoomToPercent(currentZoom * 1.1);
    }

    function zoomOut() {
        zoomToPercent(currentZoom / 1.1);
    }

    function currentKey() {
        if (historySubject)
            return "history:" + SpectacleCore.viewerSubjectUrl.toString();
        const session = SpectacleCore.currentSession;
        return session ? "tab:" + session.sessionId : "";
    }

    function subjectChanged() {
        const key = currentKey();
        if (key === subjectKey)
            return;
        subjectKey = key;
        lastSize = Qt.size(0, 0);
        ++tabGeneration;
        zoom = 0;
        flickable.contentX = 0;
        flickable.contentY = 0;
    }

    Component.onCompleted: subjectChanged()

    Connections {
        target: SpectacleCore

        function onViewerSubjectChanged() {
            root.subjectChanged();
        }
    }

    Connections {
        target: SpectacleCore.currentSession

        function onRevisionChanged() {
            ++root.tabGeneration;
        }
    }

    Connections {
        target: root.image

        function onStatusChanged() {
            if (root.image.status === Image.Ready)
                root.lastSize = Qt.size(root.image.implicitWidth, root.image.implicitHeight);
        }
    }

    Flickable {
        id: flickable

        anchors.fill: parent
        clip: true
        // A left drag is a drag out of the application, never a flick.
        interactive: false
        contentWidth: Math.max(width, root.subjectSize.width * root.currentZoom)
        contentHeight: Math.max(height, root.subjectSize.height * root.currentZoom)

        Item {
            id: picture

            x: dprRound((flickable.contentWidth - width) / 2)
            y: dprRound((flickable.contentHeight - height) / 2)
            width: root.subjectSize.width * root.currentZoom
            height: root.subjectSize.height * root.currentZoom

            Image {
                id: tabImage

                anchors.fill: parent
                visible: !root.historySubject
                source: !root.historySubject && SpectacleCore.currentSession ? "image://tabpreview/" + root.tabGeneration : ""
                // The provider renders the document, which only the GUI thread may touch.
                asynchronous: false
                cache: false
                smooth: true
                mipmap: true
            }

            Image {
                id: historyImage

                anchors.fill: parent
                visible: root.historySubject
                // The core decodes exactly the named file off the GUI thread and hands out each
                // decoded revision under a new URL; Copy, Save and drag use the same revision.
                // Empty while loading. Its provider serves the stored image only synchronously.
                source: root.historySubject ? SpectacleCore.historyPreviewSource : ""
                asynchronous: false
                cache: false
                smooth: true
                mipmap: true
            }
        }

        WheelHandler {
            property real stepAngle: 0

            target: null
            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
            onWheel: (event) => {
                if (event.modifiers & Qt.ControlModifier) {
                    // A notch zooms 10 %; a touchpad zooms in proportion to its scroll distance.
                    const scrollStep = Math.max(1, Application.styleHints.wheelScrollLines) * Kirigami.Units.gridUnit;
                    const steps = event.pixelDelta.y ? event.pixelDelta.y / scrollStep : event.angleDelta.y / 120;
                    root.zoomToPercent(root.currentZoom * Math.pow(1.1, steps), Qt.point(event.x, event.y));
                    return;
                }
                // Down steps to the older image, up to the newer one.
                stepAngle += event.angleDelta.y;
                while (Math.abs(stepAngle) >= 120) {
                    const delta = stepAngle > 0 ? -1 : 1;
                    stepAngle += delta * 120;
                    SpectacleCore.stepViewerSubject(delta);
                }
            }
        }

        DragHandler {
            target: null
            acceptedButtons: Qt.LeftButton
            enabled: root.image.status === Image.Ready
            onActiveChanged: {
                if (active)
                    contextWindow.startDrag();
            }
        }

        QQC.ScrollBar.vertical: QQC.ScrollBar {}
        QQC.ScrollBar.horizontal: QQC.ScrollBar {}
    }

    MouseArea {
        property point lastPosition

        anchors.fill: parent
        acceptedButtons: Qt.MiddleButton
        cursorShape: pressed ? Qt.ClosedHandCursor : undefined
        onPressed: (mouse) => {
            lastPosition = Qt.point(mouse.x, mouse.y);
        }
        onPositionChanged: (mouse) => {
            flickable.contentX = Math.max(0, Math.min(flickable.contentX - (mouse.x - lastPosition.x), flickable.contentWidth - flickable.width));
            flickable.contentY = Math.max(0, Math.min(flickable.contentY - (mouse.y - lastPosition.y), flickable.contentHeight - flickable.height));
            lastPosition = Qt.point(mouse.x, mouse.y);
        }
    }

    Kirigami.PlaceholderMessage {
        anchors.centerIn: parent
        width: Math.max(0, parent.width - Kirigami.Units.largeSpacing * 4)
        // A history file the core could not decode has no preview source; one still loading
        // keeps the previous picture's layout and shows nothing here.
        visible: root.image.status === Image.Error
            || (root.historySubject && !SpectacleCore.historyPreviewLoading && !SpectacleCore.viewerSubjectAvailable
                && SpectacleCore.historyPreviewSource.toString() === "")
        icon.name: "image-missing"
        text: i18nc("@info", "This image could not be opened")
        explanation: SpectacleCore.viewerSubjectUrl.toString() === "" ? "" : decodeURIComponent(SpectacleCore.viewerSubjectUrl.toString().replace(/^file:\/\//, ""))
    }
}
