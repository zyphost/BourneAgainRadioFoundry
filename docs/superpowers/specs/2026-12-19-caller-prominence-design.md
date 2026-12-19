<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 The RadioFoundry Authors -->
# A bigger caller on Home (short design)

A small change, the first of two pull requests (the owner's choice "A", 2026-12-19). The second adds the code-editor
color themes (`2026-12-19-code-themes-design.md`) and builds on this one.

## Intent

The owner's photo of Home during a YSF call: the caller's callsign sits in the small font on the last line, under the
signal meter, and is hard to read at arm's length. The owner wants callsigns "much more prominent", above all on the
single-channel Home screen. On DMR the call screen already shows the caller large, but as a number (9993441): no DMR
ID database is loaded, and the callsign the caller sends in their talker alias only shows small, in quotes, lower
down.

## Goals

- **Home, a P25, NXDN or YSF call coming in:** the caller line under the signal meter uses the talk line's font
  (`ui_layout.medium`, the font of "→TX DG 00 DN") wherever the activity area holds two lines of it
  (`activity_h >= 2 * medium->h`). Elsewhere it stays in the small font, as today. The meter and its dBm line stay.
- **Home, idle, the last call heard (DMR and YSF):** the caller (name or callsign) uses the same font wherever
  `activity_h >= medium->h + small->h`. The "TG 91 11s ago" / "10s ago" line under it stays small and dim. The
  one-line layout for short areas is unchanged.
- **YSF caller text without the voice mode:** "QE0CGR 12.3 km NE", not "DN: QE0CGR 12km". The "DN: " and "VW: "
  prefixes go from Home (live and last heard) and from the dual watch panes. "DATA: " stays, because a data
  transmission isn't a voice call. The Heard list keeps every prefix.
- **P25 and NXDN:** the caller's ID never gives way before the destination. Today, when "ID 1234567 → TG 31665" is
  too wide, the ID goes first; in the bigger font that happens on a 160 px display. New order: the full line, then the caller
  alone ("ID 1234567", with the ENC marker), then the caller cut to fit.
- **DMR, a caller with no name:** when neither the codeplug's contacts nor the DMR ID database name the caller's ID,
  the first word of their talker alias (up to a space or a comma) becomes the name shown. It counts once the word is
  complete: a space or comma follows it, or the alias is complete (`dmr_caller_t.alias_complete`). A partial word
  ("Q2P") never shows.
  - This is resolved where the radio names a caller (`radio_sm.c` `copy_call`, into `radio_dmr_call_t.src_name`),
    for the current call and the last call heard. Every screen that shows the caller then agrees: the call screen,
    Home's last heard, the dual watch panes.
  - On the call screen, the ID then moves to the line under the big name, as it does for a contact today. The quoted
    alias line is left out when it is the same text as the name shown.
  - Only with `CONFIG_DMR_TALKER_ALIAS`; without it nothing changes.
- **Generic:** the font choice follows `ui_layout`, so every radio with room gets it. No radio named in code.

## Non-goals

- The DMR call screen's layout: the owner keeps it ("I'm not suggesting we change that").
- Scrolling or alternating lines: the caller fits without them.
- Colors: the second pull request.
- Loading a DMR ID database: the owner can load one with the web Codeplug Editor.
- The Heard list and other lists.

## Anti-goals

- Losing the signal meter or its dBm reading on Home.
- A partial callsign shown large during the first seconds of a call.
- Any change on a screen that has no room for the bigger font (it keeps today's layout).

## Approaches

| Approach | Trade-off | Outcome |
|---|---|---|
| A call screen for P25, NXDN and YSF that takes over Home, as DMR's does | Largest text; hides the channel and the meter | The owner doesn't want it |
| The caller line in the talk line's font, under the kept meter | Fits the caller and its distance on a 160 px display (about 20 characters) | **Chosen** by the owner |
| Scrolling or alternating the caller with other lines | Room for long text; motion on Home | Not needed |

Where the DMR alias name is resolved (my call): in the radio state machine, beside the contact and ID database
lookups, rather than on the call screen only. One place, and every screen shows the same name. The throwaway spike
(branch `spike/code-themes`, f4eb2f15e) did it on the call screen only.

Packaging (the owner's choice): this pull request first, the color themes second.

## What's left to the builder

- Whether `sb_ysf_caller` takes a flag or a second function drops the prefix.
- Check every reader of `radio_dmr_call_t.src_name` (and the `last` copy) for code that takes a non-empty name to mean
  "a saved contact" or "found in the database", and keep those cases right (for example, offering to save a contact).
- The tests:
  - Host tests in the radio core for the alias rule: a contact wins; no name and "Q2PJW Joe" gives "Q2PJW"; no name and
    a complete "Q2PJW" gives "Q2PJW"; no name and a partial "Q2P" gives "".
  - A UI test that Home's caller line uses the medium font at 160x128 and 240x320, and the small one where it doesn't
    fit.
  - The YSF caller text without the prefix, and with "DATA: ".
  - A P25 caller with a long ID and TG keeps the ID.
- The spec (`docs/spec/` for Home's activity area and the YSF caller text) and the user docs that show "DN: N1ABC".
- `CHANGELOG.md` entry; the gallery regenerated, committing only the PNGs this changes.
