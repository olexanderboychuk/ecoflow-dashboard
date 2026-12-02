/*
    SPDX-FileCopyrightText: 2026 Oleksandr Boichuk

    SPDX-License-Identifier: MIT
*/
import QtQuick
import "format.js" as F

import org.kde.kirigami as Kirigami

// Ring + percentage, measured so the row always fits, centered in the slot.
Item {
    id: compact

    required property var values
    property bool configured: true
    property bool vertical: false

    signal activated()

    readonly property string chargeMode: values["state"] ?? "discharging"
    readonly property real soc: values["soc"] >= 0 ? values["soc"] : 0
    readonly property color stateColor: !compact.configured
        ? Kirigami.Theme.disabledTextColor
        : soc >= 60 ? "#3ec46d" : soc >= 20 ? "#e8b53a" : "#e0564f"

    implicitWidth: ringSize + spacing + Math.max(label.implicitWidth, widestLabel.width)
    implicitHeight: Kirigami.Units.iconSizes.medium
    readonly property real ringSize: Kirigami.Units.iconSizes.small
    readonly property real spacing: Kirigami.Units.smallSpacing

    TextMetrics {
        id: widestLabel
        font: label.font
        text: "100%"
    }

    TapHandler {
        onTapped: compact.activated()
    }

    Canvas {
        id: ring
        x: (compact.width - ring.width - compact.spacing - label.width) / 2
        anchors.verticalCenter: parent.verticalCenter
        width: ringSize
        height: ringSize

        property real shown: compact.configured ? soc : 0
        property real head: 0
        Behavior on shown { NumberAnimation { duration: 500; easing.type: Easing.InOutCubic } }
        onShownChanged: requestPaint()
        onHeadChanged: requestPaint()

        // Animated sweep of the arc head while charging.
        SequentialAnimation {
            loops: Animation.Infinite
            running: compact.configured && compact.chargeMode === "charging"
            NumberAnimation {
                target: ring
                property: "head"
                from: 0
                to: 1
                duration: 2000
                easing.type: Easing.InOutSine
            }
        }

        onPaint: {
            const ctx = getContext("2d");
            ctx.reset();
            ctx.clearRect(0, 0, width, height);

            const d = Math.min(width, height);
            if (d < 6) {
                return;
            }

            const cx = width / 2;
            const cy = height / 2;
            const lw = Math.max(1.5, d * 0.13);
            const r = d / 2 - lw;

            ctx.lineCap = "round";
            ctx.lineWidth = lw;
            ctx.strokeStyle = "#3a3d42";
            ctx.beginPath();
            ctx.arc(cx, cy, r, 0, Math.PI * 2);
            ctx.stroke();

            if (!compact.configured) {
                return;
            }

            const start = -Math.PI / 2;
            const sweep = soc / 100 * Math.PI * 2;
            if (soc > 0) {
                ctx.shadowColor = stateColor;
                ctx.shadowBlur = d * 0.14;
                ctx.strokeStyle = stateColor;
                ctx.beginPath();
                ctx.arc(cx, cy, r, start, start + sweep);
                ctx.stroke();

                if (chargeMode === "charging") {
                    const ha = start + head * sweep;
                    ctx.shadowBlur = d * 0.2;
                    ctx.fillStyle = stateColor;
                    ctx.beginPath();
                    ctx.arc(cx + Math.cos(ha) * r, cy + Math.sin(ha) * r, lw * 1.1, 0, Math.PI * 2);
                    ctx.fill();
                }
            }

            ctx.shadowBlur = 0;
            ctx.fillStyle = stateColor;

            if (chargeMode === "charging") {
                const s = r * 0.9;
                const pts = [[0.62, 0.08], [0.34, 0.52], [0.52, 0.52], [0.44, 0.92], [0.68, 0.44], [0.5, 0.44]];
                ctx.beginPath();
                ctx.moveTo(cx + (pts[0][0] - 0.5) * s * 2, cy + (pts[0][1] - 0.5) * s * 2);
                for (let i = 1; i < pts.length; ++i) {
                    ctx.lineTo(cx + (pts[i][0] - 0.5) * s * 2, cy + (pts[i][1] - 0.5) * s * 2);
                }
                ctx.closePath();
                ctx.fill();
            } else {
                const w = r * 1.1;
                const h = r * 0.62;
                const x = cx - w / 2;
                const y = cy - h / 2;
                ctx.lineWidth = Math.max(1, d * 0.05);
                ctx.strokeStyle = stateColor;
                ctx.strokeRect(x, y, w, h);
                ctx.fillRect(x + w, cy - h * 0.18, d * 0.07, h * 0.36);
                const fill = Math.max(0, Math.min(1, soc / 100));
                ctx.fillRect(x + lw * 0.6, y + lw * 0.6, (w - lw * 1.2) * fill, h - lw * 1.2);
            }
        }
    }

    Text {
        id: label
        text: compact.configured ? F.fmtSoc(values["soc"]) : "—"
        font.pixelSize: 11
        font.weight: Font.DemiBold
        color: compact.configured ? Kirigami.Theme.textColor : Kirigami.Theme.disabledTextColor
        anchors {
            left: ring.right
            leftMargin: spacing
            verticalCenter: parent.verticalCenter
        }
    }
}
