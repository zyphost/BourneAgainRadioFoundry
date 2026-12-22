<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 The RadioFoundry Authors -->

# Dual Watch Colors and Mono Signal Boxes Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** In a code theme, dual watch (two panes, the large-text view and the list of watch slots) keeps every pane in
the scheme's colors; in a one-color theme, the slot list's unlit signal bars are empty boxes.

**Architecture:** One theme property, `ui_col.dual_full` (set in `accent_apply`, true only in a code theme), tells the
dual watch drawing to skip its step-back-to-dim and to color frequencies and talk targets with the existing roles
(`chip`, `talk`, `name`). The slot list's bar drawing becomes a public function so a unit test can check its pixels.

**Tech Stack:** C (firmware UI, `core/ui`), host tests in `tests/host` (gfxTest, uiFlowTest, uiWatchTest), uiSim gallery.

**Spec:** `docs/superpowers/specs/2026-12-20-dual-watch-colors-design.md`

## Global Constraints

- Every theme that isn't a code theme draws exactly as before (Task 1); every theme that isn't one-color draws exactly
  as before (Task 2). Their gallery images stay byte-identical: commit only the PNGs meant to change.
- The single-channel view is unchanged in every theme.
- No role takes the TX, RX or warning color; TX, RX, warnings and typing a frequency keep their colors and their
  precedence over the new ones.
- No darker shades: a 16-color panel has no palette entries for them.
- SPDX header on every new file; US English; zero warnings; tabs and comment style of the file edited.
- `CHANGELOG.md` gets one entry, `### Dual watch in color, Mono signal boxes`, dated 2026-12-20, with the PR number
  once the PR exists.
- Host test builds don't track headers: delete a test binary before rebuilding it after a header change. Run test
  binaries from `tests/host` (they write `out/` where they run).
- Build environment: `export RFOUNDRY_THIRD_PARTY=/home/aarong/code/zyphost/BourneAgainRadioFoundry/third_party`.

## Review Focus

- A pane typing a frequency, or transmitting, while the other pane receives in a code theme: warn and TX colors
  still win over the name color (Task 1, entry and TX cases).
- The smallest displays, which have no third row: the frequency at the right of row 2 takes the chip color, while
  "Heard 5s" keeps the warning color and "Busy" the RX color (Task 1, a case drawn on the 160x128 class).
- A 1 bpp panel with a code theme stored: `dual_full` is false, so nothing changes there (Task 1, gfxTest).
- A slot list bar narrower than 3 px in a one-color theme: its base line stays, since a hollow box would read as lit
  (Task 2, uiWatchTest).
- A one-color theme on the slot list while a slot receives: lit bars filled, unlit ones outlined, the outline in the
  line color (Task 2, uiWatchTest).

---

### Task 1: Code themes keep dual watch in color

**Files:**
- Modify: `core/ui/ui_screens.h` (`ui_colors_t`, after `caller_live`)
- Modify: `core/ui/ui_screens.c` (`accent_apply` about line 83; `dual_pane` about lines 3036, 3157, 3178, 3221;
  `dual_large` about line 3283)
- Modify: `core/ui/ui_watch.c` (`row_name` line 127; line 2 colors line 233)
- Modify: `docs/spec/ui.md` (the code themes paragraphs, about line 925), `CHANGELOG.md`
- Test: `tests/host/gfxTest.c` (`test_color_roles`, `test_code_themes`), `tests/host/uiFlowTest.c`
  (`code_theme_home_checks`)
- Regenerate: `docs/ux/screens` (`make -C tests/host ui-gallery`)

**Interfaces:**
- Produces: `bool dual_full;` in `ui_colors_t`: true in a code theme (any highlight color), false in every other
  theme and on a 1 bpp panel. Meaning: dual watch keeps every pane in its roles' colors; no pane steps back to dim, a
  frequency takes `chip`, a slot's talk target `talk`.

- [ ] **Step 1: Write the failing tests**

gfxTest, in `test_color_roles` where it checks themes 0..3 and 16..29 with every highlight color:
`CHECK(!ui_col.dual_full);`. In `test_code_themes`, for each code theme with Default and again with
`UI_ACCENT_RED`: `CHECK(ui_col.dual_full);`. In the 1 bpp check with Monokai: `CHECK(!ui_col.dual_full);`.

