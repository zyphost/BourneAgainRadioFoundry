<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 The RadioFoundry Authors -->

# YSF Call Screen Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Settings > Display > YSF call screen: a played YSF voice call takes over the single-channel view as a DMR
call does, the callsign large (as large as fits with Large caller ID on).

**Architecture:** A predicate `ysf_call_screen(v)` beside `dmr_call_screen(v)` in `ui_screens.c` routes Home to a new
`draw_ysf_call(v, s)` modeled on `draw_dmr_call`'s receive half. The callsign goes through the Large caller ID helpers
when that option is on. The setting is `disp_flags` bit 2, behind `CONFIG_YSF_CALL_SCREEN`.

**Tech Stack:** C (core/ui), host tests (radioCoreTest, uiFlowTest with the layout check).

**Spec:** `docs/superpowers/specs/2026-12-21-ysf-call-screen-design.md` (and `2026-12-20-big-caller-design.md` for the
size rules)

## Global Constraints

- Off by default; off: every screen as before (gallery byte-identical apart from the Display settings pages).
- Shown only while a YSF voice call plays: `RADIO_YSF_RX`, `RADIO_YSF_PLAYED`, not `RADIO_YSF_DATA`, the radio not
  transmitting, not in hotspot mode, not in dual watch (dual watch draws its own view first).
- `CONFIG_YSF_CALL_SCREEN` (`?= $(CONFIG_YSF)`; C code under `CONFIG_YSF && CONFIG_YSF_CALL_SCREEN`),
  `SETTINGS_DISP_YSF_CALL 0x04u`, `UI_SET_YSF_CALL_SCREEN` after `UI_SET_BIG_CALLER`. Label "YSF call screen";
  es "Pantalla de llamada YSF", fr "Écran d'appel YSF", it "Schermata chiamata YSF", zh "YSF 通话屏幕".
- SPDX headers, US English, zero warnings, tabs, comments say why; no radio names in generic docs.
- Build env: `export RFOUNDRY_THIRD_PARTY=/home/aarong/code/zyphost/BourneAgainRadioFoundry/third_party`. Delete a
  host test binary before rebuilding it after a header change.

## Review Focus

- The callsign arrives after the call starts (late entry): "DN: ?" first, then the callsign, the size following it.
- A call on another DG-ID, a data call, our own echo through a hotspot: Home as today (own echo: a call like others).
- The call ends: Home with its last-heard lines, at once.
- Large text on: the call screen still shows (none of Large text's views).
- A long callsign with a suffix (`Q1ABC/P`): the large text is the callsign's word with a digit, never cut.

---

### Task 1: The setting

**Files:** `config/features.mk`, `core/config.h`, `core/settings/settings.h`, `core/ui/ui_svc.h`,
`core/ui/ui_svc_storage.c`, `core/ui/ui_app.c`, `core/ui/ui_menus.c`, `core/ui/ui_screens.{c,h}`,
`tests/host/sim/ui_sim.c`, `core/ui/lang/*.po`, `tests/hil/features.toml`, `tests/host/radioCoreTest.c`,
`tests/host/uiFlowTest.c`.

**Interfaces:** Produces `void ui_ysf_call_set(bool on)`, `bool ui_ysf_call_on(void)` (ui_screens.h, under
`CONFIG_YSF && CONFIG_YSF_CALL_SCREEN`); simulator key `ysfcall:on|off`.

- [ ] **Step 1: Failing tests.** radioCoreTest: `UI_SET_YSF_CALL_SCREEN` stores bit 2 of `disp_flags`, keeps bits 0
  and 1. uiFlowTest `ysf_call_setting_checks`: Settings > Display shows "YSF call screen" under "Large caller ID";
  OK toggles it (`expect:set<id>=1`).
- [ ] **Step 2: Run** them: FAIL (no such id).
- [ ] **Step 3: Implement** as Large caller ID's setting is wired (the same files); `python3 tools/i18n.py --sync`.
- [ ] **Step 4: Run** `make -C tests/host -j4 radioCoreTest uiFlowTest` and both: PASS.
- [ ] **Step 5: Commit** `Settings: YSF call screen (Display), off by default`.

### Task 2: The screen

**Files:** `core/ui/ui_screens.c`, `tests/host/uiFlowTest.c`.

**Interfaces:** Consumes Task 1's `ui_ysf_call_on()`, the Large caller ID helpers (`ui_big_caller_on`,
`ui_big_caller_text`, `ui_big_caller_size`, `ui_big_caller_draw`), `sb_ysf_callsign`, `sb_range`, `draw_meter`,
`call_line`, `ui_draw_top`, `ui_draw_hint`.

- [ ] **Step 1: Failing tests,** uiFlowTest `ysf_call_screen_checks` on 160x128, 240x320i10x5 and 320x240, each with
  the layout check: with `ysfcall:on`, `dlmode:ysf ysfrx:Q1ABC,12` shows the callsign in at least the large font's
  height, "DN", "DG-ID 12" and "PTT replies", and not the channel's frequency; with `bigcaller:on` too, the callsign
  at least 1.5 times the large font where the screen has room (all three classes); `ysfgps:` adds the distance;
  `ysfrx:-,12` shows "DN: ?"; `,o` (another DG-ID), data and `ysfcall:off`: Home (the frequency shown); after
  `ysfrxend`, Home with the last-heard callsign; Large text on: the call screen.
- [ ] **Step 2: Run** them: FAIL.
- [ ] **Step 3: Implement** `static bool ysf_call_screen(const radio_view_t *v)` and
  `static void draw_ysf_call(const radio_view_t *v, const ui_state_t *s)` beside the DMR ones; Home calls them where
  it calls `dmr_call_screen` / `draw_dmr_call`. Title: the channel's name. Lines under the callsign: "DN" or "VW",
  "DG-ID nn", " late" with `RADIO_YSF_LATE`; the caller's range, else its position; the signal row when it fits;
  hint "PTT replies".
- [ ] **Step 4: Run** `make -C tests/host -j4 run-ui run-ui-layout`: all PASSED, 0 layout problems.
- [ ] **Step 5: Commit** `UI: the YSF call screen`.

### Task 3: Docs, size, CI

**Files:** `docs/spec/ui.md` (2.7), `docs/spec/settings-store.md`, `docs/user/17-settings.md` and the Chinese copy,
`docs/build-config.md`, `docs/feature-matrix.md` (`tools/boards.py docs`, the fork's cost row), `FORK.md`,
`CHANGELOG.md` (#37's entry), the gallery (Display settings pages only).

- [ ] **Step 1:** docs; `python3 tools/check_doc_links.py`, `python3 tools/check_generic.py`.
- [ ] **Step 2:** sizes on vs off for both radios; `make -C tests/host ui-gallery`, commit only the pages it changes.
- [ ] **Step 3:** `tools/ci.sh --quick` for the two radios in use: all checks passed; `rm -rf build/ci`.
- [ ] **Step 4: Commit** `Docs: the YSF call screen`.
