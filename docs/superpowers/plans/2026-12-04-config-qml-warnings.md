# Config QML Warnings Cleanup Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Remove config-page initial-property warnings and the undefined-to-bool warning without changing settings behavior.

**Architecture:** Add one shared `ConfigPage.qml` root that exposes the full `cfg_<key>` and `cfg_<key>Default` property surface from `main.xml`. Each config category uses this root and retains its own controls, bound to the inherited properties. Make the error-row visibility expression return a strict boolean when `values["error"]` is absent.

**Tech Stack:** Qt 6 QML, KDE Plasma 6 `KCM.SimpleKCM`, Node built-in test runner.

**Spec:** The user's Plasma logs and confirmed behavior in this conversation; config page currently opens and saves.

## Global Constraints

- Work directly on `main`; do not push or install.
- Preserve every existing setting name, default, category, and save behavior.
- Do not change the network engine based solely on `QIODevice::read (QSslSocket): device not open`; the client checks `reply->error()` before reading, and no root cause ties that warning to config loading.
- Do not change settings/UI design beyond config property wiring and the error visibility binding.

## Review Focus

- Every KConfig key and generated `Default` property is accepted by every page root; the regression test compares `main.xml` with the shared QML property surface.
- Each category still edits only its own settings and persists those changes.
- Missing `values["error"]` produces `visible: false`, never an undefined bool.
- The shared root remains a visual `KCM.SimpleKCM` item and does not cause the config page to disappear from the scene.
- Network/SSL failures remain reported by existing engine error handling and are not masked by this UI-only change.

---

### Task 1: Share the complete config property surface

**Files:**
- Create: `plasmoid/contents/ui/config/ConfigPage.qml`
- Modify: `plasmoid/contents/ui/config/ConfigGeneral.qml`
- Modify: `plasmoid/contents/ui/config/ConfigPanels.qml`
- Modify: `plasmoid/contents/ui/config/ConfigNotifications.qml`
- Test: `tests/config_ui_test.js`

**Interfaces:**
- `ConfigPage.qml` is the visual config-page base and declares `cfg_<name>` and `cfg_<name>Default` for every `<entry name="...">` in `plasmoid/contents/config/main.xml`.
- Each category page inherits `ConfigPage` and binds its existing controls to the inherited `cfg_*` properties.

- [x] **Step 1: Write the failing config contract test**

Add a Node test that reads `main.xml`, extracts each entry name, and asserts:
  - `ConfigPage.qml` declares both `property var cfg_<name>` and `property var cfg_<name>Default` for every entry.
  - all three category QML roots use `ConfigPage` rather than declaring a partial property surface.

Run: `node --test tests/config_ui_test.js`
Expected: FAIL because `ConfigPage.qml` does not yet exist.

- [x] **Step 2: Implement the shared config root**

Create `ConfigPage.qml` with an SPDX header and `KCM.SimpleKCM` root. Declare the two `var` properties per schema entry. Migrate the category pages to inherit `ConfigPage`; keep controls and category-specific behavior, replacing their page-local `cfg_*` properties with inherited config properties and explicit control bindings/handlers where aliases are no longer possible.

- [x] **Step 3: Run the config contract test**

Run: `node --test tests/config_ui_test.js`
Expected: PASS for all schema entries and all three category roots.

- [x] **Step 4: Verify QML syntax and existing tests**

Run: `qmllint plasmoid/contents/ui/config/ConfigPage.qml plasmoid/contents/ui/config/ConfigGeneral.qml plasmoid/contents/ui/config/ConfigPanels.qml plasmoid/contents/ui/config/ConfigNotifications.qml`
Expected: zero errors.

Run: `cmake --build build && ctest --test-dir build --output-on-failure && node --test tests/notify_test.js`
Expected: all C++ tests pass and 12 notification tests pass.

### Task 2: Make the error-row visibility binding boolean-safe

**Files:**
- Modify: `plasmoid/contents/ui/FullRepresentation.qml`
- Test: `tests/config_ui_test.js`

- [x] **Step 1: Add the failing binding regression assertion**

Extend the Node test to assert that the error-row visibility expression explicitly defaults a missing error value to an empty string and compares its length, rather than using the possibly undefined value as a boolean operand.

Run: `node --test tests/config_ui_test.js`
Expected: FAIL against the current `visible: full.configured && values["error"] && ...` expression.

- [x] **Step 2: Make the expression return a boolean**

Change the error row to use `visible: full.configured && (values["error"] ?? "").length > 0`.

- [x] **Step 3: Verify the regression test and QML**

Run: `node --test tests/config_ui_test.js`
Expected: PASS.

Run: `qmllint plasmoid/contents/ui/FullRepresentation.qml`
Expected: zero errors.

### Task 3: Final verification

- [x] Run `cmake -B build`.
- [x] Run `cmake --build build`; expect no warnings or errors.
- [x] Run `ctest --test-dir build --output-on-failure`; expect 5/5 pass.
- [x] Run `node --test tests/notify_test.js tests/config_ui_test.js`; expect all tests pass.
- [x] Inspect the diff to confirm no configuration schema, network, or signing behavior changed.
