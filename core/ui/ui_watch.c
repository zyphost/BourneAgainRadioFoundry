// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bourne Again RadioFoundry Authors
// The list Home of three to five watch slots (ui_watch.h). One form at every count, so the rows stay put as slots come
// and go: two lines a slot where five of them fit (the name, then the talk target, the bars and the state), else one
// line in the medium font, else one in the small font
#include "ui_watch.h"

#if CONFIG_WATCH_SLOTS
#include <string.h>
#include "gfx.h"
#include "font.h"
#include "fmt.h"
#include "i18n.h"
#include "ui_svc.h"

#define BARS	6	// a slot's signal bars

uint8_t ui_watch_bars(int16_t lvl_dbm, int16_t floor_dbm)
{
	int over = lvl_dbm - floor_dbm;
	if (lvl_dbm == 0 || floor_dbm == 0 || over < 6)
		return 0;
	over = 1 + (over - 6) / 6;
	return (uint8_t)(over > BARS ? BARS : over);
}

bool ui_watch_stale(uint32_t age_ms, uint8_t n, uint16_t delay_ms)
{
	return age_ms > (uint32_t)n * 1500u + delay_ms;
}

// The text a row or a line is built in (a line with its shorter alternate, a translation longer than the English),
// and what of it fits the display: static, Home is drawn on one of the UI task's deepest paths
static char wb[96], wf[48];

#ifdef GFX_FIT_TRACE
uint8_t ui_watch_drawn[RADIO_DUAL_SLOTS];
char ui_watch_state[RADIO_DUAL_SLOTS];
#define STATE_DRAWN(i, c)	(ui_watch_state[i] = (c))
#else
#define STATE_DRAWN(i, c)	((void)0)
#endif

// Where a form puts things: the row font, a row's height, the name's left edge, the bars (left edge, a bar's width,
// pitch and height) and where the state may start
typedef struct {
	const font_t *rf;
	int rh, nx, bx, seg, pitch, bh, sx;
} watch_form_t;

// The six bars: lit ones in the RX color, the others dim. Where a dim bar would look lit (one bit a pixel, a theme
// whose line color is its RX color), an unlit bar is the empty box a lit one fills, as the RX meter's segments, or
// its base line where it is too narrow to show a box empty (under 3 px)
void ui_watch_draw_bars(int x, int y, int seg, int pitch, int h, uint8_t lit)
{
	bool flat = gfx_bpp() == 1 || ui_col.line == ui_col.rx;
	for (int k = 0; k < BARS; k++, x += pitch) {
		if (k < lit)
			gfx_fill(x, y, seg, h, ui_col.rx);
		else if (flat && seg >= 3)
			gfx_rect(x, y, seg, h, ui_col.line);
		else if (flat)
			gfx_hline(x, y + h - 1, seg, ui_col.dim);
		else
			gfx_fill(x, y, seg, h, ui_col.line);
	}
}

// A pill right-aligned at x_end on a row of height rh at y, in the small font: returns its left edge
static int pill_right(int x_end, int y, int rh, const char *word, color_t fg, color_t bg)
{
	const font_t *sm = ui_layout.small;
	int pw = gfx_text_width(sm, word) + 2 * (sm->w >= 8 ? 4 : 3);
	gfx_pill(sm, x_end - pw, y + (rh - sm->h + 1) / 2, sm->h, word, fg, bg);
	return x_end - pw;
}

// "TG 3100 USA" with "TG 3100" as the shorter alternate (font.h): the talk group's number stays when its name doesn't
// fit. ui_sb_target writes a talk group as "TG <number> <name>"
static void sb_target(sbuf_t *b, const char *t)
{
	const char *sp = strncmp(t, "TG ", 3) == 0 ? strchr(t + 3, ' ') : NULL;
	if (sp == NULL) {
		sb_str(b, t);
		return;
	}
	sb_str(b, TEXT_ALT_OPEN);
	sb_str(b, t);
	sb_str(b, TEXT_ALT_NEXT);
	while (t < sp)
		sb_chr(b, *t++);
	sb_str(b, TEXT_ALT_CLOSE);
}

