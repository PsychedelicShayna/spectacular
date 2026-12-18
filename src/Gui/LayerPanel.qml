/* SPDX-FileCopyrightText: 2026 Alexandra Shayna Kömmerling
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import org.kde.kirigami as Kirigami
import org.kollage

QQC.Pane {
    id: root

    required property var document

    readonly property bool hasSelectionGeometry: {
        if (!document)
            return false;
        const bounds = document.selectionBounds;
        return bounds.width > 0 || bounds.height > 0;
    }

    // D31 from the layer menu. Select comes first: a tool change commits any session.
    // A layer with nothing to transform, such as an empty paint layer, is only selected: the
    // document would refuse it, and the tool stays as it was.
    function transformLayer(layerId) {
        document.selectLayer(layerId);
        if (!hasSelectionGeometry)
            return;
        document.tool.type = AnnotationTool.SelectTool;
        document.beginSelectionTransform();
    }

    signal closeRequested()

    implicitWidth: Kirigami.Units.gridUnit * 14
    padding: Kirigami.Units.smallSpacing

    component LockButton: QQC.ToolButton {
        checkable: true
        QQC.ToolTip.visible: hovered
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
            enabled: !!root.document
            checked: root.document?.autoJoinEnabled ?? false
            onClicked: root.document.autoJoinEnabled = checked
        }

        Kirigami.Separator {
            Layout.fillWidth: true
        }

        ListView {
            id: layerList

            Layout.fillWidth: true
            Layout.fillHeight: true
            // Let the horizontal panel frame size to the native row controls
            // as well as the header and footer, leaving room for the layer name.
            implicitWidth: currentItem?.implicitWidth ?? 0
            clip: true
            spacing: Kirigami.Units.smallSpacing
            model: root.document?.layerModel ?? null
            // The row being dragged to a new position. The list must not flick meanwhile; a
            // row destroyed mid-drag clears this by itself.
            property Item reorderingRow: null
            interactive: reorderingRow === null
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

                // Whether this row is known to have nothing to transform. Kollage reports a
                // layer's extent only for the selection, so that is known for this row only when
                // it is the whole selection; any other paint layer may still be empty, which
                // transformLayer then leaves untransformed.
                readonly property bool knownEmpty: selected && !!root.document
                    && !root.document.multipleSelection && !root.hasSelectionGeometry

                function selectRow(modifiers) {
                    if (modifiers & (Qt.ControlModifier | Qt.ShiftModifier))
                        root.document.toggleLayerSelection(layerId);
                    else
                        root.document.selectLayer(layerId);
                }

                width: layerList.width
                height: implicitHeight
                highlighted: selected
                z: reorderHandler.active ? 2 : 0
                Accessible.name: label
                onClicked: selectRow(Qt.NoModifier)
                Keys.onPressed: event => {
                    if (!layerDelegate.activeFocus)
                        return;
                    if (event.key === Qt.Key_Menu
                        || (event.key === Qt.Key_F10 && (event.modifiers & Qt.ShiftModifier))) {
                        event.accepted = true;
                        if (!event.isAutoRepeat)
                            layerContextMenu.popup(layerDelegate, 0, layerDelegate.height);
                    } else if (event.key === Qt.Key_Return || event.key === Qt.Key_Enter
                               || (event.key === Qt.Key_Space
                                   && (event.modifiers & (Qt.ControlModifier | Qt.ShiftModifier)))) {
                        event.accepted = true;
                        if (!event.isAutoRepeat)
                            layerDelegate.selectRow(event.modifiers);
                    }
                }

                // ItemDelegate.clicked carries no event. Handle only the row's
                // pointer clicks here; the controls above this area keep their own clicks.
                MouseArea {
                    anchors.fill: parent
                    onClicked: mouse => {
                        layerDelegate.forceActiveFocus(Qt.MouseFocusReason);
                        layerDelegate.selectRow(mouse.modifiers);
                    }
                }

                TapHandler {
                    acceptedButtons: Qt.RightButton
                    onTapped: layerContextMenu.popup()
                }

                QQC.Menu {
                    id: layerContextMenu

                    QQC.MenuItem {
                        text: i18nc("@action:inmenu", "Transform")
                        enabled: !layerDelegate.hidden && !layerDelegate.layerLocked
                            && !layerDelegate.propertyLocked && !layerDelegate.knownEmpty
                        onTriggered: root.transformLayer(layerDelegate.layerId)
                    }

                    QQC.MenuItem {
                        text: i18nc("@action:inmenu", "Rasterize Layer")
                        enabled: layerDelegate.kind !== LayerKind.Raster && !layerDelegate.layerLocked
                            && !layerDelegate.contentLocked && !layerDelegate.knownEmpty
                        onTriggered: root.document.rasterizeLayer(layerDelegate.layerId)
                    }
                }

                DragHandler {
                    id: reorderHandler

                    target: null
                    xAxis.enabled: false
                    cursorShape: Qt.ClosedHandCursor
                    // Take over only after a vertical drag crosses the threshold.
                    // The row or child button loses its click when its grab is stolen.
                    grabPermissions: PointerHandler.CanTakeOverFromAnything
                    onActiveChanged: {
                        if (active)
                            layerList.reorderingRow = layerDelegate;
                        else if (layerList.reorderingRow === layerDelegate)
                            layerList.reorderingRow = null;
                    }
                    onGrabChanged: (transition, point) => {
                        if (transition !== PointerDevice.UngrabExclusive || point.state !== EventPoint.Released
                            || layerList.count < 2)
                            return;

                        const rowStride = layerDelegate.height + layerList.spacing;
                        const dy = point.scenePosition.y - point.scenePressPosition.y;
                        const deltaRows = Math.sign(dy) * Math.round(Math.abs(dy) / rowStride);

                        const targetRow = Math.max(0, Math.min(layerList.count - 1,
                                                               layerDelegate.index + deltaRows));
                        // The list is top-down; the document's z-order is bottom-up.
                        if (targetRow !== layerDelegate.index)
                            root.document.moveLayer(layerDelegate.layerId,
                                                    layerList.count - targetRow - 1);
                    }
                }

                transform: Translate {
                    y: reorderHandler.active
                        ? reorderHandler.centroid.scenePosition.y - reorderHandler.centroid.scenePressPosition.y : 0
                }

                contentItem: RowLayout {
                    z: 1
                    spacing: Kirigami.Units.smallSpacing

                    QQC.ToolButton {
                        checkable: true
                        checked: !layerDelegate.hidden
                        display: QQC.AbstractButton.IconOnly
                        icon.name: checked ? "view-visible" : "view-hidden"
                        onClicked: root.document.setLayerHidden(layerDelegate.layerId, !checked)
                        QQC.ToolTip.text: checked
                            ? i18nc("@info:tooltip", "Hide layer")
                            : i18nc("@info:tooltip", "Show layer")
                        QQC.ToolTip.visible: hovered
                        Accessible.name: QQC.ToolTip.text
                    }

                    Kirigami.Icon {
                        source: layerDelegate.kind === LayerKind.Image || layerDelegate.kind === LayerKind.Raster
                            ? "image-x-generic" : "draw-freehand"
                        Layout.preferredWidth: Kirigami.Units.iconSizes.smallMedium
                        Layout.preferredHeight: Kirigami.Units.iconSizes.smallMedium
                    }

                    QQC.Label {
                        Layout.fillWidth: true
                        Layout.minimumWidth: Kirigami.Units.gridUnit * 4
                        Layout.preferredWidth: Layout.minimumWidth
                        text: layerDelegate.label
                        elide: Text.ElideRight
                        font.bold: layerDelegate.primary
                        QQC.ToolTip.text: text
                        QQC.ToolTip.visible: truncated && labelHover.hovered
                        HoverHandler { id: labelHover }
                    }

                    QQC.Label {
                        text: layerDelegate.zIndex + 1
                        color: palette.placeholderText
                        Accessible.name: i18nc("@info:accessibility", "Layer position %1", text)
                    }

                    LockButton {
                        text: i18nc("@action:button single letter, locks the layer against deletion", "L")
                        checked: layerDelegate.layerLocked
                        onClicked: root.document.setLayerLocked(layerDelegate.layerId, checked)
                        QQC.ToolTip.text: i18nc("@info:tooltip", "Layer lock: also locks content and properties, and prevents deletion and canvas picking.")
                        Accessible.name: QQC.ToolTip.text
                    }

                    LockButton {
                        text: i18nc("@action:button single letter, locks the layer contents", "C")
                        checked: layerDelegate.contentLocked
                        onClicked: root.document.setContentLocked(layerDelegate.layerId, checked)
                        QQC.ToolTip.text: i18nc("@info:tooltip", "Content lock: prevents painting, erasing, embedding, joining, rasterizing, and editing text.")
                        Accessible.name: QQC.ToolTip.text
                    }

                    LockButton {
                        text: i18nc("@action:button single letter, locks the layer properties", "P")
                        checked: layerDelegate.propertyLocked
                        onClicked: root.document.setPropertyLocked(layerDelegate.layerId, checked)
                        QQC.ToolTip.text: i18nc("@info:tooltip", "Property lock: prevents changing position, size, rotation, and style.")
                        Accessible.name: QQC.ToolTip.text
                    }

                    Kirigami.Icon {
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
                enabled: !!root.document
                onClicked: root.document.createRasterLayer()
            }

            QQC.Button {
                text: i18nc("@action:button", "Delete")
                // selectionChanged also notifies lock changes for the same selection.
                enabled: root.document?.selectedLayerIds.some(id => !root.document.isLayerLocked(id)) ?? false
                onClicked: root.document.deleteSelectedItem()
            }

            Item {
                Layout.fillWidth: true
            }

            QQC.Button {
                text: i18nc("@action:button", "Join Selected")
                enabled: (root.document?.mergeSelectionEnabled ?? false) && root.hasSelectionGeometry
                onClicked: root.document.mergeSelectedItems()
                QQC.ToolTip.text: root.document?.mergeSelectionError
                    || (enabled ? i18nc("@info:tooltip", "Burn the selected layers into one raster layer.")
                                : i18nc("@info:tooltip", "The selected layers have no visible content."))
                QQC.ToolTip.visible: hovered
            }

        }

    }

}
