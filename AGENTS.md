# Repository Guidelines

## Project Overview

EcoFlow Dashboard is a KDE Plasma 6 plasmoid that shows live power-station telemetry, backed by a custom C++ Plasma data engine that talks to the EcoFlow Open API (`/iot-open/sign/*`). The plasmoid is declarative QML; the engine is a `Plasma5Support::DataEngine` plugin. Package id: `io.github.olexanderboychuk.ecoflowdashboard`. No git repo, no CI, no package manager manifest — CMake is the only build system.

## Architecture & Data Flow

Two layers, one contract between them:

```
EcoFlow cloud                     Qt/QML
  │  GET https://<host>/iot-open/sign/device/quota/all?sn=<sn>   (signed headers)
  ▼
engine/ecoflowengine.cpp  Eco::Engine (DataEngine)
  └─ Eco::Source (DataContainer)   parse(source) → Mode{Off,List,Device,Mock}
       ├─ engine/ecoclient.cpp     URLs, signed QNetworkRequest, reply → QJsonObject
       ├─ engine/ecosign.cpp       canonical string + HMAC-SHA256 sign, nonce, timestamp
       ├─ engine/ecomodel.cpp      raw dotted keys → normalized QVariantMap
       ├─ engine/ecofamily.cpp     family table: detection, unit factors, port tokens
       └─ publish()                setData(key,value) + forceImmediateUpdate()
  ▼
plasmoid/contents/ui/main.qml       Plasma5Support.DataSource { engine: "ecoflow" }
  └─ root.d = feed.data[root.sourceString]   (the normalized map)
       ├─ FullRepresentation / CompactRepresentation
       ├─ DeviceSwitcher (header chip + list|… feed)
       ├─ Gauge · PowerFlow · HistoryChart · Panel · Metric
       └─ format.js (F.*)           number → display string
```

**Source string is the request grammar** (`Eco::Source::parse`, `engine/ecoflowengine.cpp:168`):

| Source | Effect |
| --- | --- |
| `list\|<accessKey>\|<secretKey>\|<host>` | device enumeration → key `devices` |
| `device\|<accessKey>\|<secretKey>\|<host>\|<sn>` | telemetry, polled at consumer interval |
| `mock\|<intervalMs>` (floor 250 ms) | synthetic telemetry, no keys, no network |
| `off` | no data |

Empty key fields fall back to `ECOFLOW_ACCESS_KEY` / `ECOFLOW_SECRET_KEY` / `ECOFLOW_HOST` / `ECOFLOW_SN` (`envOr`, `engine/ecoflowengine.cpp:28`; default host `api-e.ecoflow.com` at `:189`) — the seam used by `ecoflowprobe`, `plasmoidviewer` and tests.

**The normalized key contract** (documented at `engine/ecomodel.h:14-50`, produced by `EcoModel::normalize`, `engine/ecomodel.cpp:46`) is the only interface between engine and UI. Every value arrives already scaled to human units; `-1` means "device did not report this". Keys: `online`, `sn`, `deviceName`, `productType`, `model`, `family` (human family name, empty when unknown), `familySource` (`name`, `shape` or `unknown`: how that family was identified; the UI hides port rows only on `name`), `ports` (QStringList of `solar acIn car usbc acOut usbA xt150 wireless`), `soc`, `socExact`, `soh`, `cycles`, `energyWh`, `capacityWh`, `timeToFullMin`, `timeToEmptyMin`, `inW`, `outW`, `acInW`, `acOutW`, `solarW`, `carW`, `typec1W`, `typec2W`, `typec3W`, `usb1W`, `usb2W`, `usb3W`, `wirelessW`, `xt150W1`, `xt150W2`, `acVol`, `acAmp`, `acFreq`, `minCellV`, `maxCellV`, `maxVolDiffV`, `minCellT`, `maxCellT`, `bmsT`, `mosT`, `mpptT`, `packCount`, `packs` (`{soc, watts, sn, state}`), `maxChgSoc`, `minDsgSoc`, `acOn`, `xboost`, `standbyMin`, `chgWh`, `dsgWh`, `state` (`charging`/`discharging`/`idle`), `lastSeen`, `error`.

