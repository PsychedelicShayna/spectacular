/* SPDX-FileCopyrightText: 2026 Alexandra Shayna Kömmerling
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import QtQuick.Window
import io.github.psychedelicshayna.spectacular
import org.kde.kirigami as Kirigami

QQC.Pane {
    id: root

    implicitWidth: Kirigami.Units.gridUnit * 22
    padding: Kirigami.Units.smallSpacing

    contentItem: ColumnLayout {
        spacing: Kirigami.Units.smallSpacing

        Kirigami.Heading {
            Layout.fillWidth: true
            level: 3
            text: i18nc("@title", "Image History")
        }

        GridView {
            id: historyGrid

            // Cell dimensions deliberately do not depend on the viewport height. Entering
            // the editor only clips this view to a shorter, scrollable area; delegates do
            // not resize or reflow.
            readonly property real thumbnailWidth: Kirigami.Units.gridUnit * 10
            readonly property real thumbnailHeight: Kirigami.Units.gridUnit * 8

            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            model: SpectacleCore.history
            currentIndex: SpectacleCore.history.currentIndex
            cellWidth: thumbnailWidth
            cellHeight: thumbnailHeight
            onCurrentIndexChanged: SpectacleCore.history.currentIndex = currentIndex

            // The wheel scrolls, as it does in every other grid. Selection is a click.

            delegate: Item {
                id: delegateRoot

                required property int index
                required property string historyId
                required property int historyRevision
                required property url historyUrl
                required property string historyOrigin
                required property date historyTimestamp
                required property string historyTitle
                required property bool historyAvailable

                width: historyGrid.cellWidth
                height: historyGrid.cellHeight

                QQC.AbstractButton {
                    id: thumbnailButton

                    anchors.fill: parent
                    anchors.margins: Kirigami.Units.smallSpacing
                    checkable: true
                    checked: delegateRoot.index === historyGrid.currentIndex
                    onClicked: {
                        if (SpectacleCore.historyVisible)
                            SpectacleCore.previewHistory(delegateRoot.index);
                        else
                            SpectacleCore.history.currentIndex = delegateRoot.index;
                    }
                    onDoubleClicked: {
                        if (delegateRoot.historyAvailable)
                            SpectacleCore.openSelectedHistory();
                    }
                    QQC.ToolTip.visible: hovered
                    QQC.ToolTip.text: delegateRoot.historyAvailable
                        ? delegateRoot.historyUrl.toString()
                        : i18nc("@info:tooltip", "File unavailable")


                    // AbstractButton draws no background of its own, so selection and
                    // hover would otherwise be completely invisible.
                    background: Rectangle {
                        radius: Kirigami.Units.smallSpacing
                        color: thumbnailButton.checked ? Kirigami.Theme.highlightColor
                             : thumbnailButton.hovered ? Kirigami.Theme.hoverColor
                             : "transparent"
                        opacity: thumbnailButton.checked ? 0.35 : 0.25
                        border.width: thumbnailButton.checked ? 1 : 0
                        border.color: Kirigami.Theme.highlightColor
                    }
                    DragHandler {
                        target: null
                        enabled: delegateRoot.historyAvailable
                        onActiveChanged: {
                            if (active) {
                                SpectacleCore.history.currentIndex = delegateRoot.index;
                                contextWindow.startHistoryDrag(delegateRoot.historyUrl);
                            }
                        }
                    }

                    contentItem: ColumnLayout {
                        spacing: Kirigami.Units.smallSpacing

                        Image {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            source: delegateRoot.historyAvailable
                                ? "image://historythumbnail/" + delegateRoot.historyId + "/" + delegateRoot.historyRevision : ""
                            sourceSize: Qt.size(Math.round(width * Screen.devicePixelRatio),
                                                Math.round(height * Screen.devicePixelRatio))
                            fillMode: Image.PreserveAspectFit
                            asynchronous: true
                        }

                        QQC.Label {
                            Layout.fillWidth: true
                            text: delegateRoot.historyTitle
                            horizontalAlignment: Text.AlignHCenter
                            elide: Text.ElideMiddle
                        }

                        QQC.Label {
                            Layout.fillWidth: true
                            text: Qt.formatDateTime(delegateRoot.historyTimestamp, Locale.ShortFormat)
                            horizontalAlignment: Text.AlignHCenter
                            color: Kirigami.Theme.disabledTextColor
                            font.pointSize: Kirigami.Theme.smallFont.pointSize
                        }
                    }
                }
            }

            Kirigami.PlaceholderMessage {
                anchors.centerIn: parent
                width: Math.max(0, parent.width - Kirigami.Units.largeSpacing * 2)
                visible: historyGrid.count === 0
                icon.name: "view-history"
                text: i18nc("@info", "No images in history yet")
                explanation: i18nc("@info", "Accepted captures will appear here automatically.")
            }

            QQC.ScrollBar.vertical: QQC.ScrollBar {
            }
        }
    }
}
