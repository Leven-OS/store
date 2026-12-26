// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import DownloadsApp.Core

QtObject {
    id: debStatus
    property string file
    property bool wantsSystem: false
    readonly property var d: Downloads.deb
    readonly property string status: Downloads.status
    readonly property bool je: d.error !== undefined
    readonly property bool reader: !!d.reader
    readonly property bool isPossible: je && !reader && d.error === ""
    readonly property string label: d.label || file
    readonly property var plan: d.plan || ({ done: false, error: "", willVanish: [], critical: false, replacesSystem: false })
    // Would not work separately, offer the system right away
    readonly property bool systemOnly: !!d.proc
    readonly property bool system: systemOnly || wantsSystem
    readonly property bool working: status === "is_running" || status === "secret"
    readonly property bool same: !!d.installed && d.installedVersion === d.version
    // Cannot go into the system: apt has nothing to build from
    readonly property bool systemBroken: system && plan.done && plan.error !== ""
    readonly property bool harmful: system && plan.willVanish.length > 0
    readonly property bool smi: isPossible && !working && !(system && (!plan.done || systemBroken))

    readonly property string headline: reader ? qsTr("Looking inside the file…")
        : !isPossible ? qsTr("This app can't be installed")
        : status === "done" ? qsTr("%1 is ready").arg(label)
        : status === "error" ? qsTr("%1 couldn't be installed").arg(label)
        : working ? qsTr("Installing %1").arg(label)
        : harmful && plan.critical ? qsTr("%1 would damage the system").arg(label)
        : same ? qsTr("You already have %1").arg(label)
        : d.installed ? qsTr("Replace %1 with this version?").arg(label) : qsTr("Install %1?").arg(label)
    readonly property string text: reader ? ""
        : d.error === "differs" ? qsTr("“%1” is for a computer with a different processor. Look on its page for another version.").arg(file)
        : !isPossible ? qsTr("“%1” is damaged, or it is of a kind we can't open. Try downloading it again.").arg(file)
        : status === "secret" ? qsTr("Waiting for the administrator's password.")
        : status === "is_running" ? (system ? qsTr("Don't turn the computer off until it's done.") : qsTr("If it needs other parts, they are being downloaded too."))
        : status === "done" ? (d.window ? qsTr("You'll find it in the menu. You can remove it in the App Store under My apps.") : qsTr("You can remove it in the App Store under My apps."))
        : status === "error" ? error
        : same && !wantsSystem ? qsTr("You don't need the file “%1” any more.").arg(file)
        : [reason, system ? (harmful ? "" : warnings) : separated].filter(x => x).join(" ")
    readonly property string separated: plan.error === "dependencies" ? qsTr("Nobody has checked this file. Some parts it needs aren't available, so it might not start.")
        : qsTr("Nobody has checked this file. It will be only yours, apart from the system. It won't tell you about new versions.")
    readonly property string reason: !systemOnly ? "" : d.proc === "driver" ? qsTr("It contains a driver, so it can only go into the system.")
        : d.proc === "withoutWindow" ? qsTr("It has no window of its own, so it can only go into the system.")
        : qsTr("A part of it has to run with the system, so it can't be kept apart.")
    readonly property string warnings: qsTr("Its installer can change anything in the computer, even break updates. Install it only if you trust its maker.")
    readonly property string impact: !system || !isPossible || status !== "" ? "" : !plan.done ? qsTr("Finding out what it would change…")
        : systemBroken ? (plan.error === "dependencies" ? qsTr("It can't go into the system, parts it needs aren't available for it.") : qsTr("It can't go into the system right now. Try it again later."))
        : harmful ? (plan.critical ? qsTr("The computer might not start or show the desktop. It would remove: %1.") : qsTr("It would remove: %1.")).arg(listing(plan.willVanish))
        : plan.replacesSystem ? qsTr("It replaces a part of the system with its own version.") : ""
    readonly property string error: Downloads.proc === "spot" ? qsTr("There isn't enough free space on the disk.")
        : Downloads.proc === "network" ? qsTr("The parts it needs couldn't be downloaded. Check the internet and try again.")
        : Downloads.proc === "is_running" ? qsTr("The program is running. Close it and try again.")
        : Downloads.proc === "service" ? qsTr("A part of it has to run with the system. Turn on “Into the system” under More options.")
        : Downloads.proc === "differs" ? qsTr("It would now change something else than what was written here. Open the file again.")
        : system ? qsTr("The installer ended with an error and the computer stayed as it was, or nearly so.") : qsTr("Nothing was added. Try downloading the file again.")
    function listing(v) { return v.slice(0, 5).join(", ") + (v.length > 5 ? " " + qsTr("and %n more", "", v.length - 5) : "") }
}
