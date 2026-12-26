// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import StoreApp.Core

// The one button for current app action: get, progress, open, update, retry
Item {
    id: element
    property var selection
    property string appId
    property bool main: false
    property bool too_large: false
    property bool forUpdate: false
    readonly property var job: Store.tasks[appId] ?? null
    readonly property bool is_running: job !== null && job.status !== "error"
    readonly property bool je: Store.installed[appId] !== undefined
    readonly property bool freshOne: je && Store.updates.includes(appId)
    readonly property bool canOpen: { Store.installed; return je && Store.canOpen(appId) }
    property int most: 440
    width: is_running ? (too_large ? Math.min(440, most) : 132) : button.visible ? button.width : 0
    height: too_large ? (is_running ? 60 : 44) : Tokens.sizeControl
    TextButton {
        id: button
        visible: !element.is_running && (!element.je || element.freshOne || element.canOpen)
        anchors { right: parent.right; verticalCenter: parent.verticalCenter }
        height: element.too_large ? 44 : Tokens.sizeControl; least: element.too_large ? 200 : 0
        main: element.main
        text: element.job ? qsTr("Try again") : element.freshOne && (element.forUpdate || !element.canOpen) ? qsTr("Update") : element.je ? qsTr("Open") : qsTr("Get")
        hintLabel: text + ": " + element.selection.label(element.appId)
        onTapped: {
            const d = element.job ? element.job.kind : ""
            if (d === "removal") Store.remove(element.appId)
            else if (d === "updates" || !element.job && element.freshOne && (element.forUpdate || !element.canOpen)) element.selection.runUpdate(element.appId)
            else if (element.je) Store.open_up(element.appId)
            else Store.obtain(element.appId, element.selection.label(element.appId))
        }
    }
    Item {
        visible: element.is_running
        anchors.fill: parent
        readonly property bool canCancel: element.is_running && element.job.status !== "cancelling" && element.job.kind !== "removal"
        id: progress
        Column {
            visible: !element.too_large
            anchors { left: parent.left; right: small_calendar.left; rightMargin: Tokens.space1; verticalCenter: parent.verticalCenter }
            spacing: 4
            TextLabel { anchors.right: parent.right; styleName: "male"; text: !element.is_running ? "" : element.job.status === "waiting" || element.job.status === "offlineCount" || element.job.kind === "removal" ? element.selection.status(element.job) : Math.round(element.job.ratio * 100) + " %" }
            Indicator { visible: element.is_running && element.job.status !== "waiting"; ratio: element.is_running ? element.job.ratio : 0 }
        }
        IconButton { id: small_calendar; visible: !element.too_large && progress.canCancel; width: visible ? 32 : 0; anchors { right: parent.right; verticalCenter: parent.verticalCenter } character: "closeAction"; extent: 16; hintLabel: qsTr("Cancel"); onTapped: Store.cancel(element.appId) }
        Column {
            visible: element.too_large
            anchors { left: parent.left; right: big.left; rightMargin: Tokens.space4; verticalCenter: parent.verticalCenter }
            spacing: 6
            Item {
                width: parent.width; height: headline.height
                TextLabel { id: headline; styleName: "emphasis"; text: element.is_running ? element.selection.status(element.job) : "" }
                TextLabel { anchors.right: parent.right; styleName: "male"; visible: element.is_running && element.job.total > 0 && element.job.status === "isDownloading"; text: visible ? qsTr("%1 of %2").arg(element.selection.extent(element.job.done)).arg(element.selection.extent(element.job.total)) : "" }
            }
            Indicator { ratio: element.is_running ? element.job.ratio : 0 }
            TextLabel { styleName: "male"; text: element.is_running ? element.selection.remaining(element.job) : "" }
        }
        TextButton { id: big; visible: element.too_large; enabled: progress.canCancel; anchors { right: parent.right; verticalCenter: parent.verticalCenter } text: qsTr("Cancel"); onTapped: Store.cancel(element.appId) }
    }
}
