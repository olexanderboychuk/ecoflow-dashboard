# In-Widget Device Switcher Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Let the user switch the monitored EcoFlow device from the widget header, with a premium chip-and-sheet UI, instead of from Configuration.

**Architecture:** `main.qml` owns a second, lazily connected `list|…` data source and writes `Plasmoid.configuration.serial` on selection; a new `DeviceSwitcher.qml` renders the header chip and an in-window overlay sheet; a pure `devices.js` builds sorted, masked rows; `FullRepresentation.qml` hosts the chip and resets the history chart when the serial changes. Configuration keeps only credentials, host, and polling.

**Tech Stack:** Qt 6 QML, Plasma 6 (`Plasma5Support.DataSource`, `org.kde.kirigami`), Qt Quick Controls `Popup`, Node 22 `node:test` for the pure row model.

**Spec:** `docs/superpowers/specs/2026-12-04-widget-device-switcher-design.md`

## Global Constraints

- Every new file starts with the 5-line SPDX header used by the repo:
  `/* SPDX-FileCopyrightText: 2026 Oleksandr Boichuk */`, blank line, `SPDX-License-Identifier: MIT`, then a blank line.
- QML files are `PascalCase.qml` in `plasmoid/contents/ui/`; JS helpers are lowercase (`devices.js`).
- i18n: `i18n()` in `main.qml` and `config/*`; `qsTr()` in other UI QML.
- Spacing uses `Kirigami.Units.*`; colours use `Kirigami.Theme` roles with `Qt.hsla(…, alpha)` variants. No literal pixels except dots, ring geometry, and chart geometry.
- No engine, signing, `ecomodel`, `ecofamily`, CMake, or ctest changes. The five ctest binaries must keep passing untouched.
- Visual components keep the data-input convention: `values` / `devices` in, signals out. No `Plasmoid` or `Plasma5Support` import in `FullRepresentation.qml`, `DeviceSwitcher.qml`, or `HistoryChart.qml`.
- `serial` stays in `config/main.xml`; `ConfigPage.qml` keeps `cfg_serial`. Only the picker moves out of Settings.
- The list is read-only: show `sn`, `name`, `product`, `online`. Never invent SOC or a per-device quota request.
- The working tree has uncommitted user changes (the ConfigPage refactor and `config_ui_test.js`). Commit only the files a task names; never `git add -A`.
- `qmllint` is not on `PATH`; use `/usr/lib64/qt6/bin/qmllint`.
- The current device must never disappear from the sheet, even when discovery fails or the account list omits it.
- Selecting a device writes the serial; a selection must never write an empty serial or fire in mock preview.

## Review Focus

- **The current device is absent from the account list** (different account, discovery error, list still loading) — the user expects it still listed, marked current, with its known name. Pinned by the synthetic-current-row test in Task 1.
- **The current device appears twice** (list contains it and the synthetic row is also added) — the user expects one row. Pinned by the no-duplicate test in Task 1.
- **The serial is empty, short, or the list entry has no `sn`** — the user expects no row for an empty serial, and never more than the last four characters shown. Pinned by the masking and empty-serial tests in Task 1.
- **Keys are saved but no serial is chosen, or the widget is in mock preview** — the user expects the chip to say "Select device" (not write an empty serial) and mock mode to stay offline. Pinned by the gating verification in Tasks 3 and 4.
- **Switching devices leaves the previous device's watts in the chart** — the user expects a fresh plot for the new device. Pinned by the `sn` reset verification in Task 4.
- **A late reply from the previous device lands after the switch** — the user expects the new device's data, not a mix. Pinned by the reconnect verification in Task 3.

---

### Task 1: Pure device row model

**Files:**
- Create: `plasmoid/contents/ui/devices.js`
- Test: `tests/device_list_test.js`