Adding a metric = extend `EcoModel::normalize` (raw dotted-key aliases, e.g. `bms_bmsStatus.*` for DELTA 2, `bmsMaster.*`/`ems.*` for DELTA Pro, flat camelCase `cms*`/`powGet*` for DELTA Pro 3), add a formatter in `format.js`, add the row in `FullRepresentation.qml`, and assert the scaling in `tests/model_test.cpp`. If the raw key carries a unit that differs between families, add the factor to the `EcoFamily` table and a fixture to `tests/model_test.cpp`.

**Signing** (`engine/ecosign.cpp`): canonical string = request's own params sorted lexicographically, then `accessKey=…&nonce=…&timestamp=…`; `sign = lowercase-hex HMAC-SHA256(secretKey, canonical)`. Headers `accessKey`, `nonce` (6 digits), `timestamp` (UTC ms), `sign`. Query params must precede the auth fields; a bodyless GET must carry **no** `Content-Type` header. The verified vectors are recorded in `engine/ecosign.h:16-31` and asserted by `tests/signing_test.cpp:19` — the signing rules are proven, not guessed; do not change canonical-string order without updating both.

**Polling cadence**: `Eco::Engine` sets `setMinimumPollingInterval(15000)` (`engine/ecoflowengine.cpp:340`); the consumer's `DataSource.interval` emits `updateRequested()` → `Source::poll()`. `updateSourceEvent` returns `false`; `publish()` calls `forceImmediateUpdate()` so a completed reply never waits for the next interval. Config `pollSeconds` clamps to 15–300 to match the engine floor. A live device source fires exactly one extra signed `GET /device/list` per poll while the device's identity is unresolved (`fetchProductName`, `engine/ecoflowengine.cpp:264`); the lookup stops once the serial is found — even when its product name is empty — is silent (it never publishes data, `error` or `online: false`), and never repeats once resolved. `normalize`'s trailing `productName` argument drives `EcoFamily::detect`, which falls back to the raw key shape whenever the product name is empty. Because `poll()` issues the identity lookup and the quota request in the same poll, the first published sample can be shape-keyed and the second name-keyed: the family and the visible port rows settle on the next poll, which is expected behavior, not a bug.

## Key Directories

| Path | Contents |
| --- | --- |
| `engine/` | C++ data-engine plugin: `ecoflowengine.{h,cpp}` (DataEngine + Source), `ecoclient.{h,cpp}` (HTTP/URL/reply parsing), `ecosign.{h,cpp}` (signing), `ecomodel.{h,cpp}` (normalization), `ecofamily.{h,cpp}` (family table, detection, unit factors, port tokens), `plasma-dataengine-ecoflow.json` (KPlugin metadata for `K_PLUGIN_CLASS_WITH_JSON`) |
| `plasmoid/contents/ui/` | QML: `main.qml` (PlasmoidItem root), `FullRepresentation.qml`, `CompactRepresentation.qml`, `DeviceSwitcher.qml` (header chip + device sheet), `Gauge.qml`, `PowerFlow.qml`, `HistoryChart.qml`, `Panel.qml`, `Metric.qml`, `format.js`, `devices.js` (device-row model), `notify.js` (event decisions), `Notifications.qml` (KNotification sender), `config/Config*.qml` |
| `plasmoid/contents/config/` | `main.xml` (kcfg entries), `config.qml` (ConfigModel categories) |
| `tests/` | 5 Qt Test binaries, compiled against engine sources directly + `notify_test.js`, `device_list_test.js`, `config_ui_test.js` (node --test) |
| `tools/` | `ecoflowprobe.cpp` — CLI live check of the same code path the engine ships |
| `build/` | existing Unix Makefiles build dir (Debug, prefix `/usr`); not tracked |

## Development Commands

```bash
cmake -B build                              # configure (Unix Makefiles, Debug)
cmake --build build                         # all targets
cmake --build build --target ecoflow        # data-engine plugin only
cmake --build build --target source_test    # one test binary
ctest --test-dir build                      # run all tests
ctest --test-dir build -R signing_test      # one test
cmake --install build                       # needs root (prefix /usr)
```

