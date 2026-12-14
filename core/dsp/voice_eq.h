// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Voice EQ for decoded digital voice: five presets (Flat, Clean, Mid, Boost, Max), each up to three biquads at 8 kHz
// (a high-pass, a peak, a high shelf cut), run on a block of PCM in place.
//
// Why the block is halved first: Boost and Max lift the mid band by up to 14 dB, and a loud sample times that gain
// wraps in 16 bits. Taking the block down 6 dB before the filters leaves the room; the limiter's set gain gives the
// 6 dB back, plus voice_eq_makeup_db() for the preset's own loudness loss from the high-pass and shelf.
// The result is saturated to 16 bits, never wrapped.
//
// Pure DSP and allocation free: the voice chain calls it on its own blocks (docs/spec/radio-features.md).
#ifndef VOICE_EQ_H
#define VOICE_EQ_H

#include <stdint.h>

#define VOICE_EQ_PRESETS	5	// 0 Flat (bypass), 1 Clean, 2 Mid, 3 Boost, 4 Max

typedef struct {
	int32_t x1[3], x2[3], y1[3], y2[3];	// Direct Form I history of each stage
	uint8_t preset;
} voice_eq_t;

// Clears the state and sets the preset (out of range: 0, Flat)
void voice_eq_reset(voice_eq_t *e, uint8_t preset);
// Filters n samples in place. Flat leaves them untouched; the others come out 6 dB down (see above)
void voice_eq_block(voice_eq_t *e, int16_t *pcm, uint16_t n);
// The gain in dB to add on top of the 6 dB the block was taken down: 0 for Flat, Clean and Mid, 4 Boost, 8 Max
int8_t voice_eq_makeup_db(uint8_t preset);

#endif
