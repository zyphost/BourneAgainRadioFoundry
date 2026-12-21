<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 The RadioFoundry Authors -->
# Large caller ID: a stored copy of the scaled callsign

## Why

On a 168 MHz radio with a 160x128 16-color panel, a YSF call with the YSF call screen on and Large caller ID at Max
took 100-170 ms a frame (longest 295 ms) against 5-40 ms (longest 65 ms) with Large caller ID off
(`~/Dropbox/HAM/RT3S/readings/big-caller/`, 2026-12-21). The goal before PR #37 merges is under 10 ms between the two.
The radio scales the same callsign from the font on every frame of a call, about twice a second. On the host, one 64
px "K0EHT" costs 228 us of scaling against 81 us for the rest of the frame.

## Goal

Scale a callsign once, when it first shows or its text, size, font or smoothing changes, and copy the stored result on
the frames after. The pixels drawn stay exactly the same as today.

Non-goals: a faster scaler; pre-drawn large fonts (owner asked; ruled out: 6-10 KB of flash a size, over that radio's
4.6 KB free, and no Small/Medium/Max or shrink-to-fit); changing what any screen shows.

## Approaches

1. **Stored copy (chosen by the owner, 2026-12-21).** The scaler's output as ink levels in a RAM buffer; later frames
   copy it. Cost: RAM, no flash beyond the code.
2. Faster scaler: no RAM, probably 3-5 times faster, likely still over the goal.
3. Pre-drawn larger fonts: too much flash (above).

## Design

- `core/ui/gfx_scale.c` gets the stored copy, generic: `gfx_scaled_t` holds the caller's buffer and its size, the key
  (font, text, cell height, smoothing) and the ink: 2 bits a pixel with smoothing (levels 0..3 as the font's edges,
  `(c * 3 + 128) / 256`), 1 bit without (ink from coverage 128). A text whose ink doesn't fit the buffer is drawn
  directly, as today.
- Drawing from it: a row's solid runs as one `gfx_fill` each, edge levels through `gfx_pixel_edge`. Color and position
  are not part of the key; edges blend with what is on the screen when drawn, as today.
- A count of the times the font was scaled into it, for the host tests and the debug link (`ui.big_scaled` in the
  `link` section, beside `ui.draw_us`).
- `ui_big_caller_draw` uses one static copy of `BIG_CALLER_STORE_BYTES` bytes: `GFX_FB_BYTES / 4` unless a board sets
  it (a 2-bit copy of half a 16-color screen). 2,560 B on a 160x128 panel, about 9 KB on a 240x320 one. All under
  `CONFIG_BIG_CALLER`.

## Left to the builder

Names, the run scan, where the copy's count is read for the debug link.
