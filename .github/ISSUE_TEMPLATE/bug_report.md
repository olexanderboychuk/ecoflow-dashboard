---
name: Bug report
about: The widget shows wrong data, an error string, or nothing
labels: bug
title: "[Bug] "
---

## Symptom

What you see in the panel, and what you expected.

## The error string, if any

The panel prints the engine's own failure text. Paste it verbatim — that is the
most useful line in the report:

- `access key and secret key are not configured`
- `network: …`
- `code 8521: …` (EcoFlow's own code and message)
- `unparsable reply`

## Versions

- Plasma: `plasmashell --version`
- Qt: `qml-qt6 --version`
- Distribution and how you installed: `cmake --install` or `kpackagetool6`

## Device and host

- Device model (DELTA 2 Max, DELTA Pro, DELTA Pro 3, other)
- API host you configured (default `api-e.ecoflow.com`)
- Poll interval (15–300 s, default 30)

**Redact your keys.** Redact the serial of your own device. Never paste an
access key, secret key, or a `sign` value.

## Does it work in mock mode?

```bash
plasmoidviewer -a io.github.olexanderboychuk.ecoflowdashboard mock
```

If the mock renders correctly, the UI is fine and the problem is keys, host, or
network.

## Does the probe work?

```bash
ecoflowprobe --list
ecoflowprobe --sn <your-serial>
```

Same code path the engine ships. Exit code `2` means missing keys/serial, `1`
means network or API failure, `0` means success. Paste the output with keys and
serial redacted.

## Steps

1. …