**Interfaces:**
- Consumes: the engine's list entries `{ sn, name, product, online }` from `EcoModel::normalizeDevice`.
- Produces:
  - `maskSn(sn) -> string` — `""` for an empty serial, otherwise `"…" + last four characters`.
  - `rows(devices, currentSerial, currentName, currentOnline) -> Array<{ sn: string, name: string, detail: string, serial: string, online: boolean, current: boolean }>` — sorted current first, then online before offline, then name case-insensitively, then serial.

- [ ] **Step 1: Write the failing test**

`tests/device_list_test.js` — load `devices.js` in a `vm` context, like `tests/notify_test.js`:

```js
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
    assert.deepStrictEqual(rows.map(r => r.sn), ["a", "m", "z"]);
    assert.strictEqual(rows[0].current, true);
});

test("rows keep a current device that the account list does not contain", () => {
    const rows = D.rows(
        [{ sn: "other", name: "Other", product: "", online: true }],
        "mine", "My station", true);
    assert.deepStrictEqual(rows.map(r => r.sn), ["mine", "other"]);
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
    assert.deepStrictEqual(D.rows(undefined, "", "", false), []);
    assert.deepStrictEqual(D.rows([{ sn: "", name: "Ghost" }], "", "", false), []);
});
```

- [ ] **Step 2: Run the test to verify it fails**

Run: `node --test tests/device_list_test.js`
Expected: FAIL — `devices.js` does not exist, or `D.maskSn is not a function`.

- [ ] **Step 3: Implement `devices.js`**

Prepend the 5-line SPDX header used by `notify.js`, then:

```js
function maskSn(sn) {
    const s = String(sn ?? "");
    return s ? "…" + s.slice(-4) : "";
}

function rows(devices, currentSerial, currentName, currentOnline) {
    const current = String(currentSerial ?? "");
    const list = Array.isArray(devices) ? devices : [];
    const seen = new Set();
    const out = [];

    for (const entry of list) {
        if (!entry) continue;
        const sn = String(entry.sn ?? "");
        if (!sn || seen.has(sn)) continue;
        seen.add(sn);
        const product = String(entry.product ?? "");
        const name = String(entry.name ?? "") || product || "EcoFlow device";
        out.push({
            sn: sn,
            name: name,
            detail: product && product !== name ? product : "",
            serial: maskSn(sn),
            online: Boolean(entry.online),
            current: sn === current
        });
    }

    if (current && !seen.has(current)) {
        out.push({
            sn: current,
            name: String(currentName ?? "") || "EcoFlow device",
            detail: "",
            serial: maskSn(current),
            online: Boolean(currentOnline),
            current: true
        });
    }

    out.sort((a, b) => (b.current - a.current)
        || (b.online - a.online)
        || a.name.toLowerCase().localeCompare(b.name.toLowerCase())
        || a.sn.localeCompare(b.sn));
    return out;
}
```

- [ ] **Step 4: Run the test to verify it passes**

Run: `node --test tests/device_list_test.js`
Expected: PASS — 6 tests.

- [ ] **Step 5: Commit**

```bash
git add plasmoid/contents/ui/devices.js tests/device_list_test.js
git commit -m "feat: add pure device-list row model"
```

---

### Task 2: `DeviceSwitcher.qml` chip and sheet

**Files:**
- Create: `plasmoid/contents/ui/DeviceSwitcher.qml`

**Interfaces:**
- Consumes: `Devices.rows(...)`, `Devices.maskSn(...)` from Task 1.
- Produces (used by Task 4):
  - Properties: `devices` (var, default `[]`), `currentSerial` (string), `currentName` (string), `currentOnline` (bool), `loading` (bool), `error` (string), `enabled` (bool), `keysConfigured` (bool).
  - Signals: `opened()`, `selected(string sn)`, `refreshRequested()`.
  - Method: `open()` — opens the sheet.

- [ ] **Step 1: Write the component**

Start with the 5-line SPDX header, then this structure and these pinned values:

