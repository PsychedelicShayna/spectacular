/* SPDX-FileCopyrightText: 2026 Alexandra Shayna Kömmerling
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import io.github.psychedelicshayna.spectacular

QQC.Pane {
    id: root

    required property var document
    signal closeRequested()

    implicitWidth: Kirigami.Units.gridUnit * 14
    padding: Kirigami.Units.smallSpacing

    contentItem: ColumnLayout {
        spacing: Kirigami.Units.smallSpacing

        RowLayout {
            Layout.fillWidth: true

            Kirigami.Heading {
                Layout.fillWidth: true
                level: 3
                text: i18nc("@title:group", "Layers")
            }
            QQC.ToolButton {
                icon.name: "dialog-close"
                text: i18nc("@action:button", "Close Layers")
                display: QQC.AbstractButton.IconOnly
                onClicked: root.closeRequested()
                QQC.ToolTip.text: text
                QQC.ToolTip.visible: hovered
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

                width: layerList.width
                height: Kirigami.Units.gridUnit * 2
                highlighted: selected
                z: reorderHandler.active ? 2 : 0
                transform: Translate {
                    y: reorderHandler.active ? reorderHandler.translation.y : 0
                }


                contentItem: RowLayout {
                    spacing: Kirigami.Units.smallSpacing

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
                    Kirigami.Icon {
                        source: "handle-sort"
                        Layout.preferredWidth: Kirigami.Units.iconSizes.small
                        Layout.preferredHeight: Kirigami.Units.iconSizes.small
                    }
                }

                TapHandler {
                    id: selectionHandler
                    onTapped: {
                        if (selectionHandler.point.modifiers & (Qt.ControlModifier | Qt.ShiftModifier)) {
                            root.document.toggleLayerSelection(layerDelegate.layerId)
                        } else {
                            root.document.selectLayer(layerDelegate.layerId)
                        }
                    }
                }
                DragHandler {
                    id: reorderHandler
                    target: null
                    xAxis.enabled: false
                    onActiveChanged: {
                        if (active || layerList.count < 2) {
                            return
                        }
                        const deltaRows = Math.round(translation.y / layerDelegate.height)
                        const targetRow = Math.max(0, Math.min(layerList.count - 1,
                                                               layerDelegate.index + deltaRows))
                        root.document.moveLayer(layerDelegate.layerId,
                                                layerList.count - targetRow - 1)
                    }
                }
            }
        }

        Kirigami.Separator {
            Layout.fillWidth: true
        }

        RowLayout {
            Layout.fillWidth: true

            QQC.ToolButton {
                icon.name: "list-add"
                text: i18nc("@action:button", "New Raster Layer")
                display: QQC.AbstractButton.IconOnly
                onClicked: root.document.createRasterLayer()
                QQC.ToolTip.text: text
                QQC.ToolTip.visible: hovered
            }
            QQC.ToolButton {
                icon.name: "edit-delete"
                text: i18nc("@action:button", "Delete Selected Layers")
                display: QQC.AbstractButton.IconOnly
                enabled: root.document.selectedLayerIds.length > 0
                onClicked: root.document.deleteSelectedItem()
                QQC.ToolTip.text: text
                QQC.ToolTip.visible: hovered
            }
            Item {
                Layout.fillWidth: true
            }
            QQC.ToolButton {
                icon.name: "object-group"
                text: i18nc("@action:button", "Merge Selected Layers")
                display: QQC.AbstractButton.IconOnly
                enabled: root.document.mergeSelectionEnabled
                onClicked: root.document.mergeSelectedItems()
                QQC.ToolTip.text: enabled ? text : root.document.mergeSelectionError
                QQC.ToolTip.visible: hovered
            }
        }
    }

    Connections {
        target: root.document
        function onAutoJoinRejected(message) {
            InlineMessageModel.push(InlineMessageModel.Warning, message)
        }
    }
}
