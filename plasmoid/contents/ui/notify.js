/*
    SPDX-FileCopyrightText: 2026 Oleksandr Boichuk

    SPDX-License-Identifier: MIT
*/

// Pure battery notification decisions. No Qt, no state.
// Step(prev, d, lowSoc) returns { next, events } where events is an array of
// "charging" | "discharging" | "full" | "low".

function initial() {
    return { primed: false, state: "", soc: -1, fullArmed: true, lowArmed: true };
}

function fullSoc(d) {
    const m = d["maxChgSoc"];
    return (typeof m === "number" && m > 0) ? m : 100;
}

function usable(d) {
    if (!d) return false;
    if (!d["online"]) return false;
    const err = d["error"];
    if (err && String(err).length > 0) return false;
    const soc = d["soc"];
    return (typeof soc === "number" && soc >= 0);
}

function step(prev, d, lowSoc) {
    if (!usable(d)) {
        return { next: prev, events: [] };
    }

    const soc = d["soc"];
    const state = String(d["state"] || "");
    const full = fullSoc(d);

    if (!prev.primed) {
        // First real sample: arm the latches, never notify.
        return {
            next: {
                primed: true,
                state: state,
                soc: soc,
                fullArmed: soc < full,
                lowArmed: soc > lowSoc
            },
            events: []
        };
    }

    const events = [];

    // Charging started: state becomes charging while below the full threshold,
    // OR transitioning from discharging (new cycle even at full SOC).
    if (state === "charging" && prev.state !== "charging" && (soc < full || prev.state === "discharging")) {
        events.push("charging");
    }

    // Discharging started.
    if (state === "discharging" && prev.state !== "discharging") {
        events.push("discharging");
    }

    // Fully charged: SOC crosses the full threshold upward.
    if (prev.fullArmed && soc >= full) {
        events.push("full");
    }

    // Low energy: SOC at/below threshold while not charging, once per cycle.
    if (prev.lowArmed && soc <= lowSoc && state !== "charging") {
        events.push("low");
    }

    // Rearm for the next sample.
    const fullArmed = soc < full;
    let lowArmed = prev.lowArmed;
    if (soc <= lowSoc) {
        lowArmed = false;
    } else if (soc >= lowSoc + 2) {
        lowArmed = true;
    }

    return {
        next: {
            primed: true,
            state: state,
            soc: soc,
            fullArmed: fullArmed,
            lowArmed: lowArmed
        },
        events: events
    };
}