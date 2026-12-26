// SPDX-FileCopyrightText: 2026 Leven OS contributors
// SPDX-License-Identifier: GPL-3.0-or-later
import QtQuick
import Design
import StoreApp.Core

// Internet image or a crop of it; a plain surface until or unless it loads
Item {
    id: picture
    property string sourceRef
    property int attempts: 0
    onSourceRefChanged: attempts = 0
    Timer { id: again; interval: 3000; onTriggered: { ++picture.attempts; photo.shouldLoad = false; photo.shouldLoad = true } }
    // Visible part of the image: [left, top, right, bottom] as fractions
    property var cutout: null
    property bool entire: false
    readonly property bool je: photo.status === Image.Ready
    Rectangle { anchors.fill: parent; radius: Tokens.radiusM; color: Tokens.card }
    Cutout {
        anchors.fill: parent
        opacity: picture.je ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: Tokens.durationMedium } }
        Image {
            id: photo
            readonly property var v: picture.cutout ?? [0, 0, 1, 1]
            // Decoded only as large as shown, in steps to avoid reloading on every resize
            readonly property real needed: Math.max(picture.width / (v[2] - v[0]), picture.height / (v[3] - v[1]) * 16 / 9) * Screen.devicePixelRatio
            sourceSize.width: Math.max(320, Math.ceil(needed / 320) * 320)
            retainWhileLoading: true
            readonly property real scaleFactor: implicitWidth > 0 ? Math.max(picture.width / ((v[2] - v[0]) * implicitWidth), picture.height / ((v[3] - v[1]) * implicitHeight)) : 1
            property bool shouldLoad: true
            source: shouldLoad ? picture.sourceRef : ""
            onStatusChanged: if (status === Image.Error && picture.attempts < 2) again.restart()
            asynchronous: true; smooth: true
            fillMode: picture.entire ? Image.PreserveAspectFit : Image.Stretch
            width: picture.entire ? picture.width : implicitWidth * scaleFactor; height: picture.entire ? picture.height : implicitHeight * scaleFactor
            x: picture.entire ? 0 : Math.max(picture.width - width, Math.min(0, picture.width / 2 - (v[0] + v[2]) / 2 * width))
            y: picture.entire ? 0 : Math.max(picture.height - height, Math.min(0, picture.height / 2 - (v[1] + v[3]) / 2 * height))
        }
    }
}
