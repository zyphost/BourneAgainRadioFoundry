<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 The Bourne Again RadioFoundry Authors -->

# Changelog

What Bourne Again RadioFoundry adds or changes on top of [RadioFoundry](https://github.com/radiofoundry/radiofoundry).
Upstream's own changes are in its [GitHub releases](https://github.com/radiofoundry/radiofoundry/releases) and are not
repeated here.

- **Based on:** upstream `main` at `3ebdbe50` (2026-11-26).
- Newest first. Each pull request into `main` adds its own entry ([FORK.md](FORK.md#making-a-change)).
- An upstream sync adds one line: "Synced with upstream at `<commit>`".
- Entries stay under **Unreleased** until the fork tags a release.

## Unreleased

### Synced with upstream at `9ffe1586` (#21)

2026-12-09.

- Brings upstream's fix for radios with the newer FD6818 RF section (`rf B` in the diagnostics), which got no DMR sync
  from an MMDVM hotspot at the hotspot's normal level (upstream #909, issue #1463). Also two new radios, a Bluetooth
  on/off setting, the keypad light, an RGB LED's colors, upstream's other DMR fixes and fixed debug link section
  numbers.
- Moved to make room (FORK.md, fork-owned numbers): the standby blink and Dim during receive from settings bytes 406
  and 407 to 415 and 416 (upstream took 406 for Bluetooth). After the update the blink is back at its default once:
  pick it again in Settings > Display if you had changed it, and Dim during receive starts Off. The debug link's `leds`
  section moved from 40 to 42, and the fork's setting ids each moved up by one.
- Fixes found by the sync's checks: the screensaver's code no longer sits in the UI task's frame (a radio with no
  stack to spare overflowed by 40 bytes), and the radio reports `UI_COLOR` in its build info, which the screensaver's
  HIL test reads to count the Rain color row (before, the test took every radio for monochrome).

### Screensaver: digital rain (#17)

2026-12-04.

- New: Settings > Display > Screensaver, Off or Rain (default Off). With Rain on, the backlight's off step shows falling
  characters at the dim level instead of a black screen, and a key press brings the screen back and does nothing else.
  A call, a banner or your own transmission ends it. It does not start, and stops, when the battery falls to the
  Low battery warning level (Settings > Power saving, 15 % by default; it clears 3 points above) or, on a radio that
  warns of a low battery by its voltage, to that level. Backlight Dim/Off choices without an off time never show it.
- Three more rows: Rain color (Theme, Green, Red, Orange, Yellow, Cyan, Blue, Pink, White; none on a monochrome-only
  display), Rain speed (Slow, Medium, Fast) and Rain density (Sparse, Medium, Dense), all above Language. Translated
  into every catalog.
- Switch `CONFIG_SCREENSAVER` (on by default): off, there are no rows, no screen and the backlight works as upstream's.
  Costs 2.3 to 2.8 KB of flash (by radio) and 1.4 KB of RAM.
- Settings bytes 413 (`saver`: bit 0 Rain, bits 1-2 speed, bits 3-4 density) and 414 (`saver_color`), setting ids
  164-167. An older record reads Off, Medium, Medium and the theme's color.
- Debug link: the `leds` section (40) gains `saver.built`, `set.saver`, `set.saver_color`, `set.backlight_dim_s` and
  `set.backlight_off_s`; `ui.screen` is `saver` while the rain shows. The HIL test `test_screensaver` is opt-in and
  untested on a radio until the owner flashes it.
- CI: the maximal build (every switch on) of the two 720 KB radios leaves Italian out (`MAXIMAL_SKIP`) to fit with the
  screensaver; the images people flash are unchanged.
### Dim step at least 10 % (#18)

2026-12-05. All radios.

- The backlight's dim step (Settings > Display > Backlight Dim/Off) is a fifth of Brightness, now at least 10 %
  instead of 5 %, and never brighter than Brightness itself. Every Brightness of 50 % or less dims to 10 %.
- Why: with the UV380 family's backlight driver, a level under 8 % gets the shortest pulse, which the backlight on
  some of those radios doesn't respond to, so Brightness 30 % or less dimmed to a dark screen (checked on the owner's
  radio: 30 % dark, 40 % readable).
- The low-battery cap (30 %) and the off step are unchanged.

### CI on GitHub Actions (#16)

2026-12-03. No firmware change.

- GitHub Actions is on again. Every pull request gets upstream's checks on GitHub's runners (`PR checks`), `main` its CI
  on each push, and every board's feature matrix runs nightly. The release, site, manual and radio-test workflows stay
  off (`FORK.md`, CI).
- `FORK.md` lists the local CI tiers: a quick two-radio run for any change, the two radios' feature matrix for an
  upstream sync, and every board's only by choice. It also shows how to build through ccache.

### Maximal CI builds fit again (#15)

2026-12-03. No firmware change: the images that get flashed build as before.

- CI's build with every switch on overflowed the 720 KB app region of two radios, by up to 2.5 KB. Upstream's own
  switches still fit; this fork's features took it over the edge. That one configuration now also links the
  third-party code with LTO (`LTO_3P=1`, in each radio's `config.mk`), which leaves about 1 KB free on the tighter
  of the two. A fork feature that adds more than that needs another fix there.

### Synced with upstream at `a8941a69` (#14)

2026-12-02. Upstream's 38 changes since `3ebdbe50`, among them Default power for channels set to the radio's, APRS custom
frequency, a ring on a received call alert, power levels in watts and backlight fixes (upstream's notes list them
by radio).

- **Your theme reads as its nearest upstream one once** after this build is flashed (Night (red) for a Night color,
  Light for Mono Gray, Dark for the other Mono themes): pick it again in Settings > Display > Theme. Upstream gave the
  byte the fork theme was saved in (399) to APRS, so the fork theme moved to a new byte at the end of the settings
  (FORK.md). Standby blink and Dim during receive keep their bytes and settings.
- The debug link's `leds` section is now 40 (upstream's new `power` is 39), and `dmrip` 41.

### BARF splash in the theme's colors (#13)

2026-12-02. All radios with a color display.

- The boot screen takes the two colors of the theme in Settings > Display > Theme: Night (green) gives a green box on
  black, Mono Blue the white box on blue it had before, Mono Gray a black box on light gray, and so on. Dark, Light
  and High contrast have more than two colors, so the splash uses Night (green)'s for them (the owner's choice).
