/*
    SPDX-FileCopyrightText: 2026 Oleksandr Boichuk

    SPDX-License-Identifier: MIT
*/

import QtQuick
import QtQuick.Controls

import org.kde.kirigami as Kirigami

// Tinted pill for the charge-state badge.
Rectangle {
    id: badge

    required property string text
    required property color accent

    radius: height / 2
    height: badgeLabel.implicitHeight + Kirigami.Units.smallSpacing * 2
    implicitWidth: badgeLabel.implicitWidth + Kirigami.Units.largeSpacing * 2
    color: Qt.hsla(accent.hslHue, accent.hslSaturation, accent.hslLightness, 0.16)
    border.width: 1
    border.color: Qt.hsla(accent.hslHue, accent.hslSaturation, accent.hslLightness, 0.5)

    Label {
        id: badgeLabel
        anchors.centerIn: parent
        text: badge.text
        color: badge.accent
        font.weight: Font.Medium
        font.pixelSize: Kirigami.Theme.smallFont.pixelSize
    }
}
