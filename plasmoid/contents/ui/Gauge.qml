/*
    SPDX-FileCopyrightText: 2026 Oleksandr Boichuk

    SPDX-License-Identifier: MIT
*/

import QtQuick
import "format.js" as F
import QtQuick.Controls

import org.kde.kirigami as Kirigami

// Ring gauge: the state colour carries the ring, the bolt/battery and the
// percentage sit inside it.
Item {
    id: gauge

    required property var values

    implicitWidth: 150
    implicitHeight: 150

    property real soc: values["soc"] >= 0 ? values["soc"] : 0
    property real shown: soc
    Behavior on shown { NumberAnimation { duration: 700; easing.type: Easing.InOutCubic } }

    property color accent: values["state"] === "charging"
        ? Kirigami.Theme.positiveTextColor
        : values["state"] === "discharging"
            ? Kirigami.Theme.neutralTextColor
            : Kirigami.Theme.highlightColor
    property color track: Qt.hsla(Kirigami.Theme.textColor.hslHue,
        Kirigami.Theme.textColor.hslSaturation,
        Kirigami.Theme.textColor.hslLightness, 0.3)

    Canvas {
        id: arc
        anchors.fill: parent

        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        Component.onCompleted: requestPaint()

        Connections {
            target: gauge
            function onShownChanged() {
                arc.requestPaint();
            }
            function onAccentChanged() {
                arc.requestPaint();
            }
            function onTrackChanged() {
                arc.requestPaint();
            }
        }

        onPaint: {
            const ctx = getContext("2d");
            ctx.reset();
            ctx.clearRect(0, 0, width, height);

            const size = Math.min(width, height);
            const lw = Math.max(5, size * 0.07);
            const cx = width / 2;
            const cy = height / 2;
            const r = size / 2 - lw * 1.2;

            // Track.
            ctx.lineWidth = lw;
            ctx.lineCap = "round";
            ctx.strokeStyle = gauge.track;
            ctx.beginPath();
            ctx.arc(cx, cy, r, 0, Math.PI * 2);
            ctx.stroke();

            if (gauge.shown > 0) {
                const start = -Math.PI / 2;
                const end = start + (gauge.shown / 100) * Math.PI * 2;
                ctx.save();
                ctx.shadowColor = gauge.accent.toString();
                ctx.shadowBlur = lw * 1.6;
                ctx.strokeStyle = gauge.accent.toString();
                ctx.beginPath();
                ctx.arc(cx, cy, r, start, end);
                ctx.stroke();
                ctx.restore();
            }
        }
    }

    // Bolt at the top inside the ring, percentage centred, as in the design.
    Glyph {
        glyph: gauge.values["state"] === "charging" ? "bolt" : "battery"
        color: gauge.accent
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.top
        anchors.topMargin: gauge.height * 0.13
        width: gauge.height * 0.16
        height: width
    }

    Label {
        anchors.centerIn: parent
        text: F.fmtSoc(values["soc"])
        color: Kirigami.Theme.textColor
        font.pixelSize: Math.max(16, gauge.height * 0.26)
        font.weight: Font.DemiBold
    }
}
