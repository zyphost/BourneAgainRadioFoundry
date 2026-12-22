// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// The YSF hotspot's engine (see hotspotYsf.h; docs/spec/mmdvm-protocol.md 2.15)
#if CONFIG_HOTSPOT_YSF	// the whole file

#include <string.h>
#include "hotspot/hotspotYsf.h"
#include "hotspot/mmdvm.h"

typedef struct {
	uint8_t frame[YSF_FRAME_BYTES];
	uint8_t fi;		// its FICH's, YSF_FI_COMMS if that didn't decode
} slot_t;

typedef struct {
	uint8_t frame[YSF_FRAME_BYTES];
	int16_t rssi_dbm;
	bool lost;		// no frame: the receiver lost the call here
} up_slot_t;

static struct {
	const hotspot_radio_ops_t *radio;
	hotspot_send_fn send;

	// The queue. head and tail count frames since init: head is the producer's, tail the consumer's while a key
	// request is outstanding and the host link task's otherwise
	slot_t queue[HS_YSF_QUEUE];
	uint32_t head, tail;

	// The way up: head is the air provider's, tail the host link task's
	up_slot_t up[HS_YSF_UP_FRAMES];
	uint32_t up_head, up_tail;
	// A loss that found the ring full. The provider sets it and adds nothing while it is set, the host link task
	// clears it once it has drained the ring, so the loss keeps its place
	bool lost_pending;

	// Host link task
	bool keyed;		// ysf_key called, its tx_done not yet acted on
	bool follow;		// a call waited behind the last one's terminator: key without waiting for more
	bool skip;		// dropping the rest of a call, up to its terminator or the next call's header
	bool tx_overflow;
	uint32_t abort_head;	// with abort: where the queue's dropped frames end
	uint32_t last_ms;	// the last frame queued, or dropped as the rest of a call
	ysf_fec_work_t work;
	bool receiving;
	uint32_t heard_ms;	// the poll that sent up the call's last frame
	bool uplink;
	uint32_t overflow_seen;	// up_overflow as of the last hotspot_ysf_rx_overflow()
	char last_cs[YSF_CS_LEN + 1];
	bool last_from_net;
	uint8_t space_shown;	// what hotspot_ysf_space() last answered, for readers in other tasks

	// Set by one side for the other
	volatile bool abort;	// host link: end the transmission
	volatile bool done;	// radio task: tx_done came
	volatile bool done_sent;

	// The consumer's, one transmission's; reset before ysf_key
	bool preamble;		// still to send
	bool ended;
	bool term_sent;
	bool timed_out;
	unsigned frames;
	unsigned idles;		// in a row

	hotspot_ysf_stats_t stats;
} hs;

static uint32_t queued(void)
{
	return __atomic_load_n(&hs.head, __ATOMIC_ACQUIRE) - __atomic_load_n(&hs.tail, __ATOMIC_ACQUIRE);
}

// Host link task, with no key request outstanding (or the consumer done with the queue)
static void drop_to(uint32_t head)
{
	if ((int32_t)(head - hs.tail) > 0)
		__atomic_store_n(&hs.tail, head, __ATOMIC_RELEASE);
}

static bool term_queued(void)
{
	for (uint32_t i = __atomic_load_n(&hs.tail, __ATOMIC_ACQUIRE); i != hs.head; i++)
		if (hs.queue[i % HS_YSF_QUEUE].fi == YSF_FI_TERM)
			return true;
	return false;
}

// Drop the call at the front of the queue. What hasn't arrived of it yet is dropped as it comes in. A header or
// HS_YSF_STALE_MS without a frame ends the drop too, so a lost terminator doesn't take the next call with it
static void drop_call(void)
{
	uint32_t i = hs.tail;

	hs.skip = true;
	while (i != hs.head && hs.skip) {
		uint8_t fi = hs.queue[i % HS_YSF_QUEUE].fi;

		// with nothing pulled yet, a header at the front is the dropped call's own
		if (fi == YSF_FI_HEADER && (hs.frames || i != hs.tail)) {
			hs.skip = false;
		} else {
			hs.skip = fi != YSF_FI_TERM;
			i++;
		}
	}
	drop_to(i);
}

