<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 The RadioFoundry Authors -->
# Hotspot call history: design

Short design for a small change, approved by the owner on 2026-12-22.

## Intent

While the radio runs as a hotspot, its screen shows only the current or last call. The owner wants to see who has
been on the hotspot recently, at a glance, on the hotspot screen itself. Room callers matter most: the hotspot's
Self Only setting lets only the owner's own callsign through from the air.

## Goals

- The hotspot screen lists recent callers below its existing lines, newest first. The first row is the current or
  last call, the line the screen shows today. Each earlier caller gets a row with "Net" or "RF" and how long ago.
- A caller heard again moves to the top instead of taking a second row. The label shows where the caller was last
  heard from.
- Rows fill the free space of the screen, about 8 on a 240x320 display. A screen with no room keeps today's single
  line.
- YSF rows show the callsign. DMR rows show the caller's DMR ID, as the current line does today (see "Left to the
  builder").
- The list survives stopping and starting the hotspot and clears when the radio restarts. It is RAM only: nothing is
  stored.
- **The screen wakes for a hotspot call** (the owner, added during the design): while a call is on the air through the
  hotspot (RF going up or a room call coming down), the backlight stays on, as it does for a call the radio receives
  on a channel. The Backlight Dim and Off timers run from the end of the call. Today `radio_view_wakes()` returns
  false in hotspot mode on purpose ("the host's traffic"); the owner wants to see an active caller.
- **The wake is a setting** (the owner: a lit screen costs battery on a busy room): Settings > Display > "Wake for
  hotspot calls", Off or On, **Off by default**. Off keeps today's behavior. Stored in `settings_t.disp_flags` bit 6
  (`SETTINGS_DISP_HS_WAKE`, 0x40), with the fork's next UI_SET id after `UI_SET_HOME_HISTORY`. Its own build switch,
  `CONFIG_HOTSPOT_WAKE` (= HOTSPOT), as Call history has `CONFIG_HOME_HISTORY`: off, there is no row and no wake, and
  the stored bit stays.

## Non-goals

- Menu access while the hotspot runs. The owner dropped it: hotspot mode keeps the screen and the keys.
- Adding hotspot callers to the radio's Recent list or to Home's Call history.
- A separate history page behind a key.

## Anti-goals

- Flash creep on radios that are short of flash. The list goes behind a build switch that is off where it doesn't
  fit.
- A screen that never sleeps on a quiet hotspot, or that ignores the Backlight Dim and Off settings.
- Any load on the hotspot path. The list is UI-only: no change to the hotspot engine, the host link task or the radio
  core, and no flash reads while the screen draws.

## Constraints

- A build switch, `CONFIG_HOTSPOT_HISTORY` (`config/features.mk`, `core/config.h`, `docs/build-config.md`). It needs
  `CONFIG_HOTSPOT` and defaults to it, and is off in a board's `config.mk` where the image doesn't fit. The MD-9600 had
  92 B free on 2026-12-22. The build stays clean with the switch off.
- Guard each definition with the same condition as its callers (AGENTS.md). Home's history row drawing
  (`draw_history_row`, under `CONFIG_HOME_HISTORY`) may be shared by widening its guard to both switches.
- New text a user reads is translated into every catalog. Ages reuse `sb_age`, and "Net " / "RF " exist already.
- The list logic is host-tested: push, move to top, order, capacity, ages. A gallery scene shows the hotspot screen
  with a filled list (`uiSim`), and a `uiFlowTest` flow draws it.
- Docs: `docs/spec/ui.md` (a section on the hotspot screen's list), `docs/user/14-hotspot.md` and its zh page,
  `CHANGELOG.md`, and the feature matrix through `tools/boards.py docs`. Generic docs name no radio.

## Approaches

1. **A list on the hotspot screen (chosen).** It is always visible and needs no keys. It is the cheapest option, and
   the screen already has the room.
2. A separate history page behind a key. It holds more rows, but needs a key press and more code. Only worth it for
   radios with small screens.
3. Feeding hotspot callers into the radio's Recent list. That list is in the menu, so it can only be seen after the
   hotspot stops. It misses the point.

The owner picked 1.

## Decided

- Layout as sketched to the owner:

  ```
   READY
   441.000 MHz
   YSF 8W
   Net VK2HSW          now
   Net KG0AKP          12s
   RF  KF0ZYR           2m
  ```
- A caller's age reads "now" while their call is on the air (going up or coming down), then counts from the end of
  that call. (Builder's proposal, accepted with the layout.)

## Left to the builder

- Where the list lives. Proposed: the UI keeps it, updated from `hotspot_get_view()` on each frame where the hotspot
  screen is drawn. A new caller, or a different source, starts or moves an entry. The engine stays as it is.
- The capacity: enough rows for the tallest screen, and no more.
- DMR names: show the caller's callsign or name from the ID database only if it can be looked up once per new caller
  from the UI task, safely and cheaply. Otherwise show the ID, and say which in the PR.
