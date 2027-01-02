// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Dual watch (docs/ux/dual-watch.md): two channels on Home, A and B, each a channel of any zone or the VFO. One of
// them is selected: PTT transmits on it and the watch goes on after, and Home's keys (Up / Down, the knob, digits,
// quick settings) act on it as they act on the one channel of the single Home. The A/B key, Left / Right or # 1
// select the other. The panes come from the codeplug, not the radio view: the view follows the receiver, which
// alternates between the two on a radio with one.
// With CONFIG_WATCH_SLOTS, # Add slot makes three to RADIO_DUAL_SLOTS slots, in a fixed order and numbered on screen;
// the selection is an index. The A/B key, # 1 and Right select the next one, Left the one before. Two slots are A and
// B exactly as above; the radio gets a pair while there are two and the list while there are more
#include "config.h"
#if CONFIG_DUAL_WATCH
#include <string.h>
#include "ui_nav.h"
#include "ui_svc.h"
#include "fmt.h"
#include "font.h"
#include "gfx.h"
#include "i18n.h"
#include "codeplug/codeplug.h"
#include "codeplug/codeplug_modes.h"
#include "radio/radio_am.h"
#if CONFIG_P25
#include "p25/p25_codeplug.h"
#endif
#if CONFIG_NXDN
#include "nxdn/nxdn_codeplug.h"
#endif
#if CONFIG_YSF
#include "ysf/ysf_codeplug.h"
#endif
#include "radio/radio_bands.h"
#include "ui_watch.h"

// The modes with a squelch code of their own in a pane, where FM has the tone and DMR the slot
#define DUAL_CODE	(CONFIG_P25 || CONFIG_NXDN || CONFIG_YSF)
#define CODE_9600	0x100u	// an NXDN code: the RAN sent, and this at 9600 bit/s

#define START_GRACE_MS	500	// the radio view may still show no watch this soon after asking for one
#define BACK_AGAIN_MS	2000	// Back on Home, then Back again within this: the watch stops
#define TALK_BACK_MS	10000	// talk back: PTT stays on the other channel this long after its call or our reply
#define PICK_ZONES	0xFFFFu	// SCR_DUAL_ZONE's "zone" for its own list of zones

static ui_dual_ref_t ref[UI_DUAL_SLOTS];	// the slots: ref[0] A, ref[1] B, then the others
static bool b_known;		// ref[1] holds the last B (picked, or the saved one found: b_last)
static bool a_known;		// ref[0] holds the last A (a watch ran since power on)
static uint32_t started_ms;
static bool was_tx;		// the radio transmitted since the last tick (today's core ends the watch then)
static uint16_t pick_zone;	// the zone SCR_DUAL_PICK lists
static char caller_buf[48];
static uint32_t back_ms;	// Back pressed once on Home (0: not lately)
static uint32_t cp_serial;	// the codeplug the panes were found in
static bool resume;		// power on: the watch comes back if it ran at power off (UI_DUAL_ON)
// A pane's channel before it became the VFO: the VFO key goes back to it
static ui_dual_ref_t chan[UI_DUAL_SLOTS];
static bool chan_ok[UI_DUAL_SLOTS];
#if CONFIG_ZONE_WRITE
static uint16_t chan_num[UI_DUAL_SLOTS];	// its channel number: found again by it when the codeplug changes
static uint32_t zones_seen;	// zone_edit_shifts() when the zone indexes here were last followed
static uint32_t serial_seen;	// codeplug_serial() then (the watch on: find_again keeps its own)
#endif
static uint8_t stops_seen, sel_seen;	// the view's dual_stops and dual_sel at the last tick (seen_ok: once read)
static bool seen_ok;
static uint32_t off_ms;		// the UI stopped the watch (the radio view may still show it this soon after)

// The radio's view of a pane, the last time the receiver was on it: the selected channel as the screens and the
// quick settings show it (its changes for now included) while the receiver is on the other one
typedef struct {
	bool valid;
	bool vfo, temporary, am, vox_on, split_ok;
	uint16_t zone_index, zone_pos, zone_size, channel_number, tot_s;
	char zone_name[CODEPLUG_NAME_LEN + 1];
	channel_t ch;
	uint8_t power, temp, squelch, split;	// split: talkaround or reverse (RADIO_SPLIT_*), the key's next step
#if DUAL_CODE
	bool have_code;		// code was read from the radio in the channel's mode (else the channel's tag has it)
	uint16_t code;		// P25: the NAC received. NXDN: the RAN sent (CODE_9600). YSF: the DG-ID heard
	uint8_t code2;		// NXDN: the RAN heard. YSF: the DG-ID sent
	bool vw;		// YSF: we send VW
#endif
#if CONFIG_DMR
	bool active, rmo, alias_tx, target_private, target_manual, hear_all_latch;
	uint8_t cc, ts;
	uint32_t target_id;
	char target_name[CODEPLUG_NAME_LEN + 1];
#endif
} snap_t;
static snap_t snap[UI_DUAL_SLOTS];
static bool refill[UI_DUAL_SLOTS];	// snap[i] changed what pane i shows
// The screens' zone record (ui_nav.h) for every function here that reads one and is done with it before it calls
// anything that reads another. The channel pick list keeps its own (pick_z), read across list passes
static zone_t *const z = &ui_tmp_zone;
// The same for a channel record (ui_tmp_ch, ui_nav.h's) and a contact
#if CONFIG_DMR
static contact_t tmp_c;
#endif

static ui_dual_t *dual(void) { return &ui_st.dual; }

// The slots: 2 (A and B), or with CONFIG_WATCH_SLOTS as many as dual()->n says
static uint8_t slots(void)
{
#if CONFIG_WATCH_SLOTS
	return dual()->n;
#else
	return 2;
#endif
}

// Three or more slots: numbered, rotated, added and removed (two are A and B, as without CONFIG_WATCH_SLOTS)
#if CONFIG_WATCH_SLOTS
#define MANY()	(slots() > 2)
#else
#define MANY()	false
#endif
// Numbered in words as in the list (ui_dual_list): also two with Compact dual watch on. The keys go by MANY()
#define NUMBERED()	ui_dual_list(dual())
#if CONFIG_WATCH_COMPACT
#define COMPACT()	(dual()->compact)
#else
#define COMPACT()	false
#endif

void ui_dual_reset(void)
{
#if CONFIG_WATCH_SLOTS
	dual()->n = 2;
#endif
	memset(ref, 0, sizeof ref);
	b_known = false;
	a_known = false;
	was_tx = false;
	started_ms = 0;
	back_ms = 0;
	resume = true;
	memset(snap, 0, sizeof snap);
	memset(chan_ok, 0, sizeof chan_ok);
#if CONFIG_ZONE_WRITE
	zones_seen = zone_edit_shifts();
	serial_seen = codeplug_serial();
#endif
	seen_ok = false;
	off_ms = 0;
	dual()->back_to = UI_DUAL_NONE;
}

// A channel by its code (UI_SET_DUAL_B: a codeplug number, or the VFO), found in zone `first` first, then in any zone
static bool find_code(int32_t code, uint16_t first, ui_dual_ref_t *r)
{
	if (code == UI_DUAL_B_VFO || code == UI_DUAL_B_VFO2) {
		*r = (ui_dual_ref_t){ true, 0, (uint16_t)(code - UI_DUAL_B_VFO) };
		return true;
	}
	if (code <= 0 || code > CODEPLUG_CHANNELS_MAX)
		return false;
	uint16_t n = codeplug_zone_count();
	for (uint16_t k = 0; k < n; k++) {
		uint16_t zi = (uint16_t)((first + k) % n);
		if (!codeplug_zone(zi, z))
			continue;
		for (uint16_t p = 0; p < z->count && p < CODEPLUG_ZONE_MAX; p++) {
			if (z->channels[p] == code) {
				*r = (ui_dual_ref_t){ false, zi, p };
				return true;
			}
		}
	}
	return false;
}

// The saved watch of two as UI_SET_DUAL_B has it. With CONFIG_WATCH_SLOTS the UI saves the slot list (a pair too):
// the pair is read from it when it holds two, else from the setting (with more slots, dual_b: the selected one's next)
static int32_t saved_pair(void)
{
	int32_t code = ui_svc_setting_get(UI_SET_DUAL_B);
#if CONFIG_WATCH_SLOTS
	static uint16_t c[UI_DUAL_SLOTS];	// static: not on the UI task's stack
	uint8_t n, sel;
	if (ui_svc_dual_slots_load(c, &n, &sel) && n == 2)
		code = c[!sel] | (code & UI_DUAL_ON) | (sel ? UI_DUAL_B_SEL : 0);
#endif
	return code;
}

// The last B: picked since power on, else the saved one (UI_SET_DUAL_B), found in A's zone first, then in any zone.
// False: none, or its channel is gone
static bool b_last(void)
{
	if (b_known)
		return true;
	int32_t code = saved_pair();
	if (code & UI_DUAL_B_SEL)
		return false;	// the code is A's (a watch with B selected that didn't come back)
	return b_known = find_code(code & UI_DUAL_CODE, ui_view()->zone_index, &ref[1]);
}

static int32_t pane_code(uint8_t i)
{
	return ref[i].vfo ? UI_DUAL_B_VFO + ref[i].pos : dual()->pane[i].number;
}

// Kept across power off: B, or while the watch runs, that it runs, which pane is selected (the radio powers up on
// that one), and the other one. Talk back's selection is for now: the one before it is kept
static void state_save(void)
{
	const ui_dual_t *d = dual();
	uint8_t sel = d->back_to != UI_DUAL_NONE ? d->back_to : d->sel;
#if CONFIG_WATCH_SLOTS
	// The slot list, in order, and the selected one (stopped, two slots keep A first: a start takes the radio's
	// channel as A). Two are a list too, so a third keeps them in place. A slot with no code (its channel couldn't be
	// read) can't be stored: then the pair, which drops the list
	static uint16_t code[UI_DUAL_SLOTS];	// static: not on the UI task's stack
	for (uint8_t i = 0; i < slots(); i++)
		code[i] = (uint16_t)pane_code(i);
	// A variable, not the conditional in the call: with that, tools/stack_check.py joined unrelated callbacks into the
	// UI, radio and start tasks' deepest paths (each 400-800 B over)
	uint8_t at = d->on || MANY() ? sel : 0;
	if ((d->on || b_known) && ui_svc_dual_slots_save(code, slots(), at, d->on))
		return;
#endif
	if (!d->on)
		ui_svc_setting_set(UI_SET_DUAL_B, b_known ? pane_code(1) : 0);
	else
		ui_svc_setting_set(UI_SET_DUAL_B, pane_code(!sel) | UI_DUAL_ON | (sel ? UI_DUAL_B_SEL : 0));
}

static void ref_here(const radio_view_t *v, ui_dual_ref_t *r)
{
	r->vfo = v->vfo;
	r->zone = v->zone_index;
	r->pos = v->vfo ? v->vfo_index : v->zone_pos;
}

static bool ref_same(const ui_dual_ref_t *a, const ui_dual_ref_t *b)
{
	return a->vfo == b->vfo && a->pos == b->pos && (a->vfo || a->zone == b->zone);
}

// A slot other than `except` (UI_DUAL_NONE: any) is on r. With two: the other pane is
static bool taken(const ui_dual_ref_t *r, uint8_t except)
{
	for (uint8_t i = 0; i < slots(); i++)
		if (i != except && ref_same(r, &ref[i]))
			return true;
	return false;
}

// The VFO for pane i: each channel has its own. The one the radio last used, unless another pane is on it. False: both
// are other slots' (three or more slots; with two the other pane has one at most)
static bool vfo_for(uint8_t i, ui_dual_ref_t *out)
{
	*out = (ui_dual_ref_t){ true, 0, ui_view()->vfo_index };
	if (taken(out, i))
		out->pos = !out->pos;
	return !taken(out, i);
}

#if CONFIG_WATCH_SLOTS
static void toast_no_vfo(void)
{
	ui_toast(TR(DUAL_TOAST_NO_VFO_FREE, TEXT_ALT_OPEN "Both VFOs are in other slots" TEXT_ALT_NEXT "No VFO free"
		    TEXT_ALT_CLOSE));
}

// Copy to VFO and Find's Tune VFO put the selected slot's channel in a VFO no other slot is on. With three or more
// slots both can be others': the radio refuses it then, so the UI says why first. False with a toast
bool ui_dual_vfo_free(void)
{
	const ui_dual_t *d = dual();
	ui_dual_ref_t r;
	if (!d->on || ref[d->sel].vfo || vfo_for(d->sel, &r))
		return true;
	toast_no_vfo();
	return false;
}
#endif