// Act on tx_done
static void reap(void)
{
	if (!hs.keyed || !__atomic_load_n(&hs.done, __ATOMIC_ACQUIRE))
		return;
	hs.keyed = false;
	if (hs.abort) {
		drop_to(hs.abort_head);		// frames that came after the abort are a new call's
	} else if (!hs.done_sent) {
		hs.stats.tx_refused++;
		if (!hs.term_sent)
			drop_call();
	} else if (hs.timed_out) {
		drop_call();
	} else if (hs.term_sent) {
		hs.follow = queued() > 0;
	}
}

// The session, the mode or the frequency changed: nothing queued goes out
static void drop_all(void)
{
	reap();
	hs.follow = false;
	hs.skip = false;
	if (!hs.keyed) {
		drop_to(hs.head);
		return;
	}
	// The consumer still has the queue: it ends the transmission, and tx_done drops up to here
	hs.abort_head = hs.head;
	if (!hs.abort) {
		__atomic_store_n(&hs.abort, true, __ATOMIC_RELEASE);
		hs.radio->ysf_abort();
	}
}

static bool ready(void)
{
	return hs.radio && hs.radio->ysf_ready && hs.radio->ysf_ready();
}

// A header's source callsign, "" if its CSD1 doesn't decode
static void note_call(const uint8_t *frame, bool from_net)
{
	uint8_t csd[YSF_CSD_BYTES];
	unsigned n = 0;

	if (ysf_csd_get(frame, NULL, 0, &hs.work, csd) >= 0) {
		for (unsigned i = 0; i < YSF_CS_LEN; i++) {
			uint8_t c = csd[YSF_CS_LEN + i];	// the destination comes first

			hs.last_cs[i] = (c >= 0x20 && c < 0x7F) ? (char)c : ' ';
			if (hs.last_cs[i] != ' ')
				n = i + 1;
		}
	}
	hs.last_cs[n] = '\0';
	hs.last_from_net = from_net;
}

static void send_up(const up_slot_t *s)
{
	uint8_t p[1 + YSF_FRAME_BYTES + 2], raw;
	ysf_fich_t f;

	hs.receiving = true;
	if (ysf_fich_get(s->frame, NULL, &hs.work, &f) >= 0 && f.fi == YSF_FI_HEADER)
		note_call(s->frame, false);
	if (!hs.uplink)
		return;
	p[0] = 0x01;
	memcpy(p + 1, s->frame, YSF_FRAME_BYTES);
	p[1 + YSF_FRAME_BYTES] = 0;
	p[2 + YSF_FRAME_BYTES] = hotspot_rssi_byte(s->rssi_dbm, &raw) ? raw : 0;
	hs.send(MMDVM_YSF_DATA, p, sizeof(p));
	hs.stats.rf_frames_up++;
}

// The call being heard is over
static void close_call(void)
{
	if (hs.receiving && hs.uplink) {
		hs.send(MMDVM_YSF_LOST, NULL, 0);
		hs.stats.rf_lost++;
	}
	hs.receiving = false;
}

static void drain_up(uint32_t now_ms)
{
	// read before the ring: all that is in it then came before the loss
	bool lost = __atomic_load_n(&hs.lost_pending, __ATOMIC_ACQUIRE);

	while (hs.up_tail != __atomic_load_n(&hs.up_head, __ATOMIC_ACQUIRE)) {
		const up_slot_t *s = &hs.up[hs.up_tail % HS_YSF_UP_FRAMES];

		if (s->lost) {
			close_call();
		} else {
			send_up(s);
			hs.heard_ms = now_ms;
		}
		__atomic_store_n(&hs.up_tail, hs.up_tail + 1, __ATOMIC_RELEASE);
	}
	if (lost) {
		close_call();
		__atomic_store_n(&hs.lost_pending, false, __ATOMIC_RELEASE);
	}
	// A call can end without the framer's loss: the session closed for a CW ID or opened again after a refused key,
	// the framer reset at a retune. Closed here as the loss would close it, or the space stays 0 and no call keys.
	// The time is the drain's, not the frame's: the provider's clock is not this one, and the drain runs every poll
	if (hs.receiving && now_ms - hs.heard_ms >= HS_YSF_STALE_MS)
		close_call();
}

