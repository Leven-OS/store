// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import StoreApp.Core

CardPage {
    id: page
    property var selection
    signal reveal(string id)
    readonly property var ids: Store.updates
    AppPermissions { id: words }
    readonly property var everything: Store.tasks["@everything"] ?? null
    readonly property bool is_running: everything !== null && everything.status !== "error"
    headline: qsTr("Updates")
    beside: TextButton { text: Store.isChecking ? qsTr("Checking…") : qsTr("Check now"); enabled: !Store.isChecking && !page.is_running; onTapped: Store.checkNow() }
    StatusCard {
        isGreen: false
        character: page.is_running ? "downloads" : page.ids.length + Store.others > 0 ? "downloads" : "checkmark"
        headline: page.is_running ? page.selection.status(page.everything) : page.ids.length > 0 ? qsTr("%n app(s) can be updated", "", page.ids.length) : Store.others > 0 ? qsTr("Parts that apps share can be updated") : qsTr("Everything is up to date")
        text: page.is_running ? page.selection.remaining(page.everything) : Store.checkedAt > 0 ? qsTr("Last checked %1").arg(new Date(Store.checkedAt * 1000).toLocaleString(Qt.locale(), Locale.ShortFormat)) : qsTr("Not checked yet")
        TextButton { visible: !page.is_running && page.ids.length + Store.others > 0; main: true; text: qsTr("Update all"); onTapped: Store.runUpdate("") }
        TextButton { visible: page.is_running; enabled: page.is_running && page.everything.status !== "cancelling"; text: qsTr("Cancel"); onTapped: Store.cancel("@everything") }
    }
    Item { visible: page.is_running; width: parent.width; height: visible ? 26 : 0; Indicator { anchors.verticalCenter: parent.verticalCenter; ratio: page.everything ? page.everything.ratio : 0 } }
    Notice { text: page.everything && page.everything.status === "error" ? page.selection.error(page.everything) : ""; onClosed: Store.forget("@everything")
        TextButton { visible: !!page.everything && page.everything.error === "spot" && page.selection.hasSettings; text: qsTr("Free up space"); onTapped: Store.freeSpace() }
    }
    Group {
        visible: page.ids.length > 0
        Repeater {
            model: page.ids.length
            delegate: CardRow {
                id: line
                required property int index
                readonly property string rowAppId: page.ids[index] ?? ""
                icon: Store.app(rowAppId).icon || rowAppId
                label: page.selection.label(rowAppId)
                description: Store.newPermissions[rowAppId] ? qsTr("Newly wants: %1").arg(words.permissions(Store.newPermissions[rowAppId], true).map(p => p[1]).join(", ")) : qsTr("You have version %1").arg((Store.installed[rowAppId] ?? ({})).version || "?")
                clickable: true; onTapped: page.reveal(rowAppId)
                AppButton { visible: !page.is_running; selection: page.selection; appId: line.rowAppId; forUpdate: true }
            }
        }
    }
}
