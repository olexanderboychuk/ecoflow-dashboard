# EcoFlow Dashboard — KDE Plasma 6 widget for EcoFlow power stations

![EcoFlow Dashboard detail panel on KDE Plasma](docs/screenshots/dashboard.png)

A KDE Plasma 6 plasmoid that shows live telemetry from an EcoFlow power station:
state of charge, input and output watts, solar and car input, every port, power
history, battery health, and the lifetime charged total. The widget reads the
EcoFlow Open API directly from your desktop with signed requests — no server, no
cloud relay, no third-party account. Your access key and secret key stay in
Plasma's own configuration on your machine.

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

**In one line:** add the widget to the panel, paste your access key, secret key
and serial, and the ring in the panel shows SOC; clicking it opens the panel in
the screenshot above.

## What you see

- **Compact ring in the panel** — SOC percentage with the ring colour changing at
  60 % and 20 %, so the state is readable from across the desk.

  ![Compact representation](docs/screenshots/compact.png)

- **Detail panel** — ring gauge, state (`Charging` / `Discharging` / `Idle`),
  kWh remaining or time to empty, input → battery → output flow, port-by-port
  watts, power history chart, SOH / cycles / cell voltage delta, and the
  lifetime charged total.
- **Per-port detail** — AC out, AC in, solar, car, USB-C, USB-A, XT150 (×2) and
  wireless, each dimmed when it reports 0 W.
- **Health detail on demand** — cell minimum/maximum temperature, BMS, MOS and
  MPPT temperatures, AC voltage, current and frequency, charge limit and
  discharge floor, X-Boost and standby, and every battery pack (SOC, watts,
  serial, state) — behind Configuration checkboxes that default off, so the
  panel opens clean.
- **Honest gaps** — anything the device does not report renders as `—`, never a
  fabricated zero.

## Requirements

- KDE Plasma 6 (tested on Plasma 6.8)
- Qt 6 (tested on Qt 6.11): `Core`, `Network`, `Test`
- Extra CMake Modules (ECM), KF6 Core Addons, Plasma5Support development packages
- CMake ≥ 3.16 and a C++17 compiler

## Get API keys

