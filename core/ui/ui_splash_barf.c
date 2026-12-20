// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Copyright (c) 2026 The Bourne Again RadioFoundry Authors
// The fork's boot splash (ui_splash_barf.h). A play on a shell's prompt: a box holding a radio where the "$" would be,
// "BARF" and a cursor, in the theme's two colors (splash_colors). Everything is drawn from shapes and scaled font
// glyphs, so it fits every display class with no bitmap. The layout takes the largest font and scale whose whole
// stack fits above the footer; on a short display the name line, then the rule, go first, and the boot text is never
// dropped
#include "ui_splash_barf.h"

#if CONFIG_BARF_SPLASH
#include "ui_screens.h"
#include "gfx.h"
#include "font.h"
#include "fmt.h"
#include "ui_svc.h"

// Night (green)'s black and green: the splash's colors under a theme with more than two (Dark, Light, High contrast)
#define BARF_BLACK	RGB565(0, 0, 0)
#define BARF_GREEN	RGB565(0, 255, 0)

static int barf_bottom;

static bool in_rrect(int px, int py, int x, int y, int w, int h, int r)
{
	if (px < x || px >= x + w || py < y || py >= y + h)
		return false;
	int cx = px < x + r ? x + r : px >= x + w - r ? x + w - r - 1 : px;
	int cy = py < y + r ? y + r : py >= y + h - r ? y + h - r - 1 : py;
	return (px - cx) * (px - cx) + (py - cy) * (py - cy) <= r * r;
}

// The handheld of upstream's mark on its 1024 grid (antenna, side knob, body; the display, speaker slits and key cut
// out) and two signal arcs beside the antenna, within 42 degrees of horizontal. True where it is ink
static bool radio_ink(int X, int Y)
{
	if (in_rrect(X, Y, 434, 193, 37, 311, 18) || in_rrect(X, Y, 553, 441, 46, 74, 14) ||
	    in_rrect(X, Y, 397, 482, 230, 370, 46)) {
		if (in_rrect(X, Y, 448, 532, 129, 63, 7))
			return false;
		for (int i = 0; i < 3; i++)
			if (in_rrect(X, Y, 436, 652 + 37 * i, 152, 15, 7))
				return false;
		return (X - 512) * (X - 512) + (Y - 800) * (Y - 800) > 23 * 23;
	}
	int dx = X - 452, dy = Y - 286, d2 = dx * dx + dy * dy, ady = dy < 0 ? -dy : dy, adx = dx < 0 ? -dx : dx;
	if (ady * 100 > adx * 90)
		return false;
	static const short ring[2] = { 90, 160 };	// radii; each arc 30 wide
	for (int i = 0; i < 2; i++)
		if (d2 >= (ring[i] - 15) * (ring[i] - 15) && d2 <= (ring[i] + 15) * (ring[i] + 15))
			return true;
	return false;
}

// A color between paper (t 0) and ink (t 256), per RGB565 channel
static color_t blend(color_t paper, color_t ink, int t)
{
	int pr = paper >> 11, pg = (paper >> 5) & 63, pb = paper & 31;
	int ir = ink >> 11, ig = (ink >> 5) & 63, ib = ink & 31;
	return (color_t)(((pr + (ir - pr) * t / 256) << 11) | ((pg + (ig - pg) * t / 256) << 5) | (pb + (ib - pb) * t / 256));
}

// A pixel of ink at coverage c (0..256) over paper: blended on a color panel, ink from half coverage on a 1 bpp one
static void put(int x, int y, int c, color_t ink, color_t paper, bool mono)
{
	if (mono) {
		if (c >= 128)
			gfx_pixel(x, y, ink);
	} else if (c > 0) {
		gfx_pixel(x, y, c >= 256 ? ink : blend(paper, ink, c));
	}
}

