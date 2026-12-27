// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import StoreApp.Core

// Page of one app, with similar apps beside it
Flickable {
    id: page
    property string appId
    property var selection
    property string origin
    signal back()
    signal reveal(string id)
    signal removeButton(string id)
    signal shot(var frames, int index)
    readonly property var a: { Store.count; return Store.app(appId) }
    readonly property var frames: a.frames ?? []
    readonly property var here: Store.installed[appId] ?? null
    readonly property var job: Store.tasks[appId] ?? null
    property var info: ({})
    property bool isDetecting: true
    readonly property var alsoKnown: selection.knownAs(appId)
    readonly property var similar: { Store.count; return Store.similar(appId, selection.recommendedSize, 6) }
    readonly property int breadth: width - 2 * Tokens.space6
    readonly property bool isNarrow: breadth < 900
    readonly property int beside: 300
    readonly property int mainWidth: isNarrow ? breadth : breadth - beside - Tokens.space7
    contentHeight: everything.height; boundsBehavior: Flickable.StopAtBounds; clip: true
    onAppIdChanged: { contentY = 0; pas.contentX = 0; description.entire = false; if (appId) detect() }
    function detect() { info = Store.specifics(appId); isDetecting = info.smi === undefined }
    onHereChanged: if (appId) Qt.callLater(detect)
    Connections { target: Store; function onDetailsDetected(id) { if (id === page.appId) { page.info = Store.specifics(id); page.isDetecting = false } } }

    readonly property var details: [
        a.isExternal ? null : a.verified ? [qsTr("Verified"), qsTr("published by its maker"), "shield"] : [qsTr("Not verified"), qsTr("published by someone else"), "info"],
        here ? [selection.extent(here.takesSpace), qsTr("on the disk"), ""] : info.downloadSize !== undefined ? [selection.extent(info.downloadSize), qsTr("to download"), ""] : isDetecting ? ["…", qsTr("to download"), ""] : null,
        a.isExternal ? null : a.isProprietary ? [qsTr("Closed"), qsTr("only its maker sees inside"), ""] : [qsTr("Open"), qsTr("anyone can check the code"), ""],
        (here ? here.version : a.version) ? [qsTr("Version %1").arg(here && here.version ? here.version : a.version), a.released > 0 && !here ? qsTr("from %1").arg(new Date(a.released * 1000).toLocaleDateString(Qt.locale(), Locale.ShortFormat)) : qsTr("the one you have"), ""] : null
    ].filter(Boolean)

    Column {
        id: everything
        x: Tokens.space6; width: page.breadth; bottomPadding: Tokens.space7
        Item {
            width: parent.width; height: 60
            IconButton { id: arrow; x: -Tokens.space2; character: "toLeft"; extent: 18; hintLabel: qsTr("Back"); onTapped: page.back() }
            TextLabel { anchors { left: arrow.right; leftMargin: Tokens.space1; verticalCenter: arrow.verticalCenter } color: Tokens.text2; text: page.origin }
        }
        Row {
            width: parent.width; spacing: Tokens.space6
            Icon { id: icon; extent: 128; sourceRef: page.a.icon ?? "" }
            Column {
                id: header
                width: parent.width - icon.width - parent.spacing
                TextLabel { width: parent.width; elide: Text.ElideRight; styleName: "docTitle"; text: page.selection.label(page.appId); Accessible.role: Accessible.Heading; Accessible.name: text }
                Item { width: 1; height: Tokens.space1 }
                TextLabel { width: Math.min(parent.width, 640); wrapMode: Text.WordWrap; maximumLineCount: 2; elide: Text.ElideRight; text: page.selection.description(page.appId) }
                Item { width: 1; height: 2 }
                TextLabel { visible: text !== ""; width: parent.width; elide: Text.ElideRight; styleName: "male"; text: page.a.author ?? "" }
                Item { width: 1; height: Tokens.space5 }
                Row {
                    spacing: Tokens.space3
                    AppButton { id: getAction; selection: page.selection; appId: page.appId; main: true; too_large: true; most: header.width }
                    TextButton { visible: getAction.freshOne && !getAction.is_running && getAction.canOpen; anchors.verticalCenter: parent.verticalCenter; height: 44; text: qsTr("Update"); onTapped: Store.runUpdate(page.appId) }
                    TextButton { visible: !!page.here && !getAction.is_running; anchors.verticalCenter: parent.verticalCenter; height: 44; text: qsTr("Remove"); onTapped: page.removeButton(page.appId) }
                }
            }
        }
        Item { width: 1; height: Tokens.space6 }
        Notice { text: page.job && page.job.status === "error" ? page.selection.error(page.job) : ""; onClosed: Store.forget(page.appId)
            TextButton { visible: !!page.job && page.job.error === "spot" && page.selection.hasSettings; text: qsTr("Free up space"); onTapped: Store.freeSpace() }
        }
        Notice {
            kind: "warning"; closable: false
            text: !page.a.isExternal && !page.a.verified && (page.info.smi ?? []).includes("system") ? qsTr("Nobody has verified who publishes this app, and it can do anything on the computer. Get it only if you know it.") : ""
        }
        Notice {
            kind: "warning"; closable: false
            text: !page.here && !page.job && page.info.isMissing > 0 ? qsTr("This app won't fit on the disk, %1 more is needed.").arg(page.selection.extent(page.info.isMissing)) : ""
            TextButton { visible: page.selection.hasSettings; text: qsTr("Free up space"); onTapped: Store.freeSpace() }
        }
        Notice { kind: "warning"; closable: false; text: page.here && page.here.end ? qsTr("Its maker no longer takes care of this app and it gets no fixes. Look for another one.") : "" }
        Rectangle {
            readonly property int column_count: page.breadth < 760 ? 2 : Math.max(1, page.details.length)
            id: details
            width: parent.width; height: grid.height + 2 * Tokens.space4; radius: Tokens.radiusM; color: Tokens.card
            Grid {
                id: grid
                y: Tokens.space4; width: parent.width; columns: details.column_count; rowSpacing: Tokens.space4
                Repeater {
                    model: page.details.length
                    delegate: Item {
                        id: detail
                        required property int index
                        readonly property var u: page.details[index] ?? ["", "", ""]
                        width: Math.floor(details.width / details.column_count); height: 42
                        Rectangle { visible: detail.index % details.column_count > 0; width: 1; height: parent.height; color: Tokens.line }
                        Column {
                            x: 20; width: parent.width - 2 * x; anchors.verticalCenter: parent.verticalCenter; spacing: 2
                            Row { spacing: 6; Character { visible: detail.u[2] !== ""; anchors.verticalCenter: parent.verticalCenter; name: detail.u[2] || "info"; extent: 16 } TextLabel { styleName: "emphasis"; text: detail.u[0] } }
                            TextLabel { width: parent.width; elide: Text.ElideRight; styleName: "male"; text: detail.u[1] }
                        }
                    }
                }
            }
        }
        Item {
            visible: page.frames.length > 0
            width: parent.width; height: pas.height + Tokens.space6
            ListView {
                id: pas
                y: Tokens.space6
                width: parent.width; height: Math.max(240, Math.min(360, Math.round(page.breadth * 0.33)))
                orientation: ListView.Horizontal; spacing: Tokens.space3
                boundsBehavior: Flickable.StopAtBounds; clip: true
                model: page.frames.length
                cacheBuffer: 2000
                function offset(o) { slideAnimation.to = Math.max(0, Math.min(contentWidth - width, contentX + o * width * 0.8)); slideAnimation.restart() }
                NumberAnimation { id: slideAnimation; target: pas; property: "contentX"; duration: Tokens.durationLarge; easing.type: Easing.BezierSpline; easing.bezierCurve: Tokens.moveCurve }
                delegate: PushButton {
                    id: shot_card
                    required property int index
                    readonly property var s: page.frames[index] ?? ({ breadth: 16, tallness: 9 })
                    height: pas.height
                    // Whole screenshot uncropped, a too wide one fits the strip
                    width: Math.min(pas.width, Math.round(height * Math.max(0.45, s.tallness > 0 ? s.breadth / s.tallness : 1.6)))
                    hintLabel: qsTr("Picture %1 of %2").arg(index + 1).arg(page.frames.length)
                    onActiveFocusChanged: if (activeFocus) pas.positionViewAtIndex(index, ListView.Contain)
                    onTapped: page.shot(page.frames, index)
                    NetworkPicture { anchors.fill: parent; sourceRef: shot_card.s.preview ?? "" }
                }
            }
            component Arrow: PushButton {
                property alias character: marker.name
                width: 44; height: 44; backdrop: Tokens.raised
                y: pas.y + (pas.height - height) / 2
                Character { id: marker; anchors.centerIn: parent; extent: 20 }
            }
            Arrow { visible: pas.contentX > 2; x: Tokens.space3; character: "toLeft"; hintLabel: qsTr("Previous"); onTapped: pas.offset(-1) }
            Arrow { visible: pas.contentX < pas.contentWidth - pas.width - 2; anchors { right: parent.right; rightMargin: Tokens.space3 } character: "toRight"; hintLabel: qsTr("Next"); onTapped: pas.offset(1) }
        }

        Grid {
            width: parent.width; columns: page.isNarrow ? 1 : 2; columnSpacing: Tokens.space7
            Column {
                width: page.mainWidth
                Cast {
                    label: qsTr("About the app")
                    Column {
                        width: parent.width; spacing: Tokens.space4
                        TextLabel {
                            id: description
                            property bool entire: false
                            width: Math.min(parent.width, 640); wrapMode: Text.WordWrap; lineHeight: 1.4; elide: Text.ElideRight
                            maximumLineCount: entire ? 1000 : 7
                            text: page.a.description || page.a.summary || ""
                        }
                        Flow {
                            width: parent.width; spacing: Tokens.space2
                            TextButton { visible: description.truncated || description.entire; text: description.entire ? qsTr("Show less") : qsTr("Show more"); onTapped: description.entire = !description.entire }
                            TextButton { visible: !!page.a.web; character: "internet"; text: qsTr("Website"); onTapped: Qt.openUrlExternally(page.a.web) }
                        }
                        Rectangle {
                            visible: page.alsoKnown !== null
                            width: parent.width; height: familiar.height + 2 * Tokens.space4; radius: Tokens.radiusM; color: Tokens.card
                            Character { x: Tokens.space4; anchors.verticalCenter: parent.verticalCenter; name: "info" }
                            Column {
                                id: familiar
                                x: 54; width: parent.width - x - Tokens.space4; anchors.verticalCenter: parent.verticalCenter; spacing: 2
                                TextLabel { width: parent.width; wrapMode: Text.WordWrap; styleName: "emphasis"; text: page.alsoKnown ? qsTr("If you know %1").arg(page.alsoKnown.label) : "" }
                                TextLabel { width: parent.width; wrapMode: Text.WordWrap; styleName: "male"; text: page.alsoKnown ? page.alsoKnown.description || qsTr("This does the same work, only it may be operated a little differently.") : "" }
                            }
                        }
                    }
                }
                Cast {
                    label: qsTr("What it can get to")
                    further: Store.installed[page.a.id] && page.selection.hasSettings ? qsTr("Change") : ""; onMore: Store.changePermissions(page.a.id)
                    Rectangle {
                        id: smi
                        readonly property var permissions: page.info.smi ? words.permissions(page.info.smi) : []
                        AppPermissions { id: words }
                        width: parent.width; height: permissions.length ? lines.height + 2 * Tokens.space2 : 64; radius: Tokens.radiusM; color: Tokens.card
                        TextLabel { visible: smi.permissions.length === 0; x: Tokens.space4; anchors.verticalCenter: parent.verticalCenter; color: Tokens.text2; text: page.isDetecting ? qsTr("Finding out…") : qsTr("It can't be found out now, you may be offline.") }
                        Column { id: lines; y: Tokens.space2; width: parent.width; Repeater { model: smi.permissions.length; delegate: CardRow { required property int index; readonly property var p: smi.permissions[index] ?? ["info", "", ""]; character: p[0]; label: p[1]; description: p[2] } } }
                    }
                }
                Cast {
                    visible: !!page.a.whatsNew
                    label: qsTr("What's new")
                    TextLabel { width: Math.min(parent.width, 640); wrapMode: Text.WordWrap; lineHeight: 1.4; maximumLineCount: 10; elide: Text.ElideRight; text: page.a.whatsNew ?? "" }
                }
            }
            Cast {
                visible: page.similar.length > 0
                width: page.isNarrow ? parent.width : page.beside
                label: qsTr("Similar apps")
                Repeater {
                    model: page.similar.length
                    delegate: AppRow { required property int index; x: -Tokens.space3; width: parent.width + 2 * Tokens.space3; selection: page.selection; appId: page.similar[index] ?? ""; onTapped: page.reveal(appId) }
                }
            }
        }
    }
    Offset { parent: page; anchors { right: parent.right; top: parent.top; bottom: parent.bottom } place: page.contentY; total: page.contentHeight; window: page.height; onTo: p => page.contentY = p }
}
