// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bourne Again RadioFoundry Authors
// The screensaver (ui_saver.h): when it starts and ends, the key that wakes it, its frames, and how it draws the rain
// (ui_rain.c) on any panel
#include "ui_saver.h"

#if CONFIG_SCREENSAVER
#include "ui_rain.h"
#include "ui_app.h"
#include "ui_nav.h"
#include "gfx.h"
#include "font.h"
#include "radio/battery.h"

#define FRAME_MS	100	// at most 10 frames a second, whatever the panel
// Input this quiet, with no event queued, sent no key event: well past a scan (10 ms), so a key held or one whose
// event is on its way never counts (ui_saver_counts_input)
#define SAVER_QUIET_MS	200

// Rain color (UI_SET_SAVER_COLOR): 0 the theme's, then fixed colors, the Night themes' text colors and white
enum { RAIN_THEME, RAIN_GREEN, RAIN_RED, RAIN_ORANGE, RAIN_YELLOW, RAIN_CYAN, RAIN_BLUE, RAIN_PINK, RAIN_WHITE };
static const uint8_t rain_rgb[][3] = {
	[RAIN_GREEN] = { 0, 255, 0 }, [RAIN_RED] = { 255, 0, 0 }, [RAIN_ORANGE] = { 255, 150, 0 },
	[RAIN_YELLOW] = { 255, 230, 0 }, [RAIN_CYAN] = { 0, 230, 255 }, [RAIN_BLUE] = { 80, 140, 255 },
	[RAIN_PINK] = { 255, 96, 192 }, [RAIN_WHITE] = { 230, 230, 230 },
};
// The Night themes from UI_THEME_NIGHT_GREEN on, in their order (ui_screens.h): the color of each one's text
static const uint8_t night_rain[] = { RAIN_GREEN, RAIN_BLUE, RAIN_YELLOW, RAIN_CYAN, RAIN_PINK, RAIN_ORANGE };
_Static_assert(sizeof night_rain == UI_THEME_NIGHT_ORANGE - UI_THEME_NIGHT_GREEN + 1, "a rain color per Night theme");

static ui_rain_t rain;
static bool showing;
static bool rain_on;			// Screensaver: Rain
static uint8_t color, speed, density;	// the stored codes (ui_svc.h)
static uint8_t time_code;		// Screensaver time: 0 no limit, 1 5 min, 2 15 min, 3 30 min
static uint8_t low_pct;			// Settings > Power saving > Low battery warning, 0 off
static bool batt_low;			// the battery is at the warning level: latched as battery_tick's warning is
static uint32_t last_ms;		// the rain's last step
static uint32_t start_ms;		// when the rain started: Screensaver time counts from it
// The rain ran its time and the light is off: it stays off, as the off step's, until something lights the screen
static bool timed_out;
static uint16_t left_s;			// ui_saver_left_s, as of the last ui_saver_light
// The action whose long press woke the screen: a repeating key sends repeats after it until it is released, and they
// are the same hold, so they only woke the screen too. ACT_NONE once any other event comes
static uint8_t spent_long;

static void saver_end(void)
{
	showing = false;
	ui_dirty();	// the screen under the rain, as it was
}

void ui_saver_setting(uint8_t id, int32_t v)
{
	switch (id) {
	case UI_SET_SAVER:
		rain_on = v == 1;
		if (!rain_on) {
			timed_out = false;	// a new choice of Rain starts it again at the next off time
			if (showing)
				saver_end();
		}
		break;
	case UI_SET_SAVER_COLOR:
		color = (uint8_t)(v > RAIN_THEME && v <= RAIN_WHITE ? v : RAIN_THEME);
		break;
	case UI_SET_SAVER_SPEED:
		speed = (uint8_t)(v > UI_RAIN_MEDIUM && v <= UI_RAIN_HIGH ? v : UI_RAIN_MEDIUM);
		break;
	case UI_SET_SAVER_DENSITY:
		density = (uint8_t)(v > UI_RAIN_MEDIUM && v <= UI_RAIN_HIGH ? v : UI_RAIN_MEDIUM);
		break;
	case UI_SET_SAVER_TIME:
		time_code = (uint8_t)(v >= 0 && v <= 3 ? v : 0);
		break;
	case UI_SET_LOW_BATTERY:
		low_pct = (uint8_t)(v >= 0 && v <= 50 ? v : 15);	// as ui_apply_setting reads it
		if (low_pct == 0)
			batt_low = false;
		break;
	default:
		break;
	}
}