// The radio in a w x h box (the grid's X 262..642 and Y 159..852, which hold the arcs and the body), each pixel
// sampled 4 x 4 times for smooth edges
static void draw_radio(int x, int y, int w, int h, color_t ink, color_t paper, bool mono)
{
	for (int py = 0; py < h; py++)
		for (int px = 0; px < w; px++) {
			int hit = 0;
			for (int sy = 0; sy < 4; sy++)
				for (int sx = 0; sx < 4; sx++)
					hit += radio_ink(262 + (8 * px + 2 * sx + 1) * 380 / (8 * w),
							 159 + (8 * py + 2 * sy + 1) * 693 / (8 * h));
			put(x + px, y + py, hit * 16, ink, paper, mono);
		}
}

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

// Text drawn at cell height ch, any size: each pixel samples the glyph's coverage bilinearly (in 1/256 pixels) and
// steepens it around the middle, so a large size keeps crisp, smooth edges instead of blocks. Returns the x after it
static int text_smooth(const font_t *f, int x, int y, const char *t, int ch, color_t ink, color_t paper, bool mono)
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
				put(x + px, y + py, c < 0 ? 0 : c > 255 ? 256 : c, ink, paper, mono);
			}
	}
	return x;
}

int ui_splash_barf_bottom(void)
{
	return barf_bottom;
}

static int barf_box[4];

void ui_splash_barf_box(int r[4])
{
	for (int i = 0; i < 4; i++)
		r[i] = barf_box[i];
}

// The only two colors, paper and ink (the box, the text and the rule in ink, the prompt in paper): a code theme's
// background and signature color, a one-color theme's own (Night in any color, the Mono themes; Mono Blue is the first
// splash's DOS blue and white), else Night (green)'s, the owner's choice. A 1 bpp panel draws ink on paper whatever
// the theme
static void splash_colors(bool mono, color_t *paper, color_t *ink)
{
	if (!mono && ui_theme_signature(ink)) {
		*paper = ui_col.bg;
	} else if (mono || ui_theme_one_color(ui_theme_get())) {
		*paper = ui_col.bg;
		*ink = ui_col.fg;
	} else {
		*paper = BARF_BLACK;
		*ink = BARF_GREEN;
	}
}

void ui_splash_barf_theme(void)
{
	ui_theme_set((uint8_t)ui_svc_setting_get(UI_SET_THEME));	// one it can't show gives Dark (ui_theme_set)
}

