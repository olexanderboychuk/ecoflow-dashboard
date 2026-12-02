/*
    SPDX-FileCopyrightText: 2026 Oleksandr Boichuk

    SPDX-License-Identifier: MIT
*/

import QtQuick
import QtQuick.Layouts

import org.kde.kirigami as Kirigami

// Equal-width metric columns with hairline separators: {label, value} rows.
RowLayout {
    id: mrow

    required property var items
    // Headline rows (the three health numbers) render their values larger.
    property bool big: false
    Layout.fillWidth: true
    spacing: Kirigami.Units.largeSpacing

    Repeater {
        model: items

        delegate: RowLayout {
            Layout.fillWidth: true
            spacing: Kirigami.Units.smallSpacing

            Metric {
                label: modelData.label
                value: modelData.value
                big: mrow.big
                Layout.fillWidth: true
            }
            Rectangle {
                visible: index < items.length - 1
                Layout.preferredWidth: 1
                Layout.fillHeight: true
                color: Kirigami.Theme.disabledTextColor
                opacity: 0.35
            }
        }
    }
}
