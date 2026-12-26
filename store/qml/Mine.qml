// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import StoreApp.Core

CardPage {
    id: page
    property var selection
    signal reveal(string id)
    signal removeButton(string id)
    signal removeFile(var a)
    headline: qsTr("My apps")
    readonly property var ids: Object.keys(Store.installed).sort((a, b) => selection.label(a).localeCompare(selection.label(b)))
    Explanation { visible: page.ids.length === 0 && Store.fromFiles.length === 0; headline: qsTr("You haven't added any app yet."); text: qsTr("What came with the computer isn't listed here.") }
    Group {
        visible: page.ids.length > 0; first: true
        Repeater {
            model: page.ids.length
            delegate: CardRow {
                id: line
                required property int index
                readonly property string rowAppId: page.ids[index] ?? ""
                readonly property var n: Store.installed[rowAppId] ?? ({})
                icon: Store.app(rowAppId).icon || rowAppId
                label: page.selection.label(rowAppId)
                description: n.end ? qsTr("Gets no more fixes, look for another one") : n.system ? qsTr("For everyone on this computer, %1").arg(page.selection.extent(n.takesSpace)) : page.selection.extent(n.takesSpace)
                clickable: true; onTapped: page.reveal(rowAppId)
                TextButton { visible: !Store.tasks[line.rowAppId]; text: qsTr("Remove"); hintLabel: qsTr("Remove: %1").arg(line.label); onTapped: page.removeButton(line.rowAppId) }
                AppButton { selection: page.selection; appId: line.rowAppId }
            }
        }
    }
    Group {
        visible: Store.fromFiles.length > 0; first: page.ids.length === 0
        label: qsTr("From downloaded files")
        Repeater {
            model: Store.fromFiles.length
            delegate: CardRow {
                id: fileApp
                required property int index
                readonly property var a: Store.fromFiles[index] ?? ({ label: "", icon: "", extent: 0 })
                icon: a.icon; label: a.label
                description: [a.version ? qsTr("Version %1").arg(a.version) : "", page.selection.extent(a.extent), a.windows ? qsTr("Program for Windows") : a.system ? qsTr("For everyone on this computer") : qsTr("We don't tell you about new versions")].filter(x => x).join(", ")
                readonly property bool isRemoving: Store.removing.includes(a.id)
                TextLabel { visible: fileApp.isRemoving; styleName: "male"; text: qsTr("Removing…") }
                TextButton { visible: !fileApp.isRemoving; text: qsTr("Remove"); hintLabel: qsTr("Remove: %1").arg(fileApp.label); onTapped: page.removeFile(fileApp.a) }
                TextButton { visible: !fileApp.isRemoving && fileApp.a.window !== false; text: qsTr("Open"); hintLabel: qsTr("Open: %1").arg(fileApp.label); onTapped: Store.openFile(fileApp.a.id) }
            }
        }
    }
}