Install destinations: plugin → `/usr/lib64/qt6/plugins/plasma5support/dataengine/plasma_engine_ecoflow.so`; plasmoid → `/usr/share/plasma/plasmoids/io.github.olexanderboychuk.ecoflowdashboard` (via `install(DIRECTORY plasmoid/ …)` in the root `CMakeLists.txt`; `plasmoid/` has **no** `CMakeLists.txt`); probe → `/usr/bin/ecoflowprobe`.

Run and inspect:

```bash
plasmoidviewer -a io.github.olexanderboychuk.ecoflowdashboard mock   # styled UI, synthetic data, no keys
plasmoidviewer -a io.github.olexanderboychuk.ecoflowdashboard        # needs configured keys
ecoflowprobe --list                        # device enumeration (keys from args or env)
ecoflowprobe --sn <your-serial>            # normalized telemetry, one device
ecoflowprobe --json                        # normalized map as compact JSON
ecoflowprobe --product "RIVER 2 Pro" --sn <your-serial>  # force the family used for unit scaling
ECOFLOW_ACCESS_KEY=… ECOFLOW_SECRET_KEY=… ECOFLOW_SN=… ECOFLOW_PRODUCT=… ecoflowprobe
kpackagetool6 -t Plasma/Applet -i plasmoid # plasmoid-only reinstall
plasmashell --replace                      # restart the shell after a plasmoid reinstall
```

Before `cmake --install`, run the probe as `./build/tools/ecoflowprobe`. Flags: `--access-key`, `--secret-key`, `--host`, `--sn`, `--product`, `--list`, `--json`; `--product` (also read from `ECOFLOW_PRODUCT`) forces the family used for unit scaling. Exit codes: 2 when keys or `--sn` are missing, 1 on network or API (`code != "0"`) failure, 0 on success. Keys are never printed.

## Code Conventions & Common Patterns