```qml
import QtQuick
import QtQuick.Layouts
import QtQuick.Controls
import "devices.js" as Devices

import org.kde.kirigami as Kirigami
import org.kde.kirigami.primitives as KirigamiPrimitives

Item {
    id: switcher

    property var devices: []
    property string currentSerial: ""
    property string currentName: ""
    property bool currentOnline: false
    property bool loading: false
    property string error: ""
    property bool enabled: true
    property bool keysConfigured: false

    signal opened()
    signal selected(string sn)
    signal refreshRequested()

    readonly property var rows: Devices.rows(devices, currentSerial, currentName, currentOnline)
    readonly property string chipLabel: currentName
        || (currentSerial ? qsTr("Device %1").arg(Devices.maskSn(currentSerial))
            : keysConfigured ? qsTr("Select device") : qsTr("EcoFlow Dashboard"))

    implicitHeight: Kirigami.Units.gridUnit * 1.7
    implicitWidth: Kirigami.Units.gridUnit * 12

    // Ask for the list before the sheet paints, so it never flashes the
    // "no devices" state while the first request is in flight.
    function open() {
        switcher.opened();
        sheet.open();
    }

    // Chip: rounded, theme-tinted, hairline border, hover tint, 120 ms press.
    // Contains: online dot (7 px), elided DemiBold label, chevron when enabled.
    // TapHandler onTapped: switcher.open(); Accessible.name: chipLabel;
    // Accessible.role: Accessible.Button; focus + Enter/Space open the sheet.

    Popup {
        id: sheet
        parent: switcher
        modal: true
        dim: true
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
        padding: 0
        width: switcher.parent ? switcher.parent.width : Kirigami.Units.gridUnit * 18
        x: 0
        y: switcher.height + Kirigami.Units.smallSpacing
        transformOrigin: Item.Top

        // 160 ms opacity 0→1 and scale 0.97→1 enter/exit, OutCubic.

        background: KirigamiPrimitives.ShadowedRectangle {
            radius: Kirigami.Units.gridUnit
            color: Kirigami.Theme.backgroundColor
            border.width: 1
            border.color: Qt.hsla(Kirigami.Theme.textColor.hslHue,
                Kirigami.Theme.textColor.hslSaturation,
                Kirigami.Theme.textColor.hslLightness, 0.12)
            shadow.size: Kirigami.Units.gridUnit * 1.5
            shadow.yOffset: 4
            shadow.color: Qt.rgba(0, 0, 0, 0.35)
        }

        contentItem: ColumnLayout {
            spacing: Kirigami.Units.smallSpacing
            // Margins: Kirigami.Units.largeSpacing.

            // Header RowLayout: "Switch device" (DemiBold, fillWidth) +
            // close button (window-close-symbolic) that calls sheet.close().

            // Loading row (visible: switcher.loading): BusyIndicator (running,
            // implicitWidth small icon size) + "Looking for devices…".
            // Error row (visible: !loading && error.length > 0): warning icon
            // (dialog-warning-symbolic), wrapped error text, "Retry" button
            // emitting switcher.refreshRequested().
            // Empty label (visible: !loading && !error && rows.length === 0):
            //   keysConfigured ? "No devices found in this account."
            //                  : "Add your developer keys in Settings first."

            ListView {
                id: list
                visible: !switcher.loading && switcher.error.length === 0
                    && switcher.rows.length > 0
                Layout.fillWidth: true
                Layout.preferredHeight: Math.min(switcher.rows.length, 6)
                    * Kirigami.Units.gridUnit * 2.5
                clip: true
                model: switcher.rows
                keyNavigationWraps: true
                ScrollBar.vertical: ScrollBar { }

                delegate: ItemDelegate {
                    id: row
                    width: ListView.view.width
                    height: Kirigami.Units.gridUnit * 2.5
                    onClicked: {
                        switcher.selected(modelData.sn);
                        sheet.close();
                    }
                    // background: Rectangle, radius smallSpacing,
                    //   current ? highlight at 0.14 : hovered/pressed tint.
                    // contentItem: RowLayout with
                    //   online dot (7 px, positive/negative),
                    //   ColumnLayout(name DemiBold; detail line small + disabled),
                    //   checkmark-symbolic visible when modelData.current.
                    // detail line = [modelData.detail, modelData.serial,
                    //   modelData.online ? "" : qsTr("Offline")]
                    //   .filter(Boolean).join(" · ")
                    // Accessible.name: modelData.name + " " + modelData.serial.
                }
            }

            // Footer RowLayout aligned right: Button { icon.name:
            // "view-refresh-symbolic"; text: qsTr("Refresh");
            // enabled: !switcher.loading;
            // onClicked: switcher.refreshRequested() }
        }
    }
}
```

