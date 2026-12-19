<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 The RadioFoundry Authors -->
# Code Themes Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Eight code-editor color themes (theme numbers 30..37) that draw Home's elements in the scheme's colors, with
every existing theme drawing exactly as before.

**Architecture:** `ui_colors_t` gains role colors that every existing theme sets to today's colors, and the drawing
code names a role instead of `fg` or `rx`. A table of RGB565 palettes gives the code themes their colors. On a 16-color
panel with smoothed fonts a code theme keeps 9 palette entries for solid colors instead of 4 (`gfx_solid_reserve`).

**Tech Stack:** C (core/ui), host tests in `tests/host` (gfxTest, radioCoreTest, uiFlowTest, uiSim).

**Spec:** `docs/superpowers/specs/2026-12-19-code-themes-design.md`

## Global Constraints

- Theme numbers are stored and never renumbered: `UI_THEME_MONOKAI` 30, `UI_THEME_SUNBURST` 31, `UI_THEME_MIDNIGHT` 32,
  `UI_THEME_DRACULA` 33, `UI_THEME_SOLARIZED` 34, `UI_THEME_NORD` 35, `UI_THEME_GRUVBOX` 36, `UI_THEME_ONE_DARK` 37;
  `UI_THEME_LAST` = 37. Stored as the other fork themes: `theme_x` the number, theme bits 0-1 Dark.
- Menu names, in this order after Mono Cyan, as `TRX` (no catalog entries): Monokai, Sunburst, Xcode Midnight,
  Dracula, Solarized Dark, Nord, Gruvbox, One Dark.
- "One color" (Night colors, Mono) ends at `UI_THEME_MONO_CYAN` (29), never at `UI_THEME_LAST`.
- Every existing theme draws pixel for pixel as before: no existing PNG under `docs/ux/screens` changes.
- `CONFIG_UI_EXTRA_THEMES` builds the code themes; the build stays clean with it off; zero warnings.
- Palettes stored as RGB565 (`color_t`), not 0xRRGGBB words.
- TX, RX and warnings keep their meaning; no decorative role takes a theme's `tx`, `rx` or `warn` color.
- No radio named in code, tests or docs outside a radio's own pages (`tools/check_generic.py`).
- Commits: plain engineering English, ending with `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`.
- Commands: `$T` is a scratch directory outside the tree; in a worktree, `RFOUNDRY_THIRD_PARTY` points at a full
  checkout's `third_party/` (`docs/dev/building.md`).

## Decisions this plan makes (the spec leaves them to the builder)

- **Seven role fields, not six.** The spec's `caller` role draws `rx` for Home's live caller and `fg` elsewhere in the
  existing themes: two values, so two fields. `caller_live` is the live caller under the signal meter (YSF, P25, NXDN;
  `air_call_line`); `caller` is everything else (Home's last heard, the DMR call screen's big name, the dual watch's
  caller). A code theme sets both to the scheme's caller color.
- **Names:** `ui_col.zone`, `.name`, `.talk`, `.chip`, `.caller`, `.caller_live`, `.dbm`; `gfx_solid_reserve()`;
  `ui_theme_signature()`; the palette type `code_pal_t`.
- **The palette check is automated, not by eye:** a host-only hook counts solid colors drawn as the nearest palette
  entry, and `uiSim --layout` fails a code theme's screen on a 16-color smoothed-font geometry that has any.
- **Dual watch roles:** the pane's channel name (not quiet, not TX, RX or entry) is `name`; the receiving pane's caller
  and the newest call in the list under the panes are `caller`.

## Review Focus

- Trying a code theme, then going back to any other theme: the palette reserve must be 4 again, or every existing
  theme's text edges change on 16-color panels (Task 3, `test_code_themes`: the reserve after Monokai then Dark).
- A 1 bpp panel: every role is ink, or Home's text vanishes on mono radios (Task 1, `test_color_roles`).
- A highlight color other than Default under a code theme: that color for the focus row, the channel number and the
  filled strip, the scheme's colors for the rest (Task 3, `test_code_themes`, Red).