- At power-on the radio reads the saved theme before it draws the splash; before, the splash came up before the
  settings did. A black and white display is unchanged.

### Mono themes (#12)

2026-11-29. Radios with a color screen (`CONFIG_UI_COLOR`).

- **Monochrome is now Mono Blue**, and seven Mono themes join it in Settings > Display > Theme: Mono Green, Mono Gray
  (black on light gray), Mono Black, Mono Pink, Mono Orange, Mono Yellow and Mono Cyan. Each is one background and
  one text color, with the selected row, the filled strip and the pills in reverse video. White text needs a dark
  enough background, so yellow and cyan are dark gold and teal.
- A saved Monochrome choice stays Mono Blue (same theme number). Firmware without the themes shows Light for Mono Gray
  and Dark for the others.
- Translated: es, fr, it, zh; the site names them too.

### Smooth BARF splash (#11)

2026-11-29. All radios with a display.

- BARF and the radio on the boot screen are drawn smooth, at the largest size that fits, instead of a small font
  blown up in blocks. On a color screen the edges blend the blue into the white; a black and white screen gets
  smoother shapes too. A few hundred bytes more than the block version.

### Dim during receive (#10)

2026-11-29. Radios whose backlight goes to full brightness on receive (the UV380 family's driver).

- **Settings > Display > Dim during receive**, Off by default. On, the screen keeps its Brightness while a call is
  received instead of going to full (upstream #1122). The cost: a faint tone on a weak FM signal, and possibly a few
  more errors on a weak DMR one. Transmitting stays at full brightness: dimming there puts sidebands in the adjacent
  channel.
- Shown only where the display offers it (`hal_display_t.set_backlight_rx_dim`). Saved in `settings_t.disp_flags`
  (fork-owned, FORK.md).
- Translated: es, fr, it, zh.

### Site labels for the new themes (#9)

2026-11-28. No firmware change.

- The site's screenshot pages name the seven new themes (for example "Home, night (green) theme") in en, es, it and
  zh. Before, it took them for highlight colors and its build warned. The feature matrix is regenerated on `main`.

### BARF boot splash (#8)

2026-11-28. All radios with a display.

- The boot screen is BARF: a white box holding a radio where a shell's `$` would be, "BARF" and a `_` cursor, in
  blue, then "Bourne Again RadioFoundry", the codeplug's boot text and the board and version, all in DOS EDIT's blue
  and white. A black and white screen shows an ink box. The "radio is being flashed" screen uses it too.
- It takes the largest size that fits; on a short screen the name goes before the boot text does.
- The radio's status page and web control page are titled "Bourne Again RadioFoundry".
- Build switch `CONFIG_BARF_SPLASH`, on by default. The image is 92 to 128 bytes smaller with it: upstream's splash
  code drops out.

### Night colors and Monochrome themes (#7)

2026-11-28. Radios with a color screen (`CONFIG_UI_COLOR`).

- **Settings > Display > Theme** gains Night (green), Night (blue), Night (yellow), Night (cyan), Night (pink),
  Night (orange) and Monochrome. Each Night theme is four steps of one color on black, like Night (red); only
  Night (red) keeps eyes adapted to the dark. Monochrome is white on DOS blue and nothing else: the focus row, the
  filled strip and the pills in reverse video, the RX meter's unlit segments as outlines.
- All seven lock Highlight color ("This theme uses one color") and draw the GPS systems in the text color.
- Saved in `settings_t.theme_x` (fork-owned, FORK.md). `theme` keeps Night (red) or Dark as a fallback, so firmware
  without these themes shows something close, and a theme chosen there wins after a reflash back.
- Build switch `CONFIG_UI_EXTRA_THEMES`, on by default, needs `CONFIG_UI_COLOR`. About 570 to 620 bytes of flash.
- Translated: es, fr, it, zh (zh Night (green) is 晚间（森林）: the radio's font has no 绿).

### Standby blink (#4)

2026-11-27. All radios.

- The green LED blinks for 500 ms at a set interval while the radio is on and both LEDs would otherwise be dark:
  idle on a channel, scanning, or the receiver in battery save, with the screen on or off. It shows the radio is on
  even with the screen dark.
- Every other LED signal wins: a call being received, transmitting, a TX deny, a repeater wake-up, power-off. The
  first blink after a call comes a full interval later.
- **Settings > Display > Standby blink:** Off, 2 s, 5 s, 10 s. Default 5 s. Saved with the radio settings, so it
  survives a power cycle and a reflash.
- Build switch `CONFIG_STANDBY_BLINK`, on by default and offered by the site's firmware builder.
- Debug link: view section `leds` and SETTING 200, both fork-owned numbers (listed in FORK.md).
- Translated: es, fr, it, zh.

### Sample name in the screenshots (#5)

2026-11-27. No firmware change.

- The manual's screenshots show the sample boot text `Q0TEST` / `Bart Simpson` instead of `Q0TEST` /
  `Jamie Thompson`. Both are made-up samples. A radio shows the boot text from its own codeplug.

### Fork name (#3)

2026-11-27. All radios.

- **About:** "Firmware: Bourne Again RadioFoundry", with the fork's copyright line below upstream's.
- The README opens with a note that this is a personal fork of RadioFoundry.
- Unchanged on purpose: the license line, `AUTHORS`, and the names tools and protocols read (USB, host link, MMDVM,
  APRS-IS, mDNS, the `rfoundry` tool and the image names).

### Fork workflow (#2)

2026-11-27. No firmware change.

- `FORK.md`: the fork's branches, the rules on `main` (pull requests and merge commits only), and how upstream syncs
  work.
