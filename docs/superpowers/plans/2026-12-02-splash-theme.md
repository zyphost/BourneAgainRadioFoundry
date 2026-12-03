<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 The Bourne Again RadioFoundry Authors -->

# BARF splash in the theme's colors: implementation plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or
> superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** The BARF splash draws in the theme's two colors, Night (green) for Dark, Light and High contrast.

**Architecture:** `ui_splash_barf.c` picks its background and ink from the theme in force (one-color themes: `ui_col.bg`
and `ui_col.fg`; others: black and `RGB565(0, 255, 0)`). A helper there applies the saved theme; `ui.c` calls it
before the boot splash.

**Tech Stack:** C (gnu99), host tests in `tests/host` (uiFlowTest, uiSim).

**Spec:** [docs/superpowers/specs/2026-12-02-splash-theme-design.md](../specs/2026-12-02-splash-theme-design.md)

## Global Constraints

- Fork code in `core/ui/ui_splash_barf.c`; `core/ui/ui.c` gains one call under `#if CONFIG_BARF_SPLASH`.
- No new `CONFIG_` switch; the build with `CONFIG_BARF_SPLASH=n` stays upstream's and clean.
- Many-color theme colors: background `RGB565(0, 0, 0)`, ink `RGB565(0, 255, 0)`.
- 1 bpp panels unchanged (`ui_col.bg` / `ui_col.fg`, ink on paper).
- Zero warnings; US English; SPDX on new files.

## Review Focus

1. A stored theme byte out of range (an old or corrupt record): `ui_theme_set` falls back to Dark, so the splash is
   green, not garbage. Task 2 tests it.
2. `CONFIG_UI_EXTRA_THEMES=n`: only Night (red) is one-color; everything else is green. Task 3 builds it.
3. The stub entry splash (`splash:loader`) follows the theme in force. Task 1's test covers it per theme.
4. Mono Gray, the one theme with dark ink on light paper: the blend check must not assume a dark background. Task 1
   spot check.
5. The 1 bpp classes keep ink on paper whatever the theme. Task 1's test skips color checks there, as today, and
   keeps the stray-ink check.

---

### Task 1: Splash colors follow the theme

**Files:**
- Modify: `core/ui/ui_splash_barf.c` (the color defines and the `bg`/`fg` line in `ui_splash_barf`)
- Test: `tests/host/uiFlowTest.c` (`barf_blend_ok`, `splash_barf_checks`)

**Interfaces:**
- Produces: `static void splash_colors(color_t *paper, color_t *ink)` in `ui_splash_barf.c` (file-local).

- [ ] **Step 1: Write the failing test.** Generalize `barf_blend_ok(color_t c, color_t paper, color_t ink)`: true when
  `c`, in 8-bit channels, is within 9 per channel of the nearest point on the segment paper..ink. In
  `splash_barf_checks`, loop every theme in `sim_themes` (apply with `sim_run("theme:<name>")` after `sim_reset`) and
  take the expected pair from the theme: one-color (`ui_theme_one_color(ui_theme_get())`) gives `ui_col.bg`/`ui_col.fg`,
  else black/green. Check each pixel against the pair, the box's ink count > 0 (replaces the `white` count) and the
  soft-edge count against the pair. Spot checks on the 240x320 class: `dark` paper `RGB565(0,0,0)` ink
  `RGB565(0,255,0)`; `mono` paper `RGB565(0,0,170)` ink `RGB565(255,255,255)`; `mono_gray` ink `RGB565(0,0,0)`.
- [ ] **Step 2: Run** `make -C tests/host uiFlowTest && tests/host/uiFlowTest`. Expected: FAIL barf splash for the
  Dark theme (the splash is still blue).
- [ ] **Step 3: Implement `splash_colors`.** Replace `BARF_BLUE`/`BARF_WHITE` with `BARF_GREEN` and `BARF_BLACK`;
  1 bpp or `ui_theme_one_color(ui_theme_get())` gives `ui_col.bg`/`ui_col.fg`. Update the file's header comment.
- [ ] **Step 4: Run** the same. Expected: `uiFlowTest` passes, 0 warnings.
- [ ] **Step 5: Commit** `BARF splash: draw in the theme's colors, Night (green) for the many-color themes`.

### Task 2: The boot splash applies the saved theme first

**Files:**
- Modify: `core/ui/ui_splash_barf.h`, `core/ui/ui_splash_barf.c`, `core/ui/ui.c` (before `ui_draw_splash` in `ui_task`)
- Test: `tests/host/uiFlowTest.c`

**Interfaces:**
- Produces: `void ui_splash_barf_theme(void);` in `ui_splash_barf.h`: `ui_theme_set((uint8_t)ui_svc_setting_get(UI_SET_THEME))`.

- [ ] **Step 1: Write the failing test** `splash_boot_theme_checks`: after `sim_reset`, `ui_svc_setting_set(UI_SET_THEME,
  UI_THEME_MONO_GRAY)`, then `ui_theme_set(UI_THEME_DARK)` (a fresh boot's state), call `ui_splash_barf_theme()`:
  `ui_theme_get() == UI_THEME_MONO_GRAY`, and a splash drawn then has corner pixel `RGB565(192,192,192)` rounded
  (`gfx_get_pixel(0,0) == ui_col.bg`, not black). Then the same with theme value 200 forced into the store (if the
  setter refuses it, `ui_theme_set(200)` directly): `ui_theme_get() == UI_THEME_DARK` and the corner is black.
- [ ] **Step 2: Run** uiFlowTest. Expected: build fails, `ui_splash_barf_theme` undeclared.
- [ ] **Step 3: Implement** the helper and the guarded call in `ui.c`.
- [ ] **Step 4: Run** uiFlowTest. Expected: pass.
- [ ] **Step 5: Commit** `BARF splash: apply the saved theme before the boot splash`.

### Task 3: Docs, gallery, size, full checks

**Files:**
- Modify: `docs/spec/ui.md` (rows for `ui.c`/`ui_splash_barf.c`, the line "The boot splash is drawn before the settings
  are read and keeps its colors in every theme"), `docs/build-config.md` (`CONFIG_BARF_SPLASH` row),
  `docs/user/03-first-boot.md` and `docs/i18n/zh/user/03-first-boot.md`, `CHANGELOG.md` (new entry on top),
  `docs/feature-matrix.md` size note if the bytes change, `docs/ux/screens/**` (gallery).

- [ ] **Step 1:** Edit the docs. **Step 2:** `make -C tests/host ui-gallery`; stage only the splash and stub-entry PNGs
  and sheets that changed. **Step 3:** `make -C tests/host -j4` (all pass, 0 warnings);
  `python3 tools/check_doc_links.py`; `python3 tools/check_generic.py`. **Step 4:** sizes with the switch on and off for
  the owner's two radios and one other ARM board, and that board with `CONFIG_UI_EXTRA_THEMES=n` clean; remove `build/t-*`.
  **Step 5:** `tools/ci.sh --steps registry,python` passes. **Step 6:** Commit `Docs and gallery: the splash follows the theme`.
