<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 The Bourne Again RadioFoundry Authors -->
# Compact dual watch: implementation plan

**Goal:** dual watch of two channels drawn as the slot list, by a setting, with a longer list of calls.

**Spec:** [2027-01-01-compact-dual-watch-design.md](../specs/2027-01-01-compact-dual-watch-design.md). Carried out in
one session, tests first, with one fresh review of the whole branch at the end.

**Architecture:** `ui_dual_t.compact` holds the setting. `ui_dual_list(d)` (more than two slots, or compact) decides
how dual watch looks and is worded. `MANY()` in `ui_dual.c` (more than two slots) keeps deciding what the keys do.

## Global constraints

- Two channels with the setting off look and behave as before, except that the strip says W2.
- A build with `CONFIG_WATCH_SLOTS=n` is unchanged. One with `CONFIG_WATCH_COMPACT=n` changes only the W2.
- No new translated text but the setting's label.

## Review focus

- The setting turned on or off while dual watch runs: names, rows and bars follow at once.
- Stopping on the second channel and starting again: the radio's channel is then slot 1, as it is A today.
- Two receivers with a call on each channel.
- A third slot added to a compact pair and removed again.
- Large text on, and Caller ID size Large, with the compact pair.

## Tasks

- [x] 1. Setting: switch, `UI_SET_WATCH_COMPACT`, `watch_flags` bit 1, Talk row, applied at start.
  Test: `radioCoreTest` (the bit alone changes, an older record reads Off); a flow that turns the row on.
- [x] 2. Strip: W2 to W5. Test: `uiFlowTest` W2 with two slots; DUAL in the build without watch slots.
- [x] 3. List for two: Home, hint, tags, bars, `#` actions, messages, picker. Test: `uiFlowTest` rows with the setting
  on, each against the same row with it off.
- [x] 4. Calls: 10 on a tall 16-color panel, else 4; the list shows as many as fit. Test: twelve calls on each display.
- [x] 5. Gallery scenes, specs, manual, translations, `FORK.md`, `CHANGELOG.md`, feature matrix, flasher tables.
- [x] 6. Sizes on every board, switch-off builds, host suite, review, pull request.
