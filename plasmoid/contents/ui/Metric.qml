/*
    SPDX-FileCopyrightText: 2026 Oleksandr Boichuk

    SPDX-License-Identifier: MIT
*/

import QtQuick
import QtQuick.Layouts
import QtQuick.Controls

import org.kde.kirigami as Kirigami

ColumnLayout {
    id: metric

    property string label: ""
    property string value: ""
    property string hint: ""
    // Headline metrics (SOH, Cycles, Cell delta) read larger than the rows.
    property bool big: false

    spacing: 0

    Label {
        text: label
        color: Kirigami.Theme.disabledTextColor
        font.pixelSize: Kirigami.Theme.smallFont.pixelSize
        elide: Qt.ElideRight
        Layout.fillWidth: true
    }
    Label {
        text: value
        color: Kirigami.Theme.textColor
        font.pixelSize: Kirigami.Theme.smallFont.pixelSize * (metric.big ? 1.9 : 1.4)
        font.weight: Font.DemiBold
        elide: Qt.ElideRight
        Layout.fillWidth: true
    }
    Label {
        text: hint
        visible: hint.length > 0
        color: Kirigami.Theme.disabledTextColor
        font.pixelSize: Kirigami.Theme.smallFont.pixelSize
        elide: Qt.ElideRight
        Layout.fillWidth: true
    }
}
