# Power Station Family Support Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Make the engine and plasmoid correctly normalize telemetry for every DELTA and RIVER battery power station, instead of only the three families that happen to share the DELTA 2 Max key layout.

**Tech stack:** C++17, Qt 6 (Core, Network, Test), Plasma 6 `Plasma5Support::DataEngine`, QML (Plasma/Kirigami), CMake, Node `node:test`.

**Existing behavior:** `EcoModel::normalize` is one fixed alias table. It is tested against DELTA 2 Max, DELTA Pro and DELTA Pro 3 only. The live device path calls `normalize(raw, sn, "", 0, 0, true)` (`engine/ecoflowengine.cpp:297`), so the engine has no model identity and no way to apply family-specific unit factors. A few aliases for DELTA 3 / RIVER 3 exist, but they are unverified and share the legacy factors.

**Locked requirements:**

1. The engine recognizes these 19 battery power-station families: DELTA 2, DELTA 2 Max, DELTA 3, DELTA 3 Plus, DELTA 3 1500, DELTA 3 Max Plus, DELTA Max, DELTA Mini, DELTA Pro, DELTA Pro 3, DELTA Pro Ultra (including Ultra X); RIVER 2, RIVER 2 Max, RIVER 2 Pro, RIVER 3, RIVER 3 Plus, RIVER Max, RIVER Pro, RIVER Mini.
2. A live device source resolves its model from one cached `/iot-open/sign/device/list` lookup and never repeats that lookup after it succeeds.
3. When the list lookup is unavailable, the family is detected from the raw key shape. A wrong guess must never change the scaling of a family whose keys are unambiguous.
4. Unit factors that genuinely differ between families are applied per family: solar (`mppt.inWatts`), car (`pd.carWatts`) and battery voltage (`bms_bmsStatus.vol`). `mppt.carOutWatts` / `mppt.dcdc12vWatts` are always deciwatts. RIVER Max/Pro/Mini derive solar from `inv.dcInVol` × `inv.dcInAmp`.
5. `normalize` publishes `family` (human name, empty when unknown) and `ports` (the port tokens the family actually reports).
6. The detail view hides port rows the detected family does not report, and sums a third USB-A / USB-C port when present.
7. DELTA 2 Max, DELTA Pro and DELTA Pro 3 keep their current normalized values; every existing assertion still passes.
8. Families without public-API evidence are labelled best-effort in `README.md` (with the evidence basis stated); they must still degrade to `—` rather than wrong numbers.
9. No per-poll extra request after identity is resolved. No new persisted settings.
10. Everything builds with the existing `cmake -B build && cmake --build build` and passes `ctest --test-dir build`.

**Out of scope:**

- PowerStream, Stream, Glacier, Wave, Smart Home Panel, Ocean, Power Kits, alternators, smart meters/plugs/generators, and any non-station product.
- Device writes/commands, configuration changes, firmware, MQTT/WebSocket transport.
- A multi-device dashboard. One source still shows one serial.
- Translating the UI. New strings use `qsTr()` like the surrounding QML.
- Reworking `Gauge`, `PowerFlow`, `HistoryChart`, notifications, or the compact representation.
- Merging the DELTA Pro Ultra's `hs_yj751_bms_slave_addr.<n>.*` heartbeat records. The per-slot `hs_yj751_pd_bp_addr.bpInfo.<i>.*` summary is used instead.
- Claiming verified support for a family without a live `ecoflowprobe` capture.

**Plan path / date:** `docs/superpowers/plans/2026-12-03-power-station-families.md`, written 2026-12-03.

## Context

The user asked whether the project supports all EcoFlow devices, narrowed the scope to battery power stations (DELTA and RIVER), and chose approach **B**: family detection plus a per-family profile table, rather than one union alias table or one full adapter per family. The public `quota/all` payloads fall into a small number of key families, but several values carry different units on different products. The only reliable identity source is `/device/list`, which returns `productName` (for example `"DELTA 2 Max"`). The community integration `tolwi/hassio-ecoflow-cloud` was read locally at `/tmp/opencode/ecoflow-ha` to ground every key name and factor below.

## Decisions

| # | Decision | Reasoning | What if changed |
| --- | --- | --- | --- |
| 1 | Add `engine/ecofamily.{h,cpp}` with `Id`, `Profile`, `detect`, `profile`, `name`, `key`, `ports`. | Keeps family knowledge in one testable place and matches the repo's "free functions, not classes" style. | Per-family adapter classes would add 19 near-duplicates; a single union table cannot express conflicting units. |
| 2 | Resolve identity with one cached `/device/list` request per device source, fired alongside the quota poll until it succeeds. | `/device/list` is the only public field carrying `productName`. Firing it alongside the first quota request means the first sample is never delayed. | Key-shape only would mis-scale families whose keys overlap; UI-passed identity would duplicate network logic. |
| 3 | Fall back to key-shape detection when `productName` is unknown. | A transient list failure must not blank the widget. Key shape is enough to pick the correct factor group. | Without a fallback, a failed list call would force the `Unknown` profile for the whole session. |
| 4 | Publish capability tokens as `ports` (`solar`, `acIn`, `car`, `usbc`, `acOut`, `usbA`, `xt150`, `wireless`). | The UI needs to distinguish "port absent" from "port idle at 0 W". A token list is one documented key instead of ten booleans. | Per-key booleans would bloat the contract; inferring from `-1` would hide real 0 W ports. |
| 5 | Add `usb3W` and `typec3W` to the normalized contract. | RIVER Max/Pro expose three USB-A ports; DELTA 3 Max Plus exposes a third USB-C. Folding them into `usb2W`/`typec2W` would corrupt per-port history. | Ignoring them would under-report output and leave the rows wrong. |
| 6 | Keep `normalize` as one function with per-family factors, not 19 normalizers. | The key layout differs by group, not by marketing name; only four factors vary. One function keeps the contract in one place. | 19 functions would duplicate ~200 lines each and drift. |
| 7 | Mark the 11 families without a `device_by_product` public mapping as "unverified" in README. | The community integration only registers 8 public-API station mappings. Claiming verified support for the rest would be dishonest. | Claiming all 19 as verified would be a factual error; dropping them would leave real owners unsupported. |

## Files To Modify

| Path | Target | What changes | Why | What stays unchanged |
| --- | --- | --- | --- | --- |
| `engine/CMakeLists.txt` | `add_library(ecoflow MODULE …)` | Add `ecofamily.cpp` / `ecofamily.h`. | New module is linked into the plugin. | Target name, prefix, install destination. |
| `engine/ecomodel.h` | `normalize` declaration; contract comment | Add `const QString &productName = QString()` as the last parameter; document `family`, `ports`, `usb3W`, `typec3W`. | Identity enters normalization here. | Existing six parameters and all other keys. |
| `engine/ecomodel.cpp` | `normalize` | Include `ecofamily.h`; detect the family; use profile factors; add flat snake/camel aliases; publish `family`/`ports`; collect packs from all family shapes. | This is the single normalization path. | `pick`, `normalizeDevice`, the `-1`-means-unreported contract. |
| `engine/ecoflowengine.h` | `class Source` | Add `QString m_productName;`, `bool m_identityResolved = false;`, `void fetchProductName();`, and a `bool reportErrors = true` parameter on `get`. | Cached identity and silent lookup. | Source grammar and `Mode` enum. |
| `engine/ecoflowengine.cpp` | `Source::poll`, `Source::get`, `Source::publishMock` | Fire `fetchProductName()` while unresolved; pass `m_productName` to `normalize`; make the lookup silent; pass `"DELTA 2 Max"` in mock. | Live identity and a correct mock family. | List mode, mock timer, polling floor, publish semantics. |
| `tools/ecoflowprobe.cpp` | `main` | Add `--product <name>`, pass it to `normalize`, print `family`. | Lets the probe verify a family without a second request. | Existing flags, exit codes, secret handling. |
| `tools/CMakeLists.txt` | `ecoflowprobe` sources | Add `../engine/ecofamily.cpp`. | Probe compiles `ecomodel.cpp` directly. | Include dirs, libraries. |
| `tests/CMakeLists.txt` | `model_test`, `source_test` | Add `../engine/ecofamily.cpp`; add the new `family_test` target. | Tests compile engine sources directly. | Existing test names and registrations. |
| `plasmoid/contents/ui/FullRepresentation.qml` | `inputPorts()`, `outputPorts()`, new `hasPort()` | Filter rows by `values["ports"]`; sum `usb3W` and `typec3W`. | Hide absent ports; show all present ones. | Layout, sections, `showPorts` switch. |
| `README.md` | Support paragraph | Replace lines 12–14 with a verified/unverified paragraph. | Honest support claim. | Everything else. |
| `AGENTS.md` | Key Directories, normalized contract, tests table | Add `ecofamily.{h,cpp}`, the new keys, and `family_test`. | Keep repository guidance true. | All other guidance. |

## Files To Create

| Path | Responsibility | Interface | Dependencies | Integration point |
| --- | --- | --- | --- | --- |
| `engine/ecofamily.h` | Family enum, profile struct, detection and capability declarations. | `EcoFamily::Id`, `EcoFamily::Profile`, `detect()`, `profile()`, `name()`, `key()`, `ports()`. | `QString`, `QStringList`, `QVariantMap`. | Included by `ecomodel.cpp`; tested by `family_test.cpp`. |
| `engine/ecofamily.cpp` | The family table, name matcher, key-shape fallback and port tokens. | Implements the header. | Header only. | Linked into the plugin, probe and tests. |
| `tests/family_test.cpp` | Offline tests for detection, factors and port tokens. | `QTEST_MAIN(FamilyTest)`. | `ecofamily.cpp`. | `tests/CMakeLists.txt`. |

## Support Matrix

"Verified" means the community integration registers a public-API mapping for the product name (`device_by_product`). "Unverified" means only the MQTT/internal schema is documented; the profile is a best-effort sibling.

| Family | Status | Public-API evidence | Factor group |
| --- | --- | --- | --- |
| DELTA 2 | verified | `public/delta2.py` | legacy mV, solar ×1 |
| DELTA 2 Max | verified | `public/delta2_max.py` | legacy mV, solar ×1 |
| DELTA 3 | unverified | internal `delta3.py` (`pow_get_*`) | flat snake, V |
| DELTA 3 Plus | unverified | internal `delta3_plus.py` | flat snake, V |
| DELTA 3 1500 | unverified | internal `delta3_1500.py` | legacy mV, solar ×1 |
| DELTA 3 Max Plus | verified | `public/delta3_max_plus.py` | flat camel, V |
| DELTA Max | verified | `public/delta_max.py` (bridges internal) | legacy mV, solar ×0.1 |
| DELTA Mini | unverified | internal `delta_mini.py` | legacy mV, solar ×0.1 |
| DELTA Pro | verified | `public/delta_pro.py` | legacy mV, solar ×0.1 |
| DELTA Pro 3 | verified | `public/delta_pro_3.py` | flat camel, V |
| DELTA Pro Ultra | verified | `public/delta_pro_ultra.py` (`hs_yj751_*`) | watts, V |
| DELTA Pro Ultra X | unverified | internal `delta_pro_ultra_x.py` only (`cms_batt_*`, `pow_get_*`) | watts, V |
| RIVER 2 | unverified | internal `river2.py` | legacy V, solar ×1 |
| RIVER 2 Max | unverified | internal `river2_max.py` | legacy V, solar ×1 |
| RIVER 2 Pro | verified | `public/river2_pro.py` (bridges internal) | legacy V, solar ×1 |
| RIVER 3 | unverified | internal `river3.py` | flat snake, V |
| RIVER 3 Plus | unverified | internal `river3.py` | flat snake, V |
| RIVER Max | unverified | internal `river_max.py` | legacy mV, solar from `inv.dcIn*` |
| RIVER Pro | unverified | internal `river_pro.py` | legacy mV, solar from `inv.dcIn*` |
| RIVER Mini | unverified | internal `river_mini.py` | inverter-only, solar from `inv.dcIn*` |

## Data / State Changes

New normalized keys (all published by `normalize`):

| Key | Type | Meaning |
| --- | --- | --- |
| `family` | `QString` | Human family name, e.g. `"DELTA 2 Max"`; empty when unknown. |
| `familySource` | `QString` | `"name"`, `"shape"` or `"unknown"`: how `family` was identified. Port rows are hidden only on `"name"`. |
| `ports` | `QStringList` | Port tokens the family reports. |
| `usb3W` | `int` | Third USB-A channel; `-1` when absent. |
| `typec3W` | `int` | Third USB-C channel; `-1` when absent. |

New engine state:

| State | Where | Lifetime | Cleanup |
| --- | --- | --- | --- |
| `m_productName` | `Eco::Source` | One source instance (one widget/serial). Cached after the first successful list reply. | Destroyed with the source. Never persisted. |
| `m_identityResolved` | `Eco::Source` | True once `/device/list` returned this SN (even with an empty `productName`). | Destroyed with the source. Never persisted. |
| Pending identity reply | `QNetworkAccessManager` child of the source | Until the reply finishes. | `reply->deleteLater()` in the existing `get` handler. |

State transitions:

| State | Trigger | Precondition | Effect | Invalid transition |
| --- | --- | --- | --- | --- |
| unresolved → resolved | `/device/list` reply contains the SN | `!m_identityResolved` | Set `m_productName` and `m_identityResolved`; next poll normalizes with the exact family. | A reply for another SN is ignored. |
| resolved → resolved | Later polls | Always | No list request is fired. | — |
| unresolved → unresolved | List request fails | Keys present | Silent; next poll retries. Key-shape detection still applies to the quota sample. | Never publishes a list error over telemetry. |

## Data / Control Flow

```
Plasma DataSource.interval
    -> Eco::Source::poll()
       -> [if !m_identityResolved] EcoClient::listUrl + signedGet -> /device/list
          -> deviceList(root) -> entry.sn == m_sn -> m_productName, m_identityResolved = true
       -> EcoClient::quotaUrl + signedGet -> /device/list quota/all
          -> EcoClient::quotaProperties(root) -> QVariantMap raw
          -> EcoModel::normalize(raw, sn, "", 0, 0, true, m_productName)
             -> EcoFamily::detect(productName, raw)
             -> EcoFamily::profile(family)
             -> pick(raw, aliases, profile.*Factor)
             -> publish({family, ports, usb3W, typec3W, ...})
    -> forceImmediateUpdate()
    -> root.d = feed.data[sourceString]
       -> FullRepresentation.inputPorts()/outputPorts()
          -> filter by d["ports"]
```

## Edge Cases

