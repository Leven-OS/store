// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import StoreApp.Core

// Section: a few featured apps with images, then small groups; full list behind a button
Flickable {
    id: page
    property var selection
    property var partition
    signal reveal(string id)
    signal everything(string label, var ids)
    readonly property int breadth: width - 2 * Tokens.space6
    readonly property int column_count: breadth < 700 ? 2 : 3
    readonly property int tabWidth: Math.floor((breadth - (column_count - 1) * Tokens.space5) / column_count)
    readonly property var allItems: { Store.count; return partition ? selection.inSection(partition) : [] }
    readonly property var ours: { Store.count; return partition ? partition.selection.filter(id => (Store.app(id).frames ?? []).length > 0).slice(0, 6) : [] }
    readonly property var groups: { Store.count; return partition ? selection.groups(partition, ours) : [] }
    contentHeight: everything_.height; boundsBehavior: Flickable.StopAtBounds; clip: true
    onPartitionChanged: contentY = 0
    Column {
        id: everything_
        x: Tokens.space6; width: page.breadth; bottomPadding: Tokens.space7
        TextLabel { width: parent.width; height: 60; elide: Text.ElideRight; styleName: "big"; text: page.partition ? page.partition.label : ""; Accessible.role: Accessible.Heading; Accessible.name: text }
        Grid {
            columns: page.column_count; columnSpacing: Tokens.space5; rowSpacing: Tokens.space4
            Repeater {
                model: page.ours.length
                delegate: PictureCard { required property int index; width: page.tabWidth; selection: page.selection; appId: page.ours[index] ?? ""; onTapped: page.reveal(appId) }
            }
        }
        Repeater {
            model: page.groups.length
            delegate: Cast {
                id: group
                required property int index
                readonly property var s: page.groups[index] ?? ({ label: "", ids: [] })
                readonly property int shown: Math.min(6, s.ids.length)
                label: s.label; further: s.ids.length > 6 ? qsTr("Show all %1").arg(s.ids.length) : ""
                onMore: page.everything(s.label, s.ids)
                Grid {
                    x: -Tokens.space3
                    columns: page.column_count; columnSpacing: Tokens.space5 - 2 * Tokens.space3; rowSpacing: Tokens.space2
                    Repeater {
                        model: group.shown
                        delegate: AppRow { required property int index; width: page.tabWidth + 2 * Tokens.space3; selection: page.selection; appId: group.s.ids[index] ?? ""; onTapped: page.reveal(appId) }
                    }
                }
            }
        }
        Item { width: 1; height: Tokens.space7 }
        TextButton { visible: page.allItems.length > 6; text: qsTr("Show everything in this section, %1 apps").arg(page.allItems.length); onTapped: page.everything(page.partition.label, page.allItems) }
    }
    Offset { parent: page; anchors { right: parent.right; top: parent.top; bottom: parent.bottom } place: page.contentY; total: page.contentHeight; window: page.height; onTo: p => page.contentY = p }
}
