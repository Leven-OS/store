// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import StoreApp.Core

// No install in lists, only shows what is installed or downloading
Item {
    id: status
    property string appId
    readonly property var job: Store.tasks[appId] ?? null
    readonly property bool is_running: job !== null && job.status !== "error"
    readonly property bool je: Store.installed[appId] !== undefined
    width: is_running ? percentLabel.width : je ? 18 : 0; height: 20
    Accessible.role: Accessible.StaticText
    Accessible.name: je ? qsTr("Installed") : ""
    TextLabel { id: percentLabel; visible: status.is_running; anchors.verticalCenter: parent.verticalCenter; styleName: "male"; text: status.is_running ? Math.round(status.job.ratio * 100) + " %" : "" }
    Character { visible: status.je && !status.is_running; anchors.centerIn: parent; name: "checkmark"; extent: 18; tint: Tokens.accent }
}
