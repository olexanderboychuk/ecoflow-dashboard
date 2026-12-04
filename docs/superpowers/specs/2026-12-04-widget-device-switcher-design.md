# Device switcher in the widget — EcoFlow Dashboard plasmoid

Date: 2026-12-04 · Status: awaiting approval (short doc) · Scope: small change, QML + config only

## Intent

Switching the monitored power station should happen where the user looks at it: in the
widget. Today the only picker is the "Devices in your account" ComboBox in Configuration,
so changing device means opening Settings, waiting for discovery, and closing it again.
The widget should offer a fast, polished switcher and remember the choice.

## Goals

- A device chip in the widget header shows the current device and opens a switcher.
- The switcher lists every device in the account with online state, product, masked serial,
  and a checkmark on the current one; it loads on open, shows loading/error/empty states,
  and offers Refresh.
- Selecting a device writes `Plasmoid.configuration.serial`; the telemetry feed reconnects
  and the choice persists across plasmashell restarts.
- First run works in the widget: with keys saved but no serial, the chip reads
  "Select device" and opens the same sheet.
- Mock preview and unconfigured widgets degrade gracefully (no network, no switcher).
- The history chart never mixes samples from two devices.

## Non-goals

- Per-device battery percentage in the list. The `/device/list` reply has no SOC, and
  fetching it would cost one quota request per device; the list shows online state only.
- Search, pinning, renaming, or grouping devices.
- Any engine, signing, model, or CMake change. The `list|…` source already returns
  `{sn, name, product, online}` (`EcoModel::normalizeDevice`).
- Device switching from the compact panel representation.

## Anti-goals

- Polling every device in the account.
- An extra network request while the switcher has never been opened.
- A form-control look (ComboBox) or a detached window that can drift from the chip.
- Losing the current device when discovery fails or the account list is slow.
- Fabricating status for a device the engine has not reported.

## Approaches considered

1. **Header chip + in-window overlay sheet — chosen.** The device name becomes a rounded
   chip; tapping opens a dimmed, shadowed sheet anchored under it. Premium, discoverable,
   works in a panel popup and on the desktop, and needs one new component.
2. **Styled dropdown in the header.** Cheaper, but reads as a form control, is cramped at
   340 px, and leaves no room for online/product/serial detail.
3. **Detached `PlasmaCore.Dialog`.** Native-ish, but adds window plumbing, can float away
   from the chip, and is harder to preview with `plasmoidviewer`.

## Constraints

- Plasma 6 / Kirigami only; Qt Quick Controls `Popup` (window overlay, not clipped by the
  `Flickable`) and `Kirigami.ShadowedRectangle` for the card.
- Spacing from `Kirigami.Units`, colors from `Kirigami.Theme` (with `Qt.hsla` alphas).
- Visual components keep the data-input convention: `values` (and a devices list) in,
  signals out; no `Plasmoid` or `Plasma5Support` import inside `FullRepresentation`,
  `DeviceSwitcher`, or `HistoryChart`.
- `serial` stays in `main.xml` (the widget writes it); Settings no longer picks devices.

## The how (my calls, yours to correct)

### `main.qml` — owns configuration and the list source

- `readonly property bool keysConfigured`: access and secret key both non-empty.
- `configured` stays as today (mock, or keys + serial).
- `readonly property string listSource`: `""` in mock or without keys, otherwise
  `"list|<key>|<secret>|<host>"`.
- `property bool deviceListWanted: false`; set to `true` the first time the switcher opens
  and never reset, so reopening is instant and the list refreshes at its own cadence.
- A second `Plasma5Support.DataSource { id: deviceFeed; engine: "ecoflow";
  connectedSources: deviceListWanted && listSource ? [listSource] : []; interval: 60000 }`.
- `readonly property var deviceList: deviceFeed.data[listSource] ?? ({})`;
  `devices` = `deviceList.devices ?? []`; `devicesLoading` = wanted and the source is
  absent or still `connecting`; `devicesError` = the source's `error` unless `connecting`.
- `function selectDevice(sn) { Plasmoid.configuration.serial = sn; }`.
- `refreshDevices()` disconnects and reconnects the list source (same pattern as
  "Refresh now").
- Pass to `FullRepresentation`: `devices`, `devicesLoading`, `devicesError`,
  `keysConfigured`, `currentSerial`, `mockMode`; handle `deviceSelected(sn)`,
  `deviceListRequested()`, `refreshDevicesRequested()`.

### `devices.js` — pure row model (testable with Node)

