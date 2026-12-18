// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// The receive voice chain every digital voice engine shares, run on one decoded 160-sample block at 8 kHz:
//
//   decoded voice -> EQ (-6 dB, filters) -> leveling -> peak limiter (set gain) -> local sounds mixed in
//
// Why this order: the leveler measures what will play, so the EQ comes first, and its high-pass keeps hum and rumble
// out of the measurement. The limiter is last because the EQ and the leveler can both lift a peak. With its set gain
// over unity it keeps the block under MICLIMIT_CEILING whatever they did. At or under unity it changes nothing: a
// leveled block then stays under the leveler's own peak ceiling (about -1 dBFS), and with leveling Off and Flat the
// decoded block plays as it comes, as before this chain existed.
//
// Set gain: the board gain. With a preset other than Flat, that gain (at least unity) x 2, giving back the EQ's -6 dB
// pre-scale, and with leveling Off x the preset's make-up too. With Flat it is the board gain alone, so Off and Flat
// sound and measure as before this chain existed. Leveled there is no make-up: the leveler brings the block to its
// target, so the leveling level sets the loudness and the preset only the tone. The leveler is told the block was
// halved (rx_agc_process), so it measures the voice as it plays after the x 2 and reaches as far with every preset.
//
// Allocation free, and no RTOS or settings calls: it runs in the audio callback. The two choices are published as
// single bytes the audio task reads once per block; the leveling choice the leveler read for a block also decides
// that block's set gain, so a change published mid-block can't split the two.
#ifndef RX_VOICE_H
#define RX_VOICE_H

#include <stdbool.h>
#include <stdint.h>

#include "config.h"
#include "dsp/miclimit.h"
#include "dsp/rx_agc.h"
#include "dsp/voice_eq.h"

typedef struct {
#if CONFIG_VOICE_EQ
	voice_eq_t eq;
	uint8_t eq_in_use;	// the preset eq was reset to; a published change resets it again
#endif
#if CONFIG_RX_AGC
	rx_agc_t agc;
#endif
	miclimit_t lim;
} rx_voice_t;

// Any task: publish the leveling choice (0..4 Off, Quiet, Normal, Loud, Very loud) and the EQ preset (0..4 Flat,
// Clean, Mid, Boost, Max). Out of range: 0.
void rx_voice_configure(uint8_t leveling, uint8_t eq);

// Audio task. A call starts at its first played frame; the leveler learns that caller's level. No-ops without
// CONFIG_RX_AGC.
void rx_voice_begin(rx_voice_t *v, rx_agc_mode_t mode, uint32_t source, uint16_t scope);
void rx_voice_identify(rx_voice_t *v, uint32_t source, uint16_t scope);
void rx_voice_end(rx_voice_t *v);

// Audio task: one AUDIO_BLOCK_SAMPLES block, in place. learn is false for a concealed block (gain applies, nothing is
// learned). Leveling runs only for a call begun with rx_voice_begin. Not playing: the EQ state starts over.
void rx_voice_play(rx_voice_t *v, uint16_t board_q8, bool playing, bool learn, int16_t *pcm);

// The chain as after a block not played: the EQ starts over and the limiter at the set gain the next block computes.
// For the task that installs the audio callback, before it runs: a stream's first block can be one that plays (a call
// queued before the start), and the chain must not start from where the last stream left it, or zeroed
void rx_voice_reset(rx_voice_t *v, uint16_t board_q8);

// A stable nonzero id for a callsign (FNV-1a 32, trailing spaces ignored) to tell callers apart; 0 for an empty name
uint32_t rx_voice_callsign_id(const char *cs);

#endif
