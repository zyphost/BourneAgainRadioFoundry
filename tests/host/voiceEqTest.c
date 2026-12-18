// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// The voice EQ presets (core/dsp/voice_eq.h): the responses the owner heard, bypass, saturation, reset, make-up
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "dsp/voice_eq.h"

static int failures, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { failures++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

// A sine of amplitude 4000 through the preset in 160-sample blocks; the response over the last 1600 samples, with the
// 6 dB pre-scale and the preset's make-up added back
static double response_db(uint8_t p, double hz)
{
	voice_eq_t e;
	voice_eq_reset(&e, p);
	double in2 = 0, out2 = 0;
	for (int b = 0; b < 4000 / 160; b++) {
		int16_t blk[160], ref[160];
		for (int i = 0; i < 160; i++) {
			int n = b * 160 + i;
			ref[i] = blk[i] = (int16_t)lrint(4000.0 * sin(2 * M_PI * hz * n / 8000.0));
		}
		voice_eq_block(&e, blk, 160);
		if (b * 160 >= 4000 - 1600)
			for (int i = 0; i < 160; i++) {
				in2 += (double)ref[i] * ref[i];
				out2 += (double)blk[i] * blk[i];
			}
	}
	return 20 * log10(sqrt(out2 / in2)) + 6 + voice_eq_makeup_db(p);
}

int main(void)
{
	// The responses the owner heard (design table), within 0.5 dB
	static const struct { uint8_t p; float hz, db; } want[] = {
		{1,150,-12.3},{1,300,-3.0},{1,600,-0.3},{1,1000,-0.1},{1,2000,-0.7},{1,3000,-3.5},
		{2,150,-8.9},{2,300,0.3},{2,600,4.9},{2,1000,2.7},{2,2000,-0.2},{2,3000,-3.4},
		{3,150,-8.0},{3,300,2.4},{3,600,8.0},{3,1000,8.4},{3,2000,4.9},{3,3000,2.1},
		{4,150,-6.7},{4,300,4.5},{4,600,11.2},{4,1000,13.9},{4,2000,9.5},{4,3000,3.8},
	};
	for (unsigned i = 0; i < sizeof want / sizeof want[0]; i++) {
		double got = response_db(want[i].p, want[i].hz);
		printf("preset %d %4.0f Hz: %6.2f dB (want %5.1f)\n", want[i].p, want[i].hz, got, want[i].db);
		CHECK(fabs(got - want[i].db) <= 0.5, "preset %d %.0f Hz: %.2f dB, want %.1f", want[i].p, want[i].hz, got,
		      want[i].db);
	}

	// Flat returns the block bit-exact
	{
		voice_eq_t e;
		int16_t a[160], b[160];
		for (int i = 0; i < 160; i++)
			a[i] = b[i] = (int16_t)(i * 401 - 32000);
		voice_eq_reset(&e, 0);
		voice_eq_block(&e, b, 160);
		CHECK(memcmp(a, b, sizeof a) == 0, "flat changed the block");
	}

	// Full scale through Max saturates, never wraps; the RMS is within 1 dB of the saturated reference in double
	for (int sig = 0; sig < 2; sig++) {
		voice_eq_t e;
		voice_eq_reset(&e, 4);
		static int16_t pcm[4000];
		for (int n = 0; n < 4000; n++)
			pcm[n] = sig ? (n & 1 ? -32768 : 32767) : (int16_t)lrint(32767.0 * sin(2 * M_PI * 1000.0 * n / 8000.0));
		static int16_t src[4000];
		memcpy(src, pcm, sizeof src);
		for (int b = 0; b < 4000; b += 160)
			voice_eq_block(&e, pcm + b, 160);
		// Reference: the same filters in double with the same halving, saturated at the end
		static const double c[3][5] = {
			{13488, -26975, 13488, -26459, 11107}, {20679, -17068, 3458, -17068, 7753},
			{12976, 10692, 3818, 7655, 3448}};
		double x1[3] = {0}, x2[3] = {0}, y1[3] = {0}, y2[3] = {0}, rin = 0, rout = 0;
		int bad = 0;
		for (int n = 0; n < 4000; n++) {
			double v = src[n] / 2;
			for (int s = 0; s < 3; s++) {
				double y = (c[s][0] * v + c[s][1] * x1[s] + c[s][2] * x2[s] - c[s][3] * y1[s] - c[s][4] * y2[s]) / 16384.0;
				x2[s] = x1[s]; x1[s] = v; y2[s] = y1[s]; y1[s] = y;
				v = y;
			}
			if (v > 32767) v = 32767;
			if (v < -32768) v = -32768;
			rin += v * v;
			rout += (double)pcm[n] * pcm[n];
			// A wrap would flip the sign of a large sample
			if (fabs(v) > 2000 && ((v > 0) != (pcm[n] > 0)))
				bad++;
		}
		CHECK(bad == 0, "signal %d: %d samples with the wrong sign (wrap)", sig, bad);
		double d = 20 * log10(sqrt(rout / rin));
		CHECK(rin > 0 && fabs(d) <= 1.0, "signal %d: RMS %.2f dB from the saturated reference", sig, d);
	}

	// Reset clears the state: after a loud block, reset then zeros gives zeros
	{
		voice_eq_t e;
		int16_t loud[160], zero[160] = {0};
		for (int i = 0; i < 160; i++)
			loud[i] = (int16_t)lrint(20000.0 * sin(2 * M_PI * 800.0 * i / 8000.0));
		voice_eq_reset(&e, 4);
		voice_eq_block(&e, loud, 160);
		voice_eq_reset(&e, 4);
		voice_eq_block(&e, zero, 160);
		int nz = 0;
		for (int i = 0; i < 160; i++)
			nz += zero[i] != 0;
		CHECK(nz == 0, "%d nonzero samples after a reset", nz);
		voice_eq_reset(&e, 9);
		CHECK(e.preset == 0, "out of range preset not 0");
	}

	// Make-up
	{
		static const int8_t m[5] = {0, 0, 0, 4, 8};
		for (int p = 0; p < 5; p++)
			CHECK(voice_eq_makeup_db((uint8_t)p) == m[p], "makeup %d", p);
		CHECK(voice_eq_makeup_db(9) == 0, "makeup 9");
	}

	printf("voiceEqTest: %d checks, %d failures\n", checks, failures);
	return failures != 0;
}
