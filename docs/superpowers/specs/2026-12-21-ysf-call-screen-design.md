<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 The RadioFoundry Authors -->

# YSF call screen: design

A short design, approved by the owner on 2026-12-21. It extends the Large caller ID work
(`2026-12-20-big-caller-design.md`) in the same pull request.

Later the same day Large caller ID became Caller ID size, Small or Large, without scaling (that design's note). The
callsign on this screen is in the layout's large font at both sizes.

## Intent

The owner uses YSF most. During a DMR call the screen turns into a call screen: the caller large, then the ID and slot,
the alias, the talkgroup and the signal. During a YSF call the single-channel view stays Home, with the caller on one
line under the meter, which on a 160x128 panel leaves no room for a larger callsign. The owner wants the DMR-style call
screen for YSF calls, behind a toggle of its own.

## Decisions (the owner's)

- A new toggle, Settings > Display > **YSF call screen**, On / Off, Off by default, under Large caller ID.
- On: a YSF voice call that plays takes over the screen the way a DMR call does. When the call ends, Home comes back
  with its last-heard lines.
- Off: YSF as today.
- YSF only for now: P25 and NXDN keep Home. Dual watch is unchanged.

| YSF call screen | Large caller ID | During a played YSF voice call |
|---|---|---|
| Off | either | Home, as today |
| On | Off | the call screen, the callsign in the layout's large font (as the DMR call screen with Large caller ID off) |
| On | On | the call screen, the callsign as large as fits (the DMR call screen's large callsign) |

## The screen (as the DMR call screen)

```
[RX] HS YSF               the title: the channel's name
 Q1ABC                    the callsign
 DN  DG-ID 12  late       voice type, the call's DG-ID, entered without its header
 12.3 km NE               the caller's position, when sent: how far and which way, else where
 ▮▮▮▮▮▮▮▯▯▯   -55 dBm     the signal, when there is room
 PTT replies              the hint
```

- Shown while a YSF voice call (DN or VW) plays: `RADIO_YSF_RX` and `RADIO_YSF_PLAYED`, not data, not a call on
  another DG-ID, not while transmitting (Home's TX view stays), not in hotspot mode.
- Before the callsign is heard, the caller line reads as Home's does today ("DN: ?") in the large font; the large
  callsign takes over once it arrives.
- The callsign drawn large follows the Large caller ID rules: the room between the title and the lines that stay, at
  least 1.5 times the large font, never cut. A callsign the rule can't enlarge is drawn in the large font, fitted.
- Large text: the call screen is none of its views, so it shows with Large text on, as the DMR call screen does.

## Build and storage

- `CONFIG_YSF_CALL_SCREEN`, on wherever `CONFIG_YSF` is (off when YSF is off).
- `settings_t.disp_flags` bit 2, `SETTINGS_DISP_YSF_CALL` (0x04): no new settings byte.
- `UI_SET_YSF_CALL_SCREEN` after `UI_SET_BIG_CALLER`.
- Translations: es "Pantalla de llamada YSF", fr "Écran d'appel YSF", it "Schermata chiamata YSF", zh "YSF 通话屏幕".

## Approaches considered

- Only with Large caller ID on (no toggle of its own): fewer rows, but ties the layout to the size; the owner asked for
  a toggle of its own.
- Always (no toggle): changes YSF for every user and moves away from upstream's Home.
- Keep Home and give the caller the channel block's room: less code, but neither Home nor a call screen.

## Left to the builder

The helpers to share with the DMR call screen, the simulator key for the toggle, and how the tests reach the screen
(the gallery's simulator is built without YSF: flow tests with the layout check instead of gallery images).
