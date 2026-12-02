# Battery notifications — EcoFlow Dashboard plasmoid

Date: 2026-12-02 · Status: approved design (short doc) · Scope: small change, QML + config only

## Intent

The widget should tell the user when the power station starts charging, starts discharging, reaches full charge, or drops to a low battery level, without the popup being open.

## Goals

- Four desktop notifications: charging started, discharging started, fully charged, low energy.
- Fire on transitions only, once per cycle, never on plasmoid start, while offline, while the
  engine reports an error, or in mock preview.
- Low threshold configurable, 5–50 %, default **20 %**.
- "Fully charged" means the device's reported charge limit (`maxChgSoc`), falling back to 100 %
  when it is unreported, so a charge-limited pack still notifies.
- Each event can be switched off in Configuration; all four default on.
- Clicking a notification opens the widget.
- Follow Plasma's system-notification settings (KNotification, `plasma_workspace` / `notification`).

## Non-goals

- No engine, signing, key-contract, or test changes: the engine already publishes `state`,
  `soc`, `maxChgSoc`, `online`, and `error`, and the applet QML runs whenever the plasmoid exists.
- No history of past notifications, no custom sounds, no notification actions beyond "Open".
- No notification while the widget is unconfigured.

## Anti-goals

- Spamming on every poll, after every plasmashell restart, or while offline.
- Notifying during `mock` preview; the preview must stay silent.
- Duplicating the state machine in C++.

## Approaches considered

1. **QML-only, with the transition decisions in a pure JS module — chosen.** `notify.js`
   decides which events a sample produces; `Notifications.qml` owns the KNotification objects.
   The decisions can be exercised with Node, without a Plasma session.
2. **Engine-side notifications in C++.** Rejected: duplicates the UI's state tracking, adds
   KNotification to the engine, and still only runs while the plasmoid exists.
3. **One generic "state changed" notification.** Rejected: four distinct events were asked for,
   and full/low need their own thresholds and latches.

## The how (my calls, yours to correct)

- `plasmoid/contents/ui/notify.js`: pure functions, no Qt imports.
  - `initial()` → `{ state: "", soc: -1, primed: false, lowArmed: true, fullArmed: true }`.
  - `step(prev, d, lowSoc)` → `{ next, events }`, where `events` is a list of
    `"charging" | "discharging" | "full" | "low"`.
  - Ignore samples that are not online, carry an `error`, or have no SOC.
  - The first valid sample only primes the state; it never produces an event.
  - `fullSoc = maxChgSoc > 0 ? maxChgSoc : 100`.
  - Charging started: state becomes `charging` while `soc < fullSoc`.
  - Discharging started: state becomes `discharging`.
  - Fully charged: SOC crosses `fullSoc` upward; rearmed when SOC drops below it.
  - Low energy: SOC at/below `lowSoc` while not charging, once per discharge cycle; rearmed
    when SOC rises `lowSoc + 2` or more.
- `plasmoid/contents/ui/Notifications.qml`: `Item` with `required property var values`,
  `active`, four event switches, `lowSoc`, and `signal activated()`. Holds the `notify.js`
  state, creates a `Notification` per event (`componentName: "plasma_workspace"`,
  `eventId: "notification"`, `autoDelete: true`), sets title/text/icon/urgency, then
  `sendEvent()`. Low battery uses `Notification.HighUrgency`; the rest Normal. Default
  action emits `activated()`. Title = device name or "EcoFlow Dashboard"; body carries SOC
  and, when reported, time to full/empty.
- Icons: `battery-good-charging` (charging), `battery-good` (discharging),
  `battery-full-charged` (full), `battery-caution` (low).
- `main.qml`: instantiate `Notifications` with `values: root.d`,
  `active: root.configured && !root.mockMode`, the four switches and `lowSoc` from
  `Plasmoid.configuration`, and `onActivated: Plasmoid.activated()`.
- `config/main.xml`: new `Notifications` group — `notifyCharging`, `notifyDischarging`,
  `notifyFull`, `notifyLow` (Bool, true) and `lowSoc` (Int, 20).
- `config/config.qml`: a third category, "Notifications", source
  `config/ConfigNotifications.qml`, icon `preferences-desktop-notification`.
- `config/ConfigNotifications.qml`: four checkboxes and a 5–50 % SpinBox (step 5), the
  threshold disabled while low is off.

## What is left to the builder

Exact notification wording (whether to include time-to-full/empty in every body), and the
icon choice for "discharging started". No CMake change. The plumbing of a `Notification`
instance into `sendEvent()` is verified against the installed `org.kde.notification` module.

## Verification

1. `node tests` for the pure decision table (run ad hoc against `notify.js`): startup priming,
   charge/discharge transitions, full at the charge limit, one low event per cycle, offline
   and error samples ignored.
2. `cmake --build build && ctest --test-dir build --output-on-failure` — the four existing
   tests still pass (nothing engine-side changed).
3. `qmllint` on the new and changed QML files.
4. `plasmoidviewer -a io.github.olexanderboychuk.ecoflowdashboard mock` — the widget renders
   and mock mode stays silent.
5. Manual in a Plasma session (real device or a synthetic feed): exactly one notification per
   transition, none at startup, low once per discharge cycle, full at the configured limit;
   Configuration toggles and threshold persist.