// "146.520 MHz", with the number alone as the shorter alternate
static void sb_mhz(sbuf_t *b, uint32_t hz)
{
	sb_str(b, TEXT_ALT_OPEN);
	sb_freq(b, hz);
	sb_str(b, " MHz");
	sb_str(b, TEXT_ALT_NEXT);
	sb_freq(b, hz);
	sb_str(b, TEXT_ALT_CLOSE);
}

// How long until talk back goes back, in whole seconds rounded up: "8s"
static void sb_back_in(sbuf_t *b, const ui_state_t *s)
{
	int32_t left = (int32_t)(s->dual.back_ms - s->now_ms);
	sb_u32(b, left > 0 ? ((uint32_t)left + 999u) / 1000u : 0u, 1);
	sb_chr(b, 's');
}

// The row's name into wb: the channel's, or for a VFO "VFO" (its frequency is on the line under it), its digits while
// they are typed. Returns its color
static color_t row_name(const ui_state_t *s, int i, bool tx, bool rx)
{
	const ui_dual_t *d = &s->dual;
	const ui_dual_pane_t *p = &d->pane[i];
	if (p->vfo && s->entry && d->sel == i) {
		ui_dual_name(s, i, wb, sizeof wb);
		return ui_col.warn;
	}
	str_copy(wb, sizeof wb, p->vfo ? "VFO" : p->name);
	if (tx)
		return ui_col.name;
	if (rx)
		return ui_col.rx;
	// Another slot has a call: this one steps back (not in a theme that keeps every pane in color)
	return d->rx != UI_DUAL_NONE && d->rx != i && d->pane[d->rx].rx && !ui_dual_full ? ui_col.dim : ui_col.name;
}

// The slot's tag: its number in a box. Filled for the selected slot (red while it transmits), green while a call
// comes in on it, an outline otherwise (green while Busy). Returns the number's color
static color_t row_tag(const ui_dual_t *d, int i, bool tx, int x, int y, int w, int h)
{
	const ui_dual_pane_t *p = &d->pane[i];
	color_t bg = ui_col.bg, fg = ui_col.dim;
	if (tx) {
		bg = ui_col.tx;
		fg = ui_col.pill_fg;
	} else if (p->rx) {
		bg = ui_col.rx;
		fg = ui_col.pill_dark_fg;
	} else if (d->sel == i) {
		bg = ui_col.fg;
		fg = ui_col.bg;
	}
	if (bg != ui_col.bg)
		gfx_round_fill(x, y, w, h, bg);
	else
		gfx_rect(x, y, w, h, p->busy ? ui_col.rx : ui_col.line);
	return fg;
}

// The state at the right of a row, right-aligned from sx on: RX, Busy, on two-line rows the slot talk back returns
// to, then how long ago this slot's last call ended (every slot heard: where the activity was, at a glance)
static void row_state(const ui_state_t *s, int i, bool rx, int y, int rh, int sx, bool back)
{
	const ui_dual_t *d = &s->dual;
	sbuf_t b;
	int w = gfx_width();
	if (rx) {
		pill_right(w, y, rh, "RX", ui_col.pill_dark_fg, ui_col.rx);
		STATE_DRAWN(i, 'R');
		return;
	}
	sb_init(&b, wb, sizeof wb);
	color_t c = ui_col.warn;
	if (d->pane[i].busy) {
		sb_str(&b, TR(DUAL_STATE_BUSY, "Busy"));
		c = ui_col.rx;
		STATE_DRAWN(i, 'B');
	} else if (back && d->back_to == i) {
		sb_str(&b, TEXT_ALT_OPEN);
		sb_str(&b, TR(WATCH_STATE_BACK, "back "));
		sb_back_in(&b, s);
		sb_str(&b, TEXT_ALT_NEXT);
		sb_back_in(&b, s);
		sb_str(&b, TEXT_ALT_CLOSE);
		STATE_DRAWN(i, 'b');
	} else if (d->ended[i]) {
		sb_age(&b, s->now_ms - d->ended_ms[i]);
		STATE_DRAWN(i, 'a');
	} else {
		return;
	}
	ui_dual_right(ui_layout.small, w, y, rh, sx, wb, c);
}

