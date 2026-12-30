// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import StoreApp.Core

GridView {
    id: list
    property var selection
    property string headline
    property var app: []
    property var onComputer: []
    property bool searching: false
    property bool hasBack: false
    readonly property string first: app[0] ?? ""
    readonly property int largeCount: searching && app.length > 0 ? 1 : 0
    signal reveal(string id)
    signal back()
    // The gap is part of the cell, so the right margin is smaller by it
    readonly property int breadth: width - 2 * Tokens.space6 + Tokens.space3
    leftMargin: Tokens.space6; rightMargin: Tokens.space6 - Tokens.space3; bottomMargin: Tokens.space6
    cellWidth: Math.floor(breadth / Math.max(2, Math.floor(breadth / 230))); cellHeight: 164 + Tokens.space3
    boundsBehavior: Flickable.StopAtBounds; clip: true
    model: Math.max(0, app.length - largeCount)
    onHeadlineChanged: positionViewAtBeginning()
    header: Column {
        width: list.breadth - Tokens.space3
        Item {
            width: parent.width; height: 60
            IconButton { id: arrow; visible: list.hasBack; x: -Tokens.space2; character: "toLeft"; extent: 20; hintLabel: qsTr("Back"); onTapped: list.back() }
            TextLabel { x: list.hasBack ? 38 : 0; width: parent.width - x; elide: Text.ElideRight; styleName: "big"; text: list.headline; Accessible.role: Accessible.Heading; Accessible.name: text }
        }
        Group {
            visible: list.onComputer.length > 0; first: true
            label: qsTr("On this computer")
            Repeater {
                model: list.onComputer.length
                delegate: CardRow {
                    id: own
                    required property int index
                    readonly property var a: list.onComputer[index] ?? ({ label: "", icon: "", launcher: "" })
                    icon: a.icon || "application-x-executable"; label: a.label
                    TextButton { text: qsTr("Open"); hintLabel: qsTr("Open: %1").arg(own.label); onTapped: Store.open_up(own.a.launcher) }
                }
            }
        }
        Item { visible: list.onComputer.length > 0 && list.app.length > 0; width: 1; height: Tokens.space5 }
        PushButton {
            id: best
            readonly property var details: Store.app(list.first)
            visible: list.largeCount > 0
            width: parent.width; height: 212; backdrop: Tokens.card
            hintLabel: name.text + ", " + description.text
            onTapped: list.reveal(list.first)
            Icon { id: icon; x: Tokens.space5; y: Tokens.space5; extent: 96; sourceRef: best.details.icon ?? "" }
            Column {
                anchors { left: icon.right; leftMargin: Tokens.space5; right: photo.visible ? photo.left : parent.right; rightMargin: Tokens.space5; verticalCenter: parent.verticalCenter }
                TextLabel { id: name; width: parent.width; elide: Text.ElideRight; styleName: "big"; text: list.selection.label(list.first) }
                TextLabel { id: description; width: parent.width; wrapMode: Text.WordWrap; maximumLineCount: 2; elide: Text.ElideRight; color: Tokens.text2; text: list.selection.description(list.first) }
                Item { width: 1; height: Tokens.space4 }
                AppButton { selection: list.selection; appId: list.first; main: true }
            }
            NetworkPicture { id: photo; visible: best.width > 620 && sourceRef != ""; anchors { right: parent.right; top: parent.top; bottom: parent.bottom; margins: Tokens.space3 } width: Math.round(height * 1.7); sourceRef: list.selection.picture(list.first) }
        }
        Item { visible: list.largeCount > 0; width: 1; height: list.app.length > 1 ? Tokens.space5 : 0 }
    }
    footer: Cast {
        id: following
        readonly property var ids: list.searching && list.first && list.app.length < 5 ? Store.similar(list.first, list.selection.recommendedSize, 9).filter(id => !list.app.includes(id)).slice(0, 6) : []
        readonly property int column_count: width < 700 ? 2 : 3
        visible: ids.length > 0; height: visible ? implicitHeight : 0
        width: list.breadth - Tokens.space3
        label: qsTr("Similar apps")
        Grid {
            x: -Tokens.space3; columns: following.column_count; rowSpacing: Tokens.space2
            Repeater { model: following.ids.length; delegate: AppRow { required property int index; width: Math.floor((following.width + 2 * Tokens.space3) / following.column_count); selection: list.selection; appId: following.ids[index] ?? ""; onTapped: list.reveal(appId) } }
        }
    }
    delegate: Item {
        id: spot
        required property int index
        width: list.cellWidth; height: list.cellHeight
        AppCard { width: parent.width - Tokens.space3; height: parent.height - Tokens.space3; selection: list.selection; appId: list.app[spot.index + list.largeCount] ?? ""; onTapped: list.reveal(appId) }
    }
    Column {
        visible: list.app.length === 0 && list.onComputer.length === 0
        parent: list; anchors.centerIn: parent; width: Math.min(parent.width - 80, 420); spacing: Tokens.space2
        TextLabel { width: parent.width; horizontalAlignment: Text.AlignHCenter; styleName: "headline"; text: qsTr("Nothing found") }
        TextLabel { width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap; color: Tokens.text2; text: qsTr("Try a shorter word, or what the app should do, for example “photos”.") }
    }
    Offset { parent: list; anchors { right: parent.right; top: parent.top; bottom: parent.bottom } place: list.contentY - list.originY; total: list.contentHeight; window: list.height; onTo: p => list.contentY = p + list.originY }
}
