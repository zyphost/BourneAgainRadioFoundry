<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 The RadioFoundry Authors -->

# Extra-large Caller Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Settings > Display > Large caller ID: while a call is played, the caller's callsign takes the room the
screen can spare, at the largest size that fits, on the DMR call screen, Home (YSF, P25, NXDN) and dual watch.

**Architecture:** The splash's smooth glyph scaler moves to `core/ui/gfx_scale.c` (`gfx_text_scaled`, a coverage
callback), shared by the splash and the new `ui_big_caller_*` helpers in `ui_screens.c`. Each screen asks
`ui_big_caller_size` for the height the callsign would get in its room; 0 means "keep today's layout". The setting is
bit 1 of `disp_flags`, behind `CONFIG_BIG_CALLER`.

**Tech Stack:** C (core/ui), host tests (gfxTest, uiFlowTest), uiSim gallery and layout check, debug link view keys.

**Spec:** `docs/superpowers/specs/2026-12-20-big-caller-design.md`

## Global Constraints

- Off by default; with the option off every screen draws exactly as today (gallery images byte-identical).
- Only while a call is played: DMR `RDMR_RX` (not `RDMR_RX_OTHER`), an air call with `played` (YSF voice, P25,
  NXDN), a dual pane or slot with `rx`. Never while transmitting, never in the large-text views.
- The large text: the caller's name text without its destination (a dual pane's caller: its last text alternate);
  its first word when that word has a digit, else the whole name; P25/NXDN Home: the source ID number. Nothing large
  until that text is non-empty (and for P25/NXDN until `src != 0`).
- Size: the largest cell height whose width fits and whose height fits the room; used only when at least 1.5 times
  the font the screen uses for the caller today, else today's layout. Never cut or ellipsized.
- Dual watch: one history line (the newest, `hist[0]`) kept under the callsign when the callsign is still at least
  3 times the small font's height with that line taken; else no history.
- Colors: `ui_col.caller_live`; an emergency DMR call `ui_col.warn`. Smooth edges (the AA text's two edge shades,
  `gfx_pixel_edge`) only where smoothed fonts are on and the theme is not one-color; else two colors only.
- `CONFIG_BIG_CALLER` (default y), `disp_flags` bit 1 `SETTINGS_DISP_BIG_CALLER 0x02u`, `UI_SET_BIG_CALLER` after
  `UI_SET_VOICE_EQ`. Label "Large caller ID", translated in es, fr, it, zh.
- The splash draws exactly as before (its gallery images byte-identical).
- Drawing the large callsign under 10 ms a frame on the 160x128 radio, measured on the radio over the debug link
  (`ui.draw_us`) before merge.
- SPDX headers, US English, zero warnings, tabs, comments say why; no radio names in generic docs.
- Build env: `export RFOUNDRY_THIRD_PARTY=/home/aarong/code/zyphost/BourneAgainRadioFoundry/third_party`. Delete a
  host test binary before rebuilding it after a header change.

## Review Focus

- The caller text changes mid-call (the ID first, the name later): the size is computed each frame from the current
  text (Task 4, a flow with `call:` then the name arriving).
- A callsign with a slash, `VE3/Q1ABC`, or a long one: drawn whole, smaller (Task 3, unit case).
- Two receivers with a call on each: the heard pane's callsign; the other pane's row 2 unchanged (Task 4).
- Large text on together with Large callsign: the large-text views unchanged (Task 4, a flow).
- An emergency DMR call: the callsign in the warning color (Task 5).

---

### Task 1: The shared glyph scaler

**Files:**
- Create: `core/ui/gfx_scale.c`, declarations in `core/ui/gfx.h`
- Modify: `core/ui/ui_splash_barf.c` (its `coverage`/`text_smooth` loop goes to the new file; `put` stays),
  `core/ui/gfx.c` (export the AA edge pixel), `tests/host/Makefile` (`UI` gains `gfx_scale.c`)