- `maskSn(sn)` → `"…" + last four` (or `""` when empty).
- `rows(devices, currentSerial, currentName, currentOnline)` → array of
  `{ sn, name, detail, serial, online, current }`:
  - `name` falls back to `"EcoFlow device"`; `detail` is the product when it differs from
    the name, else empty; `serial` is the masked serial.
  - The current device is always present: when the account list does not contain it (still
    loading, error, or a different account), prepend a synthetic row built from
    `currentName`/`currentOnline`.
  - Order: current first, then online before offline, then name (case-insensitive), then sn.
- No Qt, no state; imported as `Devices` by `DeviceSwitcher.qml`.

### `DeviceSwitcher.qml` — chip + sheet

- Root `Item`, height `Kirigami.Units.gridUnit * 1.7`; props: `devices`, `currentSerial`,
  `currentName`, `currentOnline`, `loading`, `error`, `enabled`, `keysConfigured`.
  Signals: `opened()`, `selected(string sn)`, `refreshRequested()`.
- Chip: online dot, name (or "Select device" when keys exist without a serial, or
  "EcoFlow Dashboard"), chevron when enabled. Rounded `radius: height / 2`, subtle
  theme-tinted fill and hairline border, hover tint via `HoverHandler`, 120 ms press scale.
  `TapHandler` opens the sheet; `Accessible.name`/`role: button`; keyboard Enter/Space.
- Sheet: `Popup { modal: true; dim: true; closePolicy: CloseOnEscape | CloseOnPressOutside;
  padding: 0 }`, anchored under the chip and clamped to the window, width
  `min(parent width - 2 * spacing, 320)`.
  - `Kirigami.ShadowedRectangle` card: `radius: Kirigami.Units.gridUnit`, theme background,
    hairline border, soft shadow.
  - Header "Switch device" + close button; 160 ms opacity/scale enter and exit; chevron
    rotates 180° while open.
  - Body: loading (`BusyIndicator` + "Looking for devices…"), error (warning icon, message,
    Retry), empty ("No devices found in this account." or "Add your developer keys in
    Settings first."), otherwise a scrollable `ListView` of rows.
  - Row: online dot, name (DemiBold) + detail/masked serial (small, disabled color), a
    "Current" checkmark; offline detail reads "Offline"; hover/press tint; current row
    slightly highlighted. Arrow keys move, Enter selects, Escape closes.
  - Footer: Refresh (`view-refresh`) disabled while loading.
- Selecting a row emits `selected(sn)` and closes the sheet.

### `FullRepresentation.qml` — header wiring and empty state

- New props `devices`, `devicesLoading`, `devicesError`, `keysConfigured`,
  `currentSerial`, `mockMode`; signals `deviceSelected`, `deviceListRequested`,
  `refreshDevicesRequested`. Defaults keep previews working (no devices, not mock).
- Replace the header name `Label` with `DeviceSwitcher`, keeping the online dot inside the
  chip, and keep `lastSeen` and the settings icon to its right.
- Emit `deviceListRequested()` on `opened`; pass `error: devicesError`,
  `loading: devicesLoading`, `enabled: keysConfigured && !mockMode`.
- Empty state: with keys but no serial, copy reads "Choose a device to start monitoring."
  and a "Select device" button opens the sheet; without keys, keep the current copy and
  the Configure button.
- `HistoryChart`: when `values["sn"]` changes, clear `samples` and `stamped` before
  capturing, so a switch starts a fresh plot.

### Settings

- `config/ConfigGeneral.qml`: remove the discovery `Plasma5Support` source, debounce timer,
  device ComboBox, and its status Label; keep keys, host, and poll interval. The page
  becomes credentials-only.
- `config/main.xml` and `ConfigPage.qml` keep `serial`; only the picker moves.

## What is left to the builder

Exact wording of the empty/error states, the precise shadow and hover alpha values, and
whether the chip shows the product under the name at very wide sizes. No CMake change.

## Verification

1. `node --test tests/device_list_test.js` — masking, fallback name, current-first and
   online-first ordering, synthetic current row, no duplicate current row.
2. `node --test tests/config_ui_test.js` — still passes with the settings picker removed.
3. `qmllint` on `main.qml`, `FullRepresentation.qml`, `DeviceSwitcher.qml`,
   `HistoryChart.qml`, and `ConfigGeneral.qml`.
4. `ctest --test-dir build --output-on-failure` — engine untouched, all tests still pass.
5. `plasmoidviewer -a io.github.olexanderboychuk.ecoflowdashboard mock` — the chip shows
   the mock device, the sheet stays disabled, no network.
6. Manual with real keys: open the sheet, see devices with online state and masked serial,
   switch, confirm the header and telemetry change, the choice survives a plasmashell
   restart, and the chart restarts. Kill the network: the sheet shows the error and Retry,
   and the current device remains listed.