// Two lines a slot, ph high: the tag with the number (and the arrow on the selected slot: where PTT goes), the name
// and TX while transmitting, then the talk target or the frequency (the caller while a call comes in), the bars and
// the state
static void row_two(const radio_view_t *v, const ui_state_t *s, int i, int y, int ph, const watch_form_t *fm,
		    uint8_t lit)
{
	const ui_dual_t *d = &s->dual;
	const ui_dual_pane_t *p = &d->pane[i];
	const font_t *md = fm->rf, *sm = ui_layout.small;
	int w = gfx_width();
	bool sel = d->sel == i, tx = sel && v->state == RS_TX, rx = !tx && p->rx;
	sbuf_t b;

	int tw = md->w + 10, ty = y + 2, th = ph - 4;
	color_t tfg = row_tag(d, i, tx, 0, ty, tw, th);
	int ah = md->h / 3 < 5 ? 5 : md->h / 3 | 1, aw = (ah + 1) / 2;	// the arrow, odd high
	int ly = ty + (th - md->h - (sel ? ah + 2 : 0) + 1) / 2;
	const char *num = ui_dual_tag(d, i);
	gfx_text(md, (tw - gfx_text_width(md, num) + 1) / 2, ly, num, tfg);
	if (sel)
		ui_dual_arrow((tw - aw) / 2, ly + md->h + 2, ah, aw, tfg);

	// Line 1: the name, TX at the right while the selected slot transmits (the filled tag and its arrow mark the slot
	// PTT talks on; a PTT pill too only took the name's room, owner 2026-12-08)
	int x0 = fm->nx, r1 = w;
	if (tx) {
		r1 = pill_right(w, ty, md->h, "TX", ui_col.pill_fg, ui_col.tx) - sm->w / 2 - 1;
		STATE_DRAWN(i, 'T');
	}
	color_t nc = row_name(s, i, tx, rx);
	gfx_text_fit(md, wb, r1 - x0, wf, sizeof wf);
	gfx_text(md, x0, ty, wf, nc);

	// Line 2
	int y2 = ty + md->h;
	ui_watch_draw_bars(fm->bx, y2 + sm->h / 4, fm->seg, fm->pitch, fm->bh, lit);
	row_state(s, i, rx, y2, sm->h, fm->sx, true);
	sb_init(&b, wb, sizeof wb);
	if (rx)
		sb_str(&b, p->caller[0] ? p->caller : TR(STATE_RECEIVING, "Receiving"));
	else if (p->mode == RADIO_MODE_DMR && !p->vfo)
		sb_target(&b, p->target[0] ? p->target : "DMR");
	else
		sb_mhz(&b, tx && p->vfo ? v->ch.tx_hz : p->rx_hz);
	gfx_text_fit(sm, wb, fm->bx - sm->w / 2 - 1 - x0, wf, sizeof wf);
	// What PTT talks to in a code theme's talk color, as a pane's second row
	gfx_text(sm, x0, y2, wf, rx ? ui_col.caller_live : ui_dual_full ? ui_col.talk : ui_col.dim);
}

