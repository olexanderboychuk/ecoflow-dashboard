# Battery Notifications Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Fire a desktop notification when the power station starts charging, starts discharging, reaches its charge limit, or drops to a low battery level.

**Architecture:** A pure, stateless-per-call JS module (`notify.js`) turns each telemetry sample into zero or more events; a QML component (`Notifications.qml`) owns the state, renders nothing, and sends the events through KNotification. Configuration adds a third settings page. The C++ engine is untouched.

**Tech Stack:** Qt 6 QML, Plasma 6 `org.kde.notification` (KNotification), Kirigami/Plasma config KCM, Node 22 `node:test` for the pure decision table.

**Spec:** `docs/superpowers/specs/2026-12-02-notifications-design.md`

## Global Constraints

- Every new file starts with the 5-line SPDX header used by the repo:
  `/* SPDX-FileCopyrightText: 2026 Oleksandr Boichuk */`, blank line, `SPDX-License-Identifier: MIT`, then a blank line.
- QML files are `PascalCase.qml` in `plasmoid/contents/ui/`; JS helpers are lowercase (`format.js`, `notify.js`).
- i18n: `i18n()` in `main.qml` and `config/*`; `qsTr()` in other UI QML.
- Spacing uses `Kirigami.Units.*`; colours use `Kirigami.Theme` roles. No literal pixels except chart geometry.
- No engine, signing, `ecomodel` or test-source changes. The four ctest binaries must keep passing untouched.
- Config keys live in `plasmoid/contents/config/main.xml`; each needs a `cfg_<key>` binding in its config QML.
- Notifications must never fire: in mock preview, while `online` is false, while `error` is non-empty, on the first valid sample, or while unconfigured.
- Low-energy default 20 %; "fully charged" means `maxChgSoc` when reported, else 100 %.
- The repo has uncommitted user changes. Commit only the files a task names, never `git add -A`.

## Review Focus

- **Device sits at the charge limit and reports `idle`, not `charging`** — the user expects exactly one "fully charged" notification and no "charging started" afterwards. Pinned by the `full`/`idle` cases in Task 1.
- **SOC wobbles around the low threshold (19 → 21 → 19)** — the user expects one low warning per discharge cycle, not one per poll. Pinned by the rearm case in Task 1.
- **A poll returns `online: false` or an error, then recovers** — the user expects no notification from the gap and no duplicate "started" event after it. Pinned by the offline/error cases in Task 1.
- **`maxChgSoc` is unreported (-1) or 0** — the user expects 100 % to be the full threshold, not a threshold of 0 that fires instantly. Pinned by the `fullSoc` fallback cases in Task 1.
- **`lowSoc` is raised above the current SOC in Configuration** — the user expects the setting to take effect on the next sample without a stray notification for the level they just set. Pinned by the rearm-from-config case in Task 1 and the `onLowSocChanged` wiring in Task 2.

---

### Task 1: Pure event decision module

**Files:**
- Create: `plasmoid/contents/ui/notify.js`
- Test: `tests/notify_test.js`

**Interfaces:**
- Consumes: the normalized map `d` (`soc`, `state`, `online`, `error`, `maxChgSoc`).
- Produces:
  - `initial() -> { primed: bool, state: string, soc: number, fullArmed: bool, lowArmed: bool }`
  - `step(prev, d, lowSoc) -> { next: <state object>, events: string[] }` where an event is
    `"charging" | "discharging" | "full" | "low"`.
  - `fullSoc(d) -> number` — `maxChgSoc` when `> 0`, else `100`.

- [ ] **Step 1: Write the failing test**

`tests/notify_test.js` — loads `notify.js` in a `vm` context (the QML file is a plain script, so its
top-level functions become context globals; no `module.exports` plumbing in the QML file):

```js
/* SPDX-FileCopyrightText: 2026 Oleksandr Boichuk */
/* SPDX-License-Identifier: MIT */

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
```

- [ ] **Step 2: Run the test to verify it fails**

Run: `node --test tests/notify_test.js`
Expected: FAIL — `ENOENT` for `plasmoid/contents/ui/notify.js`.

- [ ] **Step 3: Implement `notify.js`**

`plasmoid/contents/ui/notify.js`, pure functions only, no state:

- `initial()` returns `{ primed: false, state: "", soc: -1, fullArmed: true, lowArmed: true }`.
- `fullSoc(d)` returns `d["maxChgSoc"] > 0 ? d["maxChgSoc"] : 100`.
- `usable(d)` is true when `d` is set, `d["online"]` is truthy, `d["error"]` is empty or absent,
  and `d["soc"]` is a number `>= 0`.
