/*
    SPDX-FileCopyrightText: 2026 Oleksandr Boichuk

    SPDX-License-Identifier: MIT
*/

// Formatting shared by the representations. The engine publishes every value
// already scaled to human units, and -1 means "the device did not report
// this", so each formatter maps negative/undefined to an em dash.

function fmtW(v) {
    if (v === undefined || v === null || v < 0) {
        return "—";
    }
    return Math.round(v) + " W";
}

function fmtWh(v) {
    if (v === undefined || v === null || v < 0) {
        return "—";
    }
    if (Math.abs(v) >= 1000) {
        return (v / 1000).toFixed(1) + " kWh";
    }
    return Math.round(v) + " Wh";
}

function fmtMin(m) {
    if (m === undefined || m === null || m < 0) {
        return "—";
    }
    // The EMS reports 720 when it has no estimate.
    if (m >= 720) {
        return "—";
    }
    if (m < 60) {
        return m + " min";
    }
    return Math.floor(m / 60) + " h " + (m % 60) + " min";
}

function fmtTemp(t) {
    if (t === undefined || t === null || t < 0) {
        return "—";
    }
    return Math.round(t) + " °C";
}

function fmtVolt(v) {
    if (v === undefined || v === null || v <= 0) {
        return "—";
    }
    return v.toFixed(1) + " V";
}

function fmtCell(v) {
    if (v === undefined || v === null || v < 0) {
        return "—";
    }
    return v.toFixed(2) + " V";
}

function fmtDiff(v) {
    if (v === undefined || v === null || v < 0) {
        return "—";
    }
    return (v * 1000).toFixed(0) + " mV";
}

function fmtSoc(v) {
    if (v === undefined || v === null || v < 0) {
        return "—";
    }
    return Math.round(v) + "%";
}

function fmtClock(ms) {
    if (!ms) {
        return "";
    }
    const d = new Date(ms);
    const hh = ("0" + d.getHours()).slice(-2);
    const mm = ("0" + d.getMinutes()).slice(-2);
    return hh + ":" + mm;
}
// Header freshness: "Updated now" while the last reply is recent.
function fmtAgo(ms) {
    if (!ms) {
        return "";
    }
    const age = Date.now() - ms;
    if (age >= 0 && age < 60000) {
        return "Updated now";
    }
    return "updated " + fmtClock(ms);
}

function stateLabel(state) {
    switch (state) {
        case "charging":
            return "Charging";
        case "discharging":
            return "Discharging";
        case "idle":
            return "Idle";
        default:
            return "";
    }
}

// True when the device is taking power in, false when it is giving it out.
function isCharging(d) {
    return d["state"] === "charging";
}

// A single channel as a number: -1 when the device did not report it, so the
// formatters show `—` and nothing is fabricated as 0.
function watts(v) {
    if (v === undefined || v === null || v < 0) {
        return -1;
    }
    return v;
}

// A channel made of two ports (USB-C = typec1 + typec2): the reported watts
// summed, -1 when neither port reported.
function wattsSum(a, b) {
    const x = watts(a);
    const y = watts(b);
    if (x < 0 && y < 0) {
        return -1;
    }
    return (x < 0 ? 0 : x) + (y < 0 ? 0 : y);
}