// One line a slot: the arrow on the selected slot, the tag, the name, the bars and the state
static void row_one(const radio_view_t *v, const ui_state_t *s, int i, int y, const watch_form_t *fm, uint8_t lit)
{
	const ui_dual_t *d = &s->dual;
	const font_t *rf = fm->rf, *sm = ui_layout.small;
	int rh = fm->rh, w = gfx_width();
	bool sel = d->sel == i, tx = sel && v->state == RS_TX, rx = !tx && d->pane[i].rx;

	int ah = (rf->h / 2 - 1) | 1, aw = (ah + 1) / 2, tw = rf->w + 4;
	color_t tfg = row_tag(d, i, tx, aw + 1, y + 1, tw, rh - 2);
	if (sel)
		ui_dual_arrow(0, y + (rh - ah) / 2, ah, aw, tx ? ui_col.tx : rx ? ui_col.rx : ui_col.fg);
	const char *num = ui_dual_tag(d, i);
	gfx_text(rf, aw + 1 + (tw - gfx_text_width(rf, num) + 1) / 2, y + (rh - rf->h) / 2, num, tfg);

	// The state: TX while the selected slot transmits, else RX, Busy or how long ago (the filled tag and the arrow mark
	// the slot PTT talks on: a PTT pill too took the name's room, owner 2026-12-08)
	int barsw = BARS * fm->pitch - 1, gap = fm->sx - fm->bx - barsw, bx = fm->bx;
	if (tx || rx) {
		int px = tx ? pill_right(w, y, rh, "TX", ui_col.pill_fg, ui_col.tx) :
			      pill_right(w, y, rh, "RX", ui_col.pill_dark_fg, ui_col.rx);
		STATE_DRAWN(i, tx ? 'T' : 'R');
		if (px - gap - barsw < bx)	// a narrow display: the bars give way to the pill
			bx = px - gap - barsw;
	} else {
		row_state(s, i, false, y, rh, fm->sx, false);
	}

	// The name: in the row's font, the small one where only that fits it whole
	color_t nc = row_name(s, i, tx, rx);
	int room = bx - sm->w / 2 - fm->nx;
	const font_t *nf = gfx_text_width(rf, wb) > room && gfx_text_width(sm, wb) <= room ? sm : rf;
	gfx_text_fit(nf, wb, room, wf, sizeof wf);
	gfx_text(nf, fm->nx, y + (rh - rf->h) / 2 + rf->ascent - nf->ascent, wf, nc);

	ui_watch_draw_bars(bx, y + (rh - fm->bh) / 2, fm->seg, fm->pitch, fm->bh, lit);
}

