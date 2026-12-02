/*
    SPDX-FileCopyrightText: 2026 Oleksandr Boichuk

    SPDX-License-Identifier: MIT
*/

const test = require("node:test");
const assert = require("node:assert");
const fs = require("node:fs");
const path = require("node:path");
const vm = require("node:vm");

const src = fs.readFileSync(
    path.join(__dirname, "..", "plasmoid", "contents", "ui", "notify.js"), "utf8");
const N = vm.createContext({});
vm.runInContext(src, N);

// A full, healthy sample; each case overrides the keys it cares about.
function sample(over) {
    return Object.assign({
        online: true, error: "", state: "idle", soc: 50, maxChgSoc: 100,
        timeToFullMin: 30, timeToEmptyMin: 120, deviceName: "DELTA 2 Max"
    }, over);
}

function run(samples, lowSoc) {
    let s = N.initial();
    const events = [];
    for (const d of samples) {
        const r = N.step(s, d, lowSoc === undefined ? 20 : lowSoc);
        s = r.next;
        events.push(...r.events);
    }
    return events;
}

test("first sample only primes, never notifies", () => {
    assert.deepStrictEqual(run([sample({ state: "charging", soc: 40 })]), []);
    assert.deepStrictEqual(run([sample({ state: "discharging", soc: 5 })]), []);
});

test("charging and discharging transitions fire once each", () => {
    assert.deepStrictEqual(run([
        sample({ state: "idle" }),
        sample({ state: "charging", soc: 41 }),
        sample({ state: "charging", soc: 42 }),
        sample({ state: "discharging", soc: 42 }),
        sample({ state: "discharging", soc: 41 })
    ]), ["charging", "discharging"]);
});

test("full fires at the reported charge limit, not at 100", () => {
    assert.deepStrictEqual(run([
        sample({ state: "charging", soc: 88, maxChgSoc: 90 }),
        sample({ state: "charging", soc: 90, maxChgSoc: 90 }),
        sample({ state: "charging", soc: 90, maxChgSoc: 90 })
    ]), ["full"]);
});

test("full falls back to 100 when the limit is unreported or 0", () => {
    assert.strictEqual(N.fullSoc({ maxChgSoc: -1 }), 100);
    assert.strictEqual(N.fullSoc({ maxChgSoc: 0 }), 100);
    assert.strictEqual(N.fullSoc({ maxChgSoc: 90 }), 90);
    assert.deepStrictEqual(run([
        sample({ state: "charging", soc: 89, maxChgSoc: -1 }),
        sample({ state: "charging", soc: 100, maxChgSoc: -1 })
    ]), ["full"]);
});

test("idle after full does not report charging started", () => {
    assert.deepStrictEqual(run([
        sample({ state: "charging", soc: 95 }),
        sample({ state: "charging", soc: 100 }),
        sample({ state: "idle", soc: 100 })
    ]), ["full"]);
});

test("full re-arms after the level drops and is reached again", () => {
    assert.deepStrictEqual(run([
        sample({ state: "charging", soc: 99 }),
        sample({ state: "charging", soc: 100 }),
        sample({ state: "discharging", soc: 96 }),
        sample({ state: "charging", soc: 100 })
    ]), ["full", "discharging", "charging", "full"]);
});

test("low fires once per discharge cycle, rearmed 2 points above", () => {
    assert.deepStrictEqual(run([
        sample({ state: "discharging", soc: 30 }),
        sample({ state: "discharging", soc: 20 }),
        sample({ state: "discharging", soc: 19 }),
        sample({ state: "discharging", soc: 21 }),
        sample({ state: "discharging", soc: 19 }),
        sample({ state: "discharging", soc: 22 }),
        sample({ state: "discharging", soc: 18 })
    ], 20), ["low", "low"]);
});

test("low does not fire while charging", () => {
    assert.deepStrictEqual(run([
        sample({ state: "discharging", soc: 40 }),
        sample({ state: "charging", soc: 15 })
    ], 20), ["charging"]);
});

test("offline and error samples are ignored", () => {
    assert.deepStrictEqual(run([
        sample({ state: "idle", soc: 50 }),
        sample({ state: "charging", soc: 51, online: false }),
        sample({ state: "charging", soc: 51, error: "network: timeout" }),
        sample({ state: "charging", soc: 52 })
    ]), ["charging"]);
});

test("a missing SOC never notifies", () => {
    assert.deepStrictEqual(run([
        sample({ state: "idle", soc: 50 }),
        sample({ state: "charging", soc: -1 })
    ]), []);
});

test("unknown state reports no direction event", () => {
    assert.deepStrictEqual(run([
        sample({ state: "", soc: 50 }),
        sample({ state: "", soc: 49 })
    ]), []);
});

test("low threshold above the current level rearms instead of firing", () => {
    // User raises the threshold to 40 while the pack sits at 45: nothing yet,
    // then the level drops through 40.
    assert.deepStrictEqual(run([
        sample({ state: "discharging", soc: 60 }),
        sample({ state: "discharging", soc: 45 })
    ], 40), []);
    assert.deepStrictEqual(run([
        sample({ state: "discharging", soc: 60 }),
        sample({ state: "discharging", soc: 45 }),
        sample({ state: "discharging", soc: 39 })
    ], 40), ["low"]);
});