- **Header block, lines 1–5 of every file**: `/* SPDX-FileCopyrightText: 2026 … */` + blank + `SPDX-License-Identifier: MIT`. New files must carry it.
- **C++ namespaces, not classes, for logic**: `Eco` (engine/signing), `EcoClient` (HTTP), `EcoModel` (normalization). Only `Eco::Source` and `Eco::Engine` are classes; free functions in headers are the test surface.
- **Naming**: engine files lowercase `eco<word>.{h,cpp}`; tests `tests/<word>_test.cpp`; QML files `PascalCase.qml`. Members use `m_` prefix (`m_accessKey`, `m_mockTimer`). QML ids are camelCase short names (`root`, `feed`, `gauge`, `flow`, `chart`).
- **Headers**: `#pragma once`; forward-declare Qt types (`class QTimer;`) instead of including them.
- **Qt string discipline**: `QStringLiteral` / `QLatin1String` / `QLatin1Char` for constants; `QString::fromUtf8` only for env/bytes; `QJsonDocument`/`QJsonObject` for JSON; `toVariantMap()` to cross into `QVariantMap`.
- **Signals/slots**: Qt6 pointer-based `connect(this, &Class::signal, this, &Class::slot)`; slots declared `public Q_SLOTS:` / `private Q_SLOTS:`.
- **moc**: `Q_OBJECT` types need `CMAKE_AUTOMOC`; test files end with `#include "<name>_test.moc"`, `ecoflowengine.cpp` ends with `#include "ecoflowengine.moc"` **and** `#include "moc_ecoflowengine.cpp"`. New QObject sources must be added to the CMake target list.
- **Error handling**: no exceptions, no logging. Failures are published as the `error` string key (`network: …`, `unparsable reply`, `code 8521: …`, `access key and secret key are not configured`), empty string = clean; `online` is set `false` on network failure. The UI shows `error` in a Label and self-hides on empty text.
- **Missing data**: `-1` (or `false`) from `EcoModel::pick` with a fallback; never a fabricated `0`. Every `format.js` formatter maps negative/undefined to `—`.
- **State**: `Source` owns a `QNetworkAccessManager` (child of the container) and, in mock mode, a `QTimer`; `Engine` holds no state beyond sources. Mock data is generated by `mockRaw(step)` and pushed through the *same* `normalize` path as live data.
- **Secrets**: never printed. `ecoflowprobe` never echoes keys; `DeviceSwitcher` masks the serial through `devices.js` (`…` + last four characters) and `ConfigGeneral.qml` uses `TextInput.Password` for the secret key. Keys are `.trim()`-ed on edit.
- **QML data input convention**: every visual child takes `required property var values` and reads normalized keys only — no `Plasmoid`/`Plasma5Support` import in `Gauge`, `PowerFlow`, `HistoryChart`, `Panel`, `Metric`. Config files read no `values`. `FullRepresentation.qml` filters its port rows through `values["ports"]` (`hasPort()`, line 71; the filters at lines 87 and 100), hides them only when `familySource` is `"name"` (a shape guess shows every row, so a guess can never delete a real port), and shows every row when the key is absent — old-engine degradation; a `0 W` port stays visible.
- **Layout/spacing**: always `Kirigami.Units.smallSpacing`/`largeSpacing`/`gridUnit`, never hardcoded px (except chart geometry and font floors). Colors come from `Kirigami.Theme` roles (`textColor`, `disabledTextColor`, `positiveTextColor`, `highlightColor`, `highlightedTextColor`) with `Qt.hsla(…, alpha)` variants; only `CompactRepresentation` uses literal hex for SOC thresholds.
- **Canvas pattern**: `getContext("2d")`, `ctx.reset()`, `clearRect`, repaint via `requestPaint()` wired to `onWidthChanged`/`onHeightChanged`/`Component.onCompleted` and `Connections` on the driving properties; animated values use `Behavior on <prop> { NumberAnimation … }`.
- **i18n**: `i18n()` in `main.qml` and `config/*` (Plasmoid/KCM-provided), `qsTr()` in representation/visual QML.
- **Config binding**: `config/main.xml` declares keys (`EcoFlow` group: `accessKey`, `secretKey`, `serial`, `host` default `api-e.ecoflow.com`, `pollSeconds` default 30; `Panels` group: `showFlow`, `showChart`, `showHealth`, `showPacks`, `showPorts`, `showEnergy` — all Bool default true; `Notifications` group: `notifyCharging`, `notifyDischarging`, `notifyFull`, `notifyLow` — Bool default true, `lowSoc` Int default 20, clamp 5–50). Config QML uses `property alias cfg_<key>: <widget>.checked` (checkboxes) or `property <type> cfg_<key>: Plasmoid.configuration.<key>` with `onValueChanged`/`onTextEdited` write-back.
- **Discovery in the widget**: `main.qml` builds `listSource` = `"list|<key>|<secret>|<host>|<generation>"`, connects a second `Plasma5Support.DataSource { engine: "ecoflow"; interval: 60000 }` only after the switcher first opens (`deviceListWanted`), and keeps it connected so reopening is instant. `DeviceSwitcher` emits `selected(sn)` / `refreshRequested()`; `main.qml` writes `Plasmoid.configuration.serial`, and Refresh bumps `listGeneration` so the engine polls a fresh source string immediately. `devices.js` builds the masked, current-first rows. Settings keep only credentials, host, and polling; `serial` stays in `main.xml`/`ConfigPage.qml` because the widget writes it.

## Important Files