uiFlowTest, in `code_theme_home_checks` (`R_CHIP` is `ui_col.chip`), these cases:

```c
// Dual watch with no call: a pane's frequency row (or the frequency at the right of row 2) in the chip color
{ "quick 7 ctx 3 5 ok wait:3000", { { "453.625", R_CHIP } } },
// A call on B: A keeps its colors instead of stepping back
{ "quick 7 ctx 3 5 ok wait:3000 tune:b rx:9991234,91,g wait:2500",
	{ { "COUNTY DMR", R_NAME }, { "TG 3100 USA", R_TALK }, { "453.625", R_CHIP } } },
// Large text: the channel without the arrow in the name color too (the existing large-text case's script, then dual)
{ "ok 7 2 down down down down down ok long:back quick 7 ctx 3 5 ok wait:3000", { { "Metro DMR", R_NAME } } },
#if CONFIG_WATCH_SLOTS
// The slot list: a talk target in the talk color, an FM frequency in the chip color, names in the name color while
// another slot receives
{ "quick 7 ctx 6 abkey wait:3000 rxa:9991234,91,g", { { "TG 3100", R_TALK }, { "154.250", R_CHIP },
	{ "County fire", R_NAME } } },
#endif
```

Precedence cases (Review Focus 1): while B receives, A typing a frequency (`tune:a` then the keys of the existing
"446" case) shows "446" in `R_WARN`; PTT on A shows the VFO TX frequency in `R_TX` as the existing "147.120" case.
If a script string above doesn't reach the screen it names (the check prints "drawn on no display"), find the right
keys with `./uiSim --geom 240x320i10x5 --script "theme:monokai ..." --out /tmp/x.png`; the expected colors stay.

- [ ] **Step 2: Run them to see them fail**

