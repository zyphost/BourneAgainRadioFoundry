<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 The RadioFoundry Authors -->
# Screensaver time: the rain, then dark (short design)

A small change. The owner chose it (2026-12-13, "option 1"), after the design was shown in the conversation.

## Intent

On both of the owner's handhelds (B1, B2 as in the YSF design) the keypad's lights share the display's backlight:
on B1 the line its pin map calls the keypad backlight (GPIO 0x28) was driven high and low on a radio and the keys
didn't change; on B2 the keys go dark when the screen does. The screensaver's rain runs at the dim level and never
goes off (`docs/spec/ui.md` 2.6, Light), so the keys stay lit for as long as it runs. The owner wants the keys dark
while the radio sits idle. With a shared light, the only way is for the screen to go dark too, after a while.

## Goals

- Settings > Display, after the rain's rows: **Screensaver time**, values No limit (default: today's behavior),
  5 min, 15 min, 30 min.
- After that long in the rain, the rain ends and the backlight goes off, as with Screensaver Off. The keys go dark with
  it on every radio whose keys share the backlight.
- Waking is unchanged: a key or the radio (a call, an open squelch, a banner, ...) lights the screen as it does from
  the rain or from off today. The cycle then starts over: full, dim, rain, dark.
- Generic: every radio with `CONFIG_SCREENSAVER`. No radio named in code.

## Non-goals

- A separate keypad light switch: neither radio has one (above).
- A dimmer rain: offered and not chosen.
- LED colors: dropped by the owner.

## Approaches

One sensible way: the time is a property of the screensaver, so it lives with the screensaver's settings and its
state machine (`core/ui/ui_saver.c`, `ui_saver_light`). A timer outside it (in `ui.c`'s backlight steps) would have to
know the rain's start and its wake rules a second time.

## What was decided

- **Settings:** `settings_t.saver` (offset of the fork's block; FORK.md) bits 5-6, `SETTINGS_SAVER_TIME_SHIFT` 5: 0 No
  limit, 1 5 min, 2 15 min, 3 30 min. An older record has 0 there, so it reads No limit. No byte moves; the fork layout
  doesn't change.
- **Behavior:** the time counts from the rain's start. At the time, `ui_saver_light` ends the rain and returns off;
  the screen under it is kept as today when the rain ends by a key. While dark it behaves as the off step does now.
- **UI:** a `LIST` row after Rain density, `UI_SET_SAVER_TIME` appended after the last fork id (not stored), shown
  where the other rain rows are. Text "Screensaver time"; values "No limit", "5 min", "15 min", "30 min", translated
  into every catalog.
- **Debug link:** the `saver` state already shows; add the time setting and the remaining seconds to the view section
  that holds the screensaver's keys (append only).
- **Cost:** well under 1 KB, under `CONFIG_SCREENSAVER` (no new switch).
- **Docs:** `docs/spec/ui.md` 2.6 (the Light row and a Time row), `docs/spec/settings-store.md` (the bits), the user
  docs' Display settings, CHANGELOG entry, FORK.md if a fork number is added.
- **Tests:** uiFlowTest flows: with Rain and 5 min, the rain shows, then after 5 min of simulated time the backlight
  is off and the screen isn't `saver`; a key then wakes to the screen under it; with No limit the rain still shows
  after 30 min; the setting survives power off; an older record reads No limit (settingsTest). The gallery's
  Display page regenerates; only its PNGs that show the new row change.

## What's left to the builder

The exact view key names, where the remaining time is kept, and the test names.