- [ ] **Step 2: Lint the component**

Run: `/usr/lib64/qt6/bin/qmllint plasmoid/contents/ui/DeviceSwitcher.qml`
Expected: no `Error:` or syntax output. Pre-existing unqualified-access warnings are acceptable.

- [ ] **Step 3: Smoke-test the chip and sheet offscreen**

Create a throwaway harness (do not commit):

```bash
mkdir -p /tmp/opencode/device-switcher-check
cat > /tmp/opencode/device-switcher-check/main.qml <<'EOF'
import QtQuick
import QtQuick.Window
import "file:///home/oleksandrboichuk/Dev/ecoflow-dashboard/plasmoid/contents/ui" as UI

Window {
    width: 360
    height: 640
    visible: true
    color: "#202124"

    UI.DeviceSwitcher {
        id: switcher
        width: parent.width
        devices: [
            { sn: "R1234567890", name: "DELTA 2 Max", product: "DELTA 2 Max", online: true },
            { sn: "R0987654321", name: "Desk", product: "RIVER 2 Pro", online: false }
        ]
        currentSerial: "R1234567890"
        currentName: "DELTA 2 Max"
        currentOnline: true
        keysConfigured: true
        enabled: true
        Component.onCompleted: open()
    }

    Timer { interval: 1500; running: true; onTriggered: Qt.quit() }
}
EOF
QT_QPA_PLATFORM=offscreen /usr/lib64/qt6/bin/qml /tmp/opencode/device-switcher-check/main.qml
```

Expected: exit 0, no `is not a type`, `Cannot assign`, `Unable to assign`, or `TypeError` output.

- [ ] **Step 4: Commit**

```bash
git add plasmoid/contents/ui/DeviceSwitcher.qml
git commit -m "feat: add device switcher chip and sheet"
```

---

### Task 3: `main.qml` list source and selection

**Files:**
- Modify: `plasmoid/contents/ui/main.qml`

**Interfaces:**
- Consumes: `DeviceSwitcher` signals from Task 2; the engine's `list|…` source.
- Produces (used by Task 4):
  - `readonly property bool keysConfigured`
  - `readonly property string listSource`
  - `property bool deviceListWanted`
  - `readonly property var deviceList`
  - `readonly property var devices`
  - `readonly property bool devicesLoading`
  - `readonly property string devicesError`
  - `readonly property string currentDeviceName`
  - `function selectDevice(sn)`
  - `function refreshDevices()`

- [ ] **Step 1: Add the list source and selection helpers**

Add below the existing `configured` property:

