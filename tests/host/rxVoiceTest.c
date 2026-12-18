// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// The shared receive voice chain (core/dsp/rx_voice.h): bit-exact Off/Flat, EQ loudness, leveling, limiter, ids
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "dsp/rx_voice.h"
#include "hal_audio.h"

static int failures, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { failures++; printf("FAIL %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

#define N AUDIO_BLOCK_SAMPLES

#if CONFIG_RX_AGC && CONFIG_VOICE_EQ
static double dbfs(double rms)
{
	return 20 * log10(rms / 32768.0);
}

static void reset_all(void)
{
	rx_agc_reset();
}
#endif

// A new chain as the engine leaves it: zeroed, then a not-playing block starts the limiter at the set gain
static void fresh(rx_voice_t *v, uint16_t board)
{
	int16_t idle[N] = { 0 };
	memset(v, 0, sizeof *v);
	rx_voice_play(v, board, false, false, idle);
}

static void t_off_flat_bit_exact(void)
{
	static const uint16_t boards[] = { 256, 512 };
	for (unsigned b = 0; b < 2; b++) {
		rx_voice_t v;
		miclimit_t ref;
		rx_voice_configure(0, 0);
		fresh(&v, boards[b]);
		miclimit_reset(&ref, boards[b]);
		srand(7);
		for (int blk = 0; blk < 50; blk++) {
			int16_t a[N], r[N];
			int amp = 500 + (blk % 7) * 4000;
			for (int i = 0; i < N; i++)
				a[i] = r[i] = (int16_t)((rand() % (2 * amp + 1)) - amp);
			rx_voice_play(&v, boards[b], true, true, a);
			miclimit_play_block(&ref, boards[b], true, r, N);
			CHECK(memcmp(a, r, sizeof a) == 0, "board %u block %d differs", boards[b], blk);
		}
	}
}

#if CONFIG_VOICE_EQ
// mode 0: no call begun; 1: begun then ended before the audio (blocks still play)
static double tone_rms_ex(uint8_t level, uint8_t eq, uint16_t board, int mode, double hz, double dbfs_in, int blocks)
{
	rx_voice_t v;
	rx_voice_configure(level, eq);
	fresh(&v, board);
	if (mode == 1) {
		rx_voice_begin(&v, RX_AGC_DMR, 1234, 0);
		rx_voice_end(&v);
	}
	double amp = 32768.0 * pow(10, dbfs_in / 20) * sqrt(2), e = 0;
	int cnt = 0;
	for (int b = 0; b < blocks; b++) {
		int16_t p[N];
		for (int i = 0; i < N; i++)
			p[i] = (int16_t)lrint(amp * sin(2 * M_PI * hz * (b * N + i) / 8000.0));
		rx_voice_play(&v, board, true, true, p);
		if (b >= blocks - 25)
			for (int i = 0; i < N; i++, cnt++)
				e += (double)p[i] * p[i];
	}
	return sqrt(e / cnt);
}

static double tone_rms(uint8_t eq, double hz, double dbfs_in, int blocks)
{
	return tone_rms_ex(0, eq, 256, 0, hz, dbfs_in, blocks);
}

static void t_max_louder_unleveled(void)
{
	double flat = tone_rms(0, 1000, -30, 50), max = tone_rms(4, 1000, -30, 50);
	double d = 20 * log10(max / flat);
	printf("max vs flat at 1 kHz: %.2f dB\n", d);
	CHECK(fabs(d - 13.9) <= 0.7, "Max is %.2f dB above Flat", d);
}

// An EQ preset plays at the same level relative to Flat at any board gain, including under unity
static void t_eq_relative_to_flat_low_board(void)
{
	static const uint16_t boards[] = { 128, 64 };
	for (unsigned i = 0; i < 2; i++) {
		double flat = tone_rms_ex(0, 0, boards[i], 0, 1000, -30, 50);
		double max = 20 * log10(tone_rms_ex(0, 4, boards[i], 0, 1000, -30, 50) / flat);
		double clean = 20 * log10(tone_rms_ex(0, 1, boards[i], 0, 1000, -30, 50) / flat);
		printf("board %u: Max %.2f dB, Clean %.2f dB vs Flat\n", boards[i], max, clean);
		CHECK(fabs(max - 13.9) <= 0.7, "board %u Max %.2f", boards[i], max);
		CHECK(fabs(clean) <= 0.5, "board %u Clean %.2f", boards[i], clean);
	}
}

#if CONFIG_RX_AGC
// Leveling chosen but the call never begun (or already ended): no leveler runs, so the set gain is the unleveled one
static void t_unbegun_call_keeps_makeup(void)
{
	for (int mode = 0; mode < 2; mode++) {
		rx_agc_reset();
		double off = tone_rms_ex(0, 4, 256, 0, 1000, -30, 50);
		double lev = tone_rms_ex(2, 4, 256, mode, 1000, -30, 50);
		double d = 20 * log10(lev / off);
		printf("unbegun mode %d: %.3f dB vs Off+Max\n", mode, d);
		CHECK(fabs(d) <= 0.1, "mode %d differs by %.3f dB", mode, d);
	}
}
#endif

static void t_preset_change_no_burst(void)
{
	rx_voice_t v;
	rx_voice_configure(0, 0);
	fresh(&v, 256);
	double amp = 32768.0 * pow(10, -20.0 / 20) * sqrt(2);
	int16_t p[N];
	int n = 0;
	for (int b = 0; b < 40; b++) {
		for (int i = 0; i < N; i++, n++)
			p[i] = (int16_t)lrint(amp * sin(2 * M_PI * 1000.0 * n / 8000.0));
		rx_voice_play(&v, 256, true, true, p);
	}
	rx_voice_configure(0, 4);
	int first = 0, steady = 0;
	for (int b = 0; b < 40; b++) {
		for (int i = 0; i < N; i++, n++)
			p[i] = (int16_t)lrint(amp * sin(2 * M_PI * 1000.0 * n / 8000.0));
		rx_voice_play(&v, 256, true, true, p);
		int pk = 0;
		for (int i = 0; i < N; i++)
			pk = abs(p[i]) > pk ? abs(p[i]) : pk;
		CHECK(pk <= MICLIMIT_CEILING, "block %d peak %d", b, pk);
		if (b == 0)
			first = pk;
		if (b == 39)
			steady = pk;
	}
	printf("after switch: first peak %d, steady %d\n", first, steady);
	CHECK(20 * log10((double)first / steady) <= 1.0, "first block %d vs steady %d", first, steady);
}
#endif

#if CONFIG_RX_AGC && CONFIG_VOICE_EQ
static double multitone_rms(uint8_t eq, uint8_t level)
{
	static const double hz[] = { 300, 500, 800, 1200, 1700, 2300, 3000 };
	rx_voice_t v;
	reset_all();
	rx_voice_configure(level, eq);
	fresh(&v, 256);
	rx_voice_begin(&v, RX_AGC_DMR, 1234, 0);
	double amp = 32768.0 * pow(10, -40.0 / 20) * sqrt(2) / sqrt(7.0), e = 0;
	int blocks = 250, cnt = 0;
	for (int b = 0; b < blocks; b++) {
		int16_t p[N];
		for (int i = 0; i < N; i++) {
			double s = 0;
			for (unsigned k = 0; k < 7; k++)
				s += sin(2 * M_PI * hz[k] * (b * N + i) / 8000.0 + k);
			p[i] = (int16_t)lrint(amp * s);
		}
		rx_voice_play(&v, 256, true, true, p);
		if (b >= blocks - 50)
			for (int i = 0; i < N; i++, cnt++)
				e += (double)p[i] * p[i];
	}
	rx_voice_end(&v);
	return sqrt(e / cnt);
}

static void t_leveled_eq_is_tone_only(void)
{
	double flat = dbfs(multitone_rms(0, 2)), max = dbfs(multitone_rms(4, 2));
	printf("Normal: Flat %.2f dBFS, Max %.2f dBFS\n", flat, max);
	CHECK(fabs(flat - max) <= 1.0, "Flat %.2f vs Max %.2f", flat, max);
	CHECK(fabs(flat + 27) <= 1.5, "Flat at %.2f dBFS", flat);
	CHECK(fabs(max + 27) <= 1.5, "Max at %.2f dBFS", max);
}

static void t_full_scale_capped(void)
{
	rx_voice_t v;
	reset_all();
	rx_voice_configure(4, 4);
	fresh(&v, 256);
	rx_voice_begin(&v, RX_AGC_DMR, 1234, 0);
	int pk = 0;
	for (int b = 0; b < 100; b++) {
		int16_t p[N];
		for (int i = 0; i < N; i++)
			p[i] = (i / 4) % 2 ? -32768 : 32767;
		rx_voice_play(&v, 256, true, true, p);
		for (int i = 0; i < N; i++)
			pk = abs(p[i]) > pk ? abs(p[i]) : pk;
	}
	CHECK(pk <= MICLIMIT_CEILING, "peak %d", pk);
}

enum { SIG_STEADY, SIG_SYLLABLES };
#define SYLLABLE_BLOCKS	15	// 300 ms: 200 ms of voice, then 100 ms of silence

// One block of a test voice. SIG_STEADY: seven tones from 300 Hz to 3 kHz at dbfs_in RMS. SIG_SYLLABLES: a 125 Hz voice
// (its harmonics up to 3.4 kHz, falling 3 dB an octave) in syllables that rise and fall, dbfs_in the RMS at their peak
static void voice_block(int sig, double dbfs_in, int b, int16_t *p)
{
	if (sig == SIG_STEADY) {
		static const double hz[] = { 300, 500, 800, 1200, 1700, 2300, 3000 };
		double amp = 32768.0 * pow(10, dbfs_in / 20) * sqrt(2) / sqrt(7.0);
		for (int i = 0; i < N; i++) {
			double s = 0;
			for (unsigned k = 0; k < 7; k++)
				s += sin(2 * M_PI * hz[k] * (b * N + i) / 8000.0 + k);
			p[i] = (int16_t)lrint(amp * s);
		}
		return;
	}
	double norm = 0;
	for (int h = 1; h <= 27; h++)
		norm += 0.5 / h;
	double amp = 32768.0 * pow(10, dbfs_in / 20) / sqrt(norm);
	for (int i = 0; i < N; i++) {
		int n = b * N + i, at = n % (SYLLABLE_BLOCKS * N), voiced = (SYLLABLE_BLOCKS - 5) * N;
		double env = at < voiced ? sin(M_PI * at / voiced) : 0, s = 0;
		for (int h = 1; h <= 27; h++)
			s += sin(2 * M_PI * 125.0 * h * n / 8000.0 + M_PI * h * h / 27.0) / sqrt(h);
		p[i] = (int16_t)lrint(amp * env * s);
	}
}

// The level in dBFS a call plays at through the chain (board gain unity): the last 3 s of 10 s, the syllables' voice
// without their silences. shaped: the voice is put through preset shaped's filters and given its 6 dB back before the
// chain, which plays it at eq
static double call_dbfs(uint8_t level, uint8_t eq, int sig, double dbfs_in, uint8_t shaped)
{
	rx_voice_t v;
	voice_eq_t pre;
	reset_all();
	rx_voice_configure(level, eq);
	fresh(&v, 256);
	voice_eq_reset(&pre, shaped);
	rx_voice_begin(&v, RX_AGC_DMR, 1234, 0);
	double e = 0;
	int blocks = 500, cnt = 0;
	for (int b = 0; b < blocks; b++) {
		int16_t p[N];
		voice_block(sig, dbfs_in, b, p);
		if (shaped != 0) {
			voice_eq_block(&pre, p, N);
			for (int i = 0; i < N; i++)
				p[i] = (int16_t)(p[i] > 16383 ? 32767 : p[i] < -16384 ? -32768 : 2 * p[i]);
		}
		rx_voice_play(&v, 256, true, true, p);
		if (b >= blocks - 10 * SYLLABLE_BLOCKS && (sig == SIG_STEADY || b % SYLLABLE_BLOCKS < SYLLABLE_BLOCKS - 5))
			for (int i = 0; i < N; i++, cnt++)
				e += (double)p[i] * p[i];
	}
	rx_voice_end(&v);
	return dbfs(sqrt(e / cnt));
}

// Leveled, a preset changes the tone only: the leveler reaches as far for every preset (its gate, its 24 dB of gain and
// its memory act on the voice as it plays, not on the EQ's block taken down 6 dB for headroom). Inside the reach, Clean
// and Max reach the target as Flat does. A preset's filters move the edge of the reach by their gain on the voice
// (Clean's bass cut by up to about 2.5 dB), so near and past it a preset plays as Flat plays the voice its filters made
static void t_leveled_reach_every_preset(void)
{
	static const uint8_t presets[] = { 1, 4 };
	static const char *const names[] = { "", "Clean", "", "", "Max" };
	// Very loud (-15): within reach of every preset, steady and syllables
	static const struct { int sig; double in; } reach[] = { { SIG_STEADY, -35 }, { SIG_STEADY, -38 },
								  { SIG_SYLLABLES, -30 } };
	for (unsigned r = 0; r < 3; r++) {
		double flat = call_dbfs(4, 0, reach[r].sig, reach[r].in, 0);
		for (unsigned p = 0; p < 2; p++) {
			double d = call_dbfs(4, presets[p], reach[r].sig, reach[r].in, 0) - flat;
			printf("Very loud, %s %.0f dBFS: Flat %.2f dBFS, %s %+.2f dB\n",
			       reach[r].sig == SIG_STEADY ? "steady" : "syllables", reach[r].in, flat, names[presets[p]], d);
			CHECK(fabs(d) <= 1.0, "Very loud, sig %d at %.0f: %s %+.2f dB from Flat", reach[r].sig, reach[r].in,
			      names[presets[p]], d);
		}
		CHECK(fabs(flat + 15) <= 1.0, "Very loud, sig %d at %.0f: Flat %.2f dBFS", reach[r].sig, reach[r].in, flat);
	}
	// Very loud at the edge of the reach and past it, the review's points: Clean, and at most of them Flat, play short
	// of -15 there
	static const struct { int sig; double in; } edge[] = { { SIG_STEADY, -40 }, { SIG_STEADY, -50 },
								 { SIG_SYLLABLES, -35 }, { SIG_SYLLABLES, -40 } };
	for (unsigned r = 0; r < 4; r++) {
		double flat = call_dbfs(4, 0, edge[r].sig, edge[r].in, 0);
		for (unsigned p = 0; p < 2; p++) {
			double got = call_dbfs(4, presets[p], edge[r].sig, edge[r].in, 0);
			double want = call_dbfs(4, 0, edge[r].sig, edge[r].in, presets[p]);
			printf("Very loud, %s %.0f dBFS: Flat %.2f, %s %.2f dBFS, Flat on %s's voice %.2f dBFS\n",
			       edge[r].sig == SIG_STEADY ? "steady" : "syllables", edge[r].in, flat, names[presets[p]], got,
			       names[presets[p]], want);
			CHECK(fabs(got - want) <= 0.5, "Very loud, sig %d at %.0f: %s %.2f dBFS, as Flat on its voice %.2f",
			      edge[r].sig, edge[r].in, names[presets[p]], got, want);
		}
	}
}

// Leveling only ever lifts a quiet caller: at Normal (-27) a -50 dBFS voice is never quieter leveled than Off, whatever
// the preset (with Off the preset's make-up applies)
static void t_leveled_never_quieter(void)
{
	static const uint8_t presets[] = { 0, 1, 4 };
	for (unsigned p = 0; p < 3; p++) {
		double off = call_dbfs(0, presets[p], SIG_STEADY, -50, 0);
		double on = call_dbfs(2, presets[p], SIG_STEADY, -50, 0);
		printf("Normal, steady -50 dBFS, preset %u: Off %.2f dBFS, leveled %.2f dBFS\n", presets[p], off, on);
		CHECK(on >= off, "preset %u: leveled %.2f dBFS, quieter than Off at %.2f", presets[p], on, off);
		CHECK(fabs(on + 27) <= 1.0, "preset %u: leveled %.2f dBFS, not at Normal", presets[p], on);
	}
}

// The leveler on a block the EQ halved: it learns, remembers and shows the same levels and gain as for the block as it
// plays (doubled), and what it lets through, doubled, stays inside the same peak and raw-RMS ceilings
static void t_agc_halved_as_played(void)
{
	rx_agc_t a, h;
	rx_agc_view_t va, vh;
	int16_t full[N], half[N];
	int worst = 0;
	reset_all();
	rx_agc_configure(1);	// Quiet, -33: the guard's lowest ceilings
	rx_agc_begin(&a, RX_AGC_DMR, 1, 0);	// two modes, so neither reads the other's memory
	rx_agc_begin(&h, RX_AGC_P25, 1, 0);
	for (int b = 0; b < 300; b++) {
		for (int i = 0; i < N; i++) {
			full[i] = (int16_t)(2 * lrint((b < 150 ? 40 : 3000) * sin(2 * M_PI * 700.0 * (b * N + i) / 8000.0)));
			half[i] = (int16_t)(full[i] / 2);
		}
		rx_agc_process(&a, full, true, false);
		rx_agc_process(&h, half, true, true);
		for (int i = 0; i < N; i++) {
			int d = abs(2 * half[i] - full[i]);
			worst = d > worst ? d : worst;
		}
	}
	rx_agc_view(RX_AGC_DMR, &va);
	rx_agc_view(RX_AGC_P25, &vh);
	printf("halved: gain %d vs %d /256 dB, input %d vs %d dBFS, largest sample difference %d\n", h.gain_q8, a.gain_q8,
	       vh.input_dbfs, va.input_dbfs, worst);
	CHECK(abs(h.gain_q8 - a.gain_q8) <= 2 && abs(h.input_q8 - a.input_q8) <= 2, "halved: gain %d vs %d, input %d vs %d",
	      h.gain_q8, a.gain_q8, h.input_q8, a.input_q8);
	CHECK(vh.input_dbfs == va.input_dbfs && vh.output_dbfs == va.output_dbfs && vh.gain_db == va.gain_db,
	      "halved: view %d/%d/%d vs %d/%d/%d", vh.input_dbfs, vh.output_dbfs, vh.gain_db, va.input_dbfs, va.output_dbfs,
	      va.gain_db);
	CHECK(worst <= 4, "halved: doubled, a sample %d from the full block's", worst);
	// A corrupt full-scale block after a quiet caller taught a large boost: doubled, inside the full block's ceilings
	rx_agc_end(&h);
	rx_agc_begin(&h, RX_AGC_P25, 1, 0);
	for (int b = 0; b < 60; b++) {
		for (int i = 0; i < N; i++)
			half[i] = (int16_t)(i % 8 < 4 ? 33 : -33);
		rx_agc_process(&h, half, true, true);
	}
	for (int i = 0; i < N; i++)
		half[i] = (int16_t)(i % 2 ? 32767 : -32768);
	rx_agc_process(&h, half, false, true);
	double e = 0;
	int pk = 0;
	for (int i = 0; i < N; i++) {
		e += 4.0 * half[i] * half[i];
		pk = abs(2 * half[i]) > pk ? abs(2 * half[i]) : pk;
	}
	printf("halved, corrupt block: doubled peak %d, RMS %.0f\n", pk, sqrt(e / N));
	CHECK(pk <= 29204 && e <= 1466.0 * 1466.0 * N, "halved, corrupt block: doubled peak %d, RMS %.0f", pk, sqrt(e / N));
	// An impulse at Very loud, where the peak ceiling binds before the raw-RMS one
	rx_agc_configure(4);
	for (int b = 0; b < 60; b++) {
		for (int i = 0; i < N; i++)
			half[i] = (int16_t)(i % 8 < 4 ? 33 : -33);
		rx_agc_process(&h, half, true, true);
	}
	memset(half, 0, sizeof half);
	half[0] = -16384;
	rx_agc_process(&h, half, false, true);
	printf("halved, impulse at Very loud: doubled %d\n", 2 * half[0]);
	CHECK(abs(2 * half[0]) <= 29204, "halved, impulse at Very loud: doubled %d", 2 * half[0]);
	rx_agc_configure(0);
}

// One choice decides both the leveler and the set gain. Turning leveling off is published in two stores (the leveler's
// choice, then the chain's); a block played between them, which the leveler passes unleveled, must play exactly as an
// unleveled block of the finished change
static void t_turning_off_between_stores(void)
{
	static const uint8_t presets[] = { 1, 4 };
	for (unsigned p = 0; p < 2; p++) {
		rx_voice_t a, b;
		int16_t pa[N], pb[N];
		reset_all();
		rx_voice_configure(2, presets[p]);
		fresh(&a, 256);
		fresh(&b, 256);
		rx_voice_begin(&a, RX_AGC_DMR, 1234, 0);
		rx_voice_begin(&b, RX_AGC_DMR, 1234, 0);
		for (int blk = 0; blk < 100; blk++) {
			voice_block(SIG_STEADY, -40, blk, pa);
			memcpy(pb, pa, sizeof pa);
			rx_voice_play(&a, 256, true, true, pa);
			rx_voice_play(&b, 256, true, true, pb);
		}
		voice_block(SIG_STEADY, -40, 100, pa);
		memcpy(pb, pa, sizeof pa);
		rx_voice_configure(0, presets[p]);	// a: the change complete
		rx_voice_play(&a, 256, true, true, pa);
		rx_voice_configure(2, presets[p]);
		rx_agc_configure(0);			// b: the leveler's store done, the chain's not yet
		rx_voice_play(&b, 256, true, true, pb);
		double ea = 0, eb = 0;
		for (int i = 0; i < N; i++) {
			ea += (double)pa[i] * pa[i];
			eb += (double)pb[i] * pb[i];
		}
		double d = 10 * log10(eb / ea);
		printf("preset %u, leveling turned off between the stores: %+.2f dB from the finished change\n", presets[p],
		       d);
		CHECK(memcmp(pa, pb, sizeof pa) == 0 && a.lim.gain_q8 == b.lim.gain_q8,
		      "preset %u: the block between the stores %+.2f dB, limiter %u vs %u", presets[p], d, b.lim.gain_q8,
		      a.lim.gain_q8);
		rx_voice_end(&a);
		rx_voice_end(&b);
	}
	rx_voice_configure(0, 0);
}
#endif

static void t_callsign_id(void)
{
	CHECK(rx_voice_callsign_id("") == 0, "empty");
	CHECK(rx_voice_callsign_id("   ") == 0, "blank");
	CHECK(rx_voice_callsign_id("W1AW") == rx_voice_callsign_id("W1AW  "), "trailing spaces");
	CHECK(rx_voice_callsign_id("W1AW") != rx_voice_callsign_id("N0CALL"), "distinct");
	CHECK(rx_voice_callsign_id("W1AW") != 0, "nonzero");
}

// rx_voice_reset, before a stream's first block: the chain as after a block not played, whatever it played before. The
// next played block then matches a fresh chain's sample for sample (the EQ clean, the limiter at the full set gain)
static void t_reset_like_idle_block(void)
{
	static const uint8_t presets[] = { 0, 2, 4 };
	static const uint16_t boards[] = { 128, 256, 512 };
	for (unsigned p = 0; p < 3; p++) {
		for (unsigned b = 0; b < 3; b++) {
			rx_voice_t v, ref;
			int16_t loud[N];
			bool same = true;
			rx_voice_configure(0, presets[p]);
			memset(&v, 0, sizeof v);	// zeroed, as at power-on
			for (int i = 0; i < N; i++)
				loud[i] = (i / 4) % 2 ? -32000 : 32000;
			rx_voice_play(&v, boards[b], true, true, loud);	// the limiter cut, the filters full of history
			rx_voice_reset(&v, boards[b]);
			fresh(&ref, boards[b]);
			for (int blk = 0; blk < 5; blk++) {
				int16_t a[N], r[N];
				for (int i = 0; i < N; i++)
					a[i] = r[i] = (int16_t)lrint(6000 * sin(2 * M_PI * 700.0 * (blk * N + i) / 8000.0));
				rx_voice_play(&v, boards[b], true, true, a);
				rx_voice_play(&ref, boards[b], true, true, r);
				same = same && memcmp(a, r, sizeof a) == 0;
			}
			CHECK(same, "preset %u board %u: after a reset, not as a fresh chain", presets[p], boards[b]);
		}
	}
	// The limiter starts at the set gain the next block computes: Mid at unity gives back the EQ's 6 dB, Max adds 8
	rx_voice_t v;
	memset(&v, 0, sizeof v);
	rx_voice_configure(0, 2);
	rx_voice_reset(&v, 256);
	CHECK(v.lim.gain_q8 == (CONFIG_VOICE_EQ ? 512 : 256), "Mid at unity: the limiter starts at %u", v.lim.gain_q8);
	rx_voice_configure(0, 4);
	rx_voice_reset(&v, 128);
	CHECK(v.lim.gain_q8 == (CONFIG_VOICE_EQ ? 2 * miclimit_db_q8(8) : 128), "Max at half: the limiter starts at %u",
	      v.lim.gain_q8);
	rx_voice_configure(0, 0);
}

#if CONFIG_VOICE_EQ || CONFIG_RX_AGC
static void t_configure_range(void)
{
	rx_voice_configure(9, 9);
	t_off_flat_bit_exact();
}
#endif

int main(void)
{
	t_off_flat_bit_exact();
	t_callsign_id();
	t_reset_like_idle_block();
#if CONFIG_VOICE_EQ
	t_max_louder_unleveled();
	t_preset_change_no_burst();
	t_eq_relative_to_flat_low_board();
#if CONFIG_RX_AGC
	t_unbegun_call_keeps_makeup();
#endif
#endif
#if CONFIG_RX_AGC && CONFIG_VOICE_EQ
	t_leveled_eq_is_tone_only();
	t_full_scale_capped();
	t_leveled_reach_every_preset();
	t_leveled_never_quieter();
	t_agc_halved_as_played();
	t_turning_off_between_stores();
#endif
#if CONFIG_VOICE_EQ || CONFIG_RX_AGC
	t_configure_range();
#endif
	printf("rxVoiceTest: %d checks, %d failures\n", checks, failures);
	return failures ? 1 : 0;
}
