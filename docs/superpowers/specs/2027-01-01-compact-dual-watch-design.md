<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 The Bourne Again RadioFoundry Authors -->
# Compact dual watch: design

Short design for a small change, approved by the owner on 2027-01-01.

## Intent

With two channels, dual watch draws two big panels and has room for few calls. With three to five slots Home is a
list, one row per slot, and the calls heard fill the rest. The owner wants that list with two channels too, to see
more of the call history, and a status strip that reads the same for any number of slots.

## Goals

- The status strip says **W2** with two channels, as it says W3, W4 and W5 with more, whatever the new setting.
- New setting, Settings > Talk > **Compact dual watch**, Off by default. On: with two channels Home is the list.
- In the list the two channels are **1 and 2**, as slots are, also in the `#` actions and in messages.
- The keys do what they do with two channels: Left selects the first, Right the second, and so on.
- The list keeps as many calls as it has room for: 9 or 10 on a tall display, 4 on a small one, which the two panes
  leave room for one. Three to five slots get the longer list too. (First proposed as 12 and 6; the screens show
  fewer.)
- Large text still takes over the screen.

## Non-goals

- Changing the two panels, or what the radio core does.
- A build without watch slots (`CONFIG_WATCH_SLOTS=n`) changes nothing: its strip says DUAL.

## Approaches

1. **A setting that hands the pair to the list Home that is there** (chosen). Least code; the big panels stay for
   those who like them.
2. Always the list with two channels. No setting, but the panels, easier to read from a distance, would be gone.
3. A second compact screen for two channels. A copy of the list with other names: two things to keep alike.

## Decisions

- Switch `CONFIG_WATCH_COMPACT` (= `WATCH_SLOTS`). Off: no setting row, four calls kept, the strip still says W2.
- Stored in `settings_t.watch_flags` bit 1 (`SETTINGS_WATCH_COMPACT`, 0x02); UI_SET id after `UI_SET_HOTSPOT_WAKE`.
- Calls kept: 10 where the frame buffer is that of a tall 16-color panel, else 4 as before (56 bytes each).
- A radio with two receivers hears both channels: the list marks RX on each row and plays the selected one.
- Stopping a compact pair leaves the radio on the selected channel, as now; only the message has the number.
- A radio whose flash can't hold it leaves it out of its default build, as with other fork switches.
