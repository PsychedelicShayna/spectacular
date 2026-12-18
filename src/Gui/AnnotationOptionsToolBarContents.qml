/* SPDX-FileCopyrightText: 2022 Noah Davis <noahadvs@gmail.com>
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

import QtQuick
import QtQuick.Controls as QQC
import org.kde.kirigami as Kirigami
import io.github.psychedelicshayna.spectacular
import org.kollage

// The capture overlay's options bar. What it edits is decided by AnnotationOptions, the same
// router the editor's properties panel uses. focusPolicy is Item's own property (Qt 6.7).
Row {
    id: root

    readonly property AnnotationDocument document: options ? options.document : null
    property int displayMode: QQC.AbstractButton.TextBesideIcon
    property int buttonFocusPolicy: Qt.StrongFocus
    readonly property bool mirrored: effectiveLayoutDirection === Qt.RightToLeft

    clip: childrenRect.width > width || childrenRect.height > height
    spacing: Kirigami.Units.mediumSpacing

    // The host's router, so the bar, the colour wheel and the host's checks share one set of
    // pending edits instead of each committing on its own timer.
    required property AnnotationOptions options

    component ToolButton: TtToolButton {
        focusPolicy: root.buttonFocusPolicy
        display: root.displayMode
    }

    component Separator: QQC.ToolSeparator {
        anchors.verticalCenter: parent.verticalCenter
        height: QmlUtils.iconTextButtonHeight
    }

    // A round colour swatch that opens the inline picker for one colour.
    component ColourButton: ToolButton {
        id: colourButton
        // 0 is the canvas background.
        required property int option
        required property color colour

        anchors.verticalCenter: parent.verticalCenter
        display: QQC.ToolButton.IconOnly
        onClicked: root.openColourPopup(colourButton, option)

        Rectangle {
            id: swatch
            anchors.centerIn: parent
            width: Kirigami.Units.gridUnit
            height: Kirigami.Units.gridUnit
            radius: height / 2
            color: colourButton.colour
            border.color: Qt.alpha(colourButton.palette.windowText, 0.5)
            border.width: 1

            QQC.Label {
                anchors.centerIn: parent
                visible: swatch.color.a === 0
                text: "∅"
            }
        }
    }

    component SpinBoxAlignment: Binding {
        property: "horizontalAlignment"
        value: Text.AlignRight
        restoreMode: Binding.RestoreNone
    }

    function openColourPopup(button, option) {
        colourPopup.option = option;
        colourPopup.parent = button;
        colourPopup.x = 0;
        colourPopup.y = button.height;
        colourPopup.open();
    }

    // D36 in the overlay: the same picker as the properties panel, no colour dialog.
    QQC.Popup {
        id: colourPopup
        property int option: 0

        focus: true
        margins: Kirigami.Units.smallSpacing
        padding: Kirigami.Units.smallSpacing
        closePolicy: QQC.Popup.CloseOnEscape | QQC.Popup.CloseOnPressOutsideParent

        contentItem: InlineColourPicker {
            implicitWidth: Kirigami.Units.gridUnit * 12
            enabled: colourPopup.option === 0 || options.canEditProperties
            colour: colourPopup.option === 0
                ? (root.document ? root.document.canvasBackground : "transparent")
                : options.colour(colourPopup.option)
            onColourEdited: (colour, final) => {
                if (colourPopup.option !== 0) {
                    options.setColour(colourPopup.option, colour, final ? true : null);
                } else if (final && root.document) {
                    // Every background change is its own undo step, so only the result counts.
                    root.document.canvasBackground = colour;
                }
            }
        }
    }

    Row {
        anchors.verticalCenter: parent.verticalCenter
        spacing: root.spacing

        QQC.Label {
            anchors.verticalCenter: parent.verticalCenter
            text: i18nc("@label:canvas background colour", "Canvas:")
        }

        ColourButton {
            option: 0
            colour: root.document ? root.document.canvasBackground : "transparent"
            QQC.ToolTip.text: i18nc("@info:tooltip", "Canvas Color")

            MouseArea {
                anchors.fill: parent
                acceptedButtons: Qt.RightButton
                enabled: root.document !== null
                cursorShape: Qt.PointingHandCursor
                onClicked: {
                    const current = root.document.canvasBackground;
                    root.document.canvasBackground = Qt.rgba(current.r, current.g, current.b, 0);
                }
            }
        }
    }

    Separator {
        visible: strokeRow.visible
    }

    Row { // stroke; an eraser only has a width
        id: strokeRow
        anchors.verticalCenter: parent.verticalCenter
        visible: options.hasStroke
        enabled: options.canEditProperties
        spacing: root.spacing

        QQC.CheckBox {
            anchors.verticalCenter: parent.verticalCenter
            visible: options.hasStrokeColour
            text: i18n("Stroke:")
            checked: options.strokeColour.a > 0
            onToggled: options.setColourEnabled(AnnotationTool.StrokeOption, checked)
        }

        QQC.Label {
            anchors.verticalCenter: parent.verticalCenter
            visible: !options.hasStrokeColour
            text: i18nc("@label:spinbox", "Width:")
        }

        QQC.SpinBox {
            id: strokeWidthSpinBox
            anchors.verticalCenter: parent.verticalCenter
            editable: true
            from: Math.min(options.hasFill ? 0 : 1, options.strokeWidth)
            to: Math.max(99, options.strokeWidth)
            stepSize: 1
            value: options.strokeWidth
            // We don't use the locale here because the px suffix is a translatable string; ki18n
            // uses the application locale anyway.
            textFromValue: (value, locale) => i18ncp("px: pixels", "%1px", "%1px", Math.round(value))
            valueFromText: (text, locale) => Number.fromLocaleString(locale, text.replace(/\D/g, ''))
            QQC.ToolTip.text: i18n("Stroke Width")
            QQC.ToolTip.visible: hovered
            QQC.ToolTip.delay: Kirigami.Units.toolTipDelay
            // Only a user's change writes: showing another object's width never does.
            onValueModified: options.setStrokeWidth(value, false)
            SpinBoxAlignment {
                target: strokeWidthSpinBox.contentItem
            }
            TextContextMenuConnection {
                target: strokeWidthSpinBox.contentItem
            }
        }

        ColourButton {
            visible: options.hasStrokeColour
            option: AnnotationTool.StrokeOption
            colour: options.strokeColour
            QQC.ToolTip.text: i18n("Stroke Color")
        }
    }

    Separator {
        visible: fillRow.visible
    }

    Row { // fill
        id: fillRow
        anchors.verticalCenter: parent.verticalCenter
        visible: options.hasFill
        enabled: options.canEditProperties
        spacing: root.spacing

        QQC.CheckBox {
            anchors.verticalCenter: parent.verticalCenter
            text: i18n("Fill:")
            checked: options.fillColour.a > 0
            onToggled: options.setColourEnabled(AnnotationTool.FillOption, checked)
        }

        ColourButton {
            option: AnnotationTool.FillOption
            colour: options.fillColour
            QQC.ToolTip.text: i18n("Fill Color")
        }
    }

    Separator {
        visible: strengthRow.visible
    }

    Row { // strength
        id: strengthRow
        anchors.verticalCenter: parent.verticalCenter
        visible: options.hasStrength
        enabled: options.canEditProperties
        spacing: root.spacing

        QQC.Label {
            width: contextWindow.dprRound(implicitWidth)
            anchors.verticalCenter: parent.verticalCenter
            text: i18nc("@label:slider strength of effect", "Strength:")
        }

        QQC.Slider {
            anchors.verticalCenter: parent.verticalCenter
            height: QmlUtils.iconTextButtonHeight
            from: 0
            to: 1
            value: options.strength
            QQC.ToolTip.text: i18nc("@info:tooltip", "The strength of the effect.")
            QQC.ToolTip.visible: hovered
            QQC.ToolTip.delay: Kirigami.Units.toolTipDelay
            onMoved: options.setStrength(value, pressed ? null : false)
            onPressedChanged: if (!pressed) options.setStrength(value, true)
        }
    }

    Separator {
        visible: fontRow.visible
    }

    Row { // font
        id: fontRow
        anchors.verticalCenter: parent.verticalCenter
        visible: options.hasFont
        enabled: options.canEditProperties
        spacing: root.spacing

        QQC.Label {
            width: contextWindow.dprRound(implicitWidth)
            anchors.verticalCenter: parent.verticalCenter
            text: i18n("Font:")
        }

        QQC.ComboBox {
            anchors.verticalCenter: parent.verticalCenter
            focusPolicy: root.buttonFocusPolicy
            model: options.hasFont ? Qt.fontFamilies() : []
            currentIndex: model.length > 0 ? model.indexOf(options.font.family) : -1
            displayText: options.font.family
            QQC.ToolTip.text: i18nc("@info:tooltip", "Font")
            QQC.ToolTip.visible: hovered
            QQC.ToolTip.delay: Kirigami.Units.toolTipDelay
            onActivated: (index) => options.setFontFamily(textAt(index))
        }

        QQC.SpinBox {
            id: fontSizeSpinBox
            anchors.verticalCenter: parent.verticalCenter
            editable: true
            from: 1
            to: Math.max(999, Math.round(options.font.pointSize))
            value: Math.round(options.font.pointSize)
            textFromValue: (value, locale) => i18ncp("pt: points", "%1pt", "%1pts", value)
            valueFromText: (text, locale) => Number.fromLocaleString(locale, text.replace(/\D/g, ''))
            QQC.ToolTip.text: i18nc("@info:tooltip", "Font Size")
            QQC.ToolTip.visible: hovered
            QQC.ToolTip.delay: Kirigami.Units.toolTipDelay
            onValueModified: options.setFontPointSize(value, false)
            SpinBoxAlignment {
                target: fontSizeSpinBox.contentItem
            }
            TextContextMenuConnection {
                target: fontSizeSpinBox.contentItem
            }
        }

        ToolButton {
            anchors.verticalCenter: parent.verticalCenter
            display: QQC.ToolButton.IconOnly
            checkable: true
            checked: options.font.bold
            icon.name: "format-text-bold"
            text: i18nc("@action:button", "Bold")
            onToggled: options.setFontBold(checked)
        }

        ToolButton {
            anchors.verticalCenter: parent.verticalCenter
            display: QQC.ToolButton.IconOnly
            checkable: true
            checked: options.font.italic
            icon.name: "format-text-italic"
            text: i18nc("@action:button", "Italic")
            onToggled: options.setFontItalic(checked)
        }

        ColourButton {
            option: AnnotationTool.FontOption
            colour: options.fontColour
            QQC.ToolTip.text: i18n("Font Color")
        }
    }

    Separator {
        visible: orientationRow.visible
    }

    Row { // text orientation (D35)
        id: orientationRow
        anchors.verticalCenter: parent.verticalCenter
        visible: options.hasTextOrientation
        enabled: options.canEditProperties
        spacing: 0

        ToolButton {
            anchors.verticalCenter: parent.verticalCenter
            display: QQC.ToolButton.IconOnly
            checkable: true
            autoExclusive: true
            checked: options.textOrientation === AnnotationTool.HorizontalText
            icon.name: "format-text-direction-horizontal"
            text: i18nc("@option:radio text orientation", "Horizontal Text")
            onClicked: options.setTextOrientation(AnnotationTool.HorizontalText)
        }

        ToolButton {
            anchors.verticalCenter: parent.verticalCenter
            display: QQC.ToolButton.IconOnly
            checkable: true
            autoExclusive: true
            checked: options.textOrientation === AnnotationTool.VerticalText
            icon.name: "format-text-direction-vertical"
            text: i18nc("@option:radio text orientation", "Vertical Text")
            onClicked: options.setTextOrientation(AnnotationTool.VerticalText)
        }
    }

    Separator {
        visible: numberRow.visible
    }

    Row { // number
        id: numberRow
        anchors.verticalCenter: parent.verticalCenter
        visible: options.hasNumber
        enabled: options.canEditProperties
        spacing: root.spacing

        QQC.Label {
            width: contextWindow.dprRound(implicitWidth)
            anchors.verticalCenter: parent.verticalCenter
            text: i18n("Number:")
        }

        QQC.SpinBox {
            id: numberSpinBox
            anchors.verticalCenter: parent.verticalCenter
            editable: true
            from: Math.min(-99, options.number)
            to: Math.max(99999, options.number)
            stepSize: 1
            value: options.number
            QQC.ToolTip.text: i18n("Number for number annotations")
            QQC.ToolTip.visible: hovered
            QQC.ToolTip.delay: Kirigami.Units.toolTipDelay
            onValueModified: options.setNumber(value, false)
            SpinBoxAlignment {
                target: numberSpinBox.contentItem
            }
            TextContextMenuConnection {
                target: numberSpinBox.contentItem
            }
        }
    }

    Separator {
        visible: shadowCheckBox.visible
    }

    QQC.CheckBox {
        id: shadowCheckBox
        anchors.verticalCenter: parent.verticalCenter
        visible: options.hasShadow
        enabled: options.canEditProperties
        text: i18n("Shadow")
        checked: options.shadow
        onToggled: options.setShadow(checked)
    }

    Separator {
        visible: strokeLayersCheckBox.visible
    }

    QQC.CheckBox {
        id: strokeLayersCheckBox
        anchors.verticalCenter: parent.verticalCenter
        visible: options.hasStrokeLayers
        text: i18nc("@option:check", "Each stroke as its own layer")
        checked: options.strokesAsLayers
        onToggled: options.setStrokesAsLayers(checked)
    }

    Separator {
        visible: transformButton.visible
    }

    ToolButton {
        id: transformButton
        anchors.verticalCenter: parent.verticalCenter
        visible: options.hasSelection || options.transformActive
        enabled: options.canTransform
        icon.name: options.transformActive ? "dialog-ok-apply" : "transform-scale"
        text: options.transformActive
            ? i18nc("@action:button", "Finish Transform")
            : i18nc("@action:button", "Transform")
        onClicked: options.toggleTransform()
    }
}
