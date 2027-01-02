<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 The RadioFoundry Authors -->

# Receive voice leveling and EQ

Two stages shape the decoded speech of the digital modes before local sounds and the user's volume:

- **Voice leveling** (`CONFIG_RX_AGC`) brings callers to one chosen loudness. It is upstream RadioFoundry pull request
  #1008 by dbehnke (MIT), which this fork carries ([FORK.md](../../FORK.md#upstream-pull-requests-this-fork-carries)),
  adapted as described in section 2.
- **Voice EQ** (`CONFIG_VOICE_EQ`) shapes the tone with one of five presets. It is this fork's own (section 5).

Both follow `CONFIG_DMR` and can be disabled independently. FM is outside this feature: its audio doesn't pass through
the processor. On a board whose DMR chip plays and records the voice itself (`CAP_MODEM_VOICE`), DMR and NXDN voice
doesn't reach the processor either, so there the two settings change P25 only. Which radios build them is in the
[feature matrix](../feature-matrix.md).

## 1. The chain

`core/dsp/rx_voice.[ch]` runs one chain on every decoded 160-sample block (8 kHz). Each voice engine calls it in its
audio callback: the AMBE engine (DMR, NXDN, YSF DN) and the IMBE engine (P25, YSF VW).

```
decoded voice -> EQ (-6 dB, filters) -> leveling -> peak limiter (set gain) -> local sounds mixed in -> speaker
```

The EQ comes first so the leveler measures what plays. A preset's boosts then cannot push leveled speech into the
limiter, and the high-pass keeps hum and rumble out of the measurement. The limiter comes last because the EQ and the
leveler can both lift a peak. With a set gain over unity it keeps every block under `MICLIMIT_CEILING`. At or under
unity it changes nothing: a leveled block then stays under the leveler's own peak ceiling of 29204 (about -1 dBFS),
and with leveling Off and Flat the decoded block plays as it comes, as it did before the chain existed.

The limiter's set gain depends on the two choices:

| Leveling | EQ | Set gain |
|---|---|---|
| Off | Flat | The board's speaker gain (`spk_voice_db`) alone. Output is bit-exact with firmware that has no chain |
| Off | Clean, Mid, Boost, Max | 2 x max(board gain, unity) x the preset's make-up. The 2 gives back the EQ's -6 dB |
| On, run for this call | Flat | The board's gain alone |
| On, run for this call | Clean, Mid, Boost, Max | 2 x max(board gain, unity), with no make-up |

Leveled, the leveler brings the shaped block to its target, so the leveling level sets the loudness and the preset
only the tone. The leveler is told when a block arrives halved, and measures it as it plays after the x 2 (section 2),
so it reaches as far with every preset. The leveling choice the leveler read for a block also decides which row the
block's set gain comes from, so a change published while a block plays can't split the two.

Choices are published as single bytes (`rx_voice_configure`) that the audio task reads once per block. The chain
allocates nothing and makes no RTOS or settings calls. The host's copy of the output (`audio_mux`,
`AUDIO_MUX_RX_OUTPUT`) is the speaker's block, so the voice the radio sends to a host (USRP audio over the USB network,
`CONFIG_NET_USRP`) is leveled and equalized too. On a radio that feeds a network over USB, choose Off and Flat. Hotspot
mode is unaffected: the radio passes the frames to the host undecoded, so neither stage runs.

## 2. Voice leveling

`core/dsp/rx_agc.[ch]` is #1008's leveler with these changes:

- It lives in `core/dsp/` and is called from the one chain above, after the EQ.
- One choice serves every mode (`rx_agc_configure`). The caller history stays keyed by mode.
- YSF is added: DN (AMBE) and VW (IMBE) are modes of their own. YSF has no numeric source ID, so the source is a 32-bit
  hash of the received callsign (`rx_voice_callsign_id`, FNV-1a, trailing spaces ignored).
- The receive-screen row and its setting are not carried. The readings are debug link keys only (section 4).
- `rx_agc_process` takes a `halved` flag. With an EQ preset other than Flat the block arrives taken down 6 dB, and the
  chain doubles it after the leveler. The leveler then counts the block's power four times over, so the gate, the
  estimate and its energy averages, the caller history and the debug link readings all hold the level the voice plays
  at, whatever the preset. It also halves its raw-RMS and peak ceilings for that block, so what plays stays inside the
  same bounds. With `halved` false it is #1008's controller unchanged.