- Test: `tests/host/gfxTest.c`

**Interfaces:**
- Produces: `typedef void gfx_cover_fn(int x, int y, int c, void *ctx);` and
  `int gfx_text_scaled(const font_t *f, int x, int y, const char *t, int ch, gfx_cover_fn *plot, void *ctx);`
  — coverage 0..256 per pixel, `plot` called for c > 0, returns the x after the text (cell width `f->w * ch / f->h`).
- Produces: `void gfx_pixel_edge(int x, int y, color_t fg, unsigned a);` (a 1 or 2 of 3, offset and clipped as
  `gfx_pixel`), under `CONFIG_FONT_AA`.
- The file compiles when `CONFIG_BARF_SPLASH || CONFIG_BIG_CALLER` (Task 2 adds the switch; until then guard on
  `CONFIG_BARF_SPLASH` and add `|| CONFIG_BIG_CALLER` in Task 2).

- [ ] **Step 1: Write the failing test** `test_text_scaled` in gfxTest: with `font_aa_16x32` (or the largest font the
  build has), `gfx_text_scaled(f, 10, 20, "Q1", 48, count_plot, &acc)` returns `10 + 2 * (f->w * 48 / f->h)`; every
  plotted pixel lies in x 10..returned-1, y 20..67; at least one c == 256 and one 0 < c < 256.
- [ ] **Step 2: Run** `cd tests/host && rm -f gfxTest && make gfxTest && ./gfxTest | grep -E "FAIL|PASSED"`. Expected:
  build error (no `gfx_text_scaled`).
- [ ] **Step 3: Implement** by moving the splash's sampling loop; the splash's `text_smooth` becomes a call with its
  own plot (`put`).
- [ ] **Step 4: Run** gfxTest (PASSED), then `make -C tests/host ui-gallery` and `git status --short docs/ux/screens`:
  no image changed (the splash is byte-identical).
- [ ] **Step 5: Commit** `UI: the splash's glyph scaler in shared code`.

### Task 2: The setting and its switch

**Files:**
- Modify: `config/features.mk` (`CONFIG_BIG_CALLER ?= y`, `FEATURES`), `core/config.h`, `core/settings/settings.h`
  (`SETTINGS_DISP_BIG_CALLER 0x02u`), `core/ui/ui_svc.h` (`UI_SET_BIG_CALLER`), `core/ui/ui_svc_storage.c`
  (get/set as `UI_SET_RX_DIM`), `core/ui/ui_app.c` (apply in the switch and at start, as `UI_SET_RX_DIM`),
  `core/ui/ui_menus.c` (TOGGLE before Language, `#if CONFIG_BIG_CALLER`), `core/ui/ui_screens.{c,h}`,
  `tests/host/sim/ui_sim.c` (key `bigcaller:on|off`, reset to off), `core/ui/lang/*.po` (`tools/i18n.py --sync`),
  `tests/hil/features.toml` (`[feature.big_caller]`, switch, spec `docs/spec/ui.md`)
- Test: `tests/host/uiFlowTest.c`

**Interfaces:**
- Produces: `void ui_big_caller_set(bool on); bool ui_big_caller_on(void);` (false without the switch).

- [ ] **Step 1: Failing test** `big_caller_setting_checks` in uiFlowTest: after `ok 7 2` and moving to the "Large
  caller ID" row and `ok`, `ui_svc_setting_get(UI_SET_BIG_CALLER) == 1 && ui_big_caller_on()`; a second `ok` turns
  both off; `bigcaller:on` sets both. Under `#if CONFIG_BIG_CALLER`.
- [ ] **Step 2: Run** uiFlowTest: build error, then FAIL.
- [ ] **Step 3: Implement** the plumbing listed above; translations: es "ID de llamada grande", fr "ID d'appelant en grand",
  it "ID chiamante grande", zh "大号来电"; search words "callsign caller call big distance".
