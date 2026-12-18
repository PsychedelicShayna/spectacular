/*
 *  SPDX-FileCopyrightText: 2022 Marco Martin <mart@kde.org>
 *
 *  SPDX-License-Identifier: LGPL-2.0-or-later
 */

import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import io.github.psychedelicshayna.spectacular
import org.kde.kirigami as Kirigami
import org.kollage

// The annotation canvas shared by the capture overlay and the main window's editor: tool
// keys, Image tool placement and the "Fit canvas to image?" question live here so both
// hosts behave the same.
AnnotationViewport {
    id: root

    // Capture mode represents cropping as NoTool; document editing uses CropTool.
    property bool captureMode: false
    readonly property bool keysEnabled: enabled && !textTool.shouldShow && !fitPrompt.visible

    // True only while this editor's own paste runs. The capture overlay has one editor per
    // screen on the same document, and only the one that placed the image asks about it.
    property bool placingImage: false

    // Places the clipboard image centred on a document point, as a new layer in a
    // placement session. Only this editor's document receives it.
    function placeClipboardImage(documentPoint) {
        if (!document || document !== SpectacleCore.annotationDocument)
            return;
        placingImage = true;
        SpectacleCore.pasteImage(document, documentPoint);
        placingImage = false;
    }

    // NoTool is the overlay's Crop. The editor has no such slot and NoTool does nothing there,
    // so a document arriving without a tool starts on Select. Not before completion: until
    // then captureMode may not be assigned yet.
    property bool completed: false

    function startOnSelect() {
        if (completed && !captureMode && document && document.tool.type === AnnotationTool.NoTool)
            document.tool.type = AnnotationTool.SelectTool;
    }

    Component.onCompleted: {
        completed = true;
        startOnSelect();
    }

    // The question belongs to one document; switching tabs settles it there (the viewport
    // commits the placement when its document changes) and leaves nothing to ask here.
    onDocumentChanged: {
        if (fitPrompt.visible && fitPrompt.targetDocument !== document) {
            fitPrompt.answered = true;
            fitPrompt.close();
        }
        startOnSelect();
    }

    viewportRect: Qt.rect(0, 0, width, height)
    onPressedChanged: {
        if (pressed) {
            if (textTool.shouldShow)
                textTool.forceActiveFocus(Qt.MouseFocusReason);

        }
    }

    AnnotationTools {
        id: tools

        document: root.document
        captureMode: root.captureMode
    }

    Item {
        x: -root.viewportRect.x
        y: -root.viewportRect.y
        transformOrigin: Item.TopLeft

        TextTool {
            id: textTool

            viewport: root
        }

        AnnotationSelectionTool {
            id: selectionTool

            viewport: root
        }

        HoverOutline {
            viewport: root
            hidden: selectionTool.hovered || selectionTool.dragging
        }

    }

    // The engine leaves Image tool presses alone; a click places the clipboard image there.
    TapHandler {
        enabled: root.enabled && root.document?.tool.type === AnnotationTool.ImageTool
        acceptedButtons: Qt.LeftButton
        acceptedModifiers: Qt.NoModifier
        onTapped: (eventPoint) => {
            root.placeClipboardImage(Utils.sceneToDocumentPoint(eventPoint.scenePosition, root));
        }
    }

    // D34: an image larger than the canvas asks once. In the editor, Yes grows the canvas around
    // it at 1:1, No scales it to fit, and Escape removes it. All three only change the placement,
    // so Enter still records it as one undo step and Escape afterwards still takes it back. In
    // the capture overlay, Yes accepts the capture and places the image full size in the new
    // tab, No scales it to the capture region, and Escape removes it without accepting.
    QQC.Dialog {
        id: fitPrompt

        property AnnotationDocument targetDocument: null
        property var layerId: 0
        property bool answered: false

        // The capture overlay must not accept or cancel the capture behind the question.
        function holdCapture(held) {
            if (root.captureMode && typeof contextWindow.holdInteraction === "function")
                contextWindow.holdInteraction(held);
        }

        function ask(document, layerId) {
            targetDocument = document;
            fitPrompt.layerId = layerId;
            answered = false;
            holdCapture(true);
            open();
        }

        function answer(fit) {
            if (!targetDocument || !targetDocument.placementActive) {
                answered = true;
                close();
                return;
            }
            answered = true;
            if (root.captureMode) {
                // A refused accept (nothing selected to capture) explains itself through an
                // inline message and leaves the image placed with its handles: Enter keeps it
                // in the capture, Escape removes it. The button box closes the question either way.
                if (fit)
                    SpectacleCore.acceptCaptureAndPlace(targetDocument, layerId);
                else
                    SpectacleCore.scaleToCapture(targetDocument, layerId);
            } else if (fit) {
                targetDocument.fitCanvasToLayer(layerId);
            } else {
                targetDocument.scaleLayerToCanvas(layerId);
            }
            close();
        }

        parent: QQC.Overlay.overlay
        anchors.centerIn: parent
        // A width bound to the overlay while closed makes the style's implicit size loop;
        // fit it to the window once, each time the question opens.
        width: Kirigami.Units.gridUnit * 20
        onAboutToShow: width = Math.min(Kirigami.Units.gridUnit * 20, parent.width - Kirigami.Units.largeSpacing * 2)
        modal: true
        focus: true
        closePolicy: QQC.Popup.CloseOnEscape
        title: i18nc("@title:window", "Fit canvas to image?")
        onClosed: {
            // Escape, or the placement ending underneath the question: the image goes away
            // only when it is still waiting to be placed.
            if (!answered && targetDocument && targetDocument.placementActive)
                targetDocument.cancelSelectionTransform();
            holdCapture(false);
            targetDocument = null;
            root.forceActiveFocus();
        }

        contentItem: QQC.Label {
            wrapMode: Text.Wrap
            text: root.captureMode
                ? i18nc("@info", "The image is larger than this capture. Yes accepts the capture and opens the image full size in the editor. No scales the image to fit this capture.")
                : i18nc("@info", "The image is larger than the canvas. Fit the canvas to the image?\n\nNo scales the image down to fit the canvas.")
        }

        footer: QQC.DialogButtonBox {
            QQC.Button {
                id: fitYesButton

                text: i18nc("@action:button grow the canvas to contain the image", "Yes")
                QQC.DialogButtonBox.buttonRole: QQC.DialogButtonBox.YesRole
                onClicked: fitPrompt.answer(true)
                Keys.onReturnPressed: fitPrompt.answer(true)
                Keys.onEnterPressed: fitPrompt.answer(true)
            }

            QQC.Button {
                text: i18nc("@action:button scale the image to fit the canvas", "No")
                QQC.DialogButtonBox.buttonRole: QQC.DialogButtonBox.NoRole
                onClicked: fitPrompt.answer(false)
                Keys.onReturnPressed: fitPrompt.answer(false)
                Keys.onEnterPressed: fitPrompt.answer(false)
            }
        }

        onOpened: fitYesButton.forceActiveFocus()
    }

    Connections {
        function onImageFitRequested(document, layerId) {
            if (document === root.document && root.enabled && !fitPrompt.visible
                && (!root.captureMode || root.placingImage))
                fitPrompt.ask(document, layerId);
        }

        target: SpectacleCore
    }

    Connections {
        // A placement committed or cancelled behind the question leaves nothing to answer.
        function onTransformActiveChanged() {
            if (fitPrompt.visible && !fitPrompt.targetDocument.placementActive) {
                fitPrompt.answered = true;
                fitPrompt.close();
            }
        }

        target: fitPrompt.targetDocument
        ignoreUnknownSignals: true
    }

    Shortcut {
        enabled: root.keysEnabled && document && document.selectedItem.hasSelection
        sequence: "Ctrl+T"
        onActivated: {
            if (document.transformActive) {
                document.commitSelectionTransform();
                return;
            }
            // A tool change commits any session, so Select comes first.
            document.tool.type = AnnotationTool.SelectTool;
            document.beginSelectionTransform();
        }
    }

    Instantiator {
        model: ["1", "2", "3", "4", "5", "6", "7", "8", "9", "0"]

        delegate: Shortcut {
            required property string modelData

            enabled: root.keysEnabled
            sequence: modelData
            onActivated: tools.activateSlot(Number(modelData))
        }
    }

    Instantiator {
        model: tools.letters

        delegate: Shortcut {
            required property string modelData

            enabled: root.keysEnabled
            sequence: modelData
            onActivated: tools.activateLetter(modelData)
        }
    }

    Shortcut {
        enabled: root.enabled && root.document !== null && !fitPrompt.visible
        sequences: [StandardKey.Undo]
        onActivated: root.document.undo()
    }

    Shortcut {
        enabled: root.enabled && root.document !== null && !fitPrompt.visible
        sequences: [StandardKey.Redo]
        onActivated: root.document.redo()
    }

}
