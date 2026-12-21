<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 The RadioFoundry Authors -->
# Large caller ID stored copy Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Scale the large callsign once and copy it on later frames, with the same pixels.

**Architecture:** A generic stored copy of a scaled text in `core/ui/gfx_scale.c` (`gfx_scaled_t`), used by
`ui_big_caller_draw` with one static buffer; a count of scalings on the debug link.

**Tech Stack:** C (gnu99), host tests (gfxTest, uiFlowTest), debug link view keys.

**Spec:** `docs/superpowers/specs/2026-12-21-caller-cache-design.md`

## Global Constraints

- Pixels drawn exactly as `gfx_text_scaled` with today's `big_plot` (smooth: `a = (c * 3 + 128) / 256`, 3 solid,
  1..2 `gfx_pixel_edge`; else solid from `c >= 128`).
- Under `CONFIG_BIG_CALLER` (gfx_scale.c's block is `CONFIG_BARF_SPLASH || CONFIG_BIG_CALLER`: the copy only with
  `CONFIG_BIG_CALLER`); `gfx_pixel_edge` only with `CONFIG_FONT_AA`.
- `BIG_CALLER_STORE_BYTES` default `GFX_FB_BYTES / 4u`, a board may define it; no radio named in core.
- Zero warnings; AGENTS.md rules (SPDX, US English, comments say why).

## Review Focus

- Text, size, font or smoothing changes between frames: scaled again, never a stale copy.
- A copy too small for the text: drawn directly, same pixels.
- Edge pixels over a background that is not the screen's: blended with what is there when drawn.
- A theme change mid-call (smooth to Mono): the copy's key changes.
- Text longer than the key's 31 characters: never matched by mistake.

---

### Task 1: `gfx_scaled_t` in gfx_scale.c

**Files:** Modify `core/ui/gfx.h`, `core/ui/gfx_scale.c`; Test `tests/host/gfxTest.c`

**Interfaces:**
- Produces: `typedef struct { uint8_t *buf; uint32_t cap; const font_t *f; char t[32]; int16_t ch, w; uint8_t smooth, valid; uint32_t scaled; } gfx_scaled_t;`
  and `int gfx_text_scaled_draw(gfx_scaled_t *k, const font_t *f, int x, int y, const char *t, int ch, bool smooth, color_t c);`
  (returns the x after the text, as `gfx_text_scaled`).

- [ ] **Step 1: failing gfxTest `scaled_store`**: for 1 bpp and AA fonts, texts "Q1ABC", "VE3/Q1ABC", "W", heights 20, 37, 64, smooth on and off: the frame after `gfx_text_scaled_draw` equals the frame after `gfx_text_scaled` with the reference plot (framebuffer compared pixel by pixel, over a background with a filled rectangle under part of the text); drawing the same text again leaves `scaled` unchanged and the same pixels; another text, height, font or smoothing adds one to `scaled`; with `cap` too small `valid` stays 0, `scaled` counts nothing stored and the pixels are the same; a 40-character text is drawn and never matched.
- [ ] **Step 2: run `make -C tests/host gfxTest && ./gfxTest`**: Expected: build fails (no `gfx_text_scaled_draw`).
- [ ] **Step 3: implement** the store (ink rows of `(w * bits + 7) / 8` bytes) and the draw from it (solid runs by `gfx_fill`, edges by `gfx_pixel_edge`).
- [ ] **Step 4: run gfxTest**: Expected: PASS.
- [ ] **Step 5: commit** "UI: a stored copy of a scaled text".

### Task 2: the large callsign drawn from it, and `ui.big_scaled`

**Files:** Modify `core/ui/ui_screens.c` (`ui_big_caller_draw`, drop `big_plot`), `core/ui/ui_screens.h`, `core/ui/ui.c` or the status path, `core/debuglink/debuglink_view.c`; Test `tests/host/uiFlowTest.c`

**Interfaces:** Consumes Task 1. Produces `uint32_t ui_big_caller_scaled(void)` and view key `ui.big_scaled`.

- [ ] **Step 1: failing uiFlowTest `big_caller_store_checks`**: a DMR call, then the YSF call screen, on 160x128 and 240x320i10x5: after `wait:2000` more frames `ui_big_caller_scaled()` grew by 1 at most from the call's first frame; a new caller (another `rx:`) scales once more; `bigcaller:small` after max scales once more.
- [ ] **Step 2: run it**: Expected: build fails (no `ui_big_caller_scaled`).
- [ ] **Step 3: implement**: static buffer of `BIG_CALLER_STORE_BYTES`; `ui_big_caller_draw` calls `gfx_text_scaled_draw`; the debug link prints `ui.big_scaled`.
- [ ] **Step 4: run `make -C tests/host -j4 run-ui run-ui-layout` and `ui-gallery`**: Expected: all PASS, layout 0 problems, gallery unchanged.
- [ ] **Step 5: commit** "UI: Large caller ID scales a callsign once".

### Task 3: docs, sizes, CI

- [ ] ui.md 2.7 (drawing), the debug link's view key doc, CHANGELOG under #37, feature-matrix cost row (RAM), FORK.md if it lists the view key.
- [ ] Builds: the two boards the owner runs with `CONFIG_BIG_CALLER=n`, 0 warnings; every board with the switch links (one had 512 B of RAM left).
- [ ] `JOBS=4 tools/ci.sh --quick` on the owner's two boards: all checks passed; then `rm -rf build/ci`.
- [ ] Commit "Docs: Large caller ID's stored copy".