### Level and choices

The settings store keeps the choice as a list index, never a protocol enum or a translated string:

| Choice | Name | Target, dBFS |
|---|---|---|
| 0 | Off | none, samples pass unchanged |
| 1 | Quiet | -33 |
| 2 | Normal | -27 |
| 3 | Loud | -21 |
| 4 | Very loud | -15 |

Never reorder the choices. An out-of-range choice behaves as Off. Modes: 0 DMR, 1 P25, 2 NXDN, 3 YSF DN, 4 YSF VW
(`rx_agc_mode_t`).

Targets are RMS relative to a full-scale sample amplitude of 32768, measured from 20 ms PCM blocks with their DC means
removed. After initial acquisition, energy is averaged with a 1.5-second time constant over qualifying audio before
conversion to dB. They are not peak levels or acoustic loudness. Local beeps, transmit audio and raw modem input are
never leveled.

### Controller

The audio task owns the controller and caller history. A block below -55 dBFS does not update the gain or history.
This is a level gate, not a voice classifier: sufficiently loud noise can pass it. Lost and concealed decoder frames
use the current gain but do not teach it. The first 15 qualifying blocks (300 ms of active audio) acquire with a
maximum gain change of 3 dB per block, using the cumulative mean energy of those blocks. Later blocks use an
exponential energy average with weight 1/75 for each new block (about 1.5 seconds of active audio). Boost then moves at no more than about 1 dB per second of active audio. Attenuation can move up to 1 dB per
block, so a quiet lead-in or stale caller estimate cannot leave a loud voice boosted for seconds. Both directions
follow the averaged input, rather than individual blocks. An error within 0.5 dB holds the gain.
The controller, the debug link readings and the caller history use this same input estimate. Pauses and concealed frames freeze the
averages and the requested gain; normal syllable dynamics remain in the output.
Gain is bounded to -24 through +24 dB. Samples are ramped within each block; a peak ceiling of -1 dBFS overrides the
ramp immediately when necessary. The target is best effort when the gain bounds or safety ceilings intervene.

An independent raw-RMS ceiling protects playback from corrupt blocks and stale boost before the averaged controller
settles. It includes DC energy and applies even to gated, lost or concealed frames. During the first 15 qualifying
speech blocks it caps each output block at the configured target. After acquisition it allows about 6 dB above the
target to preserve normal syllable dynamics. It limits both ends of the sample ramp immediately and records the
applied scale without teaching the gain estimate or caller history. RMS is rounded up and gain down so integer
rounding cannot weaken the ceiling. The existing -1 dBFS peak ceiling also applies. This bounds the loudness of
corrupt audio; it does not repair it. Off remains bit-exact.

Ten entries remember the most recently heard source IDs across the digital modes. The key is mode, source ID and a
network scope when supplied by the call path. Unknown source ID 0 never occupies an entry. After five qualifying
blocks, a smoothed input level updates the history and the mode's fallback. Pauses and concealment never replace it.
At the next call, the target and remembered input level determine the initial gain. Unknown callers start from the
mode's last stable input level, or unity without history. A late identity labels the running estimate without a gain
jump. History is RAM only and clears at boot. Changing the target preserves useful input-level history.

## 3. Settings

Settings byte 430 `rx_audio` holds both choices: bits 0-2 the leveling choice, bits 3-5 the EQ preset, bits 6-7
kept 0 ([settings-store.md](settings-store.md)). A value out of range reads as 0. A record written before the
byte reads Off and Flat. Settings > Sound has the rows "Voice leveling" and "Voice EQ" (`UI_SET_VOICE_LEVELING`,
`UI_SET_VOICE_EQ`).

## 4. Debug link section 55, `rxaudio`

The section has its keys only in a build with `CONFIG_BENCH_VIEWS`; any other answers `bench_views.built=0`
([debuglink.md](debuglink.md) 3.7).

