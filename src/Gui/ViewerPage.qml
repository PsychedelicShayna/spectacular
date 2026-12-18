/* SPDX-FileCopyrightText: 2022 Noah Davis <noahadvs@gmail.com>
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Dialogs as Dialogs
import QtQuick.Layouts
import QtQuick.Window
import io.github.psychedelicshayna.spectacular
import org.kde.kirigami as Kirigami
import org.kollage

/**
 * This page is shown when a screenshot has been taken
 * or accepted from the rectangular region capture mode.
 *
 * - There is a `contextWindow` context property that can be used to
 * access the instance of the ViewerWindow.
 */
EmptyPage {
    // leave some room for content if necessary

    id: root

    property bool layersVisible: true
    // Text labels are dropped only when the window is genuinely too narrow for them.
    readonly property bool compactHeader: root.width < Kirigami.Units.gridUnit * 46
    // The editor bar carries more labels than the header, so it sheds them sooner.
    readonly property bool compactEditorBar: root.width < Kirigami.Units.gridUnit * 62
    readonly property bool editorActive: !SpectacleCore.videoMode && !SpectacleCore.historyVisible && SpectacleCore.annotationDocument !== null
    readonly property bool previewingFile: !SpectacleCore.videoMode && SpectacleCore.historyVisible && SpectacleCore.viewerSubjectIsHistory
    // Used in ViewerWindow::setMode()
    readonly property real minimumWidth: Math.max(header.implicitWidth, annotationsToolBar.implicitWidth + separator.implicitWidth + footerLoader.implicitWidth, 480)
    readonly property real minimumHeight: header.implicitHeight + Math.max(annotationsToolBar.implicitHeight, footerLoader.implicitHeight)

    // The tab a dialog or a pending image insert was started for; 0 when there is none.
    function currentSessionId() {
        return SpectacleCore.currentSession ? SpectacleCore.currentSession.sessionId : 0;
    }

    // A dialog that finishes later acts only if its tab is still the one being edited.
    function isCurrentEditorSession(sessionId) {
        return root.editorActive && sessionId !== 0 && root.currentSessionId() === sessionId;
    }

    function requestImageInsert(url, center) {
        imageInsertProbe.pendingUrl = url;
        imageInsertProbe.pendingCenter = center;
        imageInsertProbe.pendingSessionId = root.currentSessionId();
        imageInsertProbe.source = "";
        imageInsertProbe.source = url;
    }

    function completeImageInsert(resizeCanvas) {
        const document = SpectacleCore.annotationDocument;
        if (!document || !root.isCurrentEditorSession(imageInsertProbe.pendingSessionId)) {
            imageInsertProbe.source = "";
            return;
        }
        if (resizeCanvas) {
            const canvas = document.canvasRect;
            const width = imageInsertProbe.sourceSize.width;
            const height = imageInsertProbe.sourceSize.height;
            document.resizeCanvas(Qt.rect(canvas.x, canvas.y, width, height));
            const center = Qt.point(canvas.x + width / 2, canvas.y + height / 2);
            SpectacleCore.insertImage(imageInsertProbe.pendingUrl, center,
                                      Qt.size(width / 0.8, height / 0.8));
        } else {
            const width = imageInsertProbe.sourceSize.width;
            const height = imageInsertProbe.sourceSize.height;
            SpectacleCore.insertImage(imageInsertProbe.pendingUrl,
                                      imageInsertProbe.pendingCenter,
                                      Qt.size(width / 0.8, height / 0.8));
        }
        imageInsertProbe.source = "";
    }

    focus: true
    LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
    LayoutMirroring.childrenInherit: true
    // Needed for scrolling via keyboard input
    Keys.priority: Keys.AfterItem
    Keys.enabled: root.editorActive || (!SpectacleCore.videoMode && !root.previewingFile
        && !!SpectacleCore.currentSession?.document.transformActive)
    Keys.forwardTo: root.editorActive && contentLoader.item ? [contentLoader.item] : []
    Keys.onEscapePressed: event => {
        // Keyboard activation of a tab's Close button can leave focus in the tab bar after Cancel.
        const document = SpectacleCore.currentSession?.document;
        if (document?.transformActive)
            document.cancelSelectionTransform();
        else
            event.accepted = false;
    }

    Dialogs.FileDialog {
        id: openDialog

        title: i18nc("@title:window", "Open Image")
        fileMode: Dialogs.FileDialog.OpenFile
        nameFilters: [i18nc("@item:inlistbox", "Images (*.png *.jpg *.jpeg *.webp *.bmp *.gif *.tif *.tiff)"), i18nc("@item:inlistbox", "All Files (*)")]
        onAccepted: SpectacleCore.openImage(selectedFile)
    }

    Dialogs.FileDialog {
        id: insertImageDialog

        property var sessionId: 0

        title: i18nc("@title:window", "Insert Image")
        fileMode: Dialogs.FileDialog.OpenFile
        nameFilters: [i18nc("@item:inlistbox", "Images (*.png *.jpg *.jpeg *.webp *.bmp *.gif *.tif *.tiff)"), i18nc("@item:inlistbox", "All Files (*)")]
        onAccepted: {
            if (root.isCurrentEditorSession(sessionId))
                contentLoader.item.insertImage(selectedFile)
        }
    }

    Image {
        id: imageInsertProbe

        property url pendingUrl
        property point pendingCenter
        property var pendingSessionId: 0

        visible: false
        asynchronous: true
        onStatusChanged: {
            if (status === Image.Ready)
                imageInsertChoiceDialog.open();
            else if (status === Image.Error) {
                if (root.isCurrentEditorSession(pendingSessionId))
                    SpectacleCore.insertImage(pendingUrl, pendingCenter,
                                              contentLoader.item.visibleDocumentSize());
                source = "";
            }
        }
    }

    QQC.Dialog {
        id: imageInsertChoiceDialog

        title: i18nc("@title:window", "Insert Image")
        modal: true
        anchors.centerIn: parent
        standardButtons: QQC.Dialog.Yes | QQC.Dialog.No
        onOpened: standardButton(QQC.Dialog.Yes).forceActiveFocus()
        onAccepted: root.completeImageInsert(true)
        onRejected: root.completeImageInsert(false)

        contentItem: QQC.Label {
            text: i18nc("@info", "Resize the canvas to the image's own resolution?\nChoose No to place the image as-is.")
            wrapMode: Text.Wrap
        }
    }

    Dialogs.FileDialog {
        id: embedImageDialog

        property var sessionId: 0

        title: i18nc("@title:window", "Embed Image")
        fileMode: Dialogs.FileDialog.OpenFile
        nameFilters: [i18nc("@item:inlistbox", "Images (*.png *.jpg *.jpeg *.webp *.bmp *.gif *.tif *.tiff)"), i18nc("@item:inlistbox", "All Files (*)")]
        onAccepted: {
            if (root.isCurrentEditorSession(sessionId))
                contentLoader.item.embedImageFile(selectedFile)
        }
    }

    Dialogs.ColorDialog {
        id: canvasColorDialog

        title: i18nc("@title:window", "Canvas Background")
        selectedColor: Settings.blankCanvasColor
    }

    QQC.Dialog {
        id: newCanvasDialog

        title: i18nc("@title:window", "New Canvas")
        modal: true
        anchors.centerIn: parent
        standardButtons: QQC.Dialog.Ok | QQC.Dialog.Cancel
        onAccepted: SpectacleCore.createBlankCanvas(canvasWidth.value, canvasHeight.value, canvasColorDialog.selectedColor)

        contentItem: GridLayout {
            columns: 2

            QQC.Label {
                text: i18nc("@label", "Width:")
            }

            QQC.SpinBox {
                id: canvasWidth

                from: 1
                to: 32768
                value: Settings.blankCanvasWidth
                editable: true
            }

            QQC.Label {
                text: i18nc("@label", "Height:")
            }

            QQC.SpinBox {
                id: canvasHeight

                from: 1
                to: 32768
                value: Settings.blankCanvasHeight
                editable: true
            }

            QQC.Label {
                text: i18nc("@label", "Background:")
            }

            QQC.Button {
                text: canvasColorDialog.selectedColor
                onClicked: canvasColorDialog.open()

                background: Rectangle {
                    color: canvasColorDialog.selectedColor
                    border.color: parent.palette.mid
                    radius: Kirigami.Units.smallSpacing
                }

            }

        }

    }

    QQC.Dialog {
        id: canvasSizeDialog

        property var sessionId: 0

        title: i18nc("@title:window", "Canvas Size")
        modal: true
        anchors.centerIn: parent
        standardButtons: QQC.Dialog.Ok | QQC.Dialog.Cancel
        onAboutToShow: {
            sessionId = root.currentSessionId();
            const canvas = SpectacleCore.annotationDocument.canvasRect;
            resizedCanvasWidth.value = Math.round(canvas.width);
            resizedCanvasHeight.value = Math.round(canvas.height);
        }
        onAccepted: {
            if (!root.isCurrentEditorSession(sessionId))
                return;
            const document = SpectacleCore.annotationDocument;
            const canvas = document.canvasRect;
            document.resizeCanvas(Qt.rect(canvas.x, canvas.y,
                                          resizedCanvasWidth.value,
                                          resizedCanvasHeight.value));
        }

        contentItem: GridLayout {
            columns: 2

            QQC.Label {
                text: i18nc("@label", "Width:")
            }

            QQC.SpinBox {
                id: resizedCanvasWidth

                from: 1
                to: 32768
                editable: true
            }

            QQC.Label {
                text: i18nc("@label", "Height:")
            }

            QQC.SpinBox {
                id: resizedCanvasHeight

                from: 1
                to: 32768
                editable: true
            }
        }
    }

    QQC.Dialog {
        id: rasterizeDialog

        property var layerId
        property var sessionId: 0

        title: i18nc("@title:window", "Rasterize Layer")
        modal: true
        anchors.centerIn: parent
        standardButtons: QQC.Dialog.Yes | QQC.Dialog.No
        onOpened: standardButton(QQC.Dialog.Yes).forceActiveFocus()
        onAccepted: {
            if (root.isCurrentEditorSession(sessionId))
                SpectacleCore.annotationDocument.rasterizeLayer(layerId)
        }

        contentItem: QQC.Label {
            text: i18nc("@info", "This is not a raster layer. Rasterize it?")
            wrapMode: Text.Wrap
        }
    }

    Connections {
        target: SpectacleCore.annotationDocument

        function onRasterizeRequired(id) {
            rasterizeDialog.layerId = id;
            rasterizeDialog.sessionId = root.currentSessionId();
            rasterizeDialog.open();
        }
    }

    QQC.TabBar {
        id: documentTabs

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        // The tab bar is shared chrome: it belongs to both modes, not just the editor.
        visible: count > 0 && !SpectacleCore.videoMode
        height: visible ? implicitHeight : 0
        clip: true

        // The stock bar is lighter than the toolbars around it and its buttons carry no
        // affordance, so it reads as a blank strip. Sink it and outline the active tab.
        background: Rectangle {
            color: Qt.darker(palette.window, 1.2)

            Kirigami.Separator {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
            }
        }

        Repeater {
            model: SpectacleCore.documents

            QQC.TabButton {
                id: tabButton

                required property int index
                required property string title
                required property bool dirty
                required property var session

                readonly property bool current: QQC.TabBar.tabBar.currentIndex === index

                text: (dirty ? qsTr("*") : "") + title
                // Content-sized so several tabs read as tabs instead of one stretched strip.
                width: Math.min(implicitWidth, Kirigami.Units.gridUnit * 14)
                onClicked: SpectacleCore.currentSessionIndex = index

                background: Rectangle {
                    color: tabButton.current ? palette.window
                        : tabButton.hovered ? Qt.lighter(palette.window, 1.1)
                        : "transparent"
                    radius: Kirigami.Units.smallSpacing
                    border.width: tabButton.current ? 1 : 0
                    border.color: palette.highlight
                }
                contentItem: RowLayout {
                    QQC.Label {
                        Layout.fillWidth: true
                        text: parent.parent.text
                        elide: Text.ElideMiddle
                    }

                    QQC.ToolButton {
                        text: qsTr("×")
                        display: QQC.AbstractButton.TextOnly
                        // Cancelling the close prompt must leave Escape with the transform viewport.
                        focusPolicy: Qt.TabFocus
                        onClicked: SpectacleCore.requestCloseSession(tabButton.session.sessionId)
                        QQC.ToolTip.text: i18nc("@info:tooltip", "Close")
                        QQC.ToolTip.visible: hovered
                    }

                }

            }

        }


        Binding on currentIndex {
            value: SpectacleCore.currentSessionIndex
            restoreMode: Binding.RestoreNone
        }

    }

    // A sibling, not a child: TabBar folds any child Item into its tab model, which would
    // make the button behave like a document tab.
    QQC.ToolButton {
        id: newTabButton

        visible: documentTabs.visible
        text: qsTr("+")
        display: QQC.AbstractButton.TextOnly
        // Sits immediately after the last tab, the way a browser does it, rather than
        // drifting to the far edge of the strip.
        anchors.left: documentTabs.left
        anchors.leftMargin: Math.min(documentTabs.contentItem.contentWidth,
                                     documentTabs.width - width)
        height: documentTabs.height
        onClicked: newCanvasDialog.open()
        QQC.ToolTip.text: i18nc("@info:tooltip", "New Image Tab")
        QQC.ToolTip.visible: hovered
    }

    // Editor-only actions live in their own bar that slides down from the tab bar.
    QQC.ToolBar {
        id: editorToolBar

        // The bar belongs to the canvas column: it starts right of the tool rail and stops
        // at the right column, so it never runs above the image history.
        anchors.left: separator.right
        anchors.right: rightColumnSeparator.left
        anchors.top: documentTabs.bottom
        // Collapsing to zero height keeps everything anchored below it in place when hidden.
        height: root.editorActive ? implicitHeight : 0
        clip: true
        visible: height > 0

        Behavior on height {
            NumberAnimation {
                duration: Kirigami.Units.longDuration
                easing.type: Easing.OutCubic
            }
        }
        transform: Translate {
            y: root.editorActive ? 0 : -editorToolBar.height

            Behavior on y {
                NumberAnimation {
                    duration: Kirigami.Units.longDuration
                    easing.type: Easing.OutCubic
                }
            }
        }

        Behavior on opacity {
            NumberAnimation {
                duration: Kirigami.Units.longDuration
                easing.type: Easing.OutCubic
            }
        }

        contentItem: ButtonGrid {
            animationsEnabled: true

            TtToolButton {
                display: root.compactEditorBar ? TtToolButton.IconOnly : TtToolButton.TextBesideIcon
                QQC.ToolTip.text: text
                QQC.ToolTip.visible: hovered

                action: QQC.Action {
                    text: i18nc("@action:button", "Insert Image")
                    icon.name: "document-import"
                    shortcut: "I"
                    enabled: root.editorActive && (SpectacleCore.annotationDocument.selectedItem.options & AnnotationTool.TextOption) === 0
                    onTriggered: {
                        insertImageDialog.sessionId = root.currentSessionId();
                        insertImageDialog.open();
                    }
                }

            }

            TtToolButton {
                display: root.compactEditorBar ? TtToolButton.IconOnly : TtToolButton.TextBesideIcon
                QQC.ToolTip.text: text
                QQC.ToolTip.visible: hovered

                action: QQC.Action {
                    text: i18nc("@action:button", "Paste Image")
                    icon.name: "edit-paste"
                    shortcut: StandardKey.Paste
                    enabled: root.editorActive && (SpectacleCore.annotationDocument.selectedItem.options & AnnotationTool.TextOption) === 0
                    onTriggered: contentLoader.item.pasteImage()
                }

            }

            TtToolButton {
                display: root.compactEditorBar ? TtToolButton.IconOnly : TtToolButton.TextBesideIcon
                QQC.ToolTip.text: text
                QQC.ToolTip.visible: hovered

                action: QQC.Action {
                    text: i18nc("@action:button", "Embed Image")
                    icon.name: "insert-image"
                    enabled: root.editorActive && (SpectacleCore.annotationDocument.selectedItem.options & AnnotationTool.TextOption) === 0
                    onTriggered: {
                        embedImageDialog.sessionId = root.currentSessionId();
                        embedImageDialog.open();
                    }
                }
            }

            TtToolButton {
                display: root.compactEditorBar ? TtToolButton.IconOnly : TtToolButton.TextBesideIcon
                QQC.ToolTip.text: text
                QQC.ToolTip.visible: hovered

                action: QQC.Action {
                    text: i18nc("@action:button", "Paste Embedded")
                    icon.name: "edit-paste"
                    shortcut: "Ctrl+Shift+V"
                    enabled: root.editorActive && (SpectacleCore.annotationDocument.selectedItem.options & AnnotationTool.TextOption) === 0
                    onTriggered: contentLoader.item.pasteEmbedded()
                }
            }

            

            

        }

    }

    InlineMessageList {
        id: inlineMessageList

        // parent is contentItem
        anchors.left: separator.right
        anchors.right: rightColumnSeparator.left
        anchors.top: editorToolBar.bottom
    }

    // parent is contentItem
    QQC.Pane {
        id: annotationsToolBar

        anchors.left: parent.left
        anchors.top: documentTabs.bottom
        visible: root.editorActive
        leftPadding: header.leftPadding
        rightPadding: header.rightPadding
        topPadding: header.topPadding
        bottomPadding: header.bottomPadding

        contentItem: Loader {
            active: root.editorActive

            sourceComponent: AnnotationsToolBarContents {
                displayMode: QQC.AbstractButton.IconOnly
                flow: Grid.TopToBottom
                showUndoRedo: false
                showNoneButton: false
            }

        }

        background: Rectangle {
            color: parent.palette.window
        }

    }

    // parent is contentItem
    Kirigami.Separator {
        id: separator

        visible: root.editorActive
        anchors.left: annotationsToolBar.right
        anchors.top: documentTabs.bottom
        anchors.bottom: parent.bottom
    }

    Kirigami.Separator {
        id: rightColumnSeparator

        visible: rightColumn.visible
        anchors.right: rightColumn.left
        anchors.top: documentTabs.bottom
        anchors.bottom: parent.bottom
    }

    // Qt Quick never hit-tests a child outside its parent's bounds, so a wide grab area
    // has to be its own item straddling the rule rather than an oversized child of it.
    Item {
        id: columnGripStrip

        visible: rightColumnSeparator.visible
        width: Kirigami.Units.gridUnit
        anchors.horizontalCenter: rightColumnSeparator.horizontalCenter
        anchors.top: rightColumnSeparator.top
        anchors.bottom: rightColumnSeparator.bottom
        z: 5

        MouseArea {
            id: columnGrip

            anchors.fill: parent
            cursorShape: Qt.SizeHorCursor
            hoverEnabled: true
            onPositionChanged: (mouse) => {
                if (!pressed)
                    return;

                const proposed = root.width - mapToItem(root, mouse.x, mouse.y).x;
                rightColumn.panelWidth = Math.max(rightColumn.minimumWidth,
                                                  Math.min(proposed, root.width * 0.6));
            }
        }

        // A grip so the edge reads as draggable instead of looking like a plain rule.
        Rectangle {
            anchors.centerIn: parent
            width: Kirigami.Units.smallSpacing
            height: Kirigami.Units.gridUnit * 3
            radius: width / 2
            color: columnGrip.containsMouse || columnGrip.pressed ? palette.highlight
                                                                  : palette.mid
            opacity: columnGrip.containsMouse || columnGrip.pressed ? 1 : 0.6
        }
    }

    Item {
        id: rightColumn

        // Panel heights are user-adjustable; they start proportional and stay wherever
        // they are dragged. 0 means "not dragged yet, use the proportional default".
        property real panelWidth: Kirigami.Units.gridUnit * 22
        property real propertiesHeight: 0
        property real layersHeight: 0
        readonly property real minimumWidth: Kirigami.Units.gridUnit * 14
        readonly property real minimumPanelHeight: Kirigami.Units.gridUnit * 6

        // A grab bar that resizes the panel below it by dragging.
        component PanelGrip: Item {
            required property string panel
            implicitHeight: Kirigami.Units.gridUnit
            z: 2
            anchors.left: parent.left
            anchors.right: parent.right

            Rectangle {
                anchors.centerIn: parent
                width: Kirigami.Units.gridUnit * 3
                height: Math.max(2, Kirigami.Units.smallSpacing / 2)
                radius: height
                color: gripArea.pressed || gripArea.containsMouse ? palette.highlight : palette.mid
            }

            MouseArea {
                id: gripArea

                // Generous target: a two pixel rule is not something to hunt for.
                anchors.fill: parent
                anchors.topMargin: -Kirigami.Units.smallSpacing
                anchors.bottomMargin: -Kirigami.Units.smallSpacing
                cursorShape: Qt.SizeVerCursor
                hoverEnabled: true
                onPositionChanged: (mouse) => {
                    if (!pressed)
                        return;

                    const delta = mouse.y - height / 2;
                    const limit = rightColumn.height - rightColumn.minimumPanelHeight * 2;
                    if (parent.panel === "properties") {
                        rightColumn.propertiesHeight = Math.max(rightColumn.minimumPanelHeight,
                            Math.min(toolPropertiesPanel.height - delta, limit));
                    } else {
                        rightColumn.layersHeight = Math.max(rightColumn.minimumPanelHeight,
                            Math.min(layerPanel.height - delta, limit));
                    }
                }
            }
        }

        visible: !SpectacleCore.videoMode
        width: visible ? Math.max(minimumWidth, panelWidth) : 0
        anchors.right: parent.right
        // The column is a sibling of the canvas column, so it starts at the tabs and owns
        // the full height rather than sitting below the editor bar or message list.
        anchors.top: documentTabs.bottom
        anchors.bottom: parent.bottom
        clip: true

        HistoryView {
            id: historyPanel

            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.bottom: propertiesGrip.top
        }

        PanelGrip {
            id: propertiesGrip

            panel: "properties"
            visible: toolPropertiesPanel.visible
            anchors.bottom: toolPropertiesPanel.top
        }

        Loader {
            id: toolPropertiesPanel

            property real reveal: root.editorActive ? 1 : 0
            readonly property real expandedHeight: rightColumn.propertiesHeight > 0
                ? rightColumn.propertiesHeight
                : Math.min(rightColumn.height * 0.32, Kirigami.Units.gridUnit * 15)

            active: SpectacleCore.annotationDocument !== null
            visible: height > 0
            height: expandedHeight * reveal
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: layersGrip.top

            Behavior on reveal {
                NumberAnimation {
                    duration: Kirigami.Units.longDuration
                    easing.type: Easing.OutCubic
                }
            }

            sourceComponent: ToolPropertiesPanel {
                document: SpectacleCore.annotationDocument
            }
        }

        PanelGrip {
            id: layersGrip

            panel: "layers"
            visible: layerPanel.visible
            anchors.bottom: layerPanel.top
        }

        Loader {
            id: layerPanel

            property real reveal: root.editorActive && root.layersVisible ? 1 : 0
            readonly property real expandedHeight: rightColumn.layersHeight > 0
                ? rightColumn.layersHeight
                : Math.max(Kirigami.Units.gridUnit * 13, rightColumn.height * 0.38)

            active: SpectacleCore.annotationDocument !== null
            visible: height > 0
            width: parent.width
            height: expandedHeight * reveal
            anchors.right: parent.right
            anchors.bottom: parent.bottom

            // Animate both the occupied height and an upward translation, mirroring
            // the editor toolbar's slide down from the tab bar.
            transform: Translate {
                y: layerPanel.expandedHeight * (1 - layerPanel.reveal)
            }

            Behavior on reveal {
                NumberAnimation {
                    duration: Kirigami.Units.longDuration
                    easing.type: Easing.OutCubic
                }
            }

            sourceComponent: LayerPanel {
                document: SpectacleCore.annotationDocument
                onCloseRequested: root.layersVisible = false
            }
        }
    }

    // parent is contentItem
    Loader {
        id: contentLoader

        sourceComponent: SpectacleCore.videoMode ? recordingViewComponent
            : root.previewingFile ? historyPreview
            : SpectacleCore.annotationDocument ? screenshotViewComponent : null

        anchors {
            left: footerLoader.left
            right: rightColumnSeparator.left
            top: inlineMessageList.bottom
            bottom: footerLoader.top
        }

        Component {
            id: historyPreview

            Image {
                source: SpectacleCore.historyPreviewSource
                fillMode: Image.PreserveAspectFit
                cache: false

                QQC.Label {
                    anchors.centerIn: parent
                    visible: !SpectacleCore.historyPreviewLoading && !SpectacleCore.viewerSubjectAvailable
                    text: i18nc("@info", "This image could not be opened.")
                }
            }
        }

        Component {
            id: recordingViewComponent

            RecordingView {
            }
        }

        Component {
            id: screenshotViewComponent

            ScreenshotView {
                onImageInsertRequested: (url, center) => root.requestImageInsert(url, center)
            }
        }
    }

    Loader {
        id: footerLoader

        anchors.left: separator.right
        anchors.right: rightColumnSeparator.left
        anchors.bottom: parent.bottom
        visible: root.editorActive
        active: visible

        // parent is contentItem
        sourceComponent: QQC.ToolBar {
            position: QQC.ToolBar.Footer
            contentHeight: QmlUtils.iconTextButtonHeight

            contentItem: RowLayout {
                spacing: Kirigami.Units.mediumSpacing

                QQC.Button {
                    Layout.leftMargin: Kirigami.Units.mediumSpacing
                    text: i18nc("@action:button", "Canvas Size")
                    icon.name: "transform-scale"
                    onClicked: canvasSizeDialog.open()
                }

                // Canvas facts belong where the zoom lives, not hidden in a dialog.
                QQC.Label {
                    readonly property rect canvas: SpectacleCore.annotationDocument
                        ? SpectacleCore.annotationDocument.canvasRect
                        : Qt.rect(0, 0, 0, 0)

                    Layout.leftMargin: 0
                    text: i18nc("@info:status canvas size in pixels", "%1 x %2",
                                Math.round(canvas.width), Math.round(canvas.height))
                    color: Kirigami.Theme.disabledTextColor
                }

                QQC.Label {
                    readonly property int layers: SpectacleCore.annotationDocument
                        ? SpectacleCore.annotationDocument.layerCount
                        : 0

                    visible: layers > 0
                    text: i18ncp("@info:status", "%1 layer", "%1 layers", layers)
                    color: Kirigami.Theme.disabledTextColor
                }

                Item {
                    Layout.fillWidth: true
                }

                QQC.Label {
                    id: zoomLabel

                    text: i18n("Zoom:")
                }

                QQC.SpinBox {
                    id: zoomEditor

                    from: contentLoader.item.minZoom * 100
                    to: contentLoader.item.maxZoom * 100
                    stepSize: 5
                    value: contentLoader.item.currentZoom * 100
                    textFromValue: (value, locale) => {
                        return Number(Math.round(value)).toLocaleString(locale, 'f', 0) + locale.percent;
                    }
                    valueFromText: (text, locale) => {
                        return Number.fromLocaleString(locale, text.replace(/\D/g, ''));
                    }
                    QQC.ToolTip.text: i18n("Image Zoom")
                    QQC.ToolTip.visible: hovered
                    QQC.ToolTip.delay: Kirigami.Units.toolTipDelay
                    onValueModified: contentLoader.item.zoomToPercent(Math.round(value) / 100)

                    Binding {
                        target: zoomEditor.contentItem
                        property: "horizontalAlignment"
                        value: Text.AlignRight
                        restoreMode: Binding.RestoreNone
                    }

                    TextContextMenuConnection {
                        target: zoomEditor.contentItem
                    }

                }

            }

        }

    }

    Shortcut {
        enabled: !SpectacleCore.videoMode && !root.previewingFile && contentLoader.item !== null
        sequences: [StandardKey.ZoomIn]
        onActivated: contentLoader.item.zoomIn()
    }

    Shortcut {
        enabled: !SpectacleCore.videoMode && !root.previewingFile && contentLoader.item !== null
        sequences: [StandardKey.ZoomOut]
        onActivated: contentLoader.item.zoomOut()
    }

    Shortcut {
        enabled: documentTabs.count > 1
        sequences: ["Ctrl+Tab"]
        onActivated: SpectacleCore.currentSessionIndex = (SpectacleCore.currentSessionIndex + 1) % documentTabs.count
    }

    Shortcut {
        enabled: documentTabs.count > 1
        sequences: ["Ctrl+Shift+Tab"]
        onActivated: SpectacleCore.currentSessionIndex = (SpectacleCore.currentSessionIndex - 1 + documentTabs.count) % documentTabs.count
    }
    // FIXME: This shortcut only exists here because spectacle interprets "Ctrl+Shift+,"

    // as "Ctrl+Shift+<" for some reason unless we use a QML Shortcut.
    Shortcut {
        sequences: [StandardKey.Preferences]
        onActivated: contextWindow.showPreferencesDialog()
    }

    header: QQC.ToolBar {
        id: header

        contentItem: Item {
            implicitWidth: mainToolBarContents.implicitWidth
            implicitHeight: mainToolBarContents.implicitHeight

            ButtonGrid {
                id: mainToolBarContents

                animationsEnabled: true

            CaptureSplitButton {
                onCaptureRequested: (recording, captureMode, recordingMode) => {
                    if (recording)
                        SpectacleCore.startRecording(recordingMode < 0 ? RecordingModeModel.Region : recordingMode);
                    else
                        SpectacleCore.takeNewScreenshot(captureMode);
                }
            }

            TtToolButton {
                display: root.compactHeader ? TtToolButton.IconOnly : TtToolButton.TextBesideIcon
                visible: action.enabled

                action: CopyImageAction {
                }

            }

            TtToolButton {
                display: root.compactHeader ? TtToolButton.IconOnly : TtToolButton.TextBesideIcon
                text: i18nc("@action:button", "Open")
                icon.name: "document-open"
                onClicked: openDialog.open()
            }

            TtToolButton {
                display: root.compactHeader ? TtToolButton.IconOnly : TtToolButton.TextBesideIcon
                visible: action.enabled

                action: SaveAction {
                }

            }

            TtToolButton {
                display: root.compactHeader ? TtToolButton.IconOnly : TtToolButton.TextBesideIcon

                action: SaveAsAction {
                }

            }

            ExportMenuButton {
                display: root.compactHeader ? TtToolButton.IconOnly : TtToolButton.TextBesideIcon
            }

            HooksMenuButton {
                display: root.compactHeader ? TtToolButton.IconOnly : TtToolButton.TextBesideIcon
            }

            TtToolButton {
                display: root.compactHeader ? TtToolButton.IconOnly : TtToolButton.TextBesideIcon
                visible: SpectacleCore.ocrAvailable

                action: OcrAction {
                }

            }

            // Help and application settings are not capture parameters, so they stay out here.
            OptionsMenuButton {
                display: root.compactHeader ? TtToolButton.IconOnly : TtToolButton.TextBesideIcon
            }

            QQC.ToolSeparator {
                height: QmlUtils.iconTextButtonHeight
            }

            TtToolButton {
                id: modeSwitch

                // A mode change is not a peer of the actions beside it; it always keeps its text.
                display: TtToolButton.TextBesideIcon
                visible: !SpectacleCore.videoMode
                text: root.editorActive
                    ? i18nc("@action:button", "Return to Viewer")
                    : i18nc("@action:button", "Enter Editor")
                icon.name: root.editorActive ? "view-history" : "document-edit"
                enabled: root.editorActive || SpectacleCore.viewerSubjectAvailable
                onClicked: {
                    if (root.previewingFile)
                        SpectacleCore.openSelectedHistory();
                    else
                        SpectacleCore.historyVisible = root.editorActive;
                }
            }

            }

    }
    }

}