// The pane the radio is tuned to now, UI_DUAL_NONE for neither
static uint8_t tuned_pane(const radio_view_t *v)
{
	ui_dual_ref_t here;
	ref_here(v, &here);
	for (uint8_t i = 0; i < slots(); i++)
		if (ref_same(&ref[i], &here))
			return i;
	return UI_DUAL_NONE;
}

// The mode a channel runs in: a stored channel of a kind keeps DMR in its record (channel-modes.md 2), its kind's mode
// is the one shown. Tier III and AES channels run on their record's DMR
static uint8_t shown_mode(const channel_t *c)
{
	if (!codeplug_kind_built(c->kind))
		return c->mode;
	switch (c->kind) {
	case CODEPLUG_KIND_P25:
	case CODEPLUG_KIND_P25_TRUNK:
		return RADIO_MODE_P25;
	case CODEPLUG_KIND_NXDN:
		return RADIO_MODE_NXDN;
	case CODEPLUG_KIND_YSF:
		return RADIO_MODE_YSF;
	default:
		return c->mode;
	}
}

#if DUAL_CODE
// The codes the radio runs with now (a change for now and a VFO's own settings included). False, s as it was: not a
// mode with one, or a stored channel whose engine doesn't run (the view has the VFO's settings then)
static bool view_code(const radio_view_t *v, snap_t *s)
{
	switch (v->ch.mode) {
#if CONFIG_P25
	case RADIO_MODE_P25:
		if (!v->vfo && (v->p25.flags & RADIO_P25_ON) == 0)
			return false;
		s->code = v->p25.rx_nac;
		return true;
#endif
#if CONFIG_NXDN
	case RADIO_MODE_NXDN:
		if (!v->vfo && (v->nxdn.flags & RADIO_NXDN_ON) == 0)
			return false;
		s->code = (uint16_t)(v->nxdn.tx_ran | ((v->nxdn.flags & RADIO_NXDN_9600) != 0 ? CODE_9600 : 0u));
		s->code2 = v->nxdn.rx_ran;
		return true;
#endif
#if CONFIG_YSF
	case RADIO_MODE_YSF:
		if (!v->vfo && (v->ysf.flags & RADIO_YSF_ON) == 0)
			return false;
		s->code = v->ysf.rx_dgid;
		s->code2 = v->ysf.tx_dgid;
		s->vw = v->ysf.tx_vw;
		return true;
#endif
	default:
		return false;
	}
}

// The selected channel's codes in the view, for the quick settings and the channel editor
static void put_code(const snap_t *s, radio_view_t *v)
{
	if (!s->have_code)
		return;
	switch (shown_mode(&s->ch)) {
#if CONFIG_P25
	case RADIO_MODE_P25:
		v->p25.rx_nac = s->code;
		break;
#endif
#if CONFIG_NXDN
	case RADIO_MODE_NXDN:
		v->nxdn.tx_ran = (uint8_t)s->code;
		v->nxdn.rx_ran = s->code2;
		v->nxdn.flags &= (uint8_t)~RADIO_NXDN_9600;
		if ((s->code & CODE_9600) != 0)
			v->nxdn.flags |= RADIO_NXDN_9600;
		break;
#endif
#if CONFIG_YSF
	case RADIO_MODE_YSF:
		v->ysf.rx_dgid = (uint8_t)s->code;
		v->ysf.tx_dgid = s->code2;
		v->ysf.tx_vw = s->vw;
		break;
#endif
	default:
		break;
	}
}

// The codes in channel number's tag (ch its record). False: none for this mode
static bool stored_code(uint8_t mode, uint16_t number, const channel_t *ch, snap_t *s)
{
#if CONFIG_P25
	p25_conv_t p25;
	if (mode == RADIO_MODE_P25 && p25_conv_params(number, ch, &p25)) {
		s->code = p25.rx_nac;
		return true;
	}
#endif
#if CONFIG_NXDN
	nxdn_conv_cfg_t nxdn;
	if (mode == RADIO_MODE_NXDN && nxdn_conv_load(number, ch, &nxdn)) {
		s->code = (uint16_t)(nxdn.conv.tx_ran | (nxdn.conv.rate9600 ? CODE_9600 : 0u));
		s->code2 = nxdn.conv.rx_ran;
		return true;
	}
#endif
#if CONFIG_YSF
	ysf_chan_t ysf;
	if (mode == RADIO_MODE_YSF && ysf_chan_load(number, ch, &ysf)) {
		s->code = ysf.rx_dgid;
		s->code2 = ysf.tx_dgid;
		s->vw = ysf.tx_vw;
		return true;
	}
#endif
	return false;
}

static void sb_code(sbuf_t *b, uint8_t mode, uint16_t code)
{
	if (mode == RADIO_MODE_P25) {
		sb_nac(b, code);
	} else if (mode == RADIO_MODE_NXDN) {
		sb_ran(b, (uint8_t)code, (code & CODE_9600) != 0);
	} else {
		sb_str(b, "DG ");
		sb_u32(b, code, 2);
	}
}
#endif

static void pane_fill(uint8_t i)
{
	ui_dual_pane_t *p = &dual()->pane[i];
	snap_t *s = &snap[i];
	// Calls and signal stay: only what the pane is changes
	bool rx = p->rx, heard = p->heard;
	int16_t rssi = p->rssi_dbm;
	static char caller[sizeof p->caller];
	strcpy(caller, p->caller);
	memset(p, 0, sizeof *p);
	p->rx = rx;
	p->heard = heard;
	p->rssi_dbm = rssi;
	strcpy(p->caller, caller);
	memset(&ui_tmp_ch, 0, sizeof ui_tmp_ch);
	if (ref[i].vfo) {
		p->vfo = true;
		strcpy(p->zone, "VFO");
		if (!ui_svc_vfo_get((uint8_t)ref[i].pos, &ui_tmp_ch) && ui_view()->vfo && ui_view()->vfo_index == ref[i].pos)
			ui_tmp_ch = ui_view()->ch;
	} else {
		if (!codeplug_zone(ref[i].zone, z) || ref[i].pos >= z->count || !codeplug_channel(z->channels[ref[i].pos], &ui_tmp_ch))
			return;
		p->number = z->channels[ref[i].pos];
		strcpy(p->zone, z->name);
		strcpy(p->name, ui_tmp_ch.name);
	}
	if (s->valid)
		ui_tmp_ch = s->ch;	// as the radio has it: changes for now included
	if (radio_listen_band(ui_tmp_ch.rx_hz))
		ui_tmp_ch.mode = RADIO_MODE_FM;	// the radio core receives FM (or AM) there, whatever the record says
	p->mode = shown_mode(&ui_tmp_ch);
	p->am = p->mode == RADIO_MODE_FM && radio_am_channel(&ui_tmp_ch);	// as the receiver hears it (Home's mode word)
	p->rx_hz = ui_tmp_ch.rx_hz;
	sbuf_t b;
	sb_init(&b, p->detail, sizeof p->detail);
	if (p->mode == RADIO_MODE_P25 || p->mode == RADIO_MODE_NXDN || p->mode == RADIO_MODE_YSF) {
#if DUAL_CODE
		// No tone or slot: the NAC, RAN or DG-ID. A VFO's is known once the radio has run the pane
		if (s->valid ? s->have_code : !p->vfo && stored_code(p->mode, p->number, &ui_tmp_ch, s))
			sb_code(&b, p->mode, s->code);
#endif
		return;
	}
	if (p->am) {
		sb_str(&b, TR(HOME_CHIP_AIR_BAND_AM, "Air Band AM"));	// no tone or width: the receiver is fixed (Home's chip)
		return;
	}
#if CONFIG_DMR
	if (ui_tmp_ch.mode == RADIO_MODE_DMR) {
		uint16_t talk = codeplug_channel_talk_contact(&ui_tmp_ch);
		if (s->valid && s->target_id) {
			ui_target_t t;
			memset(&t, 0, sizeof t);
			t.id = s->target_id;
			t.group = !s->target_private;
			strcpy(t.name, s->target_name);
			ui_sb_target(p->target, sizeof p->target, &t);
		} else if (talk && codeplug_contact(talk, &tmp_c)) {
			ui_target_t t;
			memset(&t, 0, sizeof t);
			t.id = tmp_c.id;
			t.group = tmp_c.type != CONTACT_PRIVATE;
			strcpy(t.name, tmp_c.name);
			ui_sb_target(p->target, sizeof p->target, &t);
		}
		sb_str(&b, "TS");
		sb_u32(&b, s->valid && s->ts ? s->ts : ui_tmp_ch.timeslot ? ui_tmp_ch.timeslot : 1u, 1);
		sb_str(&b, " CC");
		sb_u32(&b, ui_tmp_ch.color_code, 1);
		return;
	}
#endif
	if (ui_tmp_ch.rx_tone.type == TONE_NONE && ui_tmp_ch.tx_tone.type == TONE_NONE) {
		sb_str(&b, TR(CHIP_NO_TONE, "No tone"));
	} else {
		const subtone_t *t = ui_tmp_ch.tx_tone.type != TONE_NONE ? &ui_tmp_ch.tx_tone : &ui_tmp_ch.rx_tone;
		if (t->type == TONE_CTCSS)
			sb_chr(&b, 'T');
		sb_tone(&b, t);
	}
	sb_str(&b, ui_tmp_ch.bw == RADIO_BW_25K ? " 25k" : " 12.5k");
}

static void snap_take(uint8_t i, const radio_view_t *v)
{
	snap_t *s = &snap[i];
	bool was = s->valid;
	uint8_t power = s->power;
	ui_tmp_ch = s->ch;
#if CONFIG_DMR
	uint32_t target = s->target_id;
	uint8_t ts = s->ts;
#endif
	s->valid = true;
	s->vfo = v->vfo;
	s->temporary = v->temporary;
	s->am = v->am;
	s->vox_on = v->vox_on;
	s->zone_index = v->zone_index;
	s->zone_pos = v->zone_pos;
	s->zone_size = v->zone_size;
	s->channel_number = v->channel_number;
	s->tot_s = v->tot_s;
	memcpy(s->zone_name, v->zone_name, sizeof s->zone_name);
	s->ch = v->ch;
	s->power = v->power;
	s->temp = v->temp;
	s->squelch = v->squelch;
	s->split = v->split;
	s->split_ok = v->split_ok;
#if DUAL_CODE
	uint16_t code = s->code;
	bool had = was && s->have_code;
	uint8_t mode = shown_mode(&v->ch);
	s->have_code = view_code(v, s) || (had && mode == shown_mode(&ui_tmp_ch)) ||
		(!v->vfo && stored_code(mode, v->channel_number, &v->ch, s));
	if (had != s->have_code || code != s->code)
		refill[i] = true;	// the pane follows a change made on the radio
#endif
#if CONFIG_DMR
	s->active = v->dmr.active;
	s->rmo = v->dmr.rmo;
	s->alias_tx = v->dmr.alias_tx;
	s->target_private = v->dmr.target_private;
	s->target_manual = v->dmr.target_manual;
	s->hear_all_latch = v->dmr.hear_all_latch;
	s->cc = v->dmr.cc;
	s->ts = v->dmr.ts;
	s->target_id = v->dmr.target_id;
	memcpy(s->target_name, v->dmr.target_name, sizeof s->target_name);
	if (v->dmr.reply_active && !v->dmr.target_manual) {
		// A reply target lapses with its window, which runs out while the receiver is away: keep the channel's own
		uint16_t talk = codeplug_channel_talk_contact(&v->ch);
		s->target_id = 0;
		s->target_name[0] = '\0';
		if (talk && codeplug_contact(talk, &tmp_c)) {
			s->target_id = tmp_c.id;
			s->target_private = tmp_c.type == CONTACT_PRIVATE;
			strcpy(s->target_name, tmp_c.name);
		}
	}
	if (target != s->target_id || ts != s->ts)
		refill[i] = true;
#endif
	if (!was || power != s->power || memcmp(&ui_tmp_ch, &s->ch, sizeof ui_tmp_ch) != 0)
		refill[i] = true;
}

static void snap_put(uint8_t i, radio_view_t *v)
{
	const snap_t *s = &snap[i];
	v->vfo = s->vfo;
	v->temporary = s->temporary;
	v->am = s->am;
	v->vox_on = s->vox_on;
	v->zone_index = s->zone_index;
	v->zone_pos = s->zone_pos;
	v->zone_size = s->zone_size;
	v->channel_number = s->channel_number;
	v->tot_s = s->tot_s;
	memcpy(v->zone_name, s->zone_name, sizeof v->zone_name);
	v->ch = s->ch;
	v->power = s->power;
	v->temp = s->temp;
	v->squelch = s->squelch;
	v->split = s->split;
	v->split_ok = s->split_ok;
#if DUAL_CODE
	put_code(s, v);
#endif
#if CONFIG_DMR
	v->dmr.active = s->active;
	v->dmr.rmo = s->rmo;
	v->dmr.alias_tx = s->alias_tx;
	v->dmr.target_private = s->target_private;
	v->dmr.target_manual = s->target_manual;
	v->dmr.hear_all_latch = s->hear_all_latch;
	v->dmr.cc = s->cc;
	v->dmr.ts = s->ts;
	v->dmr.target_id = s->target_id;
	memcpy(v->dmr.target_name, s->target_name, sizeof v->dmr.target_name);
	v->dmr.reply_active = false;	// the reply window is the tuned channel's
#endif
}

