# KDE Store submission — EcoFlow Dashboard

Ready-to-paste content for the store listing at [store.kde.org](https://store.kde.org/).
The store needs a KDE account login, so the form itself cannot be filled from a
script. Everything below is the text to paste, and the package to upload.

## Package file

The `.plasmoid` file is a zip of the plasmoid contents with `metadata.json` at the
root — **not** the C++ engine plugin, which cannot be shipped in a plasmoid
package:

```bash
cd plasmoid && zip -r /tmp/ecoflow-dashboard-1.0.0.plasmoid contents metadata.json
```

The plasmoid needs the data-engine plugin installed to show live data, so the
listing has to say that plainly. The plugin is `plasma_engine_ecoflow.so`,
installed by `cmake -B build && cmake --build build && sudo cmake --install build`.

## Form fields

| Field | Value |
| --- | --- |
| Title | EcoFlow Dashboard |
| Short description / summary | Live stats for an EcoFlow power station in the Plasma panel: SOC, watts in and out, every port, battery health, power history. Reads the signed EcoFlow Open API directly from your desktop — no server, no relay. |
| Category | Plasma 6 → Applets / Widgets (the exact wording in the form may differ; pick the Plasma 6 widget category, not Plasma 5) |
| Version | 1.0.0 |
| License | MIT |
| Package file | `ecoflow-dashboard-1.0.0.plasmoid` |
| Screenshot | `docs/screenshots/dashboard.png` |

`plasmoid/metadata.json` already carries `KPlugin.Version` 1.0.0, `X-Plasma-API-Minimum-Version: 6.0`,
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
• Device discovery in the configuration dialog: pick your station from a dropdown
  instead of typing the serial.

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
Works with DELTA 2 Max, DELTA Pro and DELTA Pro 3.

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
1.0.0 — first release: compact SOC ring, detail panel (flow, ports, power
history, health, lifetime total), device discovery, signed EcoFlow Open API
data engine, 4 offline test binaries.
```

## Steps

1. Log in at store.kde.org with your KDE account.
2. Add new content, choose the Plasma 6 widget/applet category.
3. Paste the fields above, upload the `.plasmoid` file and the screenshot.
4. Submit for the store moderators' review — they check that the package
   installs and that the metadata declares the right Plasma version.
