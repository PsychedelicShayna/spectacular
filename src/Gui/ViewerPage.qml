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
    readonly property bool editorActive: !SpectacleCore.videoMode && !SpectacleCore.historyVisible && SpectacleCore.annotationDocument !== null
    // Used in ViewerWindow::setMode()
    readonly property real minimumWidth: Math.max(header.implicitWidth, annotationsToolBar.implicitWidth + separator.implicitWidth + footerLoader.implicitWidth, 480)
    readonly property real minimumHeight: header.implicitHeight + Math.max(annotationsToolBar.implicitHeight, footerLoader.implicitHeight)

    function requestClose(index, dirty) {
        if (dirty) {
            closeDialog.sessionIndex = index;
            closeDialog.open();
        } else {
            SpectacleCore.closeSession(index);
        }
    }

    focus: true
    LayoutMirroring.enabled: Qt.application.layoutDirection === Qt.RightToLeft
    LayoutMirroring.childrenInherit: true
    // Needed for scrolling via keyboard input
    Keys.priority: Keys.AfterItem
    Keys.enabled: root.editorActive
    Keys.forwardTo: contentLoader.item

    Dialogs.FileDialog {
        id: openDialog

        title: i18nc("@title:window", "Open Image")
        fileMode: Dialogs.FileDialog.OpenFile
        nameFilters: [i18nc("@item:inlistbox", "Images (*.png *.jpg *.jpeg *.webp *.bmp *.gif *.tif *.tiff)"), i18nc("@item:inlistbox", "All Files (*)")]
        onAccepted: SpectacleCore.openImage(selectedFile)
    }

    Dialogs.FileDialog {
        id: insertImageDialog

        title: i18nc("@title:window", "Insert Image")
        fileMode: Dialogs.FileDialog.OpenFile
        nameFilters: [i18nc("@item:inlistbox", "Images (*.png *.jpg *.jpeg *.webp *.bmp *.gif *.tif *.tiff)"), i18nc("@item:inlistbox", "All Files (*)")]
        onAccepted: contentLoader.item.insertImage(selectedFile)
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
        id: closeDialog

        property int sessionIndex: -1

        title: i18nc("@title:window", "Save Changes?")
        modal: true
        anchors.centerIn: parent
        width: Math.min(parent.width - Kirigami.Units.largeSpacing * 2, Kirigami.Units.gridUnit * 24)

        contentItem: QQC.Label {
            text: i18nc("@info", "This document has unsaved changes.")
            wrapMode: Text.Wrap
        }

        footer: QQC.DialogButtonBox {
            standardButtons: QQC.DialogButtonBox.Save | QQC.DialogButtonBox.Discard | QQC.DialogButtonBox.Cancel
            onClicked: (button) => {
                const standard = standardButton(button);
                if (standard === QQC.DialogButtonBox.Save)
                    SpectacleCore.saveAndCloseSession(closeDialog.sessionIndex);
                else if (standard === QQC.DialogButtonBox.Discard)
                    SpectacleCore.closeSession(closeDialog.sessionIndex, true);
                closeDialog.close();
            }
        }

    }

    QQC.TabBar {
        id: documentTabs

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        visible: root.editorActive && count > 0

        Repeater {
            model: SpectacleCore.documents

            QQC.TabButton {
                required property int index
                required property string title
                required property bool dirty

                text: (dirty ? qsTr("*") : "") + title
                onClicked: SpectacleCore.currentSessionIndex = index

                contentItem: RowLayout {
                    QQC.Label {
                        Layout.fillWidth: true
                        text: parent.parent.text
                        elide: Text.ElideMiddle
                    }

                    QQC.ToolButton {
                        text: qsTr("×")
                        display: QQC.AbstractButton.TextOnly
                        onClicked: root.requestClose(index, dirty)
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

    // Editor-only actions live in their own bar that slides down from the tab bar.
    QQC.ToolBar {
        id: editorToolBar

        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: documentTabs.bottom
        visible: opacity > 0
        opacity: root.editorActive ? 1 : 0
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
                display: root.compactHeader ? TtToolButton.IconOnly : TtToolButton.TextBesideIcon

                action: QQC.Action {
                    text: i18nc("@action:button", "Insert Image")
                    icon.name: "document-import"
                    shortcut: "I"
                    enabled: root.editorActive && (SpectacleCore.annotationDocument.selectedItem.options & AnnotationTool.TextOption) === 0
                    onTriggered: insertImageDialog.open()
                }

            }

            TtToolButton {
                display: root.compactHeader ? TtToolButton.IconOnly : TtToolButton.TextBesideIcon

                action: QQC.Action {
                    text: i18nc("@action:button", "Paste Image")
                    icon.name: "edit-paste"
                    shortcut: StandardKey.Paste
                    enabled: root.editorActive && (SpectacleCore.annotationDocument.selectedItem.options & AnnotationTool.TextOption) === 0
                    onTriggered: contentLoader.item.pasteImage()
                }

            }

            TtToolButton {
                display: root.compactHeader ? TtToolButton.IconOnly : TtToolButton.TextBesideIcon
                text: i18nc("@action:button", "New Image Tab")
                icon.name: "document-new"
                onClicked: newCanvasDialog.open()
            }

            TtToolButton {
                display: root.compactHeader ? TtToolButton.IconOnly : TtToolButton.TextBesideIcon

                action: QQC.Action {
                    text: i18nc("@action:button", "Layers")
                    icon.name: "view-list-details"
                    checkable: true
                    checked: root.layersVisible
                    onTriggered: root.layersVisible = checked
                }

            }

            UndoRedoGroup {
                buttonHeight: QmlUtils.iconTextButtonHeight
            }

        }

    }

    InlineMessageList {
        id: inlineMessageList

        // parent is contentItem
        anchors.left: annotationsToolBar.right
        anchors.right: parent.right
        anchors.top: documentTabs.bottom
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
                showNoneButton: true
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
        id: layerSeparator

        visible: layerPanel.visible
        anchors.right: layerPanel.left
        anchors.top: inlineMessageList.bottom
        anchors.bottom: parent.bottom

        // Widen the hit area so the edge can be grabbed to resize the panel.
        MouseArea {
            anchors.fill: parent
            anchors.leftMargin: -Kirigami.Units.smallSpacing
            anchors.rightMargin: -Kirigami.Units.smallSpacing
            cursorShape: Qt.SizeHorCursor
            onPositionChanged: (mouse) => {
                if (!pressed)
                    return;

                const proposed = layerPanel.width - mapToItem(root, mouse.x, mouse.y).x + layerSeparator.x;
                layerPanel.panelWidth = Math.max(layerPanel.minimumWidth, Math.min(proposed, root.width * 0.6));
            }
        }
    }

    Loader {
        id: layerPanel

        active: root.layersVisible && root.editorActive
        visible: active
        property real panelWidth: 0
        readonly property real minimumWidth: item ? item.implicitWidth : 0

        // A hidden panel must not keep reserving its column, or the viewer shows a dead gap.
        width: active ? Math.max(minimumWidth, panelWidth) : 0
        anchors.right: parent.right
        anchors.top: inlineMessageList.bottom
        anchors.bottom: parent.bottom

        sourceComponent: LayerPanel {
            document: SpectacleCore.annotationDocument
            onCloseRequested: root.layersVisible = false
        }

    }

    // parent is contentItem
    Loader {
        id: contentLoader

        sourceComponent: SpectacleCore.videoMode ? recordingViewComponent : SpectacleCore.historyVisible ? historyViewComponent : screenshotViewComponent

        anchors {
            left: footerLoader.left
            right: layerSeparator.left
            top: inlineMessageList.bottom
            bottom: footerLoader.top
        }

        Component {
            id: recordingViewComponent

            RecordingView {
            }

        }

        Component {
            id: historyViewComponent

            HistoryView {
            }

        }

        Component {
            id: screenshotViewComponent

            ScreenshotView {
            }

        }

    }

    Loader {
        id: footerLoader

        anchors.left: separator.right
        anchors.right: layerSeparator.left
        anchors.bottom: parent.bottom
        visible: root.editorActive
        active: visible

        // parent is contentItem
        sourceComponent: QQC.ToolBar {
            position: QQC.ToolBar.Footer
            contentHeight: QmlUtils.iconTextButtonHeight

            contentItem: RowLayout {
                spacing: Kirigami.Units.mediumSpacing

                AnimatedLoader {
                    id: loader

                    Layout.fillWidth: true
                    active: opacity > 0
                    visible: true
                    state: {
                        if (SpectacleCore.annotationDocument.tool.options !== AnnotationTool.NoOptions || (SpectacleCore.annotationDocument.tool.type === AnnotationTool.SelectTool && SpectacleCore.annotationDocument.selectedItem.options !== AnnotationTool.NoOptions))
                            return "active";
                        else
                            return "inactive";
                    }
                    source: "AnnotationOptionsToolBarContents.qml"
                }

                QQC.ToolSeparator {
                    Layout.fillHeight: true
                    visible: loader.implicitWidth + implicitWidth + zoomLabel.implicitWidth + zoomEditor.implicitWidth + parent.spacing * 3 >= parent.width
                }

                QQC.Label {
                    id: zoomLabel

                    text: i18n("Zoom:")
                }

                QQC.SpinBox {
                    id: zoomEditor

                    from: contentLoader.item.minZoom * 100
                    to: contentLoader.item.maxZoom * 100
                    stepSize: 25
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
        enabled: !SpectacleCore.videoMode && contentLoader.item !== null
        sequences: [StandardKey.ZoomIn]
        onActivated: contentLoader.item.zoomIn()
    }

    Shortcut {
        enabled: !SpectacleCore.videoMode && contentLoader.item !== null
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
                onCaptureRequested: (recording, recordingMode) => {
                    if (recording)
                        SpectacleCore.startRecording(recordingMode < 0 ? RecordingModeModel.Region : recordingMode);
                    else
                        SpectacleCore.takeNewScreenshot();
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
                enabled: root.editorActive || SpectacleCore.currentSession !== null
                onClicked: SpectacleCore.historyVisible = root.editorActive
            }

            }

    }
    }

}
