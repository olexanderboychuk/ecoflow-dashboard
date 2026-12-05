/* SPDX-FileCopyrightText: 2026 Oleksandr Boichuk

   SPDX-License-Identifier: MIT
*/

const assert = require("node:assert/strict");
const fs = require("node:fs");
const path = require("node:path");
const test = require("node:test");

const root = path.resolve(__dirname, "..");
const configDir = path.join(root, "plasmoid/contents/ui/config");
const schema = fs.readFileSync(path.join(root, "plasmoid/contents/config/main.xml"), "utf8");
const entryNames = [...schema.matchAll(/<entry\s+name="([^"]+)"/g)].map((match) => match[1]);

test("shared config page exposes every setting and its default property", () => {
    const basePath = path.join(configDir, "ConfigPage.qml");
    assert.ok(fs.existsSync(basePath), "ConfigPage.qml must exist");
    const base = fs.readFileSync(basePath, "utf8");

    for (const name of entryNames) {
        assert.match(base, new RegExp(`property var cfg_${name}\\b`), `missing cfg_${name}`);
        assert.match(base, new RegExp(`property var cfg_${name}Default\\b`), `missing cfg_${name}Default`);
    }
});

test("all config categories inherit the shared config page", () => {
    for (const name of ["ConfigGeneral.qml", "ConfigPanels.qml", "ConfigNotifications.qml"]) {
        const qml = fs.readFileSync(path.join(configDir, name), "utf8");
        assert.match(qml, /^ConfigPage\s*\{/m, `${name} must use ConfigPage as its root`);
    }
});

test("missing telemetry error keeps the error row hidden", () => {
    const qml = fs.readFileSync(path.join(root, "plasmoid/contents/ui/FullRepresentation.qml"), "utf8");
    assert.match(qml, /visible:\s*full\.configured\s*&&\s*\(values\["error"\]\s*\?\?\s*""\)\.length\s*>\s*0/);
});
