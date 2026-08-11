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

    required property var document

    signal closeRequested()

    implicitWidth: Kirigami.Units.gridUnit * 14
    padding: Kirigami.Units.smallSpacing

    component LockButton: QQC.Button {
        Layout.preferredWidth: Math.max(implicitHeight, Kirigami.Units.gridUnit * 1.4)
        checkable: true
        flat: true
        QQC.ToolTip.visible: hovered
    }

    Connections {
        function onAutoJoinRejected(message) {
            InlineMessageModel.push(InlineMessageModel.Warning, message);
        }

        target: root.document
    }

    Connections {
        target: root
        function onDocumentChanged() {
            layerList.positionViewAtBeginning();
        }
    }

    contentItem: ColumnLayout {
        spacing: Kirigami.Units.smallSpacing

        RowLayout {
            Layout.fillWidth: true

            Kirigami.Heading {
                Layout.fillWidth: true
                level: 3
                text: i18nc("@title:group", "Layers")
            }

            QQC.Button {
                text: i18nc("@action:button", "Close")
                onClicked: root.closeRequested()
            }

        }

        QQC.Switch {
            Layout.fillWidth: true
            text: i18nc("@option:check", "Auto-join drawing")
            checked: root.document.autoJoinEnabled
            onClicked: root.document.autoJoinEnabled = checked
        }

        Kirigami.Separator {
            Layout.fillWidth: true
        }

        ListView {
            id: layerList

            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: Kirigami.Units.smallSpacing
            model: root.document.layerModel
            onModelChanged: positionViewAtBeginning()

            Kirigami.PlaceholderMessage {
                anchors.centerIn: parent
                width: parent.width - Kirigami.Units.largeSpacing * 2
                visible: layerList.count === 0
                text: i18nc("@info", "No layers yet")
                explanation: i18nc("@info", "Draw on the image or create an empty raster layer.")
            }

            delegate: QQC.ItemDelegate {
                id: layerDelegate

                required property int index
                required property var layerId
                required property int kind
                required property string label
                required property int zIndex
                required property bool selected
                required property bool primary
                required property bool layerLocked
                required property bool contentLocked
                required property bool propertyLocked
                required property bool hidden

                width: layerList.width
                height: Kirigami.Units.gridUnit * 2.5
                highlighted: selected
                z: reorderHandler.active ? 2 : 0
                onClicked: {
                    if (Qt.application.keyboardModifiers & (Qt.ControlModifier | Qt.ShiftModifier))
                        root.document.toggleLayerSelection(layerDelegate.layerId);
                    else
                        root.document.selectLayer(layerDelegate.layerId);
                    // A layer click is an object-editing action. Switch to the
                    // selection tool so shared option routing targets the selected
                    // wrapper rather than the previously active drawing tool.
                    root.document.tool.type = AnnotationTool.SelectTool;
                }

                TapHandler {
                    acceptedButtons: Qt.RightButton
                    onTapped: layerContextMenu.popup()
                }

                QQC.Menu {
                    id: layerContextMenu

                    QQC.MenuItem {
                        text: i18nc("@action:inmenu", "Transform")
                        onTriggered: {
                            root.document.selectLayer(layerDelegate.layerId);
                            root.document.tool.type = AnnotationTool.SelectTool;
                            root.document.beginSelectionTransform();
                        }
                    }

                    QQC.MenuItem {
                        text: i18nc("@action:inmenu", "Rasterize Layer")
                        enabled: layerDelegate.kind !== LayerKind.Raster
                        onTriggered: SpectacleCore.annotationDocument.rasterizeLayer(layerDelegate.layerId)
                    }
                }


                DragHandler {
                    // Row 0 is the topmost layer; the store is ordered bottom-up.
                    // The handler belongs to the delegate, rather than the decorative
                    // handle, so a vertical drag beginning anywhere on a row reorders it.
                    id: reorderHandler

                    property real finalTranslationY: 0

                    target: null
                    xAxis.enabled: false
                    cursorShape: Qt.ClosedHandCursor
                    // The enclosing ListView also claims vertical drags. Take its grab
                    // only after this row's drag threshold is crossed; dragging empty
                    // ListView space therefore remains a normal flick.
                    grabPermissions: PointerHandler.CanTakeOverFromAnything
                    onTranslationChanged: {
                        if (active)
                            finalTranslationY = translation.y;
                    }
                    onActiveChanged: {
                        layerList.interactive = !active;
                        if (active) {
                            finalTranslationY = 0;
                            return;
                        }
                        if (layerList.count < 2)
                            return;

                        const rowStride = layerDelegate.height + layerList.spacing;
                        const deltaRows = Math.round(finalTranslationY / rowStride);
                        if (deltaRows === 0)
                            return;

                        const targetRow = Math.max(0, Math.min(layerList.count - 1,
                                                               layerDelegate.index + deltaRows));
                        if (targetRow !== layerDelegate.index)
                            root.document.moveLayer(layerDelegate.layerId,
                                                    layerList.count - targetRow - 1);
                    }
                }

                transform: Translate {
                    y: reorderHandler.active ? reorderHandler.translation.y : 0
                }

                contentItem: RowLayout {
                    spacing: Kirigami.Units.smallSpacing

                    QQC.ToolButton {
                        checkable: true
                        checked: !layerDelegate.hidden
                        display: QQC.AbstractButton.IconOnly
                        icon.name: checked ? "view-visible" : "view-hidden"
                        onToggled: root.document.setLayerHidden(layerDelegate.layerId, !checked)
                        QQC.ToolTip.text: checked
                            ? i18nc("@info:tooltip", "Hide layer")
                            : i18nc("@info:tooltip", "Show layer")
                        QQC.ToolTip.visible: hovered
                        Accessible.name: QQC.ToolTip.text
                    }

                    Kirigami.Icon {
                        source: layerDelegate.kind >= 10 ? "image-x-generic" : "draw-freehand"
                        Layout.preferredWidth: Kirigami.Units.iconSizes.smallMedium
                        Layout.preferredHeight: Kirigami.Units.iconSizes.smallMedium
                    }

                    QQC.Label {
                        Layout.fillWidth: true
                        text: layerDelegate.label
                        elide: Text.ElideRight
                        font.bold: layerDelegate.primary
                    }

                    QQC.Label {
                        text: layerDelegate.zIndex + 1
                        color: palette.placeholderText
                        Accessible.name: i18nc("@info:accessibility", "Layer position %1", text)
                    }

                    LockButton {
                        text: i18nc("@action:button single letter, locks the layer against deletion", "L")
                        checked: layerDelegate.layerLocked
                        enabled: layerDelegate.zIndex > 0 || !layerDelegate.layerLocked
                        onToggled: root.document.setLayerLocked(layerDelegate.layerId, checked)
                        QQC.ToolTip.text: i18nc("@info:tooltip", "Layer lock: protect this layer from deletion. The bottom layer is always protected.")
                        Accessible.name: QQC.ToolTip.text
                    }

                    LockButton {
                        text: i18nc("@action:button single letter, locks the layer contents", "C")
                        checked: layerDelegate.contentLocked
                        onToggled: root.document.setContentLocked(layerDelegate.layerId, checked)
                        QQC.ToolTip.text: i18nc("@info:tooltip", "Content lock: stop drawing from being burned into this layer.")
                        Accessible.name: QQC.ToolTip.text
                    }

                    LockButton {
                        text: i18nc("@action:button single letter, locks the layer properties", "P")
                        checked: layerDelegate.propertyLocked
                        onToggled: root.document.setPropertyLocked(layerDelegate.layerId, checked)
                        QQC.ToolTip.text: i18nc("@info:tooltip", "Property lock: freeze this layer's properties, including its position on the canvas.")
                        Accessible.name: QQC.ToolTip.text
                    }

                    Kirigami.Icon {
                        id: dragHandle

                        source: "handle-sort"
                        Layout.preferredWidth: Kirigami.Units.iconSizes.small
                        Layout.preferredHeight: Kirigami.Units.iconSizes.small
                        opacity: reorderHandler.active ? 1 : 0.6


                    }

                }

            }

        }

        Kirigami.Separator {
            Layout.fillWidth: true
        }

        RowLayout {
            Layout.fillWidth: true

            QQC.Button {
                text: i18nc("@action:button", "New Layer")
                onClicked: root.document.createRasterLayer()
            }

            QQC.Button {
                text: i18nc("@action:button", "Delete")
                enabled: root.document.selectedLayerIds.length > 0
                onClicked: root.document.deleteSelectedItem()
            }

            Item {
                Layout.fillWidth: true
            }

            QQC.Button {
                text: i18nc("@action:button", "Join Selected")
                enabled: root.document.mergeSelectionEnabled
                onClicked: root.document.mergeSelectedItems()
                QQC.ToolTip.text: enabled ? i18nc("@info:tooltip", "Burn the selected layers into one raster layer.") : root.document.mergeSelectionError
                QQC.ToolTip.visible: hovered
            }

        }

    }

}