- [ ] **Step 4: Run** `make -C tests/host -j4 run-ui` (all PASSED), `python3 tools/i18n.py --check` (or the check
  CI runs), and `make BOARD=<the tightest board> CONFIG_BIG_CALLER=n BUILD=build/t-bc` (0 warnings; remove the tree).
- [ ] **Step 5: Commit** `Settings: Large caller ID (Display), off by default`.

### Task 3: The large callsign helpers

**Files:** Modify `core/ui/ui_screens.{c,h}`. Test: `tests/host/gfxTest.c`.

**Interfaces:**
- Produces:
  - `bool ui_big_caller_text(const char *name, char *out, size_t len);` — the rule in Global Constraints (uses the
    last text alternate of `name`); false when empty.
  - `int ui_big_caller_size(const char *tag, const char *text, int w, int h, int today_h);` — the cell height for
    `text` (and `tag` in a small-font box before it, when non-NULL) in a w x h room, 0 when under `3 * today_h / 2`.
  - `void ui_big_caller_draw(int x, int y, const char *tag, const char *text, int ch, color_t c);` — draws from
    `font_largest` (the largest font the layout has) at height ch, the tag box vertically centered on it; under `GFX_FIT_TRACE` records a text trace
    of the drawn box so `sim_text_drawn`/`sim_text_bounds` and the layout check see it.

- [ ] **Step 1: Failing tests** `test_big_caller` in gfxTest:
  - text: "Q1ABC Joe" → "Q1ABC"; "9991234" → "9991234"; "Club net" → "Club net"; "VE3/Q1ABC Ed" → "VE3/Q1ABC";
    the alternates of "Q1ABC Joe TG 91" / "Q1ABC Joe" (`TEXT_ALT_OPEN` … `TEXT_ALT_CLOSE`) → "Q1ABC"; "" → false.
  - size on the 240x320i10x5 layout: `ui_big_caller_size(NULL, "Q1ABC", 230, 100, sm->h)` equals
    `min(100, 230 * f->h / (f->w * 5))`; "VE3/Q1ABC" smaller than "Q1ABC"; returns 0 when the result is under 1.5x
    `today_h`.
  - draw: in Mono Blue only `ui_col.bg` and `ui_col.caller_live` pixels in the box; in Dark on the AA panel at least
    one edge shade.
- [ ] **Step 2: Run** gfxTest: build error.
- [ ] **Step 3: Implement.**
- [ ] **Step 4: Run** gfxTest PASSED.
- [ ] **Step 5: Commit** `UI: the large callsign's text, size and drawing`.

### Task 4: Dual watch

**Files:** Modify `core/ui/ui_screens.c` (`dual_activity`), `core/ui/ui_watch.c` (`under`). Test: uiFlowTest,
`tests/host/uiSim.c` gallery (`home_watch4_big`, `home_dual_big` with `G_THEMES`).

