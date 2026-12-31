// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bourne Again RadioFoundry Authors
// The fork's extra themes (CONFIG_UI_EXTRA_THEMES): the Night colors, the Mono themes and the code themes, beside
// upstream's four, whose colors come from the theme file (themes/default/theme.toml)
#ifndef UI_THEMES_EXTRA_H
#define UI_THEMES_EXTRA_H

#include <stdbool.h>
#include <stdint.h>
#include "ui_screens.h"

#if CONFIG_UI_EXTRA_THEMES
// Every color of one of the fork's themes, with its own highlight. False for any other theme: c is unchanged
bool ui_theme_extra_colors(uint8_t theme, ui_colors_t *c);
// A code theme's signature color
color_t ui_theme_code_sig(uint8_t theme);
#endif

// A code theme: a code editor's color scheme
static inline bool ui_theme_code(uint8_t theme)
{
	return CONFIG_UI_EXTRA_THEMES && theme >= UI_THEME_MONOKAI && theme <= UI_THEME_LAST;
}

#endif
