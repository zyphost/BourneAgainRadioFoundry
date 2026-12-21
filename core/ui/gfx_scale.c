// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Copyright (c) 2026 The Bourne Again RadioFoundry Authors
// Text scaled to any cell height (gfx.h, gfx_text_scaled): the fork's boot splash and its large caller ID. Shared so
// neither switch pays for it twice
#include "gfx.h"

#if CONFIG_BARF_SPLASH || CONFIG_BIG_CALLER

// A glyph row's coverage 0..255 at pixel cx, 0 outside it (row NULL: a row outside the glyph)
static inline int coverage(const font_t *f, const uint8_t *row, int cx)
{
	if (row == NULL || cx < 0 || cx >= f->w)
		return 0;
	if (f->bpp == 1)
		return ((row[cx >> 3] >> (7 - (cx & 7))) & 1) * 255;
	return ((row[cx >> 2] >> (6 - 2 * (cx & 3))) & 3) * 85;
}

// Each pixel samples the glyph's coverage bilinearly (in 1/256 pixels) and steepens it around the middle, so a large
// size keeps crisp, smooth edges instead of blocks. The sample point of pixel p is (2p + 1) * h * 128 / ch - 128 on
// both axes: a division a row, and along a row stepped by quotient and remainder, the same values without dividing.
// It runs every frame while the large caller ID shows, so the glyph's two rows are found once a row and rows that
// miss the glyph are skipped
int gfx_text_scaled(const font_t *f, int x, int y, const char *t, int ch, gfx_cover_fn *plot, void *ctx)
{
	int cw = f->w * ch / f->h;
	int stride = (f->w * f->bpp + 7) / 8;
	int first = f->h * 128, step = 2 * f->h * 128;	// the sample point's numerator, pixel 0 and a pixel's step
	int step_q = step / ch, step_r = step % ch;
	for (; *t != '\0'; t++, x += cw) {
		int top, rows;
		const uint8_t *g = font_glyph(f, (uint8_t)*t, &top, &rows);
		if (g == NULL)
			continue;
		for (int py = 0, vn = first; py < ch; py++, vn += step) {
			int v = vn / ch - 128;
			int y0 = v >> 8, fy = v & 255;
			const uint8_t *r0 = y0 >= top && y0 < top + rows ? g + (y0 - top) * stride : NULL;
			const uint8_t *r1 = y0 + 1 >= top && y0 + 1 < top + rows ? g + (y0 + 1 - top) * stride : NULL;
			if (r0 == NULL && r1 == NULL)
				continue;	// the row misses the glyph: nothing to plot
			int uq = first / ch, ur = first % ch;
			for (int px = 0; px < cw; px++) {
				int u = uq - 128;
				int x0 = u >> 8, fx = u & 255;
				int top_row = coverage(f, r0, x0) * (256 - fx) + coverage(f, r0, x0 + 1) * fx;
				int low_row = coverage(f, r1, x0) * (256 - fx) + coverage(f, r1, x0 + 1) * fx;
				int c = (top_row * (256 - fy) + low_row * fy) >> 16;	// 0..255: at most 255 * 2^16, fits an int
				c = (c - 128) * 2 + 128;	// steeper: about a pixel of edge at any size
				if (c > 0)
					plot(x + px, y + py, c > 255 ? 256 : c, ctx);
				uq += step_q;
				ur += step_r;
				if (ur >= ch) {
					uq++;
					ur -= ch;
				}
			}
		}
	}
	return x;
}

#endif