- `step(prev, d, lowSoc)`:
  - Not `usable(d)` → `{ next: prev, events: [] }`.
  - Not `prev.primed` → arm `fullArmed = soc < fullSoc(d)` and `lowArmed = soc > lowSoc`
    (so a pack that starts full, or already low, does not notify at startup), return no events.
  - Otherwise collect, in this order:
    - `"charging"` when `state === "charging"`, `prev.state !== "charging"`, `soc < fullSoc(d)`;
    - `"discharging"` when `state === "discharging"`, `prev.state !== "discharging"`;
    - `"full"` when `prev.fullArmed && soc >= fullSoc(d)`;
    - `"low"` when `prev.lowArmed && soc <= lowSoc && state !== "charging"`.
  - Rearm for the next sample: `fullArmed = soc < fullSoc(d)`;
    `lowArmed = soc <= lowSoc ? false : (soc >= lowSoc + 2 ? true : prev.lowArmed)`.
  - Return `{ next: { primed: true, state, soc, fullArmed, lowArmed }, events }`.

- [ ] **Step 4: Run the test to verify it passes**

Run: `node --test tests/notify_test.js`
Expected: PASS, 11 tests, 0 failures.

- [ ] **Step 5: Commit**

```bash
git add plasmoid/contents/ui/notify.js tests/notify_test.js
git commit -m "feat: add battery notification decision module"
```

---

### Task 2: Notification component

**Files:**
- Create: `plasmoid/contents/ui/Notifications.qml`

**Interfaces:**
- Consumes: `notify.js` (`initial`, `step`) from Task 1; the normalized map via `values`.
- Produces: `Notifications { values, active, notifyCharging, notifyDischarging, notifyFull, notifyLow, lowSoc; signal activated() }`
  — an invisible `Item`, instantiated by Task 4.

- [ ] **Step 1: Confirm the KNotification API before writing it**

Run:
```bash
/usr/lib64/qt6/bin/qml -platform offscreen /dev/stdin <<'EOF'
import QtQuick
import org.kde.notification
Item {
    NotificationAction { id: open; label: "Open" }
    Notification { id: n; componentName: "plasma_workspace"; eventId: "notification"; defaultAction: open }
    Component.onCompleted: { n.title = "t"; n.text = "x"; console.log("ok", n.urgency); Qt.quit() }
}
EOF
```
Expected: prints `ok 0`-ish and exits 0. If `defaultAction` or `urgency` fail to resolve, drop that
line from the component in Step 2 (keep the notification itself) and note it in the commit message.

- [ ] **Step 2: Write the component**

`plasmoid/contents/ui/Notifications.qml`: an `Item` with

- `required property var values`, `property bool active: false`,
  `property bool notifyCharging: true`, `property bool notifyDischarging: true`,
  `property bool notifyFull: true`, `property bool notifyLow: true`,
  `property int lowSoc: 20`, `signal activated()`.
- `property var state: N.initial()` and a `Connections { target: ... }`-free design:
  react in `onValuesChanged` — read `root.values`, call `N.step(root.state, root.values, root.lowSoc)`,
  store `root.state = r.next`, and for each event name in `r.events` call `root.send(name)`.
  Skip everything when `!root.active`.
- `onLowSocChanged: root.state = N.initial()` so a threshold change re-arms cleanly (Review Focus 5).
- `function send(name)`: pick `{ title, text, icon, urgency }` per event, guard on the matching
  `notify*` switch, assign to a dedicated `Notification` object for that event, then `sendEvent()`.
  One `Notification` instance per event (`id: notifCharging` etc.), each with
  `componentName: "plasma_workspace"`, `eventId: "notification"`, `autoDelete: true`,
  `defaultAction: openAction`, so repeated events replace instead of stacking.
- `NotificationAction { id: openAction; label: i18n("Open"); onActivated: root.activated() }`.
- Copy (device name falls back to `i18n("EcoFlow Dashboard")`, SOC always shown, time only when `>= 0`):

| event | icon | urgency | text |
| --- | --- | --- | --- |
| charging | `battery-good-charging` | Normal | `i18n("Charging started · %1%", soc)` + ` · ` + `i18n("%1 to full", F.fmtMin(timeToFullMin))` when reported |
| discharging | `battery-good` | Normal | `i18n("Discharging started · %1%", soc)` + ` · ` + `i18n("%1 remaining", F.fmtMin(timeToEmptyMin))` when reported |
| full | `battery-full-charged` | Normal | `i18n("Fully charged · %1%", soc)` |
| low | `battery-caution` | `Notification.HighUrgency` | `i18n("Battery low · %1%", soc)` + ` · ` + `i18n("%1 remaining", F.fmtMin(timeToEmptyMin))` when reported |

- [ ] **Step 3: Lint the file**

Run: `/usr/lib64/qt6/bin/qmllint plasmoid/contents/ui/Notifications.qml`
Expected: no errors (warnings about unqualified access are acceptable; record them in the commit).

- [ ] **Step 4: Commit**

```bash
git add plasmoid/contents/ui/Notifications.qml
git commit -m "feat: add notification component"
```

---

### Task 3: Configuration page

**Files:**
- Modify: `plasmoid/contents/config/main.xml` (append a `Notifications` group)
- Modify: `plasmoid/contents/config/config.qml` (third `ConfigCategory`)
- Create: `plasmoid/contents/ui/config/ConfigNotifications.qml`

**Interfaces:**
- Produces: the config keys `notifyCharging`, `notifyDischarging`, `notifyFull`, `notifyLow` (Bool, true)
  and `lowSoc` (Int, 20) in group `Notifications`, consumed by Task 4.

