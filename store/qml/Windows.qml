// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import StoreApp.Core

CardPage {
    id: page
    property var selection
    signal reveal(string id)
    headline: qsTr("Instead of programs from Windows"); hasBack: true
    Field { id: searchField; width: parent.width; character: "searchField"; hint: qsTr("Which program did you use?") }
    readonly property var shown: selection.programs.groups.map(s => ({ label: s.label, programs: s.programs.filter(p => selection.matches(p.label + " " + p.instead + " " + (p.words ?? ""), searchField.text)) })).filter(s => s.programs.length > 0)
    Explanation { visible: page.shown.length === 0; headline: qsTr("This program isn't in the list."); text: qsTr("Look on its maker's page for a version for Linux, or whether it works in the browser.") }
    Repeater {
        model: page.shown.length
        delegate: Group {
            id: group
            required property int index
            readonly property var details: page.shown[index] ?? ({ label: "", programs: [] })
            label: details.label
            Repeater {
                model: group.details.programs.length
                delegate: CardRow {
                    id: line
                    required property int index
                    readonly property var p: group.details.programs[index] ?? ({ label: "", instead: "" })
                    readonly property string rowAppId: page.selection.inStore(p)
                    label: p.label; description: p.description ?? ""
                    clickable: rowAppId !== ""; onTapped: page.reveal(rowAppId)
                    TextLabel { anchors.verticalCenter: parent.verticalCenter; styleName: "male"; text: line.p.instead }
                    TextButton { visible: !!line.p.web; text: qsTr("Website"); hintLabel: qsTr("Open the website: %1").arg(line.p.label); onTapped: Qt.openUrlExternally(line.p.web) }
                    AppButton { visible: line.rowAppId !== ""; selection: page.selection; appId: line.rowAppId }
                }
            }
        }
    }
}
