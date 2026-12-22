// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bourne Again RadioFoundry Authors
// The list Home of three to five watch slots (core/ui/ui_watch.c): a slot's bars from its level and its own floor,
// and when its last reading is too old to show
#include <stdio.h>
#include "ui/gfx.h"
#include "ui/ui_watch.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

// 6 dB a bar above the slot's floor, the first at 6 dB; none without a reading or a floor (0: none yet)
static void test_watch_bars(void)
{
	CHECK(ui_watch_bars(-120, -120) == 0);
	CHECK(ui_watch_bars(-115, -120) == 0);
	CHECK(ui_watch_bars(-114, -120) == 1);
	CHECK(ui_watch_bars(-108, -120) == 2);
	CHECK(ui_watch_bars(-80, -120) == 6);
	CHECK(ui_watch_bars(0, -120) == 0);
	CHECK(ui_watch_bars(-80, 0) == 0);
}

// Not read for more than a pass over the slots (1.5 s each at most) and the wait after a call
static void test_watch_stale(void)
{
	CHECK(!ui_watch_stale(5500, 3, 1000));
	CHECK(ui_watch_stale(5501, 3, 1000));
}

static void d_init(void) {}
static void d_flush(const void *fb, uint16_t y0, uint16_t y1) { (void)fb; (void)y0; (void)y1; }
static void d_backlight(uint8_t p) { (void)p; }

// Where an unlit bar would look lit (a one-color theme, a 1 bpp panel), a bar at least 3 px wide is the outline of the
// box a lit bar fills, a narrower one its base line; other themes fill an unlit bar in the line color
static void test_watch_bar_boxes(void)
{
	hal_display_t d = { .width = 160, .height = 120, .bpp = 16, .init = d_init, .flush = d_flush,
			    .set_backlight = d_backlight };
	for (int pass = 0; pass < 2; pass++) {
		if (pass == 1) {
			d.width = 128;
			d.height = 64;
			d.bpp = 1;
		}
		CHECK(gfx_init(&d));
		ui_layout_init();
		if (pass == 0) {
#if CONFIG_UI_EXTRA_THEMES
			ui_theme_set(UI_THEME_MONO);
#else
			continue;
#endif
		}
		gfx_clear(ui_col.bg);
		ui_watch_draw_bars(10, 10, 6, 7, 8, 2);
		CHECK(gfx_get_pixel(12, 14) == ui_col.rx);					// bar 0, lit
		CHECK(gfx_get_pixel(31, 10) == ui_col.line && gfx_get_pixel(36, 17) == ui_col.line);	// bar 3's corners
		CHECK(gfx_get_pixel(33, 14) == ui_col.bg);					// its empty middle
		ui_watch_draw_bars(10, 30, 2, 3, 8, 0);	// 2 px bars: the base line, no box
		CHECK(gfx_get_pixel(10, 37) == ui_col.dim && gfx_get_pixel(10, 32) == ui_col.bg);
	}
	d.width = 160;
	d.height = 120;
	d.bpp = 16;
	CHECK(gfx_init(&d));
	ui_layout_init();
	ui_theme_set(UI_THEME_DARK);
	gfx_clear(ui_col.bg);
	ui_watch_draw_bars(10, 10, 6, 7, 8, 2);
	CHECK(gfx_get_pixel(33, 14) == ui_col.line);	// Dark: an unlit bar filled, as before
}

int main(void)
{
	test_watch_bars();
	test_watch_stale();
	test_watch_bar_boxes();
	printf(fails ? "# FAILED uiWatchTest: %d\n" : "# PASSED uiWatchTest\n", fails);
	return fails != 0;
}