```qml
readonly property bool keysConfigured: Plasmoid.configuration.accessKey.length > 0
    && Plasmoid.configuration.secretKey.length > 0

readonly property string listSource: root.keysConfigured && !root.mockMode
    ? "list|" + Plasmoid.configuration.accessKey + "|" + Plasmoid.configuration.secretKey
        + "|" + Plasmoid.configuration.host
    : ""

// Connected the first time the switcher opens, then kept at its own cadence
// so reopening is instant.
property bool deviceListWanted: false

Plasma5Support.DataSource {
    id: deviceFeed
    engine: "ecoflow"
    connectedSources: root.deviceListWanted && root.listSource.length > 0
        ? [root.listSource] : []
    interval: 60000
}

readonly property var deviceList: root.listSource.length > 0
    ? (deviceFeed.data[root.listSource] ?? ({})) : ({})
readonly property var devices: root.deviceList["devices"] ?? []
readonly property bool devicesLoading: {
    if (!root.deviceListWanted || root.listSource.length === 0) {
        return false;
    }
    const e = root.deviceList["error"];
    return !e || e === "connecting";
}
readonly property string devicesError: {
    const e = root.deviceList["error"] ?? "";
    return e === "connecting" ? "" : e;
}

readonly property string currentDeviceName: {
    const reported = root.d["deviceName"] ?? "";
    if (reported.length > 0) {
        return reported;
    }
    const row = root.devices.find(device => device.sn === Plasmoid.configuration.serial);
    return row ? (row.name || row.product || "") : "";
}

function selectDevice(sn) {
    if (!sn || root.mockMode) {
        return;
    }
    Plasmoid.configuration.serial = sn;
}

function refreshDevices() {
    if (root.listSource.length === 0) {
        return;
    }
    deviceFeed.disconnectSource(root.listSource);
    deviceFeed.connectSource(root.listSource);
}
```

- [ ] **Step 2: Wire the full representation**

Add to the `FullRepresentation` instance:

```qml
devices: root.devices
devicesLoading: root.devicesLoading
devicesError: root.devicesError
keysConfigured: root.keysConfigured
currentSerial: Plasmoid.configuration.serial
currentName: root.currentDeviceName
mockMode: root.mockMode
onDeviceSelected: sn => root.selectDevice(sn)
onDeviceListRequested: root.deviceListWanted = true
onRefreshDevicesRequested: root.refreshDevices()
```

- [ ] **Step 3: Lint `main.qml`**

Run: `/usr/lib64/qt6/bin/qmllint plasmoid/contents/ui/main.qml`
Expected: no `Error:` or syntax output.

- [ ] **Step 4: Verify gating and reconnect behavior in the mock preview**

Run the working-tree QML through the sandbox described in `AGENTS.md`:

```bash
rm -rf /tmp/opencode/ecoflow-preview
mkdir -p /tmp/opencode/ecoflow-preview/plasma/plasmoids
cp -r plasmoid /tmp/opencode/ecoflow-preview/plasma/plasmoids/io.github.olexanderboychuk.ecoflowdashboard
QT_QPA_PLATFORM=offscreen \
XDG_DATA_HOME=/tmp/opencode/ecoflow-preview \
QT_PLUGIN_PATH=/home/oleksandrboichuk/Dev/ecoflow-dashboard/build/engine \
timeout 25 plasmoidviewer -a io.github.olexanderboychuk.ecoflowdashboard mock
```

Expected: exits at the timeout with no QML type or binding errors. In mock mode the chip shows the mock device and is not interactive; no `list|…` source is connected (no keys in mock).

- [ ] **Step 5: Commit**

```bash
git add plasmoid/contents/ui/main.qml
git commit -m "feat: own the device list source in the widget"
```

---

### Task 4: Header chip, empty state, and chart reset

**Files:**
- Modify: `plasmoid/contents/ui/FullRepresentation.qml`
- Modify: `plasmoid/contents/ui/HistoryChart.qml`

**Interfaces:**
- Consumes: `DeviceSwitcher` from Task 2; the properties and signals passed by Task 3.
- Produces:
  - New `FullRepresentation` properties: `devices` (var, default `[]`), `devicesLoading` (bool), `devicesError` (string), `keysConfigured` (bool), `currentSerial` (string), `currentName` (string), `mockMode` (bool).
  - New signals: `deviceSelected(string sn)`, `deviceListRequested()`, `refreshDevicesRequested()`.

- [ ] **Step 1: Add the properties and signals**

Add next to the existing `configured` / `inPopup` properties:

```qml
property var devices: []
property bool devicesLoading: false
property string devicesError: ""
property bool keysConfigured: false
property string currentSerial: ""
property string currentName: ""
property bool mockMode: false

signal deviceSelected(string sn)
signal deviceListRequested()
signal refreshDevicesRequested()
```

- [ ] **Step 2: Replace the header name label with the switcher**