void ui_saver_reset(void)
{
	showing = false;
	timed_out = false;
	left_s = 0;
	spent_long = ACT_NONE;
	batt_low = false;
	for (uint8_t id = UI_SET_SAVER; id <= UI_SET_SAVER_DENSITY; id++)
		ui_saver_setting(id, ui_svc_setting_get(id));
	ui_saver_setting(UI_SET_SAVER_TIME, ui_svc_setting_get(UI_SET_SAVER_TIME));
	ui_saver_setting(UI_SET_LOW_BATTERY, ui_svc_setting_get(UI_SET_LOW_BATTERY));
}

// At or below the Low battery warning level, with the warning's own hysteresis (battery_tick): set at the level, clear
// 3 points above it, and 0 (unknown) changes nothing, so an emptying pack stays low
static bool saver_batt_low(void)
{
	uint8_t pct = ui_app_battery_pct();

	if (low_pct == 0)
		batt_low = false;
	else if (pct != 0 && pct <= low_pct)
		batt_low = true;
	else if (pct >= low_pct + 3u)
		batt_low = false;
	return batt_low;
}

// The rain's cells are the font's: 6x12 below the 240 px class, 8x16 from it (a 240 px panel behind a bezel draws 220,
// ui_layout_init's rule), from the set the screens' text uses (anti-aliased on a color panel where the radio has it)
static const font_t *saver_font(void)
{
	bool aa = gfx_bpp() != 1;
#if CONFIG_FONT_AA && defined(FONT_BOTH)
	aa = aa && font_aa_on;
#endif
	if (gfx_width() >= 220)
		return aa ? &font_aa_8x16 : &font_8x16;
	return aa ? &font_aa_6x12 : &font_6x12;
}

static void saver_start(uint32_t now)
{
	const font_t *f = saver_font();
	int cols = gfx_width() / f->w, rows = gfx_height() / f->h;

	// Seeded from the time it starts: a test's script gives the same frames every run (ui_rain_init clamps the grid)
	ui_rain_init(&rain, (uint8_t)cols, (uint8_t)rows, speed, density, now | 1u);
	last_ms = start_ms = now;
	showing = true;
	spent_long = ACT_NONE;
	ui_dirty();
}

__attribute__((noinline)) uint8_t ui_saver_light(uint8_t pct, uint32_t now)	// ui_saver_draw's note
{
	const radio_view_t *v = ui_view();
	bool held = false;
#if CONFIG_BACKLIGHT_TEST
	held = ui_app_backlight_hold() >= 0;	// the backlight tests have the light, and their screen must stay in view
#endif

	// A low battery, by the board's voltage level or the warning's percentage, keeps the off step: a radio left on
	// must not run itself flat
	bool low = saver_batt_low();
	left_s = 0;
	if (pct != 0)
		timed_out = false;	// woken: the next off time starts the rain again
	if (pct == 0 && rain_on && !held && !low && !timed_out && v != NULL && v->battery == RADIO_BATT_OK) {
		if (!showing)
			saver_start(now);
		// Screensaver time: the keys of most radios share the backlight, so they go dark only when the light does.
		// Counted from the rain's start; a shorter time set while it shows ends it at once
		static const uint8_t limit_min[] = { 0, 5, 15, 30 };
		uint32_t limit_ms = limit_min[time_code & 3u] * 60000u, ran = now - start_ms;
		if (limit_ms == 0 || ran < limit_ms) {
			left_s = limit_ms == 0 ? 0 : (uint16_t)((limit_ms - ran + 999u) / 1000u);
			// The dim level, Backlight Dim/Off's first step (a fifth of Brightness, at least BATT_DIM_MIN_PCT)
			return batt_backlight_pct(ui_app_brightness(), 1, 0, 1000, RADIO_BATT_OK);
		}
		timed_out = true;
	}
	if (showing)
		saver_end();
	return pct;
}

uint16_t ui_saver_left_s(void)
{
	return left_s;
}

bool ui_saver_on(void)
{
	return showing;
}

bool ui_saver_counts_input(uint32_t idle_ms, bool event_pending)
{
	return !showing || (idle_ms >= SAVER_QUIET_MS && !event_pending);
}

