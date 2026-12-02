/*
    SPDX-FileCopyrightText: 2026 Oleksandr Boichuk

    SPDX-License-Identifier: MIT
*/

import QtQuick

import org.kde.kirigami as Kirigami

// Hairline between dashboard sections.
Rectangle {
    height: 1
    color: Qt.hsla(Kirigami.Theme.textColor.hslHue,
        Kirigami.Theme.textColor.hslSaturation,
        Kirigami.Theme.textColor.hslLightness, 0.22)
}
