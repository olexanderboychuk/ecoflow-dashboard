# KDE Store submission — EcoFlow Dashboard

Ready-to-paste content for the store listing at [store.kde.org](https://store.kde.org/).
The store needs a KDE account login, so the form itself cannot be filled from a
script. Everything below is the text to paste, and the package to upload.

## Package file

The `.plasmoid` file is a zip of the plasmoid contents with `metadata.json` at the
root — **not** the C++ engine plugin, which cannot be shipped in a plasmoid
package:

```bash
mkdir -p dist && rm -f dist/*.plasmoid
(cd plasmoid && zip -r -X ../dist/ecoflow-dashboard-1.2.0.plasmoid contents metadata.json)
```

Check the package installs before uploading (installs into a sandbox, leaving the
system copy untouched):

```bash
TMP=$(mktemp -d)
XDG_DATA_HOME=$TMP kpackagetool6 -t Plasma/Applet -i dist/ecoflow-dashboard-1.2.0.plasmoid
XDG_DATA_HOME=$TMP kpackagetool6 -l -t Plasma/Applet | grep ecoflow
QT_QPA_PLATFORM=offscreen XDG_DATA_HOME=$TMP timeout 25 \
    plasmoidviewer -a io.github.olexanderboychuk.ecoflowdashboard mock   # renders the packaged copy
rm -rf $TMP
```

The plasmoid needs the data-engine plugin installed to show live data, so the
listing has to say that plainly. The plugin is `plasma_engine_ecoflow.so`,
installed by `cmake -B build && cmake --build build && sudo cmake --install build`.

## Form fields

Field labels and the mandatory `*` markers are the store's own wording.

| Field | Value to enter |
| --- | --- |
| `*` Product Name (4 letters min.) | `EcoFlow Dashboard` |
| `*` Category | Linux/Unix Desktops › Desktop Extensions › KDE Plasma Extensions › **Plasma 6 Extensions › Plasma 6 Applets** |
| `*` Product Description | the long block under "Description" below |
| Version | `1.2.0` |
| Link to Source/Code | `https://github.com/olexanderboychuk/ecoflow-dashboard` |
| Product Original or Modification | **Original** |
| License | **MIT License** |
| Credit for CC-BY licenses | leave empty (MIT, not CC-BY) |
| Tags | `ecoflow` `battery-monitor` `power-station` `energy` `solar` `telemetry` |
| Product Logo (optional, 20×20–2000×2000, ≤ 2 MB) | none in the repo — the widget draws the Plasma theme icon `battery-charging`, so leave it empty or supply a separate PNG |
| `*` Gallery Pictures (≤ 5 MB, max 5) | `docs/screenshots/dashboard.png` (680 × 1240, 452 KiB) and `docs/screenshots/compact.png` (294 × 192, 33 KiB) |
| Link to your product homepage | `https://github.com/olexanderboychuk/ecoflow-dashboard` |
| Your Product on Facebook / on X | leave empty |
| Files (upload step) | `dist/ecoflow-dashboard-1.2.0.plasmoid` (31 KiB) |

Source-link requirement: the store wants a repository of fully extracted source
(not an archive) that establishes author and license. This repo carries `LICENSE`
(MIT) plus an MIT SPDX header on every source file, and `plasmoid/metadata.json`
declares the same, which is what that check looks for.

Short summary variant, if the form shows a separate summary/one-line box:

> Live stats for an EcoFlow power station in the Plasma panel: SOC, watts in and
> out, every port, battery health, power history. Reads the signed EcoFlow Open
> API directly from your desktop — no server, no relay.

`plasmoid/metadata.json` already carries `KPlugin.Version` 1.2.0, `X-Plasma-API-Minimum-Version: 6.0`,
`X-Plasma-MainScript: ui/main.qml`, MIT, and the GitHub `Website`, so the package
metadata matches the form.

## Description (rich text)

```
Live telemetry from an EcoFlow power station, on the KDE Plasma 6 panel.

WHAT YOU GET
• Compact SOC ring in the panel; the ring colour changes at 60 % and 20 %.
• Detail panel: state (Charging / Discharging / Idle), kWh remaining, input →
  battery → output flow, power history chart, SOH, cycles and cell voltage delta,
  and the lifetime charged total.
• Per-port watts: AC out, AC in, solar, car, USB-C, USB-A, XT150 (×2), wireless.
  Idle ports are dimmed; values the device does not report show as —, never a
  fabricated zero.
• Optional rows behind Configuration checkboxes (default off): cell / BMS / MOS /
  MPPT temperatures, AC voltage, current, frequency, charge limit, discharge
  floor, X-Boost, standby, and every battery pack.
• Device switcher in the widget header: a chip with the current station (serial
  masked to its last four characters) opens a sheet of all devices on your
  account — pick one, no serial typing, no settings dialog. Refresh re-reads the
  list immediately.

REQUIRES
KDE Plasma 6 and the EcoFlow data-engine plugin. THE PLASMOID ALONE WILL NOT
SHOW LIVE DATA: the plugin is C++ and must be built and installed from the
repository:

    git clone https://github.com/olexanderboychuk/ecoflow-dashboard
    cd ecoflow-dashboard
    cmake -B build && cmake --build build && sudo cmake --install build

Qt 6, CMake >= 3.16 and a C++17 compiler are needed. After installing, restart
the shell if the widget does not appear: plasmashell --replace.

You also need an access key and secret key from the EcoFlow developer portal
(https://developer.ecoflow.com/), plus your device serial. The default API host
is api-e.ecoflow.com (European accounts); set the host field for other regions.

Tested on the DELTA and RIVER families: DELTA 2, DELTA 2 Max, DELTA 3, DELTA 3
Plus, DELTA 3 Max Plus, DELTA 3 1500, DELTA Max, DELTA Mini, DELTA Pro, DELTA Pro
3, DELTA Pro Ultra (and Ultra X), RIVER 2, RIVER 2 Max, RIVER 2 Pro, RIVER 3,
RIVER 3 Plus, RIVER Max, RIVER Pro, RIVER Mini. Unit scaling is applied per
family, and only the ports that family reports are shown. An unlisted model
falls back to detecting the family from the raw key shape, which shows every
port row rather than hiding real ones.

PRIVACY
Your keys are stored only in Plasma's own configuration on your machine. The
widget makes signed HTTPS requests straight to the EcoFlow API host you
configure; nothing is stored, forwarded or analysed by this project, and nothing
is logged.

PREVIEW WITHOUT KEYS
plasmoidviewer -a io.github.olexanderboychuk.ecoflowdashboard mock
renders the whole panel from synthetic telemetry, no keys, no network.

SUPPORT
Source, tests, signing details and install instructions:
https://github.com/olexanderboychuk/ecoflow-dashboard
```

## Changelog field

```
1.2.0 — device switcher in the widget header (chip + device sheet, serial
masked, current device first, instant refresh); family profiles for 19 DELTA
and RIVER models with per-family unit scaling; port rows limited to the ports
the detected family reports, with raw-key-shape fallback for unlisted models;
family provenance published and implausible derived energy readings rejected;
detail panel redesign with charge/discharge state detection fixes.

1.1.0 — desktop notifications for charging, discharging, full charge and low
charge level.

1.0.0 — first release: compact SOC ring, detail panel (flow, ports, power
history, health, lifetime total), signed EcoFlow Open API data engine, offline
test binaries.
```

## Steps

1. Log in at https://www.opendesktop.org/login/ (OpenDesktop account — the store
   is opendesktop.org's KDE front, not accounts.kde.org; Codeberg/GitHub/Google
   sign-in available. An old GitHub-linked account needs "reset password" first.)
2. Open **`https://store.kde.org/product/add`** ("Add Product", the `+` item in
   the top-right user menu; it is not rendered when logged out).
3. Category: Linux/Unix Desktops › Desktop Extensions › KDE Plasma Extensions ›
   Plasma 6 Extensions › **Plasma 6 Applets** (`store.kde.org/browse?cat=706`).
   Do not use the Plasma 5 categories — a `X-Plasma-API-Minimum-Version: 6.0`
   package filed under a Plasma 5 category is what moderators reject.
4. Fill the fields above, upload the two gallery pictures, then upload
   `dist/ecoflow-dashboard-1.2.0.plasmoid` in the files step.
5. Submit for moderation. The sandbox `kpackagetool6` / `plasmoidviewer` run
   above is the same check they perform.
6. Edit or re-upload later at `https://store.kde.org/u/olexanderboychuk/products`.

After approval the entry is installable from Plasma: Discover → Get New
Widgets, or from the terminal:
`kpackagetool6 -t Plasma/Applet -g io.github.olexanderboychuk.ecoflowdashboard`
