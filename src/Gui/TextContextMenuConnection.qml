/* SPDX-FileCopyrightText: 2023 Noah Davis <noahadvs@gmail.com>
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

import QtQuick
import io.github.psychedelicshayna.spectacular

// Opens the text context menu on a right click inside `target`, a TextInput or TextEdit.
// The right press is taken here before the text item sees it: a text item moves its cursor
// on any press, which would drop the selection the menu's Copy and Cut act on.
MouseArea {
    required property Item target

    parent: target
    anchors.fill: parent
    acceptedButtons: Qt.RightButton
    cursorShape: Qt.IBeamCursor
    onPressed: TextContextMenu.popup(target)
}