| Case | Behavior | Handler | User-visible outcome |
| --- | --- | --- | --- |
| `/device/list` fails or times out | No error is published; the quota reply still renders with key-shape detection. | `get(..., reportErrors = false)` | Telemetry appears; `family` may be the sibling name. |
| The serial is absent from `/device/list` | `m_identityResolved` stays false; the lookup retries on the next poll. | `fetchProductName` loop | Same as above. |
| `productName` is empty but keys are unambiguous | Key-shape detection picks the factor group. | `EcoFamily::detect` | Correct scaling. |
| `productName` says RIVER 2 but keys look like DELTA 2 | The name wins, because it is authoritative. | `detect` checks the name first. | Correct RIVER scaling (`pd.carWatts` ×1, `bms_bmsStatus.vol` ×1). |
| A family reports no solar / no car / no XT150 | `solarW`/`carW`/`xt150W*` are `-1`; the corresponding row is hidden **only when the family came from the product name**. | `profile.ports` + `familySource` + `hasPort` | No empty rows on an identified device; no missing rows on a guess. |
| A shape guess names the wrong family (DELTA Pro with no expansion packs reads as DELTA Mini) | `familySource` is `shape`, so `hasPort` shows every row. | `hasPort` provenance gate | A real XT150 row is never removed by a guess. |
| A port is present but idle (0 W) | The token is in `ports`, so the row stays visible and reads `0 W`. | `hasPort` | Correct "idle" vs "absent" distinction. |
| A pack block is absent | `packCount` is 0 and the Extra packs section stays hidden. | `packs.isEmpty()` + `packCount` fallback | No empty section. |
| One expansion pack is reported | `packs` has one entry, so the section shows. | `packs.length >= 1` gate | A single pack is visible. |
| A derived capacity is implausible (a 1000× voltage-factor error) | `energyWh`/`capacityWh` publish `-1` outside `[0, 120 kWh]` — above the largest documented system (expanded DELTA Pro Ultra, 102.4 kWh), so a real reading survives. | plausibility guard in `normalize` | `— remaining`, never "51.2 kWh". |
| A split-phase station reports LV **and** HV outputs | The branch keys are summed; a reported total wins. | branch-sum in `normalize` | AC out is the real total, not one half. |
| Legacy `mppt.outWatts` is the only car reading | It uses `profile.dcOutFactor` (0.1); `hs_yj751_pd_appshow_addr.outAdsPwr` stays watts. | separate `pick` steps | Car row is not 10× wrong. |
| Two pack shapes are present | `bms_kitInfo.watts` wins; slave/bpInfo scanning is skipped. | `packs.isEmpty()` guard | No double counting. |
| `bms_kitInfo.watts` arrives as a JSON array or a QVariantList | Both are accepted, as today. | Existing branch preserved | Same as today. |
| Battery voltage is volts, not millivolts | The profile's `batteryVolFactor` is used for `bms_bmsStatus.vol`. | `profile.batteryVolFactor` | `energyWh`/`capacityWh` are not 1000× wrong. |
| Solar is deciwatts | The profile's `solarFactor` is used for `mppt.inWatts` / `mppt.pv2InWatts`. | `profile.solarFactor` | Solar watts are not 10× wrong. |
| A raw value is missing | `-1` / `false`, as today. | `pick` fallback | `—`. |
| Unknown product with only a few keys | `Unknown` profile keeps the current factors. | `profile(Id::Unknown)` | Same numbers as today. |

## Error Handling

- Identity lookup failure is silent: `get` gains `bool reportErrors = true`; with `false` it returns without publishing `error` or `online: false`.
- Quota failures keep the existing behavior: `error` string, `online: false`, published immediately.
- `EcoFamily::detect` never throws and never reads outside the map; an unknown map returns `Id::Unknown`.
- `normalize` never fabricates a measurement: every unreported numeric key is `-1`, booleans `false`, `packCount` 0.
- The UI already hides on empty `error` and formats negative values as `—`.

## Testing

Run everything with:

```bash
cmake -B build
cmake --build build
ctest --test-dir build --output-on-failure
node --test tests/notify_test.js
```

New `tests/family_test.cpp` (Qt Test, `QTEST_MAIN`):

- `detectsEveryProductName` — 22 name→family cases: all 20 product names (including `"DELTA Pro Ultra X"`, which maps to the Ultra profile) plus the spelling variants `"Delta Pro 3"` and `"EcoFlow DELTA 2 Max"`, asserting the exact `Id`.
- `nameMatchBeatsKeyShape` — a DELTA 2 key map with `productName = "RIVER 2 Pro"` returns `River2Pro`.
- `keyShapeGroups` — one minimal map per factor group, asserting the expected representative `Id` and factors, including the DELTA 3 1500 slave marker and the DELTA Max/Mini split, so the two ambiguities in `fromShape` are *chosen* behavior.
- `profileFactors` — assert `solarFactor`, `carFactor`, `dcOutFactor`, `batteryVolFactor` for one representative of each group.
- `portsPerFamily` — `DELTA 2 Max` contains `xt150` and `wireless`; `RIVER 2` does not; `RIVER Mini` contains only `acIn`/`acOut`.
- `provenanceReportsTheIdentificationSource` — `"name"` from a product name, `"shape"` from a key map alone or an unrecognised name, `"unknown"` from neither.
- `unknownProfilePreservesLegacyFactors` — `profile(Id::Unknown)` has solar 1.0, car 0.1, dcOut 0.1, batteryVol 0.001.

`tests/model_test.cpp` additions (one per factor group):

- `delta2LegacyScaling` — `bms_bmsStatus.vol` mV, `mppt.inWatts` ×1, `pd.carWatts` ×0.1.
- `deltaMaxSolarIsDeciwatts` — `bmsMaster.vol` mV, `mppt.inWatts` ×0.1.
- `river2BatteryVoltageIsVolts` — `bms_bmsStatus.vol` V, `pd.carWatts` ×1.
- `riverMaxThirdUsbAndDcInSolar` — `pd.soc`, `pd.usb3Watts`, `inv.dcInVol` × `inv.dcInAmp` → `solarW`.
- `delta3FlatSnakeScaling` — `bms_batt_vol` V, `pow_get_pv` W, `pow_get_ac_in`, `pow_in_sum_w`.
- `delta3MaxPlusFlatCamelScaling` — `cmsBattSoc`, `powGetPv` + `powGetPv2`, `powGetTypec3`.
- `deltaProUltraHsKeysAndBpInfoPacks` — `hs_yj751_pd_appshow_addr.soc`, AC branch sum, HV/LV solar, `hs_yj751_pd_bp_addr.bpInfo.0.bpSoc`.
- `deltaProUltraXCmsScaling` — `cms_batt_soc`, `cms_batt_vol` V, `pow_get_ac`, `pow_get_pv`.
- `riverMiniInverterOnly` — `inv.soc`, `pd.wattsInSum`, `inv.inputWatts`, `inv.dcInVol` × `inv.dcInAmp`.
- `unreportedCapacityIsNegative` — empty telemetry publishes `energyWh == -1` and `capacityWh == -1`.
- `deltaPro3AcLvOutputDrivesState` — `{powGetAcIn: 0, powGetAcLvOut: 100}` → `state == "discharging"`.
- `deltaProUltraTotalsDriveState` — `hs_yj751_pd_appshow_addr.wattsInSum: 0` + `.wattsOutSum: 100` → `inW 0`, `outW 100`, `state == "discharging"`.
- `reportedZeroDcInputIsZeroSolar` — `inv.dcInVol: 0` + `inv.dcInAmp: 0` → `solarW == 0`; neither key → `-1`.
- `familyAndPortsArePublished` — `family == "DELTA 2 Max"`, `ports` contains `solar`, does not contain `wireless` for a RIVER, `familySource == "name"` with a product name and `"shape"` without one.
- `implausibleDerivedEnergyIsUnmeasured` — a RIVER 2 shape whose millivolt voltage is scaled as volts publishes `-1` for `energyWh`/`capacityWh`; a reported `remainCap: 0` publishes `0`.
- `splitPhaseAcOutputsSum` — `powGetAcLvOut` + `powGetAcHvOut` → `acOutW == 350`; a reported `powGetAc` wins.
- `legacyOutWattsUsesTheDcOutFactor` — `mppt.outWatts: 120` → `carW == 12` on DELTA Pro; `hs_yj751_pd_appshow_addr.outAdsPwr: 30` → `carW == 30` on DELTA Pro Ultra.
- Existing tests (`delta2MaxScaling`, `deltaProAliases`, `deltaPro3Aliases`, `missingKeysAreNegative`, state tests) must pass unchanged.

`tests/source_test.cpp` additions:

- `mockMatchesDesign` passes `"DELTA 2 Max"` and asserts `family == "DELTA 2 Max"`, `ports` contains `xt150`.
- `responseDoesNotWaitForPollingInterval` unchanged.

## Compatibility

- The `normalize` signature gains a defaulted last parameter, so every existing call site compiles unchanged.
- The source string grammar is unchanged. Old configurations keep working.
- The normalized map only gains keys; no key is removed or renamed.
- A widget running against an older engine (no `ports`) shows all port rows, because `hasPort` returns true when the token list is absent.
- No config keys, no migrations, no persisted state.

## Acceptance Criteria

- `ctest --test-dir build --output-on-failure` passes all five test binaries.
- `node --test tests/notify_test.js` passes.
- `plasmoidviewer -a io.github.olexanderboychuk.ecoflowdashboard mock` shows all DELTA 2 Max port rows (solar, AC in, car, USB-C, AC out, USB-A, XT150, wireless).
- A live DELTA 2 Max / DELTA Pro / DELTA Pro 3 produces the same normalized numbers as before this change.
- `ecoflowprobe --sn <sn> --product "RIVER 2 Pro" --json` reports `family: "RIVER 2 Pro"` and `solarW` scaled by 1.0.
- `ecoflowprobe --sn <sn> --json` without `--product` still prints a family derived from key shape.
- No poll after identity resolution issues a `/device/list` request (verified by reading the code path; the probe remains one request).
- No derived `energyWh`/`capacityWh` outside `[0, 120 kWh]` is ever published, so a unit-factor mistake reads `—` and never a wrong number, while a fully expanded DELTA Pro Ultra (102.4 kWh) keeps its real value.
- Port rows are hidden only when `familySource == "name"`; a shape guess (and an engine that publishes no `ports`) shows every row.
- `README.md` states the evidence basis for each family and does not call any family "verified" by live capture.

---

## Implementation Steps

### Step 1 — Add the family module header

**Files:** create `engine/ecofamily.h`
**Target:** `namespace EcoFamily`
**Purpose:** One place that names every supported station, its unit factors and its port capabilities.

**Implementation:** create the file with exactly this content:

```cpp
/*
    SPDX-FileCopyrightText: 2026 Oleksandr Boichuk

    SPDX-License-Identifier: MIT
*/

#pragma once

#include <QString>
#include <QStringList>
#include <QVariantMap>

namespace EcoFamily {

/** Battery power stations this dashboard knows how to scale. */
enum class Id {
    Unknown,
    Delta2,
    Delta2Max,
    Delta3,
    Delta3Plus,
    Delta3MaxPlus,
    Delta3_1500,
    DeltaMax,
    DeltaMini,
    DeltaPro,
    DeltaPro3,
    DeltaProUltra,
    River2,
    River2Max,
    River2Pro,
    River3,
    River3Plus,
    RiverMax,
    RiverPro,
    RiverMini,
};

/**
 * Static description of one family. The factors are the only places where the
 * same raw key means different units on different products:
 *
 *   solarFactor       mppt.inWatts / mppt.pv2InWatts (1.0 or 0.1)
 *   carFactor         pd.carWatts                   (1.0 or 0.1)
 *   dcOutFactor       mppt.carOutWatts / mppt.dcdc12vWatts (always 0.1)
 *   batteryVolFactor  bms_bmsStatus.vol             (0.001 mV or 1.0 V)
 *
 * `ports` is a space-separated token list from the set
 * solar acIn car usbc acOut usbA xt150 wireless.
 */
struct Profile {
    Id id = Id::Unknown;
    const char *key = "unknown";
    const char *name = "";
    double solarFactor = 1.0;
    double carFactor = 0.1;
    double dcOutFactor = 0.1;
    double batteryVolFactor = 0.001;
    const char *ports = "";
};

/**
 * Family from the /device/list productName, falling back to the raw key shape
 * when the name is empty or unrecognised. Never throws.
 */
Id detect(const QString &productName, const QVariantMap &raw);

/** Static profile for a family; never null. */
Profile profile(Id id);

/** Human name, e.g. "DELTA 2 Max"; empty for Id::Unknown. */
QString name(Id id);

/** Port tokens this family reports, for the detail view. */
QStringList ports(Id id);

/**
 * How `detect` would identify this device: "name" when the product name
 * identified it, "shape" when only the raw key layout suggested a family,
 * "unknown" when neither did. The detail view hides port rows only on a
 * "name" identification, so a guess never removes a row a real device has.
 */
QString provenance(const QString &productName, const QVariantMap &raw);

} // namespace EcoFamily
```

**Inputs / Outputs:** none at runtime; compile-time interface.
**State:** none.
**Side effects:** none.
**Error handling:** n/a.
**Dependencies:** Qt 6 Core only.
**Do:** keep the `Profile` defaults identical to the legacy factors (`1.0`, `0.1`, `0.1`, `0.001`).
**Do NOT:** add a `Q_OBJECT`, a class, or a `.cpp`-only helper to this header.
**Verification:** after Step 2, `cmake --build build --target ecoflow` compiles this header.

### Step 2 — Add the family table and detection

**Files:** create `engine/ecofamily.cpp`
**Target:** `EcoFamily::detect`, `profile`, `name`, `key`, `ports`
**Purpose:** Encode every family's factors and capabilities, match product names, and fall back to key shape.

**Implementation:** create the file with exactly this content:

```cpp
/*
    SPDX-FileCopyrightText: 2026 Oleksandr Boichuk

    SPDX-License-Identifier: MIT
*/

#include "ecofamily.h"

namespace EcoFamily {

namespace {

struct Entry {
    Id id;
    const char *key;
    const char *name;
    double solarFactor;
    double carFactor;
    double dcOutFactor;
    double batteryVolFactor;
    const char *ports;
};

// Factors come from the community integration's sensor entity classes:
//   InWattsSolarSensorEntity / OutWattsDcSensorEntity divide by 10,
//   MilliVoltSensorEntity divides by 1000, VoltSensorEntity does not.
const Entry table[] = {
    {Id::Delta2, "delta2", "DELTA 2", 1.0, 0.1, 0.1, 0.001, "solar acIn car usbc acOut usbA"},
    {Id::Delta2Max, "delta2max", "DELTA 2 Max", 1.0, 0.1, 0.1, 0.001, "solar acIn car usbc acOut usbA xt150 wireless"},
    {Id::Delta3, "delta3", "DELTA 3", 1.0, 1.0, 0.1, 1.0, "solar acIn car usbc acOut usbA"},
    {Id::Delta3Plus, "delta3plus", "DELTA 3 Plus", 1.0, 1.0, 0.1, 1.0, "solar acIn car usbc acOut usbA"},
    {Id::Delta3MaxPlus, "delta3maxplus", "DELTA 3 Max Plus", 1.0, 1.0, 0.1, 1.0, "solar acIn car usbc acOut usbA"},
    {Id::Delta3_1500, "delta31500", "DELTA 3 1500", 1.0, 0.1, 0.1, 0.001, "solar acIn car usbc acOut usbA"},
    {Id::DeltaMax, "deltamax", "DELTA Max", 0.1, 0.1, 0.1, 0.001, "solar acIn car usbc acOut usbA xt150"},
    {Id::DeltaMini, "deltamini", "DELTA Mini", 0.1, 0.1, 0.1, 0.001, "solar acIn car usbc acOut usbA"},
    {Id::DeltaPro, "deltapro", "DELTA Pro", 0.1, 0.1, 0.1, 0.001, "solar acIn car usbc acOut usbA xt150"},
    {Id::DeltaPro3, "deltapro3", "DELTA Pro 3", 1.0, 1.0, 0.1, 1.0, "solar acIn car usbc acOut usbA"},
    {Id::DeltaProUltra, "deltaproultra", "DELTA Pro Ultra", 1.0, 1.0, 0.1, 1.0, "solar acIn car usbc acOut usbA"},
    {Id::River2, "river2", "RIVER 2", 1.0, 1.0, 0.1, 1.0, "solar acIn car usbc acOut usbA"},
    {Id::River2Max, "river2max", "RIVER 2 Max", 1.0, 1.0, 0.1, 1.0, "solar acIn car usbc acOut usbA"},
    {Id::River2Pro, "river2pro", "RIVER 2 Pro", 1.0, 1.0, 0.1, 1.0, "solar acIn car usbc acOut usbA"},
    {Id::River3, "river3", "RIVER 3", 1.0, 1.0, 0.1, 1.0, "solar acIn car usbc acOut usbA"},
    {Id::River3Plus, "river3plus", "RIVER 3 Plus", 1.0, 1.0, 0.1, 1.0, "solar acIn car usbc acOut usbA"},
    {Id::RiverMax, "rivermax", "RIVER Max", 1.0, 1.0, 0.1, 0.001, "solar acIn car usbc acOut usbA"},
    {Id::RiverPro, "riverpro", "RIVER Pro", 1.0, 1.0, 0.1, 0.001, "solar acIn car usbc acOut usbA"},
    {Id::RiverMini, "rivermini", "RIVER Mini", 1.0, 1.0, 0.1, 1.0, "solar acIn acOut"},
};

QString normalizedName(const QString &value)
{
    QString out;
    out.reserve(value.size());
    bool space = false;
    for (const QChar c : value) {
        if (c.isLetterOrNumber()) {
            out.append(c.toUpper());
            space = false;
        } else if (!space) {
            out.append(QLatin1Char(' '));
            space = true;
        }
    }
    return out.trimmed();
}

Id fromName(const QString &productName)
{
    const QString wanted = normalizedName(productName);
    if (wanted.isEmpty()) {
        return Id::Unknown;
    }

    // Exact match first, so "DELTA 2" cannot swallow "DELTA 2 Max".
    for (const Entry &entry : table) {
        if (wanted == normalizedName(QString::fromLatin1(entry.name))) {
            return entry.id;
        }
    }

    // Then the longest contained name, so "DELTA Pro Ultra X" resolves to
    // "DELTA Pro Ultra" and "EcoFlow DELTA 2 Max" resolves to "DELTA 2 Max".
    const Entry *best = nullptr;
    int bestLength = 0;
    for (const Entry &entry : table) {
        const QString candidate = normalizedName(QString::fromLatin1(entry.name));
        if (candidate.size() > bestLength && wanted.contains(candidate)) {
            best = &entry;
            bestLength = candidate.size();
        }
    }
    return best ? best->id : Id::Unknown;
}

bool has(const QVariantMap &raw, const char *key)
{
    return raw.contains(QLatin1String(key));
}

Id fromShape(const QVariantMap &raw)
{
    // DELTA Pro Ultra (the inverter model) exposes only the hs_yj751_* block.
    // DELTA Pro Ultra X speaks the DELTA Pro 3 dialect and adds cms_batt_vol +
    // pow_get_ac.
    if (has(raw, "hs_yj751_pd_appshow_addr.soc")
        || has(raw, "hs_yj751_pd_bp_addr.bpInfo.0.bpSoc")
        || (has(raw, "cms_batt_vol") && has(raw, "pow_get_ac"))) {
        return Id::DeltaProUltra;
    }

    // Flat snake_case: DELTA 3 / RIVER 3 / DELTA 3 Plus use bms_batt_*.
    if (has(raw, "bms_batt_soc") || has(raw, "pow_in_sum_w")) {
        if (has(raw, "plug_in_info_ac_in_vol") || has(raw, "all_err_code")) {
            return Id::River3;
        }
        return Id::Delta3;
    }

    // Flat camelCase: DELTA Pro 3 and DELTA 3 Max Plus.
    if (has(raw, "cmsBattSoc") || has(raw, "powGetAcIn")) {
        return has(raw, "powGetPv2") ? Id::Delta3MaxPlus : Id::DeltaPro3;
    }

    // Legacy bms_bmsStatus.*: DELTA 2 family, RIVER 2 family and DELTA 3 1500.
    if (has(raw, "bms_bmsStatus.soc") || has(raw, "bms_bmsStatus.vol")) {
        if (has(raw, "bms_slave.soc") || has(raw, "bms_slave_bmsSlaveStatus_1.soc")) {
            return Id::Delta3_1500;
        }
        if (has(raw, "pd.typecChaWatts") || has(raw, "mppt.chgType")) {
            return Id::River2;
        }
        if (has(raw, "mppt.pv2InWatts")) {
            return Id::Delta2Max;
        }
        return Id::Delta2;
    }

    // RIVER Mini reports only the inverter block.
    if (has(raw, "inv.soc")) {
        return Id::RiverMini;
    }

    // Legacy bmsMaster.*: DELTA Max/Mini/Pro use 0.1 solar; RIVER Max/Pro do
    // not report mppt.inWatts at all.
    if (has(raw, "bmsMaster.soc") || has(raw, "bmsMaster.vol")) {
        if (has(raw, "mppt.inWatts") || has(raw, "mppt.carOutWatts") || has(raw, "mppt.dcdc12vWatts")) {
            return has(raw, "bmsSlave2.soc") ? Id::DeltaPro : Id::DeltaMax;
        }
        if (has(raw, "bmsSlave2.soc")) {
            return Id::DeltaPro;
        }
        if (has(raw, "bmsSlave1.soc")) {
            return Id::RiverMax;
        }
        return Id::DeltaMini;
    }

    return Id::Unknown;
}

} // namespace

Id detect(const QString &productName, const QVariantMap &raw)
{
    const Id byName = fromName(productName);
    return byName == Id::Unknown ? fromShape(raw) : byName;
}

Profile profile(Id id)
{
    for (const Entry &entry : table) {
        if (entry.id == id) {
            Profile p;
            p.id = entry.id;
            p.key = entry.key;
            p.name = entry.name;
            p.solarFactor = entry.solarFactor;
            p.carFactor = entry.carFactor;
            p.dcOutFactor = entry.dcOutFactor;
            p.batteryVolFactor = entry.batteryVolFactor;
            p.ports = entry.ports;
            return p;
        }
    }

    // Unknown keeps the factors the engine shipped before family detection and
    // advertises every port, so an unrecognised device shows all rows.
    Profile p;
    p.id = Id::Unknown;
    p.key = "unknown";
    p.name = "";
    p.solarFactor = 1.0;
    p.carFactor = 0.1;
    p.dcOutFactor = 0.1;
    p.batteryVolFactor = 0.001;
    p.ports = "solar acIn car usbc acOut usbA xt150 wireless";
    return p;
}

QString name(Id id)
{
    return QString::fromLatin1(profile(id).name);
}

QStringList ports(Id id)
{
    return QString::fromLatin1(profile(id).ports).split(QLatin1Char(' '), Qt::SkipEmptyParts);
}

QString provenance(const QString &productName, const QVariantMap &raw)
{
    const Id byName = fromName(productName);
    if (byName != Id::Unknown) {
        return QStringLiteral("name");
    }
    return fromShape(raw) == Id::Unknown ? QStringLiteral("unknown") : QStringLiteral("shape");
}

} // namespace EcoFamily
```

**Inputs / Outputs:** `detect` takes a product name and the raw map; returns an `Id`.
**State:** none.
**Side effects:** none.
**Error handling:** every branch returns a value; `Unknown` is the terminal fallback.
**Dependencies:** Step 1.
**Do:** keep `table` in sync with the 19 families in the requirements.
**Do NOT:** add a `default:`-style silent fallback inside `fromShape` that returns a specific family for unrecognised keys.
**Verification:** `cmake --build build --target ecoflow` compiles `ecofamily.cpp` after Step 3 adds it to the target.

### Step 3 — Wire the module into the build and the contract header

**Files:** `engine/CMakeLists.txt`, `engine/ecomodel.h`, `tools/CMakeLists.txt`, `tests/CMakeLists.txt`
**Target:** build targets and the `normalize` declaration
**Purpose:** Make `ecofamily.cpp` compile into every target that already compiles `ecomodel.cpp`, and let callers pass a product name.

**Implementation:**

1. In `engine/CMakeLists.txt`, add the two files to the `ecoflow` target list:

```cmake
add_library(ecoflow MODULE
    ecoflowengine.cpp
    ecoflowengine.h
    ecoclient.cpp
    ecoclient.h
    ecosign.cpp
    ecosign.h
    ecomodel.cpp
    ecomodel.h
    ecofamily.cpp
    ecofamily.h)
```

2. In `tools/CMakeLists.txt`, add `../engine/ecofamily.cpp`:

```cmake
add_executable(ecoflowprobe
    ecoflowprobe.cpp
    ../engine/ecosign.cpp
    ../engine/ecoclient.cpp
    ../engine/ecomodel.cpp
    ../engine/ecofamily.cpp)
```

3. In `tests/CMakeLists.txt`, add `../engine/ecofamily.cpp` to `model_test` and `source_test`:

```cmake
qt6_add_executable(model_test
    model_test.cpp
    ../engine/ecomodel.cpp
    ../engine/ecofamily.cpp)
```

```cmake
qt6_add_executable(source_test
    source_test.cpp
    ../engine/ecoflowengine.cpp
    ../engine/ecoflowengine.h
    ../engine/ecoclient.cpp
    ../engine/ecosign.cpp
    ../engine/ecomodel.cpp
    ../engine/ecofamily.cpp)
```

4. In `engine/ecomodel.h`, replace the `normalize` declaration with:

```cpp
QVariantMap normalize(const QVariantMap &raw,
                      const QString &sn,
                      const QString &deviceName,
                      int productType,
                      int model,
                      bool online,
                      const QString &productName = QString());
```

5. In `engine/ecomodel.cpp`, give the `normalize` **definition** the same 7th parameter, marked `Q_UNUSED(productName)`, exactly matching the header. A defaulted parameter declared in the header without a matching definition creates a second overload with no body, and `ecoflowprobe`, `model_test` and `source_test` fail to link with `undefined reference to EcoModel::normalize(…, QString const&)`. Only the `ecoflow` MODULE links, so `--target ecoflow` alone hides the break.

6. In the contract comment at the top of `engine/ecomodel.h`, change the `identity` line to:

```
 * identity   online (bool), sn, deviceName, productType (int), model (int),
 *            family (human name, empty when unknown),
 *            familySource ("name" | "shape" | "unknown": how `family` was
 *            identified; port rows are hidden only on "name"),
 *            ports (QStringList of solar/acIn/car/usbc/acOut/usbA/xt150/wireless)
```

and the `power` line to include the new channels:

```
 * power      inW, outW (device totals), acInW, acOutW, solarW (PV total),
 *            carW, typec1W, typec2W, typec3W, usb1W, usb2W, usb3W,
 *            wirelessW, xt150W1, xt150W2
```

**Inputs / Outputs:** build-only plus the defaulted parameter.
**State:** none.
**Side effects:** none.
**Error handling:** none.
**Dependencies:** Steps 1–2.
**Do:** add the new files to all three CMake targets that compile `ecomodel.cpp`.
**Do NOT:** add a new library target or change `PLASMOID_ID`.
**Verification:** `cmake -B build` configures without errors, `cmake --build build` succeeds for every target, and `ctest --test-dir build` stays 4/4 — the module is compiled and the declaration/definition pair is complete.

### Step 4 — Rewrite `normalize` around the family profile

**Files:** `engine/ecomodel.cpp`
**Target:** `EcoModel::normalize` (currently lines 45–250)
**Purpose:** Detect the family once, then use its factors and aliases for every value.

**Implementation:** add `#include "ecofamily.h"` next to the existing includes, then replace `normalize` **from its signature line** (the `QVariantMap normalize(` line) through the closing `}` before `normalizeDevice` with the code in Step 5, so the definition carries the same 7th parameter the header declares. The replacement must keep `pick` and `normalizeDevice` untouched.

**Inputs / Outputs:** raw quota map + identity → normalized map.
**State:** none.
**Side effects:** none.
**Error handling:** missing keys stay `-1`/`false`; `detect` never throws.
**Dependencies:** Steps 1–3.
**Do:** use `profile.solarFactor` only for `mppt.inWatts` / `mppt.pv2InWatts`, `profile.carFactor` only for `pd.carWatts`, `profile.dcOutFactor` only for `mppt.carOutWatts` / `mppt.dcdc12vWatts`, and `profile.batteryVolFactor` only for `bms_bmsStatus.vol`.
**Do NOT:** apply a family factor to a flat `powGet*` / `pow_get_*` key; those are always watts.
**Verification:** after Step 5, `cmake --build build --target ecoflow` succeeds.

### Step 5 — The complete `normalize` body

**Files:** `engine/ecomodel.cpp`
**Target:** `EcoModel::normalize`
**Purpose:** The exact replacement code.

**Implementation:** replace the old function body with exactly this code. It starts at `QVariantMap normalize(...)` and ends before `QVariantMap normalizeDevice(...)`.

