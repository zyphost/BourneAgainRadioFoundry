<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 The RadioFoundry Authors -->

# Large Caller ID Sizes Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Settings > Display > Large caller ID becomes Off / Small / Medium / Max: Small and Medium draw the large
callsign at half and three quarters of the size that fits.

**Architecture:** The setting becomes a four-value list stored in `disp_flags` bit 1 plus bits 3-4. The size rule
(`ui_big_caller_size`) still returns Max and the screens still decide their layout on it; a new
`ui_big_caller_level(ch, today_h)` turns Max into the height drawn at each of the three draw sites.

**Tech Stack:** C (core/ui, core/settings), host tests (radioCoreTest, uiFlowTest with the layout check).

**Spec:** `docs/superpowers/specs/2026-12-21-caller-size-levels-design.md` (sizes) and
`2026-12-20-big-caller-design.md` (the size rule)

## Global Constraints

- Off by default. Max draws exactly as the On of before (the existing flows pass unchanged with `bigcaller:on`).
- Height drawn: Max * 1/2 (Small), * 3/4 (Medium), * 1 (Max); at least `(3 * today_h + 1) / 2`, at most Max.
- Layout decisions on Max: the 1.5 times rule, dual watch's history line, the DMR call screen's rest of the name.
- Storage: `disp_flags` bit 1 on; bits 3-4 `SETTINGS_DISP_BIG_SIZE_*`: 0 Max, 1 Small, 2 Medium, 3 reads Max. Bit 1
  alone (a record from before) reads Max. `UI_SET_BIG_CALLER` 0 Off, 1 Small, 2 Medium, 3 Max; 0 clears bits 3-4.
- Labels "Small", "Medium", "Max" with keys `SET_VALUE_CALLER_SMALL`, `_MEDIUM`, `_MAX`, translated in es, fr, it, zh.
- SPDX headers, US English, zero warnings, tabs, comments say why; no radio names in generic docs.
- Build env: `export RFOUNDRY_THIRD_PARTY=/home/aarong/code/zyphost/BourneAgainRadioFoundry/third_party`. Delete a
  host test binary before rebuilding it after a header change.

## Review Focus

- A screen where half of Max is under 1.5 times the usual font (dual watch on a small panel): the floor, not Off.
- Dual watch at Small: the history line kept exactly when it is at Max.
- A record from before the sizes (bit 1 set, bits 3-4 clear): Max.
- The DMR call screen at Small with the rest of the name: the pair centered, nothing overlapping.
- The YSF call screen with Large caller ID at Small: the callsign scaled, the lines under it unchanged.

---

### Task 1: The setting's sizes

**Files:** `core/settings/settings.h`, `core/ui/ui_svc.h`, `core/ui/ui_svc_storage.c`, `core/ui/ui_app.c`,
`core/ui/ui_menus.c`, `core/ui/ui_screens.{c,h}`, `tests/host/sim/ui_sim.c`, `core/ui/lang/*.po`,
`tests/host/radioCoreTest.c`, `tests/host/uiFlowTest.c`.

**Interfaces:** Produces `void ui_big_caller_set(uint8_t level)` (0..3), `uint8_t ui_big_caller_level_get(void)`;
`ui_big_caller_on()` stays (level != 0). Simulator `bigcaller:off|on|small|medium|max`.

- [ ] **Step 1: Failing tests.** radioCoreTest: each of 0..3 round-trips; 1 and 2 set bits 3-4, 3 leaves them 0;
  0 clears bits 1, 3, 4 and keeps bits 0 and 2; a record with bit 1 alone reads 3. uiFlowTest
  `big_caller_setting_checks`: the row cycles Off, Small, Medium, Max (`expect:set<id>=1..3`), `bigcaller:medium`
  sets 2.
- [ ] **Step 2: Run** them: FAIL.
- [ ] **Step 3: Implement** (TOGGLE to LIST with `v_big_caller`); `tools/i18n.py --sync`, translations.
- [ ] **Step 4: Run** `make -C tests/host -j4 radioCoreTest uiFlowTest` and both: PASS.
- [ ] **Step 5: Commit** `Settings: Large caller ID sizes Small, Medium, Max`.

### Task 2: The height drawn

**Files:** `core/ui/ui_screens.{c,h}`, `tests/host/uiFlowTest.c`.

**Interfaces:** Produces `int ui_big_caller_level(int ch, int today_h)`; used in `call_big_caller`,
`air_big_caller`, `ui_dual_big_caller` after their layout decisions.

- [ ] **Step 1: Failing tests,** uiFlowTest `big_caller_level_checks` on 160x128, 240x320i10x5, 320x240 with the
  layout check: DMR call screen and YSF call screen at small / medium / max: heights within 1 px of Max/2, 3*Max/4,
  Max (Max measured with `bigcaller:max`); dual pair at small on 240x320i10x5: the floor applied where Max/2 is under
  it, the history line as at Max.
- [ ] **Step 2: Run** them: FAIL.
- [ ] **Step 3: Implement** `ui_big_caller_level` and its three calls.
- [ ] **Step 4: Run** `make -C tests/host -j4 run-ui run-ui-layout`: all PASSED, 0 layout problems.
- [ ] **Step 5: Commit** `UI: Large caller ID draws at its size`.

### Task 3: Docs, size, CI

**Files:** `docs/spec/ui.md` 2.7, `docs/spec/settings-store.md`, `docs/user/17-settings.md` and the Chinese copy,
`docs/ux/dual-watch.md` 3.3, `CHANGELOG.md`, `FORK.md`, the gallery's Display page.

- [ ] **Step 1:** docs; `python3 tools/check_doc_links.py`, `python3 tools/check_generic.py`.
- [ ] **Step 2:** `make -C tests/host ui-gallery`; commit only the pages it changes.
- [ ] **Step 3:** `tools/ci.sh --quick` for the two radios in use: all checks passed; `rm -rf build/ci`.
- [ ] **Step 4: Commit** `Docs: Large caller ID sizes`.