// Pane i's settings before the receiver has been there (it stays on the other channel through a call there, and a new
// selection doesn't retune): the channel as stored, no changes for now. The next visit replaces it
static void snap_seed(uint8_t i, const radio_view_t *v)
{
	snap_t *s = &snap[i];
	memset(s, 0, sizeof *s);
	s->vfo = ref[i].vfo;
	if (s->vfo) {
		if (!ui_svc_vfo_get((uint8_t)ref[i].pos, &s->ch))
			return;
		strcpy(s->zone_name, "VFO");
	} else {
		if (!codeplug_zone(ref[i].zone, z) || ref[i].pos >= z->count || !codeplug_channel(z->channels[ref[i].pos], &s->ch))
			return;
		s->zone_index = ref[i].zone;
		s->zone_pos = ref[i].pos;
		s->zone_size = z->count;
		s->channel_number = z->channels[ref[i].pos];
		strcpy(s->zone_name, z->name);
	}
	s->valid = true;
	s->ch.mode = shown_mode(&s->ch);	// as the radio core's view has a tagged channel
	if (radio_listen_band(s->ch.rx_hz))
		s->ch.mode = RADIO_MODE_FM;	// as the radio core tunes it (pane_fill)
	s->am = radio_am_channel(&s->ch);	// as the radio core's view has it: Home's chips, the mode tile's refusal
	s->tot_s = v->tot_s;
	s->power = s->ch.power != CODEPLUG_POWER_DEFAULT ? s->ch.power : v->power;	// the default level, as on the other
	s->squelch = !s->vfo && s->ch.squelch != 0 ? s->ch.squelch :	// not v's, which can be the other channel's own
		     (uint8_t)ui_svc_setting_get(UI_SET_SQUELCH);
	// A stored duplex channel (radio-features.md 6.3), for the key's toast until the receiver visits it; the radio
	// core has the last word (a trunked channel). No split yet (memset)
	s->split_ok = !s->vfo && !s->ch.rx_only && s->ch.tx_hz != s->ch.rx_hz;
#if DUAL_CODE
	s->have_code = !s->vfo && stored_code(shown_mode(&s->ch), s->channel_number, &s->ch, s);
#endif
#if CONFIG_DMR
	s->active = s->ch.mode == RADIO_MODE_DMR;
	s->cc = s->ch.color_code;
	s->ts = s->ch.timeslot ? s->ch.timeslot : 1u;
	uint16_t talk = codeplug_channel_talk_contact(&s->ch);
	if (talk && codeplug_contact(talk, &tmp_c)) {
		s->target_id = tmp_c.id;
		s->target_private = tmp_c.type == CONTACT_PRIVATE;
		strcpy(s->target_name, tmp_c.name);
	}
#endif
}

// The view the UI works from: the radio's, but while the receiver is on the other channel, the selected channel's
// settings as the radio last had them. So the quick settings, the talk target, VFO entry and the menus act on the
// selected channel wherever the receiver is
const radio_view_t *ui_dual_view(const radio_view_t *v)
{
	static radio_view_t mixed;	// static: too big for the UI task's stack
	const ui_dual_t *d = dual();
	if (!d->on)
		return v;
	uint8_t t = tuned_pane(v);
	if (t != UI_DUAL_NONE)
		snap_take(t, v);
	if (t == d->sel || t == UI_DUAL_NONE)
		return v;
	if (!snap[d->sel].valid)
		snap_seed(d->sel, v);
	if (!snap[d->sel].valid)
		return v;
	mixed = *v;
	snap_put(d->sel, &mixed);
	return &mixed;
}

// Ask the radio for the watch of slots r[0..n - 1], r[sel] selected: two as the pair, more as the list, and `list` (a
// slot added or removed) the list in any case, so each slot's changes for now go with its channel. False: it can't
static bool ask(const ui_dual_ref_t *r, uint8_t n, uint8_t sel, bool list)
{
#if CONFIG_WATCH_SLOTS
	if (n > 2 || list)
		return ui_svc_dual_slots(r, n, sel);
#else
	(void)n;
	(void)list;
#endif
	return ui_svc_dual(r, sel);
}

// The same, with sel the selected one from now; false (and a toast saying what to do) when it can't
static bool request(const ui_dual_ref_t *r, uint8_t n, uint8_t sel, bool list)
{
	if (!ask(r, n, sel, list)) {
		ui_toast(TR(DUAL_TOAST_CANT_WATCH_CHANNEL, TEXT_ALT_OPEN "Can't watch that channel: pick another"
			    TEXT_ALT_NEXT "Can't watch that channel" TEXT_ALT_CLOSE));
		return false;
	}
	dual()->sel = sel;
	started_ms = ui_st.now_ms;
	return true;
}

// Ask the radio for the watch as ref[] and sel say; false (and a toast saying what to do) when it can't
static bool apply(uint8_t sel)
{
	return request(ref, slots(), sel, false);
}

#if CONFIG_WATCH_SLOTS
// A toast with a slot's number or channel in it (ui_toast keeps the text, not a copy)
static char slot_msg[CODEPLUG_NAME_LEN + 32];

// A toast of `text` then slot i's number (1..n on screen), or then `name`
static void toast_slot(const char *text, uint8_t i, const char *name)
{
	sbuf_t b;
	sb_init(&b, slot_msg, sizeof slot_msg);
	sb_str(&b, text);
	if (name != NULL)
		sb_str(&b, name);
	else
		sb_u32(&b, i + 1u, 1);
	ui_toast(slot_msg);
}

// The slots in `gone` (bits, numbered as before they left) were dropped: one by `name` (its channel's) when known,
// else by number; several by number, all of them
static void toast_dropped(uint8_t gone, const char *name)
{
	sbuf_t b;
	sb_init(&b, slot_msg, sizeof slot_msg);
	bool one = (gone & (gone - 1u)) == 0;
	if (one)
		sb_str(&b, TR(DUAL_TOAST_SLOT_DROPPED, "Slot dropped: "));
	else
		sb_str(&b, TR(DUAL_TOAST_SLOTS_DROPPED, "Slots dropped: "));
	if (one && name != NULL && name[0] != '\0') {
		sb_str(&b, name);
	} else {
		for (uint8_t i = 0, k = 0; i < UI_DUAL_SLOTS; i++) {
			if ((gone >> i & 1u) == 0)
				continue;
			if (k++ > 0)
				sb_str(&b, ", ");
			sb_u32(&b, i + 1u, 1);
		}
	}
	ui_toast(slot_msg);
}
#endif

// PTT talks on pane i now: "Talking on A", with more slots its number
static void toast_talking(uint8_t i)
{
#if CONFIG_WATCH_SLOTS
	if (NUMBERED()) {
		toast_slot(TR(DUAL_TOAST_TALKING_ON_SLOT, "Talking on slot "), i, NULL);
		return;
	}
#endif
	ui_toast(i ? TR(DUAL_TOAST_TALKING_ON_B, "Talking on B") : TR(DUAL_TOAST_TALKING_ON_A, "Talking on A"));
}

// The watch is on, with ref[] as asked
static void watch_on(ui_dual_t *d)
{
	d->on = true;
	a_known = true;
	d->both = ui_svc_receivers() > 1 && !MANY();	// more slots: one receiver goes round them all
	d->rx = d->last = d->back_to = UI_DUAL_NONE;
	memset(d->ended, 0, sizeof d->ended);
	d->caller[0] = 0;
	d->calls = 0;
	memset(snap, 0, sizeof snap);
	memset(&d->pane, 0, sizeof d->pane);
	for (uint8_t i = 0; i < slots(); i++)
		pane_fill(i);
	cp_serial = codeplug_serial();
	back_ms = 0;
	state_save();
}

// ui_svc_dual would take r: the VFO, or a channel that can be read, isn't trunked and is in the radio's bands. The last
// B or A may not be: a codeplug edit or the receive range past the bands turned off can change it, and such a channel
// picked during the watch is kept as the last one
static bool can_watch(const ui_dual_ref_t *r)
{
	if (r->vfo)
		return CONFIG_VFO;
	return codeplug_zone(r->zone, z) && r->pos < z->count && r->pos < CODEPLUG_ZONE_MAX &&
		codeplug_channel(z->channels[r->pos], &ui_tmp_ch) && radio_dual_takes(&ui_tmp_ch);
}

// B with no last B to use: the next channel of a's zone that can be watched, else the first one of a later zone, else
// the VFO. False: none
static bool b_default(const ui_dual_ref_t *a, ui_dual_ref_t *out)
{
	uint16_t n = codeplug_zone_count();
	uint16_t first = a->vfo ? ui_view()->zone_index : a->zone;
	for (uint16_t k = 0; k < n; k++) {
		uint16_t zi = (uint16_t)((first + k) % n);
		if (!codeplug_zone(zi, z) || z->count == 0)
			continue;
		uint16_t start = k == 0 && !a->vfo ? (uint16_t)(a->pos + 1u) : 0;
		for (uint16_t j = 0; j < z->count && j < CODEPLUG_ZONE_MAX; j++) {
			ui_dual_ref_t r = { false, zi, (uint16_t)((start + j) % z->count) };
			if (!ref_same(&r, a) && codeplug_channel(z->channels[r.pos], &ui_tmp_ch) &&
			    radio_dual_takes(&ui_tmp_ch)) {
				*out = r;
				return true;
			}
		}
	}
#if CONFIG_VFO
	if (!a->vfo) {
		*out = (ui_dual_ref_t){ true, 0, ui_view()->vfo_index };
		return true;
	}
#endif
	return false;
}

bool ui_dual_start(const ui_dual_ref_t *b)
{
	ui_dual_t *d = dual();
	ui_dual_ref_t keep[2] = { ref[0], ref[1] };
	ref_here(ui_view(), &ref[0]);
	ref[1] = *b;
	// The last B is where the radio is now (moved there since): the last A takes its place, else the next channel
	if (ref_same(&ref[0], &ref[1]) && a_known && !ref_same(&keep[0], &ref[0]) && can_watch(&keep[0]))
		ref[1] = keep[0];
	else if (ref_same(&ref[0], &ref[1]) && !b_default(&ref[0], &ref[1]))
		ref[1] = ref[0];
	if (ref_same(&ref[0], &ref[1])) {
#if CONFIG_WATCH_COMPACT
		if (COMPACT())
			ui_toast(TR(DUAL_TOAST_ANOTHER_SLOT_HAS_IT, TEXT_ALT_OPEN "Another slot has it: pick another"
				    TEXT_ALT_NEXT "Another slot has it" TEXT_ALT_CLOSE));
		else
#endif
			ui_toast(TR(DUAL_TOAST_B_IS_CURRENT, "B is the channel you are on: pick another"));
		ref[0] = keep[0];
		ref[1] = keep[1];
		return false;
	}
	if (ui_st.scanning) {
		ui_svc_scan(false);
		ui_st.scanning = false;
	}
	if (!request(ref, 2, 0, false)) {
		ref[0] = keep[0];
		ref[1] = keep[1];
		return false;
	}
#if CONFIG_WATCH_SLOTS
	d->n = 2;
#endif
	b_known = true;
	watch_on(d);
	ui_toast(TR(DUAL_TOAST_ON, "Dual watch on"));
	return true;
}

// Off: the radio stays on the selected channel. `asked`: the UI asks the radio to stop; else the radio has stopped
// already (a stop asked for elsewhere, view.dual_stops): nothing to ask, and no grace before a watch started after it
// is taken on (adopt_poll), as the next one may come at once (the debug link: a stop, then a start)
static void stop(bool asked)
{
	ui_dual_t *d = dual();
	if (!d->on)
		return;
	if (asked) {
		ui_svc_dual(NULL, 0);	// the radio stops on the selected channel
		off_ms = ui_st.now_ms;
	}
	d->on = false;
	d->back_to = UI_DUAL_NONE;
#if CONFIG_WATCH_SLOTS
	if (NUMBERED())
		toast_slot(TR(DUAL_TOAST_OFF_ON_SLOT, "Dual watch off: on slot "), d->sel, NULL);
	else
#endif
		ui_toast(d->sel ? TR(DUAL_TOAST_OFF_ON_B, "Dual watch off: on B") :
			TR(DUAL_TOAST_OFF_ON_A, "Dual watch off: on A"));
	if (MANY()) {
		// The slots keep their order and the selection: a start puts the radio's channel back in that slot
		state_save();
		return;
	}
	if (d->sel) {
		// The radio stays on B: the next start has it as A and the old A as B, the same pair
		ui_dual_ref_t t = ref[0];
		ref[0] = ref[1];
		ref[1] = t;
		static ui_dual_pane_t p;	// static: not on the UI task's stack
		p = d->pane[0];
		d->pane[0] = d->pane[1];
		d->pane[1] = p;
		d->sel = 0;
	}
	state_save();
}