```cpp
QVariantMap normalize(const QVariantMap &raw,
                      const QString &sn,
                      const QString &deviceName,
                      int productType,
                      int model,
                      bool online,
                      const QString &productName)
{
    const EcoFamily::Id family = EcoFamily::detect(productName, raw);
    const EcoFamily::Profile profile = EcoFamily::profile(family);

    QVariantMap d;
    d[QStringLiteral("online")] = online;
    d[QStringLiteral("sn")] = sn;
    d[QStringLiteral("deviceName")] = deviceName;
    d[QStringLiteral("productType")] = productType;
    d[QStringLiteral("model")] = model;
    d[QStringLiteral("family")] = EcoFamily::name(family);
    d[QStringLiteral("familySource")] = EcoFamily::provenance(productName, raw);
    d[QStringLiteral("ports")] = EcoFamily::ports(family);
    d[QStringLiteral("lastSeen")] = QDateTime::currentMSecsSinceEpoch();

    // Battery. f32 variants carry the decimal the LCD shows; integer soc is the
    // headline number.
    const double socExact = pick(raw, {
        "bms_bmsStatus.f32ShowSoc", "bmsMaster.f32ShowSoc",
        "bms_batt_soc", "cmsBattSoc", "cms_batt_soc", "ems.f32LcdShowSoc"}, 1.0, -1);
    const double soc = pick(raw, {
        "bms_bmsStatus.soc", "bmsMaster.soc",
        "bms_batt_soc", "cmsBattSoc", "cms_batt_soc", "inv.soc",
        "hs_yj751_pd_appshow_addr.soc",
        "bms_emsStatus.lcdShowSoc", "ems.lcdShowSoc", "pd.soc"}, 1.0, -1);
    d[QStringLiteral("soc")] = soc >= 0 ? int(qRound(soc)) : -1;
    d[QStringLiteral("socExact")] = socExact;

    d[QStringLiteral("soh")] = int(qRound(pick(raw, {
        "bms_bmsStatus.soh", "bmsMaster.soh",
        "bms_batt_soh", "cmsBattSoh", "cms_batt_soh", "bms_bmsInfo.soh"}, 1.0, -1)));
    d[QStringLiteral("cycles")] = int(qRound(pick(raw, {
        "bms_bmsStatus.cycles", "bmsMaster.cycles",
        "bmsCycles", "inv.cycles", "bms_bmsInfo.bsmCycles"}, 1.0, -1)));

    // Capacity: mAh × V → Wh. Families disagree on the battery-voltage unit, so
    // bms_bmsStatus.vol uses the profile factor and the flat keys are volts.
    double volV = pick(raw, {"bms_bmsStatus.vol"}, profile.batteryVolFactor, -1);
    if (volV < 0) {
        volV = pick(raw, {"bmsMaster.vol"}, 0.001, -1);
    }
    if (volV < 0) {
        volV = pick(raw, {"bms_batt_vol", "cms_batt_vol", "bmsBattVol"}, 1.0, -1);
    }
    if (volV < 0) {
        volV = pick(raw, {"ems.paraVolMax"}, 0.001, -1);
    }
    const double remainMah = pick(raw, {
        "bms_bmsStatus.remainCap", "bmsMaster.remainCap",
        "bms_remain_cap", "bmsRemainCapMah"}, 1.0, -1);
    const double fullMah = pick(raw, {
        "bms_bmsStatus.fullCap", "bmsMaster.fullCap",
        "bms_full_cap", "bmsFullCapMah", "bmsDesignCap"}, 1.0, -1);
    // Derived energy is mAh × V ÷ 1000, so a wrong battery-voltage factor is a
    // 1000× error, and requirement 8 says an unverified family must degrade to
    // `—` rather than to a wrong number. A fully expanded DELTA Pro Ultra system
    // is documented at 102.4 kWh, which is the largest legitimate reading, so a
    // product outside [0, 120 kWh] is a unit mismatch and is reported as
    // unmeasured. Presence decides, not the value: a reported 0 stays 0.
    constexpr double kMaxEnergyWh = 120000.0;
    const double energyWhRaw = (volV > 0 && remainMah >= 0) ? remainMah * volV / 1000.0 : -1;
    const double capacityWhRaw = (volV > 0 && fullMah >= 0) ? fullMah * volV / 1000.0 : -1;
    d[QStringLiteral("energyWh")] =
        (energyWhRaw >= 0 && energyWhRaw <= kMaxEnergyWh) ? qRound(energyWhRaw) : -1;
    d[QStringLiteral("capacityWh")] =
        (capacityWhRaw >= 0 && capacityWhRaw <= kMaxEnergyWh) ? qRound(capacityWhRaw) : -1;

    // Time, minutes as reported by the EMS.
    d[QStringLiteral("timeToFullMin")] = int(qRound(pick(raw, {
        "bms_emsStatus.chgRemainTime", "ems.chgRemainTime", "cmsChgRemTime",
        "bms_chg_rem_time", "cms_chg_rem_time", "bmsChgRemTime"}, 1.0, -1)));
    d[QStringLiteral("timeToEmptyMin")] = int(qRound(pick(raw, {
        "bms_emsStatus.dsgRemainTime", "ems.dsgRemainTime", "cmsDsgRemTime",
        "bms_dsg_rem_time", "cms_dsg_rem_time", "bmsDsgRemTime"}, 1.0, -1)));

    // Power. Device totals and flat pow* channels are raw watts. DELTA Pro
    // Ultra keeps its totals inside the hs_yj751_pd_appshow_addr block.
    d[QStringLiteral("inW")] = qRound(pick(raw, {
        "pd.wattsInSum", "powInSumW", "pow_in_sum_w",
        "hs_yj751_pd_appshow_addr.wattsInSum"}, 1.0, -1));
    d[QStringLiteral("outW")] = qRound(pick(raw, {
        "pd.wattsOutSum", "powOutSumW", "pow_out_sum_w",
        "hs_yj751_pd_appshow_addr.wattsOutSum"}, 1.0, -1));
    d[QStringLiteral("acInW")] = qRound(pick(raw, {
        "pd.invInWatts", "inv.inputWatts", "powGetAcIn", "pow_get_ac_in",
        "hs_yj751_pd_appshow_addr.inAcC20Pwr"}, 1.0, -1));

    // AC output: the flat families report a total; the DELTA Pro Ultra splits
    // its AC output across six branch ports, and a split-phase DELTA Pro 3 /
    // DELTA 3 Max Plus reports its LV and HV outputs separately. Branch keys
    // are summed, never first-matched: picking one of two halves would show
    // roughly half the real 240 V output.
    double acOutW = pick(raw, {
        "pd.invOutWatts", "inv.outputWatts",
        "powGetAc", "pow_get_ac", "pow_get_ac_out"}, 1.0, -1);
    if (acOutW < 0) {
        double splitSum = 0;
        bool anySplit = false;
        for (const char *key : {"powGetAcLvOut", "powGetAcHvOut",
                                "pow_get_ac_lv_out", "pow_get_ac_hv_out"}) {
            const double v = firstValue(raw, {key});
            if (!std::isnan(v)) {
                splitSum += v;
                anySplit = true;
            }
        }
        if (anySplit) {
            acOutW = splitSum;
        }
    }
    if (acOutW < 0) {
        double branchSum = 0;
        bool anyBranch = false;
        for (const char *key : {"hs_yj751_pd_appshow_addr.outAcL11Pwr",
                                "hs_yj751_pd_appshow_addr.outAcL12Pwr",
                                "hs_yj751_pd_appshow_addr.outAcL21Pwr",
                                "hs_yj751_pd_appshow_addr.outAcL22Pwr",
                                "hs_yj751_pd_appshow_addr.outAcL14Pwr",
                                "hs_yj751_pd_appshow_addr.outAcTtPwr"}) {
            const double v = firstValue(raw, {key});
            if (!std::isnan(v)) {
                branchSum += v;
                anyBranch = true;
            }
        }
        if (anyBranch) {
            acOutW = branchSum;
        }
    }
    d[QStringLiteral("acOutW")] = qRound(acOutW);

    // Solar: legacy families report one or two MPPT inputs; the flat families
    // report powGetPv/powGetPv2 or powGetPvH/powGetPvL; DELTA Pro Ultra reports
    // an HV/LV pair; RIVER Max/Pro/Mini report a DC voltage × current pair.
    // Only mppt.inWatts carries a family-dependent factor.
    const double mppt1 = pick(raw, {"mppt.inWatts"}, profile.solarFactor, -1);
    const double mppt2 = pick(raw, {"mppt.pv2InWatts"}, profile.solarFactor, -1);
    const double pvH = pick(raw, {"powGetPvH"}, 1.0, -1);
    const double pvL = pick(raw, {"powGetPvL"}, 1.0, -1);
    const double pv = pick(raw, {"powGetPv", "pow_get_pv"}, 1.0, -1);
    const double pv2 = pick(raw, {"powGetPv2", "pow_get_pv2"}, 1.0, -1);
    const double hv = pick(raw, {"hs_yj751_pd_appshow_addr.inHvMpptPwr"}, 1.0, -1);
    const double lv = pick(raw, {"hs_yj751_pd_appshow_addr.inLvMpptPwr"}, 1.0, -1);

    const double dcInVolRaw = firstValue(raw, {"inv.dcInVol"});
    const double dcInAmpRaw = firstValue(raw, {"inv.dcInAmp"});
    // A reported 0 V / 0 A pair is a real reading of "no solar attached", so
    // presence decides, not the value: -1 only when a key is absent.
    const double dcInSolar = (!std::isnan(dcInVolRaw) && !std::isnan(dcInAmpRaw))
        ? (dcInVolRaw * 0.001) * (dcInAmpRaw * 0.001)
        : -1;

    const double mpptSum = (mppt1 < 0 ? 0.0 : mppt1) + (mppt2 < 0 ? 0.0 : mppt2);
    const double pvSum = (pvH < 0 ? 0.0 : pvH) + (pvL < 0 ? 0.0 : pvL)
        + (pv < 0 ? 0.0 : pv) + (pv2 < 0 ? 0.0 : pv2)
        + (hv < 0 ? 0.0 : hv) + (lv < 0 ? 0.0 : lv);
    const bool hasPv = pvH >= 0 || pvL >= 0 || pv >= 0 || pv2 >= 0 || hv >= 0 || lv >= 0;
    d[QStringLiteral("solarW")] = (mppt1 >= 0 || mppt2 >= 0)
        ? qRound(mpptSum)
        : (hasPv ? qRound(pvSum) : (dcInSolar >= 0 ? qRound(dcInSolar) : -1));

    // Car / 12 V DC output. pd.carWatts is the only family-dependent one.
    double carW = pick(raw, {"pd.carWatts"}, profile.carFactor, -1);
    if (carW < 0) {
        carW = pick(raw, {"mppt.carOutWatts", "mppt.dcdc12vWatts"}, profile.dcOutFactor, -1);
    }
    if (carW < 0) {
        carW = pick(raw, {"powGet12v", "powGet24v", "pow_get_12v"}, 1.0, -1);
    }
    if (carW < 0) {
        // `hs_yj751_pd_appshow_addr.outAdsPwr` is watts (DELTA Pro Ultra);
        // legacy `mppt.outWatts` is deciwatts, so the two need separate factors.
        carW = pick(raw, {"hs_yj751_pd_appshow_addr.outAdsPwr"}, 1.0, -1);
    }
    if (carW < 0) {
        carW = pick(raw, {"mppt.outWatts"}, profile.dcOutFactor, -1);
    }
    d[QStringLiteral("carW")] = qRound(carW);

    d[QStringLiteral("typec1W")] = qRound(pick(raw, {
        "pd.typec1Watts", "pd.typecWatts", "powGetTypec1", "pow_get_typec1",
        "hs_yj751_pd_appshow_addr.outTypec1Pwr"}, 1.0, -1));
    d[QStringLiteral("typec2W")] = qRound(pick(raw, {
        "pd.typec2Watts", "powGetTypec2", "pow_get_typec2",
        "hs_yj751_pd_appshow_addr.outTypec2Pwr"}, 1.0, -1));
    d[QStringLiteral("typec3W")] = qRound(pick(raw, {
        "powGetTypec3", "pow_get_typec3"}, 1.0, -1));
    d[QStringLiteral("usb1W")] = qRound(pick(raw, {
        "pd.usb1Watts", "pd.qcUsb1Watts", "powGetQcusb1", "pow_get_qcusb1",
        "hs_yj751_pd_appshow_addr.outUsb1Pwr"}, 1.0, -1));
    d[QStringLiteral("usb2W")] = qRound(pick(raw, {
        "pd.usb2Watts", "pd.qcUsb2Watts", "powGetQcusb2", "pow_get_qcusb2",
        "hs_yj751_pd_appshow_addr.outUsb2Pwr"}, 1.0, -1));
    d[QStringLiteral("usb3W")] = qRound(pick(raw, {
        "pd.usb3Watts", "powGetQcusb3", "pow_get_qcusb3"}, 1.0, -1));
    d[QStringLiteral("wirelessW")] = qRound(pick(raw, {
        "pd.wirelessWatts", "pd.wireWatts"}, 1.0, -1));
    d[QStringLiteral("xt150W1")] = qRound(pick(raw, {"pd.XT150Watts1"}, 1.0, -1));
    d[QStringLiteral("xt150W2")] = qRound(pick(raw, {"pd.XT150Watts2"}, 1.0, -1));

    // Grid. The legacy inverter block is millivolts/milliamps; the flat
    // families report volts directly.
    double acVol = pick(raw, {"inv.acInVol", "inv.invOutVol"}, 0.001, 0);
    if (acVol <= 0) {
        acVol = pick(raw, {"plug_in_info_ac_in_vol", "plug_in_info_ac_out_vol",
                           "hs_yj751_pd_backend_addr.inAcC20Vol"}, 1.0, 0);
    }
    double acAmp = pick(raw, {"inv.acInAmp", "inv.invOutAmp"}, 0.001, 0);
    if (acAmp <= 0) {
        acAmp = pick(raw, {"plug_in_info_ac_in_amp",
                           "hs_yj751_pd_backend_addr.inAcC20Amp"}, 1.0, 0);
    }
    d[QStringLiteral("acVol")] = acVol;
    d[QStringLiteral("acAmp")] = acAmp;
    d[QStringLiteral("acFreq")] = pick(raw, {
        "inv.acInFreq", "inv.invOutFreq", "ac_out_freq", "plugInInfoAcInFeq"}, 1.0, 0);

    // Health.
    double minCellV = pick(raw, {
        "bms_bmsStatus.minCellVol", "bmsMaster.minCellVol",
        "bms_min_cell_vol", "min_cell_vol"}, 0.001, -1);
    if (minCellV < 0) {
        minCellV = pick(raw, {"bmsMinCellVol"}, 1.0, -1);
    }
    double maxCellV = pick(raw, {
        "bms_bmsStatus.maxCellVol", "bmsMaster.maxCellVol",
        "bms_max_cell_vol", "max_cell_vol"}, 0.001, -1);
    if (maxCellV < 0) {
        maxCellV = pick(raw, {"bmsMaxCellVol"}, 1.0, -1);
    }
    d[QStringLiteral("minCellV")] = minCellV;
    d[QStringLiteral("maxCellV")] = maxCellV;
    d[QStringLiteral("maxVolDiffV")] = pick(raw, {
        "bms_bmsStatus.maxVolDiff", "bmsMaster.maxVolDiff", "max_vol_diff"}, 0.001, -1);
    d[QStringLiteral("minCellT")] = pick(raw, {
        "bms_bmsStatus.minCellTemp", "bmsMaster.minCellTemp",
        "bms_min_cell_temp", "bmsMinCellTemp"}, 1.0, -1);
    d[QStringLiteral("maxCellT")] = pick(raw, {
        "bms_bmsStatus.maxCellTemp", "bmsMaster.maxCellTemp",
        "bms_max_cell_temp", "bmsMaxCellTemp"}, 1.0, -1);
    d[QStringLiteral("bmsT")] = pick(raw, {
        "bms_bmsStatus.temp", "bmsMaster.temp", "temp_pcs_dc"}, 1.0, -1);
    d[QStringLiteral("mosT")] = pick(raw, {
        "bms_bmsStatus.maxMosTemp", "bmsMaster.maxMosTemp",
        "bms_max_mos_temp", "bmsMaxMosTemp"}, 1.0, -1);
    d[QStringLiteral("mpptT")] = pick(raw, {
        "mppt.mpptTemp", "temp_pcs_ac"}, 1.0, -1);

    // Settings readback.
    d[QStringLiteral("maxChgSoc")] = int(qRound(pick(raw, {
        "bms_emsStatus.maxChargeSoc", "ems.maxChargeSoc",
        "cmsMaxChgSoc", "cms_max_chg_soc"}, 1.0, -1)));
    d[QStringLiteral("minDsgSoc")] = int(qRound(pick(raw, {
        "bms_emsStatus.minDsgSoc", "ems.minDsgSoc",
        "cmsMinDsgSoc", "cms_min_dsg_soc"}, 1.0, -1)));
    d[QStringLiteral("acOn")] = pick(raw, {"inv.cfgAcEnabled"}, 1.0, 0) > 0;
    d[QStringLiteral("xboost")] = pick(raw, {"inv.cfgAcXboost"}, 1.0, 0) > 0;
    d[QStringLiteral("standbyMin")] = int(qRound(pick(raw, {
        "inv.standbyMins", "inv.standbyMin", "pd.standbyMin", "devStandbyTime"}, 1.0, -1)));

    // Accumulated energy. Unreported totals are -1, so the lifetime row reads
    // `—` instead of `0.0 kWh`.
    d[QStringLiteral("chgWh")] = qRound(pick(raw, {
        "bms_bmsInfo.accuChgEnergy"}, 1.0, -1));
    d[QStringLiteral("dsgWh")] = qRound(pick(raw, {
        "bms_bmsInfo.accuDsgEnergy"}, 1.0, -1));

    // State: charging / discharging / idle.
    //
    // DELTA Pro 3 / DELTA 3 / RIVER 3 / DELTA Pro Ultra report a direction
    // field (camelCase cmsChgDsgState or snake_case cms_chg_dsg_state /
    // bms_chg_dsg_state); DELTA 2 / DELTA 2 Max / DELTA Max report
    // pd.chgDsgState. Both encodings are 0 = idle, 1 = discharging,
    // 2 = charging. The flat field wins when both are present.
    //
    // bms_emsStatus/ems.chgState is the charge stage (CC/CV/UPS), not a
    // direction: on a full pack it can read CC while the cable is plugged and
    // no current flows, so it is only used as a last resort together with
    // chgLinePlug. When no direction field exists, the physical truth decides:
    //
    //   1. the battery current (mA, negative = discharging),
    //   2. the device power totals (all inputs vs all outputs),
    //   3. the inverter pair (pd.invInWatts/pd.invOutWatts, then inv.*).
    const double cmsState = firstValue(raw, {
        "cmsChgDsgState", "cms_chg_dsg_state", "bms_chg_dsg_state", "bmsChgDsgState"});
    const double pdState = firstValue(raw, {"pd.chgDsgState"});
    QString state = QStringLiteral("idle");
    if (!std::isnan(cmsState)) {
        if (cmsState == 2) {
            state = QStringLiteral("charging");
        } else if (cmsState == 1) {
            state = QStringLiteral("discharging");
        }
    } else if (!std::isnan(pdState)) {
        if (pdState == 2) {
            state = QStringLiteral("charging");
        } else if (pdState == 1) {
            state = QStringLiteral("discharging");
        }
    } else {
        const double batteryMa = firstValue(raw, {"bms_bmsStatus.amp", "bmsMaster.amp"});
        double flatAmp = firstValue(raw, {"cms_batt_amp"});
        if (!std::isnan(flatAmp)) {
            flatAmp *= 1000.0; // cms_batt_amp is amperes
        }
        const double currentMa = std::isnan(batteryMa) ? flatAmp : batteryMa;
        const double totalIn = firstValue(raw, {
            "pd.wattsInSum", "powInSumW", "pow_in_sum_w",
            "hs_yj751_pd_appshow_addr.wattsInSum"});
        const double totalOut = firstValue(raw, {
            "pd.wattsOutSum", "powOutSumW", "pow_out_sum_w",
            "hs_yj751_pd_appshow_addr.wattsOutSum"});
        double invIn = firstValue(raw, {
            "pd.invInWatts", "inv.inputWatts", "powGetAcIn", "pow_get_ac_in",
            "hs_yj751_pd_appshow_addr.inAcC20Pwr"});
        double invOut = firstValue(raw, {
            "pd.invOutWatts", "inv.outputWatts", "powGetAc", "powGetAcLvOut",
            "pow_get_ac", "pow_get_ac_lv_out"});
        if (std::isnan(invIn) || std::isnan(invOut)) {
            // No inverter figures: fall back to the device totals.
            if (std::isnan(invIn)) {
                invIn = totalIn;
            }
            if (std::isnan(invOut)) {
                invOut = totalOut;
            }
        }
        const double plug = firstValue(raw, {
            "bms_emsStatus.chgLinePlug", "ems.chgLinePlug"});
        const double emsChgState = firstValue(raw, {
            "bms_emsStatus.chgState", "ems.chgState"});

        if (!std::isnan(currentMa) && currentMa <= -500) {
            state = QStringLiteral("discharging");
        } else if (!std::isnan(currentMa) && currentMa >= 500) {
            state = QStringLiteral("charging");
        } else if (!std::isnan(totalIn) && !std::isnan(totalOut)) {
            // Totals include solar and car input as well as AC, unlike the
            // inverter pair.
            if (totalOut > totalIn + 5) {
                state = QStringLiteral("discharging");
            } else if (totalIn > totalOut + 5) {
                state = QStringLiteral("charging");
            } else if (!std::isnan(plug) && plug != 0 && !std::isnan(emsChgState)
                && (emsChgState == 1 || emsChgState == 2)) {
                state = QStringLiteral("charging");
            }
        } else if (!std::isnan(invIn) && !std::isnan(invOut)) {
            if (invOut > invIn + 5) {
                state = QStringLiteral("discharging");
            } else if (invIn > invOut + 5) {
                state = QStringLiteral("charging");
            } else if (!std::isnan(plug) && plug != 0 && !std::isnan(emsChgState)
                && (emsChgState == 1 || emsChgState == 2)) {
                state = QStringLiteral("charging");
            }
        }
    }
    d[QStringLiteral("state")] = state;

    // Extra packs. bms_kitInfo.watts is the public-API array; the legacy and
    // flat families expose one dotted block per pack instead.
    QVariantList packs;
    const QVariant kitVar = raw.value(QLatin1String("bms_kitInfo.watts"));
    QVariantList kitList;
    if (kitVar.canConvert<QJsonArray>()) {
        for (const QJsonValue &v : qvariant_cast<QJsonArray>(kitVar)) {
            if (v.isObject()) {
                kitList.append(v.toObject().toVariantMap());
            }
        }
    } else {
        kitList = kitVar.toList();
    }
    for (const QVariant &item : kitList) {
        const QVariantMap kitMap = item.toMap();
        if (kitMap.isEmpty()) {
            continue;
        }
        QVariantMap pack;
        pack[QStringLiteral("soc")] = kitMap.value(QStringLiteral("soc")).toInt();
        pack[QStringLiteral("watts")] = kitMap.value(QStringLiteral("curPower")).toInt();
        pack[QStringLiteral("sn")] = kitMap.value(QStringLiteral("sn")).toString();
        pack[QStringLiteral("state")] = kitMap.value(QStringLiteral("appState")).toInt();
        packs.append(pack);
    }

    if (packs.isEmpty()) {
        const auto number = [&raw](const QString &key) -> double {
            bool ok = false;
            const double value = raw.value(key).toDouble(&ok);
            return ok ? value : std::nan("1");
        };
        const auto addPack = [&](const QString &socKey,
                                 const QString &wattsKey,
                                 const QString &snKey) {
            const double soc = number(socKey);
            if (std::isnan(soc)) {
                return;
            }
            QVariantMap pack;
            pack[QStringLiteral("soc")] = int(qRound(soc));
            const double watts = number(wattsKey);
            pack[QStringLiteral("watts")] = std::isnan(watts) ? -1 : int(qRound(watts));
            pack[QStringLiteral("sn")] = snKey.isEmpty()
                ? QString()
                : raw.value(snKey).toString();
            pack[QStringLiteral("state")] = -1;
            packs.append(pack);
        };

        // DELTA 3 1500 single slave.
        addPack(QStringLiteral("bms_slave.soc"),
                QStringLiteral("bms_slave.outputWatts"), QString());

        // DELTA 2 Max / DELTA Max / DELTA Pro / RIVER Max / RIVER Pro.
        for (int i = 1; i <= 2; ++i) {
            const QString master = QStringLiteral("bmsSlave%1.").arg(i);
            addPack(master + QStringLiteral("soc"),
                    master + QStringLiteral("outputWatts"), QString());
            const QString max = QStringLiteral("bms_slave_bmsSlaveStatus_%1.").arg(i);
            addPack(max + QStringLiteral("soc"),
                    max + QStringLiteral("outputWatts"), QString());
        }

        // DELTA Pro Ultra per-slot summary.
        for (int i = 0; i < 5; ++i) {
            const QString base = QStringLiteral("hs_yj751_pd_bp_addr.bpInfo.%1.").arg(i);
            const double soc = number(base + QStringLiteral("bpSoc"));
            if (std::isnan(soc)) {
                continue;
            }
            QVariantMap pack;
            pack[QStringLiteral("soc")] = int(qRound(soc));
            const double watts = number(base + QStringLiteral("bpPwr"));
            pack[QStringLiteral("watts")] = std::isnan(watts) ? -1 : int(qRound(watts));
            pack[QStringLiteral("sn")] = QString();
            pack[QStringLiteral("state")] = -1;
            packs.append(pack);
        }
    }

    d[QStringLiteral("packs")] = packs;
    int packCount = packs.size();
    if (packCount == 0) {
        packCount = int(pick(raw, {"bms_kitInfo.kitNum"}, 1.0, 0));
    }
    if (packCount == 0) {
        const double bpNum = raw.value(
            QLatin1String("hs_yj751_pd_appshow_addr.bpNum")).toDouble();
        if (bpNum > 0) {
            packCount = int(qRound(bpNum));
        }
    }
    d[QStringLiteral("packCount")] = packCount;
    d[QStringLiteral("error")] = QString();
    return d;
}
```

