<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 The RadioFoundry Authors -->
# Voice Leveling and Voice EQ Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Settings > Sound > Voice leveling (Off, Quiet, Normal, Loud, Very loud) and Voice EQ (Flat, Clean, Mid,
Boost, Max) for decoded digital voice (DMR, NXDN, YSF DN and VW, P25), from upstream pull request #1008's leveler and
the presets the owner kept.

**Architecture:** Three pieces in `core/dsp/`: `voice_eq` (the presets' biquads), `rx_agc` (#1008's leveler, moved
from `core/audio/` and adapted), and `rx_voice` (the one chain both voice engines call in place of
`miclimit_play_block`: EQ, then leveling, then the existing limiter). Each engine carries the caller's identity with
its queued frames as #1008 does, so the leveler's caller memory works; the protocol modules supply the identity.
Settings live in the fork's spare settings byte (430).

**Tech Stack:** C (firmware core, host tests), Python (debug link tool, HIL), gettext catalogs, Markdown.

**Spec:** `docs/superpowers/specs/2026-12-13-voice-leveling-eq-design.md`

## Global Constraints

- Work in a worktree from `feat/voice-leveling-eq` (`tools/worktree.sh add ../rf-voice feat/voice-leveling-eq`),
  building with `RFOUNDRY_THIRD_PARTY=/home/aarong/code/zyphost/BourneAgainRadioFoundry/third_party`.
- Before Task 1, merge `main` into the branch, and also `feat/saver-time` if `main` doesn't have it yet: its
  `UI_SET_SAVER_TIME` (172) comes first, so this branch's ids are **`UI_SET_VOICE_LEVELING` 173 and
  `UI_SET_VOICE_EQ` 174**.
- The chain, per 160-sample 8 kHz block: `decoded voice -> EQ (-6 dB, filters) -> leveling -> peak limiter (set gain)
  -> beeps mixed in`. Set gain: leveling Off: board gain x 2 x the preset's make-up (Flat: board gain alone); leveling
  on: board gain alone. Leveling Off and EQ Flat: output bit-exact with today's.
- Leveling choices 0..4 = Off, Quiet -33, Normal -27, Loud -21, Very loud -15 dBFS. One choice for every mode.
- EQ presets 0..4 = Flat, Clean, Mid, Boost, Max; coefficients and make-up exactly the design's table (Q14, b0 b1 b2
  a1 a2, a0 = 1); make-up 0, 0, 0, +4, +8 dB.
- Settings byte 430 (`fork_reserved` renamed `rx_audio`): bits 0-2 leveling, bits 3-5 EQ, bits 6-7 written 0; out of
  range reads 0; `FORK_FIELD(rx_audio, 1)`; `SETTINGS_FORK_LAYOUT` stays 1.
- `CONFIG_RX_AGC` and `CONFIG_VOICE_EQ`, both `?= $(CONFIG_DMR)` in `config/features.mk` (needing DMR, as #1008's
  check does), with `core/config.h` defaults. Both build clean off; zero warnings in every configuration.
- No screen readout: #1008's receive row, `rx_audio_levels` and `ui_screens.c` changes are not carried.
- B2's (`$B2`) default build keeps at least 4 KB of flash free with both on. If it doesn't, stop
  and report the numbers. Its maximal build may add both to `MAXIMAL_SKIP`.
