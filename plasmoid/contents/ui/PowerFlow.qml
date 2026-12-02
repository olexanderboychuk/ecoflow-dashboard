/*
    SPDX-FileCopyrightText: 2026 Oleksandr Boichuk

    SPDX-License-Identifier: MIT
*/

import QtQuick
import "format.js" as F
import QtQuick.Layouts
import QtQuick.Controls

import org.kde.kirigami as Kirigami

// Input watts flow into the battery, output watts flow out of it.
RowLayout {
    id: flow

    required property var values

    spacing: Kirigami.Units.smallSpacing

    property color inColor: Kirigami.Theme.positiveTextColor
    property color outColor: Kirigami.Theme.neutralTextColor
    // -1 when the device did not report the channel: the label reads `—` and
    // the arrow stays dim, never a fabricated 0 W.
    property real inW: F.watts(values["inW"])
    property real outW: F.watts(values["outW"])
    readonly property real big: Kirigami.Theme.smallFont.pixelSize * 1.45

    ColumnLayout {
        Layout.alignment: Qt.AlignVCenter
        spacing: 2

        Label {
            text: qsTr("INPUT")
            color: Kirigami.Theme.disabledTextColor
            font.pixelSize: Kirigami.Theme.smallFont.pixelSize
            font.weight: Font.Medium
        }
        RowLayout {
            spacing: 2
            Glyph {
                glyph: "down"
                color: flow.inColor
                opacity: flow.inW > 0 ? 1.0 : 0.4
                Layout.preferredWidth: flow.big * 1.3
                Layout.preferredHeight: flow.big * 1.3
                Layout.alignment: Qt.AlignVCenter
            }
            Label {
                text: F.fmtW(flow.inW)
                color: flow.inColor
                font.pixelSize: flow.big
                font.weight: Font.DemiBold
            }
        }
    }

    FlowArrow {
        color: flow.inColor
        active: flow.inW > 0
        Layout.fillWidth: true
        Layout.preferredHeight: Kirigami.Units.iconSizes.medium
    }

    Rectangle {
        Layout.preferredWidth: Kirigami.Units.iconSizes.medium
        Layout.preferredHeight: Kirigami.Units.iconSizes.medium
        radius: Kirigami.Units.smallSpacing
        border.width: 1
        border.color: Kirigami.Theme.disabledTextColor
        color: "transparent"

        Glyph {
            glyph: "bolt"
            color: Kirigami.Theme.textColor
            anchors.centerIn: parent
            width: parent.width * 0.62
            height: width
        }
    }

    FlowArrow {
        color: flow.outColor
        active: flow.outW > 0
        Layout.fillWidth: true
        Layout.preferredHeight: Kirigami.Units.iconSizes.medium
    }

    ColumnLayout {
        Layout.alignment: Qt.AlignVCenter
        spacing: 2

        Label {
            text: qsTr("OUTPUT")
            color: Kirigami.Theme.disabledTextColor
            font.pixelSize: Kirigami.Theme.smallFont.pixelSize
            font.weight: Font.Medium
        }
        RowLayout {
            spacing: 2
            Glyph {
                glyph: "up"
                color: flow.outColor
                opacity: flow.outW > 0 ? 1.0 : 0.4
                Layout.preferredWidth: flow.big * 1.3
                Layout.preferredHeight: flow.big * 1.3
                Layout.alignment: Qt.AlignVCenter
            }
            Label {
                text: F.fmtW(flow.outW)
                color: flow.outColor
                font.pixelSize: flow.big
                font.weight: Font.DemiBold
            }
        }
    }
}