### Step 6 — Resolve the model once per device source

**Files:** `engine/ecoflowengine.h`, `engine/ecoflowengine.cpp`, `tools/ecoflowprobe.cpp`
**Target:** `Eco::Source`, `ecoflowprobe` main
**Purpose:** Give `normalize` the real product name without delaying or breaking telemetry.

**Implementation:**

1. In `engine/ecoflowengine.h`, change the private `get` declaration to:

```cpp
    void get(const QUrl &url,
             const QVector<QPair<QString, QString>> &query,
             std::function<void(const QJsonObject &)> onReply,
             bool reportErrors = true);
```

2. Add these private members/methods next to the existing ones:

```cpp
    void fetchProductName();
```

and, after `QString m_sn;`:

```cpp
    QString m_productName;
    bool m_identityResolved = false;
```

3. In `engine/ecoflowengine.cpp`, replace the `get` definition with:

```cpp
void Source::get(const QUrl &url,
                 const QVector<QPair<QString, QString>> &query,
                 std::function<void(const QJsonObject &)> onReply,
                 bool reportErrors)
{
    if (m_accessKey.isEmpty() || m_secretKey.isEmpty()) {
        if (reportErrors) {
            QVariantMap d;
            d[QStringLiteral("error")] = QStringLiteral("access key and secret key are not configured");
            publish(d);
        }
        return;
    }

    QNetworkReply *reply = m_nam->get(EcoClient::signedGet(m_accessKey, m_secretKey, url, query));
    connect(reply, &QNetworkReply::finished, this, [this, reply, onReply, reportErrors] {
        reply->deleteLater();
        if (reply->error() != QNetworkReply::NoError) {
            if (reportErrors) {
                QVariantMap d;
                d[QStringLiteral("error")] = QStringLiteral("network: %1").arg(reply->errorString());
                d[QStringLiteral("online")] = false;
                publish(d);
            }
            return;
        }
        const QJsonDocument doc = QJsonDocument::fromJson(reply->readAll());
        if (!doc.isObject()) {
            if (reportErrors) {
                QVariantMap d;
                d[QStringLiteral("error")] = QStringLiteral("unparsable reply");
                publish(d);
            }
            return;
        }
        onReply(doc.object());
    });
}

void Source::fetchProductName()
{
    get(EcoClient::listUrl(m_host), {}, [this](const QJsonObject &root) {
        for (const QJsonValue &v : EcoClient::deviceList(root)) {
            const QJsonObject device = v.toObject();
            if (device.value(QStringLiteral("sn")).toString().compare(m_sn, Qt::CaseInsensitive) == 0) {
                m_productName = device.value(QStringLiteral("productName")).toString();
                // A device whose productName is empty still stops the retries;
                // key-shape detection covers it from then on.
                m_identityResolved = true;
                return;
            }
        }
    }, false);
}
```

4. In `Source::poll`, inside `case Mode::Device:`, immediately after the empty-SN check and before building `query`, add:

```cpp
        if (!m_identityResolved) {
            fetchProductName();
        }
```

5. In the same `case`, change the quota publish to pass the cached name:

```cpp
            publish(EcoModel::normalize(EcoClient::quotaProperties(root), m_sn, QString(), 0, 0, true, m_productName));
```

6. In `Source::publishMock`, change the `normalize` call to pass the mock family:

```cpp
    QVariantMap d = EcoModel::normalize(mockRaw(m_mockStep), QStringLiteral("MOCK00000000"),
                                        QStringLiteral("EcoFlow DELTA 2 Max"), 81, 1, true,
                                        QStringLiteral("DELTA 2 Max"));
```

7. In `tools/ecoflowprobe.cpp`, add the option next to `snOption`:

```cpp
    QCommandLineOption productOption(QStringLiteral("product"),
        "Product name for family scaling (e.g. \"DELTA 2 Max\"); optional", QStringLiteral("name"));
```

add it to `parser.addOptions({...})`, read it after `host`:

```cpp
    const QString product = pickValue(parser, "product", "ECOFLOW_PRODUCT");
```

and change the normalization call to:

```cpp
    const QVariantMap d = EcoModel::normalize(raw, sn, QString(), 0, 0, true, product);
```

8. In the probe's text output, add family, provenance and port rows after `serial`:

```cpp
    printRow("family", d[QStringLiteral("family")].toString().isEmpty()
        ? QStringLiteral("(key shape)")
        : d[QStringLiteral("family")].toString());
    printRow("source", d[QStringLiteral("familySource")].toString());
    printRow("ports", d[QStringLiteral("ports")].toStringList().join(QLatin1Char(' ')));
```

`source` is how a support report tells a name-based family from a shape guess, and `ports` lets the manual port check run without `--json`.

**Inputs / Outputs:** identity is fetched from `/device/list`; the probe accepts an override.
**State:** `m_productName` and `m_identityResolved` are cached for the source lifetime.
**Side effects:** one extra signed GET per poll until the list lookup succeeds.
**Error handling:** the lookup is silent; quota errors are unchanged.
**Dependencies:** Steps 1–5.
**Do:** fire the list lookup only while `!m_identityResolved`, and match the serial with `Qt::CaseInsensitive` so a case-only difference cannot leave the source permanently unresolved.
**Do NOT:** publish from `fetchProductName`, or set `online: false` when the list lookup fails.
**Verification:** `cmake --build build --target ecoflow ecoflowprobe` succeeds.

### Step 7 — Add the family tests

**Files:** create `tests/family_test.cpp`, modify `tests/CMakeLists.txt`
**Target:** `EcoFamily`
**Purpose:** Pin every product name, every factor group and every port token list.

**Implementation:** create `tests/family_test.cpp` with exactly this content:

