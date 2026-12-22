// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Copyright (c) 2026 The Bourne Again RadioFoundry Authors
// Text scaled to any cell height (gfx.h, gfx_text_scaled): the fork's boot splash and its large caller ID. Shared so
// neither switch pays for it twice
#include "gfx.h"

#include <string.h>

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

#if CONFIG_BIG_CALLER
// The ink of coverage c: 0..3, thirds of it when smoothed (gfx_pixel_edge's levels), else 3 from half coverage
static unsigned ink_level(int c, bool smooth)
{
	if (smooth)
		return (unsigned)(c * 3 + 128) / 256;
	return c >= 128 ? 3u : 0u;
}

static void ink_pixel(int x, int y, unsigned a, color_t c)
{
#if CONFIG_FONT_AA
	if (a < 3) {
		gfx_pixel_edge(x, y, c, a);
		return;
	}
#endif
	gfx_pixel(x, y, c);
}

struct ink_ctx { gfx_scaled_t *k; int stride; bool smooth; color_t c; };

static void plot_direct(int x, int y, int c, void *ctx)
{
	const struct ink_ctx *p = ctx;
	unsigned a = ink_level(c, p->smooth);
	if (a > 0)
		ink_pixel(x, y, a, p->c);
}

// Into the copy, the text at 0, 0: 2 bits a pixel when smoothed, high bits first, else 1
static void plot_store(int x, int y, int c, void *ctx)
{
	const struct ink_ctx *p = ctx;
	unsigned a = ink_level(c, p->smooth);
	if (a == 0)
		return;
	uint8_t *row = p->k->buf + y * p->stride;
	if (p->smooth)
		row[x >> 2] |= (uint8_t)(a << (6 - 2 * (x & 3)));
	else
		row[x >> 3] |= (uint8_t)(0x80u >> (x & 7));
}

// A pixel of the copy: its level 0..3, or 0 / 3 at 1 bit
static unsigned stored_level(const uint8_t *row, int px, bool smooth)
{
	return smooth ? (row[px >> 2] >> (6 - 2 * (px & 3))) & 3u : ((row[px >> 3] >> (7 - (px & 7))) & 1u) * 3u;
}

int gfx_text_scaled_draw(gfx_scaled_t *k, const font_t *f, int x, int y, const char *t, int ch, bool smooth, color_t c)
{
#if !CONFIG_FONT_AA
	smooth = false;	// no edge shades to draw them with
#endif
	struct ink_ctx p = { k, 0, smooth, c };
	size_t n = strlen(t);
	int cw = ch > 0 ? f->w * ch / f->h : 0, w = cw * (int)n;
	int bits = smooth ? 2 : 1, stride = (w * bits + 7) / 8;
	bool same = k->valid && k->f == f && k->ch == ch && k->smooth == smooth && strcmp(k->t, t) == 0;
	if (!same) {
		k->valid = 0;
		k->scaled++;
		if (k->buf == NULL || ch <= 0 || cw <= 0 || n >= sizeof k->t || w > INT16_MAX || ch > INT16_MAX ||
		    (uint32_t)stride * (uint32_t)ch > k->cap)
			return gfx_text_scaled(f, x, y, t, ch, plot_direct, &p);
		memset(k->buf, 0, (size_t)stride * (size_t)ch);
		p.stride = stride;
		gfx_text_scaled(f, 0, 0, t, ch, plot_store, &p);
		k->f = f;
		memcpy(k->t, t, n + 1);
		k->ch = (int16_t)ch;
		k->w = (int16_t)w;
		k->smooth = smooth;
		k->valid = 1;
	}
	// Cell by cell, row by row, as the scaler plots: a 16-color panel then takes its edge shades in the same order. A
	// run of full ink is one gfx_pixels, a byte of none or of all is passed whole: this is a call's every frame
	int per = smooth ? 4 : 8;	// pixels a byte
	for (int cx = 0; cx < w; cx += cw)
		for (int py = 0; py < ch; py++) {
			const uint8_t *row = k->buf + py * stride;
			int px = cx, end = cx + cw;
			while (px < end) {
				bool whole = (px & (per - 1)) == 0 && px + per <= end;
				if (whole && row[px / per] == 0) {
					px += per;
					continue;
				}
				unsigned a = stored_level(row, px, smooth);
				if (a < 3) {
					if (a > 0)
						ink_pixel(x + px, y + py, a, c);
					px++;
					continue;
				}
				int x0 = px++;
				while (px < end) {
					if ((px & (per - 1)) == 0 && px + per <= end && row[px / per] == 0xFFu)
						px += per;
					else if (stored_level(row, px, smooth) == 3u)
						px++;
					else
						break;
				}
				gfx_pixels(x + x0, y + py, px - x0, c);
			}
		}
	return x + w;
}
#endif

#endif
