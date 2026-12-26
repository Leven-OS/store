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
    backdrop: Tokens.card
    hintLabel: name.text + ", " + description.text
    Icon { id: icon; x: Tokens.space4; y: Tokens.space4; extent: 64; sourceRef: card.details.icon ?? "" }
    AppStatus { appId: card.appId; anchors { right: parent.right; rightMargin: Tokens.space4; top: parent.top; topMargin: Tokens.space4 } }
    TextLabel { id: name; anchors { left: icon.left; right: parent.right; rightMargin: Tokens.space4; top: icon.bottom; topMargin: Tokens.space3 } elide: Text.ElideRight; styleName: "emphasis"; text: card.selection.label(card.appId) }
    TextLabel { id: description; anchors { left: icon.left; right: parent.right; rightMargin: Tokens.space4; top: name.bottom; topMargin: 2 } wrapMode: Text.WordWrap; maximumLineCount: 2; elide: Text.ElideRight; styleName: "male"; text: card.selection.description(card.appId) }
}
