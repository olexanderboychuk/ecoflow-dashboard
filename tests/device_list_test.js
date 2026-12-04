/* SPDX-FileCopyrightText: 2026 Oleksandr Boichuk */

/* SPDX-License-Identifier: MIT */

const test = require("node:test");
const assert = require("node:assert");
const fs = require("node:fs");
const path = require("node:path");
const vm = require("node:vm");

const src = fs.readFileSync(
    path.join(__dirname, "..", "plasmoid", "contents", "ui", "devices.js"), "utf8");
const D = vm.createContext({});
vm.runInContext(src, D);

test("maskSn keeps only the last four characters", () => {
    assert.strictEqual(D.maskSn("R1234567890"), "…7890");
    assert.strictEqual(D.maskSn("AB"), "…AB");
    assert.strictEqual(D.maskSn(""), "");
    assert.strictEqual(D.maskSn(undefined), "");
});

test("rows fall back to the product name, then a generic name", () => {
    const rows = D.rows([
        { sn: "A1", name: "", product: "DELTA 2 Max", online: true },
        { sn: "B2", name: "Desk", product: "RIVER 2 Pro", online: false },
        { sn: "C3", name: "", product: "", online: true }
    ], "", "", false);
    const bySn = Object.fromEntries(rows.map(r => [r.sn, r]));
    assert.strictEqual(bySn.A1.name, "DELTA 2 Max");
    assert.strictEqual(bySn.A1.detail, "");
    assert.strictEqual(bySn.B2.name, "Desk");
    assert.strictEqual(bySn.B2.detail, "RIVER 2 Pro");
    assert.strictEqual(bySn.C3.name, "EcoFlow device");
    assert.strictEqual(bySn.A1.serial, "…A1");
    assert.strictEqual(bySn.A1.online, true);
    assert.strictEqual(bySn.B2.online, false);
});

test("rows put the current device first, then online, then name", () => {
    const rows = D.rows([
        { sn: "z", name: "Zulu", product: "", online: true },
        { sn: "a", name: "alpha", product: "", online: false },
        { sn: "m", name: "Mike", product: "", online: true }
    ], "a", "alpha", false);
    assert.deepStrictEqual(Array.from(rows, r => r.sn), ["a", "m", "z"]);
    assert.strictEqual(rows[0].current, true);
});

test("rows keep a current device that the account list does not contain", () => {
    const rows = D.rows(
        [{ sn: "other", name: "Other", product: "", online: true }],
        "mine", "My station", true);
    assert.deepStrictEqual(Array.from(rows, r => r.sn), ["mine", "other"]);
    assert.strictEqual(rows[0].name, "My station");
    assert.strictEqual(rows[0].serial, "…mine");
    assert.strictEqual(rows[0].current, true);
    assert.strictEqual(rows[0].online, true);
});

test("rows never duplicate the current device", () => {
    const rows = D.rows(
        [{ sn: "mine", name: "Mine", product: "", online: true }],
        "mine", "Mine", true);
    assert.strictEqual(rows.length, 1);
    assert.strictEqual(rows[0].current, true);
});

test("rows ignore entries without a serial and non-array input", () => {
    assert.deepStrictEqual(Array.from(D.rows(undefined, "", "", false)), []);
    assert.deepStrictEqual(Array.from(D.rows([{ sn: "", name: "Ghost" }], "", "", false)), []);
});
