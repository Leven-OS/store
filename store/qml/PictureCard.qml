// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import StoreApp.Core

PushButton {
    id: card
    property var selection
    property string appId
    readonly property var details: Store.app(appId)
    height: photo.height + 76
    hintLabel: name.text + ", " + description.text
    NetworkPicture { id: photo; width: parent.width; height: Math.round(width * 0.56); sourceRef: card.selection.picture(card.appId) }
    Icon { id: icon; x: Tokens.space1; anchors { top: photo.bottom; topMargin: 14 } extent: 48; sourceRef: card.details.icon ?? "" }
    Column {
        anchors { left: icon.right; leftMargin: Tokens.space3; right: status.left; rightMargin: Tokens.space2; verticalCenter: icon.verticalCenter }
        spacing: 2
        TextLabel { id: name; width: parent.width; elide: Text.ElideRight; styleName: "emphasis"; text: card.selection.label(card.appId) }
        TextLabel { id: description; width: parent.width; elide: Text.ElideRight; styleName: "male"; text: card.selection.description(card.appId) }
    }
    AppStatus { id: status; appId: card.appId; anchors { right: parent.right; rightMargin: Tokens.space3; verticalCenter: icon.verticalCenter } }
}
