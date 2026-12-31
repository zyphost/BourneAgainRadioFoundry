// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bourne Again RadioFoundry Authors
// The fork's extra themes (ui_themes_extra.h): each fills every color, as a palette of the theme file does
#include "config.h"
#include "ui_themes_extra.h"

#if CONFIG_UI_EXTRA_THEMES
// Each scheme's own colors (docs/superpowers/specs/2026-12-19-code-themes-design.md). TX, RX and warnings keep their
// meaning in the scheme's red, green and orange or yellow; Home's other elements take its colors that mean nothing.
// sig: the signature color (the filled strip, the splash's ink, the rain); num: the channel number and the dBm
typedef struct {
	color_t bg, fg, dim, line, hint, tx, rx, warn, num, name, talk, chip, caller, sig, focus;
} code_pal_t;
#define HEX565(c)	RGB565(((c) >> 16) & 0xFFu, ((c) >> 8) & 0xFFu, (c) & 0xFFu)
#define CODE_PAL(bg, fg, dim, line, hint, tx, rx, warn, num, name, talk, chip, caller, sig, focus) { HEX565(bg), \
	HEX565(fg), HEX565(dim), HEX565(line), HEX565(hint), HEX565(tx), HEX565(rx), HEX565(warn), HEX565(num), \
	HEX565(name), HEX565(talk), HEX565(chip), HEX565(caller), HEX565(sig), HEX565(focus) }
static const code_pal_t code_pals[] = {
	//        bg        fg        dim       line      hint      tx        rx        warn      num       name      talk      chip      caller    sig       focus
	CODE_PAL(0x272822, 0xF8F8F2, 0x75715E, 0x49483E, 0x3E3D32, 0xF92672, 0xA6E22E, 0xFD971F, 0xAE81FF, 0x66D9EF, 0xE6DB74, 0xAE81FF, 0xF8F8F2, 0xE6DB74, 0x49483E),	// Monokai
	// Sunburst has no red of its own: a plain red for TX, its gold for warnings, apart from the orange talk line
	CODE_PAL(0x000000, 0xF8F8F8, 0xAEAEAE, 0x333333, 0x1A1A1A, 0xEF4F4F, 0x65B042, 0xE9C062, 0x3387CC, 0x89BDFF, 0xE28964, 0x9B859D, 0xF8F8F8, 0x89BDFF, 0x2C3033),	// Sunburst
	CODE_PAL(0x000000, 0xFFFFFF, 0x8E8E93, 0x2F2F2F, 0x1C1C1C, 0xFF2C38, 0x41CC45, 0xE67D2A, 0x786DFF, 0x00A0FF, 0xD31895, 0x786DFF, 0xFFFFFF, 0x00A0FF, 0x262626),	// Xcode Midnight
	CODE_PAL(0x282A36, 0xF8F8F2, 0x6272A4, 0x44475A, 0x343746, 0xFF5555, 0x50FA7B, 0xFFB86C, 0xBD93F9, 0x8BE9FD, 0xF1FA8C, 0xFF79C6, 0xF8F8F2, 0xBD93F9, 0x44475A),	// Dracula
	CODE_PAL(0x002B36, 0x93A1A1, 0x586E75, 0x073642, 0x073642, 0xDC322F, 0x859900, 0xB58900, 0xD33682, 0x268BD2, 0x2AA198, 0x6C71C4, 0xEEE8D5, 0x268BD2, 0x073642),	// Solarized Dark
	CODE_PAL(0x2E3440, 0xD8DEE9, 0x616E88, 0x434C5E, 0x3B4252, 0xBF616A, 0xA3BE8C, 0xEBCB8B, 0xB48EAD, 0x88C0D0, 0x8FBCBB, 0x81A1C1, 0xECEFF4, 0x88C0D0, 0x434C5E),	// Nord
	CODE_PAL(0x282828, 0xEBDBB2, 0x928374, 0x504945, 0x3C3836, 0xFB4934, 0xB8BB26, 0xFE8019, 0xD3869B, 0x8EC07C, 0xFABD2F, 0x83A598, 0xFBF1C7, 0xFABD2F, 0x504945),	// Gruvbox
	CODE_PAL(0x282C34, 0xABB2BF, 0x5C6370, 0x3E4451, 0x2C313A, 0xE06C75, 0x98C379, 0xD19A66, 0xC678DD, 0x61AFEF, 0x56B6C2, 0xC678DD, 0xDCDFE4, 0x61AFEF, 0x3E4451),	// One Dark
};
_Static_assert(sizeof code_pals / sizeof code_pals[0] == UI_THEME_LAST - UI_THEME_MONOKAI + 1, "a palette per code theme");

color_t ui_theme_code_sig(uint8_t theme)
{
	return code_pals[theme - UI_THEME_MONOKAI].sig;
}