- Credit: the commit that brings #1008's code in names "upstream #1008 by dbehnke" and ends with
  `Co-Authored-By: Trinity AI Agent <267220563+trinity-ai-agent@users.noreply.github.com>` (the PR commit's author)
  besides this repository's `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`. Every commit ends with the
  latter.
- Clean room: read only upstream RadioFoundry and its PR (`git fetch upstream pull/1008/head:pr-1008`, head
  `29ce516ea308c815375fe9104d762ab0917370f4`). Never another firmware's code.
- AGENTS.md rules: SPDX headers, US English, tabs, comments say why, no RTOS calls in the DSP or engines' audio paths,
  `TR()` keys for user text, docs checks.

## Review Focus

1. A preset changed in the middle of a call: no click, no burst (filter state resets, Task 3
   `rx_voice_preset_change_no_burst`).
2. A concealed or lost frame right at a call's start with leveling on: no loud block (#1008's startup guard; Task 2
   keeps `rxAgcTest`'s fault-injection cases passing).
3. A YSF caller whose callsign arrives after the voice starts (empty, then known): no gain jump (Task 5
   `ysf_late_callsign_identifies`).
4. Leveling on, a station that transmits silence or noise only: gain doesn't climb to +24 dB on noise below the gate
   (Task 2, #1008's noise-gate case).
5. Switching from a DMR call straight into an FM channel: the FM path is untouched (the chain runs only in the two
   engines' callbacks; Task 4 asserts nothing else calls `rx_voice_play`).

---

### Task 1: Voice EQ filters

**Files:**
- Create: `core/dsp/voice_eq.h`, `core/dsp/voice_eq.c`, `tests/host/voiceEqTest.c`
- Modify: `config/features.mk` (`CONFIG_VOICE_EQ ?= $(CONFIG_DMR)`, in `FEATURES`, in the needs-DMR check),
  `core/config.h` (default `CONFIG_DMR`), `Makefile:108-110` (`CORE_DIRS += core/dsp` with `CONFIG_DMR`),
  `tests/host/Makefile` (`voiceEqTest` target in `TESTS`)

**Interfaces:**
- Produces:
  - `#define VOICE_EQ_PRESETS 5`
  - `typedef struct { int32_t x1[3], x2[3], y1[3], y2[3]; uint8_t preset; } voice_eq_t;`
  - `void voice_eq_reset(voice_eq_t *e, uint8_t preset);` clears the state, keeps the preset (out of range: 0).
  - `void voice_eq_block(voice_eq_t *e, int16_t *pcm, uint16_t n);` in place. Preset 0 leaves the block untouched;
    others halve each sample, run the three stages (Direct Form I, Q14 coefficients, 64-bit accumulators), saturate
    to int16.
  - `int8_t voice_eq_makeup_db(uint8_t preset);` 0, 0, 0, 4, 8 (0 out of range).

- [ ] **Step 1: Write the failing test** `tests/host/voiceEqTest.c` (SPDX header). A helper plays a sine of amplitude
  4000 at `f` Hz through `voice_eq_block` in 160-sample blocks for 4000 samples and returns the response in dB over
  the last 1600: `20*log10(rms_out/rms_in) + 6 + voice_eq_makeup_db(p)`. Cases:

```c
	// The responses the owner heard (design table), within 0.5 dB
	static const struct { uint8_t p; float hz, db; } want[] = {
		{1,150,-12.3},{1,300,-3.0},{1,600,-0.3},{1,1000,-0.1},{1,2000,-0.7},{1,3000,-3.5},
		{2,150,-8.9},{2,300,0.3},{2,600,4.9},{2,1000,2.7},{2,2000,-0.2},{2,3000,-3.4},
		{3,150,-8.0},{3,300,2.4},{3,600,8.0},{3,1000,8.4},{3,2000,4.9},{3,3000,2.1},
		{4,150,-6.7},{4,300,4.5},{4,600,11.2},{4,1000,13.9},{4,2000,9.5},{4,3000,3.8},
	};
	// eq_flat_untouched: preset 0 returns the block bit-exact
	// eq_full_scale_no_wrap: alternating +32767/-32768 and a full-scale 1 kHz sine through Max: no sample changes sign
	//   against the filter's expected output by wrapping (every |out| <= 32767 and the output RMS is within 1 dB of
	//   the saturated reference computed in double)
	// eq_reset_clears_state: after a loud block, voice_eq_reset then a zero block gives all zeros
	// eq_makeup: {0,0,0,4,8} and 0 for preset 9
```

- [ ] **Step 2: Run it to see it fail**
  Run: `make -C tests/host voiceEqTest`
  Expected: fails to build, `voice_eq.h` not found.

- [ ] **Step 3: Implement** `voice_eq.c/.h` under `#if CONFIG_VOICE_EQ`, with the design table's coefficients
  (stage rows of 5, a zero row meaning "skip the stage"); the switch in `features.mk` and `config.h`; `core/dsp` in
  `CORE_DIRS`; the test target. The header comment says why the -6 dB pre-scale exists (boosts up to +14 dB must not
  wrap in 16 bits) and that the limiter's set gain gives it back.

- [ ] **Step 4: Run it to see it pass**
  Run: `make -C tests/host voiceEqTest && (cd tests/host && ./voiceEqTest)`
  Expected: all cases pass, 0 failures.

- [ ] **Step 5: Commit**
  `git add core/dsp/voice_eq.[ch] tests/host/voiceEqTest.c tests/host/Makefile config/features.mk core/config.h Makefile`
  then commit "Voice EQ: the five presets' filters (core/dsp)".

### Task 2: The leveler from upstream #1008

**Files:**
- Create: `core/dsp/rx_agc.h`, `core/dsp/rx_agc.c`, `tests/host/rxAgcTest.c` (from `pr-1008`'s `core/audio/` and
  `tests/host/rxAgcTest.c`)
- Modify: `config/features.mk`, `core/config.h` (`CONFIG_RX_AGC`, as #1008 has it), `tests/host/Makefile`

**Interfaces:**
- Consumes: nothing from Task 1.
- Produces (changes from #1008 in bold terms):
  - `typedef enum { RX_AGC_DMR, RX_AGC_P25, RX_AGC_NXDN, RX_AGC_YSF_DN, RX_AGC_YSF_VW, RX_AGC_MODES } rx_agc_mode_t;`
    declared outside `#if CONFIG_RX_AGC` (the engines' identity calls use it in every build).
  - `#define RX_AGC_TARGETS 5u`; `int8_t rx_agc_target(uint8_t choice);` 0 (Off) then -33, -27, -21, -15.
  - **One choice for every mode:** `void rx_agc_configure(uint8_t choice);` (out of range: Off).
  - Unchanged from #1008: `rx_agc_t`, `rx_agc_view_t`, `rx_agc_begin(rx_agc_t *, rx_agc_mode_t, uint32_t source,
    uint16_t scope)`, `rx_agc_identify`, `rx_agc_process(rx_agc_t *, int16_t *pcm, bool learn)`, `rx_agc_end`,
    `rx_agc_view(rx_agc_mode_t, rx_agc_view_t *)`, `rx_agc_reset`, `RX_AGC_CALLERS 10u`.

- [ ] **Step 1: Bring the test in first.** `git fetch upstream pull/1008/head:pr-1008`, copy
  `tests/host/rxAgcTest.c` from it, and adapt it to the interface above: per-mode `rx_agc_configure(mode, c)` becomes
  `rx_agc_configure(c)`; #1008's target index for -33 dBFS becomes choice 1 (its other targets map to the nearest of
  -33/-27/-21/-15, or the case is dropped with a comment saying the fork has no such level); mode loops run to
  `RX_AGC_MODES` (five). Add `agc_ysf_modes_separate`: the same source ID in `RX_AGC_YSF_DN` and `RX_AGC_DMR` gets
  separate caller entries. Add the target table check `{0,-33,-27,-21,-15}`.

- [ ] **Step 2: Run it to see it fail**
  Run: `make -C tests/host rxAgcTest`
  Expected: fails to build, `dsp/rx_agc.h` not found.

- [ ] **Step 3: Bring the code in** from `pr-1008` (`core/audio/rx_agc.[ch]`) to `core/dsp/`, with the interface
  changes above, its comments kept, and a line in the header saying it comes from upstream #1008 and why it is here
  (FORK.md). Add the switch exactly as #1008 does in `features.mk` (`?= $(CONFIG_DMR)`, in `FEATURES` and the
  needs-DMR check) and `config.h`. Don't bring #1008's UI, settings, `ui_screens.c` or `p25Voice.c` changes: later
  tasks do the fork's versions.

- [ ] **Step 4: Run it to see it pass**
  Run: `make -C tests/host rxAgcTest && (cd tests/host && ./rxAgcTest)`
  Expected: every case passes, including #1008's sweep at -33 dBFS (within 0.5 dB by 300 ms) and its fault injection.

- [ ] **Step 5: Commit** `core/dsp/rx_agc.[ch]`, `tests/host/rxAgcTest.c`, `tests/host/Makefile`,
  `config/features.mk`, `core/config.h` as "Voice leveling: the leveler from upstream #1008, in core/dsp", body naming
  "upstream #1008 by dbehnke, head 29ce516e" and the adaptations, with both `Co-Authored-By` lines.

### Task 3: The shared chain

**Files:**
- Create: `core/dsp/rx_voice.h`, `core/dsp/rx_voice.c`, `tests/host/rxVoiceTest.c`
- Modify: `tests/host/Makefile` (`rxVoiceTest`, and `rxVoicePlainTest`: the same source with
  `-DCONFIG_RX_AGC=0 -DCONFIG_VOICE_EQ=0`)

**Interfaces:**
- Consumes: `voice_eq_*` (Task 1), `rx_agc_*` and `rx_agc_mode_t` (Task 2), `miclimit_*` (`core/dsp/miclimit.h`).
- Produces:
  - `typedef struct { voice_eq_t eq; rx_agc_t agc; miclimit_t lim; uint8_t eq_in_use; } rx_voice_t;` (the members
    under their switches).
  - `void rx_voice_configure(uint8_t leveling, uint8_t eq);` any task; publishes both choices (out of range: 0).
  - `void rx_voice_begin(rx_voice_t *v, rx_agc_mode_t mode, uint32_t source, uint16_t scope);`,
    `void rx_voice_identify(rx_voice_t *v, uint32_t source, uint16_t scope);`, `void rx_voice_end(rx_voice_t *v);`
    audio task; pass to `rx_agc_*` (no-ops without `CONFIG_RX_AGC`).
  - `void rx_voice_play(rx_voice_t *v, uint16_t board_q8, bool playing, bool learn, int16_t *pcm);` audio task, one
    `AUDIO_BLOCK_SAMPLES` block in place: when the published preset differs from `eq_in_use`, `voice_eq_reset` first;
    EQ (preset != 0), leveling (choice != 0 and the call begun; `learn` false for a concealed block), then
    `miclimit_play_block(&v->lim, set_gain, playing, pcm, AUDIO_BLOCK_SAMPLES)` with the set gain of the Global
    Constraints, computed with `miclimit_db_q8`. Not playing: the EQ state resets.
  - `uint32_t rx_voice_callsign_id(const char *cs);` FNV-1a 32 over the characters, trailing spaces ignored; 0 for an
    empty name, 1 if the hash is 0.
  - All of it exists in every build with DMR; with both switches off `rx_voice_play` is exactly the one
    `miclimit_play_block` call.

- [ ] **Step 1: Write the failing tests** `tests/host/rxVoiceTest.c`:

```c
	// rx_voice_off_flat_bit_exact: Off/Flat, board 0 dB and +6 dB, 50 blocks of speech-like noise: output equals a
	//   parallel miclimit_play_block on the same input, sample for sample
	// rx_voice_max_louder_unleveled: Off + Max vs Off + Flat, 1 kHz at -30 dBFS, last 25 blocks: Max's RMS is
	//   13.9 dB +/- 0.7 above Flat's
	// rx_voice_leveled_eq_is_tone_only: Normal + Max vs Normal + Flat, a 300-3000 Hz multitone at -40 dBFS for 5 s
	//   after rx_voice_begin(..., RX_AGC_DMR, 1234, 0): the last second's RMS of each within 1 dB of the other and
	//   within 1.5 dB of -27 dBFS
	// rx_voice_full_scale_capped: Very loud + Max, alternating full scale for 2 s: no |sample| > MICLIMIT_CEILING
	// rx_voice_preset_change_no_burst: Off + Flat, 1 kHz at -20 dBFS; switch to Max mid-stream: no block's peak after
	//   the switch exceeds MICLIMIT_CEILING and the first block after it has no sample above the steady-state peak of
	//   Max by more than 1 dB
	// rx_voice_callsign_id: "" -> 0; "W1AW" == "W1AW  "; "W1AW" != "N0CALL"; never 0 for a non-empty name
	// rx_voice_configure_range: configure(9, 9) behaves as Off/Flat (bit-exact case again)
```

  `rxVoicePlainTest` runs only `rx_voice_off_flat_bit_exact` and `rx_voice_callsign_id`.

- [ ] **Step 2: Run them to see them fail**
  Run: `make -C tests/host rxVoiceTest`
  Expected: fails to build, `dsp/rx_voice.h` not found.

- [ ] **Step 3: Implement** `rx_voice.c/.h` (published choices as single bytes the audio task reads once per block,
  as the engines read their other settings; header comment with the chain drawing and why the EQ comes first: the
  leveler measures what plays, and the high-pass keeps hum out of its measurement).

- [ ] **Step 4: Run them to see them pass**
  Run: `make -C tests/host rxVoiceTest rxVoicePlainTest && (cd tests/host && ./rxVoiceTest && ./rxVoicePlainTest)`
  Expected: all pass.

- [ ] **Step 5: Commit** "Voice leveling and EQ: the shared receive chain (rx_voice)".

### Task 4: Both voice engines use the chain

**Files:**
- Modify: `core/dmr/ambe/ambeVoice.c` (`rx_entry_t`, `rx_push`, `rx_block`, `ambeVoiceAudioBlock:647-670`, the sink's
  begin), `core/dmr/ambe/ambeVoice.h`, `core/imbe/imbeVoice.c` (its queue entry, `imbeVoiceRxFrame`, `rx_block`,
  `imbeVoiceAudioBlock:263-325`), `core/imbe/imbeVoice.h`
- Modify: `tests/host/Makefile` (link `rx_voice.c`, `rx_agc.c`, `voice_eq.c` into every target that links an engine:
  `ambeVoiceTest`, `ambeVoiceCaptureTest`, `imbeVoiceTest`, `p25VoiceTest`, `RCORE`, `RFTEST`, `UI`, and others the
  link errors name)
- Test: `tests/host/ambeVoiceTest.c`, `tests/host/imbeVoiceTest.c`

**Interfaces:**
- Consumes: `rx_voice_*` (Task 3).
- Produces: `void ambeVoiceRxIdentity(rx_agc_mode_t mode, uint32_t source, uint16_t scope);` and
  `void imbeVoiceRxIdentity(rx_agc_mode_t mode, uint32_t source, uint16_t scope);` call task, before or during a
  call: the identity goes with each frame queued after it (as #1008's `ambeVoiceRxIdentity`); the audio callback
  begins the leveler at a call's first played frame and identifies it when a later frame's identity differs. Both
  exist in every build (empty without `CONFIG_RX_AGC`), so callers need no `#if`. The DMR sink's begin sets
  `RX_AGC_DMR` with the caller's source ID itself.

- [ ] **Step 1: Write the failing tests.** In `ambeVoiceTest.c` (its fake vocoder decodes to a tone the test sets):
  `ambe_leveling_reaches_target`: `rx_voice_configure(2, 0)`, identity DMR 1234, a 4 s call whose decoded tone is at
  -40 dBFS: the last second's speaker RMS within 1.5 dB of -27 dBFS. `ambe_caller_memory`: a second call from 1234
  starts cached (`rx_agc_view(RX_AGC_DMR).cached == 1` after its first block). `ambe_off_flat_unchanged`: with
  `rx_voice_configure(0, 0)` the existing gain cases' outputs are unchanged (they already pass: keep them). In
  `imbeVoiceTest.c`: `imbe_eq_applies`: the same generated call decoded with Off/Flat, then Off/Max: Max's RMS at least
  6 dB above Flat's. `imbe_identity_mode`: `imbeVoiceRxIdentity(RX_AGC_YSF_VW, 77, 3)` then a call with leveling on:
  `rx_agc_view(RX_AGC_YSF_VW).enabled == 1` while it plays, and the P25 view stays disabled.

- [ ] **Step 2: Run them to see them fail**
  Run: `make -C tests/host ambeVoiceTest imbeVoiceTest`
  Expected: build fails on `ambeVoiceRxIdentity` / `imbeVoiceRxIdentity`, or the new cases FAIL.

- [ ] **Step 3: Implement.** Each engine replaces its `cb_spk_limit` with a `static rx_voice_t` and its
  `miclimit_play_block` line with `rx_voice_play(&cb_rx, LOAD(spk_gain_q8), playing, learn, spk)`, `learn` true only
  for a block decoded from a good frame (false for `conceal()` and underruns), as #1008's `cb_rx_good`. Queue entries
  carry `source`, `scope`, `mode` as in #1008's `ambeVoice.c`; follow its begin, identify and end placement (call end
  and a new call's sequence), and do the same in `imbeVoice.c` (its entries live in `imbe_voice_mem_t`: keep any size
  assertion true). Confirm with `grep -rn rx_voice_play core` that the two engines are the only callers.

- [ ] **Step 4: Run them to see them pass, then the suite's voice and core tests**
  Run: `make -C tests/host ambeVoiceTest ambeVoiceCaptureTest imbeVoiceTest p25VoiceTest radioCoreTest && (cd tests/host && for t in ambeVoiceTest ambeVoiceCaptureTest imbeVoiceTest p25VoiceTest radioCoreTest; do ./$t | tail -1; done)`
  Expected: each 0 failures.

- [ ] **Step 5: Commit** "Voice leveling and EQ: both voice engines play through the shared chain".

### Task 5: Each mode names its caller

**Files:**
- Modify: `core/radio/radio_nxdn.c` (`v_start`, a `v_update` as #1008 adds), `core/radio/radio_p25.c:96-97`
  (`v_start`), `core/radio/radio_ysf.c` (`v_kind`)
- Test: `tests/host/radioCoreTest.c`, run as `radioCoreTestNxdn` (NXDN), `radioCoreTestP25` (P25) and
  `radioCoreTestAir` (YSF, with NXDN and P25) — the targets that compile `radio_nxdn.c`, `radio_p25.c` and
  `radio_ysf.c`; each new case sits under the same `#if CONFIG_<MODE>` as that file's existing cases for the mode

**Interfaces:**
- Consumes: `ambeVoiceRxIdentity`, `imbeVoiceRxIdentity` (Task 4), `rx_voice_callsign_id` (Task 3).
- Identities: NXDN `(RX_AGC_NXDN, c->have_vcall ? c->vcall.src : 0, c->ran)` to the AMBE engine; P25
  `(RX_AGC_P25, c->have_lc ? c->lc.src : 0, c->nac)` to the full-rate engine; YSF on the path `v_kind` picks:
  `(RX_AGC_YSF_DN or RX_AGC_YSF_VW, rx_voice_callsign_id(c->src), c->dgid)`, again from `v_update` when the callsign
  arrives later.

- [ ] **Step 1: Write the failing tests**, one per mode, in the test that drives it: a second call from the same
  caller starts cached (`rx_agc_view(<mode>).cached == 1`), with leveling set to Normal. Plus
  `ysf_late_callsign_identifies`: a YSF DN call whose callsign is empty for the first frames, then known: no block's
  RMS jumps more than 1 dB between two blocks of a steady tone when the name arrives.

- [ ] **Step 2: Run them to see them fail**
  Run: `make -C tests/host radioCoreTestNxdn radioCoreTestP25 radioCoreTestAir && (cd tests/host && for t in radioCoreTestNxdn radioCoreTestP25 radioCoreTestAir; do ./$t | tail -1; done)`
  Expected: the new cases FAIL (cached stays 0: no identity).

- [ ] **Step 3: Implement** the four call sites.

- [ ] **Step 4: Run them to see them pass**
  Expected: 0 failures in each.

- [ ] **Step 5: Commit** "Voice leveling: NXDN, P25 and YSF name their callers".

### Task 6: The stored settings

**Files:**
- Modify: `core/settings/settings.h` (byte 430 `fork_reserved` -> `uint8_t rx_audio;` with its comment;
  `SETTINGS_RX_LEVEL_MASK 0x07u`, `SETTINGS_RX_EQ_SHIFT 3`), `core/settings/settings.c:102-106` (`fork_fields`),
  `core/ui/ui_svc.h` (ids after `UI_SET_SAVER_TIME`), `core/ui/ui_svc_storage.c` (get and set),
  `core/radio/radio_sm.c` (`apply_prefs`: `rx_voice_configure` from the stored byte), `core/ui/ui_svc_stub.c` if the
  host stub needs the ids
- Test: `tests/host/radioCoreTest.c` (beside the fork settings checks near line 6743), `tests/host/settingsTest.c`

**Interfaces:**
- Produces: `UI_SET_VOICE_LEVELING` (173, values 0..4), `UI_SET_VOICE_EQ` (174, values 0..4); a set stores the byte
  and calls `rx_voice_configure`; boot applies the stored choices.

- [ ] **Step 1: Write the failing tests.** radioCoreTest: a new record reads 0/0; set leveling 3 and EQ 4: byte 430
  `== (3u | 4u << 3)`; each set keeps the other field; 5 and -1 store 0; a stored 7 in bits 0-2 reads 0.
  settingsTest: a layout-1 record of `FORK_LAYOUT_FIRST_SIZE` bytes with 0 at offset 430 loads Off/Flat; a layout-0
  record loads 0 there whatever it held.

- [ ] **Step 2: Run them to see them fail**
  Run: `make -C tests/host radioCoreTest settingsTest && (cd tests/host && ./radioCoreTest | tail -1; ./settingsTest | tail -1)`
  Expected: build fails on `UI_SET_VOICE_LEVELING`.

- [ ] **Step 3: Implement**; guard the storage and apply code with `#if CONFIG_RX_AGC || CONFIG_VOICE_EQ`, each field
  reading 0 when its own switch is off.

- [ ] **Step 4: Run them to see them pass**
  Expected: 0 failures in both.

- [ ] **Step 5: Commit** "Voice leveling and EQ: stored in the fork's settings byte 430".

### Task 7: Settings > Sound rows

**Files:**
- Modify: `core/ui/ui_menus.c` (`s_sound:7082-7098`: two rows after Vibrate, last, so upstream's rows keep their
  places), `core/ui/lang/*.po` (`python3 tools/i18n.py --sync`, then translate), `tests/host/uiFlowTest.c`
- Regenerate: `docs/ux/screens/` PNGs of Settings > Sound only

**Interfaces:**
- Consumes: `UI_SET_VOICE_LEVELING`, `UI_SET_VOICE_EQ` (Task 6).

- [ ] **Step 1: Write the failing flows.** Settings > Sound is `ok 7 1` (the Vibrate flows near line 1233); `up` from
  its first row wraps to the last, so Voice EQ is one `up` and Voice leveling two:

```c
#if CONFIG_VOICE_EQ
	{ "S voice EQ: Flat by default", "", "ok 7 1 up expect:focus=Voice_EQ", "set174=0 shows=Flat", 4, false },
	{ "S voice EQ: Clean", "", "ok 7 1 up ok", "set174=1 shows=Clean", 5, false },
#endif
#if CONFIG_RX_AGC && CONFIG_VOICE_EQ
	{ "S voice leveling: Off by default", "", "ok 7 1 up up expect:focus=Voice_leveling", "set173=0 shows=Off", 5,
	  false },
	{ "S voice leveling: Normal", "", "ok 7 1 up up ok ok", "set173=2 shows=Normal", 7, false },
#endif
```

  The rows sit under `CONFIG_RX_AGC` (Voice leveling) and `CONFIG_VOICE_EQ` (Voice EQ), leveling first. The existing
  Sound flows count `down` from the top, so they don't move.

- [ ] **Step 2: Run them to see them fail**
  Run: `make -C tests/host uiFlowTest && (cd tests/host && ./uiFlowTest | grep FAIL | head)`
  Expected: FAIL on the four flows.

- [ ] **Step 3: Implement** the rows: `LIST(TRN(SET_LABEL_VOICE_LEVELING, "Voice leveling"), "AGC auto gain loud
  quiet callers digital", UI_SET_VOICE_LEVELING, v_level, n_level)` with Off (`VALUE_OFF`), Quiet, Normal, Loud,
  Very loud (`SET_VALUE_LEVEL_*` keys); `LIST(TRN(SET_LABEL_VOICE_EQ, "Voice EQ"), "equalizer tone speaker treble
  bass", UI_SET_VOICE_EQ, v_eq, n_eq)` with Flat, Clean, Mid, Boost, Max (`SET_VALUE_EQ_*`). Translate every new key
  into es, fr, it, zh (e.g. es "Nivelación de voz", "Ecualizador de voz"; fr "Nivellement de la voix", "Égaliseur de
  voix"; it "Livellamento voce", "Equalizzatore voce"; zh "语音电平", "语音均衡"; the value names likewise).

- [ ] **Step 4: Run them to see them pass**, plus `uiFlowTestNoColor`.
  Expected: 0 failures.

- [ ] **Step 5: Gallery.** `make -C tests/host ui-gallery`; stage only Settings > Sound PNGs; restore others with
  `git checkout --`.

- [ ] **Step 6: Commit** "Voice leveling and EQ: Settings > Sound rows and translations".

### Task 8: Debug link section and HIL test

**Files:**
- Modify: `core/debuglink/debuglink.h` (`X(RXAUDIO, 47, "rxaudio")` after `WATCH`), the view function beside
  `debuglink_view_watch` in `core/debuglink/debuglink_view_radio.c`, `tools/rfoundry_debug.py` (`VIEW_SECTIONS` gets
  `"rxaudio"`), `docs/spec/debuglink.md` (section 47's keys)
- Create: `tests/hil/test_rx_audio.py`
- Modify: `tests/hil/features.toml` (`[feature.rx_audio]`)
- Test: `tests/host/radioCoreTest.c` (the view text, as the `leds` check near line 3502 does)

**Interfaces:**
- Keys: `rxaudio.built` (1 with either switch), `rxaudio.level` (0..4), `rxaudio.eq` (0..4), then per mode 0..4
  (DMR, P25, NXDN, YSF DN, YSF VW) #1008's `agc.<m>.enabled`, `.input`, `.output`, `.gain`, `.valid`, `.acquiring`,
  `.cached` (with `CONFIG_RX_AGC`; `agc.built=0` without it).

- [ ] **Step 1: Write the failing test** in radioCoreTest: the `rxaudio` view contains `rxaudio.built=1\n`,
  `rxaudio.level=0\n`, `rxaudio.eq=0\n` and `agc.4.cached=`; after setting leveling 2 and EQ 3, `rxaudio.level=2` and
  `rxaudio.eq=3`.

- [ ] **Step 2: Run it to see it fail**: `make -C tests/host radioCoreTest && (cd tests/host && ./radioCoreTest | tail -1)`
  Expected: FAIL (no such section).

- [ ] **Step 3: Implement** the section, the tool's name, `python3 tools/check_protocol_ids.py` clean. HIL test
  (read only, from #1008's): `@pytest.mark.feature("rx_audio")`; skips with `rfoundry_hil.skip("not_built", ...)`
  when `rxaudio.built` is 0; checks level and eq in 0..4, each mode's flags 0/1, input/output in -96..0, gain in
  -48..48. Feature entry: `switch = "RX_AGC"`, `spec = "docs/spec/rx-agc.md"`, `source = ["core/dsp",
  "core/dmr/ambe/ambeVoice.c", "core/imbe/imbeVoice.c", "core/radio/radio_nxdn.c", "core/radio/radio_p25.c",
  "core/radio/radio_ysf.c"]`, `manual` = "Receive quiet and loud digital callers with each leveling level and EQ
  preset; listen for pumping, distortion and gaps."

- [ ] **Step 4: Run it to see it pass**, then `python3 -m pytest tests/hil -q` (every test skips with no radio).
  Expected: 0 failures; the HIL run reports skips only.

- [ ] **Step 5: Commit** "Voice leveling and EQ: debug link section 47 (rxaudio) and a read-only HIL test".

### Task 9: Docs, sizes, CI

**Files:**
- Create: `docs/spec/rx-agc.md` (from #1008's, updated: `core/dsp`, one choice and its named levels, five modes, the
  chain with the EQ first, the set-gain rule, no screen readout, debug link section 47; plus a Voice EQ section with
  the presets' table)
- Modify: `docs/build-config.md` (both switches), `docs/user/17-settings.md` (Sound rows: "Voice leveling | Off,
  Quiet, Normal, Loud, Very loud | Off | Brings digital callers (DMR, YSF, P25, NXDN) to about the same loudness. The
  radio remembers the last ten callers' levels, so a known caller starts at the right volume. FM is not affected |
  Works" and "Voice EQ | Flat, Clean, Mid, Boost, Max | Flat | Shapes the tone of digital voice for the speaker. With
  Voice leveling Off, Boost and Max also make it louder. If the radio feeds a network over USB, choose Flat | Works"),
  `FORK.md` (carried-PR row for #1008, the fork-number rows: byte 430 `rx_audio`, ids 173/174, view section 47),
  `CHANGELOG.md` (an entry at the top of Unreleased), `docs/feature-matrix.md` (cost rows, via
  `tools/boards.py docs` after the last commit), `docs/spec/settings-store.md` (byte 430)

- [ ] **Step 1: Docs**, then `python3 tools/check_doc_links.py` and `python3 tools/check_generic.py`.
  Expected: 0 broken links; no radio named.

- [ ] **Step 2: Sizes.** Build both radios default and with both switches off:
  B1 and B2 as CLAUDE.local.md's Builds table builds them (`$B1`, `$B2` below are their board ids), and each with
  `CONFIG_RX_AGC=n CONFIG_VOICE_EQ=n BUILD=build/t-off-<board>`. Record flash and RAM deltas in the ledger and the
  FORK.md cost rows. Expected: B2's default keeps at least 4096 B free; if not, stop and report.
  Remove `build/t-*` afterwards.

- [ ] **Step 3: Host suite.** `make -C tests/host -j4 > /tmp/claude-voice-host.log 2>&1; tail -3 /tmp/claude-voice-host.log`
  Expected: no failures.

- [ ] **Step 4: CI.** `PATH=~/.venvs/rfoundry/bin:$PATH JOBS=4 tools/ci.sh --board "$B1,$B2" --matrix --steps firmware`
  and `PATH=~/.venvs/rfoundry/bin:$PATH JOBS=4 tools/ci.sh --steps firmware` (every board's default build).
  Expected: both end with "all checks passed". A board whose build no longer fits gets the switches off in its
  `config.mk` (written as "doesn't fit", as FORK.md's other fit notes) and a ledger ruling. Then `rm -rf build/ci`.

- [ ] **Step 5: Commit** "Voice leveling and EQ: docs, cost rows and changelog".
