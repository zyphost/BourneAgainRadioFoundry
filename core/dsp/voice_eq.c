// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// Voice EQ presets' filters (voice_eq.h)
#include "config.h"

#if CONFIG_VOICE_EQ

#include "dsp/voice_eq.h"

#define EQ_STAGES	3
#define EQ_Q		14

typedef struct { int16_t b0, b1, b2, a1, a2; } biquad_t;	// Q14, a0 = 1

// Values the owner heard and kept in the listening test. A zero row skips the stage. Index 0 (Flat) never runs.
static const biquad_t eq_stage[VOICE_EQ_PRESETS][EQ_STAGES] = {
	{ {0}, {0}, {0} },
	{ {13868, -27737, 13868, -27348, 11741}, {13726, 8064, 3202, 5472, 3135}, {0} },
	{ {14259, -28519, 14259, -28242, 12412}, {18621, -24074, 8398, -24074, 10635}, {13726, 8064, 3202, 5472, 3135} },
	{ {13868, -27737, 13868, -27348, 11741}, {19437, -20162, 5484, -20162, 8538}, {14704, 12230, 4362, 10819, 4092} },
	{ {13488, -26975, 13488, -26459, 11107}, {20679, -17068, 3458, -17068, 7753}, {12976, 10692, 3818, 7655, 3448} },
};

static const int8_t eq_makeup[VOICE_EQ_PRESETS] = { 0, 0, 0, 4, 8 };

void voice_eq_reset(voice_eq_t *e, uint8_t preset)
{
	for (int s = 0; s < EQ_STAGES; s++)
		e->x1[s] = e->x2[s] = e->y1[s] = e->y2[s] = 0;
	e->preset = preset < VOICE_EQ_PRESETS ? preset : 0;
}

int8_t voice_eq_makeup_db(uint8_t preset)
{
	return preset < VOICE_EQ_PRESETS ? eq_makeup[preset] : 0;
}

void voice_eq_block(voice_eq_t *e, int16_t *pcm, uint16_t n)
{
	if (e->preset == 0 || e->preset >= VOICE_EQ_PRESETS)
		return;
	const biquad_t *st = eq_stage[e->preset];

	for (uint16_t i = 0; i < n; i++) {
		int32_t v = pcm[i] / 2;
		for (int s = 0; s < EQ_STAGES; s++) {
			const biquad_t *q = &st[s];
			if (q->b0 == 0)
				continue;
			int64_t acc = (int64_t)q->b0 * v + (int64_t)q->b1 * e->x1[s] + (int64_t)q->b2 * e->x2[s]
				- (int64_t)q->a1 * e->y1[s] - (int64_t)q->a2 * e->y2[s];
			int64_t y64 = (acc + (1 << (EQ_Q - 1))) >> EQ_Q;
			// State stays in 32 bits whatever the input does
			int32_t y = y64 > INT32_MAX ? INT32_MAX : y64 < INT32_MIN ? INT32_MIN : (int32_t)y64;
			e->x2[s] = e->x1[s];
			e->x1[s] = v;
			e->y2[s] = e->y1[s];
			e->y1[s] = y;
			v = y;
		}
		pcm[i] = v > 32767 ? 32767 : v < -32768 ? -32768 : (int16_t)v;
	}
}

#endif
