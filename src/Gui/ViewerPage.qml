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
 * The main window's page: global bar, document tabs, and the viewer or editor below.
 *
 * Viewer mode shows the image with the history grid owning the right column. Edit mode
 * adds the tool rail on the left, the editor bar under the tabs, and the tool properties
 * and layers panels under the history grid. All three slide in and out together.
 *
 * - There is a `contextWindow` context property that can be used to
 * access the instance of the ViewerWindow.
 */
EmptyPage {
    id: root

    property bool layersVisible: true
    readonly property bool editorActive: !SpectacleCore.videoMode && !SpectacleCore.historyVisible && SpectacleCore.annotationDocument !== null
    // 0 in viewer mode, 1 in edit mode; every editor region is sized from it so they move as one.
    property real editReveal: editorActive ? 1 : 0
    // The view that can zoom and insert, when one is shown.
    readonly property var zoomView: contentLoader.item && contentLoader.item.zoomToPercent !== undefined ? contentLoader.item : null
    readonly property bool canInsert: editorActive && zoomView !== null
        && (SpectacleCore.annotationDocument.selectedItem.options & AnnotationTool.TextOption) === 0
    // The panels keep the last document while they are torn down, so closing the last tab
    // never hands them a null document mid-teardown.
    property var panelDocument: null
    // What Copy, Save, Export, Hooks and OCR act on: the previewed history file in viewer
    // mode, otherwise the active tab.
    readonly property bool subjectAvailable: !SpectacleCore.videoMode
        && (SpectacleCore.viewerSubjectIsHistory || SpectacleCore.currentSession !== null)
    // Used in ViewerWindow::setMode()
    readonly property real minimumWidth: header.leftPadding + header.rightPadding + headerRow.minimumWidth
    readonly property real minimumHeight: header.implicitHeight + tabRow.height + footer.implicitHeight + Kirigami.Units.gridUnit * 8
    // Message dialogs take this width each time they open. A width bound to the window
    // while the dialog is closed makes the style's implicit size bindings loop.
    readonly property real messageDialogWidth: Math.max(Kirigami.Units.gridUnit * 12,
                                                        Math.min(width - Kirigami.Units.largeSpacing * 2, Kirigami.Units.gridUnit * 24))

    function clamp(value, minimum, maximum) {
        return Math.max(minimum, Math.min(value, maximum));
    }

    function sessionIndex(session) {
        for (let i = 0; i < tabRepeater.count; ++i) {
            if (tabRepeater.itemAt(i)?.session === session)
                return i;
        }
        return -1;
    }

    function requestClose(session) {
        if (session.dirty) {
            closeDialog.session = session;
            closeDialog.open();
        } else {
            SpectacleCore.closeSession(sessionIndex(session));
        }
    }

    function requestImageInsert(url, center) {
        imageInsertProbe.originDocument = SpectacleCore.annotationDocument;
        imageInsertProbe.pendingUrl = url;
        imageInsertProbe.pendingCenter = center;
        imageInsertProbe.source = "";
        imageInsertProbe.source = url;
    }

    // An insert lands only in the document it was requested for, and only while that
    // document is being edited.
    function imageInsertLive() {
        return imageInsertProbe.originDocument !== null
            && imageInsertProbe.originDocument === SpectacleCore.annotationDocument
            && root.editorActive;
    }

    // Dropped for good, even while the image is still loading: returning to the tab or to
    // edit mode must not bring the request back.
    function cancelImageInsert() {
        imageInsertProbe.originDocument = null;
        imageInsertProbe.source = "";
        imageInsertChoiceDialog.close();
    }

    onEditorActiveChanged: {
        if (!editorActive && imageInsertProbe.originDocument !== null)
            cancelImageInsert();
    }

    function completeImageInsert(resizeCanvas) {
        const document = SpectacleCore.annotationDocument;
        if (!imageInsertLive()) {
            imageInsertProbe.source = "";
            return;
        }

        const width = imageInsertProbe.sourceSize.width;
        const height = imageInsertProbe.sourceSize.height;
        if (resizeCanvas) {
            const canvas = document.canvasRect;
            document.resizeCanvas(Qt.rect(canvas.x, canvas.y, width, height));
            const center = Qt.point(canvas.x + width / 2, canvas.y + height / 2);
            SpectacleCore.insertImage(imageInsertProbe.pendingUrl, center,
                                      Qt.size(width / 0.8, height / 0.8));
        } else {
            SpectacleCore.insertImage(imageInsertProbe.pendingUrl,
                                      imageInsertProbe.pendingCenter,
                                      Qt.size(width / 0.8, height / 0.8));
        }
        imageInsertProbe.originDocument = null;
        imageInsertProbe.source = "";
    }

    Behavior on editReveal {
        NumberAnimation {
            duration: Kirigami.Units.longDuration
            easing.type: Easing.OutCubic
        }
    }

    Binding {
        target: root
        property: "panelDocument"
        value: SpectacleCore.annotationDocument
        when: SpectacleCore.annotationDocument !== null
        restoreMode: Binding.RestoreNone
    }

    focus: true
    LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
    LayoutMirroring.childrenInherit: true

    // An image file dropped anywhere opens as a tab. The canvas in edit mode has its own
    // drop area above this one, which inserts or embeds instead.
    DropArea {
        parent: root
        anchors.fill: parent
        z: -1
        keys: ["text/uri-list"]
        onEntered: (drag) => {
            // Drags this window started itself (a thumbnail, the preview) have nothing to open.
            if (drag.source === contextWindow)
                drag.accepted = false;
            else
                drag.accept(Qt.CopyAction);
        }
        onDropped: (drop) => {
            if (drop.source === contextWindow)
                return;
            drop.accept(Qt.CopyAction);
            for (const url of drop.urls)
                SpectacleCore.openImage(url);
        }
    }

    // Needed for scrolling via keyboard input
    Keys.priority: Keys.AfterItem
    Keys.enabled: root.editorActive
    Keys.forwardTo: contentLoader.item ? [contentLoader.item] : []

    Dialogs.FileDialog {
        id: openDialog

        title: i18nc("@title:window", "Open Image")
        fileMode: Dialogs.FileDialog.OpenFile
        nameFilters: [i18nc("@item:inlistbox", "Images (*.png *.jpg *.jpeg *.webp *.bmp *.gif *.tif *.tiff)"), i18nc("@item:inlistbox", "All Files (*)")]
        onAccepted: SpectacleCore.openImage(selectedFile)
    }

    Dialogs.FileDialog {
        id: insertImageDialog

        property var originDocument: null

        title: i18nc("@title:window", "Insert Image")
        fileMode: Dialogs.FileDialog.OpenFile
        nameFilters: [i18nc("@item:inlistbox", "Images (*.png *.jpg *.jpeg *.webp *.bmp *.gif *.tif *.tiff)"), i18nc("@item:inlistbox", "All Files (*)")]
        onAccepted: {
            if (originDocument && originDocument === SpectacleCore.annotationDocument && root.zoomView)
                root.zoomView.insertImage(selectedFile);
        }
    }

    Image {
        id: imageInsertProbe

        property var originDocument: null
        property url pendingUrl
        property point pendingCenter

        visible: false
        asynchronous: true
        onStatusChanged: {
            if (status === Image.Ready) {
                // A load that finishes after its tab lost focus asks nothing of the new one.
                if (root.imageInsertLive())
                    imageInsertChoiceDialog.open();
                else
                    source = "";
            } else if (status === Image.Error) {
                if (root.imageInsertLive() && root.zoomView)
                    SpectacleCore.insertImage(pendingUrl, pendingCenter, root.zoomView.visibleDocumentSize());
                source = "";
            }
        }
    }

    QQC.Dialog {
        id: imageInsertChoiceDialog

        title: i18nc("@title:window", "Insert Image")
        modal: true
        anchors.centerIn: parent
        width: Kirigami.Units.gridUnit * 20
        standardButtons: QQC.Dialog.Yes | QQC.Dialog.No
        onAboutToShow: width = root.messageDialogWidth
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

        property var originDocument: null

        title: i18nc("@title:window", "Embed Image")
        fileMode: Dialogs.FileDialog.OpenFile
        nameFilters: [i18nc("@item:inlistbox", "Images (*.png *.jpg *.jpeg *.webp *.bmp *.gif *.tif *.tiff)"), i18nc("@item:inlistbox", "All Files (*)")]
        onAccepted: {
            if (originDocument && originDocument === SpectacleCore.annotationDocument && root.zoomView)
                root.zoomView.embedImageFile(selectedFile);
        }
    }

    Dialogs.ColorDialog {
        id: canvasColorDialog

        title: i18nc("@title:window", "Canvas Background")
        onAccepted: newCanvasDialog.canvasBackground = selectedColor
    }

    QQC.Dialog {
        id: newCanvasDialog

        // Edits only become the new defaults when a canvas is actually created.
        property color canvasBackground: Settings.blankCanvasColor

        title: i18nc("@title:window", "New Image Tab")
        modal: true
        anchors.centerIn: parent
        standardButtons: QQC.Dialog.Ok | QQC.Dialog.Cancel
        onAboutToShow: {
            canvasWidth.value = Settings.blankCanvasWidth;
            canvasHeight.value = Settings.blankCanvasHeight;
            canvasBackground = Settings.blankCanvasColor;
        }
        onAccepted: SpectacleCore.createBlankCanvas(canvasWidth.value, canvasHeight.value, canvasBackground)

        contentItem: GridLayout {
            columns: 2

            QQC.Label {
                text: i18nc("@label", "Width:")
            }

            QQC.SpinBox {
                id: canvasWidth

                from: 1
                to: 32768
                editable: true
            }

            QQC.Label {
                text: i18nc("@label", "Height:")
            }

            QQC.SpinBox {
                id: canvasHeight

                from: 1
                to: 32768
                editable: true
            }

            QQC.Label {
                text: i18nc("@label", "Background:")
            }

            QQC.Button {
                text: newCanvasDialog.canvasBackground
                onClicked: {
                    // The picker keeps the last colour it returned; start it from this dialog's.
                    canvasColorDialog.selectedColor = newCanvasDialog.canvasBackground;
                    canvasColorDialog.open();
                }

                background: Rectangle {
                    color: newCanvasDialog.canvasBackground
                    border.color: parent.palette.mid
                    radius: Kirigami.Units.smallSpacing
                }
            }
        }
    }

    QQC.Dialog {
        id: canvasSizeDialog

        property var targetDocument: null

        title: i18nc("@title:window", "Canvas Size")
        modal: true
        anchors.centerIn: parent
        standardButtons: QQC.Dialog.Ok | QQC.Dialog.Cancel
        onAboutToShow: {
            targetDocument = SpectacleCore.annotationDocument;
            const canvas = targetDocument.canvasRect;
            resizedCanvasWidth.value = Math.round(canvas.width);
            resizedCanvasHeight.value = Math.round(canvas.height);
        }
        onAccepted: {
            const document = targetDocument;
            if (!document || document !== SpectacleCore.annotationDocument)
                return;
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

        // Layer ids belong to one document, so the request keeps the document that made it.
        property var targetDocument: null
        property var layerId

        title: i18nc("@title:window", "Rasterize Layer")
        modal: true
        anchors.centerIn: parent
        width: Kirigami.Units.gridUnit * 20
        standardButtons: QQC.Dialog.Yes | QQC.Dialog.No
        onAboutToShow: width = root.messageDialogWidth
        onOpened: standardButton(QQC.Dialog.Yes).forceActiveFocus()
        onAccepted: {
            if (targetDocument && targetDocument === root.sessionDocument)
                targetDocument.rasterizeLayer(layerId);
        }

        contentItem: QQC.Label {
            text: i18nc("@info", "This is not a raster layer. Rasterize it?")
            wrapMode: Text.Wrap
        }
    }

    // The tab's own document, never a capture still waiting in the overlay: the overlay
    // answers its own document's questions.
    readonly property var sessionDocument: SpectacleCore.currentSession ? SpectacleCore.currentSession.document : null

    Connections {
        target: root.sessionDocument

        function onRasterizeRequired(id) {
            rasterizeDialog.targetDocument = root.sessionDocument;
            rasterizeDialog.layerId = id;
            rasterizeDialog.open();
        }

        function onPaintRejected(id, reason) {
            let text;
            switch (reason) {
            case AnnotationDocument.LayerHidden:
                text = i18nc("@info", "This layer is hidden. Show it to paint on it.");
                break;
            case AnnotationDocument.LayerContentLocked:
                text = i18nc("@info", "This layer's content is locked. Unlock it to paint on it.");
                break;
            case AnnotationDocument.NoRasterLayer:
                text = i18nc("@info", "There is no paint layer to erase.");
                break;
            default:
                text = i18nc("@info", "This layer cannot be painted on.");
                break;
            }
            InlineMessageModel.push(InlineMessageModel.Warning, text);
        }
    }

    Connections {
        target: SpectacleCore

        // A question about one document must not stay open over another.
        function onCurrentSessionChanged() {
            const document = root.sessionDocument;
            if (rasterizeDialog.visible && rasterizeDialog.targetDocument !== document)
                rasterizeDialog.close();
            if (canvasSizeDialog.visible && canvasSizeDialog.targetDocument !== document)
                canvasSizeDialog.close();
            if (imageInsertProbe.originDocument !== null && imageInsertProbe.originDocument !== document)
                root.cancelImageInsert();
        }
    }

    QQC.Dialog {
        id: closeDialog

        property var session: null

        title: i18nc("@title:window", "Save Changes?")
        modal: true
        anchors.centerIn: parent
        width: Kirigami.Units.gridUnit * 20
        onAboutToShow: width = root.messageDialogWidth
        onClosed: session = null

        contentItem: QQC.Label {
            text: closeDialog.session
                ? i18nc("@info %1 is a tab title", "%1 has unsaved changes.", closeDialog.session.title)
                : ""
            wrapMode: Text.Wrap
        }

        footer: QQC.DialogButtonBox {
            standardButtons: QQC.DialogButtonBox.Save | QQC.DialogButtonBox.Discard | QQC.DialogButtonBox.Cancel
            onClicked: (button) => {
                const session = closeDialog.session;
                const index = root.sessionIndex(session);
                if (index >= 0 && button === standardButton(QQC.DialogButtonBox.Save)) {
                    // Saving exports what the editor shows, so the tab being closed has to
                    // be the edited one, with any open transform made permanent first.
                    SpectacleCore.historyVisible = false;
                    if (session.document.transformActive)
                        session.document.commitSelectionTransform();
                    SpectacleCore.saveAndCloseSession(index);
                } else if (index >= 0 && button === standardButton(QQC.DialogButtonBox.Discard)) {
                    SpectacleCore.closeSession(index, true);
                }
                closeDialog.close();
            }
        }
    }

    // Tabs sit directly under the global bar in both modes, with "+" right after the last tab.
    Item {
        id: tabRow

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        visible: !SpectacleCore.videoMode
        height: visible ? Math.max(documentTabs.implicitHeight, newTabButton.implicitHeight) : 0

        QQC.TabBar {
            id: documentTabs

            anchors.left: parent.left
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            width: Math.min(contentWidth, tabRow.width - newTabButton.width)

            Repeater {
                id: tabRepeater

                model: SpectacleCore.documents

                QQC.TabButton {
                    id: tabButton

                    required property int index
                    required property var session
                    required property string title
                    required property bool dirty

                    text: (dirty ? "*" : "") + title
                    // Content-sized so several tabs read as tabs instead of one stretched strip.
                    width: Math.min(implicitWidth, Kirigami.Units.gridUnit * 14)
                    onClicked: SpectacleCore.currentSessionIndex = index

                    contentItem: RowLayout {
                        spacing: Kirigami.Units.smallSpacing

                        QQC.Label {
                            Layout.fillWidth: true
                            text: tabButton.text
                            elide: Text.ElideMiddle
                        }

                        QQC.ToolButton {
                            display: QQC.AbstractButton.IconOnly
                            icon.name: "tab-close"
                            text: i18nc("@action:button", "Close Tab")
                            onClicked: root.requestClose(tabButton.session)
                            QQC.ToolTip.text: text
                            QQC.ToolTip.visible: hovered
                            QQC.ToolTip.delay: Kirigami.Units.toolTipDelay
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

            anchors.left: documentTabs.right
            anchors.verticalCenter: parent.verticalCenter
            display: QQC.AbstractButton.IconOnly
            icon.name: "list-add"
            text: i18nc("@action:button", "New Image Tab")
            onClicked: newCanvasDialog.open()
            QQC.ToolTip.text: text
            QQC.ToolTip.visible: hovered
            QQC.ToolTip.delay: Kirigami.Units.toolTipDelay
        }

        Kirigami.Separator {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
        }
    }

    // The tool rail slides in from the left edge.
    Item {
        id: rail

        // The rail's width is remembered once its tools exist, so the right column can
        // budget for it the same way in both modes.
        property real fullWidth: 0

        anchors.left: parent.left
        anchors.top: tabRow.bottom
        anchors.bottom: footer.top
        width: railPane.implicitWidth * root.editReveal
        visible: width > 0
        clip: true

        Binding on fullWidth {
            when: railLoader.status === Loader.Ready
            value: railPane.implicitWidth
            restoreMode: Binding.RestoreNone
        }

        QQC.Pane {
            id: railPane

            anchors.right: parent.right
            anchors.top: parent.top
            anchors.bottom: parent.bottom
            width: implicitWidth
            padding: Kirigami.Units.smallSpacing

            // Short windows scroll the rail instead of cutting off its last tools.
            contentItem: Flickable {
                id: railFlickable

                implicitWidth: railLoader.implicitWidth
                contentWidth: width
                contentHeight: railLoader.implicitHeight
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                interactive: contentHeight > height

                QQC.ScrollBar.vertical: QQC.ScrollBar {
                    policy: railFlickable.interactive ? QQC.ScrollBar.AsNeeded : QQC.ScrollBar.AlwaysOff
                }

                Loader {
                    id: railLoader

                    active: SpectacleCore.annotationDocument !== null && root.editReveal > 0

                    sourceComponent: AnnotationsToolBarContents {
                        displayMode: QQC.AbstractButton.IconOnly
                        flow: Grid.TopToBottom
                        showUndoRedo: false
                    }
                }
            }
        }
    }

    Kirigami.Separator {
        id: railSeparator

        visible: rail.visible
        anchors.left: rail.right
        anchors.top: tabRow.bottom
        anchors.bottom: footer.top
    }

    // The editor bar slides down from the tab bar, over the canvas column only.
    Item {
        id: editorBarSlot

        anchors.left: railSeparator.right
        anchors.right: rightColumnSeparator.left
        anchors.top: tabRow.bottom
        height: editorBar.implicitHeight * root.editReveal
        visible: height > 0
        clip: true

        QQC.ToolBar {
            id: editorBar

            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom

            contentItem: Kirigami.ActionToolBar {
                actions: [
                    Kirigami.Action {
                        text: i18nc("@action:button", "Insert Image")
                        icon.name: "document-import"
                        enabled: root.canInsert
                        onTriggered: {
                            insertImageDialog.originDocument = SpectacleCore.annotationDocument;
                            insertImageDialog.open();
                        }
                    },
                    Kirigami.Action {
                        text: i18nc("@action:button", "Paste Image")
                        icon.name: "edit-paste"
                        tooltip: i18nc("@info:tooltip", "Paste an image from the clipboard as a new layer (Ctrl+V)")
                        enabled: root.canInsert
                        onTriggered: root.zoomView.pasteImage()
                    },
                    Kirigami.Action {
                        text: i18nc("@action:button", "Embed Image")
                        icon.name: "insert-image"
                        enabled: root.canInsert
                        onTriggered: {
                            embedImageDialog.originDocument = SpectacleCore.annotationDocument;
                            embedImageDialog.open();
                        }
                    },
                    Kirigami.Action {
                        text: i18nc("@action:button", "Paste Embedded")
                        icon.name: "edit-paste"
                        tooltip: i18nc("@info:tooltip", "Paste an image from the clipboard into the current layer (Ctrl+Shift+V)")
                        enabled: root.canInsert
                        onTriggered: root.zoomView.pasteEmbedded()
                    },
                    Kirigami.Action {
                        separator: true
                    },
                    Kirigami.Action {
                        text: i18nc("@action:button", "New Image Tab")
                        icon.name: "tab-new"
                        onTriggered: newCanvasDialog.open()
                    },
                    Kirigami.Action {
                        separator: true
                    },
                    Kirigami.Action {
                        text: i18nc("@action:button", "Undo")
                        icon.name: "edit-undo"
                        displayHint: Kirigami.DisplayHint.IconOnly
                        enabled: root.editorActive && SpectacleCore.annotationDocument.undoStackDepth > 0
                        onTriggered: SpectacleCore.annotationDocument.undo()
                    },
                    Kirigami.Action {
                        text: i18nc("@action:button", "Redo")
                        icon.name: "edit-redo"
                        displayHint: Kirigami.DisplayHint.IconOnly
                        enabled: root.editorActive && SpectacleCore.annotationDocument.redoStackDepth > 0
                        onTriggered: SpectacleCore.annotationDocument.redo()
                    }
                ]
            }
        }
    }

    InlineMessageList {
        id: inlineMessageList

        anchors.left: railSeparator.right
        anchors.right: rightColumnSeparator.left
        anchors.top: editorBarSlot.bottom
    }

    Kirigami.Separator {
        id: rightColumnSeparator

        visible: rightColumn.visible
        anchors.right: rightColumn.left
        anchors.top: tabRow.bottom
        anchors.bottom: footer.top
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
                rightColumn.panelWidth = root.clamp(proposed, rightColumn.minimumWidth, rightColumn.maximumWidth);
            }
        }

        // A grip so the edge reads as draggable instead of looking like a plain rule.
        Rectangle {
            anchors.centerIn: parent
            width: Kirigami.Units.smallSpacing
            height: Kirigami.Units.gridUnit * 3
            radius: width / 2
            color: columnGrip.containsMouse || columnGrip.pressed ? palette.highlight : palette.mid
            opacity: columnGrip.containsMouse || columnGrip.pressed ? 1 : 0.6
        }
    }

    // History grid on top, then tool properties and layers. The column's width does not
    // depend on the mode, so the grid never reflows; edit mode only makes it shorter.
    Item {
        id: rightColumn

        // Preferences set by dragging; the live sizes below are always clamped to fit.
        property real panelWidth: Kirigami.Units.gridUnit * 22
        property real propertiesHeight: 0
        property real layersHeight: 0

        readonly property real availableWidth: root.width - rail.fullWidth - railSeparator.width - rightColumnSeparator.width
        readonly property real minimumWidth: Math.min(Kirigami.Units.gridUnit * 14, availableWidth / 2)
        readonly property real maximumWidth: Math.max(minimumWidth, availableWidth - Kirigami.Units.gridUnit * 6)

        readonly property real gripHeight: Kirigami.Units.gridUnit
        readonly property real historyMinimumHeight: Kirigami.Units.gridUnit * 6
        readonly property real panelSpace: Math.max(0, height - historyMinimumHeight - gripHeight * (root.layersVisible ? 2 : 1) - layersRestore.implicitHeight * (root.layersVisible ? 0 : 1))
        readonly property real minimumPanelHeight: Math.min(Kirigami.Units.gridUnit * 4, panelSpace / 2)
        readonly property real layersExpanded: root.layersVisible
            ? root.clamp(layersHeight > 0 ? layersHeight : Math.max(Kirigami.Units.gridUnit * 13, height * 0.38),
                         minimumPanelHeight, panelSpace - minimumPanelHeight)
            : 0
        readonly property real propertiesExpanded: root.clamp(propertiesHeight > 0 ? propertiesHeight : Math.min(height * 0.32, Kirigami.Units.gridUnit * 15),
                                                              minimumPanelHeight, panelSpace - layersExpanded)

        // A grab bar that resizes the panel below it by dragging. It reports how far the
        // pointer moved from its centre; the column turns that into a clamped height.
        component PanelGrip: Item {
            id: grip

            signal dragged(real delta)

            anchors.left: parent.left
            anchors.right: parent.right
            visible: height > 0
            clip: true
            z: 2

            Rectangle {
                anchors.centerIn: parent
                width: Kirigami.Units.gridUnit * 3
                height: Math.max(2, Kirigami.Units.smallSpacing / 2)
                radius: height
                color: gripArea.pressed || gripArea.containsMouse ? palette.highlight : palette.mid
            }

            MouseArea {
                id: gripArea

                anchors.fill: parent
                cursorShape: Qt.SizeVerCursor
                hoverEnabled: true
                onPositionChanged: (mouse) => {
                    if (pressed)
                        grip.dragged(mouse.y - height / 2);
                }
            }
        }

        // A panel narrower than its controls scrolls sideways instead of cutting them off.
        // Only the scroll bar scrolls, so drags inside the panel stay with the panel.
        component PanelFrame: Flickable {
            id: frame

            property alias sourceComponent: panelLoader.sourceComponent
            property alias active: panelLoader.active

            clip: true
            interactive: false
            // The panels pin their implicit width, so their real need is their content's.
            readonly property real neededWidth: panelLoader.item
                ? Math.max(panelLoader.item.implicitWidth,
                           (panelLoader.item.implicitContentWidth ?? 0) + (panelLoader.item.leftPadding ?? 0) + (panelLoader.item.rightPadding ?? 0))
                : 0
            contentWidth: Math.max(width, neededWidth)
            contentHeight: height

            QQC.ScrollBar.horizontal: QQC.ScrollBar {
                id: frameScrollBar
                policy: frame.contentWidth > frame.width ? QQC.ScrollBar.AlwaysOn : QQC.ScrollBar.AlwaysOff
                // The style draws the handle in palette.mid, which vanishes into dark panels;
                // this bar is the only way to reach the hidden controls, so it must show.
                palette.mid: Kirigami.Theme.disabledTextColor
            }

            Loader {
                id: panelLoader

                width: frame.contentWidth
                // The scroll bar gets its own strip rather than covering the bottom buttons.
                height: frame.height - (frameScrollBar.policy === QQC.ScrollBar.AlwaysOn ? frameScrollBar.height : 0)
            }
        }

        visible: !SpectacleCore.videoMode
        width: visible ? root.clamp(panelWidth, minimumWidth, maximumWidth) : 0
        anchors.right: parent.right
        anchors.top: tabRow.bottom
        anchors.bottom: footer.top
        clip: true

        HistoryView {
            id: historyPanel

            editing: root.editorActive
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.bottom: propertiesGrip.top
        }

        PanelGrip {
            id: propertiesGrip

            // 0 means "never dragged", so a drag bottoms out at the minimum, not at 0.
            onDragged: (delta) => rightColumn.propertiesHeight = Math.max(rightColumn.minimumPanelHeight, 1, rightColumn.propertiesExpanded - delta)
            height: rightColumn.gripHeight * root.editReveal
            anchors.bottom: propertiesSlot.top
        }

        // Each panel slides up from the bottom: the slot grows upwards and the panel
        // rides on its top edge.
        Item {
            id: propertiesSlot

            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: layersGrip.top
            height: rightColumn.propertiesExpanded * root.editReveal
            visible: height > 0
            clip: true

            PanelFrame {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                height: rightColumn.propertiesExpanded
                active: SpectacleCore.annotationDocument !== null && root.editReveal > 0

                sourceComponent: ToolPropertiesPanel {
                    document: root.panelDocument
                }
            }
        }

        PanelGrip {
            id: layersGrip

            onDragged: (delta) => rightColumn.layersHeight = Math.max(rightColumn.minimumPanelHeight, 1, rightColumn.layersExpanded - delta)
            height: root.layersVisible ? rightColumn.gripHeight * root.editReveal : 0
            anchors.bottom: layersSlot.top
        }

        Item {
            id: layersSlot

            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: layersRestore.top
            height: rightColumn.layersExpanded * root.editReveal
            visible: height > 0
            clip: true

            PanelFrame {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                height: rightColumn.layersExpanded
                active: SpectacleCore.annotationDocument !== null && root.editReveal > 0 && root.layersVisible

                sourceComponent: LayerPanel {
                    document: root.panelDocument
                    onCloseRequested: root.layersVisible = false
                }
            }
        }

        // A closed layers panel leaves this in its place, so it can always come back.
        QQC.ToolButton {
            id: layersRestore

            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            height: root.layersVisible ? 0 : implicitHeight * root.editReveal
            visible: height > 0
            clip: true
            icon.name: "layer-visible-on"
            text: i18nc("@action:button", "Show Layers")
            onClicked: root.layersVisible = true
        }
    }

    Loader {
        id: contentLoader

        anchors {
            left: railSeparator.right
            right: rightColumnSeparator.left
            top: inlineMessageList.bottom
            bottom: footer.top
        }

        // Viewer mode never shows the editor: its read-only preview holds only the image.
        sourceComponent: SpectacleCore.videoMode ? recordingViewComponent
            : root.editorActive ? screenshotViewComponent
            : root.subjectAvailable ? previewComponent
            : emptyComponent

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

        Component {
            id: previewComponent

            ViewerPreview {
            }
        }

        Component {
            id: emptyComponent

            Item {
                Kirigami.PlaceholderMessage {
                    anchors.centerIn: parent
                    width: Math.max(0, parent.width - Kirigami.Units.largeSpacing * 4)
                    icon.name: "spectacular"
                    text: i18nc("@info", "No image open")
                    explanation: i18nc("@info", "Take a screenshot, open an image, or pick one from the history.")
                }
            }
        }
    }

    // Image facts and zoom in both modes; edit mode adds canvas controls.
    QQC.ToolBar {
        id: footer

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        position: QQC.ToolBar.Footer
        visible: !SpectacleCore.videoMode
        height: visible ? implicitHeight : 0

        // Narrow windows drop the button and zoom labels so the zoom field stays inside.
        readonly property bool compact: width < Kirigami.Units.gridUnit * 30

        contentItem: RowLayout {
            spacing: Kirigami.Units.mediumSpacing

            // A tool button: the compact form is icon-sized, so the zoom field keeps its room.
            QQC.ToolButton {
                visible: root.editorActive
                display: footer.compact ? QQC.AbstractButton.IconOnly : QQC.AbstractButton.TextBesideIcon
                text: i18nc("@action:button", "Canvas Size")
                icon.name: "transform-scale"
                onClicked: canvasSizeDialog.open()
                QQC.ToolTip.text: text
                QQC.ToolTip.visible: footer.compact && hovered
                QQC.ToolTip.delay: Kirigami.Units.toolTipDelay
            }

            QQC.Label {
                readonly property size pixels: root.editorActive
                    ? Qt.size(SpectacleCore.annotationDocument.canvasRect.width, SpectacleCore.annotationDocument.canvasRect.height)
                    : contentLoader.item?.subjectSize ?? Qt.size(0, 0)

                visible: pixels.width > 0
                text: i18nc("@info:status image size in pixels", "%1 × %2 px",
                            Math.round(pixels.width), Math.round(pixels.height))
                color: Kirigami.Theme.disabledTextColor
                // Status text gives way first, so the zoom field is never cut off.
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                Layout.maximumWidth: implicitWidth
                elide: Text.ElideRight
            }

            QQC.Label {
                readonly property int layers: SpectacleCore.annotationDocument
                    ? SpectacleCore.annotationDocument.layerCount
                    : 0

                visible: root.editorActive && layers > 0
                text: i18ncp("@info:status", "%1 layer", "%1 layers", layers)
                color: Kirigami.Theme.disabledTextColor
                Layout.fillWidth: true
                Layout.minimumWidth: 0
                Layout.maximumWidth: implicitWidth
                elide: Text.ElideRight
            }

            Item {
                Layout.fillWidth: true
            }

            QQC.Label {
                visible: root.zoomView !== null && !footer.compact
                text: i18n("Zoom:")
            }

            QQC.SpinBox {
                id: zoomEditor

                visible: root.zoomView !== null
                Layout.minimumWidth: implicitWidth
                from: root.zoomView ? Math.max(1, Math.floor(root.zoomView.minZoom * 100)) : 1
                to: root.zoomView ? Math.ceil(root.zoomView.maxZoom * 100) : 100
                stepSize: 5
                value: root.zoomView ? root.zoomView.currentZoom * 100 : 100
                editable: true
                textFromValue: (value, locale) => {
                    return Number(Math.round(value)).toLocaleString(locale, 'f', 0) + locale.percent;
                }
                valueFromText: (text, locale) => {
                    return Number.fromLocaleString(locale, text.replace(/\D/g, ''));
                }
                QQC.ToolTip.text: i18n("Image Zoom")
                QQC.ToolTip.visible: hovered
                QQC.ToolTip.delay: Kirigami.Units.toolTipDelay
                onValueModified: root.zoomView.zoomToPercent(Math.round(value) / 100)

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

    Shortcut {
        enabled: root.zoomView !== null
        sequences: [StandardKey.ZoomIn]
        onActivated: root.zoomView.zoomIn()
    }

    Shortcut {
        enabled: root.zoomView !== null
        sequences: [StandardKey.ZoomOut]
        onActivated: root.zoomView.zoomOut()
    }

    // Action shortcuts would stop working while their buttons sit in an overflow menu or in
    // the collapsed editor bar, so the paste keys are bound here.
    Shortcut {
        enabled: root.canInsert
        sequences: [StandardKey.Paste]
        onActivated: root.zoomView.pasteImage()
    }

    Shortcut {
        enabled: root.canInsert
        sequences: ["Ctrl+Shift+V"]
        onActivated: root.zoomView.pasteEmbedded()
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

    // The plain arrows step through the history while the viewer shows an image. Text
    // fields that have focus and open menus keep their arrows.
    readonly property bool arrowsStepHistory: !root.editorActive && root.subjectAvailable
        && !historyPanel.menuOpen && !appMenu.visible

    Shortcut {
        enabled: root.arrowsStepHistory
        sequences: ["Left"]
        onActivated: SpectacleCore.stepViewerSubject(-1)
    }

    Shortcut {
        enabled: root.arrowsStepHistory
        sequences: ["Right"]
        onActivated: SpectacleCore.stepViewerSubject(1)
    }

    // FIXME: This shortcut only exists here because spectacle interprets "Ctrl+Shift+,"
    // as "Ctrl+Shift+<" for some reason unless we use a QML Shortcut.
    Shortcut {
        sequences: [StandardKey.Preferences]
        onActivated: contextWindow.showPreferencesDialog()
    }

    header: QQC.ToolBar {
        id: header

        contentItem: RowLayout {
            id: headerRow

            // Everything except the action bar keeps its size; the action bar gets what is
            // left and collapses to icons, then into its overflow menu.
            readonly property real controlsWidth: (modeButton.visible ? modeSeparator.implicitWidth + modeButton.implicitWidth : 0)
                + appMenuButton.implicitWidth + spacing * 5
            readonly property real fixedWidth: captureButton.implicitWidth + controlsWidth
            // The window manager needs the compact size even while the capture label is
            // visible. Kirigami's minimum covers overflow alone; keep one icon for Hooks.
            readonly property real minimumWidth: captureButton.compactWidth + controlsWidth
                + actionBar.Layout.minimumWidth + appMenuButton.implicitWidth + spacing

            spacing: Kirigami.Units.smallSpacing

            CaptureSplitButton {
                id: captureButton

                compact: root.width < Kirigami.Units.gridUnit * 36
                onCaptureRequested: (recording, captureMode, recordingMode) => {
                    if (recording)
                        SpectacleCore.startRecording(recordingMode);
                    else
                        SpectacleCore.takeNewScreenshot(captureMode);
                }
            }

            Kirigami.ActionToolBar {
                id: actionBar

                Layout.fillWidth: false
                Layout.preferredWidth: Math.max(Layout.minimumWidth, Math.min(maximumContentWidth, headerRow.width - headerRow.fixedWidth))

                actions: [
                    CopyImageAction {
                        enabled: root.subjectAvailable
                    },
                    Kirigami.Action {
                        text: i18nc("@action:button", "Open")
                        icon.name: "document-open"
                        onTriggered: openDialog.open()
                    },
                    SaveAction {
                        enabled: root.subjectAvailable
                    },
                    SaveAsAction {
                        enabled: SpectacleCore.videoMode ? recordingDone : root.subjectAvailable
                    },
                    Kirigami.Action {
                        // FIXME: make export menu actually work with videos
                        enabled: root.subjectAvailable
                        icon.name: "document-share"
                        text: i18nc("@action", "Export")
                        onTriggered: (source) => ExportMenu.popup(source && source.mapToGlobal ? source : actionBar)
                    },
                    Kirigami.Action {
                        // Always on the bar, even with no hooks: its menu also opens the hook settings.
                        displayHint: Kirigami.DisplayHint.KeepVisible
                        icon.name: "system-run"
                        text: i18nc("@action", "Hooks")
                        onTriggered: (source) => HooksMenu.popup(source && source.mapToGlobal ? source : actionBar)
                    },
                    OcrAction {
                        enabled: root.subjectAvailable && SpectacleCore.ocrAvailable && SpectacleCore.ocrStatus !== 1
                    }
                ]
            }

            QQC.ToolSeparator {
                id: modeSeparator

                visible: modeButton.visible
            }

            // The mode switch is not a peer of the actions beside it: it always keeps its
            // text and carries more weight.
            QQC.Button {
                id: modeButton

                visible: !SpectacleCore.videoMode
                text: i18nc("@action:button", "Edit Mode")
                icon.name: "document-edit"
                font.bold: true
                checkable: true
                checked: root.editorActive
                enabled: root.editorActive || root.subjectAvailable
                onClicked: {
                    if (root.editorActive) {
                        // Viewer mode cannot commit or cancel, so a transform in progress is
                        // kept as the user sees it.
                        const document = SpectacleCore.annotationDocument;
                        if (document.transformActive)
                            document.commitSelectionTransform();
                        SpectacleCore.historyVisible = true;
                    } else if (SpectacleCore.viewerSubjectIsHistory) {
                        // A previewed library file opens as a tab, or activates the tab that has it.
                        const history = SpectacleCore.history;
                        if (history.currentUrl.toString() === SpectacleCore.viewerSubjectUrl.toString())
                            history.openInTab(history.currentIndex);
                        else
                            SpectacleCore.openImage(SpectacleCore.viewerSubjectUrl);
                    } else {
                        SpectacleCore.historyVisible = false;
                    }
                    // The click toggled `checked`; it always mirrors the actual mode.
                    checked = Qt.binding(() => root.editorActive);
                }
            }

            Item {
                Layout.fillWidth: true
            }

            QQC.ToolButton {
                id: appMenuButton

                display: QQC.AbstractButton.IconOnly
                icon.name: "application-menu"
                text: i18nc("@action:button", "Application Menu")
                down: pressed || appMenu.visible
                Accessible.role: Accessible.ButtonMenu
                QQC.ToolTip.text: text
                QQC.ToolTip.visible: hovered && !appMenu.visible
                QQC.ToolTip.delay: Kirigami.Units.toolTipDelay
                onPressed: appMenu.visible ? appMenu.close() : appMenu.popup(appMenuButton.width - appMenu.width, appMenuButton.height)

                QQC.Menu {
                    id: appMenu

                    // Pressing the button itself toggles the menu instead of closing and reopening it.
                    closePolicy: QQC.Popup.CloseOnEscape | QQC.Popup.CloseOnPressOutsideParent
                    // A Menu does not grow to its widest entry by itself.
                    width: {
                        let widest = 0;
                        for (let i = 0; i < count; ++i)
                            widest = Math.max(widest, itemAt(i)?.implicitWidth ?? 0);
                        return widest + leftPadding + rightPadding;
                    }

                    QQC.MenuItem {
                        icon.name: "configure"
                        text: i18nc("@action:inmenu", "Configure Spectacular…")
                        onTriggered: contextWindow.showPreferencesDialog()
                    }

                    QQC.MenuItem {
                        icon.name: "configure-shortcuts"
                        text: i18nc("@action:inmenu", "Configure Keyboard Shortcuts…")
                        onTriggered: contextWindow.showShortcutsSettings()
                    }

                    QQC.MenuSeparator {}

                    QQC.MenuItem {
                        icon.name: "help-contents"
                        text: i18nc("@action:inmenu", "Spectacular Handbook")
                        onTriggered: contextWindow.showHelp()
                    }

                    QQC.MenuItem {
                        icon.name: "help-about"
                        text: i18nc("@action:inmenu", "About Spectacular")
                        onTriggered: contextWindow.showAboutDialog()
                    }
                }
            }
        }
    }
}
