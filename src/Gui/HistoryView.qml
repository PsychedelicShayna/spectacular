/* SPDX-FileCopyrightText: 2026 Alexandra Shayna Kömmerling
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

import QtQuick
import QtQuick.Controls as QQC
import QtQuick.Layouts
import QtQuick.Window
import io.github.psychedelicshayna.spectacular
import org.kde.kirigami as Kirigami

QQC.SplitView {
    id: root

    readonly property bool hasSelection: SpectacleCore.history.currentIndex >= 0
    readonly property bool selectionAvailable: SpectacleCore.history.currentAvailable

    orientation: Qt.Horizontal

    QQC.Pane {
        QQC.SplitView.fillWidth: true
        QQC.SplitView.minimumWidth: Kirigami.Units.gridUnit * 16

        contentItem: ColumnLayout {
            spacing: Kirigami.Units.largeSpacing

            Item {
                Layout.fillWidth: true
                Layout.fillHeight: true

                Image {
                    anchors.fill: parent
                    anchors.margins: Kirigami.Units.largeSpacing
                    source: root.selectionAvailable ? SpectacleCore.history.currentUrl : ""
                    fillMode: Image.PreserveAspectFit
                    asynchronous: true
                    cache: false
                }

                Kirigami.PlaceholderMessage {
                    anchors.centerIn: parent
                    width: Math.min(parent.width, Kirigami.Units.gridUnit * 22)
                    visible: !root.hasSelection || !root.selectionAvailable
                    icon.name: root.hasSelection ? "image-missing" : "view-history"
                    text: root.hasSelection ? i18nc("@info", "This history file is unavailable") : i18nc("@info", "No images in history yet")
                    explanation: root.hasSelection ? i18nc("@info", "The record is preserved, but its original file could not be found.") : i18nc("@info", "Accepted captures will appear here automatically.")
                }

            }

            QQC.Label {
                Layout.fillWidth: true
                visible: root.hasSelection
                text: SpectacleCore.history.currentTitle
                horizontalAlignment: Text.AlignHCenter
                elide: Text.ElideMiddle
                font.bold: true
            }

            RowLayout {
                Layout.alignment: Qt.AlignHCenter

                QQC.Button {
                    text: i18nc("@action:button", "Open")
                    icon.name: "document-open"
                    enabled: root.selectionAvailable
                    onClicked: SpectacleCore.openSelectedHistory()
                }

                QQC.Button {
                    text: i18nc("@action:button", "Copy")
                    icon.name: "edit-copy"
                    enabled: root.selectionAvailable
                    onClicked: contextWindow.copyImage()
                }

                QQC.Button {
                    text: i18nc("@action:button", "Save As…")
                    icon.name: "document-save-as"
                    enabled: root.selectionAvailable
                    onClicked: contextWindow.saveAs()
                }

                ExportMenuButton {
                    enabled: root.selectionAvailable
                }

            }

        }

    }

    QQC.Pane {
        QQC.SplitView.preferredWidth: Kirigami.Units.gridUnit * 22
        QQC.SplitView.minimumWidth: Kirigami.Units.gridUnit * 12

        contentItem: ColumnLayout {
            Kirigami.Heading {
                Layout.fillWidth: true
                level: 2
                text: i18nc("@title", "Image History")
            }

            GridView {
                id: historyGrid

                Layout.fillWidth: true
                Layout.fillHeight: true
                clip: true
                model: SpectacleCore.history
                currentIndex: SpectacleCore.history.currentIndex
                cellWidth: Math.max(Kirigami.Units.gridUnit * 8, width / Math.max(1, Math.floor(width / (Kirigami.Units.gridUnit * 9))))
                cellHeight: Kirigami.Units.gridUnit * 8
                onCurrentIndexChanged: SpectacleCore.history.currentIndex = currentIndex

                WheelHandler {
                    target: null
                    onWheel: event => {
                        if (event.angleDelta.y === 0 || SpectacleCore.history.count === 0)
                            return;

                        const direction = event.angleDelta.y < 0 ? 1 : -1;
                        const nextIndex = Math.max(0, Math.min(SpectacleCore.history.count - 1, historyGrid.currentIndex + direction));
                        historyGrid.currentIndex = nextIndex;
                        historyGrid.positionViewAtIndex(nextIndex, GridView.Contain);
                    }
                }

                delegate: Item {
                    id: delegateRoot

                    required property int index
                    required property string historyId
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
                        enabled: true
                        onClicked: historyGrid.currentIndex = delegateRoot.index
                        onDoubleClicked: {
                            if (delegateRoot.historyAvailable)
                                SpectacleCore.openSelectedHistory();

                        }
                        QQC.ToolTip.visible: hovered
                        QQC.ToolTip.text: delegateRoot.historyAvailable ? delegateRoot.historyUrl.toString() : i18nc("@info:tooltip", "File unavailable")

                        DragHandler {
                            target: null
                            enabled: delegateRoot.historyAvailable
                            onActiveChanged: {
                                if (active) {
                                    historyGrid.currentIndex = delegateRoot.index;
                                    contextWindow.startDrag();
                                }
                            }
                        }

                        contentItem: ColumnLayout {
                            spacing: Kirigami.Units.smallSpacing

                            Image {
                                Layout.fillWidth: true
                                Layout.fillHeight: true
                                source: delegateRoot.historyAvailable ? "image://historythumbnail/" + delegateRoot.historyId : ""
                                sourceSize: Qt.size(Math.round(width * Screen.devicePixelRatio), Math.round(height * Screen.devicePixelRatio))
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

                QQC.ScrollBar.vertical: QQC.ScrollBar {
                }

            }

        }

    }

}