void ui_dual_stop(void)
{
	stop(true);
}

// Back on Home with nothing else to clear: the first press says how to stop the watch, a second one soon after stops it.
// Back is pressed without much thought; one press must not end it (docs/ux/dual-watch.md)
void ui_dual_back(void)
{
	if (back_ms != 0 && ui_st.now_ms - back_ms < BACK_AGAIN_MS) {
		back_ms = 0;
		ui_dual_stop();
		return;
	}
	back_ms = ui_st.now_ms != 0 ? ui_st.now_ms : 1;
	ui_toast(TR(DUAL_TOAST_BACK_AGAIN_STOPS, TEXT_ALT_OPEN "Press Back again to stop dual watch"
		TEXT_ALT_NEXT "Back again: stop watch"
		    TEXT_ALT_CLOSE));
}

void ui_dual_select(uint8_t pane)
{
	ui_dual_t *d = dual();
	if (!d->on || pane == d->sel)
		return;
	d->back_to = UI_DUAL_NONE;	// the user's choice ends talk back
	if (apply(pane)) {
		state_save();
		toast_talking(pane);
	}
}

// The A/B key, # 1, Left / Right with more slots: the next slot or the one before (with two: the other). During talk
// back, the slot it came from at once
void ui_dual_rotate(int8_t dir)
{
	ui_dual_t *d = dual();
	if (!d->on)
		return;
	uint8_t n = slots();
	uint8_t to = (uint8_t)((d->sel + n + dir) % n);
	if (d->back_to != UI_DUAL_NONE && d->back_to != d->sel)
		to = d->back_to;
	ui_dual_select(to);
}

// Talk back (the setting): a call ended on the other channel, so PTT talks there for TALK_BACK_MS, then goes back. With
// more slots, back to the one selected before the first jump
static void talk_back(ui_dual_t *d, uint8_t pane, uint32_t now)
{
	uint8_t from = d->back_to != UI_DUAL_NONE ? d->back_to : d->sel;
	if (!apply(pane))
		return;
	d->back_to = from;
	d->back_ms = now + TALK_BACK_MS;
#if CONFIG_WATCH_SLOTS
	if (NUMBERED()) {
		toast_slot(TR(DUAL_TOAST_TALK_BACK_ON_SLOT, "Talk back on slot "), pane, NULL);
		return;
	}
#endif
	ui_toast(pane ? TR(DUAL_TOAST_TALK_BACK_ON_B, "Talk back on B") :
		TR(DUAL_TOAST_TALK_BACK_ON_A, "Talk back on A"));
}

static void talk_back_poll(ui_dual_t *d, const radio_view_t *v, uint32_t now)
{
	if (d->back_to == UI_DUAL_NONE)
		return;
	if (v->state == RS_TX || d->pane[d->sel].rx) {
		d->back_ms = now + TALK_BACK_MS;	// a reply, or the other station again: the time starts over
		return;
	}
	if ((int32_t)(now - d->back_ms) < 0)
		return;
	uint8_t to = d->back_to;
	d->back_to = UI_DUAL_NONE;
	if (to != d->sel && apply(to))
		toast_talking(to);
}

// Pane `pane` is another channel now (it was `old`): the last call and the calls list forget it, Home shows the new one
static void pane_changed(uint8_t pane, const ui_dual_ref_t *old)
{
	ui_dual_t *d = dual();
	if (pane == 1)
		b_known = true;
	if (!old->vfo && ref[pane].vfo) {
		chan[pane] = *old;	// the VFO key goes back to it
		chan_ok[pane] = true;
#if CONFIG_ZONE_WRITE
		chan_num[pane] = codeplug_zone(old->zone, z) && old->pos < z->count ? z->channels[old->pos] : 0;
		chan_ok[pane] = chan_num[pane] != 0;
#endif
	}
	snap[pane].valid = false;
	if (d->last == pane)
		d->last = UI_DUAL_NONE;	// the last call was on the old channel
	d->ended[pane] = false;
	uint8_t keep = 0;		// and so were its calls in the list
	for (uint8_t k = 0; k < d->calls; k++)
		if (d->hist[k].pane != pane)
			d->hist[keep++] = d->hist[k];
	d->calls = keep;
	pane_fill(pane);
	state_save();
}

#if CONFIG_WATCH_SLOTS
// The next channel of the selected slot's zone (from the one after it, round the zone) that isn't a slot and that the
// radio can watch (read, not trunked); a VFO's zone is the one on view. False: no such channel there
static bool next_free(ui_dual_ref_t *out)
{
	// z: the file's zone record (taken reads none; ui_svc_dual_can_watch uses its own)
	const ui_dual_ref_t *s = &ref[dual()->sel];
	uint16_t zi = s->vfo ? ui_view()->zone_index : s->zone;
	if (!codeplug_zone(zi, z) || z->count == 0)
		return false;
	uint16_t start = s->vfo ? 0 : (uint16_t)(s->pos + 1u);
	for (uint16_t j = 0; j < z->count && j < CODEPLUG_ZONE_MAX; j++) {
		*out = (ui_dual_ref_t){ false, zi, (uint16_t)((start + j) % z->count) };
		if (!taken(out, UI_DUAL_NONE) && ui_svc_dual_can_watch(out))
			return true;
	}
	return false;
}

// # Add slot: a slot after the last, on the next free channel of the selected slot's zone, and selected. Talk back
// ends (the user chose). False with a toast: five already, or no channel free there
bool ui_dual_add_slot(void)
{
	ui_dual_t *d = dual();
	uint8_t n = slots();
	if (!d->on)
		return false;
	if (n >= UI_DUAL_SLOTS) {
		ui_toast(TR(DUAL_TOAST_SLOTS_FULL, TEXT_ALT_OPEN "Five slots at most: remove one first"
			    TEXT_ALT_NEXT "Five slots at most" TEXT_ALT_CLOSE));
		return false;
	}
	if (!next_free(&ref[n])) {
		ui_toast(TR(DUAL_TOAST_ZONE_ALL_SLOTS, TEXT_ALT_OPEN "Every channel in this zone is a slot"
			    TEXT_ALT_NEXT "No free channel here" TEXT_ALT_CLOSE));
		return false;
	}
	if (!request(ref, (uint8_t)(n + 1u), n, true))
		return false;
	d->n = (uint8_t)(n + 1u);
	d->both = false;	// one receiver goes round them all
	d->back_to = UI_DUAL_NONE;
	chan_ok[n] = false;
	snap[n].valid = false;
	refill[n] = false;
	d->ended[n] = false;
	memset(&d->pane[n], 0, sizeof d->pane[n]);
	pane_fill(n);
	state_save();
	toast_slot(TR(DUAL_TOAST_ADDED_SLOT, "Added slot "), n, NULL);
	return true;
}

static void slot_drop(ui_dual_t *d, uint8_t i);
static bool drop_slots(ui_dual_t *d, uint8_t gone, uint8_t keep);

// # Remove slot: the selected slot goes, the one before it is selected (the last for the first), and talk back ends.
// Three or more only; two are the watch (Stop ends it). False: two, or the radio can't watch the rest
bool ui_dual_remove_slot(void)
{
	ui_dual_t *d = dual();
	uint8_t n = slots(), sel = d->sel;
	if (!d->on || n < 3)
		return false;
	static ui_dual_ref_t rest[UI_DUAL_SLOTS];	// static: not on the UI task's stack
	uint8_t m = 0;
	for (uint8_t i = 0; i < n; i++)
		if (i != sel)
			rest[m++] = ref[i];
	uint8_t to = (uint8_t)((sel + n - 2u) % (n - 1u));	// the slot before, numbered without this one
	if (!request(rest, m, to, true))
		return false;
	d->sel = sel;	// slot_drop numbers it again
	d->back_to = UI_DUAL_NONE;	// the user's choice ends talk back
	slot_drop(d, sel);
	state_save();
	toast_talking(d->sel);
	return true;
}
#endif

// Pane `pane` becomes r (a channel of any zone, or the VFO); starts the watch when it is off. False (with a toast)
// when it can't
static bool set_pane(uint8_t pane, const ui_dual_ref_t *r)
{
	ui_dual_t *d = dual();
	if (!d->on)
		return ui_dual_start(r);
	if (taken(r, pane)) {
#if CONFIG_WATCH_SLOTS
		if (NUMBERED()) {
			ui_toast(TR(DUAL_TOAST_ANOTHER_SLOT_HAS_IT, TEXT_ALT_OPEN "Another slot has it: pick another"
				    TEXT_ALT_NEXT "Another slot has it" TEXT_ALT_CLOSE));
			return false;
		}
#endif
		ui_toast(pane ? TR(DUAL_TOAST_THAT_IS_A, "That is A: pick another") :
			TR(DUAL_TOAST_THAT_IS_B, "That is B: pick another"));
		return false;
	}
	d->back_to = UI_DUAL_NONE;
	ui_dual_ref_t old = ref[pane];
	ref[pane] = *r;
	if (!apply(d->sel)) {
		ref[pane] = old;
		return false;
	}
	pane_changed(pane, &old);
	return true;
}

// Nowhere for the selected channel to go in zone zi: its channels are other slots', or none the radio can watch. step:
// Up / Down, not a zone picked
static void toast_none_here(uint16_t zi, bool step)
{
#if CONFIG_WATCH_SLOTS
	if (NUMBERED()) {
		uint16_t left = 0;	// channels no slot has: skipped because they can't be watched
		for (uint16_t i = 0; i < z->count; i++) {
			ui_dual_ref_t r = { false, zi, i };
			left += !taken(&r, UI_DUAL_NONE);
		}
		if (left > 0)
			ui_toast(TR(DUAL_TOAST_CANT_WATCH_CHANNEL, TEXT_ALT_OPEN "Can't watch that channel: pick another"
				    TEXT_ALT_NEXT "Can't watch that channel" TEXT_ALT_CLOSE));
		else if (step)
			ui_toast(TR(DUAL_TOAST_ZONE_ALL_SLOTS, TEXT_ALT_OPEN "Every channel in this zone is a slot"
				    TEXT_ALT_NEXT "No free channel here" TEXT_ALT_CLOSE));
		else
			ui_toast(TR(DUAL_TOAST_ZONE_ALL_WATCHED, TEXT_ALT_OPEN "Every channel here is already watched"
				    TEXT_ALT_NEXT "All channels watched" TEXT_ALT_CLOSE));
		return;
	}
#else
	(void)step;
#endif
	const ui_dual_t *d = dual();
	// z holds zone zi (the callers). The other pane has the channel only if the zone has no third one: others are
	// skipped because they can't be watched
	uint16_t rest = z->count;
	rest -= rest > 0 && !ref[d->sel].vfo && ref[d->sel].zone == zi;
	rest -= rest > 0 && !ref[!d->sel].vfo && ref[!d->sel].zone == zi;
	if (ref[!d->sel].vfo || ref[!d->sel].zone != zi || rest > 0)
		ui_toast(TR(DUAL_TOAST_CANT_WATCH_CHANNEL, TEXT_ALT_OPEN "Can't watch that channel: pick another"
			    TEXT_ALT_NEXT "Can't watch that channel" TEXT_ALT_CLOSE));
	else
		ui_toast(d->sel ? TR(DUAL_TOAST_A_HAS_OTHER_CHANNEL, TEXT_ALT_OPEN "No other channel here: A has it"
				     TEXT_ALT_NEXT "A has the other channel" TEXT_ALT_CLOSE) :
				  TR(DUAL_TOAST_B_HAS_OTHER_CHANNEL, TEXT_ALT_OPEN "No other channel here: B has it"
				     TEXT_ALT_NEXT "B has the other channel" TEXT_ALT_CLOSE));
}

