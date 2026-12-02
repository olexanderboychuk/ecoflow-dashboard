/*
    SPDX-FileCopyrightText: 2026 Oleksandr Boichuk

    SPDX-License-Identifier: MIT
*/

import QtQuick

import org.kde.kirigami as Kirigami

// Horizontal power path: line + head, with dots flowing while the channel is live.
Canvas {
    id: arrow

    required property color color
    property bool active: true

    implicitWidth: 60
    property real p

    PropertyAnimation on p {
        from: 0
        to: 1
        duration: 1400
        loops: Animation.Infinite
        easing.type: Easing.Linear
    }

    onPChanged: requestPaint()
    onColorChanged: requestPaint()
    onActiveChanged: requestPaint()
    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()

    onPaint: {
        const ctx = getContext("2d");
        ctx.reset();
        ctx.clearRect(0, 0, width, height);

        const y = height / 2;
        const head = Math.min(6, width * 0.12);
        const faint = Qt.hsla(color.hslHue, color.hslSaturation, color.hslLightness, 0.35);

        ctx.lineWidth = 2;
        ctx.lineCap = "round";
        ctx.lineJoin = "round";
        ctx.strokeStyle = active ? color.toString() : faint.toString();

        ctx.beginPath();
        ctx.moveTo(0, y);
        ctx.lineTo(width - head, y);
        ctx.moveTo(width - head, y - head * 0.7);
        ctx.lineTo(width, y);
        ctx.lineTo(width - head, y + head * 0.7);
        ctx.stroke();

        if (active) {
            ctx.fillStyle = Kirigami.Theme.highlightedTextColor.toString();
            ctx.globalAlpha = 0.8;
            for (let k = 0; k < 3; ++k) {
                const f = (p + k / 3) % 1;
                ctx.beginPath();
                ctx.arc(f * (width - head), y, 1.5, 0, Math.PI * 2);
                ctx.fill();
            }
            ctx.globalAlpha = 1;
        }
    }
}