- `engine/ecoflowengine.cpp` — request entry (`sourceRequestEvent`), source parsing, polling, publishing, `K_PLUGIN_CLASS_WITH_JSON(Engine, "plasma-dataengine-ecoflow.json")`.
- `engine/ecomodel.h` — the documented normalized-key contract; edit here when the UI needs a new value.
- `engine/ecosign.cpp` / `engine/ecoclient.cpp` — signing canonical string and endpoints; the only place `api-e.ecoflow.com` defaults (`parse` sets `m_host`; `listUrl`/`quotaUrl` build URLs).
- `plasmoid/contents/ui/main.qml` — source-string construction, `Plasma5Support.DataSource { engine: "ecoflow"; connectedSources; interval }`, the lazy `list|…` device feed and `selectDevice()`, compact/full representation switching, contextual actions (`Refresh now`, session-only `Mock preview`), `externalMock` hook for `plasmoidviewer … mock`. Mock is never a persisted setting, so the applet always starts live.
- `plasmoid/contents/config/main.xml` — every persisted setting; new settings need an `<entry>` here **and** a `cfg_` binding in config QML.
- `plasmoid/metadata.json` — `KPackageStructure`, `KPlugin.Id` (must equal `PLASMOID_ID` in root `CMakeLists.txt`), `X-Plasma-API-Minimum-Version: 6.0`, `X-Plasma-MainScript: ui/main.qml`.
- `CMakeLists.txt` (root) — `PLASMOID_ID`, subdirectory order, plasmoid install rule; `tests/CMakeLists.txt` — `qt6_add_executable` per test + `add_test` names.
- `tests/model_test.cpp` — scaling fixtures across the families (legacy DELTA 2 Max / DELTA Pro, flat snake and camel DELTA 3 shapes, `hs_yj751_*` DELTA Pro Ultra, `cms_batt_*`/`pow_get_*` DELTA Pro Ultra X, inverter-only RIVER Mini, missing keys) plus the guard fixtures `implausibleDerivedEnergyIsUnmeasured` (1000× voltage-factor products publish `-1`, a reported 0 stays 0, a 102.4 kWh expanded DELTA Pro Ultra survives the guard), `splitPhaseAcOutputsSum` and `legacyOutWattsUsesTheDcOutFactor`, that any `normalize` change must keep passing.

## Runtime/Tooling Preferences

- C++17, `CMAKE_CXX_STANDARD_REQUIRED ON`, `CMAKE_AUTOMOC ON`; CMake ≥ 3.16 (host has 4.3.0).
- Qt 6 (`Qt6::Core`, `Qt6::Network`, `Qt6::Test`) — host Qt 6.11.2; ECM (`/usr/share/ECM/cmake`) for `KDEInstallDirs`; `KF6::CoreAddons` and `Plasma::Plasma5Support` (Plasma 6.8.3) are required `find_package`s.
- Plasma 6 API only: `Plasma5Support`, `org.kde.plasma.plasmoid`, `org.kde.kirigami`; no Plasma 5 imports.
- Generator: Unix Makefiles (`Ninja` not used in the existing `build/`); build type `Debug`; install prefix `/usr`.
- No clang-format/clang-tidy/editorconfig/CI config in the repo: match the surrounding style; do not reformat untouched files.
- No `git` in the tree — expect no `git` commands to work here.

## Testing & QA

Five registered ctest targets, each compiling engine sources directly (a new test needs the `qt6_add_executable` lines of `tests/CMakeLists.txt`, listing the engine `.cpp` files it exercises, plus `target_include_directories … PRIVATE ../engine`):

| Test | Engine sources compiled in | Covers |
| --- | --- | --- |
| `signing_test` | `ecosign.cpp` | canonical-string ordering, official developer-portal vector, RFC 4231 HMAC vector, 6-digit nonce, UTC-ms timestamp |
| `model_test` | `ecomodel.cpp`, `ecofamily.cpp` | unit scaling (`mAh×mV/1000` → Wh, ×0.1 car watts, mV → V), per-family factor fixtures, family aliases, extra packs, device naming, `-1` for absent keys, mock contract, plausibility guard on derived energy (`energyWh`/`capacityWh` outside `[0, 120 kWh]` → `-1`, i.e. above the 102.4 kWh ceiling of a fully expanded DELTA Pro Ultra), summed split-phase AC output (`powGetAcLvOut` + `powGetAcHvOut`), `family`/`familySource`/`ports` provenance publication |
| `client_test` | `ecosign.cpp`, `ecoclient.cpp` | URL shape, signed headers (6-digit nonce, 13-digit timestamp, 64-char sign), no `Content-Type` on quota GET, `apiError` for `code != "0"` |
| `source_test` | all engine sources | live `Eco::Source` + `connectVisualization` delivers a mock sample within 1.5 s despite a 60 s polling interval |
| `family_test` | `ecofamily.cpp` | 19 family profiles from 20 product names plus 2 spelling variants, key-shape fallback (including the DELTA 3 1500 slave marker and the DELTA Max/Mini split), per-family factors, port tokens, identification provenance |

