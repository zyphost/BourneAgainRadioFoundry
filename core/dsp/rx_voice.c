// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
#include "dsp/rx_voice.h"
#include "hal_audio.h"

#define LOAD(x)		__atomic_load_n(&(x), __ATOMIC_ACQUIRE)
#define STORE(x, v)	__atomic_store_n(&(x), (v), __ATOMIC_RELEASE)

#if CONFIG_VOICE_EQ
static uint8_t eq_now;
#endif
#if CONFIG_RX_AGC
static uint8_t level_now;
#endif

void rx_voice_configure(uint8_t leveling, uint8_t eq)
{
#if CONFIG_RX_AGC
	rx_agc_configure(leveling);
	STORE(level_now, leveling < RX_AGC_TARGETS ? leveling : 0);
#else
	(void)leveling;
#endif
#if CONFIG_VOICE_EQ
	STORE(eq_now, eq < VOICE_EQ_PRESETS ? eq : 0);
#else
	(void)eq;
#endif
}

void rx_voice_begin(rx_voice_t *v, rx_agc_mode_t mode, uint32_t source, uint16_t scope)
{
#if CONFIG_RX_AGC
	rx_agc_begin(&v->agc, mode, source, scope);
#else
	(void)v; (void)mode; (void)source; (void)scope;
#endif
}

void rx_voice_identify(rx_voice_t *v, uint32_t source, uint16_t scope)
{
#if CONFIG_RX_AGC
	rx_agc_identify(&v->agc, source, scope);
#else
	(void)v; (void)source; (void)scope;
#endif
}

void rx_voice_end(rx_voice_t *v)
{
#if CONFIG_RX_AGC
	rx_agc_end(&v->agc);
#else
	(void)v;
#endif
}

// The limiter's set gain for a block: the board gain, and with an EQ preset other than Flat the EQ's 6 dB given back,
// plus the preset's make-up on a block not leveled. Leveled, the 6 dB still comes back: the leveler measured the block
// as it plays after that (rx_agc_process's halved), so the leveling level alone sets the loudness
static uint16_t set_gain(uint16_t board_q8, uint8_t preset, bool leveled)
{
	uint32_t set = board_q8;
#if CONFIG_VOICE_EQ
	if (preset != 0) {
		// Saturate rather than wrap. The board gain is floored at unity: the limiter changes nothing at or under
		// unity, so Flat plays such a gain as unity, and the preset must sit at the same level relative to Flat
		if (set < MICLIMIT_UNITY) {
			set = MICLIMIT_UNITY;
		}
		set *= 2u;
		if (!leveled) {
			set = set * miclimit_db_q8(voice_eq_makeup_db(preset)) / MICLIMIT_UNITY;
		}
		if (set > 0xFFFFu) {
			set = 0xFFFFu;
		}
	}
#else
	(void)preset;
	(void)leveled;
#endif
	return (uint16_t)set;
}

void rx_voice_play(rx_voice_t *v, uint16_t board_q8, bool playing, bool learn, int16_t *pcm)
{
	uint8_t preset = 0;
#if CONFIG_VOICE_EQ
	preset = LOAD(eq_now);
	if (!playing) {
		v->eq_in_use = 0xFF;	// the next played block starts the filters clean
	} else {
		if (preset != v->eq_in_use) {
			voice_eq_reset(&v->eq, preset);
			v->eq_in_use = preset;
		}
		voice_eq_block(&v->eq, pcm, AUDIO_BLOCK_SAMPLES);
	}
#endif
#if CONFIG_RX_AGC
	// The make-up is dropped only when the leveler really leveled: a call never begun, or already ended, plays
	// unleveled. level_now only spares the leveler's work while Off; the choice the leveler read itself decides, as
	// rx_agc_configure publishes it before level_now and a block can fall between the two stores
	bool leveled = false;
	if (playing && LOAD(level_now) != 0 && v->agc.started) {
		rx_agc_process(&v->agc, pcm, learn, preset != 0);	// a preset other than Flat halved the block
		leveled = v->agc.choice != 0;
	}
#else
	(void)learn;
	bool leveled = false;
#endif
	miclimit_play_block(&v->lim, set_gain(board_q8, preset, leveled), playing, pcm, AUDIO_BLOCK_SAMPLES);
}

void rx_voice_reset(rx_voice_t *v, uint16_t board_q8)
{
	uint8_t preset = 0;
#if CONFIG_VOICE_EQ
	preset = LOAD(eq_now);
	v->eq_in_use = 0xFF;
#endif
	miclimit_reset(&v->lim, set_gain(board_q8, preset, false));
}

uint32_t rx_voice_callsign_id(const char *cs)
{
	uint32_t n = 0, h = 2166136261u;
	while (cs[n] != '\0') {
		n++;
	}
	while (n > 0 && cs[n - 1] == ' ') {
		n--;
	}
	if (n == 0) {
		return 0;
	}
	for (uint32_t i = 0; i < n; i++) {
		h = (h ^ (uint8_t)cs[i]) * 16777619u;
	}
	return h ? h : 1u;
}