1. Sign up at the [EcoFlow developer portal](https://developer.ecoflow.com/) and
   create an app for your account.
2. Copy the **access key** and **secret key**; note your device **serial
   number** (printed on the station, and shown in the EcoFlow app).
3. The API host is region-dependent: European accounts use `api-e.ecoflow.com`,
   which is the default here. Set the host field if your account uses a
   different one.

## Install

```bash
cmake -B build
cmake --build build
sudo cmake --install build          # plugin + plasmoid, prefix /usr
```

This installs three things:

| What | Where |
| --- | --- |
| EcoFlow data-engine plugin | `…/qt6/plugins/plasma5support/dataengine/plasma_engine_ecoflow.so` |
| The plasmoid package | `…/plasma/plasmoids/io.github.olexanderboychuk.ecoflowdashboard` |
| `ecoflowprobe` CLI | `/usr/bin/ecoflowprobe` |

Then add the widget: right-click the panel (or desktop) → **Add Widgets…** →
**EcoFlow Dashboard** (in the Utilities category). If Plasma was already
running, `plasmashell --replace` picks up a reinstalled plasmoid; for a
plasmoid-only change, `kpackagetool6 -t Plasma/Applet -i plasmoid` is enough.

The plasmoid needs the engine plugin installed to show live data — the QML
package alone is not sufficient.

## Configure

Open the widget's **Configure EcoFlow Dashboard** dialog:

- **Access key**, **Secret key** (masked) — your developer credentials
- **Host** — `api-e.ecoflow.com` by default
- **Poll every 15–300 s** — 30 s default; 15 s is the engine's floor
- **Mock preview** — synthetic telemetry, no keys, no network, for checking the
  UI
- **Sections** — power flow, chart, battery health, ports, energy, and the extra
  rows (temperatures, limits, AC/X-Boost, packs)

Save the keys here first. **Device** — the widget header shows the current
device; click it to open the device sheet, which lists your account's devices
with online state, product, and masked serial. The choice is remembered, and the
history chart starts fresh when the device changes. The sheet is disabled in
mock preview.

Keys are trimmed on save, never logged, and never printed by any tool here.

## Run without keys: mock preview

```bash
plasmoidviewer -a io.github.olexanderboychuk.ecoflowdashboard mock
```

Synthetic telemetry runs through the same normalisation path as live data, so the
panel renders the screenshot above with no keys and no network.

## Check your account from the terminal

`ecoflowprobe` exercises exactly the code the engine ships — same signing, same
parsing — so a failure there is a key/host problem, not a widget problem. Keys
are never echoed.

```bash
ecoflowprobe --list                                   # devices bound to the key
ecoflowprobe --sn <your-serial>                       # normalized telemetry
ecoflowprobe --json                                   # the same as compact JSON
ecoflowprobe --product "RIVER 2 Pro" --sn <your-serial>  # name the family used for unit scaling; the probe reads quota/all only, so this supplies the identity the engine takes from /device/list
ECOFLOW_ACCESS_KEY=… ECOFLOW_SECRET_KEY=… ECOFLOW_SN=… ecoflowprobe
```

Exit codes: `0` success, `2` missing keys or serial, `1` network or API failure
(`code != "0"` from EcoFlow). The same environment variables
(`ECOFLOW_ACCESS_KEY`, `ECOFLOW_SECRET_KEY`, `ECOFLOW_HOST`, `ECOFLOW_SN`) are the
fallback for `plasmoidviewer` and the tests when a source string leaves a field
empty.

## How it works

```
EcoFlow cloud
  GET https://api-e.ecoflow.com/iot-open/sign/device/quota/all?sn=<sn>   (signed headers)
        │
        ▼
  engine/  Eco::Engine (Plasma5Support DataEngine) → Eco::Source
           ecosign:  canonical string + HMAC-SHA256 sign, nonce, timestamp
           ecoclient: URLs, signed QNetworkRequest, reply → JSON
           ecomodel:  raw dotted keys → normalized map in human units
           ecofamily: family profiles: detection, unit factors, port tokens
        │
        ▼
  plasmoid/  Plasma5Support.DataSource { engine: "ecoflow" }
             → FullRepresentation / CompactRepresentation (QML)
```

- **Signing** — the canonical string is the request's own params sorted
  lexicographically, followed by `accessKey=…&nonce=…&timestamp=…`;
  `sign` is the lowercase-hex HMAC-SHA256 of that string with the secret key.
  Headers: `accessKey`, 6-digit `nonce`, UTC-ms `timestamp`, `sign`. A bodyless
  GET carries no `Content-Type` — that detail is asserted in the tests, not
  guessed.
- **One contract between engine and UI** — `engine/ecomodel.h` documents the
  normalized key set (units already scaled, `-1` for "not reported"). The UI
  reads nothing else. Adding a metric means extending `normalize`, adding a
  formatter, adding the row, and asserting the scaling in a test.
- **Polling** — the engine floors polling at 15 s; a completed reply publishes
  immediately instead of waiting for the next interval.

## Privacy & security

- All requests go directly from your machine to the EcoFlow API host you
  configure; nothing is stored, forwarded or analysed by this project.
- Credentials live only in Plasma's configuration file, alongside every other
  plasmoid setting. Delete the widget to remove them.
- Nothing is written to a log, and no tool prints keys.
- The data engine is a Qt plugin installed under `/usr`; it runs as you, with no
  special privileges.

## Build & tests

```bash
cmake -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

Five offline test binaries, compiled against the engine sources directly:

| Test | Covers |
| --- | --- |
| `signing_test` | canonical-string ordering, the official developer-portal vector, an RFC 4231 HMAC vector, 6-digit nonce, UTC-ms timestamp |
| `model_test` | unit scaling (`mAh × mV / 1000` → Wh, ×0.1 car watts, mV → V), family key aliases, extra packs, `-1` for absent keys, mock contract, plausibility guard on derived energy, summed split-phase AC output, `familySource` provenance |
| `client_test` | URL shape, signed headers, no `Content-Type` on the quota GET, API error strings |
| `source_test` | a live `Eco::Source` delivers a mock sample within 1.5 s despite a 60 s polling interval |
| `family_test` | 19 family profiles from 20 product names plus 2 spelling variants, key-shape fallback (including the DELTA 3 1500 slave marker and the DELTA Max/Mini split), per-family unit factors, port tokens, identification provenance |

Tests run offline with inline fixtures — no network, no secrets.

## Troubleshooting

| Symptom | Cause |
| --- | --- |
| The widget shows no data and the panel says `access key and secret key are not configured` | Configure dialog fields are empty — fill access key and secret key |
| `code 8521: …` in the panel | EcoFlow rejected the request — the panel prints the API's own code and message: wrong host for your region, key not bound to the device, or the app lacks device permission |
| `network: …` in the panel | Your machine can't reach the API host — check VPN/proxy, and the host field |
| The widget never appeared in Add Widgets | The plasmoid is not installed, or `plasmashell --replace` is needed |
| Live data works in `plasmoidviewer` but not in the panel | The engine plugin is not installed (`sudo cmake --install build`) |
| SOC stays at the last value | Device is offline — `lastSeen` in the panel shows the age of the last reply |

## Contributing

- The signing canonical string and the normalized key contract are load-bearing:
  change them with matching test additions in `tests/signing_test.cpp` and
  `tests/model_test.cpp`.
- UI work is verified with `plasmoidviewer -a io.github.olexanderboychuk.ecoflowdashboard mock`,
  which renders every section from synthetic data.
- `AGENTS.md` in this repository records the conventions (namespace-per-layer C++,
  SPDX headers, Qt string discipline, Kirigami units and theme roles) and the
  commands for the engine, the plasmoid, the probe and the tests.
- Bug reports use the issue template in `.github/ISSUE_TEMPLATE/`: paste the
  panel's own error string, the Plasma and Qt versions, and the `ecoflowprobe`
  output — with keys and your serial redacted.
- Security reports go through `SECURITY.md`, privately, covering credential
  handling, signing, and parsing of untrusted API replies.

## Related

[`wattdeck`](https://github.com/olexanderboychuk/wattdeck) — the same EcoFlow
data as a terminal dashboard, single Rust binary.

## License

MIT — see `LICENSE`.