void ui_splash_barf(const char *board_name, const char *version, const char *line1, const char *line2)
{
	static const char name[] = "Bourne Again RadioFoundry";
	int w = gfx_width(), h = gfx_height();
	const ui_layout_t *L = &ui_layout;
	bool mono = gfx_bpp() == 1;
	color_t bg, fg;
	splash_colors(mono, &bg, &fg);
	gfx_clear(bg);

	// The owner's lines (the CPS boot text, or the stub entry's): as large as fits, never dropped
	const char *lines[2] = { line1 != NULL ? line1 : "", line2 != NULL ? line2 : "" };
	int n_lines = (lines[0][0] != '\0') + (lines[1][0] != '\0');
	const font_t *lf = L->medium;
	for (int i = 0; i < 2; i++)
		if (gfx_text_width(lf, lines[i]) > w - 2)
			lf = L->small;

	// Footer: board and version along the bottom; too wide, one space between them, then the version alone
	const font_t *ff = L->tiny;
	char foot[48];
	static const char *const seps[] = { "  ", " ", NULL };
	for (int i = 0; i < 3; i++) {
		sbuf_t b;
		sb_init(&b, foot, sizeof foot);
		if (seps[i] != NULL) {
			sb_str(&b, board_name);
			sb_str(&b, seps[i]);
		}
		sb_str(&b, version);
		if (gfx_text_width(ff, foot) <= w)
			break;
	}
	int foot_y = h - ff->h;
	int gap = h >= 200 ? 8 : h >= 100 ? 4 : 2;
	const font_t *nf = gfx_text_width(L->medium, name) <= w - 6 ? L->medium :
		gfx_text_width(L->small, name) <= w - 4 ? L->small : L->tiny;

	// The name needs a font that fits the width: a wide language's smallest (8x16) doesn't on a 160 px panel, and then
	// the name is left out rather than cut off at both edges
	bool name_fits = gfx_text_width(nf, name) <= w - 2;

	// The prompt: the radio (1.2 cells), a 0.3 cell gap, BARF, the cursor; 6.6 cells. The tallest cell, any height, whose
	// stack fits: at each height with the name and the rule, then without them (BARF's size first). The box keeps a
	// margin of a twelfth of the width. The letters come from the smallest layout font at least that tall (the largest
	// when none is), drawn smooth at the cell's size
	const font_t *const fonts[] = { L->small, L->medium, L->large };
	const font_t *pf = L->small;
	int cw = 0, ch = 0, pad = 2, box_w = 0, box_h = 0, total = 0;
	bool show_name = false, found = false;
	for (int cell = h * 45 / 100; cell >= 8 && !found; cell--) {
		const font_t *f = L->large;
		for (size_t i = 0; i < sizeof fonts / sizeof fonts[0]; i++)
			if (fonts[i]->h >= cell) {
				f = fonts[i];
				break;
			}
		int c_w = f->w * cell / f->h, c_pad = c_w / 3 > 2 ? c_w / 3 : 2;
		int b_w = c_w * 66 / 10 + 2 * c_pad, b_h = cell + 2 * c_pad;
		if (b_w > w - w / 12)
			continue;
		for (int pass = name_fits ? 0 : 1; pass < 2 && !found; pass++) {
			bool with_name = pass == 0;
			int t = b_h + (with_name ? gap + nf->h : 0) +
				(n_lines > 0 ? (with_name ? 2 * gap : gap) + n_lines * lf->h : 0);
			if (t <= foot_y - 2) {
				pf = f;
				cw = c_w;
				ch = cell;
				pad = c_pad;
				box_w = b_w;
				box_h = b_h;
				total = t;
				show_name = with_name;
				found = true;
			}
		}
	}
	if (!found) {		// nothing fits (no display class today): the smallest font, without the name
		cw = pf->w;
		ch = pf->h;
		pad = 2;
		box_w = cw * 66 / 10 + 2 * pad;
		box_h = ch + 2 * pad;
		total = box_h + (n_lines > 0 ? gap + n_lines * lf->h : 0);
	}

	int y = (foot_y - total) / 2;
	if (y < 0)
		y = 0;
	int bx = (w - box_w) / 2;
	gfx_round_fill(bx, y, box_w, box_h, fg);
	barf_box[0] = bx;
	barf_box[1] = y;
	barf_box[2] = box_w;
	barf_box[3] = box_h;
	int px = bx + pad, py = y + pad;
	int rw = cw * 12 / 10, rh = ch * 9 / 10;
	draw_radio(px, py + (ch - rh) / 2, rw, rh, bg, fg, mono);
	int tx = text_smooth(pf, px + rw + cw * 3 / 10, py, "BARF", ch, bg, fg, mono);
	int uh = ch / 12 > 2 ? ch / 12 : 2;	// the cursor: an underscore on the baseline
	gfx_fill(tx + cw / 8, py + pf->ascent * ch / pf->h - uh / 2 + 1, cw * 3 / 4, uh, bg);
	y += box_h;
	if (show_name) {
		y += gap;
		gfx_text(nf, (w - gfx_text_width(nf, name)) / 2, y, name, fg);
		y += nf->h;
	}
	if (n_lines > 0) {
		y += gap;
		if (show_name) {
			gfx_hline(w / 2 - w / 6, y, w / 3, fg);
			y += gap;
		}
		for (int i = 0; i < 2; i++) {
			if (lines[i][0] == '\0')
				continue;
			gfx_text(lf, (w - gfx_text_width(lf, lines[i])) / 2, y, lines[i], fg);
			y += lf->h;
		}
	}
	barf_bottom = y;
	gfx_text(ff, (w - gfx_text_width(ff, foot)) / 2, foot_y, foot, fg);
}
#endif
