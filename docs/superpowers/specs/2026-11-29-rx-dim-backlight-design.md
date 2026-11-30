<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 The Bourne Again RadioFoundry Authors -->

# Dim during receive: design

Status: approved by the owner, 2026-11-29. Size: a small change. Upstream issue: #1122 (fixed in this fork only).

## Intent

On the UV380 family (the owner's RT3S), the screen jumps to full brightness while a call is received, whatever
Brightness says. At night that is blinding. The jump is deliberate: the 2 kHz backlight PWM reaches the audio through
the synthesizer with a carrier present, and faster rates don't dim at all (the backlight stage keeps the LEDs lit
about 38 us after each pulse; `boards/uv380_family/backlight_uvf.h`, `docs/spec/hardware-dm1701.md` 9.4). So the fix
is a choice, not a new rate.

## Behavior

- **Settings > Display > Dim during receive**, On or Off, default Off (today's behavior). Shown only on a radio whose
  display offers it (`hal_display_t.set_backlight_rx_dim`, the UV380 family today).
- On: while receive audio plays, the backlight keeps Brightness's 2 kHz PWM. The cost, said in the docs: a faint tone
  on a weak FM signal, and possibly a few more errors on a weak DMR one.
- Transmit always holds the backlight fully on, whatever the setting: PWM during transmit puts sidebands in the
  adjacent channel.
- Saved with the settings, so it survives a power cycle and a reflash.

## How (my calls)

- `hal_display_t` gains one optional hook, `set_backlight_rx_dim(bool dim)`. The UI calls it at start and on change.
  A board without it shows no row.
- `backlight_uvf.h` gains a pure `uvf_bl_quiet(tx, rx_open, rx_dim)`: the pin is held only for TX, or for receive
  audio without the setting. A new host test checks it with `uvf_bl_compare`.
- Storage: `settings_t.disp_flags` takes `reserved11[1]` (offset 407, the last spare byte), bit 0
  `SETTINGS_DISP_RX_DIM`. An older record reads 0: Off. The other bits are free for later display flags.
- `UI_SET_RX_DIM`, after `UI_SET_STANDBY_BLINK_S`, before `UI_SET_COUNT`. Both are fork-owned (FORK.md).
- No build switch: it is a few dozen bytes.
- The simulator offers the hook on its 160 px color classes (the UV380 family's), so the row shows there and the
  flows test it.

## Tests

- `backlightUvfTest`: `uvf_bl_quiet` for every tx, rx_open, rx_dim combination; `uvf_bl_compare` dims for 40 % with
  quiet false and is fully on with quiet true.
- `settingsTest`: `disp_flags` at 407.
- `uiFlowTest`: the row toggles `set<id>` and the hook's last value, on a 160 px class; it is hidden on the 240 px
  class and on 128x64.
- On the RT3S (the owner): Brightness 40 %, On: FM receive weak and strong, DMR through the hotspot (the screen stays
  at 40 %; listen for a tone), then a transmit (full brightness). Off: today's behavior.

## Docs

`docs/user/17-settings.md` (and zh), `docs/spec/hardware-dm1701.md` 9.4, `docs/spec/settings-store.md`, FORK.md
(byte 407, the UI id), CHANGELOG.md.
