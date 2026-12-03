<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 The Bourne Again RadioFoundry Authors -->

# BARF splash in the theme's colors: design

Status: approved by the owner, 2026-12-02. Size: a small change.

## Intent

The owner uses Night (green) on the radio and wants the boot splash to match it. Today the splash is always DOS blue
and white, whatever the theme ([the splash design](2026-11-27-barf-splash-design.md)). The owner reviewed mockups of
every theme (`spike/splash-theme`, a local throwaway branch; previews in the owner's `BARF-previews/splash-theme`) and
chose to have the splash follow the theme.

## Behavior

The layout, sizes and smoothing don't change. Only the two colors do:

| Theme | Background | Box, text and rule |
|---|---|---|
| A one-color theme: Night (red), the six other Night colors, the eight Mono themes | the theme's background | the theme's text color |
| A many-color theme: Dark, Light, High contrast | black | Night (green)'s green, `RGB565(0, 255, 0)` |

- The prompt inside the box (the radio, BARF, the cursor) is drawn in the background color, as today. The edges blend
  between the two colors.
- Mono Blue gives exactly today's splash.
- A 1 bpp panel keeps ink on paper, as today.
- At power-on the UI reads the saved theme from the settings store and applies it before it draws the splash, the
  same way it already reads the boot text there. The splash the flashing tools show (the stub entry) and the one the
  backlight test page draws use the theme already in force.

## Approaches

| Approach | Trade-off | Chosen |
|---|---|---|
| A. Always Night (green) | Two constants; a theme change later leaves the splash green | No |
| B. Follow the theme, Night (green) for the many-color themes | Reads the theme before the splash; a few dozen bytes | **Yes** (owner) |

Within B, the owner first saw blue and white kept for the many-color themes, then chose Night (green) for them.

## Constraints

- Fork code stays in `core/ui/ui_splash_barf.c`. Upstream's `ui.c` gains one guarded call before the splash, so a
  change to upstream's boot path still merges.
- Under the existing `CONFIG_BARF_SPLASH`; no new switch. With it off the build is upstream's.
- `settings_init` runs before `ui_start` (`core/app/app.c`), so the settings store is ready when the UI task draws the
  splash.

## Tests

- `uiFlowTest` splash check: on every color display class, every pixel is on the segment between the theme's
  background and text color, for each theme; spot checks that Dark is black and green, Mono Blue is today's blue and
  white, and Mono Gray is black ink on light gray.
- The boot helper: with Mono Gray saved and Dark in force, the helper puts Mono Gray in force before the splash.
- The gallery is redrawn (the splash pages change from blue to Night (green)).

## Left to the builder

The names of the helper and the color function, and how the test walks the themes.