// Under the rows: what is going on (a transmission, talk back, a call coming in; under one-line rows while idle, the
// selected slot's talk target and frequency), then the last calls, in lines of the small font. Where only one line
// fits under one-line rows (five slots on 160x128), the last call takes it once there is one: the selected slot's name
// is on its row, and what was heard is what the line is for (owner 2026-12-08)
static void under(const radio_view_t *v, const ui_state_t *s, int y, int lines, bool two)
{
	const ui_dual_t *d = &s->dual;
	const font_t *sm = ui_layout.small;
	int w = gfx_width();
	sbuf_t b;
	color_t c = ui_col.dim;
	char more[sizeof d->pane[0].detail];	// a code theme's second color: the frequency or the chips
	more[0] = '\0';
	if (lines <= 0)
		return;
	sb_init(&b, wb, sizeof wb);
	if (v->state == RS_TX) {
		if (v->aprs_tx) {
			sb_str(&b, TR(STATE_SENDING, "SENDING"));
		} else {
			sb_str(&b, ui_sending_data(v) ? TR(DUAL_STATE_SENDING_ON, "SENDING on ") :
				TR(DUAL_STATE_TALKING_ON, "TALKING on "));
			sb_str(&b, ui_dual_tag(d, d->sel));
		}
		int x = gfx_text(sm, 0, y, wb, ui_col.tx);
		if (!v->aprs_tx) {	// the time on the air: at the right of a two-line form's line, else after the words
			sb_init(&b, wb, sizeof wb);
			sb_mmss(&b, v->tx_elapsed_ms / 1000u);
			gfx_text(sm, two ? w - gfx_text_width(sm, wb) : x + 2 * sm->w, y, wb, ui_col.tx);
		}
		y += sm->h;
		lines--;
		wb[0] = 0;
	} else if (d->back_to != UI_DUAL_NONE) {
		// "Talk back on 3" then "back to 1 in 8s"; on one line "Talk back on 3, back to 1 in 8s" or ", 1 in 8s"
		c = ui_col.warn;
		sb_str(&b, TR(WATCH_STATE_TALK_BACK_ON, "Talk back on "));
		sb_str(&b, ui_dual_tag(d, d->sel));
		if (two && lines > 1) {
			gfx_text(sm, 0, y, wb, c);
			y += sm->h;
			lines--;
			sb_init(&b, wb, sizeof wb);
			sb_str(&b, TR(WATCH_STATE_BACK_TO, "back to "));
			sb_str(&b, ui_dual_tag(d, d->back_to));
			sb_str(&b, TR(WATCH_PART_IN, " in "));
			sb_back_in(&b, s);
		} else {
			// Built twice: an alternate takes the words before it along (font.h)
			sb_init(&b, wb, sizeof wb);
			for (int k = 0; k < 2; k++) {
				sb_str(&b, k ? TEXT_ALT_NEXT : TEXT_ALT_OPEN);
				sb_str(&b, TR(WATCH_STATE_TALK_BACK_ON, "Talk back on "));
				sb_str(&b, ui_dual_tag(d, d->sel));
				sb_str(&b, TR(WATCH_PART_COMMA, ", "));
				if (!k)
					sb_str(&b, TR(WATCH_STATE_BACK_TO, "back to "));
				sb_str(&b, ui_dual_tag(d, d->back_to));
				sb_str(&b, TR(WATCH_PART_IN, " in "));
				sb_back_in(&b, s);
			}
			sb_str(&b, TEXT_ALT_CLOSE);
		}
	} else if (d->rx != UI_DUAL_NONE && d->pane[d->rx].rx) {
		// "Receiving on 1"; on one line with the caller, in the live caller's color: "RX 1: Joe Smith TG 91"
		c = two ? ui_col.rx : ui_col.caller_live;
		sb_str(&b, two ? TR(DUAL_STATE_RECEIVING_ON, "Receiving on ") : "RX ");
		sb_str(&b, ui_dual_tag(d, d->rx));
		if (!two) {
			sb_str(&b, ": ");
			sb_str(&b, d->pane[d->rx].caller);
		}
	} else if (!two && (lines > 1 || d->calls == 0)) {
		// The selected slot. In a code theme what PTT talks to takes the talk color and the rest the chip color, as a
		// pane's second and third rows
		const ui_dual_pane_t *p = &d->pane[d->sel];
		sbuf_t mb;
		sb_init(&mb, more, sizeof more);
		sbuf_t *rest = ui_dual_full ? &mb : &b;
		if (p->mode == RADIO_MODE_DMR && !p->vfo) {
			sb_str(&b, p->target[0] ? p->target : "DMR");
			sb_str(&b, "  ");
			sb_mhz(rest, p->rx_hz);
		} else {
			sb_mhz(&b, p->rx_hz);
			sb_str(&b, "  ");
			sb_str(rest, p->detail);
		}
		if (ui_dual_full)
			c = ui_col.talk;
	}
	if (wb[0]) {
		gfx_text_fit(sm, wb, w, wf, sizeof wf);
		int x = gfx_text(sm, 0, y, wf, c);
		if (more[0] && x < w) {
			gfx_text_fit(sm, more, w - x, wf, sizeof wf);
			gfx_text(sm, x, y, wf, ui_dual_full ? ui_col.chip : ui_col.fg);
		}
		y += sm->h;
		lines--;
	}
	// Then the calls heard, newest first, as many as fit
	if (lines > 0 && d->calls == 0)
		gfx_text(sm, 0, y, TR(EMPTY_NO_CALLS_HEARD, "No calls heard yet"), ui_col.dim);
	for (int k = 0; k < d->calls && k < lines; k++, y += sm->h)
		ui_dual_call(y, ui_dual_tag(d, d->hist[k].pane), d->hist[k].caller, s->now_ms - d->hist[k].ms,
			     k ? ui_col.dim : ui_col.caller);
}

