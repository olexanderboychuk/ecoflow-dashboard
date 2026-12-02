# Detail panel redesign — EcoFlow Dashboard plasmoid

Date: 2026-12-02 · Status: approved design (short doc) · Scope: small change, QML + mock data only

## Intent

The detail panel (the plasmoid's full representation — the popup you open from the
panel) must look exactly like the design picture: dark card, header row, ring gauge
with a hairline beside the state text, INPUT → battery → OUTPUT flow, two port
columns, power history chart, three big health numbers, and the lifetime total at
the bottom. Nothing more, nothing re-arranged.

## Goals

- Section order and separators match the picture top to bottom: header · hero ·
  power flow · ports · power history · battery health · total charged.
- Hero: ring on the left, vertical hairline, then `Charging` / `2.1 kWh remaining`
  / `Fully charged` pill on the right.
- Port rows: boxed glyph, name, right-aligned watts. A reporting port is bold
  white; an idle (`0 W`) port is dimmed. No voltage hint line under AC out.
- Battery health is one row of three big numbers: SOH · Cycles · Cell delta.
- Total charged (lifetime) is one row: boxed glyph, label, bold value.
- The extra data the picture does not show (temperatures, charge limit / discharge
  floor, AC & X-Boost, extra packs, AC voltage hint) stays in the UI behind
  Configuration checkboxes that default **off**, so the panel opens as the picture.
- `plasmoidviewer -a io.github.olexanderboychuk.ecoflowdashboard mock` renders the
  picture's exact screen, so the match is checkable without EcoFlow keys.

## Non-goals

- No change to the normalized key contract (`engine/ecomodel.h`), the engine, the
  signing, the HTTP client, or the compact representation.
- No cards, shadows, background fills, or palette changes: hairlines, Kirigami
  Theme roles, and Kirigami.Units spacing, as the rest of the widget does.
- No literal pixel sizes from the picture: it is ~800 px wide, the popup is 340 px.
  The layout, hierarchy, and relative sizes are reproduced at Plasma's width.

## Anti-goals

- Deleting sections the user configured in order to match the picture.
- Panel that looks like the picture only after toggling settings.
- Engine-side key additions for a purely visual change.

## Approaches considered

1. **Rewrite the existing components in place — chosen.** `FullRepresentation.qml`
   becomes the picture's sequence; `Gauge`, `PortRow`, `MetricRow`, config files
   adapt. Engine and key contract untouched; components already ~80 % of the way
   there; one panel to maintain.
2. **A new `DesignRepresentation.qml` beside the old panel**, switch
   `fullRepresentation` to it. Trades two panels to maintain, duplicated components,
   and toggles serving two layouts. Rejected: no need to keep the old look.
3. **Engine-side additions** (new normalized keys, `model_test` fixtures). Rejected:
   every value the picture needs is already published (`soc`, `energyWh`, `inW`,
   `outW`, `soh`, `cycles`, `maxVolDiffV`, `chgWh`), and chart history lives in QML.

## The how (my calls, yours to correct)

- **Header** — unchanged: status dot, device name, `Updated now`, gear. The mock's
  device name becomes `EcoFlow DELTA 2 Max` so the header reads as the picture.
- **Hero** — `RowLayout`: `Gauge`, 1 px vertical hairline (`full.line`), text
  column. Ring thickness drops to ~7 % of the gauge size, bolt sits near the top
  inside the ring, percentage stays large DemiBold.
- **Ports** — `PortRow` loses the `hint` line; value colour/weight depends on the
  reading (`0 W` → disabledTextColor, Normal; > 0 → textColor, DemiBold). Input
  column left, output column right, hairline between: as today.
- **Battery health** — one `MetricRow` of three items, values at
  `smallFont.pixelSize * 1.6` DemiBold, labels small disabled, hairline separators
  (already drawn by `MetricRow`).
- **Total charged** — `Glyph { box: true }` + label + bold value in one row.
- **Config** — new entries `showTemps`, `showLimits`, `showAcBoost` (Bool, default
  false) in the `Panels` group of `config/main.xml`; `showPacks` default → false;
  `showFlow`/`showChart`/`showHealth`/`showPorts`/`showEnergy` default stay true.
  `ConfigPanels.qml` gets a checkbox per new key, listed below the picture's five,
  under a label saying they are off by default.
- **Heights** — `main.qml` keeps `Layout.preferredHeight: 620`; the popup shows
  every enabled section (`inPopup`), so the picture's full screen is reachable.
  The desktop height thresholds are re-measured against the new section heights:
  flow ≥ 170, ports ≥ 320, chart ≥ 450, health ≥ 530, energy ≥ 600, plus the new
  extras above the energy row.
- **Mock** — retune `mockRaw(step)` in `engine/ecoflowengine.cpp` to the picture's
  scenario, with a gentle sine so the chart still moves: SOC 100 (ring full, badge
  `Fully charged`), in 256 W, out 256 W, solar 0, AC in 256, car 0, USB-C 0, AC out
  256, USB-A 0, XT150 0, wireless 0, SOH 99, cycles 75, maxVolDiff 64, cell temps
  24–31, BMS 28, MOS 34, MPPT 36, `fullCap` 41016 mAh at 51.2 V (2.1 kWh, so the
  hero reads `2.1 kWh remaining`), `accuChgEnergy` 164300, `accuDsgEnergy` 98000.
  Ramp the first few samples from 0 so the chart shows the rise as in the picture.
  Key names stay the same, so `model_test` keeps passing; the fixtures themselves
  are not touched.

## What is left to the builder

Exact font sizes, ring thickness, and arrow lengths are tuned by eye against the
picture in `plasmoidviewer`. Spacing stays `Kirigami.Units`; colours stay Theme
roles. No new files, no CMake change.

## Verification

1. `cmake --build build && ctest --test-dir build --output-on-failure` — all four
   tests pass.
2. `./build/tools/ecoflowprobe --json` still returns the same normalized keys.
3. `plasmoidviewer -a io.github.olexanderboychuk.ecoflowdashboard mock`, side by
   side with the picture: section order, hero hairline, dimmed idle ports, three
   health numbers, chart axes and legend, lifetime row.
4. Configuration: new checkboxes default off; switching them on appends the extra
   rows below the picture's content; switching picture sections off hides them.