// Home's elements in the text color, the live caller in RX's, and the highlight in reverse video: a theme of one color
static void one_color(ui_colors_t *c)
{
	c->zone = c->name = c->talk = c->caller = c->dbm = c->fg;
	c->chip = c->dim;
	c->caller_live = c->rx;
	c->strip_bg = c->focus = c->chnum = c->fg;
	c->strip_warn = c->focus_fg = c->bg;
	c->pill_dark_fg = c->pill_fg;
}

// Night in another color: the same roles as the theme file's [palette.night], from four steps of the color's brightest
// (its 176, 112 and 56 over 255, the ratios of the four reds; integer, rounded down)
static void night_color(ui_colors_t *c, const uint8_t rgb[3])
{
#define NIGHT_STEP(n)	RGB565(rgb[0] * (n) / 255, rgb[1] * (n) / 255, rgb[2] * (n) / 255)
	color_t c4 = NIGHT_STEP(255), c3 = NIGHT_STEP(176), c2 = NIGHT_STEP(112), c1 = NIGHT_STEP(56);
#undef NIGHT_STEP
	c->bg = c->pill_fg = RGB565(0, 0, 0);	// the pill's word on the brightest
	c->fg = c->tx = c->warn = c->idle_fg = c4;
	c->dim = c->rx = c->priv = c3;
	c->line = c2;
	c->idle = c->hint_bg = c1;
	one_color(c);
}

// The Mono themes: one background and one text color and nothing else, for an eye that wants one hue and a bright
// field (Mono Blue, the first, is DOS EDIT's). The pills, the focus row and the filled strip are reverse video. White
// text needs a dark enough background: each one is at least 5:1 against it (bright yellow or cyan would be about 1.3:1)
static void mono_colors(ui_colors_t *c, color_t back, color_t text)
{
	c->bg = c->pill_fg = c->idle_fg = back;
	c->fg = c->dim = c->line = c->tx = c->rx = c->warn = text;
	c->idle = c->priv = text;
	c->hint_bg = back;		// text on it; a hint row in the text color would hide it
	one_color(c);
}

// A code theme: Home's elements in the scheme's colors, and its own highlight
static void code_colors(ui_colors_t *c, const code_pal_t *p)
{
	c->bg = p->bg;
	c->fg = c->idle_fg = p->fg;
	c->dim = c->idle = c->zone = p->dim;
	c->line = p->line;
	c->hint_bg = p->hint;
	c->tx = p->tx;
	c->rx = p->rx;
	c->warn = p->warn;
	c->focus = p->focus;
	c->priv = c->name = p->name;
	c->pill_fg = c->pill_dark_fg = p->bg;	// dark words on the bright pills and strip
	c->talk = p->talk;
	c->chip = p->chip;
	c->caller = c->caller_live = p->caller;
	c->dbm = c->chnum = p->num;
	// The scheme's selection color is close to its background (Solarized's 1.15:1), so the selected row's text takes
	// the signature color: the row stands out by its text
	c->strip_bg = c->focus_fg = p->sig;
	c->strip_warn = p->bg;
}

bool ui_theme_extra_colors(uint8_t theme, ui_colors_t *c)
{
	if (ui_theme_code(theme)) {
		code_colors(c, &code_pals[theme - UI_THEME_MONOKAI]);
	} else if (theme >= UI_THEME_NIGHT_GREEN && theme < UI_THEME_MONO) {
		static const uint8_t rgb[][3] = {
			{ 0, 255, 0 }, { 80, 140, 255 }, { 255, 230, 0 }, { 0, 230, 255 }, { 255, 96, 192 }, { 255, 150, 0 },
		};
		night_color(c, rgb[theme - UI_THEME_NIGHT_GREEN]);
	} else if (theme >= UI_THEME_MONO && theme <= UI_THEME_MONO_CYAN) {
		static const uint8_t rgb[][6] = {	// background, then text
			{ 0, 0, 170, 255, 255, 255 },		// Mono Blue
			{ 0, 100, 0, 255, 255, 255 },		// Mono Green
			{ 192, 192, 192, 0, 0, 0 },		// Mono Gray: black on light gray, as a DOS dialog
			{ 0, 0, 0, 255, 255, 255 },		// Mono Black
			{ 190, 20, 120, 255, 255, 255 },	// Mono Pink
			{ 190, 70, 0, 255, 255, 255 },		// Mono Orange
			{ 130, 110, 0, 255, 255, 255 },		// Mono Yellow: dark gold, so white text reads
			{ 0, 110, 130, 255, 255, 255 },		// Mono Cyan: teal, so white text reads
		};
		const uint8_t *m = rgb[theme - UI_THEME_MONO];
		mono_colors(c, RGB565(m[0], m[1], m[2]), RGB565(m[3], m[4], m[5]));
	} else {
		return false;
	}
	return true;
}
#endif
