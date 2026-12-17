/* SPDX-FileCopyrightText: 2023 Noah Davis <noahadvs@gmail.com>
 * SPDX-License-Identifier: LGPL-2.0-or-later
 */

import QtQuick
import io.github.psychedelicshayna.spectacular

// Opens the text context menu on a right click inside `target`, a TextInput or TextEdit.
// Text items have no pressed signal, so a tap handler on the item itself is used.
TapHandler {
    parent: target
    acceptedButtons: Qt.RightButton
    onTapped: TextContextMenu.popup(target)
}