- Transmitting or typing a frequency under a code theme: the channel name in TX red or the warning color, as in every
  other theme (Task 3, `code_theme_home_checks`, the `pttdown` script).
- Large text Home under a code theme: the channel name and talk line in their role colors, not `fg` (Task 3,
  `code_theme_home_checks`, the large text script).

---

### Task 1: Color roles, no visible change

**Files:**
- Modify: `core/ui/ui_screens.h` (`ui_colors_t`, around line 210)
- Modify: `core/ui/ui_screens.c` (`accent_apply`, `ui_layout_init`'s 1 bpp branch, the drawing sites below)
- Test: `tests/host/gfxTest.c`

**Interfaces:**
- Produces: `ui_colors_t` fields `color_t zone, name, talk, chip, caller, caller_live, dbm;`. Outside a code theme:
  `caller_live` = `rx`, the others = `fg`. On a 1 bpp panel all seven are 1 (ink).

- [ ] **Step 1: Write the failing test** `test_color_roles` in `gfxTest.c`, called from `main` beside
  `test_night_palette`. At 160x120, 16 bpp, for every theme in {0, 1, 2, 3} plus 16..29 when
  `CONFIG_UI_EXTRA_THEMES`, every accent `0..UI_ACCENT_COUNT-1`, strip on and off:

```c
CHECK(ui_col.zone == ui_col.fg && ui_col.name == ui_col.fg && ui_col.talk == ui_col.fg);
CHECK(ui_col.chip == ui_col.fg && ui_col.caller == ui_col.fg && ui_col.dbm == ui_col.fg);
CHECK(ui_col.caller_live == ui_col.rx);
```

  Then at 128x64, 1 bpp (`d.bpp = 1`, `gfx_init`, `ui_layout_init`): all seven `== 1`. Restore Dark, Default accent,
  strip on and `gfx_init(&disp)` at the end, as `test_night_palette` does.

- [ ] **Step 2: Run it to see it fail**

  Run: `make -C tests/host gfxTest && tests/host/gfxTest`
  Expected: compile error, `'ui_colors_t' has no member named 'zone'`.

- [ ] **Step 3: Add the fields and their defaults.** The seven fields after `strip_warn` in `ui_colors_t`, one comment
  line saying they are Home's elements, `fg` (`caller_live` `rx`) except in a code theme. Set them at the top of
  `accent_apply`, before the `!CONFIG_UI_COLOR` return; set them to 1 in `ui_layout_init`'s `gfx_bpp() == 1` branch.

- [ ] **Step 4: Point the drawing code at the roles** (`core/ui/ui_screens.c`; each replaces `ui_col.fg` unless said):
  - `draw_place`: the zone line (`v->vfo ? warn : zone`); both channel name draws (`name`; TX and entry keep theirs).
  - `draw_talk`, `draw_talk_dmr`: `color_t c = ui_col.talk`.
  - `draw_chips`: every `ui_col.fg` (warnings keep `warn`) becomes `chip`.
  - `draw_last_heard`, `draw_last_heard_ysf`: the caller line and its `ysf_range` become `caller`.
  - `draw_dmr_call`: the big name while receiving (`RDMR_RX ? caller : dim`), the alias lines `name`, the GPS line
    `chip`, the TG line `talk`, the dBm `dbm`.
  - `air_call_line`: its three `ui_col.rx` become `caller_live`.
  - `draw_activity`: the dBm reading becomes `dbm`.
  - `dual_pane`: the channel name's plain color (`fg` when not quiet) becomes `name`; `rc = rx ? caller : dim`.
  - `dual_activity`: the newest call `k ? dim : caller`.

- [ ] **Step 5: Run the unit tests**

  Run: `make -C tests/host gfxTest uiFlowTest && tests/host/gfxTest && tests/host/uiFlowTest > $T/flow.log; tail -3 $T/flow.log`
  Expected: gfxTest `all passed`; uiFlowTest ends with 0 failures.

- [ ] **Step 6: The gallery doesn't change**

  Run: `make -C tests/host ui-gallery > $T/gal.log 2>&1; git status --porcelain docs/ux/screens | head`
  Expected: no output.

- [ ] **Step 7: Commit**

```bash
git add core/ui/ui_screens.h core/ui/ui_screens.c tests/host/gfxTest.c
git commit -m "UI: color roles for Home's elements, the same colors as before"
```

### Task 2: Palette entries kept for solid colors, and a host count of nearest colors

**Files:**
- Modify: `core/ui/gfx.h`, `core/ui/gfx.c` (`PAL_SOLID_RESERVE`, `pal_index`, `pal_index_blend`)
- Modify: `tests/host/sim/ui_sim.h`, `tests/host/sim/ui_sim.c` (`gfx_draw_trace`, `sim_reset`)
- Test: `tests/host/gfxTest.c`, `tests/host/uiFlowTest.c`

**Interfaces:**
- Produces: `uint8_t gfx_solid_reserve(uint8_t n);` in `gfx.h`: on a 16-color panel with smoothed fonts, smoothed
  text edges leave `n` palette entries free for solid colors (clamped to 15); returns the previous value. Default 4.
  Built everywhere; it changes nothing on other panels.
- Produces: under `GFX_FIT_TRACE` (host builds), `void gfx_pal_trace(color_t want, color_t got);`, called by
  `pal_index` when the palette is full and `want` is drawn as the nearest entry `got`.
- Produces: `int sim_pal_nearest(void);` in `ui_sim.h`: such draws since the last full clear or `sim_reset`.

- [ ] **Step 1: Write the failing tests.** In `gfxTest.c`, after the existing "13th solid color is still exact" block
  in the indexed test, a block for 9: `gfx_solid_reserve(9)` returns 4; clear to `C(0)`, solid `C(1)..C(6)`, white text
  `"Wg@"` with `font_8x16`; every pixel of the text is white or one of `C(0)..C(6)`; then eight more solid colors
  `C(7)..C(14)` are each exact; `gfx_solid_reserve(4)` returns 9. In `uiFlowTest.c`, `pal_trace_checks()` (called from
  `main` with the other checks): `sim_reset` on `240x320i10x5`, `gfx_clear(0)`, 17 pixels in 17 different colors,
  `CHECK sim_pal_nearest() == 1`; `gfx_clear(0)`, `sim_pal_nearest() == 0`.

- [ ] **Step 2: Run them to see them fail**

  Run: `make -C tests/host gfxTest uiFlowTest`
  Expected: compile errors, `gfx_solid_reserve` and `sim_pal_nearest` undeclared.

- [ ] **Step 3: Implement.** A static `pal_solid_reserve` (initial `PAL_SOLID_RESERVE`) replaces the constant in
  `pal_index_blend`; `gfx_solid_reserve` sets it outside the `GFX_INDEXED`/`CONFIG_FONT_AA` guards and only stores the
  value where they're off. `pal_index` calls `gfx_pal_trace` in its nearest-color branch under `#ifdef GFX_FIT_TRACE`.
  The simulator counts in `gfx_pal_trace` and zeroes the count on `GFX_TRACE_CLEAR` and in `sim_reset`.

- [ ] **Step 4: Run them to see them pass**

  Run: `make -C tests/host gfxTest uiFlowTest && tests/host/gfxTest && tests/host/uiFlowTest > $T/flow.log; tail -3 $T/flow.log`
  Expected: gfxTest `all passed`; uiFlowTest 0 failures.

- [ ] **Step 5: Commit**

```bash
git add core/ui/gfx.h core/ui/gfx.c tests/host/sim/ui_sim.h tests/host/sim/ui_sim.c tests/host/gfxTest.c tests/host/uiFlowTest.c
git commit -m "gfx: a settable number of palette entries kept for solid colors"
```

### Task 3: The eight code themes

**Files:**
- Modify: `core/ui/ui_screens.h` (theme enum, `ui_theme_signature`), `core/ui/ui_screens.c` (`code_pal_t` table,
  `ui_theme_one_color`, `accent_apply`, `ui_theme_set`), `core/ui/ui_menus.c` (`v_theme`, `n_theme`),
  `core/settings/settings.h` (the `theme_x` comment: 16..37)
- Modify: `tests/host/sim/ui_sim.h` (`SIM_THEME_COUNT` 26, `SIM_THEME_CODE_FIRST` 18), `tests/host/sim/ui_sim.c`
  (`sim_themes`, `bool sim_text_drawn(const char *text)`), `tests/host/uiSim.c` (the layout check)
- Test: `tests/host/gfxTest.c`, `tests/host/radioCoreTest.c`, `tests/host/uiFlowTest.c`

**Interfaces:**
- Consumes: Task 1's role fields; Task 2's `gfx_solid_reserve`, `sim_pal_nearest`.
- Produces: `UI_THEME_MONOKAI`..`UI_THEME_ONE_DARK` (30..37), `UI_THEME_LAST` 37;
  `bool ui_theme_signature(color_t *c);` true with the signature color while a code theme is in force, else false.
- Produces: simulator theme names `monokai`, `sunburst`, `midnight`, `dracula`, `solarized`, `nord`, `gruvbox`,
  `one_dark` (sim indexes 18..25, theme numbers 30..37 through `sim_theme_find`'s existing `16 + i - 4`).

The palettes (0xRRGGBB; stored as `RGB565`). `sig` is the signature color, `num` the number and dBm color:

| Theme | bg | fg | dim | line | hint | tx | rx | warn | num | name | talk | chip | caller | sig | focus |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| Monokai | 272822 | F8F8F2 | 75715E | 49483E | 3E3D32 | F92672 | A6E22E | FD971F | AE81FF | 66D9EF | E6DB74 | AE81FF | F8F8F2 | E6DB74 | 49483E |
| Sunburst | 000000 | F8F8F8 | AEAEAE | 333333 | 1A1A1A | EF4F4F | 65B042 | E9C062 | 3387CC | 89BDFF | E28964 | 9B859D | F8F8F8 | 89BDFF | 2C3033 |
| Xcode Midnight | 000000 | FFFFFF | 8E8E93 | 2F2F2F | 1C1C1C | FF2C38 | 41CC45 | E67D2A | 786DFF | 00A0FF | D31895 | 786DFF | FFFFFF | 00A0FF | 262626 |
| Dracula | 282A36 | F8F8F2 | 6272A4 | 44475A | 343746 | FF5555 | 50FA7B | FFB86C | BD93F9 | 8BE9FD | F1FA8C | FF79C6 | F8F8F2 | BD93F9 | 44475A |
| Solarized Dark | 002B36 | 93A1A1 | 586E75 | 073642 | 073642 | DC322F | 859900 | B58900 | D33682 | 268BD2 | 2AA198 | 6C71C4 | EEE8D5 | 268BD2 | 073642 |
| Nord | 2E3440 | D8DEE9 | 616E88 | 434C5E | 3B4252 | BF616A | A3BE8C | EBCB8B | B48EAD | 88C0D0 | 8FBCBB | 81A1C1 | ECEFF4 | 88C0D0 | 434C5E |
| Gruvbox | 282828 | EBDBB2 | 928374 | 504945 | 3C3836 | FB4934 | B8BB26 | FE8019 | D3869B | 8EC07C | FABD2F | 83A598 | FBF1C7 | FABD2F | 504945 |
| One Dark | 282C34 | ABB2BF | 5C6370 | 3E4451 | 2C313A | E06C75 | 98C379 | D19A66 | C678DD | 61AFEF | 56B6C2 | C678DD | DCDFE4 | 61AFEF | 3E4451 |

Field mapping: `bg fg dim line tx rx warn focus` as named; `hint_bg` = hint; `idle` = `zone` = dim; `priv` = name;
`talk`, `chip`, `name` as named; `caller` = `caller_live` = caller; `chnum` = `dbm` = num; `pill_fg` = `pill_dark_fg`
= bg; `idle_fg` = fg. Highlight Default: `strip_bg` = sig, `strip_warn` = bg, `focus_fg` = fg. Another highlight:
Dark's `acc[]`/`warn[]` tables for `focus`, `chnum`, `strip_bg`, `strip_warn` and `focus_fg` = black; the rest stays
the scheme's (`dbm` stays num).

- [ ] **Step 1: Write the failing unit tests.**
  - `gfxTest.c` `test_code_themes` (under `CONFIG_UI_EXTRA_THEMES`): the table above as data with a `HEX(c)` macro to
    `RGB565`; for each theme at Default accent, strip on, every field per the mapping. Under `UI_ACCENT_RED`: `focus`,
    `strip_bg` and `chnum` `== RGB565(240, 112, 112)`, `focus_fg == 0`, `strip_warn == RGB565(0, 32, 120)`, `dbm` and
    `hint_bg` still the scheme's. For each theme none of `zone name talk chip caller caller_live dbm` equals its `tx`,
    `rx` or `warn`. `ui_theme_one_color(t)` false, `ui_theme_fallback(t) == UI_THEME_DARK`,
    `ui_theme_signature(&c)` true with `c` = sig. After `ui_theme_set(UI_THEME_MONOKAI)`: `gfx_solid_reserve(9) == 9`;
    after `ui_theme_set(UI_THEME_DARK)`: `gfx_solid_reserve(4) == 4` and `ui_theme_signature` false.
  - `gfxTest.c` `test_extra_themes`, the groups: `ui_theme_one_color(t) == (t == 3 || (t >= 16 && t <= 29))` for
    `t < 40`; `UI_THEME_LAST == 37 && UI_THEME_ONE_DARK == UI_THEME_LAST`; `ui_theme_set(30)` becomes
    `ui_theme_set(38)` (Dark).
  - `radioCoreTest.c`, beside the theme 20/22/24 checks: for `t` 30..37, `ui_svc_setting_set(UI_SET_THEME, t)` reads
    back `t`, `theme_x == t`, `(theme & 3) == 0`.
  - `uiFlowTest.c` `theme_build_checks`: the loop ends at `UI_THEME_MONO_CYAN`; for 30..37 `ui_theme_one_color` is
    false in every build; without `CONFIG_UI_EXTRA_THEMES`, `ui_theme_set(UI_THEME_MONOKAI)` gives Dark.
  - `uiFlowTest.c` flows: "S theme mono cyan, the last" is renamed "S theme mono cyan"; new "S theme Monokai, the
    first code theme": `ok 7 2 down down` then 18 `ok`, expect `set7=30 shows=Monokai`, budget 23; new "S theme One
    Dark, the last": 25 `ok`, expect `set7=37 shows=One_Dark`, budget 30.
  - `uiFlowTest.c` `code_theme_home_checks` (under `CONFIG_UI_EXTRA_THEMES`), every color geometry, every code theme;
    a text not drawn at a geometry (`sim_text_drawn`) is skipped, and each pair must be checked on at least one
    geometry per theme; otherwise `sim_text_has_color(text, role)` with the role read from `ui_col` after the run:

    | Script (after `theme:<name> `) | Text: role |
    |---|---|
    | `dlmode:ysf ysfrx:QE0CGR,0` | `Local repeaters`: zone, `COUNTY DMR`: name, `TX DG 00 DN`: talk, `1W RX DG 00`: chip, `-84 dBm`: dbm, `QE0CGR`: caller_live; `3` (`sim_text_bounds`, exact): chnum |
    | `rx:9991234,91,g,Q1ABC_Joe` | `Q1ABC Joe`: caller, `-71 dBm`: dbm |
    | `call:9991234,91,g wait:11000` | `Q1ABC Joe`: caller, `TG 3100 USA`: talk, `TS1 CC1 1W`: chip |
    | `pttdown` | `COUNTY DMR`: tx |
    | `ok 7 2 down down down down down ok long:back` (large text) | `COUNTY DMR`: name, `TG 3100 USA`: talk |

  - `uiFlowTest.c` `meter_checks`: add `"monokai"` to its themes under `CONFIG_UI_EXTRA_THEMES`.

- [ ] **Step 2: Run them to see them fail**

  Run: `make -C tests/host gfxTest radioCoreTest uiFlowTest`
  Expected: compile errors (`UI_THEME_MONOKAI`, `ui_theme_signature`, `sim_text_drawn` undeclared).

- [ ] **Step 3: Implement the themes without the reserve call.** Enum after Mono Cyan; `ui_theme_one_color` and the
  Mono branch of `ui_theme_set` end at `UI_THEME_MONO_CYAN`; `ui_theme_set` accepts 30..37 when
  `CONFIG_UI_EXTRA_THEMES`; a `static const code_pal_t code_pals[8]` of `color_t` and a `code_colors()` per the
  mapping; `accent_apply` sets the roles and the highlight per the mapping; `ui_theme_signature`; the menu's
  `v_theme`/`n_theme` (`TRX(SET_VALUE_THEME_MONOKAI, "Monokai")` and so on); `sim_themes`, `SIM_THEME_COUNT`;
  `sim_text_drawn` (as `sim_text_has_color` without the color test).

- [ ] **Step 4: Run, and see only the 16-color smoothed-font palette fail**

  Run: `make -C tests/host gfxTest radioCoreTest uiFlowTest && tests/host/gfxTest && tests/host/radioCoreTest > $T/rc.log; tail -2 $T/rc.log; tests/host/uiFlowTest > $T/flow.log; grep FAIL $T/flow.log | head`
  Expected: gfxTest fails only the two `gfx_solid_reserve` checks; radioCoreTest passes; uiFlowTest's only failures
  are `code_theme_home_checks` on `240x320i10x5`, `320x240` or `220x176` (the spike's wrong caller color). Record
  which themes failed in the ledger.

- [ ] **Step 5: Keep 9 entries for a code theme.** `ui_theme_set` calls `gfx_solid_reserve(9)` for a code theme and
  `gfx_solid_reserve(4)` for every other theme (1 bpp included, before its early return).

- [ ] **Step 6: The layout check counts nearest colors.** In `uiSim.c`'s `--layout` loop, on a geometry with
  `bpp == 4 && aa` and a theme index `>= SIM_THEME_CODE_FIRST`, a screen with `sim_pal_nearest() > 0` is a problem:
  print `"%s %s: %d colors drawn as the nearest (palette full)"` (geometry, screen name) and count it.

- [ ] **Step 7: Run everything**

  Run: `make -C tests/host -j4 > $T/host.log 2>&1; tail -5 $T/host.log; grep -E "FAIL|problem|palette full" $T/host.log | head`
  Expected: the run ends clean, no FAIL, no "palette full". If a screen still runs out, that screen draws a role in
  `fg` or `dim` instead (the spec's rule, not a bigger reserve); ledger it as a ruling.

- [ ] **Step 8: Build with the switch off and the plain build**

  Run: `make -C tests/host uiFlowTestNoColor && tests/host/uiFlowTestNoColor > $T/nc.log; tail -2 $T/nc.log`
  Expected: 0 failures, no warnings in the compile.

- [ ] **Step 9: Commit**

```bash
git add core/ui core/settings/settings.h tests/host
git commit -m "UI: eight code themes, Monokai to One Dark (30..37)"
```

### Task 4: Splash and rain in the signature color

**Files:**
- Modify: `core/ui/ui_splash_barf.c` (`splash_colors`), `core/ui/ui_saver.c` (`saver_rgb`)
- Test: `tests/host/uiFlowTest.c` (`barf_expected`, the rain `colors[]` table)

**Interfaces:**
- Consumes: `bool ui_theme_signature(color_t *c);` (Task 3).

- [ ] **Step 1: Write the failing tests.** `barf_expected`: when `ui_theme_signature(&sig)`, paper `ui_col.bg` and ink
  `sig`. The rain table, under `CONFIG_UI_EXTRA_THEMES`: `{ "theme:monokai", { 231, 219, 115 } }`,
  `{ "theme:nord", { 140, 195, 214 } }` (the RGB565 signature widened by bit copy, as `rgb888`), and
  `{ "theme:monokai saver:1,6", { 80, 140, 255 } }` (a picked color wins).

- [ ] **Step 2: Run them to see them fail**

  Run: `make -C tests/host uiFlowTest && tests/host/uiFlowTest > $T/flow.log; grep FAIL $T/flow.log | head`
  Expected: `FAIL barf splash ... monokai` (and the other code themes) and `FAIL saver color "theme:monokai"`,
  `"theme:nord"`.

- [ ] **Step 3: Implement.** `splash_colors`: a code theme gives `ui_col.bg` and the signature. `saver_rgb` under Rain
  color Theme: a code theme's signature widened to 8 bits per channel by bit copy (`r = r5 << 3 | r5 >> 2`,
  `g = g6 << 2 | g6 >> 4`, `b = b5 << 3 | b5 >> 2`) into a static `uint8_t[3]`.

- [ ] **Step 4: Run them to see them pass**

  Run: `make -C tests/host uiFlowTest uiFlowTestNoScreensaver && tests/host/uiFlowTest > $T/flow.log; tail -2 $T/flow.log; tests/host/uiFlowTestNoScreensaver | tail -1`
  Expected: 0 failures in both.

- [ ] **Step 5: Commit**

```bash
git add core/ui/ui_splash_barf.c core/ui/ui_saver.c tests/host/uiFlowTest.c
git commit -m "UI: the splash and the rain take a code theme's signature color"
```

### Task 5: Docs, gallery, cost and CI

**Files:**
- Modify: `docs/spec/ui.md` (the theme section after the 16..29 table; the gallery paragraph's theme list),
  `docs/user/17-settings.md` (the Theme row), `README.md` ("More themes" row), `FORK.md` (the "Themes" row: 16..37;
  the P5 exception), `docs/build-config.md` (the `CONFIG_UI_EXTRA_THEMES` row), `docs/feature-matrix.md` (the
  `UI_EXTRA_THEMES` cost row), `core/ui/ui_screens.h` (the P5 comment above `ui_colors_t`), `CHANGELOG.md`
- Add: `docs/ux/screens/*/*__{monokai,sunburst,midnight,dracula,solarized,nord,gruvbox,one_dark}.png`

- [ ] **Step 1: Write the docs.** `ui.md`: a table of 30..37 (number, name, signature), the roles and which elements
  they color, the highlight rule, splash and rain in the signature color, the 9-entry reserve on 16-color panels with
  smoothed fonts, and P5's exception (decoration in a code theme may use the scheme's colors that carry no meaning).
  The settings row and README list the eight names. `CHANGELOG.md`: `### Code themes` under `## Unreleased`, dated
  2026-12-19, "Every radio with a color display", what a user sees, in user words.

- [ ] **Step 2: Regenerate the gallery**

  Run: `make -C tests/host ui-gallery > $T/gal.log 2>&1; git status --porcelain docs/ux/screens | grep -v '^??' | head; git status --porcelain docs/ux/screens | grep '^??' | grep -vE '__(monokai|sunburst|midnight|dracula|solarized|nord|gruvbox|one_dark)\.png' | head`
  Expected: both lists empty (no existing PNG changed; every new file is a code theme's). Look at Home, RX and the
  channel list of each theme at `240x320i10x5` before committing.

- [ ] **Step 3: Measure the cost.** For each board the `UI_EXTRA_THEMES` row gives a figure for, build its default
  image with `CONFIG_UI_EXTRA_THEMES=y` and `=n` (`BUILD=build/t-themes-on`, `build/t-themes-off`), take the text
  size difference, update the row (numbers and the compiler named), then `rm -rf build/t-themes-*`.

- [ ] **Step 4: Run the checks**

  Run: `python3 tools/check_doc_links.py | tail -1; python3 tools/check_generic.py | tail -1; python3 tools/i18n.py --sync; git status --short core/ui/lang site/i18n`
  Expected: 0 broken links; no radio named; no catalog change (the names are `TRX`).

- [ ] **Step 5: Commit**

```bash
git add docs README.md FORK.md CHANGELOG.md core/ui/ui_screens.h
git commit -m "Docs and gallery: the code themes"
```

- [ ] **Step 6: Quick CI on the owner's two boards**

  Run: `PATH=~/.venvs/rfoundry/bin:$PATH JOBS=4 tools/ci.sh --quick --board <the owner's two boards> > $T/ci.log 2>&1; tail -3 $T/ci.log; rm -rf build/ci`
  Expected: `ci: all checks passed`.