// What is in the ring belongs to no call any more
static void drop_up(void)
{
	__atomic_store_n(&hs.up_tail, __atomic_load_n(&hs.up_head, __ATOMIC_ACQUIRE), __ATOMIC_RELEASE);
	__atomic_store_n(&hs.lost_pending, false, __ATOMIC_RELEASE);
	hs.receiving = false;
}

void hotspot_ysf_init(const hotspot_radio_ops_t *radio, hotspot_send_fn send)
{
	memset(&hs, 0, sizeof(hs));
	hs.radio = radio;
	hs.send = send;
	hs.uplink = true;
}

void hotspot_ysf_begin(void)
{
	drop_all();
	drop_up();
	hs.tx_overflow = false;
	hs.overflow_seen = hs.stats.up_overflow;
	hs.space_shown = 0;	// nothing given in this session yet
}

void hotspot_ysf_end(bool lost)
{
	if (lost)
		close_call();
	drop_all();
	drop_up();
}

void hotspot_ysf_idle(void)
{
	drop_all();
}

void hotspot_ysf_retune(void)
{
	close_call();		// the host has no RF watchdog
	drop_up();
	drop_all();
}

uint8_t hotspot_ysf_net_frame(const uint8_t frame[YSF_FRAME_BYTES], uint32_t now_ms)
{
	ysf_fich_t f;
	uint8_t fi = YSF_FI_COMMS;	// what a frame with a bad FICH counts as
	slot_t *s;

	if (ysf_fich_get(frame, NULL, &hs.work, &f) >= 0)
		fi = f.fi;
	// the dropped call has gone quiet: this one is another, header or not
	if (hs.skip && now_ms - hs.last_ms >= HS_YSF_STALE_MS)
		hs.skip = false;
	if (hs.skip) {
		hs.last_ms = now_ms;
		hs.skip = fi != YSF_FI_TERM && fi != YSF_FI_HEADER;
		if (fi != YSF_FI_HEADER)
			return 0;
	}
	if (hs.receiving) {
		hs.stats.rx_drops++;
		return 0;
	}
	if (queued() >= HS_YSF_QUEUE) {
		hs.tx_overflow = true;
		hs.stats.net_full++;
		return MMDVM_NAK_FULL;
	}
	s = &hs.queue[hs.head % HS_YSF_QUEUE];
	memcpy(s->frame, frame, YSF_FRAME_BYTES);
	s->fi = fi;
	__atomic_store_n(&hs.head, hs.head + 1, __ATOMIC_RELEASE);
	hs.last_ms = now_ms;
	hs.stats.net_frames++;
	if (fi == YSF_FI_HEADER) {
		hs.stats.net_calls++;
		note_call(frame, true);
	}
	return 0;
}

uint8_t hotspot_ysf_space(void)
{
	uint32_t used = queued() + HS_YSF_MARGIN;
	uint8_t space = 0;

	if (ready() && !hs.receiving && used < HS_YSF_QUEUE)
		space = (uint8_t)(HS_YSF_QUEUE - used);
	__atomic_store_n(&hs.space_shown, space, __ATOMIC_RELAXED);
	return space;
}

uint8_t hotspot_ysf_space_shown(void)
{
	return __atomic_load_n(&hs.space_shown, __ATOMIC_RELAXED);
}

bool hotspot_ysf_transmitting(void)
{
	return hs.keyed || queued() > 0;
}

void hotspot_ysf_poll(uint32_t now_ms)
{
	uint32_t n;

	drain_up(now_ms);
	reap();
	if (hs.keyed)
		return;
	n = queued();
	if (!n) {
		hs.follow = false;
		return;
	}
	if (ready() && !hs.receiving && (hs.follow || n >= HS_YSF_KEY_FRAMES || term_queued())) {
		hs.follow = false;
		hs.abort = false;
		hs.done = false;
		hs.preamble = true;
		hs.ended = false;
		hs.term_sent = false;
		hs.timed_out = false;
		hs.frames = 0;
		hs.idles = 0;
		hs.keyed = true;
		hs.stats.tx_keys++;
		hs.radio->ysf_key();
	} else if (now_ms - hs.last_ms >= HS_YSF_STALE_MS) {
		hs.stats.stale_drops += n;
		hs.follow = false;
		drop_to(hs.head);
	}
}

