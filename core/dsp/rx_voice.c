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

void rx_voice_play(rx_voice_t *v, uint16_t board_q8, bool playing, bool learn, int16_t *pcm)
{
	uint32_t set = board_q8;
#if CONFIG_VOICE_EQ
	uint8_t preset = LOAD(eq_now);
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
	bool leveled = LOAD(level_now) != 0;
	if (playing && leveled && v->agc.started) {
		rx_agc_process(&v->agc, pcm, learn);
	}
#else
	(void)learn;
	bool leveled = false;
#endif
#if CONFIG_VOICE_EQ
	if (!leveled && preset != 0) {
		// Give back the EQ's 6 dB (x2) and add the preset's make-up; saturate rather than wrap
		set = set * 2u * miclimit_db_q8(voice_eq_makeup_db(preset)) / MICLIMIT_UNITY;
		if (set > 0xFFFFu) {
			set = 0xFFFFu;
		}
	}
#else
	(void)leveled;
#endif
	miclimit_play_block(&v->lim, (uint16_t)set, playing, pcm, AUDIO_BLOCK_SAMPLES);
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
