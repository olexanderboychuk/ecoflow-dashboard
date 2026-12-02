/*
    SPDX-FileCopyrightText: 2026 Oleksandr Boichuk

    SPDX-License-Identifier: MIT
*/

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls

import org.kde.kirigami as Kirigami

// Glyph + section name, as in the design header rows.
RowLayout {
    id: sec

    required property string glyph
    required property string title

    Layout.fillWidth: true
    spacing: Kirigami.Units.smallSpacing

    Glyph {
        glyph: sec.glyph
        color: Kirigami.Theme.textColor
        Layout.preferredWidth: Kirigami.Units.iconSizes.small
        Layout.preferredHeight: Kirigami.Units.iconSizes.small
    }
    Label {
        text: sec.title
        color: Kirigami.Theme.textColor
        font.weight: Font.DemiBold
    }
}
