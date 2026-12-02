/*
    SPDX-FileCopyrightText: 2026 Oleksandr Boichuk

    SPDX-License-Identifier: MIT
*/

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls

import org.kde.kirigami as Kirigami

// One port line: boxed glyph, name, right-aligned watts. The reading decides
// the emphasis: a port that reports watts is bold white, an idle one is dimmed.
RowLayout {
    id: row

    required property string glyph
    required property string label
    required property string value
    required property bool active

    spacing: Kirigami.Units.smallSpacing

    Glyph {
        glyph: row.glyph
        box: true
        color: Kirigami.Theme.disabledTextColor
        Layout.preferredWidth: Kirigami.Units.iconSizes.small
        Layout.preferredHeight: Kirigami.Units.iconSizes.small
    }
    Label {
        text: row.label
        color: Kirigami.Theme.textColor
        elide: Qt.ElideRight
        Layout.fillWidth: true
    }
    Label {
        text: row.value
        color: row.active ? Kirigami.Theme.textColor : Kirigami.Theme.disabledTextColor
        font.weight: row.active ? Font.DemiBold : Font.Normal
        horizontalAlignment: Qt.AlignRight
    }
}