// Up / Down and the knob on Home: the selected channel moves through its zone (other slots' channels and those that
// can't be watched are skipped), or the VFO steps its frequency. With more slots, talk back ends where the user put it
// (two: it goes on, as it always has)
static void step_selected(int dir)
{
	ui_dual_t *d = dual();
	ui_dual_ref_t *r = &ref[d->sel];
	if (MANY())
		d->back_to = UI_DUAL_NONE;
	if (r->vfo) {
		radio_req_vfo_step((int8_t)dir);
		apply(d->sel);
		pane_fill(d->sel);
		return;
	}
	if (!codeplug_zone(r->zone, z))
		return;
	if (z->count < 2) {
		ui_toast(TR(DUAL_TOAST_ONE_CHANNEL_IN_ZONE, TEXT_ALT_OPEN "Only one channel in this zone"
			TEXT_ALT_NEXT "One channel in zone"
			    TEXT_ALT_CLOSE));
		return;
	}
	ui_dual_ref_t next = *r;
	for (uint16_t n = 0; n < z->count; n++) {
		next.pos = (uint16_t)((next.pos + z->count + dir) % z->count);
		if (ref_same(&next, r) || (!taken(&next, d->sel) && can_watch(&next)))
			break;
	}
	if (ref_same(&next, r)) {
		toast_none_here(r->zone, true);
		return;
	}
	ui_dual_ref_t old = *r;
	*r = next;
	if (!apply(d->sel)) {
		*r = old;
		return;
	}
	pane_changed(d->sel, &old);
}

bool ui_dual_home_key(const input_event_t *ev)
{
	ui_dual_t *d = dual();
	if (!d->on)
		return false;
	bool press = ev->gesture == GESTURE_PRESS;
	bool nav = ev->gesture == GESTURE_PRESS || ev->gesture == GESTURE_REPEAT || ev->gesture == GESTURE_LONG;
	switch (ev->action) {
	case ACT_NAV_UP:
	case ACT_NAV_DOWN:
		if (!nav || ui_st.entry)
			return false;
#if CONFIG_WATCH_SLOTS
		// Settings > Talk > Up/Down selects slot. A short press selects the slot above or below, as Left /
		// Right do; held, the keys still do what Up/Down on Home says, so the channel stays a hold away
		if (ui_st.watch_updown && press) {
			bool down = ev->action == ACT_NAV_DOWN;
			if (MANY())
				ui_dual_rotate(down ? 1 : -1);
			else
				ui_dual_select(down ? 1 : 0);
			return true;
		}
#endif
		if (ui_st.updown == 1)	// Settings > Keys > Up/Down: Zone
			ui_dual_zone_step(ev->action == ACT_NAV_UP ? 1 : -1);
#if CONFIG_DMR
		// Talk target, as on the single Home: the selected DMR channel's talk targets (#1116); the knob still steps
		// the channel
		else if (ui_st.updown == 2 && !ui_view()->vfo && ui_view()->ch.mode == RADIO_MODE_DMR &&
			 ui_talk_step(ev->action == ACT_NAV_UP ? 1 : -1))
			;
#endif
		else
			step_selected(ev->action == ACT_NAV_UP ? 1 : -1);
		return true;
	case ACT_ENC_STEP:
		if (ui_st.entry)
			return false;
		for (int n = ev->value < 0 ? -ev->value : ev->value; n > 0; n--)
			step_selected(ev->value > 0 ? 1 : -1);
		return true;
	case ACT_NAV_LEFT:
	case ACT_NAV_RIGHT:
		// A board with an A/B key switches there, so with two slots its arrows stay the zone keys, as on the single
		// Home (#1434). With more, they step the slots both ways: the A/B key only goes to the next one
		if (!press || (ui_svc_ab_key() && !MANY()))
			return false;
		if (MANY())	// more slots: the next one or the one before
			ui_dual_rotate(ev->action == ACT_NAV_RIGHT ? 1 : -1);
		else
			ui_dual_select(ev->action == ACT_NAV_RIGHT ? 1 : 0);
		return true;
	case ACT_CONTEXT:
		if (!press || ui_st.entry)
			return false;
		// Home commits typed VFO digits with #; the actions open only with no entry in progress.
		ui_push(SCR_DUAL, 0);
		return true;
	default:
		return false;
	}
}

// The A/B key (a side key function, or a board's A/B key): the other channel, with more slots the next one. It does
// nothing else: the Dual watch key (the same key held, on most radios) starts the watch
void ui_dual_ab_key(void)
{
	ui_dual_t *d = dual();
	if (d->on)
		ui_dual_rotate(1);
	else
		ui_toast(TR(DUAL_TOAST_TURN_ON_FIRST, TEXT_ALT_OPEN "Turn on dual watch first"
			TEXT_ALT_NEXT "Dual watch is off" TEXT_ALT_CLOSE));
}

// The selected channel to zone zi, on its first channel no other slot has that can be watched. False: the zone has no
// such channel
static bool zone_enter_first(uint16_t zi)
{
	ui_dual_t *d = dual();
	static char msg[CODEPLUG_NAME_LEN + 12];
	if (!codeplug_zone(zi, z))
		return false;
	ui_dual_ref_t r = { false, zi, 0 };
	while (r.pos < z->count && (taken(&r, d->sel) || !can_watch(&r)))
		r.pos++;
	if (r.pos >= z->count)
		return false;
	sbuf_t b;	// the name first: set_pane reads zones into ui_tmp_zone
	sb_init(&b, msg, sizeof msg);
	sb_str(&b, NUMBERED() ? TR(ZONE_TOAST_ZONE, "Zone: ") : d->sel ? TR(DUAL_TOAST_B_ZONE, "B zone: ") :
		TR(DUAL_TOAST_A_ZONE, "A zone: "));
	sb_str(&b, z->name);
	if (ref_same(&r, &ref[d->sel]) || set_pane(d->sel, &r))
		ui_toast(msg);
	return true;
}

// The zone keys while it runs: the selected channel goes to the next or previous zone (from the VFO, the zone the
// radio was last on), on its first channel that isn't the other one. A zone with no such channel is passed over
static void zone_to(uint16_t zi, int dir)
{
	uint16_t n = codeplug_zone_count();
	for (uint16_t k = 0; k < n; k++, zi = (uint16_t)((zi + n + dir) % n))
		if (zone_enter_first(zi))
			return;
	ui_toast(TR(DUAL_TOAST_NO_OTHER_ZONE, "No other zone"));
}

// A zone picked in the Zones list or Find: as the zone keys, but a zone with no channel but the other one stays
// unpicked. A plain zone request would tune its first channel, and that being the other one selects it (#1057)
bool ui_dual_zone_pick(uint16_t zi)
{
	ui_dual_t *d = dual();
	if (!d->on)
		return false;
	ui_go_home();
	if (zone_enter_first(zi))
		return true;
	if (!codeplug_zone(zi, z) || z->count == 0)
		ui_toast(TR(ZONE_EMPTY_NO_CHANNELS, "Empty zone"));
	else
		toast_none_here(zi, false);
	return true;
}

bool ui_dual_zone_step(int dir)
{
	ui_dual_t *d = dual();
	if (!d->on)
		return false;
	uint16_t n = codeplug_zone_count();
	if (n < 2 && !ref[d->sel].vfo) {
		ui_toast(TR(ZONE_TOAST_ONLY_ONE, "Only one zone"));
		return true;
	}
	const ui_dual_ref_t *r = &ref[d->sel];
	uint16_t from = r->vfo ? ui_view()->zone_index : r->zone;
	zone_to(r->vfo ? from : (uint16_t)((from + n + dir) % n), dir);
	return true;
}

bool ui_dual_zone_home(void)
{
	if (!dual()->on)
		return false;
	zone_to(0, 1);
	return true;
}

#if CONFIG_WATCH_SLOTS
// The watch from the stored list of three or more slots (a start, and power on when it ran then). The selected slot
// follows the radio's channel: it goes into the stored selected slot, or where another slot has it, which is then the
// selected one. A slot whose channel is gone or can't be watched is left out, and the toast names it. False: no such
// list stored, or fewer than two slots left (the pair then, as before). True: handled, started or not (a toast says
// why)
static bool slots_start(ui_dual_t *d, const radio_view_t *v)
{
	static uint16_t code[UI_DUAL_SLOTS];	// static: not on the UI task's stack
	static ui_dual_ref_t got[UI_DUAL_SLOTS], list[UI_DUAL_SLOTS];
	static bool ok[UI_DUAL_SLOTS];
	uint8_t n, sel;
	if (!ui_svc_dual_slots_load(code, &n, &sel) || n < 3)
		return false;
	ui_dual_ref_t here;
	ref_here(v, &here);
	uint8_t at = sel;	// the slot the radio is on
	for (uint8_t i = n; i-- > 0;) {
		ok[i] = find_code(code[i], v->zone_index, &got[i]) && ui_svc_dual_can_watch(&got[i]);
		if (ok[i] && ref_same(&got[i], &here))
			at = i;
	}
	got[at] = here;
	ok[at] = true;
	uint8_t m = 0, msel = 0, gone = 0;
	for (uint8_t i = 0; i < n; i++) {
		bool twice = false;
		for (uint8_t j = 0; j < m; j++)
			twice = twice || ref_same(&list[j], &got[i]);
		if (!ok[i])
			gone = (uint8_t)(gone | 1u << i);
		if (!ok[i] || twice)
			continue;
		if (i == at)
			msel = m;
		list[m++] = got[i];
	}
	if (m < 2)
		return false;
	if (ui_st.scanning) {
		ui_svc_scan(false);
		ui_st.scanning = false;
	}
	if (!request(list, m, msel, false))
		return true;
	memcpy(ref, list, m * sizeof ref[0]);
	d->n = m;
	b_known = true;
	watch_on(d);
	if (gone != 0)
		toast_dropped(gone, NULL);	// by their stored numbers: a gone channel has no name
	else
		ui_toast(TR(DUAL_TOAST_ON, "Dual watch on"));
	return true;
}
#endif

// Dual watch on with the last B (the first time, or when the last B can't be watched, the next channel: B is changed
// as while it runs), or off: Quick tile 7, the Dual watch key, long SK2. With three or more slots stored, those
void ui_dual_key(void)
{
	ui_go_home();
	if (dual()->on) {
		ui_dual_stop();
		return;
	}
#if CONFIG_WATCH_SLOTS
	if (slots_start(dual(), ui_view()))
		return;
#endif
	if (b_last() && can_watch(&ref[1])) {
		ui_dual_start(&ref[1]);
	} else {
		ui_dual_ref_t here, b;
		ref_here(ui_view(), &here);
		if (b_default(&here, &b))
			ui_dual_start(&b);
		else
			ui_toast(TR(DUAL_TOAST_NO_OTHER_CHANNEL, TEXT_ALT_OPEN "No other channel to watch"
				TEXT_ALT_NEXT "No other channel"
				    TEXT_ALT_CLOSE));
	}
}

// What comes in on pane p without a caller to name: the pane's mode (AM in the air band)
static const char *signal_word(const ui_dual_pane_t *p, bool dmr)
{
	if (dmr || p->mode == RADIO_MODE_DMR)
		return TR(DUAL_VALUE_DMR_CALL, "DMR call");
	if (p->mode == RADIO_MODE_P25)
		return TR(DUAL_VALUE_P25_CALL, "P25 call");
	if (p->mode == RADIO_MODE_NXDN)
		return TR(DUAL_VALUE_NXDN_CALL, "NXDN call");
	if (p->mode == RADIO_MODE_YSF)
		return TR(DUAL_VALUE_YSF_CALL, "YSF call");
	return p->am ? TR(DUAL_VALUE_AM_SIGNAL, "AM signal") : TR(DUAL_VALUE_FM_SIGNAL, "FM signal");
}

// "Joe Smith TG 91", with "Joe Smith" as the shorter alternate (font.h): the caller's name gives way last. Without a
// DMR caller: what pane p hears ("FM signal")
static void caller_text(char *out, size_t len, const ui_dual_pane_t *p, bool dmr, uint32_t src, const char *name,
			uint32_t dst, bool group)
{
	sbuf_t b;
	sb_init(&b, out, len);
	if (!dmr || (!src && !dst)) {
		sb_str(&b, signal_word(p, dmr));
		return;
	}
	sb_str(&b, TEXT_ALT_OPEN);
	for (int alt = 0; alt < 2; alt++) {
		if (name[0])
			sb_str(&b, name);
		else
			sb_u32(&b, src, 1);
		if (alt == 0) {
			if (group) {
				sb_str(&b, " TG ");
				sb_u32(&b, dst, 1);
			} else {
				sb_str(&b, TR(DUAL_VALUE_TO_YOU, " to you"));
			}
			sb_str(&b, TEXT_ALT_NEXT);
		}
	}
	sb_str(&b, TEXT_ALT_CLOSE);
}

