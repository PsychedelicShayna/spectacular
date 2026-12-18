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

    // In edit mode a click only selects; in viewer mode it also previews.
    property bool editing: false
    // While the entry menu is open, the arrow keys belong to it.
    readonly property bool menuOpen: entryMenu.visible

    implicitWidth: Kirigami.Units.gridUnit * 22
    padding: Kirigami.Units.smallSpacing

    // One menu for every thumbnail. It remembers the entry it was opened for, and a model
    // reset closes it, so an action never lands on whatever moved into that row.
    QQC.Menu {
        id: entryMenu

        property int row: -1
        property bool available: false
        property var hooks: []

        function openFor(row, available) {
            entryMenu.row = row;
            entryMenu.available = available;
            hooks = contextWindow.historyHooks();
            popup();
        }

        onClosed: row = -1

        QQC.MenuItem {
            icon.name: "document-edit"
            text: i18nc("@action:inmenu", "Open in Tab")
            enabled: entryMenu.available
            onTriggered: SpectacleCore.history.openInTab(entryMenu.row)
        }

        QQC.MenuItem {
            icon.name: "edit-copy"
            text: i18nc("@action:inmenu", "Copy Image")
            enabled: entryMenu.available
            onTriggered: SpectacleCore.history.copyImage(entryMenu.row)
        }

        QQC.MenuItem {
            icon.name: "edit-copy-path"
            text: i18nc("@action:inmenu", "Copy Path")
            enabled: entryMenu.available
            onTriggered: SpectacleCore.history.copyPath(entryMenu.row)
        }

        QQC.MenuItem {
            icon.name: "document-open-folder"
            text: i18nc("@action:inmenu", "Show in Folder")
            enabled: entryMenu.available
            onTriggered: SpectacleCore.history.showInFolder(entryMenu.row)
        }

        QQC.Menu {
            id: hookMenu

            title: i18nc("@title:menu", "Run Hook")
            icon.name: "system-run"
            // A submenu's icon is otherwise drawn at its source size, far larger than its siblings'.
            icon.width: Kirigami.Units.iconSizes.small
            icon.height: Kirigami.Units.iconSizes.small
            enabled: entryMenu.available

            Instantiator {
                model: entryMenu.hooks

                delegate: QQC.MenuItem {
                    required property var modelData

                    icon.name: modelData.icon || "system-run"
                    text: modelData.name
                    onTriggered: SpectacleCore.history.runHook(entryMenu.row, modelData.id)
                }
                onObjectAdded: (index, object) => hookMenu.insertItem(index, object)
                onObjectRemoved: (index, object) => hookMenu.removeItem(object)
            }

            QQC.MenuItem {
                visible: entryMenu.hooks.length === 0
                height: visible ? implicitHeight : 0
                enabled: false
                text: i18nc("@info:inmenu", "No hooks are enabled")
            }
        }

        QQC.MenuSeparator {}

        QQC.MenuItem {
            icon.name: "edit-clear-history"
            text: i18nc("@action:inmenu", "Remove from History")
            onTriggered: SpectacleCore.history.forget(entryMenu.row)
        }

        QQC.MenuItem {
            icon.name: "user-trash"
            text: i18nc("@action:inmenu", "Move to Trash")
            enabled: entryMenu.available
            onTriggered: SpectacleCore.history.moveToTrash(entryMenu.row)
        }

        QQC.MenuItem {
            icon.name: "edit-cut"
            text: i18nc("@action:inmenu", "Copy && Eject")
            enabled: entryMenu.available
            onTriggered: SpectacleCore.history.copyAndEject(entryMenu.row)
        }
    }

    Connections {
        target: SpectacleCore.history

        // The menu acts on a row number, which a reset or a removal may give to another file.
        function onModelReset() {
            entryMenu.close();
        }
        function onCountChanged() {
            entryMenu.close();
        }
        // Stepping in the viewer, or a click in the editor, keeps the selected thumbnail in view.
        function onCurrentIndexChanged() {
            const row = SpectacleCore.history.currentIndex;
            if (row >= 0 && row < historyGrid.count)
                historyGrid.positionViewAtIndex(row, GridView.Contain);
        }
    }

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
            // Selection lives in the history model and is only shown here. Keyboard
            // navigation belongs to the viewer, which steps through the same order.
            keyNavigationEnabled: false
            currentIndex: -1
            cellWidth: thumbnailWidth
            cellHeight: thumbnailHeight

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
                    checkable: false
                    // The viewer highlights what it shows, which may be a tab's own file; the
                    // editor highlights its own selection.
                    checked: root.editing ? delegateRoot.index === SpectacleCore.history.currentIndex
                                          : delegateRoot.historyUrl.toString() === SpectacleCore.viewerSubjectUrl.toString()
                    // Right-click opens the entry menu without changing the selection.
                    TapHandler {
                        acceptedButtons: Qt.RightButton
                        onTapped: entryMenu.openFor(delegateRoot.index, delegateRoot.historyAvailable)
                    }
                    onClicked: {
                        if (root.editing)
                            SpectacleCore.history.currentIndex = delegateRoot.index;
                        else
                            SpectacleCore.previewHistory(delegateRoot.index);
                    }
                    onDoubleClicked: {
                        if (delegateRoot.historyAvailable)
                            SpectacleCore.history.openInTab(delegateRoot.index);
                    }
                    QQC.ToolTip.visible: hovered && !entryMenu.visible
                    QQC.ToolTip.delay: Kirigami.Units.toolTipDelay
                    QQC.ToolTip.text: delegateRoot.historyAvailable
                        ? decodeURIComponent(delegateRoot.historyUrl.toString().replace(/^file:\/\//, ""))
                        : i18nc("@info:tooltip", "File unavailable")

                    // AbstractButton draws no background of its own. The selection keeps a
                    // full-strength outline so it reads under any palette.
                    background: Rectangle {
                        radius: Kirigami.Units.smallSpacing
                        color: thumbnailButton.checked ? Qt.alpha(Kirigami.Theme.highlightColor, 0.3)
                             : thumbnailButton.hovered ? Qt.alpha(Kirigami.Theme.hoverColor, 0.25)
                             : "transparent"
                        border.width: thumbnailButton.checked ? 2 : 0
                        border.color: Kirigami.Theme.highlightColor
                    }

                    // A drag carries the file itself; it does not change the selection.
                    DragHandler {
                        target: null
                        acceptedButtons: Qt.LeftButton
                        enabled: delegateRoot.historyAvailable
                        onActiveChanged: {
                            if (active)
                                contextWindow.startHistoryDrag(delegateRoot.historyUrl);
                        }
                    }

                    contentItem: ColumnLayout {
                        spacing: Kirigami.Units.smallSpacing

                        Image {
                            Layout.fillWidth: true
                            Layout.fillHeight: true
                            // The entry's revision is part of the key: an entry whose file
                            // was replaced must not show the old thumbnail.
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
