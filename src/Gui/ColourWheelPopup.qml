/* SPDX-FileCopyrightText: 2026 Alexandra Shayna Kömmerling
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

import QtQuick
import QtQuick.Controls as QQC2
import org.kde.kirigami as Kirigami
import io.github.psychedelicshayna.spectacular

Item {
    id: root

    property bool colourCapableTool: true
    readonly property alias opened: popup.opened

    signal colourPicked(color colour)

    function open(x, y) {
        if (!colourCapableTool) {
            return
        }
        popup.x = x - popup.width / 2
        popup.y = y - popup.height / 2
        popup.open()
    }

    AnnotationOptions.Palette {
        id: colourPalette
    }

    QQC2.Popup {
        id: popup

        width: Kirigami.Units.gridUnit * 8
        height: width
        padding: 0
        modal: false
        focus: true
        closePolicy: QQC2.Popup.CloseOnEscape | QQC2.Popup.CloseOnPressOutside

        background: Item {}

        Repeater {
            model: colourPalette.presets

            delegate: Rectangle {
                required property color modelData
                required property int index

                readonly property real angle: (Math.PI * 2 * index / 10) - Math.PI / 2
                readonly property real orbit: popup.width * 0.34

                width: Kirigami.Units.gridUnit * 1.5
                height: width
                radius: width / 2
                x: popup.width / 2 + Math.cos(angle) * orbit - width / 2
                y: popup.height / 2 + Math.sin(angle) * orbit - height / 2
                color: modelData
                border.width: mouseArea.containsMouse ? 3 : 1
                border.color: colourPalette.contrastColour(modelData)

                MouseArea {
                    id: mouseArea

                    anchors.fill: parent
                    hoverEnabled: true
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        root.colourPicked(parent.color)
                        popup.close()
                    }
                }
            }
        }
    }
}