In the header `RowLayout`, replace the name `Label` (currently the `text: values["deviceName"] …` label) with:

```qml
DeviceSwitcher {
    id: switcher
    Layout.fillWidth: true
    devices: full.devices
    currentSerial: full.currentSerial
    currentName: full.currentName
    currentOnline: values["online"] ?? false
    loading: full.devicesLoading
    error: full.devicesError
    keysConfigured: full.keysConfigured
    enabled: full.keysConfigured && !full.mockMode
    onOpened: full.deviceListRequested()
    onSelected: sn => full.deviceSelected(sn)
    onRefreshRequested: full.refreshDevicesRequested()
}
```

Keep the online dot inside the chip (remove the standalone 9 px dot from the header), and keep the `lastSeen` label and the settings icon to the right.

- [ ] **Step 3: Adapt the unconfigured empty state**

Replace the empty-state copy and buttons so that:

- `keysConfigured` true and no serial: label `qsTr("Choose a device to start monitoring.")` and a `Button { text: qsTr("Select device"); onClicked: switcher.open() }`.
- `keysConfigured` false: keep `qsTr("Enter your EcoFlow developer keys in Settings.")` and the existing `Configure EcoFlow` button calling `full.configureRequested()`.

- [ ] **Step 4: Reset the history chart on a device change**

In `HistoryChart.qml`, add `property string sampleSn: ""` and make the start of `capture()`:

```qml
function capture() {
    const sn = String(values["sn"] ?? "");
    if (sn !== sampleSn) {
        sampleSn = sn;
        samples = [];
        stamped = 0;
        canvas.requestPaint();
    }
    const lastSeen = values["lastSeen"];
    // …existing guard and sample push unchanged…
}
```

- [ ] **Step 5: Lint and smoke-test the representation**

Run:

```bash
/usr/lib64/qt6/bin/qmllint plasmoid/contents/ui/FullRepresentation.qml
/usr/lib64/qt6/bin/qmllint plasmoid/contents/ui/HistoryChart.qml
```

Expected: no `Error:` or syntax output.

Then instantiate `FullRepresentation` in a throwaway harness with synthetic `values` and two `devices`, `keysConfigured: true`, `configured: true`, and open it offscreen; expect no QML type/binding errors:

```bash
mkdir -p /tmp/opencode/full-rep-check
cat > /tmp/opencode/full-rep-check/main.qml <<'EOF'
import QtQuick
import QtQuick.Window
import "file:///home/oleksandrboichuk/Dev/ecoflow-dashboard/plasmoid/contents/ui" as UI

Window {
    width: 360
    height: 640
    visible: true

    UI.FullRepresentation {
        anchors.fill: parent
        configured: true
        keysConfigured: true
        currentSerial: "R1234567890"
        currentName: "DELTA 2 Max"
        devices: [
            { sn: "R1234567890", name: "DELTA 2 Max", product: "DELTA 2 Max", online: true },
            { sn: "R0987654321", name: "Desk", product: "RIVER 2 Pro", online: false }
        ]
        values: ({
            sn: "R1234567890", deviceName: "DELTA 2 Max", online: true, soc: 64,
            state: "discharging", inW: 0, outW: 120, energyWh: 640, lastSeen: 1,
            error: ""
        })
    }

    Timer { interval: 1500; running: true; onTriggered: Qt.quit() }
}
EOF
QT_QPA_PLATFORM=offscreen /usr/lib64/qt6/bin/qml /tmp/opencode/full-rep-check/main.qml
```

Expected: exit 0, no type or binding errors.

- [ ] **Step 6: Verify the switch behavior manually**

With real keys, open the sheet, switch devices, and confirm: the header chip changes immediately, the telemetry follows the new serial, the chart starts empty for the new device, and the choice survives `plasmashell --replace`. Then block the network and reopen: the current device is still listed and checked, with the error and Retry shown.

- [ ] **Step 7: Commit**

