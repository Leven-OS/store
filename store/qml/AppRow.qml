// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import StoreApp.Core

// Icon, name and what it is; click opens the app page, install happens there
PushButton {
    id: line
    property var selection
    property string appId
    // Instead of the description, e.g. "You know Photoshop"
    property string aboveTitle
    readonly property var details: Store.app(appId)
    height: 68
    hintLabel: name.text + (aboveTitle ? ", " + aboveTitle : description.text ? ", " + description.text : "")
    Icon { id: icon; x: Tokens.space3; anchors.verticalCenter: parent.verticalCenter; extent: 48; sourceRef: line.details.icon ?? "" }
    Column {
        anchors { left: icon.right; leftMargin: Tokens.space3; right: action.left; rightMargin: Tokens.space3; verticalCenter: parent.verticalCenter }
        spacing: 2
        TextLabel { visible: line.aboveTitle !== ""; width: parent.width; elide: Text.ElideRight; styleName: "male"; text: line.aboveTitle }
        TextLabel { id: name; width: parent.width; elide: Text.ElideRight; styleName: "emphasis"; text: line.selection.label(line.appId) }
        TextLabel { id: description; visible: line.aboveTitle === ""; width: parent.width; elide: Text.ElideRight; styleName: "male"; text: line.selection.description(line.appId) }
    }
    AppStatus { id: action; appId: line.appId; anchors { right: parent.right; rightMargin: Tokens.space3; verticalCenter: parent.verticalCenter } }
}
