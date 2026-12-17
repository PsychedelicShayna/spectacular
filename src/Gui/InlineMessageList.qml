/* SPDX-FileCopyrightText: 2022 Noah Davis <noahadvs@gmail.com>
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

import QtQuick
import QtQuick.Controls as QQC
import org.kde.kirigami as Kirigami
import io.github.psychedelicshayna.spectacular

ListView {
    id: root
    model: InlineMessageModel
    interactive: false
    // Not `height > 0`: a message's implicit height is 0 while its list is hidden, so the
    // list would never grow tall enough to become visible.
    visible: count > 0
    height: implicitHeight
    implicitHeight: contentHeight
    contentWidth: width
    Behavior on height {
        NumberAnimation {
            duration: Kirigami.Units.longDuration
            easing.type: Easing.OutCubic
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
    delegate: Kirigami.InlineMessage {
        id: delegate
        required property int index
        required property var model
        z: -index // stack newer items under older items so there's no ugly visual overlap
        type: {
            const type = model.type
            if (type === InlineMessageModel.Error) {
                return Kirigami.MessageType.Error
            } else if (type === InlineMessageModel.Warning) {
                return Kirigami.MessageType.Warning
            }
            return Kirigami.MessageType.Information
        }
        text: model.text
        visible: true
        position: Kirigami.InlineMessage.Position.Header
        width: root.width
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
        actions: [
            Kirigami.Action {
                visible: delegate.isFileUrl
                icon.name: "document-open-folder"
                text: i18nc("@action:button", "Open Containing Folder")
                onTriggered: InlineMessageModel.openContainingFolder(delegate.messageData)
            },
            Kirigami.Action {
                visible: delegate.dataString !== ""
                displayHint: Kirigami.DisplayHint.IconOnly
                icon.name: "edit-copy"
                text: i18nc("@action:button", "Copy to Clipboard")
                onTriggered: InlineMessageModel.copyToClipboard(delegate.messageData)
            },
            // Not using showCloseButton because it toggles visible on this item.
            // This makes it not work as well with animations from the list view.
            Kirigami.Action {
                id: closeAction
                icon.name: "dialog-close"
                text: i18nc("@action:button close inline notification", "Close")
                onTriggered: delegate.close()
                displayComponent: QQC.ToolButton {
                    display: QQC.AbstractButton.IconOnly
                    action: closeAction
                }
            }
        ]
        onLinkActivated: (link) => Qt.openUrlExternally(link)
        Timer {
            running: switch (delegate.model.type) {
            case InlineMessageModel.Copied:
            case InlineMessageModel.Shared:
                return true
            default:
                return false
            }
            interval: 10000
            onTriggered: delegate.close()
        }
    }
}