- [ ] **Step 1: Failing tests** `big_caller_dual_checks` (each script prefixed `bigcaller:on`; 4 slots
  `quick 7 ctx 6 ctx 6 abkey wait:3000 tune:b call:9995678,3100,g wait:3000 tune:a call:9997777,91,g wait:3000
  rxa:9991234,91,g wait:500`; pair `quick 7 ctx 3 5 ok wait:3000 tune:b call:9995678,3100,g tune:a
  call:9997777,91,g wait:3000 tune:b rx:9991234,91,g wait:2500`):
  - 4 slots, 240x320i10x5: "Q1ABC" drawn with bounds height >= 3 * small font height; "Q4WAB" (the history line)
    drawn; "RX 1" and "Receiving on" not drawn.
  - 4 slots, 160x128: "Q1ABC" height > 2 * small font height; no history line drawn.
  - pair, 240x320i10x5: "Q1ABC" large under the panes; pair, 160x128: unchanged (no large text; "Q1ABC Joe" in the
    pane as today).
  - after the call ends (`wait:4000` more): no large text, the history back.
  - `bigcaller:off` with the same scripts: the screen as today (the existing flows' checks pass unchanged).
  - Review Focus: the name arriving mid-call; two receivers; Large text on (the large-text view unchanged).
- [ ] **Step 2: Run** uiFlowTest: FAIL.
- [ ] **Step 3: Implement** with the Task 3 helpers; the tag is `ui_dual_tag(d, d->rx)`.
- [ ] **Step 4: Run** `make -C tests/host -j4 run-ui run-ui-layout`: all PASSED, layout 0 problems.
- [ ] **Step 5: Commit** `UI: the large callsign in dual watch`.

### Task 5: Single-channel: the DMR call screen and Home

**Files:** Modify `core/ui/ui_screens.c` (`draw_dmr_call` receive part, `draw_activity`'s `RS_RX` air call).
Test: uiFlowTest; gallery entries `dmr_rx_big`, `home_ysf_big` (`G_THEMES`).

- [ ] **Step 1: Failing tests** `big_caller_single_checks` (prefixed `bigcaller:on`):
  - `rx:9991234,91,g,Q1ABC_Joe` on 240x320i10x5: "Q1ABC" height >= 1.5 * large font height; "Joe" drawn; "9991234
    TS1" and "TG 91" drawn; the meter row drawn.
  - the same with an emergency call (the sim's emergency form of `rx:`): "Q1ABC" in `ui_col.warn`.
  - a call on another TG (`RDMR_RX_OTHER`): unchanged ("Other TG: not played" drawn, no large text).
  - `dlmode:ysf ysfrx:QE0CGR,0` on 240x320i10x5: "QE0CGR" large under the meter row; P25 (`dlmode:p25` and its
    call key): the ID large.
- [ ] **Step 2: Run** uiFlowTest: FAIL.
- [ ] **Step 3: Implement.** DMR: the callsign gets the room left after reserving today's lines below it (the rest of
  the name in `L->large` when non-empty, the ID line, the alias up to 2 lines, GPS, the TG or why line, the signal).
  Home: the room from under the meter row to the end of the activity area; no history line (Home's receive layout
  shows none today, so there is none to keep).
- [ ] **Step 4: Run** `run-ui run-ui-layout`: PASSED, 0 problems; `make -C tests/host ui-gallery`: only the new
  entries' images and the sheets change.
- [ ] **Step 5: Commit** `UI: the large callsign on the DMR call screen and Home`.

### Task 6: Frame time, docs, CI

**Files:** Modify `core/ui/ui.c` (`hal_micros` around `ui_app_draw`: `ui_draw_us`, `ui_draw_max_us`), `core/ui/ui.h`,
`core/debuglink/debuglink_view.c` (`ui.draw_us`, `ui.draw_max_us` in the link section), `docs/spec/debuglink.md`,
`docs/spec/ui.md`, `docs/user/17-settings.md`, `docs/build-config.md`, `docs/feature-matrix.md`
(`tools/boards.py docs`, then the fork's cost row), `FORK.md` (the id and the bit), `CHANGELOG.md`.

- [ ] **Step 1:** add the view keys; `tests/hil` view key test if one pins the link section's keys.
- [ ] **Step 2:** docs as listed; `python3 tools/check_doc_links.py`, `python3 tools/check_generic.py`.
- [ ] **Step 3:** `PATH=~/.venvs/rfoundry/bin:$PATH JOBS=4 tools/ci.sh --quick --board <the two boards the owner runs>`
  with ccache: `ci: all checks passed`; record both images' sizes; remove `build/ci`.
- [ ] **Step 4: Commit** `UI: frame draw time on the debug link; Large caller ID docs`.
- [ ] **Step 5 (with the owner, before merge):** flash the 160x128 radio, read `ui.draw_us` during a call with the
  option on and off; the difference under 10 ms.
