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

    // Which colour the inline picker edits (D36). Falls back to the first one shown.
    property int chosenColourOption: AnnotationTool.StrokeOption
    readonly property int colourOption: options.colourOptions.indexOf(chosenColourOption) >= 0
        ? chosenColourOption
        : (options.colourOptions.length > 0 ? options.colourOptions[0] : 0)

    implicitWidth: Kirigami.Units.gridUnit * 14
    implicitHeight: Kirigami.Units.gridUnit * 15
    padding: Kirigami.Units.smallSpacing

    AnnotationOptions {
        id: options
        document: root.document
    }

    // A delayed property commit keeps "quit after save or copy" from closing this tab unsaved.
    Binding {
        target: SpectacleCore
        property: "viewerEditPending"
        value: options.commitTimer.item !== null
    }

    onDocumentChanged: {
        if (toolPropertiesScrollView.contentItem)
            toolPropertiesScrollView.contentItem.contentY = 0;
    }

    function colourLabel(option) {
        switch (option) {
        case AnnotationTool.StrokeOption:
            return i18nc("@option:radio colour being edited", "Stroke");
        case AnnotationTool.FillOption:
            return i18nc("@option:radio colour being edited", "Fill");
        case AnnotationTool.FontOption:
            return i18nc("@option:radio colour being edited", "Text");
        }
        return "";
    }

    component SectionLabel: QQC.Label {
        Layout.fillWidth: true
        wrapMode: Text.Wrap
    }

    contentItem: ColumnLayout {
        spacing: Kirigami.Units.smallSpacing

        Kirigami.Heading {
            Layout.fillWidth: true
            level: 3
            wrapMode: Text.Wrap
            text: options.showsObject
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
            // Never wider than the panel: long labels wrap or elide instead of scrolling sideways.
            contentWidth: availableWidth
            clip: true

            ColumnLayout {
                // The scroll view's own width, so long messages wrap instead of running off.
                width: toolPropertiesScrollView.availableWidth
                spacing: Kirigami.Units.smallSpacing

                SectionLabel {
                    visible: options.propertyLocked || (options.hasText && options.contentLocked)
                    text: options.propertyLocked && options.contentLocked
                        ? i18nc("@info", "This layer is locked.")
                        : options.propertyLocked
                            ? i18nc("@info", "This layer's properties are locked.")
                            : i18nc("@info", "This layer's text is locked.")
                }

                SectionLabel {
                    visible: options.multipleSelection
                        && options.toolType === AnnotationTool.SelectTool
                    text: i18ncp("@info", "%1 layer selected. Select a single object to edit its properties.",
                                 "%1 layers selected. Select a single object to edit its properties.",
                                 options.selectedLayerCount)
                }

                // D36: one swatch per colour; the picker below edits the chosen one.
                ColumnLayout {
                    Layout.fillWidth: true
                    visible: options.colourOptions.length > 0
                    spacing: Kirigami.Units.smallSpacing

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: Kirigami.Units.smallSpacing

                        Repeater {
                            model: options.colourOptions

                            QQC.Button {
                                id: swatchButton
                                required property int modelData

                                Layout.fillWidth: true
                                checkable: true
                                autoExclusive: true
                                checked: root.colourOption === modelData
                                text: root.colourLabel(modelData)
                                Accessible.name: text
                                onClicked: root.chosenColourOption = modelData

                                contentItem: RowLayout {
                                    spacing: Kirigami.Units.smallSpacing
                                    Rectangle {
                                        Layout.preferredWidth: Kirigami.Units.iconSizes.small
                                        Layout.preferredHeight: Kirigami.Units.iconSizes.small
                                        radius: height / 2
                                        color: options.colour(swatchButton.modelData)
                                        border.width: 1
                                        border.color: Qt.alpha(swatchButton.palette.buttonText, 0.5)
                                    }
                                    QQC.Label {
                                        Layout.fillWidth: true
                                        text: swatchButton.text
                                        elide: Text.ElideRight
                                        color: swatchButton.palette.buttonText
                                    }
                                }
                            }
                        }
                    }

                    InlineColourPicker {
                        Layout.fillWidth: true
                        enabled: options.canEditProperties
                        colour: options.colour(root.colourOption)
                        // A drag holds its undo step until release.
                        onColourEdited: (colour, final) => options.setColour(root.colourOption, colour, final ? true : null)
                    }
                }

                GridLayout {
                    Layout.fillWidth: true
                    columns: 2
                    columnSpacing: Kirigami.Units.smallSpacing
                    rowSpacing: Kirigami.Units.smallSpacing
                    enabled: options.canEditProperties

                    QQC.CheckBox {
                        Layout.columnSpan: 2
                        visible: options.hasStrokeColour
                        text: i18nc("@option:check", "Stroke")
                        checked: options.strokeColour.a > 0
                        onToggled: options.setColourEnabled(AnnotationTool.StrokeOption, checked)
                    }

                    QQC.Label {
                        visible: options.hasStroke
                        text: i18nc("@label:spinbox", "Width:")
                    }

                    QQC.SpinBox {
                        Layout.fillWidth: true
                        visible: options.hasStroke
                        editable: true
                        from: Math.min(options.hasFill ? 0 : 1, options.strokeWidth)
                        to: Math.max(99, options.strokeWidth)
                        value: options.strokeWidth
                        textFromValue: (value, locale) => i18ncp("px: pixels", "%1px", "%1px", Math.round(value))
                        valueFromText: (text, locale) => Number.fromLocaleString(locale, text.replace(/\D/g, ""))
                        onValueModified: options.setStrokeWidth(value, false)
                    }

                    QQC.CheckBox {
                        Layout.columnSpan: 2
                        visible: options.hasFill
                        text: i18nc("@option:check", "Fill")
                        checked: options.fillColour.a > 0
                        onToggled: options.setColourEnabled(AnnotationTool.FillOption, checked)
                    }

                    QQC.Label {
                        visible: options.hasStrength
                        text: i18nc("@label:slider strength of effect", "Strength:")
                    }

                    QQC.Slider {
                        Layout.fillWidth: true
                        visible: options.hasStrength
                        from: 0
                        to: 1
                        value: options.strength
                        onMoved: options.setStrength(value, pressed ? null : false)
                        onPressedChanged: if (!pressed) options.setStrength(value, true)
                    }

                    QQC.Label {
                        visible: options.hasFont
                        text: i18nc("@label:listbox", "Font:")
                    }

                    QQC.ComboBox {
                        id: fontFamilyBox
                        Layout.fillWidth: true
                        visible: options.hasFont
                        model: options.hasFont ? Qt.fontFamilies() : []
                        currentIndex: model.length > 0 ? model.indexOf(options.font.family) : -1
                        displayText: options.font.family
                        onActivated: (index) => options.setFontFamily(textAt(index))
                    }

                    QQC.Label {
                        visible: options.hasFont
                        text: i18nc("@label:spinbox", "Size:")
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        visible: options.hasFont
                        spacing: Kirigami.Units.smallSpacing

                        QQC.SpinBox {
                            Layout.fillWidth: true
                            editable: true
                            from: 1
                            to: Math.max(999, Math.round(options.font.pointSize))
                            value: Math.round(options.font.pointSize)
                            textFromValue: (value, locale) => i18ncp("pt: points", "%1pt", "%1pts", value)
                            valueFromText: (text, locale) => Number.fromLocaleString(locale, text.replace(/\D/g, ""))
                            onValueModified: options.setFontPointSize(value, false)
                        }

                        QQC.ToolButton {
                            checkable: true
                            checked: options.font.bold
                            icon.name: "format-text-bold"
                            text: i18nc("@action:button", "Bold")
                            display: QQC.AbstractButton.IconOnly
                            QQC.ToolTip.text: text
                            QQC.ToolTip.visible: hovered
                            QQC.ToolTip.delay: Kirigami.Units.toolTipDelay
                            onToggled: options.setFontBold(checked)
                        }

                        QQC.ToolButton {
                            checkable: true
                            checked: options.font.italic
                            icon.name: "format-text-italic"
                            text: i18nc("@action:button", "Italic")
                            display: QQC.AbstractButton.IconOnly
                            QQC.ToolTip.text: text
                            QQC.ToolTip.visible: hovered
                            QQC.ToolTip.delay: Kirigami.Units.toolTipDelay
                            onToggled: options.setFontItalic(checked)
                        }
                    }

                    QQC.Label {
                        visible: options.hasTextOrientation
                        text: i18nc("@label text orientation", "Direction:")
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        visible: options.hasTextOrientation
                        spacing: Kirigami.Units.smallSpacing

                        QQC.Button {
                            Layout.fillWidth: true
                            checkable: true
                            autoExclusive: true
                            checked: options.textOrientation === AnnotationTool.HorizontalText
                            text: i18nc("@option:radio text orientation", "Horizontal")
                            icon.name: "format-text-direction-horizontal"
                            onClicked: options.setTextOrientation(AnnotationTool.HorizontalText)
                        }

                        QQC.Button {
                            Layout.fillWidth: true
                            checkable: true
                            autoExclusive: true
                            checked: options.textOrientation === AnnotationTool.VerticalText
                            text: i18nc("@option:radio text orientation", "Vertical")
                            icon.name: "format-text-direction-vertical"
                            onClicked: options.setTextOrientation(AnnotationTool.VerticalText)
                        }
                    }

                    QQC.Label {
                        visible: options.hasNumber
                        text: i18nc("@label:spinbox", "Number:")
                    }

                    QQC.SpinBox {
                        Layout.fillWidth: true
                        visible: options.hasNumber
                        editable: true
                        from: Math.min(-99, options.number)
                        to: Math.max(99999, options.number)
                        value: options.number
                        onValueModified: options.setNumber(value, false)
                    }

                    QQC.CheckBox {
                        Layout.columnSpan: 2
                        visible: options.hasShadow
                        text: i18nc("@option:check", "Shadow")
                        checked: options.shadow
                        onToggled: options.setShadow(checked)
                    }
                }

                ColumnLayout {
                    Layout.fillWidth: true
                    visible: options.hasText
                    spacing: Kirigami.Units.smallSpacing

                    QQC.Label {
                        text: i18nc("@label:textbox", "Text:")
                    }

                    QQC.TextArea {
                        id: textArea
                        Layout.fillWidth: true
                        enabled: options.canEditText
                        wrapMode: TextEdit.Wrap
                        text: options.text
                        // Only typing differs from the object's text; showing it never writes.
                        onTextChanged: if (text !== options.text) options.setText(text, false)
                        onActiveFocusChanged: if (!activeFocus) options.flush()
                        TextContextMenuConnection {
                            target: textArea
                        }
                    }
                }

                QQC.CheckBox {
                    Layout.fillWidth: true
                    visible: options.hasStrokeLayers
                    text: i18nc("@option:check", "Each stroke as its own layer")
                    checked: options.strokesAsLayers
                    onToggled: options.setStrokesAsLayers(checked)
                }

                // D31: a transform session on the selection, with rotate shortcuts beside it.
                GridLayout {
                    Layout.fillWidth: true
                    visible: options.hasSelection || options.transformActive
                    columns: 2
                    columnSpacing: Kirigami.Units.smallSpacing
                    rowSpacing: Kirigami.Units.smallSpacing

                    QQC.Button {
                        Layout.columnSpan: 2
                        Layout.fillWidth: true
                        enabled: options.canTransform
                        icon.name: options.transformActive ? "dialog-ok-apply" : "transform-scale"
                        text: options.transformActive
                            ? i18nc("@action:button", "Finish Transform")
                            : i18nc("@action:button", "Transform")
                        onClicked: options.toggleTransform()
                    }

                    QQC.Button {
                        Layout.fillWidth: true
                        enabled: options.canRotate
                        text: i18nc("@action:button", "Rotate Left")
                        icon.name: "object-rotate-left"
                        onClicked: options.rotate(false)
                    }

                    QQC.Button {
                        Layout.fillWidth: true
                        enabled: options.canRotate
                        text: i18nc("@action:button", "Rotate Right")
                        icon.name: "object-rotate-right"
                        onClicked: options.rotate(true)
                    }
                }

                Kirigami.PlaceholderMessage {
                    Layout.fillWidth: true
                    // Its natural width is the unwrapped text; let the panel's width decide.
                    Layout.minimumWidth: 0
                    Layout.preferredWidth: 0
                    visible: !options.hasProperties && !options.hasStrokeLayers
                        && !options.multipleSelection
                    text: {
                        if (options.showsImageObject)
                            return i18nc("@info", "Images have no style to edit. Use Transform to resize or rotate them.");
                        if (options.hasSelection)
                            return i18nc("@info", "Raster layers have no editable properties");
                        if (options.toolType === AnnotationTool.SelectTool)
                            return i18nc("@info", "Select an object to edit its properties");
                        return i18nc("@info", "This tool has no editable properties");
                    }
                }
            }
        }
    }
}
