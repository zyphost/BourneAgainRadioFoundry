// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bourne Again RadioFoundry Authors
// The screensaver's rain engine (core/ui/ui_rain.c): characters, seeded repeatability, bounds, speed and density per
// setting, step quanta and the shade ramp
#include <stdio.h>
#include <string.h>
#include "ui/ui_rain.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

static ui_rain_t ra, rb;

static void test_rain_chars(void)
{
	CHECK(strlen(ui_rain_chars) == 46);
	ui_rain_init(&ra, 26, 10, UI_RAIN_MEDIUM, UI_RAIN_MEDIUM, 7);
	int mirrored = 0, total = 0;
	for (int c = 0; c < ra.cols; c++)
		for (int r = 0; r <= ra.rows; r++) {
			CHECK((ra.cell[c][r] & 0x3F) < 46);
			mirrored += (ra.cell[c][r] & 0x80) != 0;
			total++;
		}
	CHECK(mirrored * 100 >= total * 35 && mirrored * 100 <= total * 65);
}

static void test_rain_same_seed_same_frames(void)
{
	ui_rain_init(&ra, 26, 10, UI_RAIN_MEDIUM, UI_RAIN_MEDIUM, 42);
	ui_rain_init(&rb, 26, 10, UI_RAIN_MEDIUM, UI_RAIN_MEDIUM, 42);
	for (int i = 0; i < 300; i++) {
		ui_rain_step(&ra, 50);
		ui_rain_step(&rb, 50);
	}
	CHECK(memcmp(&ra, &rb, sizeof ra) == 0);
	ui_rain_init(&rb, 26, 10, UI_RAIN_MEDIUM, UI_RAIN_MEDIUM, 43);
	for (int i = 0; i < 300; i++)
		ui_rain_step(&rb, 50);
	CHECK(memcmp(&ra, &rb, sizeof ra) != 0);
}

static void test_rain_inside_grid(void)
{
	for (uint8_t d = 0; d < 3; d++) {
		ui_rain_init(&ra, 26, 10, UI_RAIN_MEDIUM, d, 5);
		for (int i = 0; i < 2000; i++) {
			ui_rain_step(&ra, 50);
			for (int c = 0; c < 30; c++)
				for (int r = 0; r < 14; r++) {
					char ch = 0;
					bool m;
					int s = ui_rain_cell(&ra, (uint8_t)c, (uint8_t)r, &ch, &m);

					if (c >= ra.cols || r > ra.rows) {
						CHECK(s == -1);
						continue;
					}
					CHECK(s >= -1 && s <= 6);
					if (s >= 0)
						CHECK(ch && strchr(ui_rain_chars, ch));
				}
		}
	}
}

static void test_rain_clamp(void)
{
	ui_rain_init(&ra, 50, 30, UI_RAIN_MEDIUM, UI_RAIN_MEDIUM, 1);
	CHECK(ra.cols == 40 && ra.rows == 26);
}

static void test_rain_prewarm(void)
{
	ui_rain_init(&ra, 26, 10, UI_RAIN_MEDIUM, UI_RAIN_MEDIUM, 1);
	int lit = 0;
	for (int c = 0; c < ra.cols; c++)
		for (int r = 0; r <= ra.rows; r++)
			lit += ui_rain_cell(&ra, (uint8_t)c, (uint8_t)r, NULL, NULL) >= 0;
	CHECK(lit > 0);
}

static void test_rain_speed(void)
{
	static const struct { uint8_t code; int base; } t[] = { { UI_RAIN_LOW, 64 }, { UI_RAIN_MEDIUM, 128 }, { UI_RAIN_HIGH, 256 } };

	for (unsigned k = 0; k < 3; k++) {
		ui_rain_init(&ra, 26, 10, t[k].code, UI_RAIN_HIGH, 9);
		long sum = 0, n = 0;
		for (int i = 0; i < 2000; i++) {
			ui_rain_drop_t was[UI_RAIN_COLS_MAX];

			memcpy(was, ra.drop, sizeof was);
			ui_rain_step(&ra, 50);
			for (int c = 0; c < ra.cols; c++) {
				if (!was[c].trail && ra.drop[c].trail) {
					int s = ra.drop[c].speed;

					CHECK(s * 10 >= t[k].base * 6 - 10 && s * 10 <= t[k].base * 14 + 10);
					sum += s;
					n++;
				} else if (was[c].trail && ra.drop[c].trail) {
					CHECK(ra.drop[c].head - was[c].head == was[c].speed);
				}
			}
		}
		CHECK(n > 100);
		CHECK(n && sum * 100 >= n * t[k].base * 95 && sum * 100 <= n * t[k].base * 105);
	}
}

static void test_rain_density(void)
{
	static const struct { uint8_t code; int pm, tmin, tmax; } t[] = {
		{ UI_RAIN_LOW, 15, 4, 9 }, { UI_RAIN_MEDIUM, 40, 6, 14 }, { UI_RAIN_HIGH, 100, 10, 22 } };

	for (unsigned k = 0; k < 3; k++) {
		ui_rain_init(&ra, 40, 26, UI_RAIN_MEDIUM, t[k].code, 11);
		long spawns = 0, idle = 0;
		for (int i = 0; i < 5000; i++) {
			ui_rain_drop_t was[UI_RAIN_COLS_MAX];

			memcpy(was, ra.drop, sizeof was);
			ui_rain_step(&ra, 50);
			for (int c = 0; c < ra.cols; c++) {
				if (was[c].trail)
					continue;
				idle++;
				if (ra.drop[c].trail) {
					spawns++;
					CHECK(ra.drop[c].trail >= t[k].tmin && ra.drop[c].trail <= t[k].tmax);
				}
			}
		}
		CHECK(spawns * 1000 * 100 >= idle * t[k].pm * 85 && spawns * 1000 * 100 <= idle * t[k].pm * 115);
	}
}

static void test_rain_step_quanta(void)
{
	ui_rain_t c, d;

	ui_rain_init(&ra, 26, 10, UI_RAIN_MEDIUM, UI_RAIN_MEDIUM, 42);
	rb = ra;
	ui_rain_step(&ra, 120);
	ui_rain_step(&rb, 50);
	ui_rain_step(&rb, 50);
	ui_rain_step(&rb, 20);
	CHECK(memcmp(&ra, &rb, sizeof ra) == 0);
	ui_rain_init(&c, 26, 10, UI_RAIN_MEDIUM, UI_RAIN_MEDIUM, 42);
	d = c;
	ui_rain_step(&c, 60000);
	for (int i = 0; i < 20; i++)
		ui_rain_step(&d, 50);
	CHECK(memcmp(&c, &d, sizeof c) == 0);
}

static void test_rain_shades(void)
{
	color_t s[UI_RAIN_SHADES];

	ui_rain_shades(0, 255, 0, s);
	CHECK(s[0] == RGB565(165, 255, 165));
	CHECK(s[1] == RGB565(0, 255, 0));
	CHECK(s[2] == RGB565(0, 214, 0));
	CHECK(s[6] == RGB565(0, 51, 0));
}

int main(void)
{
	test_rain_chars();
	test_rain_same_seed_same_frames();
	test_rain_inside_grid();
	test_rain_clamp();
	test_rain_prewarm();
	test_rain_speed();
	test_rain_density();
	test_rain_step_quanta();
	test_rain_shades();
	printf(fails ? "# FAILED uiRainTest: %d\n" : "# PASSED uiRainTest\n", fails);
	return fails != 0;
}