```bash
git add plasmoid/contents/ui/FullRepresentation.qml plasmoid/contents/ui/HistoryChart.qml
git commit -m "feat: switch devices from the widget header"
```

---

### Task 5: Remove the device picker from Settings

**Files:**
- Modify: `plasmoid/contents/ui/config/ConfigGeneral.qml`

**Interfaces:**
- Consumes: nothing new.
- Produces: a credentials-only page; `serial` remains in `main.xml` and `ConfigPage.qml`.

- [ ] **Step 1: Delete the discovery plumbing and picker**

Remove from `ConfigGeneral.qml`:

- the `import org.kde.plasma.plasma5support as Plasma5Support` line,
- `credentialsSource`, `probeSource`, `discoveryDelay`, the `probe` `DataSource`,
- `discovery`, `discoveryError`, `devices`,
- the `deviceBox` ComboBox and the status `Label` under it.

Keep the access key, secret key + Show button, API host ComboBox, and poll SpinBox. Keep the `ConfigPage` root and the `root.cfg_*` write-backs introduced by the uncommitted ConfigPage refactor.

- [ ] **Step 2: Lint the page**

Run: `/usr/lib64/qt6/bin/qmllint plasmoid/contents/ui/config/ConfigGeneral.qml`
Expected: no `Error:` or syntax output.

- [ ] **Step 3: Run the config UI test**

Run: `node --test tests/config_ui_test.js`
Expected: PASS — every setting still has `cfg_*` and `cfg_*Default` in `ConfigPage.qml`, and the page still inherits `ConfigPage`.

- [ ] **Step 4: Commit**

```bash
git add plasmoid/contents/ui/config/ConfigGeneral.qml
git commit -m "refactor: move device selection out of settings"
```

---

### Task 6: Documentation and full verification

**Files:**
- Modify: `README.md`
- Modify: `AGENTS.md`

**Interfaces:**
- Consumes: the behavior shipped by Tasks 1–5.
- Produces: docs that match the code.

- [ ] **Step 1: Update the README Configure section**

Replace the "Serial — pick a device from the dropdown…" bullet with:

- **Device** — the widget header shows the current device; click it to open the
  device sheet, which lists your account's devices with online state, product,
  and masked serial. The choice is remembered. Save the keys here first.

Mention that the sheet is disabled in mock preview.

- [ ] **Step 2: Update `AGENTS.md`**

- Replace the "Discovery in config" bullet with "Discovery in the widget":
  `main.qml` builds `listSource = "list|<key>|<secret>|<host>"`, connects a
  second `Plasma5Support.DataSource` only after the switcher first opens
  (`deviceListWanted`), refreshes it every 60 s, and writes
  `Plasmoid.configuration.serial` from `DeviceSwitcher`.
- Add `DeviceSwitcher.qml` and `devices.js` to the QML directory list.
- Add `node --test tests/device_list_test.js` to the testing commands.
- Note that `HistoryChart` clears its samples when `values["sn"]` changes.
- Keep the uncommitted-changes warning and the `qmllint` path note accurate.

- [ ] **Step 3: Run the complete automated suite**

```bash
node --test tests/device_list_test.js tests/notify_test.js tests/config_ui_test.js
/usr/lib64/qt6/bin/qmllint plasmoid/contents/ui/main.qml \
    plasmoid/contents/ui/FullRepresentation.qml \
    plasmoid/contents/ui/DeviceSwitcher.qml \
    plasmoid/contents/ui/HistoryChart.qml \
    plasmoid/contents/ui/config/ConfigGeneral.qml
cmake --build build
ctest --test-dir build --output-on-failure
```

Expected: all node tests pass; `qmllint` prints no `Error:` lines; the build succeeds; all ctest targets pass (the engine is untouched).

- [ ] **Step 4: Re-run the mock preview**

Use the sandbox command from Task 3, Step 4.
Expected: the mock device renders, the chip is inert, no QML errors, no network.

- [ ] **Step 5: Commit**

```bash
git add README.md AGENTS.md
git commit -m "docs: describe the in-widget device switcher"
```