| Key | Meaning |
|---|---|
| `rxaudio.built` | 1 when the build has `CONFIG_RX_AGC` or `CONFIG_VOICE_EQ`. |
| `rxaudio.level` | The stored leveling choice, 0 (Off) to 4. 0 when `CONFIG_RX_AGC` is off. |
| `rxaudio.eq` | The stored EQ preset, 0 (Flat) to 4. 0 when `CONFIG_VOICE_EQ` is off. |
| `agc.built` | 1 with `CONFIG_RX_AGC`. When 0, no `agc.<m>.*` keys follow. |
| `agc.<m>.enabled` | 1 when mode m's leveler is on. Modes: 0 DMR, 1 P25, 2 NXDN, 3 YSF DN, 4 YSF VW. |
| `agc.<m>.input`, `.output` | Level in whole dBFS before and after leveling, as the voice plays after the EQ and before the board gain and user volume (-96 to 0). |
| `agc.<m>.gain` | The gain applied, in whole dB (-48 to 48). |
| `agc.<m>.valid` | 1 when the reading is a current reading, not an old one. |
| `agc.<m>.acquiring` | 1 while the leveler is still converging. |
| `agc.<m>.cached` | 1 when it started from a remembered caller's gain. |

The keys read atomic snapshots and never start audio or transmit.

## 5. Voice EQ

`core/dsp/voice_eq.[ch]` runs biquad filters at 8 kHz (Q14 coefficients). The block is taken down 6 dB first so the
boosts fit in 16 bits, then the limiter's set gain gives the 6 dB back, plus the preset's make-up with leveling Off
(section 1). The presets were designed from the standard biquad formulas and tuned by ear. Flat bypasses the stage.

| Preset | Filters | Make-up |
|---|---|---|
| 0 Flat | none | 0 dB |
| 1 Clean | high-pass 300 Hz; shelf -4 dB at 2.5 kHz | 0 dB |
| 2 Mid | high-pass 250 Hz; peak +5 dB at 600 Hz, Q 0.8; shelf -4 dB at 2.5 kHz | 0 dB |
| 3 Boost | high-pass 300 Hz; peak +5 dB at 800 Hz, Q 0.7; shelf -3 dB at 2.8 kHz | +4 dB |
| 4 Max | high-pass 350 Hz; peak +6 dB at 1 kHz, Q 0.7; shelf -6 dB at 2.7 kHz | +8 dB |

Measured response with the make-up, on the host with sine input:

| Preset | 150 Hz | 600 Hz | 1 kHz | 3 kHz |
|---|---:|---:|---:|---:|
| Clean | -12.3 dB | -0.3 dB | -0.1 dB | -3.5 dB |
| Mid | -8.9 dB | +4.9 dB | +2.7 dB | -3.4 dB |
| Boost | -8.0 dB | +8.0 dB | +8.4 dB | +2.1 dB |
| Max | -6.7 dB | +11.2 dB | +13.9 dB | +3.8 dB |

The filter state resets when the preset changes and when no voice plays, so a change brings no burst. The reset
itself is a one-sample step in the output.

## 6. Verification

`tests/host/rxAgcTest.c` checks bypass, acquisition, target changes, noise gate, concealment, peak protection, caller
reuse, ten-entry eviction, late identity, separation of modes and scopes, syllable-level stability, energy averaging,
sustained level changes, gain-rate bounds and recovery from a quiet lead-in or stale cached boost at low targets.
A -33 dBFS target sweep covers inputs from -40 through -15 dBFS, all modes and fresh, cached, fallback and concealed-startup histories:
actual PCM reaches within 0.5 dB of target by 300 ms and stays steady. Fault injection covers full-scale alternating
samples, positive and negative DC rails, impulses, silence, random data and biased signals, both as good and
concealed frames. Every startup block stays at or below the target; sustain blocks stay within the 6 dB guard. Playback integration tests exercise the
real voice callbacks. Hardware playback, timing and sound quality remain untested until an owner runs the HIL checks.

`tests/host/voiceEqTest.c` and `tests/host/rxVoiceTest.c` cover the EQ and the chain, and the voice engines' playback
tests run it in their audio callbacks: the response table above within 0.5 dB, Off and Flat bit-exact, full-scale input never
overflowing. With leveling on, Clean and Max play within 1 dB of Flat while the voice is inside the leveler's 24 dB
of reach. A preset's filters move the edge of that reach by their gain on the voice (Clean's bass cut by up to about
2.5 dB), so near the edge Clean can play up to about 2.5 dB under Flat. Past it, each preset plays as Flat plays the
voice that preset's filters make. Leveled is never
quieter than Off, and the leveler given a halved block matches the full block's gain, levels and ceilings. A block
played while leveling is being turned off plays exactly as one after the change. `tests/hil/test_rx_audio.py` reads
section 55 on a radio.
