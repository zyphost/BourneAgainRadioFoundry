<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 The RadioFoundry Authors -->
# Voice leveling and voice EQ for digital receive: design

Draft for the owner's approval (2026-12-13), after a builder check. The owner chose the approach: "option 1 is good,
FM is fine, mostly DMR", and kept the EQ presets after a listening test: "I'm okay with these levels. Let's keep them.
Max gets pretty loud but I think that the headroom is desired." After the builder check the owner chose: "drop the
readout, go with A" (no level row on the screen; with leveling on, the leveling level sets loudness and the EQ only
the tone).

## Intent

The owner's two handhelds are B1 (the HR_C7000 radio with 880 KB of code space; radio 2 is one) and B2 (the Arm radio
with 720 KB), as in the YSF design (this file is generic, `tools/check_generic.py`).

Two complaints, both about digital voice, DMR above all:

1. **Callers come in at very different levels.** Many are much too quiet or much too loud, so the volume knob is
   always wrong for someone.
2. **The radios don't go loud enough, and B1's speaker sounds tinny and rattles.** The owner wants headroom: the
   ability to push digital voice louder, and a tone that suits the small speaker.

## Goals

- **Voice leveling:** decoded digital voice (DMR, YSF DN and VW, P25, NXDN) is brought toward one chosen level, so
  quiet and loud callers come out close to each other. One setting for every digital mode.
- **Voice EQ:** five tone presets for decoded digital voice, exactly as heard in the listening test (below).
- **Headroom:** the higher leveling levels, and with leveling Off the EQ's Boost and Max presets, make voice louder
  than today, without clipping (the existing peak limiter catches the peaks).
- **One loudness control at a time:** with leveling on, its level sets how loud callers play and the EQ changes only
  the tone; with leveling Off, the EQ's make-up gain gives the headroom, exactly as heard in the listening test.
- Both settings are stored and survive power-off. Defaults are Off and Flat: nothing changes until the owner picks.
- Both radios, and every other radio with decoded digital voice on the processor (generic: no radio names in code).

## Non-goals

- **FM.** On both radios FM audio goes from the RF chip to the speaker without passing through the processor; the owner
  said FM is fine.
