<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 The RadioFoundry Authors -->

# Large caller ID sizes: design

A short design, approved by the owner on 2026-12-21 ("option B ... go ahead and build it"). It extends the Large
caller ID work (`2026-12-20-big-caller-design.md`) in the same pull request.

## Intent

On a wide display the large callsign fills the screen. Some users want it larger than usual but not that large, so
Large caller ID gets sizes instead of On and Off.

## Decisions (the owner's)

- Settings > Display > Large caller ID: **Off, Small, Medium, Max**, Off by default.
- Max: as now, the largest size that fits.
- Small: half of Max. Medium: three quarters of Max. The share of Max (option B), not a multiple of the usual text
  size (option A, not chosen).

## The size

- The screens keep their layout decisions on Max: whether the large callsign shows at all (Max at least 1.5 times the
  font the screen uses for the caller), whether dual watch keeps its history line, whether the DMR call screen keeps the
  rest of the name. Then the level sets the height drawn, centered in the same room.
- The height drawn: Max times 1/2 (Small), 3/4 (Medium) or 1 (Max), never under 1.5 times that font (the floor the
  large callsign has today) and never over Max. A level never turns the large callsign off where Max shows it.
- Applies everywhere Large caller ID does: the DMR and YSF call screens, Home (YSF, P25, NXDN), dual watch.

## Storage

- `disp_flags` bit 1 stays "on". Bits 3-4 hold the size: 0 Max, 1 Small, 2 Medium (3 reads as Max). A record from
  before the sizes, with bit 1 set, reads Max: the radios that have it on keep what they show.
- `UI_SET_BIG_CALLER` takes 0 Off, 1 Small, 2 Medium, 3 Max. Turning it off clears the size bits too.
- The simulator's `bigcaller:` key takes `small`, `medium`, `max`; `on` stays Max.

## Approaches considered

- A multiple of the usual text size (2 and 3 times): the same size for every caller at a level, but the owner chose
  the share of Max.
- Scaling inside the size rule: the layout decisions would change with the level (dual watch would drop its history
  line at Small, where there is more room for it, not less).
- A second setting for the size: one more row for one choice.

## Left to the builder

The labels' translation keys (one key per English, `SET_VALUE_CALLER_*`), how the tests measure the drawn height.