#if CONFIG_YSF
// "N1ABC 12km", then "N1ABC": the distance gives way first ("DATA: N0RPT" gives way to "N0RPT"). caller_buf holds
// every form of a voice call's callsign (up to 10 characters), and of a data transmission's up to 9
static void caller_ysf(char *out, size_t len, const ui_dual_rx_t *x)
{
	sbuf_t b;

	sb_init(&b, out, len);
	sb_str(&b, TEXT_ALT_OPEN);
	if (x->gps_range && strlen(x->src_name) <= (x->ysf_sub == RADIO_YSF_SUB_DATA ? 9u : RADIO_YSF_CALL_LEN)) {
		sb_ysf_callsign(&b, x->ysf_sub, x->src_name);
		sb_chr(&b, ' ');
		sb_u32(&b, (x->gps_dist_m + 500u) / 1000u, 1);
		sb_str(&b, "km" TEXT_ALT_NEXT);
	}
	sb_ysf_callsign(&b, x->ysf_sub, x->src_name);
	if (x->ysf_sub == RADIO_YSF_SUB_DATA) {	// "DATA: N0RPT", then the callsign alone
		sb_str(&b, TEXT_ALT_NEXT);
		sb_str(&b, x->src_name);
	}
	sb_str(&b, TEXT_ALT_CLOSE);
}
#endif

// A call that ended on pane i goes to the top of the list
static void call_ended(ui_dual_t *d, uint8_t i, uint32_t now)
{
	const unsigned n = sizeof d->hist / sizeof d->hist[0];
	d->last = i;
	d->last_ms = now;
	d->ended[i] = true;
	d->ended_ms[i] = now;
	strcpy(d->caller, d->pane[i].caller);
	memmove(&d->hist[1], &d->hist[0], (n - 1) * sizeof d->hist[0]);
	d->hist[0].pane = i;
	d->hist[0].ms = now;
	strcpy(d->hist[0].caller, d->pane[i].caller);
	if (d->calls < n)
		d->calls++;
}

// The watch ends without the user only when it can't go on: then the toast says where the radio is
static void watch_lost(ui_dual_t *d, const radio_view_t *v)
{
	static char msg[CODEPLUG_NAME_LEN + 24];
	ui_svc_dual(NULL, 0);
	off_ms = ui_st.now_ms;
	d->on = false;
	d->back_to = UI_DUAL_NONE;
	state_save();
	sbuf_t b;
	sb_init(&b, msg, sizeof msg);
	sb_str(&b, TR(DUAL_TOAST_OFF_ON, "Dual watch off: on "));
	if (v->vfo)
		sb_freq(&b, v->ch.rx_hz);
	else
		sb_str(&b, v->ch.name);
	ui_toast(msg);
}

// The radio isn't watching: a change to the selected channel retuned it (a quick setting), it transmitted, hotspot
// mode ended, or a menu, the debug link or a codeplug write moved it. Only the user ends the watch, so it goes on: a
// move to the other channel selects it, a move to a third makes that the selected one. False: it couldn't go on
static bool watch_again(ui_dual_t *d, const radio_view_t *v)
{
	if (v->scan != 0) {	// a zone or band scan in its place (the debug link): asked for, so it stands
		d->on = false;
		d->back_to = UI_DUAL_NONE;
		state_save();
		ui_toast(TR(DUAL_TOAST_OFF_SCANNING, "Dual watch off: scanning"));
		return false;
	}
	uint8_t t = tuned_pane(v), moved = UI_DUAL_NONE, n = slots();
	if (!was_tx && t != d->sel) {
		if (t != UI_DUAL_NONE) {
			d->sel = t;
			d->back_to = UI_DUAL_NONE;
			toast_talking(t);
		} else {
			ui_dual_ref_t old = ref[d->sel];
			ref_here(v, &ref[d->sel]);
			d->back_to = UI_DUAL_NONE;
			pane_changed(d->sel, &old);
			moved = d->sel;
		}
	}
#if CONFIG_WATCH_SLOTS
	// With three or more, a slot the radio can't watch any more leaves; the channel the radio was moved to stays
	if (MANY() && !drop_slots(d, 0, moved)) {
		watch_lost(d, v);
		return false;
	}
#else
	(void)moved;
#endif
	if (!ask(ref, slots(), d->sel, slots() < n)) {
		watch_lost(d, v);
		return false;
	}
	started_ms = ui_st.now_ms;
	state_save();
	return true;
}

#if CONFIG_ZONE_WRITE
// The zone editor moved zone indexes (zone_edit.h) or changed a zone: the references kept here follow. The panes'
// zones are mapped (find_again then finds their channels by number, starting there); the VFO key's channel is found
// again by number from its mapped zone; the last B and A, kept while the watch is off, are dropped when their zone
// was deleted or the codeplug changed, and B is then found again from the saved setting (a channel number, b_last)
static void follow_zones(const ui_dual_t *d)
{
	uint32_t to = zone_edit_shifts();
	bool changed = codeplug_serial() != serial_seen;
	if ((to == zones_seen && !changed) || zone_edit_busy())
		return;
	serial_seen = codeplug_serial();
	uint16_t out;
	for (uint8_t i = 0; i < UI_DUAL_SLOTS; i++) {
		if (!ref[i].vfo && zone_edit_map(zones_seen, to, ref[i].zone, &out) != ZONE_MAP_LOST)
			ref[i].zone = out;
		if (chan_ok[i]) {
			if (zone_edit_map(zones_seen, to, chan[i].zone, &out) != ZONE_MAP_LOST)
				chan[i].zone = out;
			chan_ok[i] = find_code(chan_num[i], chan[i].zone, &chan[i]);
		}
	}
	if (zone_edit_map(zones_seen, to, pick_zone, &out) != ZONE_MAP_LOST)
		pick_zone = out;
	zones_seen = to;
	if (!d->on) {
		b_known = false;	// b_last finds it again by its number
		a_known = false;
	}
}
#endif

#if CONFIG_WATCH_SLOTS
// Where slot s is once slot i has left the list: the ones after it move down one; i itself is gone (UI_DUAL_NONE)
static uint8_t after_drop(uint8_t s, uint8_t i)
{
	return s == UI_DUAL_NONE || s == i ? UI_DUAL_NONE : s > i ? (uint8_t)(s - 1u) : s;
}

// Slot i leaves the list (removed, or its channel is gone; the radio is asked for nothing here): the slots after it
// move down one with all they hold, and its calls leave the list. If it was the selected one, the slot before it is
// selected (the last for the first); if talk back was to go back to it, talk back ends
static void slot_drop(ui_dual_t *d, uint8_t i)
{
	uint8_t n = slots(), rest = (uint8_t)(n - 1u - i);
	memmove(&ref[i], &ref[i + 1], rest * sizeof ref[0]);
	memmove(&chan[i], &chan[i + 1], rest * sizeof chan[0]);
	memmove(&chan_ok[i], &chan_ok[i + 1], rest * sizeof chan_ok[0]);
#if CONFIG_ZONE_WRITE
	memmove(&chan_num[i], &chan_num[i + 1], rest * sizeof chan_num[0]);
#endif
	memmove(&snap[i], &snap[i + 1], rest * sizeof snap[0]);
	memmove(&refill[i], &refill[i + 1], rest * sizeof refill[0]);
	memmove(&d->pane[i], &d->pane[i + 1], rest * sizeof d->pane[0]);
	memmove(&d->ended[i], &d->ended[i + 1], rest * sizeof d->ended[0]);
	memmove(&d->ended_ms[i], &d->ended_ms[i + 1], rest * sizeof d->ended_ms[0]);
	uint8_t keep = 0;
	for (uint8_t k = 0; k < d->calls; k++) {
		uint8_t p = after_drop(d->hist[k].pane, i);
		if (p == UI_DUAL_NONE)
			continue;
		d->hist[keep] = d->hist[k];
		d->hist[keep++].pane = p;
	}
	d->calls = keep;
	d->rx = after_drop(d->rx, i);
	d->last = after_drop(d->last, i);
	d->back_to = after_drop(d->back_to, i);
	d->sel = d->sel == i ? (uint8_t)((i + n - 2u) % (n - 1u)) : after_drop(d->sel, i);
	d->n = (uint8_t)(n - 1u);
	d->both = ui_svc_receivers() > 1 && !MANY();
}

// With three or more slots: the slots in `gone` (bits) and any other the radio can't watch now (its channel not there
// or trunked, or another slot's) leave the list, with one toast naming them; slot `keep` (UI_DUAL_NONE: none) stays
// whatever it holds (the channel the user just put the radio on: the radio then refuses it, as with two). The radio
// is asked for nothing here. False, with nothing dropped: fewer than two would be left
static bool drop_slots(ui_dual_t *d, uint8_t gone, uint8_t keep)
{
	uint8_t n = slots(), left = 0;
	for (uint8_t i = 0; i < n; i++) {
		if (i != keep && (gone >> i & 1u) == 0) {
			bool twice = false;
			for (uint8_t j = 0; j < i; j++)
				twice = twice || ((gone >> j & 1u) == 0 && ref_same(&ref[j], &ref[i]));
			if (twice || !ui_svc_dual_can_watch(&ref[i]))
				gone = (uint8_t)(gone | 1u << i);
		}
		left = (uint8_t)(left + ((gone >> i & 1u) == 0));
	}
	if (left < 2)
		return false;
	if (gone == 0)
		return true;
	uint8_t first = 0;
	while ((gone >> first & 1u) == 0)
		first++;
	toast_dropped(gone, d->pane[first].name);
	for (uint8_t i = n; i-- > 0;)
		if (gone >> i & 1u)
			slot_drop(d, i);
	return true;
}

// The codeplug changed with three or more slots: each is found again by its channel number, from its zone. A slot
// whose channel is gone, can't be watched or is now another slot's is dropped (drop_slots) and the watch goes on with
// the rest. False: fewer than two are left, or the radio can't watch them: the watch ended
static bool find_slots_again(ui_dual_t *d)
{
	uint8_t n = slots(), gone = 0;
	for (uint8_t i = 0; i < n; i++)
		if (!ref[i].vfo && !find_code(d->pane[i].number, ref[i].zone, &ref[i]))
			gone = (uint8_t)(gone | 1u << i);
	if (!drop_slots(d, gone, UI_DUAL_NONE)) {
		watch_lost(d, ui_view());
		return false;
	}
	for (uint8_t i = 0; i < slots(); i++)
		pane_fill(i);
	if (!ask(ref, slots(), d->sel, true)) {
		watch_lost(d, ui_view());
		return false;
	}
	started_ms = ui_st.now_ms;
	if (slots() < n)
		state_save();
	return true;
}
#endif

// The codeplug changed (the CPS, a channel edit): the panes' channels are found again by number. False: one is gone
// and the watch ended
static bool find_again(ui_dual_t *d)
{
	cp_serial = codeplug_serial();
#if CONFIG_WATCH_SLOTS
	if (MANY())
		return find_slots_again(d);
#endif
	for (uint8_t i = 0; i < 2; i++) {
		if (ref[i].vfo)
			continue;
		ui_dual_ref_t r;
		if (!find_code(d->pane[i].number, ref[i].zone, &r) || ref_same(&r, &ref[!i])) {
			watch_lost(d, ui_view());
			return false;
		}
		ref[i] = r;
		if (snap[i].channel_number == d->pane[i].number) {	// a save compares the snapshot's place with the radio's
			snap[i].zone_index = r.zone;
			snap[i].zone_pos = r.pos;
		}
		pane_fill(i);
	}
	if (!ui_svc_dual(ref, d->sel)) {
		watch_lost(d, ui_view());
		return false;
	}
	started_ms = ui_st.now_ms;
	return true;
}

// Power on: the watch comes back as it was at power off, once the radio is on its channel (the selected one)
static bool resume_poll(ui_dual_t *d, const radio_view_t *v)
{
	if (!resume)
		return false;
	if (v->hotspot || (!v->vfo && v->zone_size == 0))
		return false;	// not on a channel yet
	resume = false;
	int32_t code = saved_pair();
	if (!(code & UI_DUAL_ON))
		return false;
#if CONFIG_WATCH_SLOTS
	if (slots_start(d, v))	// three or more slots
		return d->on;
#endif
	uint8_t sel = (code & UI_DUAL_B_SEL) ? 1 : 0;
	ui_dual_ref_t other;
	if (!find_code(code & UI_DUAL_CODE, v->zone_index, &other))
		return false;
	ref_here(v, &ref[sel]);
	ref[!sel] = other;
	if (ref_same(&ref[0], &ref[1]) || !ui_svc_dual(ref, sel))
		return false;
#if CONFIG_WATCH_SLOTS
	d->n = 2;
#endif
	d->sel = sel;
	started_ms = ui_st.now_ms;
	b_known = true;
	watch_on(d);
	ui_toast(TR(DUAL_TOAST_ON, "Dual watch on"));
	return true;
}

