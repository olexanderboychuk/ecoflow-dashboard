# Detail Panel Redesign Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Make the plasmoid's detail panel (full representation) render the user's design picture exactly, with the extra data the picture omits behind Configuration checkboxes that default off.

**Architecture:** QML-only change inside `plasmoid/contents/ui/` (the section sequence, the ring, the port rows, the metric rows) plus one engine change: the synthetic mock is retuned to the picture's numbers so `plasmoidviewer … mock` renders that exact screen. The normalized key contract, signing, HTTP client and compact representation are untouched.

**Tech Stack:** Qt 6.11 / Plasma 6.8 plasmoid (QML, Kirigami), C++17 data-engine plugin, Qt Test + ctest, CMake (Unix Makefiles, Debug, prefix `/usr`).

**Spec:** `docs/superpowers/specs/2026-12-02-detail-panel-redesign-design.md`

## Global Constraints

- Package id `io.github.olexanderboychuk.ecoflowdashboard`; plasmoid has **no** `CMakeLists.txt` (`install(DIRECTORY plasmoid/ …)` in the root `CMakeLists.txt`).
- Every file's lines 1–5 are the SPDX header (`SPDX-FileCopyrightText: 2026 …`, blank line, `SPDX-License-Identifier: MIT`).
- Visual children take `required property var values` and read **only** normalized keys (`EcoModel::normalize` in `engine/ecomodel.h`) — no `Plasmoid`/`Plasma5Support` imports in `Gauge`, `PowerFlow`, `HistoryChart`, `PortRow`, `MetricRow`, `Metric`.
- Spacing is `Kirigami.Units.smallSpacing`/`largeSpacing`/`gridUnit`; colours are Kirigami Theme roles (`textColor`, `disabledTextColor`, `positiveTextColor`, `neutralTextColor`, `highlightColor`), with `Qt.hsla(…, alpha)` variants. Panel width stays 340 px.
- Missing data is `-1`/`false` from `EcoModel::pick`; formatters in `plasmoid/contents/ui/format.js` map negative/undefined to `—`. Never fabricate `0`.
- Secrets are never printed; keys come only from the source string, config, or env.
- New QObject sources need `CMAKE_AUTOMOC` and the target list; `tests/` targets list the engine `.cpp` files they exercise (`tests/CMakeLists.txt`).
- **No git in this tree.** Commit steps are replaced by the live checkpoint: `cmake --build build && kpackagetool6 -t Plasma/Applet -i plasmoid` (installs to `~/.local/share/plasma/plasmoids`, which plasmoidviewer reads). Kill the previous viewer with `pkill -f plasmoidviewer` before launching the next.
- Visual checks: `plasmoidviewer -a io.github.olexanderboychuk.ecoflowdashboard -f application -s 360x980 mock`, then `spectacle -b -n -o /tmp/opencode/panel-N.png` (needs `DISPLAY=:0`), then read the PNG and compare with the design picture.
- Every task ends with `ctest --test-dir build --output-on-failure` green (4 targets).

## Review Focus