- Transmit audio, the microphone, beeps and local sounds: unchanged.
- A per-mode leveling setting (upstream's pull request has one per mode; see Approaches).
- A volume indicator on B1: its knob reaches none of the processor's inputs (measured 2026-12-13), so it can't be done.
- A level readout on the screen (upstream's optional receive row): dropped by the owner, as upstream's maintainer
  asked. The readings are debug link keys only.

## Anti-goals

- Distortion: no setting may clip. Every gain goes through the peak limiter.
- Loud settings that stack into the limiter: Very loud with Max would have the limiter cutting most words, so the
  loud combinations would sound alike and swell between words. Hence one loudness control at a time (above).
- A level change in the middle of a syllable you can hear (pumping): the leveler holds during pauses and moves slowly
  upward.
- Breaking a build: each feature behind its own `CONFIG_` switch, every configuration `tools/ci.sh` builds stays at zero
  warnings, and B2 keeps enough flash for the next fix.

## Approaches

1. **Carry upstream's open pull request #1008, adapted (chosen).** "Audio: normalize digital receive speech with
   per-mode AGC" by dbehnke, head `29ce516ea308c815375fe9104d762ab0917370f4`, one commit on base `f28373b71`. It levels
   DMR, P25 and NXDN toward a target, remembers ten recent callers, guards startup and corrupt blocks, and has host
   tests (`rxAgcTest`) and an owner listening check on B1. The maintainer's review (2026-11-24, changes requested)
   found no problems in the leveling code and asked to hold it until upstream calibrates each radio's receive levels,
   then: put it in `core/dsp/` in one place that both vocoders call, after the calibrated gain; one setting for every
   mode; no meter on the home screen (the levels as debug link keys only). This fork carries it now, the way it
   carried #1358 (FORK.md "Upstream pull requests this fork carries"), with those requests done, YSF added, and the
   fork's settings byte.
2. **A simpler leveler of the fork's own.** Smaller, but it duplicates upstream's tested work, has no caller memory (a
   known caller's first second comes out at the wrong level), and is replaced at the same later sync anyway.
3. **A fixed voice boost only.** About 200 bytes, but quiet and loud callers still differ as much as now.

## What was decided

### The audio chain

For every decoded block (160 samples, 8 kHz), in each vocoder's audio callback, through **one shared function** that
both `ambeVoice.c` (DMR, NXDN, YSF DN) and `imbeVoice.c` (P25, YSF VW) call in place of today's
`miclimit_play_block` line:

```
decoded voice -> EQ (-6 dB, filters) -> leveling (rx_agc) -> peak limiter (set gain) -> beeps mixed in -> speaker
```

- Leveling Off and EQ Flat: the output is bit-exact with today's.
- The limiter is today's (`core/dsp/miclimit.h`, `miclimit_play_block`, ceiling unchanged). Its set gain:
  - leveling Off: the board's `spk_voice_db` gain x 2 (gives back the EQ's -6 dB) x the preset's make-up. With Flat,
    the EQ stage passes the block untouched and the set gain is the board's gain alone, as today;
  - leveling on: the board's gain alone. The leveler, after the EQ, brings the shaped voice to its target, so the
    level setting sets the loudness and the preset only the tone (owner's choice A).
- Why the EQ goes before the leveler: the leveler then measures what plays, so a preset's boosts can't push a leveled
  voice into the limiter, and the high-pass keeps hum and rumble out of the measurement. The leveler's caller memory
  holds levels measured after the EQ; a preset change shifts them a few dB and the leveler adapts (attenuation within
  a block or so, boost at its 1 dB a second).
- Board gain after the leveler (my call): `spk_voice_db` trims a radio's speaker, so it stays after the leveler and
  leveling doesn't cancel it (0 dB on B1 and B2). A per-decoder gain, if upstream adds one before its own leveler, goes
  before the EQ, where the maintainer asked for "after the calibrated gain".
- Network and USB audio (my call): the host's copy of the output (`audio_mux.c`, `AUDIO_MUX_RX_OUTPUT`) is the
  speaker's block today and stays so, leveled and equalized. The user docs say to choose Flat when the radio feeds a
  network.

### Voice leveling

- Upstream's controller as the pull request has it (its `docs/spec/rx-agc.md`): 20 ms blocks, a -55 dBFS gate,
  300 ms acquisition at up to 3 dB a block, then a 1.5 s energy average; boost at most about 1 dB a second,
  attenuation up to 1 dB a block; gain -24..+24 dB; the raw-RMS startup guard (target during acquisition, about 6 dB
  above after); concealed or lost frames get the current gain but don't teach it; ten callers remembered in RAM,
  keyed by mode, source ID and scope; Off bit-exact.
- **Moved to `core/dsp/`** (`rx_agc.c`, `rx_agc.h`), not upstream's `core/audio/`, as the maintainer asked.
- **One setting for all modes.** `rx_agc_configure` takes one choice for every mode; caller memory stays keyed by mode.
- **YSF added.** DN (AMBE) and VW (IMBE) are modes of their own in the caller memory. YSF has no numeric source ID:
  the source is a 32-bit hash of the received callsign (the builder picks the hash), so a known station is still
  remembered.
- **Named levels.** Settings > Sound > **Voice leveling**: Off (default), Quiet, Normal, Loud, Very loud, mapped to
  upstream's targets -33, -27, -21 and -15 dBFS. Stored as the list index 0..4.

### Voice EQ

Settings > Sound > **Voice EQ**: Flat (default), Clean, Mid, Boost, Max. Biquads at 8 kHz, Q14 coefficients (b0 b1 b2
a1 a2, a0 = 1), the block taken down 6 dB first so the boosts fit in 16 bits, then the limiter's gain gives the 6 dB
back plus the make-up. These are the values the owner heard and kept (the listening test build, branch
`spike/eq-probe`, `core/dsp/spk_eq.h`):

| Preset | Stage 1 (high-pass) | Stage 2 | Stage 3 | Make-up |
|---|---|---|---|---|
| Flat | (none: bypass) | | | 0 dB |
| Clean | 300 Hz: 13868, -27737, 13868, -27348, 11741 | shelf -4 dB at 2.5 kHz: 13726, 8064, 3202, 5472, 3135 | | 0 dB |
| Mid | 250 Hz: 14259, -28519, 14259, -28242, 12412 | peak +5 dB at 600 Hz, Q 0.8: 18621, -24074, 8398, -24074, 10635 | shelf -4 dB at 2.5 kHz: 13726, 8064, 3202, 5472, 3135 | 0 dB |
| Boost | 300 Hz: 13868, -27737, 13868, -27348, 11741 | peak +5 dB at 800 Hz, Q 0.7: 19437, -20162, 5484, -20162, 8538 | shelf -3 dB at 2.8 kHz: 14704, 12230, 4362, 10819, 4092 | +4 dB |
| Max | 350 Hz: 13488, -26975, 13488, -26459, 11107 | peak +6 dB at 1 kHz, Q 0.7: 20679, -17068, 3458, -17068, 7753 | shelf -6 dB at 2.7 kHz: 12976, 10692, 3818, 7655, 3448 | +8 dB |

Measured response with make-up (host, sine, dB): Clean 150 Hz -12.3, 600 Hz -0.3, 1 kHz -0.1, 3 kHz -3.5; Mid -8.9,
+4.9, +2.7, -3.4; Boost -8.0, +8.0, +8.4, +2.1; Max -6.7, +11.2, +13.9, +3.8. A host test pins these within 0.5 dB.

The filter state resets when the preset changes and when no voice plays, so a change never clicks.

### Settings

- One byte, `settings_t`'s spare fork byte at offset 430 (`fork_reserved`), renamed: bits 0-2 the leveling choice
  (0..4), bits 3-5 the EQ preset (0..4), bits 6-7 reserved (written 0). A value out of range reads as 0. An older
  record has 0 there: Off, Flat. The record's size and every other field stay where they are; the fork layout
  (`SETTINGS_FORK_LAYOUT`) doesn't change. The field joins `fork_fields` in `settings.c` at layout 1.
- Upstream's pull request appends four bytes of its own to upstream's block: not taken (the fork's byte replaces them),
  recorded in FORK.md for the sync.
- `UI_SET_*` ids appended after the last fork id (they aren't stored; uiFlowTest tokens follow).

### Debug link (no screen readout)

- Upstream's receive readout row and its `rx_audio_levels` setting are not carried (owner: "drop the readout"); its
  `ui_screens.c` changes stay out.
- Upstream's debug link keys for the leveler (mode, on, input and output level, gain, valid reading, acquiring, cache
  hit), plus `eq` (the preset in force). View sections only appended.

### Build switches and budget

- `CONFIG_RX_AGC` (upstream's name) for the leveler, `CONFIG_VOICE_EQ` for the EQ. Both on by default
  where the radio decodes digital voice on the processor, both build clean off, both have a cost row in
  `docs/feature-matrix.md`.
- B2 has about 10.7 KB of flash free on main 46543f0e; upstream measured the leveler (with its row) at +3.8 KB on B1.
  B2's default build must keep at least 4 KB free with both on (my call; the size B2 ran with before the YSF work). If
  it doesn't, the builder stops and reports the numbers; nothing is cut silently. B2's maximal build may add both to
  its `MAXIMAL_SKIP` if it doesn't fit, as with HOTSPOT.

### Upstream bookkeeping

- FORK.md: a row for #1008 in "Upstream pull requests this fork carries", the changes the fork made to it, and its sync
  rule: when upstream merges its own receive leveling, take upstream's, map the fork's byte onto it (or reset it with
  a fork layout bump), and remove the row.
- CHANGELOG entry, translations into every catalog, user docs (Settings > Sound), spec (`docs/spec/rx-agc.md` from the
  pull request, updated, plus the EQ).
- Clean room: the presets were designed here from first principles (RBJ cookbook biquads) and tuned by ear; no other
  firmware's code or tables were read.

## What's left to the builder

- How to bring #1008's commit in (merge its head and resolve, or apply and credit its author with `Co-Authored-By`),
  keeping dbehnke's authorship visible either way, and leaving out its display row and `ui_screens.c` changes.
- Whether a preset change clears the leveler's caller memory or lets it adapt.
- The shared playback function's name and where the call begin, identify and end hooks attach in each voice engine.
- The callsign hash, the readout row's exact text, the debug link key names.
- Test names. Required: the EQ response table above within 0.5 dB; Flat and Off bit-exact; full-scale input never
  overflows; with leveling on, Max and Flat come out within 1 dB of the same RMS for the same voice (choice A), and
  with leveling Off, Max plays its make-up louder than Flat; the settings byte round trip and an older record reading
  Off/Flat; a uiFlowTest flow that opens both rows; the playback integration in `ambeVoiceTest` and `imbeVoiceTest`;
  upstream's `rxAgcTest` kept passing.
