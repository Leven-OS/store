// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import StoreApp.Core

// Big image with name and icon; texts lie on a photo, so light in every theme
PushButton {
    id: tile
    property var selection
    property var d: ({})
    property bool isLarge: false
    readonly property var details: Store.app(d.id)
    readonly property color lightSet: Tokens.palettes.mint.dark.text
    hintLabel: d.headline + ", " + d.description
    NetworkPicture {
        id: photo
        anchors.fill: parent
        sourceRef: (tile.details.frames ?? [])[tile.d.shot ?? 0]?.big ?? ""
        cutout: tile.d.cutout
    }
    Rectangle {
        anchors.fill: parent; radius: Tokens.radiusM
        visible: photo.je
        gradient: Gradient {
            GradientStop { position: 0.35; color: Qt.alpha(Tokens.shadow, 0) }
            GradientStop { position: 1; color: Qt.alpha(Tokens.shadow, 0.78) }
        }
    }
    Rectangle { anchors.fill: parent; radius: Tokens.radiusM; color: Tokens.hover; opacity: tile.isHovered ? 1 : 0; Behavior on opacity { NumberAnimation { duration: Tokens.durationInstant } } }
    Icon { id: icon; anchors { left: parent.left; bottom: parent.bottom; margins: tile.isLarge ? Tokens.space5 : Tokens.space4 } extent: tile.isLarge ? 64 : 48; sourceRef: tile.details.icon ?? "" }
    Column {
        anchors { left: icon.right; leftMargin: Tokens.space4; right: tile.isLarge ? getButton.left : parent.right; rightMargin: Tokens.space3; verticalCenter: icon.verticalCenter }
        TextLabel { width: parent.width; elide: Text.ElideRight; styleName: !tile.isLarge ? "emphasis" : tile.width < 600 ? "headline" : "big"; color: photo.je ? tile.lightSet : Tokens.text; text: tile.d.headline }
        TextLabel { width: parent.width; elide: Text.ElideRight; styleName: "male"; color: photo.je ? tile.lightSet : Tokens.text2; text: tile.d.description }
    }
    AppButton { id: getButton; visible: tile.isLarge; selection: tile.selection; main: true; appId: tile.d.id; anchors { right: parent.right; rightMargin: Tokens.space5; verticalCenter: icon.verticalCenter } }
}