// noinline: its frame stays off the single-channel Home's drawing path (ui_home_draw), one of the UI task's deepest
__attribute__((noinline)) void ui_draw_home_watch(const radio_view_t *v, const ui_state_t *s)
{
	const ui_layout_t *L = &ui_layout;
	const ui_dual_t *d = &s->dual;
	const font_t *md = L->medium, *sm = L->small;
	int w = gfx_width(), top = L->strip_h, avail = L->hint_y - top;
	watch_form_t fm;
	// The richest form five slots fit in with a line of the small font under them
	bool two = 5 * (md->h + sm->h + 4) + 3 + sm->h <= avail;
	fm.rf = two || 5 * md->h + 1 + sm->h <= avail ? md : sm;
	fm.rh = two ? md->h + sm->h + 4 : fm.rf == sm ? sm->h + 1 : md->h;
	int gap, barsw;
	if (two) {
		// Bars as wide as the small font's letters; the state column seven letters wide ("back 8s"), six where the
		// talk target would keep fewer than ten
		fm.seg = sm->w - 2;
		fm.pitch = sm->w - 1;
		fm.bh = sm->h / 2;
		fm.nx = md->w + 10 + (sm->w + 1) / 2;
		gap = sm->w / 2 + 1;
		barsw = BARS * fm.pitch - 1;
		int sw = 7 * sm->w;
		if (w - sw - 2 * gap - barsw - fm.nx < 10 * sm->w)
			sw = 6 * sm->w;
		fm.bx = w - sw - gap - barsw;
	} else {
		// Bars two pixels wide (one beside the small font); the name gets ten letters, the state what is left
		const font_t *rf = fm.rf;
		int aw = (((rf->h / 2 - 1) | 1) + 1) / 2;
		fm.seg = rf->w >= 8 ? 2 : 1;
		fm.pitch = fm.seg + 1;
		fm.bh = rf->h * 3 / 8;
		fm.nx = aw + 1 + rf->w + 4 + rf->w / 2;
		gap = sm->w / 2;
		barsw = BARS * fm.pitch - 1;
		fm.bx = w - 6 * sm->w - gap - barsw;
		if (fm.bx - gap - fm.nx < 10 * rf->w)
			fm.bx = fm.nx + 10 * rf->w + gap;
	}
	fm.sx = fm.bx + barsw + gap;

	uint16_t delay = (uint16_t)ui_svc_setting_get(UI_SET_DUAL_DELAY_MS);
	int y = top;
	for (int i = 0; i < d->n; i++, y += fm.rh) {
		const ui_dual_pane_t *p = &d->pane[i];
		uint8_t lit = ui_watch_stale(p->age_ms, d->n, delay) ? 0 : ui_watch_bars(p->lvl_dbm, p->floor_dbm);
#ifdef GFX_FIT_TRACE
		ui_watch_drawn[i] = lit;
		ui_watch_state[i] = '-';
#endif
		if (two) {
			row_two(v, s, i, y, fm.rh, &fm, lit);
			if (i + 1 < d->n)
				gfx_hline(0, y + fm.rh - 1, w, ui_col.line);
		} else {
			row_one(v, s, i, y, &fm, lit);
		}
	}
	// Nothing under rows of the small font (the smallest displays)
	if (fm.rf == sm)
		return;
	y += two ? 2 : 1;
#if CONFIG_BIG_CALLER
	if (ui_dual_big_caller(v, s, y, L->hint_y - y))
		return;		// the caller at Caller ID size Large in the room of the lines under the rows
#endif
	int lines = (L->hint_y - y) / sm->h;
	under(v, s, y, two && lines > 4 ? 4 : lines, two);
}

const char *ui_watch_hint(const ui_state_t *s)
{
	static char hint[64];
	const ui_dual_t *d = &s->dual;
	if (d->back_to == UI_DUAL_NONE)
		return TR(DUAL_HINT_OPTIONS, "# options  Back stop");
	// Talk back: # 1 goes back now
	sbuf_t b;
	sb_init(&b, hint, sizeof hint);
	for (int k = 0; k < 2; k++) {
		sb_str(&b, k ? TEXT_ALT_NEXT : TEXT_ALT_OPEN);
		sb_str(&b, TR(WATCH_HINT_BACK_TO, "# 1 back to "));
		sb_str(&b, ui_dual_tag(d, d->back_to));
		if (!k)
			sb_str(&b, TR(WATCH_HINT_BACK_STOP, "  Back stop"));
	}
	sb_str(&b, TEXT_ALT_CLOSE);
	return hint;
}
#endif
