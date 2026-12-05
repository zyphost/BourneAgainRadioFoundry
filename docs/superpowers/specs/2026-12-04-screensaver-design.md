<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 The Bourne Again RadioFoundry Authors -->

# Screensaver (digital rain): design

Status: approved by the owner, 2026-12-04. Size: a project.

## Intent

The owner enjoys a "digital rain" screensaver (falling characters, as in the film) on another radio's custom firmware
and wants it on this fork's color radios. It is fun, not function, so it is an optional add-on: its own build switch,
and off until the owner turns it on in the menu. It was designed from the owner's description and from mockups the
owner approved (`BARF-previews/screensaver`, made with this repository's fonts); no other firmware's code was read
(clean room).

## Behavior

The backlight today goes full, then dim (a fifth) after the first time of Settings > Display > Backlight Dim/Off, then
off after the second. With the screensaver on, the off step is replaced:

```
key or call -> ON (Brightness) -> first time -> DIM -> second time -> SCREENSAVER (rain, at the dim level, until woken)
```

- **Start.** When Screensaver is Rain and the second time of Backlight Dim/Off is reached, the point where the
  backlight goes off today. The choices without an off time (the "…/dim" ones and Never) never reach it.
- **Never fully off.** While the screensaver runs, the backlight stays at the dim level.
- **Low battery.** When the battery level is low (below the board's `battery_low_mv`), the light goes off at the off
  time as today; the screensaver does not run, or stops if it is running. A forgotten radio must not drain itself. A
  board that sets no battery thresholds never reads low, so it has no such guard: the fork's radio that lacks them
  gets them first, in a separate change (below).
- **Wake by a key.** Any key brings back the screen that was showing. That first key does nothing else, as when the
  light is off today (PTT and MONITOR still reach the radio directly, as they do now).
- **Wake by the radio.** Whatever turns the light back on today ends the screensaver at once and shows the screen
  under it: a call that plays, an open FM squelch, the user's own transmission, a banner, an emergency. It must never
  hide who is calling.
- **Screen name.** The screensaver is a screen named `saver` (what tests and the debug link read).

## Settings

Settings > Display, after the existing rows:

| Row | Choices | Default |
|---|---|---|
| Screensaver | Off, Rain | Off |
| Rain color | Theme, Green, Red, Orange, Yellow, Cyan, Blue, Pink, White | Theme |
| Rain speed | Slow, Medium, Fast | Medium |
| Rain density | Sparse, Medium, Dense | Medium |

- **Theme** is the theme's Night color when a Night theme is in force (upstream's Night, which is red, or one of the
  fork's Night colors): the same color as that theme's text. Every other theme gives green.
- The named colors are the Night themes' colors: Green 0,255,0; Orange 255,150,0; Yellow 255,230,0; Cyan 0,230,255;
  Blue 80,140,255; Pink 255,96,192; Red as upstream's Night; White 230,230,230.
- Stored in the fork's spare settings bytes (`fork_reserved`, offsets 413-415, FORK.md), packed so that a stored 0
  means the defaults above: an image that never wrote them reads Off, Theme, Medium, Medium. Upstream's bytes are not
  touched.

## The look

Matches the approved mockups:

- **Grid.** Character cells of the font: 6x12 on panels narrower than 240 px, 8x16 on 240 px and wider (the owner's
  240x320 class gets characters about the size the 160x128 class shows at 6x12).
- **Drops.** Each column holds at most one falling drop. Its head is the brightest (the color blended toward white),
  and its trail fades over six steps to dark. Each drop gets its own speed, 0.6 to 1.4 times the setting's.
- **Characters.** Digits, capital letters and a few symbols, about half drawn mirrored. As the head enters a cell it
  gets a new random character, and a few visible characters change in place each frame.
- **Background.** Black.
- **Pacing.** At most 10 frames a second (one every 100 ms), on every panel; a panel that takes longer to send a
  frame (a 240x320 one fed a byte at a time needs about 0.2 s) draws as often as it can. Speed is kept in rows per
  second, so drops move as fast on a slow panel and jump more rows per frame there (the owner chose that over a
  slower, smoother rain). The rain advances by the time since its last step, and the host tests give it fixed steps.

| Setting | Value |
|---|---|
| Speed: Slow, Medium, Fast | 5, 10, 20 rows a second (each drop 0.6 to 1.4 times that) |
| Density: Sparse | an idle column starts a drop with chance 1.5% per 50 ms; trails 4-9 rows |
| Density: Medium | 4% per 50 ms; trails 6-14 rows |
| Density: Dense | 10% per 50 ms; trails 10-22 rows |

- **Palette.** At 16 colors (bpp 4) the screensaver uses at most 8: black, the head and six trail shades, claimed in
  the same order every frame (a palette entry that changes makes gfx resend the whole panel). Glyph pixels are drawn
  from the font's bitmap one by one (that is how a glyph gets mirrored), any coverage counted as ink, so an
  anti-aliased font adds no shades.
- **One-bit panels.** A one-bit panel draws the rain in ink without the fade.

## Build switch and size

- `CONFIG_SCREENSAVER`, declared like the other UI switches (`config/features.mk`, `core/config.h`), on by default.
  Off: no rows, no screen, the backlight behaves exactly as upstream's.
- Expected cost: a few KB of flash, well inside the free space of the fork's radios. Measure it and add its row to
  the feature matrix.
- tools/ci.sh's maximal build (every switch on) has under 1 KB free on the tightest 720 KB board. If the screensaver
  doesn't fit there, that board's maximal build leaves out one more switch (`MAXIMAL_SKIP`, Italian first). The images
  people flash are unchanged by that.

## Constraints

- Generic: core UI code only, no radio's name or define; the font follows the panel width.
- The rain's state machine (drops, cells, steps) lives where the host tests can run it, with no RTOS calls; it takes a
  seed, so the tests and the gallery get the same frames every run.
- The screensaver's state and its start belong to the UI behavior code (`ui_app`), not the RTOS glue (`ui.c`): the
  simulator runs only the former. `ui.c` asks it whether the screensaver is showing, to keep the light at the dim
  level and to treat the waking key as it treats a key while dark.
- Fork code stays in its own files where it can; upstream files get small guarded hooks (the backlight target, the
  wake check, the draw), so upstream changes still merge.
- Translations: every new string in every catalog (`core/ui/lang/*.po`, `site/i18n/*.json` where the site shows the
  settings), reusing existing color names where they exist.

## Before it: battery thresholds where they are missing

The low-battery guard reads the board's `battery_low_mv` and `battery_critical_mv`. One of the fork's radios reads its
battery voltage but sets neither, so it never warns of a low battery and would run the screensaver flat. A separate,
small change gives it the same thresholds as the fork's other two-cell radio (warn 6.2 V, refuse to transmit 6.0 V),
after its voltage reading is checked against a charger or meter with the owner. That also brings it the low-battery
warning and the transmit block it lacks today (owner, option A).

## Approaches

| Approach | Trade-off | Chosen |
|---|---|---|
| A. A UI screen, drawn by the UI task in place of the off state | The UI task already owns the backlight, the wake rules and frame pacing; generic for every panel; host-testable | **Yes** (builder's call; the owner handed over the how) |
| B. Drawn by the display driver or board code | Radio-specific copies, against "generic first"; no host tests | No |
| C. Its own task | RTOS calls in UI behavior code, and a second writer of the frame buffer | No |

## Tests

- **Host, the flow** (uiFlowTest): with Screensaver on, idle past the off time shows `screen=saver` with the backlight
  at the dim level; a key returns to the screen before and does nothing else; a received call ends it at once; a
  low battery turns the light off instead; an off-time-less Backlight Dim/Off never starts it; with Screensaver Off the
  light goes off as today.
- **Host, the rain.** Drops stay inside the grid; at most 8 colors used; the same seed gives the same frames; each
  speed and density moves as the table says.
- **Builds.** A build with `CONFIG_SCREENSAVER=n` (a NoScreensaver host test variant, as the fork's other switches
  have) and the firmware with it off, zero warnings.
- **Gallery.** The `saver` screen on every color class, in a fixed seed and frame.
- **HIL** (opt-in, radio only): set the screensaver and a short Backlight Dim/Off over the debug link, wait, read
  `screen=saver` and the backlight level; a key returns to Home. A `tests/hil/features.toml` entry.

## Docs

User settings page rows, the UI spec, the settings-store spec, build-config, the feature matrix, FORK.md's
fork-owned numbers, and a CHANGELOG entry.

## Left to the builder

File and function names, the random generator, the data structures for drops and cells, the bit packing of the
settings bytes (within "0 means the defaults"), how the screen fills at the start, the debug link view key's name, and
the menu row order within Display after the existing rows.