```cpp
/*
    SPDX-FileCopyrightText: 2026 Oleksandr Boichuk

    SPDX-License-Identifier: MIT
*/

#include "ecofamily.h"

#include <QtTest>

namespace {

QVariantMap withKeys(std::initializer_list<const char *> keys)
{
    QVariantMap raw;
    for (const char *key : keys) {
        raw.insert(QLatin1String(key), QStringLiteral("1"));
    }
    return raw;
}

} // namespace

class FamilyTest : public QObject
{
    Q_OBJECT

private Q_SLOTS:
    void detectsEveryProductName()
    {
        const QList<QPair<QString, EcoFamily::Id>> cases = {
            {QStringLiteral("DELTA 2"), EcoFamily::Id::Delta2},
            {QStringLiteral("DELTA 2 Max"), EcoFamily::Id::Delta2Max},
            {QStringLiteral("DELTA 3"), EcoFamily::Id::Delta3},
            {QStringLiteral("DELTA 3 Plus"), EcoFamily::Id::Delta3Plus},
            {QStringLiteral("DELTA 3 1500"), EcoFamily::Id::Delta3_1500},
            {QStringLiteral("DELTA 3 Max Plus"), EcoFamily::Id::Delta3MaxPlus},
            {QStringLiteral("DELTA Max"), EcoFamily::Id::DeltaMax},
            {QStringLiteral("DELTA Mini"), EcoFamily::Id::DeltaMini},
            {QStringLiteral("DELTA Pro"), EcoFamily::Id::DeltaPro},
            {QStringLiteral("DELTA Pro 3"), EcoFamily::Id::DeltaPro3},
            {QStringLiteral("DELTA Pro Ultra"), EcoFamily::Id::DeltaProUltra},
            {QStringLiteral("DELTA Pro Ultra X"), EcoFamily::Id::DeltaProUltra},
            {QStringLiteral("RIVER 2"), EcoFamily::Id::River2},
            {QStringLiteral("RIVER 2 Max"), EcoFamily::Id::River2Max},
            {QStringLiteral("RIVER 2 Pro"), EcoFamily::Id::River2Pro},
            {QStringLiteral("RIVER 3"), EcoFamily::Id::River3},
            {QStringLiteral("RIVER 3 Plus"), EcoFamily::Id::River3Plus},
            {QStringLiteral("RIVER Max"), EcoFamily::Id::RiverMax},
            {QStringLiteral("RIVER Pro"), EcoFamily::Id::RiverPro},
            {QStringLiteral("RIVER Mini"), EcoFamily::Id::RiverMini},
            {QStringLiteral("Delta Pro 3"), EcoFamily::Id::DeltaPro3},
            {QStringLiteral("EcoFlow DELTA 2 Max"), EcoFamily::Id::Delta2Max},
        };
        for (const auto &item : cases) {
            QCOMPARE(int(EcoFamily::detect(item.first, QVariantMap())), int(item.second));
        }
    }

    void nameMatchBeatsKeyShape()
    {
        const QVariantMap raw = withKeys({"bms_bmsStatus.soc", "mppt.pv2InWatts"});
        QCOMPARE(int(EcoFamily::detect(QStringLiteral("RIVER 2 Pro"), raw)),
                 int(EcoFamily::Id::River2Pro));
    }

    void keyShapeGroups()
    {
        const QList<QPair<QVariantMap, EcoFamily::Id>> cases = {
            {withKeys({"bms_bmsStatus.soc", "mppt.pv2InWatts"}), EcoFamily::Id::Delta2Max},
            {withKeys({"bms_bmsStatus.soc", "pd.typecChaWatts"}), EcoFamily::Id::River2},
            {withKeys({"bms_bmsStatus.soc", "bms_slave.soc"}), EcoFamily::Id::Delta3_1500},
            {withKeys({"bms_bmsStatus.soc", "bms_slave_bmsSlaveStatus_1.soc"}), EcoFamily::Id::Delta3_1500},
            {withKeys({"bmsMaster.soc", "mppt.inWatts", "bmsSlave2.soc"}), EcoFamily::Id::DeltaPro},
            {withKeys({"bmsMaster.soc", "mppt.inWatts"}), EcoFamily::Id::DeltaMax},
            {withKeys({"bmsMaster.soc", "bmsSlave1.soc"}), EcoFamily::Id::RiverMax},
            {withKeys({"bmsMaster.soc"}), EcoFamily::Id::DeltaMini},
            {withKeys({"bms_batt_soc", "pow_get_ac_in"}), EcoFamily::Id::Delta3},
            {withKeys({"bms_batt_soc", "plug_in_info_ac_in_vol"}), EcoFamily::Id::River3},
            {withKeys({"cmsBattSoc", "powGetAcIn"}), EcoFamily::Id::DeltaPro3},
            {withKeys({"cmsBattSoc", "powGetPv2"}), EcoFamily::Id::Delta3MaxPlus},
            {withKeys({"hs_yj751_pd_appshow_addr.soc"}), EcoFamily::Id::DeltaProUltra},
            {withKeys({"cms_batt_vol", "pow_get_ac"}), EcoFamily::Id::DeltaProUltra},
            {withKeys({"inv.soc"}), EcoFamily::Id::RiverMini},
            {QVariantMap(), EcoFamily::Id::Unknown},
        };
        for (const auto &item : cases) {
            QCOMPARE(int(EcoFamily::detect(QString(), item.first)), int(item.second));
        }
    }

    // The UI hides port rows only on a name-based identification, so the
    // provenance must say which of the three cases the device is in.
    void provenanceReportsTheIdentificationSource()
    {
        const QVariantMap shape = withKeys({"bms_bmsStatus.soc"});
        QCOMPARE(EcoFamily::provenance(QStringLiteral("DELTA 2 Max"), shape),
                 QStringLiteral("name"));
        QCOMPARE(EcoFamily::provenance(QString(), shape), QStringLiteral("shape"));
        QCOMPARE(EcoFamily::provenance(QStringLiteral("PowerStream 3"), shape),
                 QStringLiteral("shape"));
        QCOMPARE(EcoFamily::provenance(QString(), QVariantMap()), QStringLiteral("unknown"));
    }

    void profileFactors()
    {
        const EcoFamily::Profile delta2 = EcoFamily::profile(EcoFamily::Id::Delta2);
        QCOMPARE(delta2.solarFactor, 1.0);
        QCOMPARE(delta2.carFactor, 0.1);
        QCOMPARE(delta2.dcOutFactor, 0.1);
        QCOMPARE(delta2.batteryVolFactor, 0.001);

        QCOMPARE(EcoFamily::profile(EcoFamily::Id::DeltaMax).solarFactor, 0.1);

        const EcoFamily::Profile river2 = EcoFamily::profile(EcoFamily::Id::River2);
        QCOMPARE(river2.carFactor, 1.0);
        QCOMPARE(river2.batteryVolFactor, 1.0);

        const EcoFamily::Profile delta3 = EcoFamily::profile(EcoFamily::Id::Delta3);
        QCOMPARE(delta3.solarFactor, 1.0);
        QCOMPARE(delta3.batteryVolFactor, 1.0);
    }

    void portsPerFamily()
    {
        const QStringList max = EcoFamily::ports(EcoFamily::Id::Delta2Max);
        QVERIFY(max.contains(QStringLiteral("xt150")));
        QVERIFY(max.contains(QStringLiteral("wireless")));

        const QStringList river = EcoFamily::ports(EcoFamily::Id::River2);
        QVERIFY(river.contains(QStringLiteral("solar")));
        QVERIFY(!river.contains(QStringLiteral("xt150")));

        const QStringList mini = EcoFamily::ports(EcoFamily::Id::RiverMini);
        QCOMPARE(mini, QStringList({QStringLiteral("solar"), QStringLiteral("acIn"),
                                    QStringLiteral("acOut")}));
    }

    void unknownProfilePreservesLegacyFactors()
    {
        const EcoFamily::Profile unknown = EcoFamily::profile(EcoFamily::Id::Unknown);
        QCOMPARE(unknown.solarFactor, 1.0);
        QCOMPARE(unknown.carFactor, 0.1);
        QCOMPARE(unknown.dcOutFactor, 0.1);
        QCOMPARE(unknown.batteryVolFactor, 0.001);
        QCOMPARE(EcoFamily::name(EcoFamily::Id::Unknown), QString());
    }
};

QTEST_MAIN(FamilyTest)
#include "family_test.moc"
```

Then append the target to `tests/CMakeLists.txt`:

```cmake
qt6_add_executable(family_test
    family_test.cpp
    ../engine/ecofamily.cpp)
target_include_directories(family_test PRIVATE ../engine)
target_link_libraries(family_test PRIVATE Qt6::Core Qt6::Test)
add_test(NAME family_test COMMAND family_test)
```

**Inputs / Outputs:** table-driven, no network.
**State:** none.
**Side effects:** none.
**Error handling:** n/a.
**Dependencies:** Steps 1–2.
**Do:** keep the 19-row family table identical to the requirements, and keep all 22 name cases in `detectsEveryProductName` (the 19 families plus the `Delta Pro 3` and `EcoFlow DELTA 2 Max` spelling variants).
**Do NOT:** assert on `productType`/`model`; they are unused by detection.
**Verification:** `cmake --build build --target family_test && ctest --test-dir build -R family_test --output-on-failure` passes.

### Step 8 — Add the per-family model tests

**Files:** `tests/model_test.cpp`, `tests/source_test.cpp`
**Target:** `ModelTest`, `SourceTest`
**Purpose:** Pin the four unit factors and the new keys on one fixture per factor group.

**Implementation:**

1. In `tests/model_test.cpp`, insert these slots after `deltaPro3Aliases()` and before `missingKeysAreNegative()`:

```cpp
    // DELTA 2 legacy layout: battery voltage is millivolts, solar is watts,
    // car watts are deciwatts.
    void delta2LegacyScaling()
    {
        QVariantMap raw;
        raw.insert(QStringLiteral("bms_bmsStatus.vol"), QStringLiteral("51230"));
        raw.insert(QStringLiteral("bms_bmsStatus.remainCap"), QStringLiteral("500000"));
        raw.insert(QStringLiteral("bms_bmsStatus.fullCap"), QStringLiteral("1000000"));
        raw.insert(QStringLiteral("mppt.inWatts"), QStringLiteral("400"));
        raw.insert(QStringLiteral("pd.carWatts"), QStringLiteral("120"));

        const QVariantMap d = EcoModel::normalize(raw, QStringLiteral("SN"), QString(), 0, 0, true,
                                                  QStringLiteral("DELTA 2"));
        QCOMPARE(d[QStringLiteral("family")].toString(), QStringLiteral("DELTA 2"));
        QCOMPARE(d[QStringLiteral("solarW")].toInt(), 400);
        QCOMPARE(d[QStringLiteral("carW")].toInt(), 12);
        QCOMPARE(d[QStringLiteral("energyWh")].toInt(), 25615);
        QCOMPARE(d[QStringLiteral("capacityWh")].toInt(), 51230);
    }

    // DELTA Max / Mini / Pro report mppt.inWatts in deciwatts.
    void deltaMaxSolarIsDeciwatts()
    {
        QVariantMap raw;
        raw.insert(QStringLiteral("bmsMaster.vol"), QStringLiteral("51230"));
        raw.insert(QStringLiteral("bmsMaster.fullCap"), QStringLiteral("1000000"));
        raw.insert(QStringLiteral("mppt.inWatts"), QStringLiteral("4000"));
        raw.insert(QStringLiteral("mppt.carOutWatts"), QStringLiteral("1200"));

        const QVariantMap d = EcoModel::normalize(raw, QStringLiteral("SN"), QString(), 0, 0, true,
                                                  QStringLiteral("DELTA Max"));
        QCOMPARE(d[QStringLiteral("solarW")].toInt(), 400);
        QCOMPARE(d[QStringLiteral("carW")].toInt(), 120);
        QCOMPARE(d[QStringLiteral("capacityWh")].toInt(), 51230);
    }

    // RIVER 2 reports the battery voltage in volts and car watts in watts.
    void river2BatteryVoltageIsVolts()
    {
        QVariantMap raw;
        raw.insert(QStringLiteral("bms_bmsStatus.vol"), QStringLiteral("51.2"));
        raw.insert(QStringLiteral("bms_bmsStatus.remainCap"), QStringLiteral("500000"));
        raw.insert(QStringLiteral("bms_bmsStatus.fullCap"), QStringLiteral("1000000"));
        raw.insert(QStringLiteral("mppt.inWatts"), QStringLiteral("400"));
        raw.insert(QStringLiteral("pd.carWatts"), QStringLiteral("120"));

        const QVariantMap d = EcoModel::normalize(raw, QStringLiteral("SN"), QString(), 0, 0, true,
                                                  QStringLiteral("RIVER 2"));
        QCOMPARE(d[QStringLiteral("solarW")].toInt(), 400);
        QCOMPARE(d[QStringLiteral("carW")].toInt(), 120);
        QCOMPARE(d[QStringLiteral("energyWh")].toInt(), 25600);
        QCOMPARE(d[QStringLiteral("capacityWh")].toInt(), 51200);
    }

    // RIVER Max / Pro report three USB-A ports, no MPPT block, and derive
    // solar from the DC input voltage × current pair.
    void riverMaxThirdUsbAndDcInSolar()
    {
        QVariantMap raw;
        raw.insert(QStringLiteral("pd.soc"), QStringLiteral("40"));
        raw.insert(QStringLiteral("pd.usb1Watts"), QStringLiteral("10"));
        raw.insert(QStringLiteral("pd.usb3Watts"), QStringLiteral("30"));
        raw.insert(QStringLiteral("pd.wattsOutSum"), QStringLiteral("100"));
        raw.insert(QStringLiteral("inv.dcInVol"), QStringLiteral("18000")); // mV
        raw.insert(QStringLiteral("inv.dcInAmp"), QStringLiteral("5000"));  // mA

        const QVariantMap d = EcoModel::normalize(raw, QStringLiteral("SN"), QString(), 0, 0, true,
                                                  QStringLiteral("RIVER Max"));
        QCOMPARE(d[QStringLiteral("soc")].toInt(), 40);
        QCOMPARE(d[QStringLiteral("usb1W")].toInt(), 10);
        QCOMPARE(d[QStringLiteral("usb3W")].toInt(), 30);
        QCOMPARE(d[QStringLiteral("solarW")].toInt(), 90); // 18 V × 5 A
    }

    // DELTA 3 / RIVER 3 use flat snake_case keys and volts.
    void delta3FlatSnakeScaling()
    {
        QVariantMap raw;
        raw.insert(QStringLiteral("bms_batt_soc"), QStringLiteral("55"));
        raw.insert(QStringLiteral("bms_batt_vol"), QStringLiteral("51.2"));
        raw.insert(QStringLiteral("bms_remain_cap"), QStringLiteral("500000"));
        raw.insert(QStringLiteral("bms_full_cap"), QStringLiteral("1000000"));
        raw.insert(QStringLiteral("pow_in_sum_w"), QStringLiteral("800"));
        raw.insert(QStringLiteral("pow_out_sum_w"), QStringLiteral("300"));
        raw.insert(QStringLiteral("pow_get_pv"), QStringLiteral("200"));
        raw.insert(QStringLiteral("pow_get_ac_in"), QStringLiteral("600"));
        raw.insert(QStringLiteral("bms_chg_dsg_state"), QStringLiteral("2"));

        const QVariantMap d = EcoModel::normalize(raw, QStringLiteral("SN"), QString(), 0, 0, true,
                                                  QStringLiteral("DELTA 3"));
        QCOMPARE(d[QStringLiteral("soc")].toInt(), 55);
        QCOMPARE(d[QStringLiteral("energyWh")].toInt(), 25600);
        QCOMPARE(d[QStringLiteral("capacityWh")].toInt(), 51200);
        QCOMPARE(d[QStringLiteral("inW")].toInt(), 800);
        QCOMPARE(d[QStringLiteral("outW")].toInt(), 300);
        QCOMPARE(d[QStringLiteral("solarW")].toInt(), 200);
        QCOMPARE(d[QStringLiteral("acInW")].toInt(), 600);
        QCOMPARE(d[QStringLiteral("state")].toString(), QStringLiteral("charging"));
        QCOMPARE(d[QStringLiteral("family")].toString(), QStringLiteral("DELTA 3"));
    }

    // DELTA 3 Max Plus uses flat camelCase keys, two PV inputs and a third USB-C.
    void delta3MaxPlusFlatCamelScaling()
    {
        QVariantMap raw;
        raw.insert(QStringLiteral("cmsBattSoc"), QStringLiteral("70"));
        raw.insert(QStringLiteral("powInSumW"), QStringLiteral("900"));
        raw.insert(QStringLiteral("powOutSumW"), QStringLiteral("200"));
        raw.insert(QStringLiteral("powGetPv"), QStringLiteral("300"));
        raw.insert(QStringLiteral("powGetPv2"), QStringLiteral("100"));
        raw.insert(QStringLiteral("powGetTypec3"), QStringLiteral("20"));
        raw.insert(QStringLiteral("powGetQcusb1"), QStringLiteral("5"));
        raw.insert(QStringLiteral("powGet12v"), QStringLiteral("50"));
        raw.insert(QStringLiteral("powGetAcIn"), QStringLiteral("500"));
        raw.insert(QStringLiteral("powGetAcLvOut"), QStringLiteral("200"));

        const QVariantMap d = EcoModel::normalize(raw, QStringLiteral("SN"), QString(), 0, 0, true,
                                                  QStringLiteral("DELTA 3 Max Plus"));
        QCOMPARE(d[QStringLiteral("soc")].toInt(), 70);
        QCOMPARE(d[QStringLiteral("solarW")].toInt(), 400);
        QCOMPARE(d[QStringLiteral("typec3W")].toInt(), 20);
        QCOMPARE(d[QStringLiteral("usb1W")].toInt(), 5);
        QCOMPARE(d[QStringLiteral("carW")].toInt(), 50);
        QCOMPARE(d[QStringLiteral("acInW")].toInt(), 500);
        QCOMPARE(d[QStringLiteral("acOutW")].toInt(), 200);
    }

    // DELTA Pro Ultra reports the hs_yj751_* block and per-slot bpInfo packs.
    void deltaProUltraHsKeysAndBpInfoPacks()
    {
        QVariantMap raw;
        raw.insert(QStringLiteral("hs_yj751_pd_appshow_addr.soc"), QStringLiteral("60"));
        raw.insert(QStringLiteral("hs_yj751_pd_appshow_addr.wattsInSum"), QStringLiteral("700"));
        raw.insert(QStringLiteral("hs_yj751_pd_appshow_addr.wattsOutSum"), QStringLiteral("200"));
        raw.insert(QStringLiteral("hs_yj751_pd_appshow_addr.inAcC20Pwr"), QStringLiteral("600"));
        raw.insert(QStringLiteral("hs_yj751_pd_appshow_addr.outAcL11Pwr"), QStringLiteral("120"));
        raw.insert(QStringLiteral("hs_yj751_pd_appshow_addr.outAcL12Pwr"), QStringLiteral("80"));
        raw.insert(QStringLiteral("hs_yj751_pd_appshow_addr.inHvMpptPwr"), QStringLiteral("100"));
        raw.insert(QStringLiteral("hs_yj751_pd_appshow_addr.inLvMpptPwr"), QStringLiteral("50"));
        raw.insert(QStringLiteral("hs_yj751_pd_appshow_addr.outUsb1Pwr"), QStringLiteral("10"));
        raw.insert(QStringLiteral("hs_yj751_pd_appshow_addr.outTypec1Pwr"), QStringLiteral("20"));
        raw.insert(QStringLiteral("hs_yj751_pd_appshow_addr.outAdsPwr"), QStringLiteral("30"));
        raw.insert(QStringLiteral("hs_yj751_pd_appshow_addr.bpNum"), QStringLiteral("2"));
        raw.insert(QStringLiteral("hs_yj751_pd_bp_addr.bpInfo.0.bpSoc"), QStringLiteral("61"));
        raw.insert(QStringLiteral("hs_yj751_pd_bp_addr.bpInfo.0.bpPwr"), QStringLiteral("100"));
        raw.insert(QStringLiteral("hs_yj751_pd_bp_addr.bpInfo.1.bpSoc"), QStringLiteral("59"));
        raw.insert(QStringLiteral("hs_yj751_pd_bp_addr.bpInfo.1.bpPwr"), QStringLiteral("-50"));

        const QVariantMap d = EcoModel::normalize(raw, QStringLiteral("SN"), QString(), 0, 0, true,
                                                  QStringLiteral("DELTA Pro Ultra"));
        QCOMPARE(d[QStringLiteral("soc")].toInt(), 60);
        QCOMPARE(d[QStringLiteral("inW")].toInt(), 700);
        QCOMPARE(d[QStringLiteral("outW")].toInt(), 200);
        QCOMPARE(d[QStringLiteral("acInW")].toInt(), 600);
        QCOMPARE(d[QStringLiteral("acOutW")].toInt(), 200); // 120 + 80
        QCOMPARE(d[QStringLiteral("solarW")].toInt(), 150); // 100 + 50
        QCOMPARE(d[QStringLiteral("usb1W")].toInt(), 10);
        QCOMPARE(d[QStringLiteral("typec1W")].toInt(), 20);
        QCOMPARE(d[QStringLiteral("carW")].toInt(), 30);
        QCOMPARE(d[QStringLiteral("packCount")].toInt(), 2);
        const QVariantList packs = d[QStringLiteral("packs")].toList();
        QCOMPARE(packs.size(), 2); // guard before indexing: a useful failure, not an abort
        QCOMPARE(packs[0].toMap()[QStringLiteral("soc")].toInt(), 61);
        QCOMPARE(packs[0].toMap()[QStringLiteral("watts")].toInt(), 100);
        QCOMPARE(packs[1].toMap()[QStringLiteral("watts")].toInt(), -50);
    }

    // DELTA Pro Ultra X speaks the DELTA Pro 3 dialect and resolves to the same
    // family, so it shares the DELTA Pro Ultra capability list.
    void deltaProUltraXCmsScaling()
    {
        QVariantMap raw;
        raw.insert(QStringLiteral("cms_batt_soc"), QStringLiteral("70"));
        raw.insert(QStringLiteral("cms_batt_vol"), QStringLiteral("51.2"));
        raw.insert(QStringLiteral("cms_batt_soh"), QStringLiteral("97"));
        raw.insert(QStringLiteral("pow_get_ac"), QStringLiteral("300"));
        raw.insert(QStringLiteral("pow_get_pv"), QStringLiteral("120"));
        raw.insert(QStringLiteral("pow_get_typec1"), QStringLiteral("15"));

        const QVariantMap d = EcoModel::normalize(raw, QStringLiteral("SN"), QString(), 0, 0, true,
                                                  QStringLiteral("DELTA Pro Ultra X"));
        QCOMPARE(d[QStringLiteral("family")].toString(), QStringLiteral("DELTA Pro Ultra"));
        QCOMPARE(d[QStringLiteral("soc")].toInt(), 70);
        QCOMPARE(d[QStringLiteral("soh")].toInt(), 97);
        QCOMPARE(d[QStringLiteral("acOutW")].toInt(), 300);
        QCOMPARE(d[QStringLiteral("solarW")].toInt(), 120);
        QCOMPARE(d[QStringLiteral("typec1W")].toInt(), 15);
    }

    // RIVER Mini reports only the inverter block plus the DC solar input pair.
    void riverMiniInverterOnly()
    {
        QVariantMap raw;
        raw.insert(QStringLiteral("inv.soc"), QStringLiteral("42"));
        raw.insert(QStringLiteral("inv.cycles"), QStringLiteral("12"));
        raw.insert(QStringLiteral("inv.inputWatts"), QStringLiteral("100"));
        raw.insert(QStringLiteral("inv.outputWatts"), QStringLiteral("50"));
        raw.insert(QStringLiteral("pd.wattsInSum"), QStringLiteral("100"));
        raw.insert(QStringLiteral("pd.wattsOutSum"), QStringLiteral("50"));
        raw.insert(QStringLiteral("inv.dcInVol"), QStringLiteral("20000")); // mV
        raw.insert(QStringLiteral("inv.dcInAmp"), QStringLiteral("2500"));  // mA

        const QVariantMap d = EcoModel::normalize(raw, QStringLiteral("SN"), QString(), 0, 0, true,
                                                  QStringLiteral("RIVER Mini"));
        QCOMPARE(d[QStringLiteral("soc")].toInt(), 42);
        QCOMPARE(d[QStringLiteral("cycles")].toInt(), 12);
        QCOMPARE(d[QStringLiteral("inW")].toInt(), 100);
        QCOMPARE(d[QStringLiteral("outW")].toInt(), 50);
        QCOMPARE(d[QStringLiteral("acInW")].toInt(), 100);
        QCOMPARE(d[QStringLiteral("acOutW")].toInt(), 50);
        QCOMPARE(d[QStringLiteral("solarW")].toInt(), 50); // 20 V × 2.5 A
        QCOMPARE(d[QStringLiteral("family")].toString(), QStringLiteral("RIVER Mini"));
        QCOMPARE(d[QStringLiteral("ports")].toStringList(),
                 QStringList({QStringLiteral("solar"), QStringLiteral("acIn"),
                              QStringLiteral("acOut")}));
    }

    // A key the device never reported stays -1, including the lifetime totals.
    void unreportedCapacityIsNegative()
    {
        QVariantMap raw;
        raw.insert(QStringLiteral("pd.wattsOutSum"), QStringLiteral("100"));

        const QVariantMap d = EcoModel::normalize(raw, QStringLiteral("SN"), QString(),
                                                  0, 0, true, QStringLiteral("DELTA 2 Max"));
        QCOMPARE(d[QStringLiteral("energyWh")].toInt(), -1);
        QCOMPARE(d[QStringLiteral("capacityWh")].toInt(), -1);
    }

    // DELTA Pro 3 keeps its flat camelCase AC-output alias for state inference.
    void deltaPro3AcLvOutputDrivesState()
    {
        QVariantMap raw;
        raw.insert(QStringLiteral("powGetAcIn"), QStringLiteral("0"));
        raw.insert(QStringLiteral("powGetAcLvOut"), QStringLiteral("100"));

        const QVariantMap d = EcoModel::normalize(raw, QStringLiteral("SN"), QString(),
                                                  0, 0, true, QStringLiteral("DELTA Pro 3"));
        QCOMPARE(d[QStringLiteral("state")].toString(), QStringLiteral("discharging"));
    }

    // DELTA Pro Ultra keeps its totals inside the hs_yj751 block, and state
    // must read them.
    void deltaProUltraTotalsDriveState()
    {
        QVariantMap raw;
        raw.insert(QStringLiteral("hs_yj751_pd_appshow_addr.wattsInSum"), QStringLiteral("0"));
        raw.insert(QStringLiteral("hs_yj751_pd_appshow_addr.wattsOutSum"), QStringLiteral("100"));

        const QVariantMap d = EcoModel::normalize(raw, QStringLiteral("SN"), QString(),
                                                  0, 0, true, QStringLiteral("DELTA Pro Ultra"));
        QCOMPARE(d[QStringLiteral("inW")].toInt(), 0);
        QCOMPARE(d[QStringLiteral("outW")].toInt(), 100);
        QCOMPARE(d[QStringLiteral("state")].toString(), QStringLiteral("discharging"));
    }

    // A RIVER Max/Pro with no panels attached reports 0 V / 0 A. That is a
    // reading of "no solar", not a missing measurement.
    void reportedZeroDcInputIsZeroSolar()
    {
        QVariantMap raw;
        raw.insert(QStringLiteral("inv.dcInVol"), QStringLiteral("0"));
        raw.insert(QStringLiteral("inv.dcInAmp"), QStringLiteral("0"));

        const QVariantMap d = EcoModel::normalize(raw, QStringLiteral("SN"), QString(),
                                                  0, 0, true, QStringLiteral("RIVER Max"));
        QCOMPARE(d[QStringLiteral("solarW")].toInt(), 0);

        const QVariantMap none = EcoModel::normalize(QVariantMap(), QStringLiteral("SN"),
                                                     QString(), 0, 0, true,
                                                     QStringLiteral("RIVER Max"));
        QCOMPARE(none[QStringLiteral("solarW")].toInt(), -1);
    }

    // The family and its port tokens travel with every sample.
    void familyAndPortsArePublished()
    {
        const QVariantMap d = EcoModel::normalize(delta2Max(), QStringLiteral("SN"), QString(),
                                                  0, 0, true, QStringLiteral("DELTA 2 Max"));
        QCOMPARE(d[QStringLiteral("family")].toString(), QStringLiteral("DELTA 2 Max"));
        const QStringList ports = d[QStringLiteral("ports")].toStringList();
        QVERIFY(ports.contains(QStringLiteral("xt150")));
        QVERIFY(ports.contains(QStringLiteral("wireless")));

        const QVariantMap r = EcoModel::normalize(delta2Max(), QStringLiteral("SN"), QString(),
                                                  0, 0, true, QStringLiteral("RIVER 2"));
        QCOMPARE(r[QStringLiteral("family")].toString(), QStringLiteral("RIVER 2"));
        QVERIFY(!r[QStringLiteral("ports")].toStringList().contains(QStringLiteral("xt150")));
        QCOMPARE(d[QStringLiteral("familySource")].toString(), QStringLiteral("name"));

        // With no product name the family is a shape guess, which the detail
        // view must treat as non-destructive (see Step 9).
        const QVariantMap guess = EcoModel::normalize(delta2Max(), QStringLiteral("SN"),
                                                      QString(), 0, 0, true);
        QCOMPARE(guess[QStringLiteral("family")].toString(), QStringLiteral("DELTA 2 Max"));
        QCOMPARE(guess[QStringLiteral("familySource")].toString(), QStringLiteral("shape"));
    }

    // A wrong battery-voltage factor is a 1000× energy error, and requirement 8
    // says a family without evidence degrades to `—`, never to a wrong number.
    // 120 kWh is above the largest documented system (an expanded DELTA Pro
    // Ultra at 102.4 kWh), so the guard cannot eat a legitimate reading.
    void implausibleDerivedEnergyIsUnmeasured()
    {
        QVariantMap raw;
        raw.insert(QStringLiteral("bms_bmsStatus.vol"), QStringLiteral("51230")); // millivolts
        raw.insert(QStringLiteral("bms_bmsStatus.remainCap"), QStringLiteral("500000"));
        raw.insert(QStringLiteral("bms_bmsStatus.fullCap"), QStringLiteral("1000000"));
        raw.insert(QStringLiteral("pd.typecChaWatts"), QStringLiteral("1")); // RIVER 2 shape marker

        const QVariantMap d = EcoModel::normalize(raw, QStringLiteral("SN"), QString(),
                                                  0, 0, true, QStringLiteral("RIVER 2"));
        QCOMPARE(d[QStringLiteral("family")].toString(), QStringLiteral("RIVER 2"));
        QCOMPARE(d[QStringLiteral("energyWh")].toInt(), -1);
        QCOMPARE(d[QStringLiteral("capacityWh")].toInt(), -1);

        // Presence decides, not the value: a reported empty battery is 0 Wh.
        raw.insert(QStringLiteral("bms_bmsStatus.vol"), QStringLiteral("51.2"));
        raw.insert(QStringLiteral("bms_bmsStatus.remainCap"), QStringLiteral("0"));
        const QVariantMap z = EcoModel::normalize(raw, QStringLiteral("SN"), QString(),
                                                  0, 0, true, QStringLiteral("RIVER 2"));
        QCOMPARE(z[QStringLiteral("energyWh")].toInt(), 0);
        QCOMPARE(z[QStringLiteral("capacityWh")].toInt(), 51200);

        // The largest documented system must survive the guard: an expanded
        // DELTA Pro Ultra at 102.4 kWh.
        QVariantMap ultra;
        ultra.insert(QStringLiteral("bms_bmsStatus.vol"), QStringLiteral("102.4"));
        ultra.insert(QStringLiteral("bms_bmsStatus.fullCap"), QStringLiteral("1000000"));
        ultra.insert(QStringLiteral("bms_bmsStatus.remainCap"), QStringLiteral("500000"));
        const QVariantMap u = EcoModel::normalize(ultra, QStringLiteral("SN"), QString(),
                                                  0, 0, true, QStringLiteral("DELTA Pro Ultra"));
        QCOMPARE(u[QStringLiteral("capacityWh")].toInt(), 102400);
        QCOMPARE(u[QStringLiteral("energyWh")].toInt(), 51200);

        // The same system with a millivolt voltage scaled as volts is a 1000×
        // product and reads unmeasured.
        ultra.insert(QStringLiteral("bms_bmsStatus.vol"), QStringLiteral("102400"));
        const QVariantMap bad = EcoModel::normalize(ultra, QStringLiteral("SN"), QString(),
                                                    0, 0, true, QStringLiteral("DELTA Pro Ultra"));
        QCOMPARE(bad[QStringLiteral("capacityWh")].toInt(), -1);
    }

    // A split-phase station reports its LV and HV outputs separately. Showing
    // only the first key would report roughly half the real AC output.
    void splitPhaseAcOutputsSum()
    {
        QVariantMap raw;
        raw.insert(QStringLiteral("cmsBattSoc"), QStringLiteral("70"));
        raw.insert(QStringLiteral("powGetAcLvOut"), QStringLiteral("200"));
        raw.insert(QStringLiteral("powGetAcHvOut"), QStringLiteral("150"));

        const QVariantMap d = EcoModel::normalize(raw, QStringLiteral("SN"), QString(),
                                                  0, 0, true, QStringLiteral("DELTA Pro 3"));
        QCOMPARE(d[QStringLiteral("acOutW")].toInt(), 350);

        // A reported device total wins over the branch keys.
        raw.insert(QStringLiteral("powGetAc"), QStringLiteral("300"));
        const QVariantMap t = EcoModel::normalize(raw, QStringLiteral("SN"), QString(),
                                                  0, 0, true, QStringLiteral("DELTA Pro 3"));
        QCOMPARE(t[QStringLiteral("acOutW")].toInt(), 300);
    }

    // Legacy `mppt.outWatts` is deciwatts; the DELTA Pro Ultra's
    // `hs_yj751_pd_appshow_addr.outAdsPwr` is watts. One factor for both keys
    // makes the car row 10x wrong on legacy devices.
    void legacyOutWattsUsesTheDcOutFactor()
    {
        QVariantMap raw;
        raw.insert(QStringLiteral("bmsMaster.soc"), QStringLiteral("50"));
        raw.insert(QStringLiteral("mppt.outWatts"), QStringLiteral("120"));

        const QVariantMap d = EcoModel::normalize(raw, QStringLiteral("SN"), QString(),
                                                  0, 0, true, QStringLiteral("DELTA Pro"));
        QCOMPARE(d[QStringLiteral("carW")].toInt(), 12);

        QVariantMap ultra;
        ultra.insert(QStringLiteral("hs_yj751_pd_appshow_addr.outAdsPwr"), QStringLiteral("30"));
        const QVariantMap u = EcoModel::normalize(ultra, QStringLiteral("SN"), QString(),
                                                  0, 0, true, QStringLiteral("DELTA Pro Ultra"));
        QCOMPARE(u[QStringLiteral("carW")].toInt(), 30);
    }
```

