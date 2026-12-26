// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import StoreApp.Core

Rectangle {
    id: viewer
    property var frames: []
    property int index: 0
    function open_up(s, i) { frames = s; index = i; visible = true; forceActiveFocus() }
    function offset(o) { index = (index + o + frames.length) % frames.length }
    visible: false; z: 50
    color: Tokens.backdrop
    Keys.onEscapePressed: visible = false
    Keys.onLeftPressed: offset(-1)
    Keys.onRightPressed: offset(1)
    Accessible.role: Accessible.Dialog; Accessible.name: qsTr("Picture %1 of %2").arg(index + 1).arg(frames.length)
    MouseArea { anchors.fill: parent; onClicked: viewer.visible = false }
    NetworkPicture { anchors { fill: parent; margins: 64; topMargin: 20 } entire: true; sourceRef: viewer.visible ? viewer.frames[viewer.index]?.big ?? "" : "" }
    IconButton { visible: viewer.frames.length > 1; anchors { left: parent.left; leftMargin: 14; verticalCenter: parent.verticalCenter } character: "toLeft"; hintLabel: qsTr("Previous"); onTapped: viewer.offset(-1) }
    IconButton { visible: viewer.frames.length > 1; anchors { right: parent.right; rightMargin: 14; verticalCenter: parent.verticalCenter } character: "toRight"; hintLabel: qsTr("Next"); onTapped: viewer.offset(1) }
    TextButton { anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 14 } text: qsTr("Close"); onTapped: viewer.visible = false }
}