bool ui_saver_key(const input_event_t *ev)
{
	if (!showing) {
		if (ev->gesture == GESTURE_REPEAT && ev->action == spent_long)
			return true;
		spent_long = ACT_NONE;
		return false;
	}
	saver_end();
	if (ui_app_key_while_dark(ev))
		return false;	// PTT, MONITOR and EMERGENCY act at once, as on a dark screen
	spent_long = ev->gesture == GESTURE_LONG ? ev->action : ACT_NONE;
	return true;
}

__attribute__((noinline)) bool ui_saver_tick(uint32_t now)
{
	if (!showing || now - last_ms < FRAME_MS)
		return false;
	// By the time since the last step: a panel that takes longer than FRAME_MS to send a frame gets fewer frames, each
	// further on, and the drops keep their speed
	ui_rain_step(&rain, now - last_ms);
	last_ms = now;
	return true;
}

// Rain color Theme: a code theme's signature color, a Night theme's own color, else green
static const uint8_t *saver_rgb(void)
{
	uint8_t c = color;
	color_t sig;

	if (c == RAIN_THEME && ui_theme_signature(&sig)) {
		// A code theme: its signature color, each RGB565 channel widened to 8 bits by repeating its top bits
		static uint8_t rgb[3];
		uint8_t r5 = (uint8_t)(sig >> 11), g6 = (uint8_t)((sig >> 5) & 0x3F), b5 = (uint8_t)(sig & 0x1F);
		rgb[0] = (uint8_t)(r5 << 3 | r5 >> 2);
		rgb[1] = (uint8_t)(g6 << 2 | g6 >> 4);
		rgb[2] = (uint8_t)(b5 << 3 | b5 >> 2);
		return rgb;
	}
	if (c == RAIN_THEME) {
		uint8_t t = ui_theme_get();
		c = t == UI_THEME_NIGHT ? RAIN_RED :
		    t >= UI_THEME_NIGHT_GREEN && t <= UI_THEME_NIGHT_ORANGE ? night_rain[t - UI_THEME_NIGHT_GREEN] : RAIN_GREEN;
	}
	return rain_rgb[c];
}

// A character from the font's bitmap pixel by pixel: that is how it is mirrored, and any coverage of an anti-aliased
// glyph counts as ink, so its edges add no colors
static void saver_glyph(const font_t *f, int x, int y, char ch, bool mirror, color_t c)
{
	int top, rows;
	const uint8_t *g = font_glyph(f, (uint8_t)ch, &top, &rows);

	if (g == NULL)
		return;
	int stride = (f->w * f->bpp + 7) / 8;
	for (int gy = 0; gy < rows; gy++, g += stride)
		for (int gx = 0; gx < f->w; gx++) {
			unsigned ink = f->bpp == 1 ? g[gx / 8] >> (7 - gx % 8) & 1u : g[gx / 4] >> (6 - 2 * (gx % 4)) & 3u;
			if (ink)
				gfx_pixel(x + (mirror ? f->w - 1 - gx : gx), y + top + gy, c);
		}
}

// noinline (this and ui_saver_tick): LTO otherwise inlines the rain into the frame code and that into ui_task, whose
// frame sits under every key path (ui_app_tick's note): 40 bytes there overflowed a radio whose UI stack had none spare
__attribute__((noinline)) void ui_saver_draw(void)
{
	const font_t *f = saver_font();
	const uint8_t *rgb = saver_rgb();
	color_t shade[UI_RAIN_SHADES];
	bool ink_only = gfx_bpp() == 1;	// a one-bit panel: ink, without the fade

	ui_rain_shades(rgb[0], rgb[1], rgb[2], shade);
	gfx_clear(0);
	if (gfx_bpp() == 4) {
		// The palette in the same order every frame, black, the head, the trail: gfx resends the whole panel when an
		// entry changes, and the shades in use would otherwise take entries in a different order each frame
		for (int i = 0; i < UI_RAIN_SHADES; i++)
			gfx_pixel(0, 0, shade[i]);
		gfx_pixel(0, 0, 0);
	}
	int x0 = (gfx_width() - rain.cols * f->w) / 2;
	for (uint8_t c = 0; c < rain.cols; c++)
		for (uint8_t r = 0; r <= rain.rows; r++) {	// rows + 1: the last is cut by the panel's bottom
			char ch;
			bool mirror;
			int s = ui_rain_cell(&rain, c, r, &ch, &mirror);
			if (s >= 0)
				saver_glyph(f, x0 + c * f->w, r * f->h, ch, mirror, ink_only ? 1 : shade[s]);
		}
}

#endif
