// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bourne Again RadioFoundry Authors
// The fork's boot splash, BARF (Bourne Again RadioFoundry): a box with a radio, "BARF" and a cursor, the name, the
// codeplug's boot text and the board and version, in the theme's two colors (CONFIG_BARF_SPLASH,
// docs/superpowers/specs/2026-11-27-barf-splash-design.md, 2026-12-02-splash-theme-design.md). ui_draw_splash calls
// it in place of the upstream mark
#ifndef UI_SPLASH_BARF_H
#define UI_SPLASH_BARF_H

#include "config.h"

#if CONFIG_BARF_SPLASH
// Draws the whole screen; the arguments are ui_draw_splash's
void ui_splash_barf(const char *board_name, const char *version, const char *line1, const char *line2);
// Puts the saved theme in force (the settings store's, ui_svc_setting_get): ui_task calls it before the boot splash,
// which it draws before the UI applies its settings, so the splash is in the radio's theme
void ui_splash_barf_theme(void);
// The row below the last thing the last call drew above the footer, for the tests: it must not pass the footer's top
int ui_splash_barf_bottom(void);
// The box of the last call (in ink), x, y, w, h, for the tests
void ui_splash_barf_box(int r[4]);
#endif

#endif
