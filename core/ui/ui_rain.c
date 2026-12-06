// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bourne Again RadioFoundry Authors
// The screensaver's digital rain (ui_rain.h): drops fall down their columns, each leaving a fading trail, and
// characters keep changing under them. Seeded, so a test sees the same frames every run
#include "ui_rain.h"

#if CONFIG_SCREENSAVER
#include <string.h>

const char ui_rain_chars[] = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ$+-*/=<>:.";
#define NCHARS	(sizeof ui_rain_chars - 1)

#define PREWARM_STEPS	200	// 10 s, so the screen starts mid-rain
#define STEP_CAP_MS	1000	// one call runs at most this much, so a long sleep doesn't spin

static inline uint32_t rain_rand(uint32_t *s)
{
	uint32_t x = *s;

	x ^= x << 13;
	x ^= x >> 17;
	x ^= x << 5;
	return *s = x;
}

static uint8_t new_char(ui_rain_t *r)
{
	uint8_t c = (uint8_t)(rain_rand(&r->rng) % NCHARS);

	// The mirrored half is drawn flipped, like the film's katakana, from the same table
	return (rain_rand(&r->rng) & 0x100u) ? c | 0x80u : c;
}

// Q8 base speed (rows a step) and the trail's range for a density
static uint16_t speed_base(uint8_t code)
{
	return code == UI_RAIN_LOW ? 64 : code == UI_RAIN_HIGH ? 256 : 128;
}

static void density_params(uint8_t code, uint16_t *per_mille, uint8_t *tmin, uint8_t *tmax)
{
	switch (code) {
	case UI_RAIN_LOW:
		*per_mille = 15; *tmin = 4; *tmax = 9;
		break;
	case UI_RAIN_HIGH:
		*per_mille = 100; *tmin = 10; *tmax = 22;
		break;
	default:
		*per_mille = 40; *tmin = 6; *tmax = 14;
		break;
	}
}

static void rain_one(ui_rain_t *r)
{
	uint16_t per_mille;
	uint8_t tmin, tmax;

	density_params(r->density, &per_mille, &tmin, &tmax);
	for (uint8_t c = 0; c < r->cols; c++) {
		ui_rain_drop_t *d = &r->drop[c];

		if (!d->trail) {
			if (rain_rand(&r->rng) % 1000 < per_mille) {
				d->head = 0;
				d->speed = (uint16_t)(speed_base(r->speed) * (154 + rain_rand(&r->rng) % 205) / 256);
				d->trail = (uint8_t)(tmin + rain_rand(&r->rng) % (tmax - tmin + 1u));
				r->cell[c][0] = new_char(r);
			}
			continue;
		}
		uint8_t from = (uint8_t)(d->head >> 8);

		d->head = (uint16_t)(d->head + d->speed);
		for (uint8_t row = from + 1; row <= (d->head >> 8) && row <= r->rows; row++)
			r->cell[c][row] = new_char(r);
		if ((d->head >> 8) - d->trail > r->rows)
			d->trail = 0;
	}
	for (uint8_t i = 0; i < r->cols / 3; i++) {
		uint8_t c = (uint8_t)(rain_rand(&r->rng) % r->cols);
		uint8_t row = (uint8_t)(rain_rand(&r->rng) % (r->rows + 1u));

		r->cell[c][row] = new_char(r);
	}
}

void ui_rain_init(ui_rain_t *r, uint8_t cols, uint8_t rows, uint8_t speed, uint8_t density, uint32_t seed)
{
	memset(r, 0, sizeof *r);
	r->cols = cols > UI_RAIN_COLS_MAX ? UI_RAIN_COLS_MAX : cols;
	r->rows = rows > UI_RAIN_ROWS_MAX ? UI_RAIN_ROWS_MAX : rows;
	r->speed = speed;
	r->density = density;
	r->rng = seed ? seed : 1;
	for (uint8_t c = 0; c < r->cols; c++)
		for (uint8_t row = 0; row <= r->rows; row++)
			r->cell[c][row] = new_char(r);
	for (int i = 0; i < PREWARM_STEPS; i++)
		rain_one(r);
}

void ui_rain_step(ui_rain_t *r, uint32_t ms)
{
	r->rest_ms = (uint16_t)(r->rest_ms + (ms > STEP_CAP_MS ? STEP_CAP_MS : ms));
	while (r->rest_ms >= UI_RAIN_STEP_MS) {
		r->rest_ms = (uint16_t)(r->rest_ms - UI_RAIN_STEP_MS);
		rain_one(r);
	}
}

int ui_rain_cell(const ui_rain_t *r, uint8_t col, uint8_t row, char *ch, bool *mirror)
{
	if (col >= r->cols || row > r->rows)
		return -1;
	const ui_rain_drop_t *d = &r->drop[col];

	if (!d->trail)
		return -1;
	int h = d->head >> 8;
	int lo = h - d->trail + 1;
	int dist = h - row;

	if (lo < 0)
		lo = 0;
	if (row < lo || row > h)
		return -1;
	uint8_t v = r->cell[col][row];

	if (ch)
		*ch = ui_rain_chars[v & 0x3F];
	if (mirror)
		*mirror = (v & 0x80) != 0;
	if (dist == 0)
		return 0;
	int s = dist * 6 / d->trail;

	return 1 + (s > 5 ? 5 : s);
}

void ui_rain_shades(uint8_t red, uint8_t green, uint8_t blue, color_t out[UI_RAIN_SHADES])
{
	// The head is the color pulled toward white, the trail the color dimmed in even steps
	unsigned c[3] = { red, green, blue };
	unsigned w[3];

	for (int i = 0; i < 3; i++) {
		w[i] = (c[i] * 35 + 255 * 65) / 100;
		if (w[i] > 255)
			w[i] = 255;
	}
	out[0] = RGB565(w[0], w[1], w[2]);
	for (int k = 0; k < 6; k++)
		out[1 + k] = RGB565(c[0] * (25 - 4 * k) / 25, c[1] * (25 - 4 * k) / 25, c[2] * (25 - 4 * k) / 25);
}

#endif