```bash
ctest --test-dir build --output-on-failure
node --test tests/notify_test.js tests/device_list_test.js tests/config_ui_test.js
```

- Framework: Qt Test. `QTEST_MAIN` (needs a QCoreApplication event loop) for signing/model/client; `QTEST_GUILESS_MAIN` for `source_test`. Assertions are `QCOMPARE`/`QVERIFY`/`QTRY_VERIFY_WITH_TIMEOUT`.
- All tests run **offline**: fixtures are inline `QVariantMap`/`QJsonObject` literals; there are no test data files, no network mocks, and no secrets in the repo beyond the public developer-portal test vector in `tests/signing_test.cpp`.
- New behaviors that touch the signing canonical string, unit scaling, or the normalized key set require a matching test addition in the same file. Network-dependent behavior is verified manually with `ecoflowprobe`, not in ctest.
- UI changes are verified with `plasmoidviewer -a io.github.olexanderboychuk.ecoflowdashboard mock`; the `mock` argument feeds `root.externalMock` (`plasmoid/contents/ui/main.qml:22-27`), driving every section with synthetic telemetry, no keys, no network. QML type errors and warnings go to journald on Qt 6.11 — read them with `journalctl --user --since "1 minute ago" --no-pager`. QML `console.log` is **silent by default** on this host: the default logging rules silence the `qml` info category, so it reaches neither stdout nor journald. Enable it with `QT_LOGGING_RULES="qml=true"` — it then arrives in journald — and add `QT_FORCE_STDERR_LOGGING=1` to get it on stdout; a preview run that has to print something sets both. The preview reads the **installed** engine plugin, so a no-root preview of working-tree QML uses a sandbox plasmoid copy: `QT_QPA_PLATFORM=offscreen QT_PLUGIN_PATH=<dir containing plasma_engine_ecoflow.so> XDG_DATA_HOME=<dir containing a plasmoid copy> timeout 25 plasmoidviewer -a io.github.olexanderboychuk.ecoflowdashboard mock` (only the `plasma/plasmoids/<id>` layout is honored — a `share/plasma/plasmoids/<id>` layout under `XDG_DATA_HOME` is ignored). A live desktop preview shows `family`/`ports` only after `cmake --install build` re-runs as root. The mock render on this host reports `family "DELTA 2 Max"` with `ports ["solar","acIn","car","usbc","acOut","usbA","xt150","wireless"]` and `xt150W1`/`wirelessW` at `0` — all eight port rows visible. `QT_PLUGIN_PATH`/`QT_PLUGIN_SYSTEM_PATH` do **not** redirect the data-engine load, so `plasmoidviewer` answers from the **installed** plugin: with the 1.1.0 engine installed, the mock sample has no `familySource` key and the UI takes its old-engine path (every row shown); `familySource` appears in the preview only after `cmake --install build` re-runs as root. The provenance gate itself is verified offline by feeding normalized maps straight to `FullRepresentation` (`inputPorts()`/`outputPorts()`/`hasPort()` are pure functions of `values`).
- Notification decisions are tested offline with `node --test tests/notify_test.js` (12 cases covering priming, transitions, full at charge limit, low re-arm, offline/error ignoring, and threshold changes). `tests/device_list_test.js` covers the pure device rows (masking, product/generic name fallbacks, current-first then online then name ordering, the synthetic current row, dedupe, and empty input); `tests/config_ui_test.js` asserts every `main.xml` key still has a `cfg_*`/`cfg_*Default` binding. `HistoryChart.qml` clears its samples when `values["sn"]` changes, so a device switch never mixes two devices' histories.
