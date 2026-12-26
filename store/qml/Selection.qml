// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import ProgramList
import Design
import StoreApp.Core
import "qrc:/Design/components/searching.js" as H

// Curation: ordering, categories and our short descriptions; the rest is from Flathub
QtObject {
    id: selection
    readonly property var programs: ProgramsFromWindows {}
    // The app wants more after update: the window asks first
    signal askPermissions(string id)
    // Our Settings may be absent elsewhere, buttons to it are then hidden
    readonly property bool hasSettings: Programs.je(["@.settings"])
    function runUpdate(id) { if (Store.newPermissions[id]) askPermissions(id); else Store.runUpdate(id) }
    function matches(text, query) { return H.matches(text, query) }

    // Flathub screenshot, the crop picks its nice part: [left, top, right, bottom]
    readonly property var intro: [
        { id: "org.kde.krita", headline: qsTr("Draw as if on paper"), description: qsTr("Krita, free and without ads"), shot: 0, cutout: [0.17, 0.12, 0.8, 0.85] },
        { id: "org.kde.digikam", headline: qsTr("Order in your photos"), description: "digiKam", shot: 1, cutout: [0.12, 0.12, 0.74, 0.6] },
        { id: "com.valvesoftware.Steam", headline: qsTr("Games you already have"), description: "Steam", shot: 1, cutout: [0.215, 0.262, 0.565, 0.507] }
    ]
    readonly property var evening: [
        { id: "com.stremio.Stremio", headline: "Stremio", description: qsTr("Films and series"), shot: 2, cutout: [0.03, 0.17, 0.97, 0.8] },
        { id: "com.spotify.Client", headline: "Spotify", description: qsTr("Music and podcasts"), shot: 0, cutout: [0.13, 0.05, 0.99, 0.42] },
        { id: "us.zoom.Zoom", headline: "Zoom", description: qsTr("Video call with the family"), shot: 0, cutout: [0.36, 0.14, 0.95, 0.72] }
    ]
    readonly property var partitions: [
        { id: "work", label: qsTr("Work and school"), character: "doc", category: ["Office", "Education"], without: ["Game", "Development"], selection: ["org.libreoffice.LibreOffice", "org.onlyoffice.desktopeditors", "org.mozilla.thunderbird", "org.gnome.SimpleScan", "com.github.jeromerobert.pdfarranger", "md.obsidian.Obsidian", "com.nextcloud.desktopclient.nextcloud", "net.ankiweb.Anki"] },
        { id: "messaging", label: qsTr("Messages and calls"), character: "phone", category: ["InstantMessaging", "Chat", "Telephony", "VideoConference", "Email", "RemoteAccess"], without: ["Development", "Game"], selection: ["com.rtosta.zapzap", "com.viber.Viber", "com.discordapp.Discord", "us.zoom.Zoom", "org.telegram.desktop", "org.signal.Signal", "com.github.IsmaelMartinez.teams_for_linux", "com.rustdesk.RustDesk"] },
        { id: "photos", label: qsTr("Photos and drawing"), character: "picture", category: ["Graphics", "Photography"], without: ["Development", "Game"], selection: ["org.gimp.GIMP", "org.kde.krita", "org.kde.digikam", "org.darktable.Darktable", "org.inkscape.Inkscape", "org.blender.Blender"] },
        { id: "music", label: qsTr("Music and films"), character: "music", category: ["AudioVideo", "Audio", "Video", "Music"], without: ["Development", "Game"], selection: ["com.spotify.Client", "com.stremio.Stremio", "org.videolan.VLC", "org.kde.kdenlive", "org.audacityteam.Audacity", "com.obsproject.Studio", "fr.handbrake.ghb"] },
        { id: "games", label: qsTr("Games"), character: "driver", category: ["Game"], without: ["Development", "KidsGame"], selection: ["com.valvesoftware.Steam", "org.prismlauncher.PrismLauncher", "net.supertuxkart.SuperTuxKart", "org.gnome.Aisleriot", "org.gnome.Mines", "org.gnome.Mahjongg"] },
        { id: "kids", label: qsTr("For children"), character: "person", category: ["KidsGame"], without: [], selection: ["org.kde.gcompris", "org.tuxpaint.Tuxpaint", "edu.mit.Scratch", "org.geogebra.GeoGebra", "org.stellarium.Stellarium", "org.kde.marble"] }
    ]
    readonly property var descriptions: ({
        "org.libreoffice.LibreOffice": qsTr("Documents, tables and presentations"), "org.onlyoffice.desktopeditors": qsTr("Documents, looks like Microsoft Office"), "org.mozilla.thunderbird": qsTr("Mail and calendar"),
        "com.github.jeromerobert.pdfarranger": qsTr("Join, split and rotate PDF pages"), "md.obsidian.Obsidian": qsTr("Notes linked together"), "com.nextcloud.desktopclient.nextcloud": qsTr("Files from your own cloud"), "net.ankiweb.Anki": qsTr("Learning with cards"),
        "com.rtosta.zapzap": qsTr("WhatsApp in its own window"), "com.viber.Viber": qsTr("Messages and calls"), "com.discordapp.Discord": qsTr("Chat and calls with friends"), "us.zoom.Zoom": qsTr("Video calls"), "org.telegram.desktop": qsTr("Messages and calls"), "org.signal.Signal": qsTr("Private messages and calls"), "com.github.IsmaelMartinez.teams_for_linux": qsTr("Microsoft Teams in its own window"), "com.rustdesk.RustDesk": qsTr("Help someone on their computer"),
        "org.gimp.GIMP": qsTr("Photo editing"), "org.kde.krita": qsTr("Digital painting and drawing"), "org.kde.digikam": qsTr("Sorting a large photo collection"), "org.darktable.Darktable": qsTr("Developing photos from a camera"), "org.inkscape.Inkscape": qsTr("Drawings, logos and posters"), "org.blender.Blender": qsTr("3D pictures and animation"),
        "com.spotify.Client": qsTr("Music and podcasts"), "com.stremio.Stremio": qsTr("Films and series"), "org.videolan.VLC": qsTr("Plays almost any video"), "org.kde.kdenlive": qsTr("Video editing"), "org.audacityteam.Audacity": qsTr("Recording and editing sound"), "com.obsproject.Studio": qsTr("Recording the screen and streaming"), "fr.handbrake.ghb": qsTr("Converting video to another format"),
        "com.valvesoftware.Steam": qsTr("Shop and library of games"), "org.prismlauncher.PrismLauncher": qsTr("Minecraft with mods"), "net.supertuxkart.SuperTuxKart": qsTr("Racing karts"), "org.gnome.Aisleriot": qsTr("Solitaire card games"), "org.gnome.Mines": qsTr("Minesweeper"), "org.gnome.Mahjongg": qsTr("Matching tiles"),
        "org.kde.gcompris": qsTr("Learning games from age 2"), "org.tuxpaint.Tuxpaint": qsTr("Painting for small children"), "edu.mit.Scratch": qsTr("First programming with blocks"), "org.geogebra.GeoGebra": qsTr("Maths drawn on the screen"), "org.stellarium.Stellarium": qsTr("The night sky"), "org.kde.marble": qsTr("Globe and maps"),
        "com.google.Chrome": qsTr("Web browser from Google"), "org.mozilla.firefox": qsTr("Web browser"), "com.microsoft.Edge": qsTr("Web browser from Microsoft")
    })
    readonly property var titles: ({ "org.gimp.GIMP": "GIMP", "com.rtosta.zapzap": "ZapZap (WhatsApp)", "org.onlyoffice.desktopeditors": "ONLYOFFICE" })
    readonly property var nicer: ({ "org.kde.digikam": 1 })
    function picture(id) { const s = Store.app(id).frames ?? []; return (s[nicer[id] ?? 0] ?? s[0])?.preview ?? "" }
    readonly property var recommendedSize: Object.keys(descriptions)

    // app id -> Windows program it replaces; the same program does not count
    readonly property var standIns: {
        Store.count
        const v = {}
        for (const s of programs.groups) for (const p of s.programs) { const id = inStore(p); if (id && !v[id] && p.label !== p.instead && !programs.identical(p)) v[id] = { id: id, label: p.label, description: p.description ?? "" } }
        return v
    }
    function inStore(p) { return (p.names ?? []).find(j => j.includes(".") && !j.startsWith("@") && Store.app(j).ref) ?? "" }
    readonly property var familiar: ["org.gimp.GIMP", "org.libreoffice.LibreOffice", "org.mozilla.thunderbird", "org.darktable.Darktable", "org.inkscape.Inkscape", "org.kde.kdenlive"].filter(id => standIns[id]).map(id => standIns[id])
    readonly property var words: { Store.count; const v = {}; for (const s of programs.groups) for (const p of s.programs) { const id = inStore(p); if (id) v[id] = (v[id] ?? "") + " " + p.label + " " + (p.words ?? "") } return v }
    function knownAs(id) { return standIns[id] ?? null }
    // Small groups in a section; no repeats, and no groups of two apps
    readonly property var splits: ({
        work: [[qsTr("Documents and tables"), ["WordProcessor", "Spreadsheet", "Presentation"]], [qsTr("Calendar and planning"), ["Calendar", "ProjectManagement", "ContactManagement"]], [qsTr("Money"), ["Finance"]], [qsTr("Languages"), ["Languages", "Dictionary"]], [qsTr("Science and maths"), ["Science", "Math"]]],
        messaging: [[qsTr("Writing messages"), ["InstantMessaging", "Chat"]], [qsTr("Calls"), ["VideoConference", "Telephony"]], [qsTr("Mail"), ["Email"]], [qsTr("Control of another computer"), ["RemoteAccess"]]],
        photos: [[qsTr("Photos"), ["Photography", "ImageProcessing"]], [qsTr("Drawing"), ["2DGraphics", "RasterGraphics", "VectorGraphics"], ["Viewer", "Scanning", "Office"]], [qsTr("Viewing pictures"), ["Viewer"]], [qsTr("3D modelling"), ["3DGraphics"]], [qsTr("Scanning"), ["Scanning", "OCR"]]],
        music: [[qsTr("Players"), ["Player"]], [qsTr("Television"), ["TV"]], [qsTr("Editing sound and video"), ["AudioVideoEditing"]], [qsTr("Recording"), ["Recorder"]], [qsTr("Making music"), ["Midi", "Sequencer"]]],
        games: [[qsTr("Puzzles"), ["LogicGame", "BlocksGame"]], [qsTr("Cards and board games"), ["CardGame", "BoardGame"]], [qsTr("Strategy"), ["StrategyGame"]], [qsTr("Action"), ["ActionGame", "Shooter"]], [qsTr("Adventure and stories"), ["AdventureGame", "RolePlaying"]], [qsTr("Sport and driving"), ["SportsGame", "Simulation"]], [qsTr("Old consoles"), ["Emulator"]]],
        kids: [[qsTr("More for children"), ["KidsGame"]]]
    })
    function groups(o, onTop) {
        const shown = new Set(onTop), allItems = new Set(inSection(o)), v = []
        for (const [label, category, excluded] of splits[o.id] ?? []) {
            const ids = Store.partition(category, o.without.concat(excluded ?? [])).filter(id => allItems.has(id) && !shown.has(id))
            if (ids.length < 3) continue
            const sorted = ids.filter(id => descriptions[id]).concat(ids.filter(id => !descriptions[id]))
            for (const id of sorted.slice(0, 6)) shown.add(id)
            v.push({ label: label, ids: sorted })
        }
        return v
    }
    function inSection(o) { const first = o.selection.filter(id => Store.app(id).ref); return first.concat(Store.partition(o.category, o.without).filter(id => !first.includes(id))) }

    function label(id) { return id === "org.winehq.Wine" ? qsTr("Support for Windows programs") : titles[id] ?? Store.app(id).label ?? id }
    function description(id) { return descriptions[id] ?? Store.app(id).summary ?? "" }
    function extent(b) { return Number(b ?? 0).toLocaleString(Qt.locale(), "f", 0) === "" ? "" : b >= 1e9 ? qsTr("%1 GB").arg((b / 1e9).toLocaleString(Qt.locale(), "f", 1)) : qsTr("%1 MB").arg(Math.max(1, Math.round(b / 1e6)).toLocaleString(Qt.locale(), "f", 0)) }
    function status(u) { return u.status === "waiting" ? qsTr("Waiting") : u.status === "offlineCount" || u.isStalled ? qsTr("Waiting for the internet") : u.status === "cancelling" ? qsTr("Cancelling") : u.kind === "removal" ? qsTr("Removing") : u.status === "isInstalling" ? qsTr("Installing") : qsTr("Downloading") }
    function remaining(u) {
        if (u.status === "waiting") return qsTr("Starts when the one before is done")
        if (u.status === "offlineCount" || u.isStalled) return qsTr("It will go on by itself")
        if (u.status !== "isDownloading" || u.remaining < 0) return ""
        return u.remaining < 60 ? qsTr("About %n second(s) left", "", Math.max(1, u.remaining)) : qsTr("About %n minute(s) left", "", Math.round(u.remaining / 60))
    }
    function error(u) {
        switch (u.error) {
        case "network": return qsTr("It couldn't be downloaded, the connection was lost. Try again when you are online.")
        case "trust": return qsTr("The connection can't be trusted. Check the date and time, and on a public Wi-Fi sign in on its page first.")
        case "spot": return u.isMissing > 0 ? qsTr("%1 more is needed on the disk. Free some space and try again.").arg(extent(u.isMissing)) : qsTr("There isn't enough space on the disk. Free some up and try again.")
        case "missing": return qsTr("The app is no longer available.")
        case "permissions": return qsTr("The new version wants to do more than the one you have. Look at it and decide.")
        case "is_running": return qsTr("The app is running. Close it and try again.")
        }
        return qsTr("It didn't work. Try again, and if it keeps happening, restart the computer.")
    }
}
