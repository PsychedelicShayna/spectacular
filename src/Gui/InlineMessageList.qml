/* SPDX-FileCopyrightText: 2022 Noah Davis <noahadvs@gmail.com>
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

import QtQuick
import QtQml
import QtQuick.Controls as QQC
import org.kde.kirigami as Kirigami
import io.github.psychedelicshayna.spectacular

ListView {
    id: root
    model: InlineMessageModel
    // DialogPage also uses this list and sizes its window from the implicit height.
    property real maximumHeight: Kirigami.Units.gridUnit * 10
    interactive: contentHeight > height
    boundsBehavior: Flickable.StopAtBounds
    clip: true
    visible: count > 0
    height: implicitHeight
    implicitHeight: Math.min(maximumHeight, Math.max(0, contentHeight))
    contentWidth: width
    QQC.ScrollBar.vertical: QQC.ScrollBar {
        id: messageScrollBar
        interactive: true
        palette.mid: Kirigami.Theme.disabledTextColor
        policy: root.interactive ? QQC.ScrollBar.AlwaysOn : QQC.ScrollBar.AlwaysOff
    }

    // ListView recycles offscreen rows. Expiration belongs to the message,
    // not to the visual delegate that happens to be displaying it.
    Instantiator {
        model: InlineMessageModel
        delegate: Timer {
            required property int index
            required property int type
            running: type === InlineMessageModel.Copied || type === InlineMessageModel.Shared
            interval: 10000
            onTriggered: {
                if (index >= 0)
                    InlineMessageModel.pop(index);
            }
        }
    }

    // New feedback goes at the end of the model. Reveal its first line, not the
    // bottom of potentially many pages of stderr.
    Connections {
        target: InlineMessageModel
        function onRowsInserted() {
            Qt.callLater(() => {
                if (root.count > 0)
                    root.positionViewAtIndex(root.count - 1, ListView.Beginning);
            });
        }
    }
    add: Transition {
        NumberAnimation {
            property: "opacity"
            from: 0
            to: 1
            duration: Kirigami.Units.longDuration
            easing.type: Easing.OutCubic
        }
        NumberAnimation {
            property: "y"
            duration: Kirigami.Units.longDuration
            easing.type: Easing.OutCubic
        }
    }
    populate: Transition {
        NumberAnimation {
            property: "opacity"
            from: 0
            to: 1
            duration: Kirigami.Units.longDuration
            easing.type: Easing.OutCubic
        }
        NumberAnimation {
            property: "y"
            duration: Kirigami.Units.longDuration
            easing.type: Easing.OutCubic
        }
    }
    remove: Transition {
        NumberAnimation {
            property: "opacity"
            from: 1
            to: 0
            duration: Kirigami.Units.longDuration
            easing.type: Easing.OutCubic
        }
        NumberAnimation {
            property: "y"
            duration: Kirigami.Units.longDuration
            easing.type: Easing.OutCubic
        }
    }
    displaced: Transition {
        NumberAnimation {
            property: "y"
            duration: Kirigami.Units.longDuration
            easing.type: Easing.OutCubic
        }
    }
    delegate: QQC.Control {
        id: delegate
        required property int index
        required property var model
        z: -index // stack newer items under older items so there's no ugly visual overlap
        readonly property bool error: model.type === InlineMessageModel.Error
        readonly property bool warning: model.type === InlineMessageModel.Warning
        Accessible.role: Accessible.AlertMessage
        Accessible.name: model.text
        width: root.width
        padding: Kirigami.Units.smallSpacing
        leftPadding: statusIcon.width + padding * 2
        implicitHeight: Math.max(body.implicitHeight, closeButton.implicitHeight, statusIcon.height) + topPadding + bottomPadding
        rightPadding: closeButton.implicitWidth + Kirigami.Units.smallSpacing * 2
            + (root.interactive ? messageScrollBar.implicitWidth : 0)
        background: Rectangle {
            color: Kirigami.Theme.backgroundColor
            Rectangle {
                anchors.fill: parent
                color: delegate.error ? Kirigami.Theme.negativeTextColor
                    : delegate.warning ? Kirigami.Theme.neutralTextColor : Kirigami.Theme.activeTextColor
                opacity: 0.2
            }
        }
        Kirigami.Icon {
            id: statusIcon
            parent: delegate
            anchors.left: parent.left
            anchors.leftMargin: delegate.padding
            y: closeButton.y + (closeButton.height - height) / 2
            width: Kirigami.Units.iconSizes.smallMedium
            height: width
            source: delegate.error ? "dialog-error" : delegate.warning ? "dialog-warning" : "dialog-information"
        }
        // Kirigami.InlineMessage puts actions below multiline text and only wraps
        // between words. Long paths and stderr need wrapping and a pinned close button.
        QQC.ToolButton {
            id: closeButton
            parent: delegate
            anchors.right: parent.right
            anchors.rightMargin: delegate.rightPadding - implicitWidth - Kirigami.Units.smallSpacing
            y: Math.max(0, Math.min(parent.height - height, root.contentY - delegate.y + Kirigami.Units.smallSpacing))
            display: QQC.AbstractButton.IconOnly
            icon.name: "dialog-close"
            text: i18nc("@action:button close inline notification", "Close")
            onClicked: delegate.close()
        }
        // Declared rather than created on demand: this binding re-runs while a replaced
        // window's delegates are being torn down, where creating objects is not possible.
        readonly property var messageData: model.data
        readonly property string dataString: messageData !== null && messageData !== undefined && messageData.toString !== undefined
            ? messageData.toString() : ""
        readonly property bool isFileUrl: dataString.startsWith("file:")
        // A removed delegate stays alive for its exit transition with index -1, and
        // pop(-1) would remove whichever message is newest.
        function close() {
            if (index >= 0)
                InlineMessageModel.pop(index)
        }
        contentItem: Column {
            id: body
            spacing: Kirigami.Units.smallSpacing
            Kirigami.SelectableLabel {
                width: parent.width
                text: delegate.model.text
                wrapMode: Text.Wrap
                onLinkActivated: link => Qt.openUrlExternally(link)
            }
            Kirigami.ActionToolBar {
                width: parent.width
                visible: delegate.dataString !== ""
                actions: [
                    Kirigami.Action {
                        visible: delegate.isFileUrl
                        icon.name: "document-open-folder"
                        text: i18nc("@action:button", "Open Containing Folder")
                        onTriggered: InlineMessageModel.openContainingFolder(delegate.messageData)
                    },
                    Kirigami.Action {
                        displayHint: Kirigami.DisplayHint.IconOnly
                        icon.name: "edit-copy"
                        text: i18nc("@action:button", "Copy to Clipboard")
                        onTriggered: InlineMessageModel.copyToClipboard(delegate.messageData)
                    }
                ]
            }
        }
    }
}
