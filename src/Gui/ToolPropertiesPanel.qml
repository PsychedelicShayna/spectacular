/* SPDX-FileCopyrightText: 2026 Alexandra Shayna Kömmerling
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import io.github.psychedelicshayna.spectacular
import org.kde.kirigami as Kirigami
import org.kollage

QQC.Pane {
    id: root

    required property AnnotationDocument document

    readonly property AnnotationTool tool: document.tool
    readonly property SelectedItemWrapper selectedItem: document.selectedItem
    // Keep selection/tool routing identical to AnnotationOptionsToolBarContents.
    readonly property bool hasObjectSelection: selectedItem && selectedItem.hasSelection
    // Object properties are only valid while the wrapper represents a live selection.
    readonly property bool useSelectionOptions: hasObjectSelection
        && (tool.type === AnnotationTool.SelectTool
            || tool.type === AnnotationTool.TextTool
                && (selectedItem.options & AnnotationTool.TextOption) !== 0)
    readonly property int options: useSelectionOptions ? selectedItem.options : tool.options
    readonly property bool hasLayerSelection: document.selectedLayerIds.length > 0
    readonly property int displayedOptionMask: AnnotationTool.StrokeOption
        | AnnotationTool.FillOption
        | AnnotationTool.StrengthOption
        | AnnotationTool.FontOption
        | AnnotationTool.NumberOption
        | AnnotationTool.ShadowOption
    readonly property bool hasDisplayedProperties: (options & displayedOptionMask) !== 0
        || (useSelectionOptions && (options & AnnotationTool.TextOption) !== 0)
    readonly property bool transformableSelection: useSelectionOptions
        && document.selectedLayerIds.length === 1
        && (selectedItem.options & AnnotationTool.TransformOption) !== 0

    implicitWidth: Kirigami.Units.gridUnit * 14
    implicitHeight: Kirigami.Units.gridUnit * 15
    padding: Kirigami.Units.smallSpacing

    function commitSelectionLater() {
        if (useSelectionOptions && hasObjectSelection)
            scheduleSelectionCommit();
    }

    function scheduleSelectionCommit() {
        if (!useSelectionOptions || !hasObjectSelection)
            return;
        commitChangesTimer.scheduledDocument = document;
        commitChangesTimer.scheduledSelectedItem = selectedItem;
        commitChangesTimer.restart();
    }

    function flushScheduledSelectionCommit() {
        if (commitChangesTimer.scheduledDocument === document
                && commitChangesTimer.scheduledSelectedItem === selectedItem
                && hasObjectSelection && !document.transformActive)
            commitChangesTimer.scheduledSelectedItem.commitChanges();
    }

    function setStrokeWidth(value) {
        if (useSelectionOptions) {
            if (selectedItem.strokeWidth !== value) {
                selectedItem.strokeWidth = value;
                scheduleSelectionCommit();
            }
        } else {
            tool.strokeWidth = value;
        }
    }

    function setStrength(value) {
        if (useSelectionOptions) {
            if (selectedItem.strength !== value) {
                selectedItem.strength = value;
                scheduleSelectionCommit();
            }
        } else {
            tool.strength = value;
        }
    }

    function setFontSize(value) {
        const currentFont = useSelectionOptions ? selectedItem.font : tool.font;
        if (Math.round(currentFont.pointSize) === value)
            return;

        let updatedFont = currentFont;
        updatedFont.pointSize = value;
        if (useSelectionOptions) {
            selectedItem.font = updatedFont;
            scheduleSelectionCommit();
        } else {
            tool.font = updatedFont;
        }
    }

    function setNumber(value) {
        if (useSelectionOptions) {
            if (selectedItem.number !== value) {
                selectedItem.number = value;
                scheduleSelectionCommit();
            }
        } else {
            tool.number = value;
        }
    }

    function rotateSelection(clockwise) {
        if (!transformableSelection)
            return;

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

    Binding {
        target: SpectacleCore
        property: "viewerEditPending"
        value: commitChangesTimer.running
    }

    Timer {
        id: commitChangesTimer
        property AnnotationDocument scheduledDocument: null
        property SelectedItemWrapper scheduledSelectedItem: null
        interval: 250
        onTriggered: {
            root.flushScheduledSelectionCommit();
            scheduledDocument = null;
            scheduledSelectedItem = null;
        }
    }

    // An edit still waiting for its delayed commit belongs to the document it was made in: it is
    // committed there before that document is saved, exported or closed, or another tab shown.
    function flushPendingCommit() {
        if (!commitChangesTimer.running)
            return;
        commitChangesTimer.stop();
        const scheduledDocument = commitChangesTimer.scheduledDocument;
        const item = commitChangesTimer.scheduledSelectedItem;
        commitChangesTimer.scheduledDocument = null;
        commitChangesTimer.scheduledSelectedItem = null;
        // A single-layer transform shares the wrapper's preview. Only Enter or Save may settle it here.
        if (item && item.hasSelection && scheduledDocument && !scheduledDocument.transformActive)
            item.commitChanges();
    }

    Connections {
        target: SpectacleCore
        function onPendingEditsFlushRequested() {
            root.flushPendingCommit();
        }
    }

    Connections {
        target: root.document
        function onSelectedItemWrapperChanged() {
            commitChangesTimer.stop();
            commitChangesTimer.scheduledDocument = null;
            commitChangesTimer.scheduledSelectedItem = null;
        }
    }

    Connections {
        target: root.tool
        function onTypeChanged() {
            root.flushScheduledSelectionCommit();
            commitChangesTimer.stop();
            commitChangesTimer.scheduledDocument = null;
            commitChangesTimer.scheduledSelectedItem = null;
        }
    }

    Connections {
        target: root
        function onDocumentChanged() {
            root.flushPendingCommit();
            if (toolPropertiesScrollView.contentItem)
                toolPropertiesScrollView.contentItem.contentY = 0;
        }
    }

    component ColourButton: QQC.Button {
        id: colourButton

        required property color colour
        property string toolTip

        implicitWidth: implicitHeight
        QQC.ToolTip.visible: hovered
        QQC.ToolTip.text: toolTip

        contentItem: Rectangle {
            color: colourButton.colour
            radius: height / 2
            border.color: Qt.rgba(colourButton.palette.windowText.r,
                                  colourButton.palette.windowText.g,
                                  colourButton.palette.windowText.b, 0.5)
            border.width: 1
        }
    }

    contentItem: ColumnLayout {
        spacing: Kirigami.Units.smallSpacing

        Kirigami.Heading {
            Layout.fillWidth: true
            level: 3
            text: root.useSelectionOptions
                ? i18nc("@title:group", "Object Properties")
                : i18nc("@title:group", "Tool Properties")
        }

        Kirigami.Separator {
            Layout.fillWidth: true
        }

        QQC.ScrollView {
            id: toolPropertiesScrollView
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true

            ColumnLayout {
                // The scroll view's own width, so long messages wrap instead of running off.
                width: toolPropertiesScrollView.availableWidth
                spacing: Kirigami.Units.smallSpacing

                GridLayout {
                    Layout.fillWidth: true
                    columns: 3
                    visible: (root.options & AnnotationTool.StrokeOption) !== 0

                    QQC.CheckBox {
                        Layout.columnSpan: 2
                        text: i18nc("@option:check", "Stroke")
                        checked: root.useSelectionOptions ? root.selectedItem.strokeColor.a > 0 : root.tool.strokeColor.a > 0
                        onToggled: {
                            if (root.useSelectionOptions) {
                                root.selectedItem.strokeColor.a = checked;
                                root.commitSelectionLater();
                            } else {
                                root.tool.strokeColor.a = checked;
                            }
                        }
                    }

                    ColourButton {
                        colour: root.useSelectionOptions ? root.selectedItem.strokeColor : root.tool.strokeColor
                        toolTip: i18nc("@info:tooltip", "Stroke Color")
                        onClicked: contextWindow.showColorDialog(AnnotationTool.StrokeOption)
                    }

                    QQC.Label {
                        text: i18nc("@label", "Width:")
                    }

                    QQC.SpinBox {
                        Layout.columnSpan: 2
                        Layout.fillWidth: true
                        from: (root.options & AnnotationTool.FillOption) !== 0 ? 0 : 1
                        to: 99
                        value: root.useSelectionOptions ? root.selectedItem.strokeWidth : root.tool.strokeWidth
                        textFromValue: (value, locale) => i18ncp("px: pixels", "%1px", "%1px", Math.round(value))
                        valueFromText: (text, locale) => Number.fromLocaleString(locale, text.replace(/\D/g, ""))
                        onValueChanged: Qt.callLater(root.setStrokeWidth, value)
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    visible: (root.options & AnnotationTool.FillOption) !== 0

                    QQC.CheckBox {
                        Layout.fillWidth: true
                        text: i18nc("@option:check", "Fill")
                        checked: root.useSelectionOptions ? root.selectedItem.fillColor.a > 0 : root.tool.fillColor.a > 0
                        onToggled: {
                            if (root.useSelectionOptions) {
                                root.selectedItem.fillColor.a = checked;
                                root.commitSelectionLater();
                            } else {
                                root.tool.fillColor.a = checked;
                            }
                        }
                    }

                    ColourButton {
                        colour: root.useSelectionOptions ? root.selectedItem.fillColor : root.tool.fillColor
                        toolTip: i18nc("@info:tooltip", "Fill Color")
                        onClicked: contextWindow.showColorDialog(AnnotationTool.FillOption)
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    visible: (root.options & AnnotationTool.StrengthOption) !== 0

                    QQC.Label {
                        text: i18nc("@label:slider strength of effect", "Strength:")
                    }

                    QQC.Slider {
                        Layout.fillWidth: true
                        from: 0
                        to: 1
                        value: root.useSelectionOptions ? root.selectedItem.strength : root.tool.strength
                        onMoved: root.setStrength(value)
                    }
                }

                GridLayout {
                    Layout.fillWidth: true
                    columns: 2
                    visible: (root.options & AnnotationTool.FontOption) !== 0

                    QQC.Label {
                        text: i18nc("@label", "Font:")
                    }

                    QQC.Button {
                        Layout.fillWidth: true
                        text: {
                            const currentFont = root.useSelectionOptions ? root.selectedItem.font : root.tool.font;
                            return currentFont.styleName !== ""
                                ? i18nc("@action:button %1 font family, %2 font style", "%1 %2", currentFont.family, currentFont.styleName)
                                : currentFont.family;
                        }
                        onClicked: contextWindow.showFontDialog()
                    }

                    QQC.Label {
                        text: i18nc("@label", "Size:")
                    }

                    QQC.SpinBox {
                        Layout.fillWidth: true
                        from: 1
                        to: 999
                        value: Math.round((root.useSelectionOptions ? root.selectedItem.font : root.tool.font).pointSize)
                        textFromValue: (value, locale) => i18ncp("pt: points", "%1pt", "%1pts", value)
                        valueFromText: (text, locale) => Number.fromLocaleString(locale, text.replace(/\D/g, ""))
                        onValueChanged: Qt.callLater(root.setFontSize, value)
                    }

                    QQC.Label {
                        text: i18nc("@label", "Colour:")
                    }

                    ColourButton {
                        colour: root.useSelectionOptions ? root.selectedItem.fontColor : root.tool.fontColor
                        toolTip: i18nc("@info:tooltip", "Font Color")
                        onClicked: contextWindow.showColorDialog(AnnotationTool.FontOption)
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    visible: root.useSelectionOptions
                        && (root.options & AnnotationTool.TextOption) !== 0

                    QQC.Label {
                        text: i18nc("@label", "Text:")
                    }

                    QQC.TextField {
                        Layout.fillWidth: true
                        text: root.selectedItem.text
                        onEditingFinished: {
                            if (root.selectedItem.text !== text) {
                                root.selectedItem.text = text;
                                if (!root.document.transformActive)
                                    root.selectedItem.commitChanges();
                            }
                        }
                    }
                }

                RowLayout {
                    Layout.fillWidth: true
                    visible: (root.options & AnnotationTool.NumberOption) !== 0

                    QQC.Label {
                        text: i18nc("@label", "Number:")
                    }

                    QQC.SpinBox {
                        Layout.fillWidth: true
                        from: -99
                        to: 999
                        value: root.useSelectionOptions ? root.selectedItem.number : root.tool.number
                        onValueChanged: Qt.callLater(root.setNumber, value)
                    }
                }

                QQC.CheckBox {
                    Layout.fillWidth: true
                    visible: (root.options & AnnotationTool.ShadowOption) !== 0
                    text: i18nc("@option:check", "Shadow")
                    checked: root.useSelectionOptions ? root.selectedItem.shadow : root.tool.shadow
                    onToggled: {
                        let changed = false;
                        if (root.useSelectionOptions) {
                            changed = root.selectedItem.shadow !== checked;
                            root.selectedItem.shadow = checked;
                        } else {
                            root.tool.shadow = checked;
                        }
                        if (changed)
                            root.commitSelectionLater();
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    visible: root.transformableSelection

                    QQC.Label {
                        Layout.fillWidth: true
                        text: i18nc("@label", "Selection transform:")
                    }

                    RowLayout {
                        Layout.fillWidth: true

                        QQC.Button {
                            Layout.fillWidth: true
                            text: i18nc("@action:button", "Rotate Left")
                            icon.name: "object-rotate-left"
                            onClicked: root.rotateSelection(false)
                        }

                        QQC.Button {
                            Layout.fillWidth: true
                            text: i18nc("@action:button", "Rotate Right")
                            icon.name: "object-rotate-right"
                            onClicked: root.rotateSelection(true)
                        }
                    }
                }

                Kirigami.PlaceholderMessage {
                    Layout.fillWidth: true
                    visible: !root.hasDisplayedProperties && !root.transformableSelection
                    text: {
                        if (root.tool.type === AnnotationTool.SelectTool) {
                            return root.hasLayerSelection
                                ? i18nc("@info", "Raster layers have no editable properties")
                                : i18nc("@info", "Select an object to edit its properties");
                        }
                        return i18nc("@info", "This tool has no editable properties");
                    }
                }
            }
        }
    }
}
