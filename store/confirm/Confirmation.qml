// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design

// Default is Cancel, Enter confirms nothing and input is ignored for the first second
Window {
    id: window
    required property var details
    property bool consent: false
    property bool unlocked: false
    readonly property var permissions: smi.permissions(details.smi ?? [])
    color: "transparent"
    title: sheetColor.headline
    function respond(yes) { if (!unlocked) return; consent = yes; Qt.quit() }
    AppPermissions { id: smi }
    Timer { interval: 1000; running: window.visible; onTriggered: window.unlocked = true }
    Shortcut { sequence: "Escape"; onActivated: window.respond(false) }

    QuestionSheet {
        id: sheetColor
        anchors.fill: parent
        opacity: 0
        NumberAnimation on opacity { to: 1; duration: Tokens.durationMedium }
        breadth: 500
        headline: window.details.removeButton ? qsTr("Remove %1?").arg(window.details.label) : qsTr("Install %1?").arg(window.details.label)
        text: window.details.requester ? qsTr("The request seems to come from: %1. If you didn't ask for anything, choose Cancel.").arg(window.details.requester) : qsTr("Another program is asking. If you didn't ask for anything, choose Cancel.")
        Column {
            x: Tokens.space5; width: parent.width - 2 * x; spacing: Tokens.space4
            Item {
                width: parent.width; height: 56
                Icon { id: icon; sourceRef: window.details.icon || window.details.id; extent: 56 }
                Column {
                    anchors { left: icon.right; leftMargin: Tokens.space4; right: parent.right; verticalCenter: parent.verticalCenter }
                    spacing: 2
                    TextLabel { styleName: "emphasis"; width: parent.width; elide: Text.ElideRight; textFormat: Text.PlainText; text: window.details.author || window.details.id }
                    Row {
                        visible: !window.details.removeButton
                        spacing: Tokens.space1
                        Character { anchors.verticalCenter: parent.verticalCenter; name: window.details.verified ? "checkmark" : "warnings"; extent: 16; tint: window.details.verified ? Tokens.accent : Tokens.warning }
                        TextLabel { color: window.details.verified ? Tokens.text2 : Tokens.warning; text: window.details.verified ? qsTr("Verified developer") : qsTr("Nobody has verified the developer") }
                    }
                    TextLabel { styleName: "male"; color: Tokens.text2; width: parent.width; elide: Text.ElideRight; text: window.details.removeButton ? qsTr("Frees %1. Its data stays on the computer.").arg(window.details.takesText) : qsTr("Downloads %1, takes %2").arg(window.details.downloadText).arg(window.details.takesText) }
                }
            }
            Column {
                visible: !window.details.removeButton
                width: parent.width; spacing: Tokens.space2
                TextLabel { styleName: "emphasis"; text: qsTr("The app will have access to") }
                Repeater {
                    model: window.permissions.length
                    delegate: Item {
                        id: permission
                        required property int index
                        readonly property var p: window.permissions[index]
                        width: parent.width; height: Math.max(20, description.height)
                        Character { y: 1; name: permission.p[0]; extent: 18; tint: permission.p[0] === "warnings" ? Tokens.warning : Tokens.text2 }
                        TextLabel { id: description; x: 18 + Tokens.space3; width: parent.width - x; wrapMode: Text.Wrap; text: permission.p[1] + (permission.p[2] ? ". " + permission.p[2] + "." : "") }
                    }
                }
            }
            Item { width: 1; height: 1 }
        }
        buttonList: [
            TextButton { id: cancelButton; text: qsTr("Cancel"); onTapped: window.respond(false); Component.onCompleted: forceActiveFocus() },
            TextButton { main: true; enabled: window.unlocked; activeFocusOnTab: true; text: window.details.removeButton ? qsTr("Remove") : qsTr("Install"); onTapped: window.respond(true) }
        ]
    }
}