Run: `cd tests/host && rm -f gfxTest uiFlowTest && make gfxTest uiFlowTest && ./gfxTest | grep -E "FAIL|PASSED" | head; ./uiFlowTest | grep -E "^FAIL|PASSED" | head`
Expected: gfxTest fails to compile on `dual_full` (no member); after the struct field alone (Step 3's first line),
FAIL lines on `ui_col.dual_full` and on "453.625" / "COUNTY DMR" / "TG 3100" not in their color.

- [ ] **Step 3: Implement**

- `ui_colors_t`: `bool dual_full;` with a one-line comment.
- `accent_apply`: `ui_col.dual_full = false;` with the other defaults at its top; `true` in the code theme branch
  before the Default check (so another highlight color keeps it).
- `dual_pane`: `quiet` is false when `ui_col.dual_full`; row 3's `c3` starts as `ui_col.dual_full ? ui_col.chip :
  ui_col.dim`; row 2's right text `rc` likewise when not receiving (Heard keeps `warn`, Busy keeps `rx`). The zone
  stays `ui_col.dim` (in a code theme `zone` is the dim color already; in other themes `zone` is the text color).
- `dual_large`: the line without the arrow takes `ui_col.name` when `ui_col.dual_full` (warn, TX and RX first, as now).
- `ui_watch.c` `row_name`: no step back to dim when `ui_col.dual_full`; line 2: a DMR talk target in `ui_col.talk`
  and a frequency in `ui_col.chip` when `ui_col.dual_full`, else `ui_col.dim`; the caller stays `caller_live`.

- [ ] **Step 4: Run them to see them pass**

Run: `cd tests/host && rm -f gfxTest uiFlowTest uiFlowTestNoColor uiFlowTestSatellite uiFlowTestNoScreensaver uiFlowTestNoWatchSlots && make -j4 run-ui`
Expected: every `# PASSED` (gfxTest, gfxTestZh, five uiFlowTest builds), no `FAIL`.

- [ ] **Step 5: Gallery, docs, commit**

Run `make -C tests/host ui-gallery`, then `git status --short docs/ux/screens`: only `__<code theme>.png` images of
dual watch and slot list screens and `sheets/*.png` change (any other image means a theme other than a code theme
changed: fix the code, not the image). In `docs/spec/ui.md`'s code themes paragraph, one sentence: dual watch keeps
every pane in color in a code theme (no pane steps back to dim; frequencies in the chip color, a slot's talk target
in the talk color). `CHANGELOG.md`: the entry from Global Constraints with a bullet for this. Run
`python3 tools/check_doc_links.py`.

```bash
git add core/ui/ui_screens.h core/ui/ui_screens.c core/ui/ui_watch.c tests/host/gfxTest.c tests/host/uiFlowTest.c docs/spec/ui.md CHANGELOG.md docs/ux/screens
git commit -m "UI: dual watch in the code theme's colors"
```

### Task 2: Mono signal bars as empty boxes

**Files:**
- Modify: `core/ui/ui_watch.h` (declare the bar function), `core/ui/ui_watch.c` (`bars`, lines 51-64, and its two
  callers)
- Modify: `docs/spec/ui.md` (line 901, the one-color paragraph), `CHANGELOG.md`
- Test: `tests/host/uiWatchTest.c`
- Regenerate: `docs/ux/screens`

**Interfaces:**
- Produces: `void ui_watch_draw_bars(int x, int y, int seg, int pitch, int h, uint8_t lit);` in `ui_watch.h`, the
  former static `bars` (six bars, `BARS`). Where an unlit bar would look lit (1 bpp, or `ui_col.line == ui_col.rx`)
  and `seg >= 3`: the bar's outline, `gfx_rect(x, y, seg, h, ui_col.line)`; `seg < 3`: the base line as now; other
  themes: unchanged.

- [ ] **Step 1: Write the failing test**

`test_watch_bar_boxes` in uiWatchTest: `gfx_init` a 16 bpp display (as gfxTest's `test_code_themes` does) and a
1 bpp one; set a one-color theme (`UI_THEME_MONO` under `CONFIG_UI_EXTRA_THEMES`; the 1 bpp display in every build);
clear to `ui_col.bg`; `ui_watch_draw_bars(10, 10, 6, 7, 8, 2)`:
- bar 0 (lit): `gfx_get_pixel(12, 14) == ui_col.rx`;
- bar 3 (unlit, x = 10 + 3 * 7 = 31): its corners `gfx_get_pixel(31, 10)` and `(36, 17)` are `ui_col.line`, its
  middle `gfx_get_pixel(33, 14) == ui_col.bg`.
Then `ui_watch_draw_bars(10, 30, 2, 3, 8, 0)` (2 px bars): `gfx_get_pixel(10, 37) == ui_col.dim` (the base line)
and `gfx_get_pixel(10, 32) == ui_col.bg` (no box). Then Dark on the 16 bpp display: bar 3's middle is `ui_col.line`
(filled, as now). Restore the test's display afterwards.

- [ ] **Step 2: Run it to see it fail**

Run: `cd tests/host && rm -f uiWatchTest && make uiWatchTest && ./uiWatchTest | grep -E "FAIL|PASSED"`
Expected: link error (`ui_watch_draw_bars` undefined); after renaming and exporting it, FAIL on bar 3's corners.

- [ ] **Step 3: Implement** the outline in `ui_watch_draw_bars` as the Interfaces block says; update the comment
  above it (empty boxes where a dim bar would look lit and the bar is at least 3 px wide, else the base line).

- [ ] **Step 4: Run it to see it pass**

Run: `cd tests/host && ./uiWatchTest | grep -E "FAIL|PASSED"; rm -f uiFlowTest && make -j4 run-ui run-ui-layout`
Expected: `# PASSED uiWatchTest`, every UI test passes, `# layout: ... 0 problems`.

- [ ] **Step 5: Gallery, docs, commit, CI**

`make -C tests/host ui-gallery`; only one-color theme images of slot list screens and the sheets change. In
`docs/spec/ui.md` line 901's list: "a watch slot's unlit bars are outlines where at least 3 px wide". CHANGELOG
bullet. `python3 tools/check_doc_links.py`. Commit:

```bash
git add core/ui/ui_watch.h core/ui/ui_watch.c tests/host/uiWatchTest.c docs/spec/ui.md CHANGELOG.md docs/ux/screens
git commit -m "UI: a watch slot's unlit bars as empty boxes in one-color themes"
```

Then `PATH=~/.venvs/rfoundry/bin:$PATH JOBS=4 tools/ci.sh --quick --board <the two boards the owner runs>` (with the build environment
above). Expected: `ci: all checks passed`. Remove `build/ci` afterwards.
