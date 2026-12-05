// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bourne Again RadioFoundry Authors
// The screensaver's digital rain as a pure, seeded state machine: no drawing and no RTOS, so a host test can run it
// (CONFIG_SCREENSAVER, docs/superpowers/specs/2026-12-04-screensaver-design.md). The caller steps it by elapsed time and
// reads each cell's shade and character
#ifndef UI_RAIN_H
#define UI_RAIN_H

#include <stdbool.h>
#include <stdint.h>
#include "config.h"
#include "gfx.h"

#if CONFIG_SCREENSAVER

#define UI_RAIN_COLS_MAX	40	// 240 px of 6x12, 320 px of 8x16
#define UI_RAIN_ROWS_MAX	26	// 320 px of 6x12; a column has rows + 1 cells, the last cut by the panel's bottom
#define UI_RAIN_SHADES		7	// 0 the head, 1..6 the trail, brightest first
#define UI_RAIN_STEP_MS		50

enum { UI_RAIN_MEDIUM, UI_RAIN_LOW, UI_RAIN_HIGH };	// the stored codes: LOW Slow / Sparse, HIGH Fast / Dense

typedef struct {
	uint16_t head, speed;	// Q8 rows, Q8 rows a step
	uint8_t trail;		// 0: no drop in the column
} ui_rain_drop_t;

typedef struct {
	uint32_t rng;		// xorshift32, never 0
	uint16_t rest_ms;	// time not yet stepped
	uint8_t cols, rows, speed, density;
	ui_rain_drop_t drop[UI_RAIN_COLS_MAX];
	uint8_t cell[UI_RAIN_COLS_MAX][UI_RAIN_ROWS_MAX + 1];	// bits 0-5 index into ui_rain_chars, bit 7 mirrored
} ui_rain_t;

extern const char ui_rain_chars[];	// "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ$+-*/=<>:."

void ui_rain_init(ui_rain_t *r, uint8_t cols, uint8_t rows, uint8_t speed, uint8_t density, uint32_t seed);
void ui_rain_step(ui_rain_t *r, uint32_t ms);
int ui_rain_cell(const ui_rain_t *r, uint8_t col, uint8_t row, char *ch, bool *mirror);	// shade 0..6, -1 dark
void ui_rain_shades(uint8_t red, uint8_t green, uint8_t blue, color_t out[UI_RAIN_SHADES]);

#endif
#endif
