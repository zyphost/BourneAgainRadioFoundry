// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Copyright (c) 2026 The Bourne Again RadioFoundry Authors
// Text scaled to any cell height (gfx.h, gfx_text_scaled): the fork's boot splash and its large caller ID. Shared so
// neither switch pays for it twice
#include "gfx.h"

#if CONFIG_BARF_SPLASH || CONFIG_BIG_CALLER

// A glyph's coverage 0..255 at its pixel (cx, cy), 0 outside it
static int coverage(const font_t *f, const uint8_t *g, int top, int rows, int cx, int cy)
{
	if (g == NULL || cx < 0 || cx >= f->w || cy < top || cy >= top + rows)
		return 0;
	const uint8_t *row = g + (cy - top) * ((f->w * f->bpp + 7) / 8);
	if (f->bpp == 1)
		return ((row[cx / 8] >> (7 - cx % 8)) & 1) * 255;
	return ((row[cx / 4] >> (6 - 2 * (cx % 4))) & 3) * 85;
}

// Each pixel samples the glyph's coverage bilinearly (in 1/256 pixels) and steepens it around the middle, so a large
// size keeps crisp, smooth edges instead of blocks
int gfx_text_scaled(const font_t *f, int x, int y, const char *t, int ch, gfx_cover_fn *plot, void *ctx)
{
	int cw = f->w * ch / f->h;
	for (; *t != '\0'; t++, x += cw) {
		int top, rows;
		const uint8_t *g = font_glyph(f, (uint8_t)*t, &top, &rows);
		for (int py = 0; py < ch; py++)
			for (int px = 0; px < cw; px++) {
				int u = (2 * px + 1) * f->h * 128 / ch - 128, v = (2 * py + 1) * f->h * 128 / ch - 128;
				int x0 = u >> 8, y0 = v >> 8, fx = u & 255, fy = v & 255;
				int top_row = coverage(f, g, top, rows, x0, y0) * (256 - fx) + coverage(f, g, top, rows, x0 + 1, y0) * fx;
				int low_row = coverage(f, g, top, rows, x0, y0 + 1) * (256 - fx) +
					      coverage(f, g, top, rows, x0 + 1, y0 + 1) * fx;
				int c = (int)(((int64_t)top_row * (256 - fy) + (int64_t)low_row * fy) >> 16);	// 0..255
				c = (c - 128) * 2 + 128;	// steeper: about a pixel of edge at any size
				if (c > 0)
					plot(x + px, y + py, c > 255 ? 256 : c, ctx);
			}
	}
	return x;
}

#endif
