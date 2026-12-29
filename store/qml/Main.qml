// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import StoreApp.Core

AppWindow {
    id: window
    title: qsTr("App Store")
    defaults: Qt.size(1320, 860)
    minimumWidth: 780; minimumHeight: 480
    sidebar: 236
    visible: true
    // home, section id, windows, searching, mine, updates; an open app lies over the page
    property string side: "home"
    property string app
    property var entire: null
    readonly property var partition: menu.partitions.find(o => o.id === side)
    readonly property string pageTitle: side === "home" ? qsTr("Home") : side === "mine" ? qsTr("My apps") : side === "updates" ? qsTr("Updates") : side === "windows" ? qsTr("Instead of programs from Windows") : side === "searching" ? qsTr("Search") : partition ? partition.label : ""
    function go(destination) { app = ""; entire = null; if (destination !== "searching") searching_.text = ""; side = destination; page.forceActiveFocus() }
    function reveal(id) { if (Store.app(id).id) app = id }
    function back() { if (app) app = ""; else if (entire) entire = null; else if (side !== "home") go("home") }
    function link() {
        const removal = Store.takeRemoval()
        if (removal) { go("mine"); pendingRemoval = removal; attemptRemoval() }
        const id = Store.link()
        if (id) { pendingLink = id; attemptLink() }
    }
    // Waits until the list that has it is loaded
    property string pendingRemoval
    function attemptRemoval() {
        if (!pendingRemoval) return
        const a = Store.fromFiles.find(x => x.id === pendingRemoval) ?? Store.installedApps.find(x => x.id === pendingRemoval)
        if (a) { pendingRemoval = ""; askFile(a) }
        else if (Store.installed[pendingRemoval]) { const id = pendingRemoval; pendingRemoval = ""; ask(id) }
    }
    // A link may arrive before the list is loaded
    property string pendingLink
    function attemptLink() { if (pendingLink && Store.list === "je") { const id = Store.byLink(pendingLink); if (id) reveal(id); else searching_.text = pendingLink.split(".").pop(); pendingLink = "" } }
    Component.onCompleted: link()
    Connections { target: Store; function onWantsLink() { window.link() } function onListChanged() { window.attemptLink() } function onInstalledAppsChanged() { window.attemptRemoval() } function onInstalledChanged() { window.attemptRemoval() } }

    Shortcut { sequences: [StandardKey.Find]; onActivated: { searching_.takeFocus(); searching_.input.selectAll() } }
    Shortcut { sequences: [StandardKey.Back, "Escape"]; enabled: !question.visible && !viewer.visible; onActivated: window.back() }
    Shortcut { sequences: [StandardKey.Close, StandardKey.Quit]; onActivated: window.close() }

    Selection { id: menu }

    Item {
        id: sidebar
        width: window.sidebar; height: parent.height
        enabled: !question.visible && !viewer.visible
        Field {
            id: searching_
            x: Tokens.space3; y: 2; width: parent.width - 2 * x
            character: "searchField"; hint: qsTr("Search for an app")
            onTextChanged: if (text.trim()) { window.app = ""; window.entire = null; window.side = "searching" } else if (window.side === "searching") window.side = "home"
            onCancelled: text = ""
            onConfirmed: if (page.item && page.item.first) window.reveal(page.item.first)
        }
        Flickable {
            anchors { left: parent.left; right: parent.right; top: searching_.bottom; topMargin: Tokens.space3; bottom: below.top }
            contentHeight: entries.height; boundsBehavior: Flickable.StopAtBounds; clip: true
            Column {
                id: entries
                width: parent.width
                SidebarEntry { character: "home"; text: qsTr("Home"); chosen: window.side === "home" || window.side === "windows"; onTapped: window.go("home") }
                Repeater {
                    model: menu.partitions
                    delegate: SidebarEntry { required property var modelData; character: modelData.character; text: modelData.label; chosen: window.side === modelData.id; onTapped: window.go(modelData.id) }
                }
                Item { width: 1; height: Tokens.space4 }
                SidebarEntry { character: "grid"; text: qsTr("My apps"); chosen: window.side === "mine"; onTapped: window.go("mine") }
                SidebarEntry {
                    character: "redo"; text: qsTr("Updates"); chosen: window.side === "updates"; toRight: 32
                    Accessible.description: Store.updates.length ? qsTr("%n app(s)", "", Store.updates.length) : ""
                    onTapped: window.go("updates")
                    TextLabel { visible: Store.updates.length > 0; anchors { right: parent.right; rightMargin: 20; verticalCenter: parent.verticalCenter } styleName: "male"; text: Store.updates.length }
                }
            }
        }
        Item {
            id: below
            readonly property var job: Object.values(Store.tasks).find(u => u.status !== "error" && u.status !== "waiting") ?? null
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
            height: job ? 76 : 0; clip: true
            Behavior on height { NumberAnimation { duration: Tokens.durationMedium; easing.type: Easing.BezierSpline; easing.bezierCurve: Tokens.moveCurve } }
            PushButton {
                width: parent.width; height: 76; corner: 0
                hintLabel: below.job ? below.job.label : ""
                onTapped: if (below.job) { if (below.job.id === "@everything") window.go("updates"); else window.reveal(below.job.id) }
                Column {
                    x: 20; width: parent.width - 40; anchors.verticalCenter: parent.verticalCenter; spacing: 3
                    Item {
                        width: parent.width; height: name.height
                        TextLabel { id: name; width: parent.width - percent.width - Tokens.space2; elide: Text.ElideRight; styleName: "emphasis"; text: below.job ? below.job.label : "" }
                        TextLabel { id: percent; anchors.right: parent.right; text: below.job && below.job.kind !== "removal" ? Math.round(below.job.ratio * 100) + " %" : "" }
                    }
                    TextLabel { styleName: "male"; text: below.job ? menu.status(below.job) : "" }
                    Item { width: 1; height: 2 }
                    Indicator { ratio: below.job ? below.job.ratio : 0 }
                }
            }
        }
    }

    Item {
        id: body
        anchors { left: sidebar.right; right: parent.right; top: parent.top; bottom: parent.bottom }
        enabled: !question.visible && !viewer.visible
        Loader {
            id: page
            anchors.fill: parent
            visible: !window.app && !window.entire; enabled: visible
            active: Store.list === "je" || window.side === "mine" || window.side === "updates"
            sourceComponent: window.side === "home" ? home : window.side === "mine" ? mine : window.side === "updates" ? updates : window.side === "windows" ? windows : window.side === "searching" ? results : sectionPage
        }
        Loader {
            anchors.fill: parent
            active: window.entire !== null; visible: !window.app; enabled: visible
            sourceComponent: AppList { selection: menu; hasBack: true; headline: window.entire ? window.entire.label : ""; app: window.entire ? window.entire.ids : []; onReveal: id => window.reveal(id); onBack: window.back() }
        }
        Loader {
            anchors.fill: parent
            active: window.app !== ""
            sourceComponent: AppPage { appId: window.app; selection: menu; origin: window.entire ? window.entire.label : window.pageTitle; onBack: window.back(); onReveal: id => window.reveal(id); onRemoveButton: id => window.ask(id); onShot: (s, i) => viewer.open_up(s, i) }
        }
        Column {
            visible: !page.active && !window.app
            anchors.centerIn: parent; width: Math.min(parent.width - 80, 420); spacing: Tokens.space3
            TextLabel { width: parent.width; horizontalAlignment: Text.AlignHCenter; styleName: "headline"; wrapMode: Text.WordWrap; text: Store.list === "missing" ? qsTr("The list of apps couldn't be downloaded") : qsTr("Getting the list of apps") }
            TextLabel { width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WordWrap; color: Tokens.text2; text: Store.list === "missing" ? qsTr("Check that you are online. Apps you already have are under My apps.") : qsTr("This takes a moment only the first time.") }
            TextButton { visible: Store.list === "missing"; anchors.horizontalCenter: parent.horizontalCenter; main: true; text: qsTr("Try again"); onTapped: Store.checkNow() }
        }
    }
    Component { id: home; Home { selection: menu; onReveal: id => window.reveal(id); onGo: destination => window.go(destination) } }
    Component { id: mine; Mine { selection: menu; onReveal: id => window.reveal(id); onRemoveButton: id => window.ask(id); onRemoveFile: a => window.askFile(a) } }
    Component { id: updates; Updates { selection: menu; onReveal: id => window.reveal(id) } }
    Component { id: windows; Windows { selection: menu; onReveal: id => window.reveal(id); onBack: window.back() } }
    Component { id: sectionPage; Partition { selection: menu; partition: window.partition; onReveal: id => window.reveal(id); onEverything: (label, ids) => window.entire = { label: label, ids: ids } } }
    Component { id: results; AppList { selection: menu; searching: true; headline: qsTr("Results for “%1”").arg(searching_.text.trim()); app: Store.search(searching_.text.trim(), menu.recommendedSize, menu.words); onComputer: window.ownMatches(searching_.text.trim()); onReveal: id => window.reveal(id) } }

    // Package names are English, so they match in any language
    function ownMatches(query) {
        const plain = s => (s ?? "").normalize("NFD").replace(/[\u0300-\u036f]/g, "").toLowerCase()
        const wanted = plain(query)
        return wanted.length < 2 ? [] : Store.installedApps.filter(a => plain(a.label).includes(wanted) || plain(a.package).includes(wanted))
    }

    // Other menu entries of the same package go with it
    function sharing(a) {
        const others = a.apt ? Store.installedApps.filter(x => x.package === a.package && x.launcher !== a.launcher).map(x => x.label) : []
        return others.length ? "\n\n" + qsTr("The same package also has: %1. They will be removed too.").arg(others.join(", ")) : ""
    }
    function ask(id) {
        const n = menu.label(id)
        question.headline = qsTr("Remove %1?").arg(n)
        question.text = id === "org.winehq.Wine" ? qsTr("Programs for Windows won't start without it. They stay on the computer.") : (Store.installed[id] ?? {}).system ? qsTr("It will disappear for everyone who uses this computer. Saved files stay, and the app can be installed again at any time.")
            : qsTr("Files you saved stay on the computer. The app can be installed again at any time.")
        question.buttonList = [{ text: qsTr("Keep"), action: () => {} }, { text: qsTr("Remove"), destructive: true, action: () => Store.remove(id) }]
        question.reveal()
    }
    function askFile(a) {
        if (Store.isFileRunning(a.id)) {
            question.headline = qsTr("%1 is running").arg(a.label)
            question.text = qsTr("Close it first, then it can be removed.")
            question.buttonList = [{ text: qsTr("Got it"), action: () => {} }]
            return question.reveal()
        }
        if (a.apt || a.system && a.deb) return Store.computeRemoval(a)
        question.headline = qsTr("Remove %1?").arg(a.label)
        question.text = a.byHand ? qsTr("The file of the app goes to the Trash. Other files stay.") : a.windows ? qsTr("Its settings will be deleted. Files in the folder “%1” in your documents stay.").arg(a.docs) : qsTr("Files you saved stay on the computer. To install the app again, you will need to download it again.")
        question.buttonList = [{ text: qsTr("Keep"), action: () => {} }, { text: qsTr("Remove"), destructive: true, action: () => Store.removeFile(a.id) }]
        question.reveal()
    }
    Connections {
        target: Store
        function onRemovalComputed(a, willVanish, protect) {
            if (protect) {
                question.headline = qsTr("%1 can't be removed").arg(a.label)
                question.text = qsTr("It is part of the system, or the system needs it to work. Removing it could leave the computer unable to start.")
                question.buttonList = [{ text: qsTr("Got it"), action: () => {} }]
                return question.reveal()
            }
            question.headline = qsTr("Remove %1?").arg(a.label)
            question.text = (a.system && a.apt ? qsTr("This is part of the system and removing it is not recommended.") + " " : "")
                + qsTr("It will disappear for everyone who uses this computer. The administrator's password is needed.")
                + (willVanish.length ? "\n\n" + qsTr("These parts of the system need it and would go with it: %1.").arg(willVanish.join(", ")) : "")
                + window.sharing(a)
            question.buttonList = [{ text: qsTr("Keep"), action: () => {} }, { text: qsTr("Remove"), destructive: true, action: () => Store.removeFromComputer(a.id, willVanish) }]
            question.reveal()
        }
        function onRemovalFailed(id, proc) {
            const a = Store.fromFiles.find(x => x.id === id) ?? Store.installedApps.find(x => x.id === id)
            question.headline = qsTr("%1 couldn't be removed").arg(a ? a.label : "")
            question.text = proc === "protected" ? qsTr("The system needs it to work.") : proc === "differs" ? qsTr("Something changed in the computer meanwhile. Try it once more.") : qsTr("The computer is probably installing something else right now. Try it again in a while.")
            question.buttonList = [{ text: qsTr("Got it"), action: () => {} }]
            question.reveal()
        }
    }
    AppPermissions { id: words }
    Connections {
        target: menu
        function onAskPermissions(id) {
            const freshOne = Store.newPermissions[id] ?? []
            question.headline = qsTr("Let %1 do more?").arg(menu.label(id))
            question.text = qsTr("The new version also wants access to:") + "\n\n" + words.permissions(freshOne, true).map(p => p[1] + (p[2] ? ". " + p[2] + "." : "")).join("\n") + "\n\n" + qsTr("If you leave it, the version you have stays and gets no fixes.")
            question.buttonList = [{ text: qsTr("Leave it"), action: () => {} }, { text: qsTr("Update"), main: true, action: () => Store.updateWithPermissions(id, freshOne) }]
            question.reveal()
        }
    }
    Dialog { id: question }
    Viewer { id: viewer; anchors.fill: parent }
}
