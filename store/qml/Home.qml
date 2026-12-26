// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import StoreApp.Core

Flickable {
    id: page
    property var selection
    signal reveal(string id)
    signal go(string destination)
    readonly property int breadth: width - 2 * Tokens.space6
    readonly property bool isNarrow: breadth < 860
    contentHeight: everything.height; boundsBehavior: Flickable.StopAtBounds; clip: true
    Column {
        id: everything
        x: Tokens.space6; y: 6; width: page.breadth; bottomPadding: Tokens.space7
        Item {
            width: parent.width; height: page.isNarrow ? lead.height + Tokens.space3 + 150 : lead.height
            Tile {
                id: lead
                width: page.isNarrow ? parent.width : Math.round((parent.width - Tokens.space3) * 0.632); height: Math.max(280, Math.min(400, Math.round(width * 0.455)))
                isLarge: true; selection: page.selection; d: page.selection.intro[0]; onTapped: page.reveal(d.id)
            }
            Repeater {
                model: 2
                delegate: Tile {
                    required property int index
                    x: page.isNarrow ? index * (width + Tokens.space3) : lead.width + Tokens.space3
                    y: page.isNarrow ? lead.height + Tokens.space3 : index * (height + Tokens.space3)
                    width: page.isNarrow ? (parent.width - Tokens.space3) / 2 : parent.width - lead.width - Tokens.space3
                    height: page.isNarrow ? 150 : (lead.height - Tokens.space3) / 2
                    selection: page.selection; d: page.selection.intro[index + 1]; onTapped: page.reveal(d.id)
                }
            }
        }
        Cast {
            label: qsTr("What did you use in Windows?"); further: qsTr("Whole list"); onMore: page.go("windows")
            Grid {
                id: familiar
                x: -Tokens.space3; width: page.breadth + 2 * Tokens.space3
                columns: page.isNarrow ? 2 : 3; columnSpacing: 0; rowSpacing: Tokens.space2
                Repeater {
                    model: page.selection.familiar.length
                    delegate: AppRow {
                        required property int index
                        width: Math.floor((familiar.width - (familiar.columns - 1) * familiar.columnSpacing) / familiar.columns)
                        selection: page.selection; appId: page.selection.familiar[index].id; aboveTitle: qsTr("If you know %1").arg(page.selection.familiar[index].label)
                        onTapped: page.reveal(appId)
                    }
                }
            }
        }
        Cast {
            label: qsTr("For an evening at home")
            Row {
                id: evening
                width: parent.width; spacing: Tokens.space3
                Repeater {
                    model: 3
                    delegate: Tile {
                        required property int index
                        width: (evening.width - 2 * Tokens.space3) / 3; height: Math.max(180, Math.min(280, Math.round(width * 0.585)))
                        selection: page.selection; d: page.selection.evening[index]; onTapped: page.reveal(d.id)
                    }
                }
            }
        }
    }
    Offset { parent: page; anchors { right: parent.right; top: parent.top; bottom: parent.bottom } place: page.contentY; total: page.contentHeight; window: page.height; onTo: p => page.contentY = p }
}