- **Small panel sizes** — sections hide by height threshold; at 340×200 the widget must show only header + ring, with no clipped, overlapping, or half-drawn rows. Expect: graceful truncation, not a broken layout. → Task 5, Step 4.
- **A device that reports nothing** — absent keys are `-1`; the health row, lifetime row, and port values must read `—`, never `0`, and the hero hairline must not appear next to empty text. → Task 4, Step 4 (model_test's absent-key assertions stay green) and Task 3, Step 4.
- **Idle vs reporting ports** — `0 W` is dimmed, a port reporting watts is bold white; `—` (never reported) stays dim. Expect: dimming follows the reading, not the label. → Task 3, Step 4.
- **Configuration defaults** — the panel opens as the picture; the new toggles must be off on a fresh install and must not echo keys. → Task 5, Steps 3–4.
- **Light theme** — colours are Theme roles, so the panel must stay legible (no white-on-white) in a light theme. → Task 2, Step 4.

---

### Task 1: Mock scenario matches the design (engine)

**Files:**
- Modify: `engine/ecoflowengine.h` (declare `mockRaw` inside `namespace Eco`)
- Modify: `engine/ecoflowengine.cpp` (`mockRaw` at :38, `Source::publishMock` at :208)
- Test: `tests/source_test.cpp` (add `mockMatchesDesign()`, add the missing SPDX header on lines 1–5)

**Interfaces:**
- Consumes: `EcoModel::normalize(raw, sn, deviceName, productType, model, online) → QVariantMap` (`engine/ecomodel.h`)
- Produces: `Eco::mockRaw(int step) → QVariantMap`, the raw DELTA 2 Max key set at the design's scenario; normalized keys the UI reads (`soc`, `inW`, `outW`, `solarW`, `acInW`, `acOutW`, `carW`, `typec1W`, `typec2W`, `usb1W`, `usb2W`, `xt150W1`, `xt150W2`, `wirelessW`, `soh`, `cycles`, `maxVolDiffV`, `energyWh`, `chgWh`, `state`).

- [ ] **Step 1: Write the failing test** in `tests/source_test.cpp`, after `responseDoesNotWaitForPollingInterval`:

```cpp
void mockMatchesDesign()
{
    const QVariantMap d = EcoModel::normalize(Eco::mockRaw(20),
        QStringLiteral("MOCK00000000"), QStringLiteral("EcoFlow DELTA 2 Max"), 81, 1, true);
    QCOMPARE(d["soc"].toInt(), 100);
    QCOMPARE(d["state"].toString(), QStringLiteral("charging"));
    QCOMPARE(d["inW"].toInt(), 256);
    QCOMPARE(d["outW"].toInt(), 256);
    QCOMPARE(d["solarW"].toInt(), 0);
    QCOMPARE(d["acInW"].toInt(), 256);
    QCOMPARE(d["acOutW"].toInt(), 256);
    QCOMPARE(d["carW"].toInt(), 0);
    QCOMPARE(d["typec1W"].toInt() + d["typec2W"].toInt(), 0);
    QCOMPARE(d["usb1W"].toInt() + d["usb2W"].toInt(), 0);
    QCOMPARE(d["xt150W1"].toInt() + d["xt150W2"].toInt(), 0);
    QCOMPARE(d["wirelessW"].toInt(), 0);
    QCOMPARE(d["soh"].toInt(), 99);
    QCOMPARE(d["cycles"].toInt(), 75);
    QVERIFY(qAbs(d["maxVolDiffV"].toDouble() - 0.064) < 1e-9);
    QCOMPARE(d["energyWh"].toInt(), 2100);
    QCOMPARE(d["chgWh"].toInt(), 164300);
}
```

Add `#include "ecomodel.h"` to the test's includes.

- [ ] **Step 2: Run it and confirm it fails**

Run: `cmake --build build --target source_test && ctest --test-dir build -R source_test --output-on-failure`
Expected: FAIL — `mockRaw` is not declared in `Eco` (SCRIPT/COMPILE ERROR), and once declared the values are the current sine-wave scenario.

- [ ] **Step 3: Retune `mockRaw(step)`** in `engine/ecoflowengine.cpp`, keeping the raw key names and the string-valued shape. Move `mockRaw` out of the anonymous namespace (leave `envOr` inside it), and declare it in `engine/ecoflowengine.h`: `QVariantMap mockRaw(int step);` inside `namespace Eco`. Pinned values (the design's screen): `bms_bmsStatus.soc` 100, `f32ShowSoc` 100.0, `vol` 51200 (mV, fixed — no sine), `fullCap` 41016, `remainCap` `fullCap * soc / 100`, `soh` 99, `cycles` 75, `maxVolDiff` 64, `minCellVol` 3320, `maxCellVol` 3384, `minCellTemp` 24, `maxCellTemp` 31, `temp` 28, `maxMosTemp` 34, `mppt.mpptTemp` 36; ramp the watts over the first 8 steps so the chart shows the rise: `wattsInSum = qMin(256, step * 32)`, `wattsOutSum` 256, `inv.inputWatts` = wattsInSum, `inv.outputWatts` 256, `inv.acInVol` 230000, `inv.acInAmp` (256/230)*1000, `inv.acInFreq` 50, `mppt.inWatts` 0, `mppt.pv2InWatts` 0, `pd.carWatts` 0, `pd.typec1Watts` 0, `pd.typec2Watts` 0, `pd.usb1Watts` 0, `pd.usb2Watts` 0, `pd.wireWatts` 0, `pd.XT150Watts1` 0, `pd.XT150Watts2` 0; `bms_emsStatus.chgState` 2, `chgRemainTime` 0, `dsgRemainTime` 400, `maxChargeSoc` 90, `minDsgSoc` 20; `inv.cfgAcEnabled` 1, `inv.cfgAcXboost` 1, `inv.standbyMins` 720; `bms_bmsInfo.accuChgEnergy` 164300, `accuDsgEnergy` 98000; keep the 2-pack `bms_kitInfo.watts` array (soc 100, curPower 128) and `kitNum` 2. In `Source::publishMock`, the device name becomes `QStringLiteral("EcoFlow DELTA 2 Max")`.

- [ ] **Step 4: Run the tests**

Run: `ctest --test-dir build --output-on-failure`
Expected: PASS, all 4 targets. `model_test`'s scaling fixtures are untouched.

- [ ] **Step 5: Checkpoint**

Run: `cmake --build build --target ecoflow`
Expected: the plugin builds. The mock screen itself is read visually in Tasks 2–5; the probe path stays untouched, so `ecoflowprobe` keeps the same key set.

---

### Task 2: Hero — ring, hairline, state column

**Files:**
- Modify: `plasmoid/contents/ui/Gauge.qml` (ring thickness :64, bolt placement :92-111)
- Modify: `plasmoid/contents/ui/FullRepresentation.qml` (hero RowLayout :155-190, add a `Divider` between the header and the hero)

**Interfaces:**
- Consumes: `values` keys `soc`, `state`, `energyWh`; `format.js` `F.fmtSoc`, `F.fmtWh`, `F.stateLabel`; `Badge { text; accent }`; `Glyph { glyph; color }`
- Produces: `Gauge` unchanged interface (`required property var values`, `property color accent` — `FullRepresentation` keeps reading `gaugeHero.accent` for the badge).

- [ ] **Step 1: Capture the current state**

Run: `kpackagetool6 -t Plasma/Applet -i plasmoid && plasmoidviewer -a io.github.olexanderboychuk.ecoflowdashboard -f application -s 360x980 mock & sleep 4; spectacle -b -n -o /tmp/opencode/panel-2-before.png; pkill -f plasmoidviewer`
Then read the PNG and list the deltas from the picture: ring too thick, bolt sitting directly above the percentage, no hairline between ring and text, no divider under the header.

- [ ] **Step 2: Rework `Gauge.qml`** — ring `lineWidth = Math.max(5, size * 0.07)`; radius `size / 2 - lw * 1.2` (unchanged); keep the track at 30 % alpha and the accent glow. Put the `Glyph` bolt/battery at the top inside the ring (`anchors.horizontalCenter: parent.horizontalCenter`, `anchors.top: parent.top`, `topMargin: height * 0.13`, width `height * 0.16`) and the percentage as a centered `Label` (`font.pixelSize: Math.max(16, height * 0.26)`, `Font.DemiBold`) — drop the `ColumnLayout` that stacks them.

- [ ] **Step 3: Rework the hero row in `FullRepresentation.qml`** — add `Divider { Layout.fillWidth: true }` immediately after the header RowLayout; in the hero RowLayout insert a 1 px vertical hairline between `Gauge` and the text column (`Rectangle { Layout.preferredWidth: 1; Layout.preferredHeight: gaugeHero.Layout.preferredWidth; color: full.line }`). Keep the state label, `F.fmtWh(energyWh) + " " + qsTr("remaining")`, and the `Fully charged` badge exactly as they are.

- [ ] **Step 4: Verify visually, in both themes**

Run: `kpackagetool6 -t Plasma/Applet -i plasmoid && plasmoidviewer -a io.github.olexanderboychuk.ecoflowdashboard -f application -s 360x980 mock & sleep 4; spectacle -b -n -o /tmp/opencode/panel-2.png; pkill -f plasmoidviewer`
Then the same with `-t BreezeLight` → `/tmp/opencode/panel-2-light.png`. Read both. Expected: ring thin, bolt at the top inside, `100%` centred, hairline between ring and `Charging`, `2.1 kWh remaining`, `Fully charged` pill, divider under the header; light-theme text stays legible.

- [ ] **Step 5: Checkpoint** — `cmake --build build && ctest --test-dir build --output-on-failure` green.

---

### Task 3: Port rows — boxed glyph, reading-driven value

**Files:**
- Modify: `plasmoid/contents/ui/PortRow.qml` (drop `hint`, add `active`)
- Modify: `plasmoid/contents/ui/FullRepresentation.qml` (`inputPorts()` :54-62, `outputPorts()` :64-75, ports RowLayout :218-270, remove the Ports `SectionTitle`)

**Interfaces:**
- Consumes: normalized watts (`solarW`, `acInW`, `carW`, `typec1W`, `typec2W`, `acOutW`, `usb1W`, `usb2W`, `xt150W1`, `xt150W2`, `wirelessW`), `F.fmtW`, `Glyph` glyphs `solar`, `plug`, `car`, `usbc`, `outlet`, `usba`, `xt150`, `wireless`
- Produces: `PortRow { required property string glyph; required property string label; required property string value; required property bool active }` — `hint` is gone, and nothing passes it.

- [ ] **Step 1: Capture the current state** as in Task 2 Step 1 (`/tmp/opencode/panel-3-before.png`), and note the deltas: every value is bold white, the AC-out voltage hint line is present, the Ports section has a title the picture does not have.

- [ ] **Step 2: Replace `PortRow`'s value handling** — keep the boxed glyph, `box: true` (glyph colour `disabledTextColor`), the label, and the right-aligned value; delete the `hint` property and its `Label`. Value colour/weight follows `active`: `color: active ? Kirigami.Theme.textColor : Kirigami.Theme.disabledTextColor`, `font.weight: active ? Font.DemiBold : Font.Normal`.

- [ ] **Step 3: Update `FullRepresentation`'s port model and section** — `inputPorts()` and `outputPorts()` return `{ glyph, label, value, active }`, where `active` is the summed watts `> 0` (drop `acHint` and the `acVol` computation); delete the `SectionTitle { glyph: "plug"; title: qsTr("Ports") }` itself, keeping the `Divider` that separates the hero from the ports; keep the 1 px hairline column between input and output columns; delegate heights drop the `hint` height term.

- [ ] **Step 4: Verify visually** — reinstall and screenshot as in Task 2 Step 4 (`/tmp/opencode/panel-3.png`). Expected: `AC in` and `AC out` bold white; `Solar`, `Car`, `USB-C`, `USB-A`, `XT150`, `Wireless` dimmed; no voltage hint under AC out; no Ports heading; the columns separated by the hairline.

- [ ] **Step 5: Checkpoint** — `ctest --test-dir build --output-on-failure` green (format.js's `—` path for absent keys is unchanged, and `model_test`'s absent-key assertions stay green).

---

### Task 4: Health as three big numbers, lifetime row, section order

**Files:**
- Modify: `plasmoid/contents/ui/MetricRow.qml` (add `big`)
- Modify: `plasmoid/contents/ui/FullRepresentation.qml` (`healthTop()` :77-84, `healthBottom()` :86-94, health section :289-301, lifetime row :309-330, remove the Power flow `SectionTitle`)

**Interfaces:**
- Consumes: `soh`, `cycles`, `maxVolDiffV`, `chgWh`; `F.fmtSoc`, `F.fmtDiff`, `F.fmtWh`; `Glyph { glyph; box }`
- Produces: `MetricRow { required property var items; required property bool big }` — `big` renders `{label, value}` cells with `value` at `Kirigami.Theme.smallFont.pixelSize * 1.6` in `Font.DemiBold` and `label` at `smallFont` in `disabledTextColor`, hairline separators as today; `big: false` keeps today's compact rendering.

- [ ] **Step 1: Capture the current state** (`/tmp/opencode/panel-4-before.png`); note the deltas: health is two rows of small metrics, the lifetime icon is unboxed, the Power flow section carries a heading the picture does not have.

- [ ] **Step 2: Add the `big` variant to `MetricRow`** and delete the second health `MetricRow` (the temperature row) from `FullRepresentation`'s default sequence — it returns in Task 5 behind `showTemps`. `healthTop()` stays `{SOH, Cycles, Cell delta}`; the health section becomes `SectionTitle { glyph: "shield"; title: qsTr("Battery health") }` + `MetricRow { items: healthTop(); big: true }`.

- [ ] **Step 3: Fix the lifetime row and delete the Power flow `SectionTitle`** — the row becomes `Glyph { glyph: "battery"; box: true; width/height: Kirigami.Units.iconSizes.small }` + `Label { qsTr("Total charged (lifetime)") }` + `Label { F.fmtWh(chgWh) }` in `Font.DemiBold`, right-aligned; the panel ends there by default. Delete the `SectionTitle { glyph: "bolt"; title: qsTr("Power flow") }` so the flow RowLayout follows the hero divider directly.

- [ ] **Step 4: Verify visually** — screenshot `/tmp/opencode/panel-4.png`. Expected: one health row with `99%` / `75` / `64 mV` as large numbers separated by hairlines; boxed lifetime glyph and `164.3 kWh`; `Total discharged`, `Charge limit`, `Discharge floor` and `AC / X-Boost` rows absent by default; no Power flow heading. Then run `ctest --test-dir build --output-on-failure` and confirm `model_test`'s `-1`-for-absent-keys assertions pass (a device reporting nothing renders `—`).

- [ ] **Step 5: Checkpoint** — build + install + ctest green.

---

### Task 5: Extras behind Configuration, defaults off, thresholds re-measured

**Files:**
- Modify: `plasmoid/contents/config/main.xml` (`Panels` group)
- Modify: `plasmoid/contents/ui/config/ConfigPanels.qml`
- Modify: `plasmoid/contents/ui/main.qml` (fullRepresentation block :87-100)
- Modify: `plasmoid/contents/ui/FullRepresentation.qml` (defaults :24-29, visibility props :43-48, tail sections :294-363)

**Interfaces:**
- Consumes: `Plasmoid.configuration` keys `showFlow`, `showChart`, `showHealth`, `showPorts`, `showEnergy`, `showTemps`, `showLimits`, `showAcBoost`, `showPacks`
- Produces: `FullRepresentation` properties `showTemps`, `showLimits`, `showAcBoost` (default `false`) alongside the existing six (`showPacks` default becomes `false`); `main.qml` wires them. kcfg entries `showTemps`, `showLimits`, `showAcBoost` (Bool, default `false`), `showPacks` default `false`.

- [ ] **Step 1: Write the config entries** in `main.xml`'s `Panels` group: `showTemps`, `showLimits`, `showAcBoost` as `type="Bool"` with `<default>false</default>`, and change `showPacks`' default to `false`.

- [ ] **Step 2: Add the checkboxes** to `ConfigPanels.qml`: `property alias cfg_showTemps/cfg_showLimits/cfg_showAcBoost` and three `CheckBox` entries below the existing six — `i18n("Temperatures (cells, BMS, MOS, MPPT)")`, `i18n("Discharge total, charge limit, discharge floor")`, `i18n("AC / X-Boost state")` — plus one `Label` saying they are off by default. No key, serial, or secret fields in this file.

- [ ] **Step 3: Wire the properties** — `main.qml` passes `showTemps`, `showLimits`, `showAcBoost` from `Plasmoid.configuration`; `FullRepresentation`'s preview defaults become `showPacks/showTemps/showLimits/showAcBoost: false` with the five picture sections `true`; new visibility props, all requiring `configured` and `inPopup || height >= 600`: `tempsVisible`, `limitsVisible`, `acBoostVisible`, `packsVisible` (the last also requires `packCount > 1`). Re-measure the picture's thresholds: `flowVisible ≥ 170`, `portsVisible ≥ 320`, `chartVisible ≥ 450`, `healthVisible ≥ 530`, `energyVisible ≥ 600`. Tail order after the lifetime row, each preceded by a `Divider`: temps row (`MetricRow { items: healthBottom(); big: false }`), limits row (`MetricRow { items: energyMetrics(); big: false }`), the AC/X-Boost row as it is today, then the packs `GridLayout`.

- [ ] **Step 4: Verify defaults and toggles**

Run: `kpackagetool6 -t Plasma/Applet -i plasmoid && plasmoidviewer -a io.github.olexanderboychuk.ecoflowdashboard -f application -s 360x980 mock & sleep 4; spectacle -b -n -o /tmp/opencode/panel-5.png`
Expected: `/tmp/opencode/panel-5.png` matches the picture end to end — nothing below `Total charged (lifetime)`. Then open Configuration → Panels: the three new checkboxes exist and are unticked; tick all three, close, screenshot `/tmp/opencode/panel-5-extra.png` → the four extra rows appear in order below the lifetime row. Finally `plasmoidviewer -f application -s 360x200 mock` → `/tmp/opencode/panel-5-small.png`: header + ring only, nothing clipped.

- [ ] **Step 5: Checkpoint** — `cmake --build build && ctest --test-dir build --output-on-failure` green; `kpackagetool6 -t Plasma/Applet -i plasmoid` reports the package installed; `plasmashell --replace` if the panel widget is on the desktop.
