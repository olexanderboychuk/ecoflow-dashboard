---
name: Feature request
about: A new metric, section, or behaviour
labels: enhancement
title: "[Feature] "
---

## What should change

Which section (compact ring, hero, flow, ports, chart, health, energy) and what
should appear in it.

## Is the data already published?

The UI reads only the normalized key set documented in `engine/ecomodel.h`. If
the metric you want is not in that contract, it has to come from a raw dotted key
in the device reply — for example `bms_bmsStatus.soh` (DELTA 2),
`ems.batteryStatus.soh` (DELTA Pro), or a flat `cms*` / `powGet*` key (DELTA Pro 3).

Paste the raw key and value from `ecoflowprobe --json` (serial redacted), so the
scaling can be asserted in `tests/model_test.cpp` in the same change.

## Units

What is the human unit for the value (W, V, °C, %, Wh, cycles, minutes), and
what should the widget show when the device reports nothing? The convention here
is `—`, never a fabricated zero.
