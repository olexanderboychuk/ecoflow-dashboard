/*
    SPDX-FileCopyrightText: 2026 Oleksandr Boichuk

    SPDX-License-Identifier: MIT
*/

import QtQuick
import "format.js" as F
import QtQuick.Layouts
import QtQuick.Controls

import org.kde.kirigami as Kirigami

// Input/output watts over the last ~30 polls, with a watt scale and a time axis.
Item {
    id: chart

    required property var values

    implicitWidth: 300
    implicitHeight: 150

    // Ring buffer of the last polls (60 at 30 s is half an hour).
    property var samples: []
    property real stamped: 0
    property string sampleSn: ""

    property color inColor: Kirigami.Theme.positiveTextColor
    property color outColor: Kirigami.Theme.neutralTextColor
    property color grid: Qt.hsla(Kirigami.Theme.textColor.hslHue,
        Kirigami.Theme.textColor.hslSaturation,
        Kirigami.Theme.textColor.hslLightness, 0.25)

    // Plot insets: the left gutter carries the watt labels, the bottom the time,
    // and the right the last label ("now"), which is right-aligned.
    property real padLeft: Kirigami.Theme.smallFont.pixelSize * 3.2
    property real padBottom: Kirigami.Theme.smallFont.pixelSize * 1.6
    property real padTop: Kirigami.Units.smallSpacing
    property real padRight: Kirigami.Theme.smallFont.pixelSize * 1.8
    property real niceMax: 300

    function capture() {
        const sn = String(values["sn"] ?? "");
        if (sn !== sampleSn) {
            sampleSn = sn;
            samples = [];
            stamped = 0;
            canvas.requestPaint();
        }
        const lastSeen = values["lastSeen"];
        if (!lastSeen || lastSeen === stamped) {
            return;
        }
        const inW = F.watts(values["inW"]);
        const outW = F.watts(values["outW"]);
        stamped = lastSeen;
        if (inW < 0 && outW < 0) {
            // A reply that reported no watts is not a data point: the chart
            // stays empty rather than plotting a fabricated 0.
            return;
        }
        samples.push([lastSeen, Math.max(0, inW), Math.max(0, outW)]);
        if (samples.length > 60) {
            samples.shift();
        }
        canvas.requestPaint();
    }

    onValuesChanged: capture()
    onWidthChanged: canvas.requestPaint()
    onHeightChanged: canvas.requestPaint()
    Component.onCompleted: {
        capture();
        canvas.requestPaint();
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: Kirigami.Units.smallSpacing

        RowLayout {
            Layout.fillWidth: true
            spacing: Kirigami.Units.smallSpacing

            Glyph {
                glyph: "chart"
                color: Kirigami.Theme.textColor
                Layout.preferredWidth: Kirigami.Units.iconSizes.small
                Layout.preferredHeight: Kirigami.Units.iconSizes.small
            }
            Label {
                text: qsTr("Power history")
                color: Kirigami.Theme.textColor
                font.weight: Font.DemiBold
            }
            Item {
                Layout.fillWidth: true
                implicitHeight: 0
            }
            Rectangle {
                Layout.preferredWidth: 12
                Layout.preferredHeight: 2
                color: chart.inColor
                Layout.alignment: Qt.AlignVCenter
            }
            Label {
                text: qsTr("Input")
                color: Kirigami.Theme.disabledTextColor
                font.pixelSize: Kirigami.Theme.smallFont.pixelSize
            }
            Rectangle {
                Layout.preferredWidth: 12
                Layout.preferredHeight: 2
                color: chart.outColor
                Layout.alignment: Qt.AlignVCenter
            }
            Label {
                text: qsTr("Output")
                color: Kirigami.Theme.disabledTextColor
                font.pixelSize: Kirigami.Theme.smallFont.pixelSize
            }
        }

        Canvas {
            id: canvas
            Layout.fillWidth: true
            Layout.fillHeight: true

            function series(ctx, col, line) {
                const n = chart.samples.length;
                if (n < 2) {
                    return;
                }
                const plotW = width - chart.padLeft - chart.padRight;
                const plotH = height - chart.padTop - chart.padBottom;

                ctx.save();
                ctx.beginPath();
                for (let i = 0; i < n; ++i) {
                    const x = chart.padLeft + (i / (n - 1)) * plotW;
                    const y = chart.padTop + plotH - (chart.samples[i][col] / chart.niceMax) * plotH;
                    if (i === 0) {
                        ctx.moveTo(x, y);
                    } else {
                        ctx.lineTo(x, y);
                    }
                }
                ctx.shadowColor = line;
                ctx.shadowBlur = 6;
                ctx.lineWidth = 2;
                ctx.lineJoin = "round";
                ctx.strokeStyle = line;
                ctx.stroke();
                ctx.restore();
            }

            onPaint: {
                const ctx = getContext("2d");
                ctx.reset();
                ctx.clearRect(0, 0, width, height);

                const n = chart.samples.length;

                // Round the scale up to the next 100 W so the labels stay round.
                let m = 300;
                for (let i = 0; i < n; ++i) {
                    m = Math.max(m, chart.samples[i][1], chart.samples[i][2]);
                }
                chart.niceMax = Math.ceil(m / 100) * 100;

                const plotW = width - chart.padLeft - chart.padRight;
                const plotH = height - chart.padTop - chart.padBottom;
                const labelFont = Math.round(Kirigami.Theme.smallFont.pixelSize * 0.9);

                // Watt grid: four round labels, guides at each step.
                ctx.font = labelFont + "px " + Kirigami.Theme.defaultFont.family;
                ctx.fillStyle = Kirigami.Theme.disabledTextColor;
                ctx.textBaseline = "middle";
                ctx.textAlign = "right";
                for (let f = 0; f <= 1; f += 1 / 3) {
                    const y = chart.padTop + plotH - f * plotH;
                    ctx.fillText(F.fmtW(Math.round(chart.niceMax * f)), chart.padLeft - 6, y);
                    ctx.strokeStyle = chart.grid;
                    ctx.lineWidth = 1;
                    ctx.beginPath();
                    ctx.moveTo(chart.padLeft, y);
                    ctx.lineTo(chart.padLeft + plotW, y);
                    ctx.stroke();
                }

                // Time axis: five ticks, the last one is "now", right-aligned so
                // it fits inside the canvas.
                if (n > 1) {
                    for (let k = 0; k <= 4; ++k) {
                        const i = Math.round(k * (n - 1) / 4);
                        const x = chart.padLeft + (i / (n - 1)) * plotW;
                        ctx.textAlign = k === 4 ? "right" : "center";
                        ctx.strokeStyle = chart.grid;
                        ctx.beginPath();
                        ctx.moveTo(x, chart.padTop);
                        ctx.lineTo(x, chart.padTop + plotH);
                        ctx.stroke();
                        ctx.fillText(k === 4 ? qsTr("now") : F.fmtClock(chart.samples[i][0]), x, chart.padTop + plotH + chart.padBottom / 2);
                    }
                }

                series(ctx, 2, chart.outColor);
                series(ctx, 1, chart.inColor);
            }

            onWidthChanged: requestPaint()
            onHeightChanged: requestPaint()
        }
    }
}