// The radio watches without the UI: another task (the debug link's scan dual) started it. It is the same watch as one
// started here, so Home shows it and the rules apply (only a stop asked for ends it)
static bool adopt_poll(ui_dual_t *d, const radio_view_t *v)
{
	ui_dual_ref_t r[2];
	uint8_t sel;
	if (v->scan != 3 /* SCAN_DUAL */ || ui_st.now_ms - off_ms < START_GRACE_MS)
		return false;
	if (ui_svc_dual_get(r, &sel)) {
		ref[0] = r[0];
		ref[1] = r[1];
		d->sel = sel ? 1 : 0;
#if CONFIG_WATCH_SLOTS
		d->n = 2;
	} else {
		// More slots (the debug link's scan slots)
		static ui_dual_ref_t list[UI_DUAL_SLOTS];	// static: not on the UI task's stack
		uint8_t n, at;
		if (!ui_svc_dual_slots_get(list, &n, &sel, &at) || n < 3 || n > UI_DUAL_SLOTS || sel >= n)
			return false;
		memcpy(ref, list, n * sizeof ref[0]);
		d->n = n;
		d->sel = sel;
#else
	} else {
		return false;
#endif
	}
	b_known = true;
	started_ms = ui_st.now_ms;
	watch_on(d);
	ui_toast(TR(DUAL_TOAST_ON, "Dual watch on"));
	return true;
}

// The VFO key while it runs: the selected channel becomes its own VFO and back (to the channel it was), the watch goes
// on. False: the watch is off
bool ui_dual_vfo_key(void)
{
	ui_dual_t *d = dual();
	if (!d->on)
		return false;
	uint8_t sel = d->sel;
	if (!ref[sel].vfo) {
		ui_dual_ref_t vfo;
		if (!vfo_for(sel, &vfo)) {	// more slots: two others have the VFOs; this one stays as it is
#if CONFIG_WATCH_SLOTS
			toast_no_vfo();
#endif
			return true;
		}
		if (!set_pane(sel, &vfo))
			return true;
#if CONFIG_WATCH_SLOTS
		if (NUMBERED()) {
			toast_slot(TR(DUAL_TOAST_VFO_FOR_SLOT, "VFO for slot "), sel, NULL);
			return true;
		}
#endif
		ui_toast(sel ? TR(DUAL_TOAST_B_VFO, "B: VFO") : TR(DUAL_TOAST_A_VFO, "A: VFO"));
		return true;
	}
	if (chan_ok[sel] && !taken(&chan[sel], sel)) {
		ui_dual_ref_t r = chan[sel];
		if (set_pane(sel, &r))
			ui_toast(TR(VFO_TOAST_BACK_TO_CHANNELS, "Back to channels"));
		return true;
	}
	zone_to(ui_view()->zone_index, 1);	// the first channel of the last zone that isn't the other one
	return true;
}

// Every UI tick: which panes hear a call (both at once on a radio with two receivers), the last calls and their
// panes, the watch going on after a transmission. True: redraw
// Not inlined: its frame would add to ui_task's, which is on the UI's deepest drawing path (stack-check.md)
__attribute__((noinline)) bool ui_dual_tick(const radio_view_t *v, uint32_t now)
{
	ui_dual_t *d = dual();
	// Another task (the debug link) stopped the watch or selected the other channel: asked for, as a key would be
	bool stop_asked = seen_ok && v->dual_stops != stops_seen;
	bool sel_asked = seen_ok && v->dual_sel != sel_seen;
	stops_seen = v->dual_stops;
	sel_seen = v->dual_sel;
	seen_ok = true;
#if CONFIG_ZONE_WRITE
	if (zone_edit_busy())
		return false;	// a zone write under way: the codeplug and the zone indexes are read once it is done
	follow_zones(d);
#endif
	if (!d->on)
		return resume_poll(d, v) || adopt_poll(d, v);
	if (v->hotspot)
		return false;	// the host has the radio; the watch comes back after
	if (stop_asked && v->scan != 3 /* SCAN_DUAL */) {
		stop(false);
		return true;
	}
	bool dirty = false;
	// Followed even when the watch has ended since: a channel request right after the select ends it before this tick
	if (sel_asked && v->dual_sel != d->sel && v->dual_sel < slots()) {
		d->sel = v->dual_sel;
		d->back_to = UI_DUAL_NONE;
		state_save();
		toast_talking(d->sel);
		dirty = true;
	}
	if (v->state == RS_TX)
		was_tx = true;
	if (codeplug_serial() != cp_serial && !find_again(d))
		return true;
	if (v->scan != 3 /* SCAN_DUAL */ && now - started_ms >= START_GRACE_MS && v->state != RS_TX) {
		if (!watch_again(d, v))
			return true;
		dirty = true;
	}
	if (v->state != RS_TX)
		was_tx = false;
	for (uint8_t i = 0; i < slots(); i++) {
		if (refill[i]) {
			refill[i] = false;
			pane_fill(i);
			dirty = true;
		}
	}

	// What each pane hears now: its own receiver's report (two panes), or the one receiver's on the pane it is
	// tuned to (r[0] then, r[1] the silence of the others)
	static ui_dual_rx_t r[2];	// static: not on the UI task's stack
	memset(r, 0, sizeof r);
	bool own = d->both && ui_svc_dual_rx(v, 0, &r[0]) && ui_svc_dual_rx(v, 1, &r[1]);
	uint8_t t = UI_DUAL_NONE;
	if (!own) {
		memset(r, 0, sizeof r);
		t = v->state == RS_RX ? tuned_pane(v) : UI_DUAL_NONE;
		if (t != UI_DUAL_NONE) {
			ui_dual_rx_t *x = &r[0];
			x->active = x->heard = true;
			x->rssi_dbm = v->rssi_dbm;
			x->dmr = shown_mode(&v->ch) == RADIO_MODE_DMR;	// a P25, NXDN or YSF record keeps DMR
#if CONFIG_YSF
			if (shown_mode(&v->ch) == RADIO_MODE_YSF && v->ysf.src[0]) {
				x->ysf = true;
				x->ysf_sub = radio_ysf_sub(&v->ysf);
				str_copy(x->src_name, sizeof x->src_name, v->ysf.src);
				x->gps_range = v->ysf.gps_range;
				x->gps_dist_m = v->ysf.gps_dist_m;
				x->gps_bearing = v->ysf.gps_bearing;
			}
#endif
#if CONFIG_DMR
			x->src = v->dmr.call.src;
			x->dst = v->dmr.call.dst;
			x->group = v->dmr.call.group;
			if (!x->ysf)
				strncpy(x->src_name, v->dmr.call.src_name, sizeof x->src_name - 1);
#endif
		}
	}
	uint8_t sel0 = d->sel, back0 = d->back_to;
	uint8_t heard = UI_DUAL_NONE;
	for (uint8_t i = 0; i < slots(); i++) {
		ui_dual_pane_t *p = &d->pane[i];
		const ui_dual_rx_t *x = own ? &r[i] : &r[i == t ? 0 : 1];
		if (p->rx && !x->active) {
			call_ended(d, i, now);
			if (d->talk_back && i != d->sel && v->state != RS_TX)
				talk_back(d, i, now);
		}
		if (x->active) {
#if CONFIG_YSF
			if (x->ysf)
				caller_ysf(caller_buf, sizeof caller_buf, x);
			else
#endif
				caller_text(caller_buf, sizeof caller_buf, p, x->dmr, x->src, x->src_name, x->dst, x->group);
			if (strcmp(caller_buf, p->caller) != 0) {
				strcpy(p->caller, caller_buf);
				dirty = true;
			}
#if CONFIG_BIG_CALLER
			// As caller_text and caller_ysf: a DMR caller by ID or name, a YSF voice call's callsign
			bool named = x->dmr && (x->src != 0 || x->src_name[0] != '\0');
#if CONFIG_YSF
			if (x->ysf)
				named = x->src_name[0] != '\0' && x->ysf_sub != RADIO_YSF_SUB_DATA;
#endif
			if (named != p->named) {
				p->named = named;
				dirty = true;
			}
#endif
			if (x->heard || heard == UI_DUAL_NONE)
				heard = i;
		}
#if CONFIG_YSF
		bool range = x->active && x->ysf && x->gps_range;
		if (p->range != range || p->dist_m != x->gps_dist_m || p->bearing != x->gps_bearing)
			dirty = true;
		p->range = range;
		p->dist_m = x->gps_dist_m;
		p->bearing = x->gps_bearing;
#endif
		bool busy = !own && !x->active && (v->dual_busy & (1u << i)) != 0;
		if (p->rx != x->active || p->heard != x->heard || p->rssi_dbm != x->rssi_dbm || p->busy != busy)
			dirty = true;
		p->busy = busy;
		p->rx = x->active;
		p->heard = x->heard;
		p->rssi_dbm = x->rssi_dbm;
#if CONFIG_WATCH_SLOTS
		// The list: the slot's last reading, for the list Home's bars. Redrawn when its bars change; the
		// refresh once a second shows a reading going stale (ui_watch_stale)
		if (NUMBERED()) {
			int16_t lvl = 0, fl = 0;
			uint32_t age = 0;
			if (!ui_svc_dual_level(i, &lvl, &fl, &age))
				lvl = fl = 0;
			// Two receivers: the core reads no levels while each stays on its channel. A call's own strength, from
			// where the RX meter starts
			if (d->both) {
				lvl = x->active ? x->rssi_dbm : 0;
				fl = -120;
				age = 0;
			}
			if (ui_watch_bars(lvl, fl) != ui_watch_bars(p->lvl_dbm, p->floor_dbm))
				dirty = true;
			p->lvl_dbm = lvl;
			p->floor_dbm = fl;
			p->age_ms = age;
		}
#endif
	}
	if (heard != d->rx) {
		d->rx = heard;
		if (heard != UI_DUAL_NONE)
			strcpy(d->caller, d->pane[heard].caller);
		dirty = true;
	}
	talk_back_poll(d, v, now);
	return dirty || d->sel != sel0 || d->back_to != back0;
}

// ======================= Dual watch actions (# on Home while it runs) =======================

// Numbers fixed: with three or more slots 1 is the next slot, 2 changes the selected one and 3 removes it
#if CONFIG_WATCH_SLOTS
enum { DA_SELECT, DA_CHANGE_A, DA_CHANGE_B, DA_CALLER, DA_STOP, DA_ADD, DA_COUNT };
#else
enum { DA_SELECT, DA_CHANGE_A, DA_CHANGE_B, DA_CALLER, DA_STOP, DA_COUNT };
#endif

static uint16_t actions_count(void) { return DA_COUNT; }

// The last caller and how long ago: "Joe Smith TG 91 10s ago", "Joe Smith 10s ago", then the caller alone
static void caller_age(sbuf_t *b, const char *caller, uint32_t ms)
{
	char alt[48];
	bool more = true;
	sb_str(b, TEXT_ALT_OPEN);
	for (int level = 0; more; level++) {
		gfx_text_alt(caller, level, alt, sizeof alt, &more);
		sb_str(b, alt);
		sb_chr(b, ' ');
		sb_age_long(b, ms);
		sb_str(b, TEXT_ALT_NEXT);
		if (!more)
			sb_str(b, alt);
	}
	sb_str(b, TEXT_ALT_CLOSE);
}

static void pane_value(sbuf_t *b, uint8_t i)
{
	const ui_dual_pane_t *p = &dual()->pane[i];
	if (p->vfo) {
		sb_str(b, "VFO ");
		sb_freq(b, p->rx_hz);
	} else {
		sb_str(b, TEXT_ALT_OPEN);
		sb_u32(b, p->number, 1);
		sb_chr(b, ' ');
		sb_str(b, p->name);
		sb_str(b, TEXT_ALT_NEXT);
		sb_str(b, p->name);
#if CONFIG_WATCH_SLOTS
		// In the list the rows say "Change slot 3": the number alone last, so the label stays whole on a narrow
		// display. Only where the item's value holds all three (a 16-letter name past channel 999 doesn't)
		size_t digits = 1;
		for (uint32_t n = p->number; n >= 10u; n /= 10u)
			digits++;
		if (NUMBERED() && 2u * (digits + strlen(p->name)) + 6u <= sizeof ((ui_item_t *)0)->value) {
			sb_str(b, TEXT_ALT_NEXT);
			sb_u32(b, p->number, 1);
		}
#endif
		sb_str(b, TEXT_ALT_CLOSE);
	}
}