2. In `mockPublishesContract()`, add `family` and `ports` to the `expected` list:

```cpp
        const QStringList expected = {QStringLiteral("online"), QStringLiteral("soc"), QStringLiteral("inW"),
                                     QStringLiteral("outW"), QStringLiteral("solarW"), QStringLiteral("soh"),
                                     QStringLiteral("packs"), QStringLiteral("state"), QStringLiteral("lastSeen"),
                                     QStringLiteral("family"), QStringLiteral("familySource"),
                                     QStringLiteral("ports"), QStringLiteral("error")};
```

3. In `tests/source_test.cpp`, change the `mockMatchesDesign` normalization call and add two assertions:

```cpp
        const QVariantMap d = EcoModel::normalize(Eco::mockRaw(20),
            QStringLiteral("MOCK00000000"), QStringLiteral("EcoFlow DELTA 2 Max"), 81, 1, true,
            QStringLiteral("DELTA 2 Max"));
```

```cpp
        QCOMPARE(d[QStringLiteral("family")].toString(), QStringLiteral("DELTA 2 Max"));
        QCOMPARE(d[QStringLiteral("familySource")].toString(), QStringLiteral("name"));
        QVERIFY(d[QStringLiteral("ports")].toStringList().contains(QStringLiteral("xt150")));
```

The `familySource` assertion pins the new key at the engine→UI seam in a committed test: the spelling is shared with `FullRepresentation.qml`, and without this line a rename on either side would be caught only by a sandbox harness.

**Inputs / Outputs:** offline fixtures only.
**State:** none.
**Side effects:** none.
**Error handling:** n/a.
**Dependencies:** Steps 3–6.
**Do:** keep the existing `delta2MaxScaling`, `deltaProAliases`, `deltaPro3Aliases` and state tests unchanged.
**Do NOT:** change any expected value in an existing test to make a new factor pass.
**Verification:** `cmake --build build --target model_test source_test && ctest --test-dir build -R "model_test|source_test" --output-on-failure` passes.

### Step 9 — Hide port rows the family does not report

**Files:** `plasmoid/contents/ui/FullRepresentation.qml`
**Target:** `inputPorts()`, `outputPorts()`, new `hasPort()`
**Purpose:** A RIVER must not show an empty XT150 or wireless row; a 3-port model must still sum all three.

**Implementation:** replace the two functions with exactly this code and add `hasPort` immediately above them:

```js
    // A family that does not report a port hides its row — but only when the
    // family came from the device list. A shape guess must not remove a row a
    // real device has (a DELTA Pro with no expansion packs guesses as DELTA
    // Mini, which lists no XT150). An older engine publishes no `ports` key,
    // so every row is shown.
    function hasPort(name) {
        const ports = full.values["ports"];
        if (full.values["familySource"] !== "name") {
            return true;
        }
        return !ports || ports.indexOf(name) >= 0;
    }

    function inputPorts() {
        const d = full.values;
        return [
            { port: "solar", glyph: "solar", label: qsTr("Solar"), watts: F.watts(d["solarW"]) },
            { port: "acIn", glyph: "plug", label: qsTr("AC in"), watts: F.watts(d["acInW"]) },
            { port: "car", glyph: "car", label: qsTr("Car"), watts: F.watts(d["carW"]) },
            { port: "usbc", glyph: "usbc", label: qsTr("USB-C"),
              watts: F.wattsSum(F.wattsSum(d["typec1W"], d["typec2W"]), d["typec3W"]) }
        ].filter(row => full.hasPort(row.port))
         .map(row => ({ glyph: row.glyph, label: row.label, value: F.fmtW(row.watts), active: row.watts > 0 }));
    }

    function outputPorts() {
        const d = full.values;
        return [
            { port: "acOut", glyph: "outlet", label: qsTr("AC out"), watts: F.watts(d["acOutW"]) },
            { port: "usbA", glyph: "usba", label: qsTr("USB-A"),
              watts: F.wattsSum(F.wattsSum(d["usb1W"], d["usb2W"]), d["usb3W"]) },
            { port: "xt150", glyph: "xt150", label: qsTr("XT150"),
              watts: F.wattsSum(d["xt150W1"], d["xt150W2"]) },
            { port: "wireless", glyph: "wireless", label: qsTr("Wireless"), watts: F.watts(d["wirelessW"]) }
        ].filter(row => full.hasPort(row.port))
         .map(row => ({ glyph: row.glyph, label: row.label, value: F.fmtW(row.watts), active: row.watts > 0 }));
    }
```

**Inputs / Outputs:** reads `values["ports"]`, `values["familySource"]` and the port watts.
**State:** none.
**Side effects:** none.
**Error handling:** `!ports` shows every row, so an old engine or a missing key degrades to today's UI; a shape guess shows every row for the same reason.
**Dependencies:** Step 5 (the `ports` and `familySource` keys).
**Do:** keep `qsTr()` on every label and `F.wattsSum` for multi-port rows.
**Do NOT:** hide a row because its value is `0`; idle ports are still present.

2. Show the packs section whenever the device reports packs. `packCount` counts **extra** packs, so the old `> 1` gate hid the section on a station with a single expansion pack (`FullRepresentation.qml:58`):

```js
    property bool packsVisible: showPacks && configured && (inPopup || height >= 620)
        && (values["packs"] ?? []).length >= 1
```

3. Label the two Ultra temperature rows by the family they come from. On a DELTA Pro Ultra, `bmsT` and `mpptT` are filled from `temp_pcs_dc` / `temp_pcs_ac`, i.e. inverter (PCS) temperatures, so "BMS"/"MPPT" would be the wrong label. Add one read-only property next to the gates and use it in `healthBottom()`:

```js
    readonly property bool ultraFamily: values["family"] === "DELTA Pro Ultra"
```

```js
    function healthBottom() {
        const d = full.values;
        return [
            { label: qsTr("Cells"), value: F.fmtTemp(d["minCellT"]) + " – " + F.fmtTemp(d["maxCellT"]) },
            { label: full.ultraFamily ? qsTr("PCS DC") : qsTr("BMS"), value: F.fmtTemp(d["bmsT"]) },
            { label: qsTr("MOS"), value: F.fmtTemp(d["mosT"]) },
            { label: full.ultraFamily ? qsTr("PCS AC") : qsTr("MPPT"), value: F.fmtTemp(d["mpptT"]) }
        ];
    }
```

4. Surface the identified family in the tooltip (`plasmoid/contents/ui/main.qml`, next to `toolTipSubText`), so a scaling complaint can be triaged from the widget. Only a name-based identification is shown — a shape guess must not be presented as a fact:

```js
    readonly property string familyNote: root.d["family"] && root.d["familySource"] === "name"
        ? i18n(" · %1", root.d["family"])
        : ""

    toolTipSubText: root.configured
        ? (root.d["error"] && root.d["error"].length
            ? root.d["error"]
            : i18n("%1 · in %2 · out %3", F.fmtSoc(root.d["soc"]), F.fmtW(root.d["inW"]),
                F.fmtW(root.d["outW"])) + root.familyNote)
        : i18n("Right-click to configure")
```

**Verification:** `plasmoidviewer -a io.github.olexanderboychuk.ecoflowdashboard mock` shows the XT150 and wireless rows (mock is DELTA 2 Max).

### Step 10 — Update the documentation

**Files:** `README.md`, `AGENTS.md`
**Target:** support claim, normalized contract, key directories, tests table
**Purpose:** Keep the repository's own documentation true.

**Implementation:**

1. In `README.md`, replace lines 12–14 with:

```markdown
Works with the DELTA and RIVER battery power stations. Unit scaling and key
layout are derived from the published public-API schemas of the
`tolwi/hassio-ecoflow-cloud` integration for DELTA 2, DELTA 2 Max, DELTA 3 Max
Plus, DELTA Max, DELTA Pro, DELTA Pro 3, DELTA Pro Ultra and RIVER 2 Pro —
third-party schema evidence, not a live capture from this project. DELTA 3,
DELTA 3 Plus, DELTA 3 1500, DELTA Mini, DELTA Pro Ultra X, RIVER 2, RIVER 2 Max,
RIVER 3, RIVER 3 Plus, RIVER Max, RIVER Pro and RIVER Mini are supported on a
best-effort basis from their documented telemetry layouts. No family has a live
`ecoflowprobe` capture published here yet; run `ecoflowprobe --sn <serial>
--json` for your device and report it to confirm a family. Other EcoFlow
products (PowerStream, Glacier, Wave, Smart Home Panel, Ocean, alternators,
meters and plugs) are out of scope.
```

2. In `AGENTS.md`, in the `engine/` row of **Key Directories**, add `ecofamily.{h,cpp}` (family table, detection, unit factors, port tokens) next to `ecomodel.{h,cpp}`.

3. In `AGENTS.md`, in the normalized key contract paragraph, add `family` (human family name, empty when unknown), `familySource` (`name`, `shape` or `unknown`: how that family was identified; the UI hides port rows only on `name`), `ports` (QStringList of `solar acIn car usbc acOut usbA xt150 wireless`), `usb3W`, and `typec3W`.

4. In `AGENTS.md`, in the **Testing & QA** table, add:

| Test | Engine sources compiled in | Covers |
| --- | --- | --- |
| `family_test` | `ecofamily.cpp` | 19 family profiles from 20 product names plus 2 spelling variants, key-shape fallback (including the DELTA 3 1500 slave marker and the DELTA Max/Mini split), per-family factors, port tokens, identification provenance |

5. In `AGENTS.md`, in the "Adding a metric" paragraph, add: "If the raw key carries a unit that differs between families, add the factor to the `EcoFamily` table and a fixture to `tests/model_test.cpp`."

6. In `README.md`, the `--product` help line claims it is needed "when the automatic device-list lookup is unavailable". The probe performs one `quota/all` request and never does a device-list lookup; the lookup is the engine's. Replace line 123 with:

```
ecoflowprobe --product "RIVER 2 Pro" --sn <your-serial>  # name the family used for unit scaling; the probe reads quota/all only, so this supplies the identity the engine takes from /device/list
```

7. In `AGENTS.md`, in the **Polling cadence** paragraph, record the first-sample ordering: `poll()` issues the identity lookup and the quota request in the same poll, so the first published sample can be shaped-keyed and the second name-keyed; the family and the visible port rows settle on the next poll. One sentence, so a later report is not filed as a bug.

8. Bump `plasmoid/metadata.json` `Version` to `1.2.0`. The engine↔UI contract gained `family`, `familySource`, `ports`, `usb3W` and `typec3W`, and the UI now reads them; packagers and users need to tell the two contracts apart.

9. In `AGENTS.md`'s **Testing & QA** UI bullet, state the logging rule the preview actually needs on this Qt 6.11 host: QML `console.log` output is silenced by the default logging rules — it requires `QT_LOGGING_RULES="qml=true"` (add `QT_FORCE_STDERR_LOGGING=1` to see it on stdout); warnings and type errors reach journald without it. Record both, so the next session does not read a recipe that prints nothing. Also refresh the key-contract citation: `engine/ecomodel.h:15-47` → `engine/ecomodel.h:14-50`, the current span of the contract comment.

**Inputs / Outputs:** docs only.
**State:** none.
**Side effects:** none.
**Error handling:** n/a.
**Dependencies:** Steps 1–9.
**Do:** keep the verified/unverified split identical to the Support Matrix in this plan.
**Do NOT:** claim support for non-station products.
**Verification:** `grep -n "family_test" AGENTS.md`, `grep -n "familySource" AGENTS.md` and `grep -n "best-effort" README.md` all match, and `grep -n "verified for" README.md` matches nothing (the overclaim is gone). The earlier check for the literal word `unverified` was dropped: item 1's mandated text labels the best-effort families by what they are — "best-effort basis from their documented telemetry layouts" — and states that no family has a published live capture.

### Step 11 — Full verification

**Files:** none.
**Target:** build, tests, manual preview
**Purpose:** Prove the change is complete before reporting success.

**Implementation:** run exactly:

```bash
cmake -B build
cmake --build build
ctest --test-dir build --output-on-failure
node --test tests/notify_test.js
```

Expected:

- `cmake --build build` finishes with no errors.
- `ctest` reports 5/5 tests passed (`signing_test`, `model_test`, `client_test`, `source_test`, `family_test`).
- `node --test` reports 12 passing cases.

Precondition (fixed in this plan, `main.qml:27`): `onExternalData` read
`String(data).trimmed()`. `trimmed()` is not a `String` method, so the handler threw a
`TypeError` on every external-data event and `plasmoidviewer … mock` never set
`externalMock`. It now uses `.trim()`.

How to read the manual preview on a Qt 6.11 host: QML `console.log` output and QML type
errors go to journald, not the terminal — use
`journalctl --user --since "1 minute ago" --no-pager`. The preview uses the **installed**
engine plugin, so point Qt at the freshly built one and a plasmoid copy outside the system
paths instead of installing as root:

```bash
QT_PLUGIN_PATH=<dir containing plasma_engine_ecoflow.so> XDG_DATA_HOME=<dir with a plasmoid copy> \
  QT_QPA_PLATFORM=offscreen timeout 25 plasmoidviewer -a io.github.olexanderboychuk.ecoflowdashboard mock
```

Then run the manual checks:

```bash
plasmoidviewer -a io.github.olexanderboychuk.ecoflowdashboard mock
./build/tools/ecoflowprobe --sn <sn> --product "RIVER 2 Pro" --json
./build/tools/ecoflowprobe --sn <sn> --json
```

Expected:

- The mock preview shows the DELTA 2 Max port rows, including XT150 and wireless.
- The probe with `--product "RIVER 2 Pro"` prints `"family":"RIVER 2 Pro"` and a `solarW` that is not divided by 10.
- The probe without `--product` still prints a family from key shape (or `(key shape)` in text mode when the keys are ambiguous).

**Inputs / Outputs:** n/a.
**State:** n/a.
**Side effects:** the preview reads no network; the probe reads the live API.
**Error handling:** if `ctest` fails, stop and fix the failing assertion; do not weaken it.
**Dependencies:** all prior steps.
**Do:** run `node --test tests/notify_test.js` even though notifications are untouched.
**Do NOT:** claim completion without pasting the actual ctest summary.
**Verification:** the three commands above plus the two manual checks.

## Self-Audit

- **Requirements:** all 10 locked requirements map to Steps 1–11 and to at least one test or manual check.
- **Repository:** every file named above was read; the exact current line ranges are referenced.
- **Architecture:** the change follows the existing `EcoModel` free-function pattern and the existing `Source::get` reply flow; no new library or persisted state.
- **Implementation:** every step names exact paths, functions and code.
- **Behavior:** success, failure and edge cases are specified in the Edge Cases and Error Handling sections.
- **Testing:** every factor group and every requirement has a concrete test or manual check.
- **Weak-model safety:** the two places a weaker model could guess — the family table and the normalize body — are given as complete code.

*End of plan.*
