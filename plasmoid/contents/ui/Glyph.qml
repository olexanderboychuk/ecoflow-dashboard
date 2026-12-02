/*
    SPDX-FileCopyrightText: 2026 Oleksandr Boichuk

    SPDX-License-Identifier: MIT
*/

import QtQuick

import org.kde.kirigami as Kirigami

// Line-drawn glyphs for the dashboard: port icons, section headers, arrows.
// Theme icon sets vary between styles, so every glyph is drawn on canvas and
// looks identical on every system.
Canvas {
    // The id must not be `glyph`: inside this object an id shadows the `glyph`
    // property, and `switch (glyph)` in onPaint would never match a case.
    id: canvas

    required property string glyph
    property color color: Kirigami.Theme.textColor
    property bool box: false

    implicitWidth: 24
    implicitHeight: 24

    function rr(ctx, x, y, w, h, r) {
        ctx.beginPath();
        ctx.moveTo(x + r, y);
        ctx.lineTo(x + w - r, y);
        ctx.arc(x + w - r, y + r, r, -Math.PI / 2, 0);
        ctx.lineTo(x + w, y + h - r);
        ctx.arc(x + w - r, y + h - r, r, 0, Math.PI / 2);
        ctx.lineTo(x + r, y + h);
        ctx.arc(x + r, y + h - r, r, Math.PI / 2, Math.PI);
        ctx.lineTo(x, y + r);
        ctx.arc(x + r, y + r, r, Math.PI, 1.5 * Math.PI);
        ctx.closePath();
    }

    function bolt(ctx, cx, cy, s) {
        const pts = [[0.62, 0.08], [0.34, 0.52], [0.52, 0.52], [0.44, 0.92], [0.68, 0.44], [0.5, 0.44]];
        ctx.beginPath();
        ctx.moveTo(cx + (pts[0][0] - 0.5) * 2 * s, cy + (pts[0][1] - 0.5) * 2 * s);
        for (let i = 1; i < pts.length; ++i) {
            ctx.lineTo(cx + (pts[i][0] - 0.5) * 2 * s, cy + (pts[i][1] - 0.5) * 2 * s);
        }
        ctx.closePath();
        ctx.fill();
    }

    onPaint: {
        const ctx = getContext("2d");
        ctx.reset();
        ctx.clearRect(0, 0, width, height);

        const s = Math.min(width, height);
        const cx = width / 2;
        const cy = height / 2;

        ctx.lineWidth = Math.max(1, s * 0.06);
        ctx.lineCap = "round";
        ctx.lineJoin = "round";
        ctx.strokeStyle = color.toString();
        ctx.fillStyle = color.toString();

        if (box) {
            rr(ctx, s * 0.05, s * 0.05, s * 0.90, s * 0.90, s * 0.20);
            ctx.stroke();
        }

        switch (glyph) {
        case "solar": {
            const x = cx - 0.32 * s, y = cy - 0.30 * s, w = 0.64 * s, h = 0.60 * s;
            ctx.beginPath();
            ctx.rect(x, y, w, h);
            ctx.moveTo(x + w / 3, y); ctx.lineTo(x + w / 3, y + h);
            ctx.moveTo(x + 2 * w / 3, y); ctx.lineTo(x + 2 * w / 3, y + h);
            ctx.moveTo(x, y + h / 2); ctx.lineTo(x + w, y + h / 2);
            ctx.stroke();
            break;
        }
        case "plug": {
            ctx.beginPath();
            ctx.moveTo(cx - 0.11 * s, cy - 0.30 * s); ctx.lineTo(cx - 0.11 * s, cy - 0.17 * s);
            ctx.moveTo(cx + 0.11 * s, cy - 0.30 * s); ctx.lineTo(cx + 0.11 * s, cy - 0.17 * s);
            ctx.stroke();
            rr(ctx, cx - 0.22 * s, cy - 0.17 * s, 0.44 * s, 0.27 * s, 0.05 * s);
            ctx.stroke();
            ctx.beginPath();
            ctx.moveTo(cx, cy + 0.10 * s); ctx.lineTo(cx, cy + 0.32 * s);
            ctx.stroke();
            break;
        }
        case "car": {
            rr(ctx, cx - 0.32 * s, cy - 0.06 * s, 0.64 * s, 0.22 * s, 0.07 * s);
            ctx.stroke();
            rr(ctx, cx - 0.20 * s, cy - 0.24 * s, 0.40 * s, 0.20 * s, 0.06 * s);
            ctx.stroke();
            ctx.beginPath();
            ctx.arc(cx - 0.18 * s, cy + 0.22 * s, 0.09 * s, 0, Math.PI * 2);
            ctx.moveTo(cx + 0.27 * s, cy + 0.22 * s);
            ctx.arc(cx + 0.18 * s, cy + 0.22 * s, 0.09 * s, 0, Math.PI * 2);
            ctx.stroke();
            break;
        }
        case "usbc": {
            rr(ctx, cx - 0.27 * s, cy - 0.10 * s, 0.54 * s, 0.20 * s, 0.10 * s);
            ctx.stroke();
            break;
        }
        case "outlet": {
            rr(ctx, cx - 0.28 * s, cy - 0.28 * s, 0.56 * s, 0.56 * s, 0.08 * s);
            ctx.stroke();
            ctx.beginPath();
            ctx.moveTo(cx - 0.12 * s, cy - 0.14 * s); ctx.lineTo(cx - 0.12 * s, cy - 0.04 * s);
            ctx.moveTo(cx + 0.12 * s, cy - 0.14 * s); ctx.lineTo(cx + 0.12 * s, cy - 0.04 * s);
            ctx.stroke();
            ctx.beginPath();
            ctx.arc(cx, cy + 0.12 * s, 0.05 * s, 0, Math.PI * 2);
            ctx.fill();
            break;
        }
        case "usba": {
            rr(ctx, cx - 0.27 * s, cy - 0.16 * s, 0.54 * s, 0.32 * s, 0.04 * s);
            ctx.stroke();
            ctx.fillRect(cx - 0.14 * s, cy + 0.02 * s, 0.28 * s, 0.09 * s);
            break;
        }
        case "xt150": {
            rr(ctx, cx - 0.29 * s, cy - 0.15 * s, 0.58 * s, 0.30 * s, 0.15 * s);
            ctx.stroke();
            ctx.beginPath();
            ctx.arc(cx - 0.11 * s, cy, 0.05 * s, 0, Math.PI * 2);
            ctx.moveTo(cx + 0.16 * s, cy);
            ctx.arc(cx + 0.11 * s, cy, 0.05 * s, 0, Math.PI * 2);
            ctx.fill();
            break;
        }
        case "wireless": {
            ctx.beginPath();
            ctx.arc(cx, cy, 0.05 * s, 0, Math.PI * 2);
            ctx.fill();
            ctx.beginPath();
            ctx.arc(cx, cy, 0.17 * s, 0.75 * Math.PI, 1.25 * Math.PI);
            ctx.moveTo(cx + 0.17 * s, cy);
            ctx.arc(cx, cy, 0.17 * s, -0.25 * Math.PI, 0.25 * Math.PI);
            ctx.moveTo(cx - 0.28 * s, cy);
            ctx.arc(cx, cy, 0.28 * s, 0.67 * Math.PI, 1.33 * Math.PI);
            ctx.moveTo(cx + 0.28 * s, cy);
            ctx.arc(cx, cy, 0.28 * s, -0.33 * Math.PI, 0.33 * Math.PI);
            ctx.stroke();
            break;
        }
        case "battery": {
            const bw = 0.44 * s, bh = 0.30 * s;
            rr(ctx, cx - bw / 2, cy - bh / 2, bw, bh, 0.06 * s);
            ctx.stroke();
            ctx.fillRect(cx + bw / 2, cy - 0.06 * s, 0.07 * s, 0.12 * s);
            bolt(ctx, cx - 0.02 * s, cy, bh * 0.34);
            break;
        }
        case "bolt": {
            bolt(ctx, cx, cy, s * 0.40);
            break;
        }
        case "chart": {
            ctx.beginPath();
            ctx.moveTo(cx - 0.34 * s, cy + 0.26 * s);
            ctx.lineTo(cx - 0.12 * s, cy - 0.10 * s);
            ctx.lineTo(cx + 0.05 * s, cy + 0.08 * s);
            ctx.lineTo(cx + 0.30 * s, cy - 0.26 * s);
            ctx.lineTo(cx + 0.34 * s, cy - 0.10 * s);
            ctx.moveTo(cx + 0.30 * s, cy - 0.26 * s);
            ctx.lineTo(cx + 0.14 * s, cy - 0.22 * s);
            ctx.stroke();
            break;
        }
        case "shield": {
            ctx.beginPath();
            ctx.moveTo(cx, cy - 0.34 * s);
            ctx.lineTo(cx - 0.26 * s, cy - 0.16 * s);
            ctx.lineTo(cx - 0.26 * s, cy + 0.06 * s);
            ctx.quadraticCurveTo(cx - 0.26 * s, cy + 0.30 * s, cx, cy + 0.36 * s);
            ctx.quadraticCurveTo(cx + 0.26 * s, cy + 0.30 * s, cx + 0.26 * s, cy + 0.06 * s);
            ctx.lineTo(cx + 0.26 * s, cy - 0.16 * s);
            ctx.closePath();
            ctx.stroke();
            break;
        }
        case "up": {
            ctx.beginPath();
            ctx.moveTo(cx, cy + 0.32 * s);
            ctx.lineTo(cx, cy - 0.26 * s);
            ctx.moveTo(cx - 0.13 * s, cy - 0.13 * s);
            ctx.lineTo(cx, cy - 0.26 * s);
            ctx.lineTo(cx + 0.13 * s, cy - 0.13 * s);
            ctx.stroke();
            break;
        }
        case "down": {
            ctx.beginPath();
            ctx.moveTo(cx, cy - 0.32 * s);
            ctx.lineTo(cx, cy + 0.26 * s);
            ctx.moveTo(cx - 0.13 * s, cy + 0.13 * s);
            ctx.lineTo(cx, cy + 0.26 * s);
            ctx.lineTo(cx + 0.13 * s, cy + 0.13 * s);
            ctx.stroke();
            break;
        }
        }
    }

    onGlyphChanged: requestPaint()
    onColorChanged: requestPaint()
    onBoxChanged: requestPaint()
    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()
}