- [ ] **Step 1: Add the config entries**

`plasmoid/contents/config/main.xml`, after the `Panels` group:

```xml
  <group name="Notifications">
    <entry name="notifyCharging" type="Bool">
      <default>true</default>
    </entry>
    <entry name="notifyDischarging" type="Bool">
      <default>true</default>
    </entry>
    <entry name="notifyFull" type="Bool">
      <default>true</default>
    </entry>
    <entry name="notifyLow" type="Bool">
      <default>true</default>
    </entry>
    <entry name="lowSoc" type="Int">
      <default>20</default>
    </entry>
  </group>
```

- [ ] **Step 2: Register the category**

`plasmoid/contents/config/config.qml`, a third entry:

```qml
    ConfigCategory {
        name: i18n("Notifications")
        icon: "preferences-desktop-notification"
        source: "config/ConfigNotifications.qml"
    }
```

- [ ] **Step 3: Write the page**

`plasmoid/contents/ui/config/ConfigNotifications.qml`, a `KCM.SimpleKCM` mirroring
`ConfigPanels.qml`: `property alias cfg_notifyCharging: ...` for the four checkboxes,
`property int cfg_lowSoc: Plasmoid.configuration.lowSoc` with a `SpinBox`
(`from: 5`, `to: 50`, `stepSize: 5`, `onValueChanged: cfg_lowSoc = value`) whose
`enabled` follows the low checkbox. Labels: "Charging started", "Discharging started",
"Fully charged", "Battery low", and `i18n("Low battery warning at (%1%):")` for the spin box,
under a `Kirigami.FormData.label: i18n("Notify when:")`. One closing `Label` in
`Kirigami.Theme.disabledTextColor`: `i18n("Notifications follow your Plasma notification settings.")`.

- [ ] **Step 4: Check the page loads**

Run: `/usr/lib64/qt6/bin/qmllint plasmoid/contents/ui/config/ConfigNotifications.qml`
Expected: no errors.

- [ ] **Step 5: Commit**

```bash
git add plasmoid/contents/config/main.xml plasmoid/contents/config/config.qml plasmoid/contents/ui/config/ConfigNotifications.qml
git commit -m "feat: add notification settings page"
```

---

### Task 4: Wire into the applet and verify end to end

**Files:**
- Modify: `plasmoid/contents/ui/main.qml` (instantiate the component)
- Modify: `AGENTS.md` (record the new config group, the new files, and the `node --test` check)

**Interfaces:**
- Consumes: `Notifications` from Task 2 and the config keys from Task 3.

- [ ] **Step 1: Instantiate the component in `main.qml`**

After the `Plasma5Support.DataSource` block:

```qml
    // Desktop notifications for state changes. Silent in mock preview, while
    // unconfigured, and until the engine has reported a real sample.
    Notifications {
        values: root.d
        active: root.configured && !root.mockMode
        notifyCharging: Plasmoid.configuration.notifyCharging
        notifyDischarging: Plasmoid.configuration.notifyDischarging
        notifyFull: Plasmoid.configuration.notifyFull
        notifyLow: Plasmoid.configuration.notifyLow
        lowSoc: Plasmoid.configuration.lowSoc
        onActivated: Plasmoid.activated()
    }
```

- [ ] **Step 2: Lint and build**

Run: `/usr/lib64/qt6/bin/qmllint plasmoid/contents/ui/main.qml plasmoid/contents/ui/Notifications.qml`
and `cmake --build build && ctest --test-dir build --output-on-failure`
Expected: no QML errors; 4/4 tests pass.

- [ ] **Step 3: Run the decision tests and the widget**

Run: `node --test tests/notify_test.js` — expect 11 passing.
Run: `plasmoidviewer -a io.github.olexanderboychuk.ecoflowdashboard mock` — the widget renders and
**no notification appears** while the mock runs.

- [ ] **Step 4: Update `AGENTS.md`**

Add to the directory table: `plasmoid/contents/ui/notify.js` (event decisions) and
`Notifications.qml` (KNotification sender); to the config section: the `Notifications` group
(`notifyCharging`, `notifyDischarging`, `notifyFull`, `notifyLow`, `lowSoc` default 20, 5–50 clamp);
to Testing: `node --test tests/notify_test.js` as the fifth, offline check.

- [ ] **Step 5: Commit**

```bash
git add plasmoid/contents/ui/main.qml AGENTS.md
git commit -m "feat: send notifications on charge state changes"
```

---

## Manual verification (needs a Plasma session and a device)

1. Start the applet with real keys: no notification on start, even when the pack is full or empty.
2. Plug in AC: one "Charging started" notification; let it reach the configured limit: one
   "Fully charged".
3. Unplug and draw power: one "Discharging started"; run it down past the threshold: one
   "Battery low", and none again until it has charged 2 points above the threshold.
4. Turn each event off in Configuration → Notifications: that event stops, the others still fire.
5. Set the threshold to 50 % while the pack sits at 40 % and discharging: no immediate repeat.
