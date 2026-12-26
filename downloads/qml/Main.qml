// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import ProgramList
import Design
import DownloadsApp.Core
import "qrc:/ProgramList/installers.js" as Installers

// One answer and at most two choices; see docs/specification/18-downloaded-installers.md
AppWindow {
    id: window
    property string file
    title: qsTr("Downloaded file")
    // Height follows text, with a minimum so it does not change with each answer
    readonly property int tallness: Math.max(236, column.y + column.height + Tokens.space5 + Tokens.sizeControl + Tokens.space5)
    defaults: Qt.size(520, tallness)
    minimumWidth: 520; maximumWidth: 520; minimumHeight: tallness; maximumHeight: tallness
    visible: true
    ProgramsFromWindows { id: list }
    readonly property var co: Installers.recognize(file, list.groups.reduce((v, s) => v.concat(s.programs), []).concat(list.following), bundle)
    readonly property var bundle: Downloads.bundle
    readonly property bool isPackage: co.kind === "bundle"
    // AppImage: Downloads tells what is inside, the file name only supplements
    readonly property var ai: Downloads.appimage
    readonly property bool isAi: ai.error !== undefined && co.kind !== "skin"
    readonly property bool aiWorks: isAi && !ai.error
    property bool wantDeb: false
    property bool choices: false
    DebStatus { id: deb; file: window.co.name }
    readonly property bool isDeb: deb.je && co.kind !== "skin"
    readonly property bool debHere: isDeb && !p && !exactMatch && !maybe && co.kind !== "driver" || isDeb && wantDeb
    readonly property var deb_: deb.d
    readonly property var z: isDeb ? deb.d : w
    readonly property string label: debHere ? deb.label : p ? co.label : exactMatch ? z.storeTitle : isUnsupported ? unavailable.label : ai.label || bundle.label || w.label || ""
    readonly property string status: Downloads.status
    // The file's version differs from the one already installed from a file
    readonly property bool otherFailure: !!ai.installed && ai.installedVersion !== ai.version
    // Windows version despite a better Store one, only after a click
    property bool wantWindows: false
    readonly property var w: Downloads.windows
    readonly property var unavailable: Downloads.unavailable
    readonly property bool isUnsupported: !!unavailable.id
    readonly property var p: wantWindows || wantDeb || isDeb && co.program && co.program.unavailable ? null : co.program
    readonly property bool exactMatch: !p && !wantWindows && !wantDeb && z.matching === "exactMatch"
    readonly property bool maybe: !p && !wantWindows && !wantDeb && z.matching === "maybe" && !z.installed
    readonly property bool windowsWorks: forWindows && w.error === "" && w.window && !(co.program && co.program.unavailable)
    readonly property bool win: windowsWorks && !p && !exactMatch && !maybe
    readonly property bool working: ["motor", "preparation", "is_running"].includes(status)
    readonly property var names: p && p.names || (ai.inStore ? [ai.inStore] : bundle.inStore ? [bundle.inStore] : exactMatch ? [z.inStore] : [])
    readonly property bool ours: names.length > 0 && names[0].startsWith("@.")
    readonly property bool je: names.length > 0 && Programs.je(names)
    readonly property bool identical: p ? list.identical(p) : !!(ai.inStore || bundle.inStore || exactMatch)
    readonly property bool inStore: names.length > 0 && !ours && !je && Programs.hasStore
    readonly property bool forWindows: co.kind === "windows" && !isAi && !isUnsupported

    readonly property string headline: debHere ? deb.headline : isUnsupported ? (unavailable.motor ? qsTr("%1 needs one more thing").arg(label) : qsTr("%1 didn't start").arg(label))
        : co.kind === "skin" ? qsTr("Careful, this isn't a document")
        : (isAi || win) && status === "done" ? qsTr("%1 is ready").arg(label)
        : (isAi || win) && status === "error" ? qsTr("%1 couldn't be installed").arg(label)
        : win && working ? qsTr("Installing %1").arg(label)
        : win && w.installed ? (w.installedVersion === w.version ? qsTr("You already have %1").arg(label) : qsTr("Replace %1 with this version?").arg(label))
        : win ? qsTr("Install %1?").arg(label)
        : maybe ? qsTr("Isn't it %1 from the App Store?").arg(z.storeTitle)
        : ai.installed ? (otherFailure ? qsTr("Replace %1 with this version?").arg(label) : qsTr("You already have %1").arg(label))
        : aiWorks && !identical ? qsTr("Install %1?").arg(label)
        : co.kind === "component" && !isAi ? qsTr("This is a part of a Windows program")
        : co.kind === "driver" ? qsTr("This is a printer or scanner driver")
        : isPackage && !p && !identical ? (bundle.kind === "phone" ? qsTr("This app is for a phone") : bundle.kind === "mac" ? qsTr("This program is for a Mac") : qsTr("This file can't be installed here"))
        : !p && !identical ? (forWindows ? qsTr("This program is for Windows") : qsTr("This app can't be installed"))
        : identical && je ? qsTr("You already have %1").arg(label)
        : identical ? qsTr("%1 is in the App Store").arg(label)
        : names.length ? qsTr("Instead of %1 there is %2").arg(label).arg(p.instead)
        : p.web && !p.unavailable ? qsTr("%1 works on the web").arg(label) : qsTr("%1 doesn't work here yet").arg(label)
    readonly property string text: debHere ? deb.text : isUnsupported ? (unavailable.deb ? qsTr("Some programs don't work when they are kept apart from the system. Remove it, and when you install it again, turn on “Into the system” under More options.") : unavailable.motor ? qsTr("The support for Windows programs was removed from this computer.") : qsTr("Some programs for Windows don't work here. Try it once more. If it doesn't help, look in the App Store for a similar app and remove this one."))
        : win && status === "motor" ? (Downloads.waitingForNetwork ? qsTr("Waiting for the internet, it will go on by itself.") : qsTr("Downloading the support for Windows programs. It's needed only once."))
        : win && status === "preparation" ? qsTr("Preparing a separate place for it. The first program takes about a minute.")
        : win && status === "is_running" ? qsTr("If the program opens its own window, answer it there.")
        : win && status === "done" ? qsTr("You'll find it in the menu. It sees only the folder “%1” in your documents, you can allow more in Settings under Apps.").arg(w.folder || label)
        : win && status === "error" ? (Downloads.proc === "spot" ? qsTr("There isn't enough free space on the disk.")
            : Downloads.proc === "network" || Downloads.proc === "motor" ? qsTr("The support for Windows programs couldn't be downloaded. Check the internet and try again.")
            : Downloads.proc === "is_running" ? qsTr("The program is running. Close it and try again.")
            : qsTr("Nothing was added, this program probably doesn't work here. Look in the App Store for a similar app."))
        : win && w.installed && w.installedVersion === w.version ? qsTr("You don't need the file “%1”, you can delete it.").arg(co.name)
        : win ? [qsTr("It's a program for Windows. Many of them work here, some don't. Nobody has checked it, so it won't see your files. By installing it you agree to its maker's terms."),
                 Downloads.downloadSize > 0 ? qsTr("The first time, %1 more will be downloaded.").arg(extent(Downloads.downloadSize)) : ""].filter(x => x).join(" ")
        : maybe && isDeb ? qsTr("The file has the same name inside, but we aren't sure it's the same program. The one from the App Store is checked and gets new versions.")
        : maybe ? qsTr("The file has the same name inside, but we aren't sure it's the same program. The one for Windows can be installed too, it might not work though.")
        : co.kind === "skin" ? qsTr("The file “%1” is a program pretending to be something else. If you weren't expecting it, delete it.").arg(co.name)
        : isAi && status === "done" ? qsTr("You'll find it in the menu, and you can remove it in the App Store under My apps.")
        : isAi && status === "error" ? qsTr("Check that there is enough free space on the disk and try again.")
        : ai.installed ? (otherFailure ? qsTr("You have version %1, the file has version %2. Your settings in the app stay.").arg(ai.installedVersion || "?").arg(ai.version || "?") : qsTr("You don't need the file “%1”, you can delete it.").arg(co.name))
        : aiWorks && !identical ? qsTr("Nobody has checked this file and it isn't in the App Store. Install it only if you trust the page you got it from. It won't tell you about new versions.")
        : co.kind === "component" && !isAi ? qsTr("There is nothing to open in “%1”.").arg(co.name)
        : co.kind === "driver" ? qsTr("You probably don't need “%1”. Turn the printer on, connect it and look in Settings, most of them show up by themselves.").arg(co.name)
        : isPackage && !p && !identical ? (bundle.kind === "rpm" ? qsTr("“%1” is for a different kind of Linux and can't be opened here. Look on its page for a .deb or AppImage file, or in the App Store.")
                : bundle.kind === "phone" || bundle.kind === "mac" ? qsTr("“%1” won't work on this computer. Look in the App Store for the same or a similar app.")
                : qsTr("“%1” comes from somewhere nobody checks. Look in the App Store for the same or a similar app.")).arg(co.name)
        : !p && !identical ? (forWindows ? qsTr("“%1” won't work on this computer. Look in the App Store for the same or a similar app.").arg(co.name)
                           : (ai.error === "differs" ? qsTr("“%1” is for a computer with a different processor. Look on its page for another version.") : qsTr("“%1” is damaged, or it is of a kind we can't open. Try downloading it again.")).arg(co.name))
        : identical && je ? qsTr("You don't need the file “%1”, you can delete it.").arg(co.name)
        : identical ? (forWindows ? qsTr("The file you downloaded is for Windows. The App Store has the same program for this computer and will tell you about new versions.")
                               : qsTr("The App Store has the same program and will tell you about new versions. You don't need the downloaded file."))
        : p && p.description || (names.length ? qsTr("The file you downloaded is for Windows. This app does the same job here.") : p.web ? qsTr("The file you downloaded is for Windows. Open the page in your browser instead.") : "")

    // A copy is stored elsewhere; the download is never deleted automatically
    readonly property bool alreadyInstalled: isAi ? aiWorks && !!ai.installed && !otherFailure : debHere ? deb.same && !deb.wantsSystem : win && !!w.installed && w.installedVersion === w.version
    readonly property bool canErase: !isUnsupported && !Downloads.inTrash && (status === "done" || status === "" && alreadyInstalled)

    function extent(b) { return Qt.locale().formattedDataSize(b, 0, Locale.DataSizeSIFormat) }

    Shortcut { sequences: ["Escape", StandardKey.Close, StandardKey.Quit]; onActivated: window.close() }
    function done(work) { work(); closeUp.start() }
    // Launch is handed off, the window must not close sooner
    Timer { id: closeUp; interval: 400; onTriggered: window.close() }

    Icon {
        id: icon
        x: Tokens.space5; y: Tokens.space4; extent: 56
        sourceRef: window.co.kind === "skin" ? "dialog-warning" : window.isDeb && window.deb_.icon && !window.je ? window.deb_.icon : window.ai.icon ? window.ai.icon : (window.win || window.maybe || window.exactMatch) && window.w.icon ? window.w.icon : window.unavailable.icon ? window.unavailable.icon : (window.je ? Programs.icon(window.names) : "") || (window.co.kind === "driver" ? "printer" : window.isPackage ? "package-x-generic" : window.forWindows || window.co.kind === "component" ? "application-x-ms-dos-executable" : "application-vnd.appimage")
    }
    Column {
        id: column
        anchors { left: icon.right; leftMargin: Tokens.space4; right: parent.right; rightMargin: Tokens.space5; top: icon.top; topMargin: 4 }
        spacing: Tokens.space2
        TextLabel { width: parent.width; wrapMode: Text.Wrap; styleName: "headline"; text: window.headline; Accessible.role: Accessible.Heading; Accessible.name: text }
        TextLabel { width: parent.width; wrapMode: Text.Wrap; color: Tokens.text2; lineHeight: 1.15; text: window.text }
        // Installation duration is unknown
        Indicator { visible: window.status === "motor" || window.debHere && window.status === "is_running" && deb.system; ratio: Downloads.ratio }
        TextLabel { visible: window.debHere && text !== ""; width: parent.width; wrapMode: Text.Wrap; lineHeight: 1.15; color: deb.harmful || deb.systemBroken ? Tokens.error : Tokens.text; text: deb.impact }
        Item { visible: option.visible; width: 1; height: Tokens.space1 }
        Item {
            id: option
            visible: window.debHere && window.choices && deb.isPossible && window.status === ""
            width: parent.width; height: Math.max(optionDescription.height, switcher.height)
            Column {
                id: optionDescription
                anchors { left: parent.left; right: switcher.left; rightMargin: Tokens.space4 }
                spacing: 2
                TextLabel { text: qsTr("Into the system"); styleName: "emphasis" }
                TextLabel { width: parent.width; wrapMode: Text.Wrap; color: Tokens.text2; text: qsTr("For everyone on this computer, needs the administrator's password. Use it when the program doesn't work otherwise.") }
            }
            Switcher { id: switcher; anchors { right: parent.right; top: parent.top; topMargin: 2 } hintLabel: qsTr("Into the system"); is_on: deb.wantsSystem; onToggled: yes => deb.wantsSystem = yes }
        }
    }
    Row {
        anchors { right: parent.right; rightMargin: Tokens.space5; bottom: parent.bottom; bottomMargin: Tokens.space5 }
        spacing: Tokens.space2
        TextButton { visible: window.debHere && deb.status === "is_running" && !deb.system; text: qsTr("Cancel"); onTapped: Downloads.cancel() }
        TextButton { visible: window.debHere && !deb.working && window.status !== "done"; main: deb.isPossible && deb.harmful; text: deb.isPossible && !deb.same && window.status === "" ? qsTr("Don't install") : qsTr("Close"); onTapped: window.close() }
        TextButton { visible: window.debHere && deb.isPossible && !window.choices && !deb.systemOnly && !deb.same && window.status === ""; text: qsTr("More options"); onTapped: window.choices = true }
        TextButton { visible: window.isDeb && !window.debHere && deb.isPossible && !window.je; text: qsTr("Install from the file"); onTapped: window.wantDeb = true }
        TextButton { visible: window.canErase; text: qsTr("Delete the downloaded file"); onTapped: Downloads.eraseFile() }
        TextButton {
            visible: window.debHere && deb.isPossible && !deb.working && window.status !== "done" && !(deb.same && !deb.wantsSystem)
            enabled: deb.smi; main: !deb.harmful; dangerous: deb.harmful
            text: window.status === "error" ? qsTr("Try again") : deb.harmful ? qsTr("Install anyway") : window.deb_.installed ? qsTr("Replace") : qsTr("Install"); onTapped: Downloads.installDeb(deb.system)
        }
        TextButton { visible: window.debHere && (window.status === "done" && !!window.deb_.window || deb.same && !deb.wantsSystem && window.status === ""); main: true; text: qsTr("Open"); onTapped: window.done(() => Downloads.open_up()) }
        TextButton { visible: window.debHere && window.status === "done" && !window.deb_.window; main: true; text: qsTr("Close"); onTapped: window.close() }
        TextButton { visible: window.working && !window.isAi && !window.debHere; text: qsTr("Cancel"); onTapped: Downloads.cancel() }
        TextButton { visible: !window.debHere && !window.canErase && (!window.working || window.isAi); enabled: window.status !== "is_running"; text: window.win && !window.w.installed && window.status === "" ? qsTr("Don't install") : window.aiWorks && !window.identical && !window.ai.installed && window.status !== "done" ? qsTr("Don't install") : qsTr("Close"); onTapped: window.close() }
        TextButton { visible: window.windowsWorks && !window.win && !window.w.installed && window.status === ""; text: qsTr("Windows version"); hintLabel: qsTr("Install the version for Windows"); onTapped: window.wantWindows = true }
        TextButton {
            visible: window.aiWorks && window.status !== "done" && !window.je && (!window.ai.installed || window.otherFailure)
            enabled: window.status !== "is_running"; main: !window.inStore
            text: window.status === "is_running" ? qsTr("Installing…") : window.otherFailure ? qsTr("Replace") : window.identical ? qsTr("Install from the file") : qsTr("Install")
            onTapped: Downloads.install()
        }
        TextButton { visible: window.aiWorks && (window.status === "done" || !!window.ai.installed && !window.otherFailure); main: true; text: qsTr("Open"); onTapped: window.done(() => Downloads.open_up()) }
        TextButton { visible: !!window.p && !!window.p.web; main: !window.je && !window.inStore; text: qsTr("Open the website"); onTapped: window.done(() => Qt.openUrlExternally(window.p.web)) }
        TextButton { visible: window.je && !window.ai.installed && window.status !== "done"; main: true; text: qsTr("Open %1").arg(window.identical ? window.label : window.p ? window.p.instead : ""); onTapped: window.done(() => Programs.open_up(window.names)) }
        TextButton { id: store; visible: window.inStore && !window.ai.installed && window.status !== "done"; enabled: window.status !== "is_running"; main: true; text: qsTr("Show in the App Store"); onTapped: window.done(() => Programs.inStore(window.names[0])) }
        TextButton { visible: window.co.kind === "driver" && Programs.je(["@.settings"]); main: true; text: qsTr("Open printer settings"); onTapped: window.done(() => Downloads.printers()) }
        TextButton { visible: !window.debHere && !window.maybe && !window.isUnsupported && !window.windowsWorks && !window.p && !window.identical && (window.forWindows || window.isPackage) && Programs.hasStore; main: true; text: qsTr("Look in the App Store"); onTapped: window.done(() => window.co.searchField ? Programs.inStore(window.co.searchField) : Programs.open_up(["@.store"])) }
        TextButton { visible: window.maybe; main: true; text: qsTr("Show in the App Store"); onTapped: window.done(() => Programs.inStore(window.z.inStore)) }
        TextButton { visible: window.win && window.status === "error" && Downloads.proc === "nothing"; main: true; text: qsTr("Look in the App Store"); onTapped: window.done(() => Programs.inStore(window.co.searchField || window.label)) }
        TextButton {
            visible: window.win && !window.working && window.status !== "done" && !(window.status === "error" && Downloads.proc === "nothing") && !(window.w.installed && window.w.installedVersion === window.w.version)
            main: true; text: window.status === "error" ? qsTr("Try again") : window.w.installed ? qsTr("Replace") : qsTr("Install"); onTapped: Downloads.installWindows()
        }
        TextButton { visible: window.win && (window.status === "done" || !!window.w.installed && window.w.installedVersion === window.w.version && window.status === ""); main: true; text: qsTr("Open"); onTapped: window.done(() => Downloads.open_up()) }
        TextButton { visible: window.isUnsupported && !window.unavailable.motor; text: qsTr("Remove"); onTapped: window.done(() => Downloads.remove()) }
        TextButton { visible: window.isUnsupported && !window.unavailable.motor; main: true; text: qsTr("Try again"); onTapped: window.done(() => Downloads.open_up()) }
        TextButton { visible: window.isUnsupported && !!window.unavailable.motor && window.status === ""; main: true; text: qsTr("Download it"); onTapped: Downloads.installWindows() }
    }
}
