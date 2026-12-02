# Security Policy

## What this project touches

The EcoFlow Dashboard plasmoid handles two credentials — your EcoFlow **access
key** and **secret key** — and uses them to sign HTTPS requests to the EcoFlow
API host you configure. Everything else is display only.

The credential path is the part worth reporting:

- `engine/ecosign.cpp` — canonical string, HMAC-SHA256 sign, nonce, timestamp
- `engine/ecoclient.cpp` — request construction, the `accessKey`/`nonce`/`timestamp`/`sign` headers
- Key storage — Plasma's configuration file on your machine (the standard
  plasmoid settings file), plus the `ECOFLOW_ACCESS_KEY` / `ECOFLOW_SECRET_KEY`
  environment fallback used by `ecoflowprobe`, `plasmoidviewer` and tests
- Input handling — every reply is parsed as JSON; anything absent renders as `—`

## Reporting a vulnerability

Use GitHub's private reporting: on the repository's **Security** tab choose
**Report a vulnerability**. That keeps the report private until a fix exists.
For anything non-sensitive, open a normal issue.

Please include:

- the file and line you believe is affected
- what an attacker would need (a local config file? a MITM position? a crafted API reply?)
- the affected commit (`git log --oneline -1` output)

## What must NOT be in a report

Never paste an access key, secret key, or a `sign` value taken from a real
account. Redact the serial number of a device you own — it identifies your
station. The public test vectors in `engine/ecosign.h` and
`tests/signing_test.cpp` are EcoFlow's published documentation values; those are
fine to discuss.

No tool in this repository prints keys, and nothing is written to a log. If you
find a path that does echo credentials, that is a vulnerability — report it.

## Scope

In scope: credential handling, signed-request construction, JSON reply parsing,
the engine plugin's install footprint, and the UI's rendering of untrusted API
values.

Out of scope: the EcoFlow cloud API itself, your account's app permissions,
rate limits, and Plasma's configuration storage (shared with every other
plasmoid).

## Affected versions

| Version | Supported |
| --- | --- |
| 1.0.0 | yes |
| main (unreleased) | yes |

Fixes ship as a tagged release, with the signing and normalisation tests
extended in the same commit.