bool hotspot_ysf_tx_overflow(void)
{
	bool v = hs.tx_overflow;

	hs.tx_overflow = false;
	return v;
}

void hotspot_ysf_get_stats(hotspot_ysf_stats_t *s)
{
	*s = hs.stats;
}

bool hotspot_ysf_receiving(void)
{
	return hs.receiving;
}

bool hotspot_ysf_rx_overflow(void)
{
	uint32_t n = hs.stats.up_overflow;
	bool v = n != hs.overflow_seen;

	hs.overflow_seen = n;
	return v;
}

void hotspot_ysf_set_uplink(bool on)
{
	hs.uplink = on;
}

void hotspot_ysf_last_call(char out[YSF_CS_LEN + 1], bool *from_net)
{
	memcpy(out, hs.last_cs, sizeof(hs.last_cs));
	*from_net = hs.last_from_net;
}

static hs_ysf_tx_t tx_end(void)
{
	hs.ended = true;
	return HS_YSF_TX_END;
}

static hs_ysf_tx_t tx_idle(uint8_t frame[YSF_FRAME_BYTES])
{
	memset(frame, HS_YSF_IDLE_BYTE, YSF_FRAME_BYTES);
	return HS_YSF_TX_IDLE;
}

hs_ysf_tx_t hotspot_ysf_air_tx_next(uint8_t frame[YSF_FRAME_BYTES])
{
	const slot_t *s;

	if (hs.ended || __atomic_load_n(&hs.abort, __ATOMIC_ACQUIRE))
		return tx_end();
	if (hs.preamble) {
		hs.preamble = false;
		return tx_idle(frame);
	}
	if (hs.term_sent)
		return tx_end();
	if (hs.frames >= HS_YSF_TX_MAX_FRAMES) {
		hs.timed_out = true;
		hs.stats.tx_timeouts++;
		return tx_end();
	}
	if (!queued()) {
		if (++hs.idles < HS_YSF_GAP_FRAMES)
			return tx_idle(frame);
		hs.stats.tx_gaps++;
		return tx_end();
	}
	if (hs.idles) {			// a gap the carrier stayed up through
		hs.idles = 0;
		hs.stats.tx_gaps++;
	}
	s = &hs.queue[hs.tail % HS_YSF_QUEUE];
	memcpy(frame, s->frame, YSF_FRAME_BYTES);
	hs.term_sent = s->fi == YSF_FI_TERM;
	hs.frames++;
	__atomic_store_n(&hs.tail, hs.tail + 1, __ATOMIC_RELEASE);
	return HS_YSF_TX_FRAME;
}

void hotspot_ysf_air_tx_done(bool sent)
{
	hs.done_sent = sent;
	__atomic_store_n(&hs.done, true, __ATOMIC_RELEASE);
}

// The provider's end of the way up: the next free slot, or NULL
static up_slot_t *up_free(void)
{
	if (__atomic_load_n(&hs.lost_pending, __ATOMIC_ACQUIRE) ||
	    hs.up_head - __atomic_load_n(&hs.up_tail, __ATOMIC_ACQUIRE) >= HS_YSF_UP_FRAMES)
		return NULL;
	return &hs.up[hs.up_head % HS_YSF_UP_FRAMES];
}

static void up_push(void)
{
	__atomic_store_n(&hs.up_head, hs.up_head + 1, __ATOMIC_RELEASE);
}

void hotspot_ysf_air_rx(const uint8_t hard[YSF_FRAME_BYTES], int16_t rssi_dbm)
{
	up_slot_t *s = up_free();

	if (!s) {
		hs.stats.up_overflow++;
		return;
	}
	memcpy(s->frame, hard, YSF_FRAME_BYTES);
	s->rssi_dbm = rssi_dbm;
	s->lost = false;
	up_push();
}

void hotspot_ysf_air_lost(void)
{
	up_slot_t *s = up_free();

	if (!s) {
		__atomic_store_n(&hs.lost_pending, true, __ATOMIC_RELEASE);
		return;
	}
	s->lost = true;
	up_push();
}

#endif
