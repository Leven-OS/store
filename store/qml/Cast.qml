// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import StoreApp.Core

Column {
    id: cast
    property string label
    property string further
    property bool first: false
    signal more()
    default property alias contents: body.data
    width: parent ? parent.width : 0
    Item { width: 1; height: cast.first ? 0 : Tokens.space7 }
    Item {
        visible: cast.label !== ""
        width: parent.width; height: Tokens.sizeControl + Tokens.space4
        TextLabel { anchors { left: parent.left; right: button.left; rightMargin: Tokens.space4 } height: Tokens.sizeControl; verticalAlignment: Text.AlignVCenter; elide: Text.ElideRight; styleName: "headline"; text: cast.label; Accessible.role: Accessible.Heading; Accessible.name: text }
        TextButton { id: button; visible: cast.further !== ""; anchors.right: parent.right; text: cast.further; hintLabel: cast.further + ": " + cast.label; onTapped: cast.more() }
    }
    Column { id: body; width: parent.width }
}
