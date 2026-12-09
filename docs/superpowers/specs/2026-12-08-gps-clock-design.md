<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 The RadioFoundry Authors -->
# GPS clock on the OK menu: design

Short design, approved by the owner on 2026-12-08 ("approve. build it with SDD").

## Intent

The owner wants to see the date and time quickly, from GPS when it has a fix. The status strip and the hint row
have no room. The owner proposed a line above item 1 of the OK menu (the Hub: 1 Contacts .. 7 Settings), one key
press from Home.

## Decided by the owner

- UTC by default.
- An option for an offset, plus or minus, set by hand.

## Proposed in the approved design (my calls, approved)

- The line sits above item 1 of the Hub and reads `2026-12-08 19:42 UTC`; with an offset, `2026-12-08 13:42 UTC-6`.
  The date rolls over at local midnight. Hours and minutes only.
- With no GPS time the line stays and reads "No GPS time", so the menu rows don't move.
- Source: fresh GPS time, else NMEA from a computer over USB: the sources the satellite tracker uses.
- The offset is in Settings > Location: -12:00 to +14:00 in 15-minute steps, default 0 shown as "UTC". No daylight
  saving rules: the owner changes it twice a year.
- Stored in settings byte 427, the last spare one, which exists only once PR #19 is merged: this branch builds on
  `feat/watch-slots` and merges after it.
- Switch `CONFIG_GPS_CLOCK`, on wherever `CONFIG_GPS` is. A radio without GPS gets no line.
- Host tests (with a fix, without, offsets across midnight), gallery screens, translations, docs, CHANGELOG.

## Builder's calls (made while planning, after approval)

- **The line is the Hub's list body** (`ui_scr_def_t.body`), not a row. The body is drawn above the rows on every
  draw and the rows scroll under it, so the clock stays in view on a small screen. A new screen flag,
  `SF_BODY_LINE`, draws it without the separator other bodies get: on a 160x128 panel the separator's 2 px would
  push "7 Settings" off. A shorter panel (160x120 with an inset) still scrolls to its seventh row.
  Row indexes, numbers, digit keys, focus and the "0 Last caller" row of a radio without CONTEXT are unchanged. Cost:
  a body is drawn in the text color, so "No GPS time" is not dimmed as the approved design said.
- **Only with a fix.** The owner asked for the time "when GPS has a fix". A receiver's clock before its first fix can
  be wrong, and NMEA carries a time in a void RMC. So the line uses a new `position_utc_fix()`: the same sources and
  60 s staleness (`POSITION_STALE_MS`) as `position_utc_fields()`, but only while that source has a position fix.
  The satellite tracker keeps `position_utc_fields()` unchanged.
- **The minute shown is the last sentence's.** Sentences arrive once a second; there is no interpolation. When
  they stop, the line keeps the last minute for up to 60 s, then reads "No GPS time".
- **Date left, time right** (the owner, 2026-12-09, after seeing it on the radio): the date at the left edge and the
  time with its zone at the right edge, a space apart at the least. The line's text joins them with two spaces, as
  hints do, and `SF_BODY_LINE` draws the two groups at the edges.
- **Fit.** First `2026-12-08 13:42 UTC+5:30`; if wider than the screen, `12-08 13:42 UTC+5:30`; then
  `13:42 UTC+5:30`. The body word-wraps and never shortens, so the code picks the form that fits.
- **Only on a radio with a GPS receiver** (`board_has_gps()`). Without one, the Hub has no body and looks as before.
  The GPS setting off still shows the line ("No GPS time").
- **Setting.** Settings > Location > "Time offset", after the existing rows. Values: "UTC", "UTC-6", "UTC+5:30",
  "UTC+14". The settings API value is minutes (-720..840, step 15); the byte holds quarter hours as `int8_t`
  (-48..56). A stored byte outside that range reads as 0.

## Goals

- Date and time on the OK menu, one press from Home, with the GPS fix.
- UTC unless the owner sets an offset.

## Non-goals

- Daylight saving rules, time zone names, the radio's real-time clock, setting a clock, seconds.
- The time on Home or in the status strip.
- A radio whose GPS has never been seen to get a fix (one of the owner's two).

## Anti-goals

- A wrong time shown as if right (hence the fix requirement).
- Menu rows that move or change number.
- More flash than needed on the owner's fuller radio (98 % full): everything behind the switch.

## Approaches considered

| Approach | Trade-off | Verdict |
|---|---|---|
| Hub list body | Always in view, no index changes; text color only | Chosen |
| Info row at index 0 of the Hub | Can be dimmed; shifts every index, scrolls out of view on small screens, sits beside the few-key "Last caller" row | Not chosen |
| Quick grid title, status strip or hint row | No room (owner) | Ruled out by the owner |