static void actions_item(uint16_t i, ui_item_t *it)
{
	const ui_dual_t *d = dual();
	uint8_t other = !d->sel;
	sbuf_t b, vb;
	sb_init(&b, it->label, sizeof it->label);
	sb_init(&vb, it->value, sizeof it->value);
	item_num_set(it, (uint16_t)(i + 1u));
#if CONFIG_WATCH_SLOTS
	if (NUMBERED()) {
		uint8_t next = (uint8_t)((d->sel + 1u) % slots());
		switch (i) {
		case DA_SELECT:
			if (d->back_to != UI_DUAL_NONE && d->back_to != d->sel) {	// talk back: ui_dual_rotate goes there
				sb_str(&b, TR(DUAL_ROW_BACK_TO_SLOT, "Back to slot "));
				sb_u32(&b, d->back_to + 1u, 1);
				pane_value(&vb, d->back_to);
				return;
			}
			sb_str(&b, TR(DUAL_ROW_NEXT_SLOT, "Next slot"));
			pane_value(&vb, next);
			return;
		case DA_CHANGE_B:
			if (MANY()) {
				sb_str(&b, TR(DUAL_ROW_REMOVE_SLOT, "Remove slot "));
				sb_u32(&b, d->sel + 1u, 1);
				return;
			}
			// fall through - two slots: a row to change each
		case DA_CHANGE_A: {
			uint8_t at = MANY() ? d->sel : i == DA_CHANGE_B;
			sb_str(&b, TR(DUAL_ROW_CHANGE_SLOT, "Change slot "));
			sb_u32(&b, at + 1u, 1);
			pane_value(&vb, at);
			return;
		}
		case DA_STOP:
			sb_str(&b, TR(DUAL_ROW_STOP_ON_SLOT, "Stop, stay on slot "));
			sb_u32(&b, d->sel + 1u, 1);
			return;
		default:
			break;
		}
	}
#endif
	switch (i) {
	case DA_SELECT:
		sb_str(&b, other ? TR(DUAL_ROW_TALK_ON_B, "Talk on B") : TR(DUAL_ROW_TALK_ON_A, "Talk on A"));
		pane_value(&vb, other);
		break;
	case DA_CHANGE_A:
		sb_str(&b, TR(DUAL_ROW_CHANGE_A, "Change A"));
		pane_value(&vb, 0);
		break;
	case DA_CHANGE_B:
		sb_str(&b, TR(DUAL_ROW_CHANGE_B, "Change B"));
		pane_value(&vb, 1);
		break;
	case DA_CALLER:
		sb_str(&b, TR(DUAL_ROW_CALLER, "Caller"));
		if (!d->caller[0])
			it->flags |= UI_ITEM_DIM;
		else if (d->rx != UI_DUAL_NONE)
			sb_str(&vb, d->caller);		// on the air now
		else
			caller_age(&vb, d->caller, ui_st.now_ms - d->last_ms);
		break;
	case DA_STOP:
		sb_str(&b, d->sel ? TR(DUAL_ROW_STOP_ON_B, "Stop, stay on B") :
			TR(DUAL_ROW_STOP_ON_A, "Stop, stay on A"));
		break;
#if CONFIG_WATCH_SLOTS
	case DA_ADD:
		sb_str(&b, TR(DUAL_ROW_ADD_SLOT, "Add slot"));
		if (slots() >= UI_DUAL_SLOTS)
			it->flags |= UI_ITEM_DIM;	// still picked by its number: it says why
		break;
#endif
	}
}

static void actions_select(uint16_t i, bool hold)
{
	(void)hold;
#if CONFIG_WATCH_SLOTS
	if (MANY() && (i == DA_SELECT || i == DA_CHANGE_A || i == DA_CHANGE_B)) {
		if (i == DA_CHANGE_A) {
			ui_push(SCR_DUAL_PICK, dual()->sel);	// the picker for the selected slot
			return;
		}
		ui_go_home();
		if (i == DA_SELECT)
			ui_dual_rotate(1);
		else
			ui_dual_remove_slot();
		return;
	}
#endif
	switch (i) {
	case DA_SELECT:
		ui_go_home();
		ui_dual_select(!dual()->sel);
		break;
	case DA_CHANGE_A:
	case DA_CHANGE_B:
		ui_push(SCR_DUAL_PICK, i == DA_CHANGE_B);
		break;
	case DA_CALLER:
		ui_open_caller_actions();
		break;
	case DA_STOP:
		ui_go_home();
		ui_dual_stop();
		break;
#if CONFIG_WATCH_SLOTS
	case DA_ADD:
		if (slots() >= UI_DUAL_SLOTS) {	// the list stays: Back or another row
			ui_toast(TR(DUAL_TOAST_SLOTS_FULL, TEXT_ALT_OPEN "Five slots at most: remove one first"
				    TEXT_ALT_NEXT "Five slots at most" TEXT_ALT_CLOSE));
			break;
		}
		if (ui_dual_add_slot())
			ui_go_home();
		break;
#endif
	}
}

const ui_scr_def_t ui_dual_screen = {
	.name = "dual", .flags = SF_LIST | SF_NUMBERED | SF_FIELD, .prefix = TRN(DUAL_TITLE, "Dual Watch"),
#if CONFIG_WATCH_SLOTS
	.hint = TRN(HINT_1_6_PICK_BACK, "1-6 pick  Back"),
#else
	.hint = TRN(HINT_1_5_PICK_BACK, "1-5 pick  Back"),
#endif
	.count = actions_count, .item = actions_item, .select = actions_select,
};

// ======================= The channel picker for A or B (arg: the pane) =======================
// Raw row 0 is the zone (OK: another zone or the VFO), then the zone's channels. Digits filter by number and name

// The zone as pick_raw_count read it. The list asks for the count before every pass of labels, so a pass reads the
// zone once, not once a row
static zone_t pick_z;
static bool pick_z_ok;

static uint16_t pick_raw_count(void)
{
	pick_z_ok = codeplug_zone(pick_zone, &pick_z);
	return (uint16_t)(1u + (pick_z_ok ? pick_z.count : 0u));
}

static bool pick_raw_label(uint16_t raw, char *buf, uint8_t len)
{
	const zone_t *pz = &pick_z;
	char name[CODEPLUG_NAME_LEN + 1];
	sbuf_t b;
	sb_init(&b, buf, len);
	if (raw == 0) {
		sb_str(&b, TR(WORD_ZONE, "Zone"));
		return true;
	}
	if (!pick_z_ok || raw - 1u >= pz->count || !codeplug_channel_name(pz->channels[raw - 1u], name))
		return false;
	sb_u32(&b, pz->channels[raw - 1u], 1);
	sb_chr(&b, ' ');
	sb_str(&b, name);
	return true;
}

static void pick_enter(void)
{
	uint8_t pane = (uint8_t)ui_frame()->arg;
	const ui_dual_ref_t *r = &ref[pane];
	bool have = dual()->on || (pane == 1 && b_last());
	pick_zone = have && !r->vfo ? r->zone : ui_view()->zone_index;
	ui_filter_reset();
	// Focus the pane's channel, else the first channel after the zone row
	ui_frame()->focus = ui_filter_count() > 1 ? 1 : 0;
	for (uint16_t i = 0; have && !r->vfo && i < ui_filter_count(); i++)
		if (ui_filter_raw(i) == r->pos + 1u)
			ui_frame()->focus = i;
}

static void pick_item(uint16_t i, ui_item_t *it)
{
	uint16_t raw = ui_filter_raw(i);
	uint8_t pane = (uint8_t)ui_frame()->arg;
	const ui_dual_t *d = dual();
	sbuf_t b;
	// Read again: a zone edit elsewhere may have moved pick_zone since the list's last pass (and pick_raw_label below
	// then reads this copy)
	pick_z_ok = codeplug_zone(pick_zone, &pick_z);
	if (raw == 0) {
		pick_raw_label(0, it->label, sizeof it->label);
		if (pick_z_ok) {
			sb_init(&b, it->value, sizeof it->value);
			sb_str(&b, pick_z.name);
		}
		return;
	}
	if (!pick_z_ok || raw - 1u >= pick_z.count || !codeplug_channel(pick_z.channels[raw - 1u], &ui_tmp_ch))
		return;
	pick_raw_label(raw, it->label, sizeof it->label);
	sb_init(&b, it->value, sizeof it->value);
	ui_dual_ref_t r = { false, pick_zone, (uint16_t)(raw - 1u) };
	// Another slot's channel can't be picked for this pane: named so, by the slot's letter or number (when the
	// watch starts, A is the channel on view)
	uint8_t owner = UI_DUAL_NONE;
	if (d->on) {
		for (uint8_t j = 0; j < slots(); j++)
			if (j != pane && ref_same(&r, &ref[j]))
				owner = j;
	} else {
		ui_dual_ref_t here;
		ref_here(ui_view(), &here);
		if (ref_same(&r, &here))
			owner = 0;
	}
	if (owner != UI_DUAL_NONE) {
		if (d->on ? NUMBERED() : COMPACT())
			sb_u32(&b, owner + 1u, 1);
		else
			sb_str(&b, owner ? "B" : "A");
		it->flags |= UI_ITEM_DIM;
		return;
	}
	// "146.940 FM", else "146.940": the channel's name gives way last
	sb_str(&b, TEXT_ALT_OPEN);
	sb_freq(&b, ui_tmp_ch.rx_hz);
	sb_chr(&b, ' ');
	uint8_t mode = shown_mode(&ui_tmp_ch);
	sb_str(&b, mode == RADIO_MODE_FM && radio_am_channel(&ui_tmp_ch) ? "AM" : ui_mode_name(mode));
	sb_str(&b, TEXT_ALT_NEXT);
	sb_freq(&b, ui_tmp_ch.rx_hz);
	sb_str(&b, TEXT_ALT_CLOSE);
	if (d->on && ref_same(&r, &ref[pane]))
		it->flags |= UI_ITEM_TEMP;	// the pane's channel now
}

static void pick_select(uint16_t i, bool hold)
{
	(void)hold;
	uint16_t raw = ui_filter_raw(i);
	uint8_t pane = (uint8_t)ui_frame()->arg;
	if (raw == 0) {
		ui_push(SCR_DUAL_ZONE, pane);
		return;
	}
	ui_dual_ref_t r = { false, pick_zone, (uint16_t)(raw - 1u) };
	ui_go_home();
	set_pane(pane, &r);
}

// The pane's letter or number, as Home tags it; before a start a letter, or with Compact dual watch on a number
static const char *pane_tag(uint8_t pane)
{
	return dual()->on || COMPACT() ? ui_dual_tag(dual(), pane) : pane ? "B" : "A";
}

static const char *pick_title(void)
{
	return pane_tag((uint8_t)ui_frame()->arg);
}

const ui_scr_def_t ui_dual_pick_screen = {
	.name = "dual_pick", .flags = SF_LIST | SF_FILTER | SF_FIELD, .prefix = TRN(DUAL_TITLE_WATCH_ON, "Watch on"),
	.hint = TRN(DUAL_HINT_PICK, TEXT_ALT_OPEN "OK watch  0-9 find  Back"
		TEXT_ALT_NEXT "OK watch  Back" TEXT_ALT_CLOSE),
	.count = ui_filter_count, .item = pick_item, .select = pick_select, .title = pick_title,
	.enter = pick_enter,
	.filter = &(const ui_filter_def_t){ .raw_count = pick_raw_count, .raw_label = pick_raw_label },
};

// ======================= The zone for the picker, or the VFO =======================

static uint16_t zone_count(void) { return (uint16_t)(1u + codeplug_zone_count()); }

static void zone_item(uint16_t i, ui_item_t *it)
{
	if (i == 0) {
		strcpy(it->label, "VFO");
		ui_dual_ref_t vfo;
		if (!vfo_for((uint8_t)ui_frame()->arg, &vfo))
			it->flags |= UI_ITEM_DIM;	// both are other slots': picked, it says so
		else if (ui_svc_vfo_get((uint8_t)vfo.pos, &ui_tmp_ch)) {
			sbuf_t b;
			sb_init(&b, it->value, sizeof it->value);
			sb_freq(&b, ui_tmp_ch.rx_hz);
		}
		return;
	}
	if (!codeplug_zone((uint16_t)(i - 1u), z))
		return;
	strcpy(it->label, z->name);
	if (i - 1u == pick_zone)
		it->flags |= UI_ITEM_TEMP;
}

static void zone_enter(void)
{
	ui_frame()->focus = (uint16_t)(pick_zone + 1u);
}

static void zone_select(uint16_t i, bool hold)
{
	(void)hold;
	uint8_t pane = (uint8_t)ui_frame()->arg;
	if (i == 0) {
		ui_dual_ref_t r;
		if (!vfo_for(pane, &r)) {
#if CONFIG_WATCH_SLOTS
			toast_no_vfo();
#endif
			return;
		}
		ui_go_home();
		set_pane(pane, &r);
		return;
	}
	pick_zone = (uint16_t)(i - 1u);
	ui_pop();	// back to the picker, now on that zone
	ui_filter_reset();
	ui_frame()->focus = ui_filter_count() > 1 ? 1 : 0;
	ui_frame()->top = 0;
}

static const char *zone_title(void)
{
	return pane_tag((uint8_t)ui_frame()->arg);
}

const ui_scr_def_t ui_dual_zone_screen = {
	.name = "dual_zone", .flags = SF_LIST | SF_FIELD, .prefix = TRN(DUAL_TITLE_ZONE_FOR, "Zone for"),
	.hint = TRN(HINT_OK_PICK_BACK, "OK pick  Back"), .count = zone_count, .item = zone_item, .select = zone_select,
	.enter = zone_enter,
	.title = zone_title,
};
#endif
