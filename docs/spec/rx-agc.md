<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 The RadioFoundry Authors -->

# Receive voice leveling and EQ

Voice leveling evens out the loudness of decoded digital speech, so quiet and loud callers come out at a similar
level. Voice EQ shapes the tone of the same speech with a preset. Both run on the decoded voice of every digital mode
before local sounds and the user's volume.

## 1. Debug link section 47, `rxaudio`

The section answers in every build ([debuglink.md](debuglink.md) 3.7).

| Key | Meaning |
|---|---|
| `rxaudio.built` | 1 when the build has `CONFIG_RX_AGC` or `CONFIG_VOICE_EQ`. |
| `rxaudio.level` | The stored leveling choice, 0 (Off) to 4. 0 when `CONFIG_RX_AGC` is off. |
| `rxaudio.eq` | The stored EQ preset, 0 (Flat) to 4. 0 when `CONFIG_VOICE_EQ` is off. |
| `agc.built` | 1 with `CONFIG_RX_AGC`. When 0, no `agc.<m>.*` keys follow. |
| `agc.<m>.enabled` | 1 when mode m's leveler is on. Modes: 0 DMR, 1 P25, 2 NXDN, 3 YSF DN, 4 YSF VW. |
| `agc.<m>.input`, `.output` | Level in whole dBFS before and after leveling, before user volume (-96 to 0). |
| `agc.<m>.gain` | The gain applied, in whole dB (-48 to 48). |
| `agc.<m>.valid` | 1 when the reading is current speech, not an old one. |
| `agc.<m>.acquiring` | 1 while the leveler is still converging. |
| `agc.<m>.cached` | 1 when it started from a remembered caller's gain. |

The keys read atomic snapshots and never start audio or transmit.
