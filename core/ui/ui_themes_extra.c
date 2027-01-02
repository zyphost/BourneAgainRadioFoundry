// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bourne Again RadioFoundry Authors
// The fork's extra themes (ui_themes_extra.h): each fills every color, as a palette of the theme file does
#include <stddef.h>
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

// Each family of themes is a short palette and a map that gives every color of ui_colors_t its palette entry: data in
// place of code, about 250 bytes less. ROLE names a color's place in the map; one left out takes entry 0, the background
#define ROLES		(sizeof(ui_colors_t) / sizeof(color_t))
#define ROLE(r)		[offsetof(ui_colors_t, r) / sizeof(color_t)]

// Night in another color: the same roles as the theme file's [palette.night], from four steps of the color's brightest
// (its 176, 112 and 56 over 255, the ratios of the four reds; integer, rounded down). One color, so Home's elements are
// in the text color, the live caller in RX's, and the highlight is reverse video
enum { N_BG, N_C4, N_C3, N_C2, N_C1, N_COLORS };
#define NIGHT_STEP(r, g, b, n)	RGB565((r) * (n) / 255, (g) * (n) / 255, (b) * (n) / 255)
#define NIGHT_PAL(r, g, b)	{ RGB565(0, 0, 0), NIGHT_STEP(r, g, b, 255), NIGHT_STEP(r, g, b, 176), \
	NIGHT_STEP(r, g, b, 112), NIGHT_STEP(r, g, b, 56) }
static const color_t night_pals[][N_COLORS] = {
	NIGHT_PAL(0, 255, 0), NIGHT_PAL(80, 140, 255), NIGHT_PAL(255, 230, 0), NIGHT_PAL(0, 230, 255), NIGHT_PAL(255, 96, 192),
	NIGHT_PAL(255, 150, 0),
};
static const uint8_t night_map[ROLES] = {
	ROLE(fg) = N_C4, ROLE(tx) = N_C4, ROLE(warn) = N_C4, ROLE(idle_fg) = N_C4,
	ROLE(dim) = N_C3, ROLE(rx) = N_C3, ROLE(priv) = N_C3,
	ROLE(line) = N_C2, ROLE(idle) = N_C1, ROLE(hint_bg) = N_C1,
	// the pills' words (pill_fg, pill_dark_fg), strip_warn and focus_fg are the background, on the brightest
	ROLE(strip_bg) = N_C4, ROLE(focus) = N_C4, ROLE(chnum) = N_C4,
	ROLE(zone) = N_C4, ROLE(name) = N_C4, ROLE(talk) = N_C4, ROLE(caller) = N_C4, ROLE(dbm) = N_C4, ROLE(chip) = N_C3,
	ROLE(caller_live) = N_C3,
};

// The Mono themes: one background and one text color and nothing else, for an eye that wants one hue and a bright
// field (Mono Blue, the first, is DOS EDIT's). The pills, the focus row and the filled strip are reverse video. White
// text needs a dark enough background: each one is at least 5:1 against it (bright yellow or cyan would be about 1.3:1)
enum { M_BACK, M_TEXT, M_COLORS };
#define MONO_WHITE	RGB565(255, 255, 255)
static const color_t mono_pals[][M_COLORS] = {
	{ RGB565(0, 0, 170), MONO_WHITE },		// Mono Blue
	{ RGB565(0, 100, 0), MONO_WHITE },		// Mono Green
	{ RGB565(192, 192, 192), RGB565(0, 0, 0) },	// Mono Gray: black on light gray, as a DOS dialog
	{ RGB565(0, 0, 0), MONO_WHITE },		// Mono Black
	{ RGB565(190, 20, 120), MONO_WHITE },		// Mono Pink
	{ RGB565(190, 70, 0), MONO_WHITE },		// Mono Orange
	{ RGB565(130, 110, 0), MONO_WHITE },		// Mono Yellow: dark gold, so white text reads
	{ RGB565(0, 110, 130), MONO_WHITE },		// Mono Cyan: teal, so white text reads
};
static const uint8_t mono_map[ROLES] = {
	ROLE(fg) = M_TEXT, ROLE(dim) = M_TEXT, ROLE(line) = M_TEXT, ROLE(tx) = M_TEXT, ROLE(rx) = M_TEXT, ROLE(warn) = M_TEXT,
	ROLE(idle) = M_TEXT, ROLE(priv) = M_TEXT,
	// the words on the pills and the highlight are the background, and hint_bg is too: text goes on it, and a hint row
	// in the text color would hide it
	ROLE(strip_bg) = M_TEXT, ROLE(focus) = M_TEXT, ROLE(chnum) = M_TEXT,
	ROLE(zone) = M_TEXT, ROLE(name) = M_TEXT, ROLE(talk) = M_TEXT, ROLE(chip) = M_TEXT, ROLE(caller) = M_TEXT,
	ROLE(dbm) = M_TEXT, ROLE(caller_live) = M_TEXT,
};

// A code theme: Home's elements in the scheme's colors, and its own highlight
#define C(c)	(offsetof(code_pal_t, c) / sizeof(color_t))
static const uint8_t code_map[ROLES] = {
	ROLE(bg) = C(bg), ROLE(fg) = C(fg), ROLE(idle_fg) = C(fg), ROLE(dim) = C(dim), ROLE(idle) = C(dim), ROLE(zone) = C(dim),
	ROLE(line) = C(line), ROLE(hint_bg) = C(hint), ROLE(tx) = C(tx), ROLE(rx) = C(rx), ROLE(warn) = C(warn),
	ROLE(focus) = C(focus), ROLE(priv) = C(name), ROLE(name) = C(name),
	ROLE(pill_fg) = C(bg), ROLE(pill_dark_fg) = C(bg),	// dark words on the bright pills and strip
	ROLE(talk) = C(talk), ROLE(chip) = C(chip), ROLE(caller) = C(caller), ROLE(caller_live) = C(caller),
	ROLE(dbm) = C(num), ROLE(chnum) = C(num),
	// The scheme's selection color is close to its background (Solarized's 1.15:1), so the selected row's text takes
	// the signature color: the row stands out by its text
	ROLE(strip_bg) = C(sig), ROLE(focus_fg) = C(sig), ROLE(strip_warn) = C(bg),
};
#undef C

bool ui_theme_extra_colors(uint8_t theme, ui_colors_t *c)
{
	const color_t *pal;
	const uint8_t *map;
	if (ui_theme_code(theme)) {
		pal = &code_pals[theme - UI_THEME_MONOKAI].bg;
		map = code_map;
	} else if (theme >= UI_THEME_NIGHT_GREEN && theme < UI_THEME_MONO) {
		pal = night_pals[theme - UI_THEME_NIGHT_GREEN];
		map = night_map;
	} else if (theme >= UI_THEME_MONO && theme <= UI_THEME_MONO_CYAN) {
		pal = mono_pals[theme - UI_THEME_MONO];
		map = mono_map;
	} else {
		return false;
	}
	color_t *out = &c->bg;	// the struct is colors only, so it is walked as a table of them
	for (unsigned i = 0; i < ROLES; i++)
		out[i] = pal[map[i]];
	return true;
}
#endif
