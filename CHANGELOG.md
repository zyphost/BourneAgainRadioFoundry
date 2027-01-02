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

### Smaller images (#50)

2027-01-02. Nothing changes on the radio.

- The fork's two amateur images are 1.4 and 1.5 KB smaller
  ([feature matrix](docs/feature-matrix.md#bench): `BENCH_VIEWS`).
- The debug link views this fork added for its own radio tests are built only with the new switch
  `CONFIG_BENCH_VIEWS`, off by default: the `leds`, `watch` and `rxaudio` sections, `ui.draw_us`, `ui.draw_max_us` and
  `ui.saver_left_s`. Without it the three sections answer `bench_views.built=0` and the tests that read them skip. Build
  with `CONFIG_BENCH_VIEWS=y` for `tests/hil`. It is about 1.2 KB.
- The extra themes' colors are tables in place of code, about 0.25 KB less. Every color is the same, and a new host
  test pins them.

### Call history while a call comes in (#49)

2027-01-01.

- With Settings > Display > **Call history** on, the callers heard before stay listed while someone talks on a DMR or
  YSF channel. The one talking is in large letters in the channel name's place, and isn't listed twice.
- A 160x128 display shows two callers under the call. To make room, the name is beside the callsign and the call's
  details are beside the talkgroup or DG-ID, for as long as Call history is on. A 240x320 display keeps its layout and
  shows up to five on YSF, and about three on DMR, where the caller's name has a line.

### Compact dual watch (#48)

2027-01-01.

- Settings > Talk > **Compact dual watch** (off by default): two channels in dual watch are shown as the list three or
  more slots have, with the last calls heard under them. A 240x320 display shows about nine calls instead of three, a
  160x128 one four instead of one. The channels are 1 and 2 instead of A and B; the keys work as before. See
  [Compact dual watch](docs/user/12-scan.md#compact-dual-watch).
- The status strip says **W2** with two channels instead of DUAL, like W3, W4 and W5, with the setting on or off.
- Three to five slots list more of the last calls too, where there is room. The smallest displays (128x64) list
  calls under two to four slots; they listed none.
- Build switch `CONFIG_WATCH_COMPACT`, on with the watch slots. It costs about 190 B of code space, and 336 B of RAM on
  radios with a tall display.

### How the fork checks upstream (#47)

2027-01-01. Documentation only.

- [FORK.md](FORK.md): before new work, look for the same feature in upstream's open pull requests, issues and recent
  commits, and write the finding in the design.
- At a sync, the maintainer decides before a feature of the fork is dropped or changed for upstream's version of it.

### Synced with upstream at `71cb0dbe` (#46)

2026-12-31.

- Brings upstream's new home screen, which keeps every line in its place while the radio is idle, receiving or
  transmitting, and shows the caller of any call in the channel name's large letters. Also from upstream: a start
  screen that shows its text sooner, telephone calls and reply times on trunked systems, a channel's own squelch
  level, and receive and repeater fixes.
- The **YSF call screen** setting is gone: upstream's home screen now shows the caller of a YSF call in large letters
  without it.
- **Caller ID size** now affects dual watch only, for the same reason.
- **Call history** and the code editor themes are redone on upstream's new home screen. Call history leaves room for
  the talkgroup beside the last caller where the name is short. The smallest screens show the last caller alone.
- Telephone calls on a trunked system (`CONFIG_DMR_TRUNK_GW`) are off by default where upstream has them off.

### Synced with upstream at `c4a3df5b` (#45)

2026-12-27.

- Brings upstream's P25, NXDN and YSF on the HR_C5000 radios, a Portuguese translation, cleaner P25, NXDN and DMR
  receive on the HR_C7000 radios, DMR receive and repeater fixes, a fix for restarts during P25 Phase 2 calls, the NAC, RAN or DG-ID in the
  dual watch panes, an altitude for the fixed position, a filter for a noisy volume knob, GPS positions in degrees and
  decimal minutes, muted receive on channels outside the radio's bands, and task stacks sized for each build.
- Dual watch skips channels the radio can't watch (upstream's fix), with three or more watch slots too. Saving a
  channel's settings from Home goes to the selected slot's channel.
- The Satellite detail screen shows why tracking is off (upstream's change). Starting tracking still stops the dual
  watch or a scan first, as this fork has it.
- This fork's text is in Portuguese too. No image has Portuguese by default (`CONFIG_LANG_PT`).
- Codeplug access over TFTP (`CONFIG_TFTP`) is off by default on two of the radios with 720 KB of flash for the
  firmware, to make room for upstream's changes. The images ran 3,296 and 2,556 bytes over with it. The Codeplug Editor, qdmr and rfoundry don't use it.

### Manual: restarting the host program after a stopped hotspot (#44)

2026-12-24. Documentation only.

- MMDVMHost can quit while the hotspot is stopped on the radio. [Stopping](docs/user/14-hotspot.md#stopping) and
  [Troubleshooting](docs/user/20-troubleshooting.md) now say to restart the program on the computer if **Start hotspot**
  doesn't bring the hotspot back.

## v26.12.1

Released 2026-12-23. It is based on upstream `main` at `d31a1335` (the last sync, #38).

**Highlights**

- **YSF hotspot** (#39, #41): a radio with hotspot mode can be the modem of a YSF hotspot. The hotspot screen lists the
  recent callers, and can light up for each call.
- **Call history** (#37): the home screen lists the last callers and how long ago each was heard.
- **Caller ID size** and the **YSF call screen** (#37): a larger callsign, and a full screen for a YSF call.
- **Code editor themes** (#35, #36): Monokai, Sunburst, Xcode Midnight, Dracula, Solarized Dark, Nord, Gruvbox and One
  Dark, in the single channel view and in dual watch.
- **Fixed** (#40): a hotspot you stop on the radio stays stopped.

Each change in full:

### Recent callers on the hotspot screen, and waking for them (#41)

2026-12-22. Radios with hotspot mode, except where a radio short of flash builds without the list by default
([feature matrix](docs/feature-matrix.md)).

- The hotspot screen lists the recent callers under the frequency and power lines, newest first: "RF" or "Net", the
  YSF callsign or the DMR ID, and how long ago, or "now" while the call is on the air. The newest line keeps the
  talkgroup of a DMR call, and leaves out the time or "now" where the line is too narrow for both. A caller heard again
  moves to the top instead of taking a second line.
- The screen shows as many callers as fit, up to 10. The list stays while the hotspot stops and starts, and clears
  when the radio turns off. A screen with room for one line shows the last call as before. See
  [Starting](docs/user/14-hotspot.md#starting).
- DMR callers show their ID, not a name from the ID database: nothing reads flash while the screen draws.
- Build switch `CONFIG_HOTSPOT_HISTORY`, on with the hotspot unless the radio is short of flash. It costs about 750 B
  of code space and 250 B of RAM on the radio with 880 KB of code space.
- Settings > Display > **Wake on hotspot call** (off by default): the screen stays lit while a call is on the air
  through the hotspot, and Backlight Dim/Off count from the end of the call. The host's CW ID and noise on the frequency
  are not calls. Build switch `CONFIG_HOTSPOT_WAKE`, on with the hotspot unless the radio is short of flash. It costs
  about 190 B of code space and 8 B of RAM. See [Starting](docs/user/14-hotspot.md#starting).

### A hotspot stopped on the radio stays stopped (#40)

2026-12-22. Radios with hotspot mode.

- Pressing OK or holding Back on the hotspot screen said "Hotspot stopped", but the host's next poll started the
  hotspot again within about half a second. This happened on every radio, on USB or a programming cable, because any
  new request from the host started the hotspot. Waiting for the host to close the port would not fix it, since a radio
  on a programming cable can't tell that the port was closed. Now the hotspot stays stopped until you select **Start
  hotspot** in **Tools > Hotspot**, turn **Settings > Connections > Hotspot allowed** off and on again, or restart the
  radio ([Stopping](docs/user/14-hotspot.md#stopping)). Nothing is stored.
- The debug link's hotspot exit (op 14) is unchanged: the host's next request starts the hotspot again. The new view
  key `hostlink.held` in the `hotspot` section shows the hold.
- Sizes: about 460 bytes of code space and no RAM on the radio with 880 KB of code space. The radio with 720 KB of
  code space does not include hotspot mode by default; its image grows by about 100 bytes and has about 1.7 KB free.
- To make room, one radio whose default image has the YSF hotspot leaves the YSF call screen out of that image
  ([FORK.md](FORK.md)). Its maximal build keeps the YSF call screen.

### The YSF hotspot (#39)

2026-12-22. Radios that have both the hotspot and YSF, except where a radio short of flash builds without the YSF
hotspot by default ([feature matrix](docs/feature-matrix.md)).

- The radio can be the modem of a YSF hotspot, so nearby YSF radios reach YSF rooms through a computer running
  MMDVMHost or Pi-Star. The host's enabled modes choose the session: YSF without DMR gives a YSF hotspot, and DMR
  enabled gives a DMR hotspot as before. The hotspot is simplex, and the room is picked on the host. No voice codec is
  needed. Build switch `CONFIG_HOTSPOT_YSF`, on wherever hotspot mode and YSF both are unless the radio is short of
  flash.
- The hotspot screen shows "YSF" and the transmit power, and the callsign of the last caller, from a radio nearby or
  from the network. See [YSF hotspot](docs/user/14-hotspot.md#ysf-hotspot).
- Debug link: view section `hs_ysf` (51) counts the session's frames.
- Sizes: the switch costs about 5.0 KB of code space and 3.8 KB of RAM on the radio with 880 KB of code space, whose
  amateur image has about 50 KB free. The radio with 720 KB of code space does not include hotspot mode by default;
  its image has about 1.7 KB free.
- One radio leaves the YSF hotspot out of its default image, and one radio's maximal CI build leaves it out, because
  those images no longer fit with the switch on ([FORK.md](FORK.md#fork-only-changes)).

### Synced with upstream at `d31a1335` (#38)

2026-12-21.

- Brings upstream's Bluetooth stack and modules, signed FOTA updates, USRP FM for the gateway and over serial links,
  the charging screen, P25 trunking that follows patched and simulselect calls, DMR repeater wake-up and reply fixes,
  and dual watch fixes: a look finds a call in progress, and a zone picked in Zones or Find skips the other channel.
- Dual watch with three or more watch slots: a zone picked in Zones or Find skips every channel another slot has. When
  no channel is left, the toast says that every channel in the zone is already watched.
- Debug link: upstream's `bt`, `fota` and `aprs_rx` sections took 45 to 47, so the fork's moved to `leds` 48, `watch`
  49 and `rxaudio` 50. The fork's setting item ids moved up by five, after upstream's Bluetooth settings. They are not
  stored.
- Settings: no fork byte moved, so settings carry over unchanged. Upstream gave its spare byte 407 to Bluetooth
  options; a record this fork wrote before 2026-12-09 had Dim during receive there, which only a radio with a
  Bluetooth module reads.
- Sizes, with #37: the image of the radio with 720 KB of code space has about 1.8 KB free, so its next feature needs a
  cut first. The other radio's amateur image has about 55 KB free of 880 KB.
- Three radios keep fewer features in their default images so that these still fit
  ([feature matrix](docs/feature-matrix.md), [FORK.md](FORK.md#fork-only-changes)): audio linking (USRP) is off on all
  three, SNMP on one, and Caller ID size and the YSF call screen on another.
- CI builds that no longer fit after the sync: one radio's maximal build leaves Italian out, and three radios' maximal
  builds and both Chinese images leave P25 trunking out. The default images keep it.

### Caller ID size, the YSF call screen and Call history (#37)

2026-12-21. Every radio, except where a radio short of flash builds without them by default
([feature matrix](docs/feature-matrix.md)).

- Settings > Display > Caller ID size: Small (the default) or Large. While a call is heard, Large shows the caller's
  callsign in the channel name's font wherever the screen has room: on Home under the signal meter for YSF, P25 and
  NXDN calls, and in dual watch under the channels or the list of slots, after the channel's letter or the slot's
  number. There, the last call heard keeps one line if there is room. The DMR call screen already shows a short name in
  large letters. With Large, a longer name shows the callsign in large letters and the rest of the name under the
  callsign. The option does nothing while transmitting, and with Large text on only the DMR call screen follows it.
  Build switch `CONFIG_BIG_CALLER`.
- Settings > Display > YSF call screen, off by default, on radios with YSF. While a YSF voice call plays, the screen
  shows the call the way a DMR call screen does: the callsign large, then DN or VW with the DG-ID, the caller's
  distance when sent, and the signal. When the call ends, Home comes back with the call in its last-heard lines. Data
  calls and calls on another DG-ID stay on Home. Build switch `CONFIG_YSF_CALL_SCREEN`, on by default wherever YSF is
  unless the radio is short of flash.
- Settings > Display > Call history, off by default. While no call comes in on a DMR or YSF channel, Home lists the
  callers heard before the last one, newest first, with how long ago: as many as fit on a tall screen, and the last two
  or three callers on a small one. Build switch `CONFIG_HOME_HISTORY`.
- One radio now leaves out audio linking (USRP) by default, to make room for this fork's features
  ([feature matrix](docs/feature-matrix.md)). Audio linking connects a radio to an AllStarLink or DVSwitch node on a
  computer over USB. A build with `CONFIG_NET_USRP=y` still has it.
- Drawing on 16-color screens is faster: a fill writes two pixels a byte.
- The debug link's `link` section reports how long the last frame took to draw (`ui.draw_us`) and the longest of the
  last few seconds (`ui.draw_max_us`).

### Dual watch in color, Mono signal boxes (#36)

2026-12-20. Every radio with a color display.

- In a code theme, dual watch uses the theme's colors as the single-channel view does. Each channel's talk group or
  frequency has the same color as on Home, and the frequency, timeslot and color code line has the color of Home's
  power and color code line. While a call comes in on one channel, the other channels keep their colors instead of
  turning gray, and the receiving one is still marked by its green box, the RX pill and the signal meter.
- In a Mono theme, the signal bars in the list of watch slots are empty boxes that fill as a signal comes in, instead
  of a flat line under each bar. Where each slot has a single line, the bars are too narrow for a box and keep the
  line.

### Code themes (#35)

2026-12-20. Every radio with a color display.

- Settings > Display > Theme has eight themes taken from code editors' color schemes: Monokai, Sunburst, Xcode
  Midnight, Dracula, Solarized Dark, Nord, Gruvbox and One Dark. On Home, the zone, the channel name, the talk target,
  the chips and the caller each have a color of their own, and so do the call screen and dual watch. TX, RX and
  warnings keep the scheme's red, green, and orange or yellow.
- With Highlight color Default, the filled status line is the theme's signature color (Monokai's yellow, Dracula's
  purple, Nord's frost blue). Another highlight color still colors the status line, the selected row and the channel
  number.
- The power-on screen and the rain (Rain color Theme) also take the signature color. With Highlight color Default, so
  does the text of the selected row or tile in a list, where some schemes' own selection color is hard to see.
- Host tests: the layout check is its own make target (`run-ui-layout`), so `make -j` runs it beside the flow tests.
  With eight more themes to check, the unit tests job no longer fits its 25 minutes when the two run one after the
  other.

### Show talker alias off also hides names taken from an alias (#33)

2026-12-19. Every radio with DMR.

- With Settings > Talk & listen > Show talker alias off, a caller named by the first word of their talker alias (#31)
  is shown by DMR ID instead. Turning the setting off also removes those names from Recent.

### A longer time limit for the checks job (#34)

2026-12-19. No firmware change.

- The checks job (Python and license checks) in `pr-tests.yml` and `ci.yml` may run 25 minutes, as the unit tests job
  already may. Its runs had grown to 12 to 15 minutes, and one was cancelled at 15 with nothing failed (#33).

### A more prominent caller (#31)

2026-12-19. Every radio.

- DMR: a caller that no contact and no DMR ID database entry names is named by the first word of their talker alias,
  usually the callsign, once that word has arrived in full. The receive screen shows the DMR ID under that name and
  leaves out the alias line when the alias is only the name. The name isn't saved, so the caller's actions still offer
  Save as contact.
- YSF: Home and the dual watch show the caller's callsign without "DN:" or "VW:". Room data keeps "DATA:", and a call
  whose callsign hasn't arrived yet still shows "VW: ?" or "DN: ?". The Recent list still shows the kind of call.
- P25 and NXDN: when the call line doesn't fit, Home keeps the caller's ID and drops the destination.
- Home shows the caller in the same size as the talk target line where the display has room: during a YSF, P25 or
  NXDN call, under the signal meter, and for the last station heard.

## v26.12

Released 2026-12-19, the fork's first release. It is based on upstream `main` at `21918e0e` (the
last sync, #29) and holds every change below.

### A README for this fork, and releases (#28)

2026-12-17. No firmware change.

- The README now presents Bourne Again RadioFoundry: what it adds to RadioFoundry, the two radios it releases images
  for, and how to install those images step by step, with RadioFoundry's web installer or with `rfoundry`. It keeps
  RadioFoundry's credit, its feature and radio status tables, its clean-room text and its acknowledgements.
- The fork now publishes releases by hand ([FORK.md](FORK.md#releases)). Each holds the images the README lists for
  the fork's two radios, without the codec, with their manifests and `SHA256SUMS`.

### Synced with upstream at `21918e0e` (#29)

2026-12-17.

- YSF is now upstream's: upstream merged pull request #1358 (with #999 and #1059), which this fork had carried since
  #24. Its stored numbers match what this fork shipped (the Rooms key function, channel kind 103, the YSF codeplug
  records and the Send in YSF calls bit), so codeplugs, key assignments and settings carry over unchanged.
- Brings upstream's firmware builds on GCC 15, transmit power levels from each radio's calibration (#1453), an FM
  start tone you can hear on the speaker on HR_C7000 radios (#974), a Hand mic speaker setting, P25 Phase 2 voice on
  trunked systems, dual watch Busy for calls only, receive fixes for radios with the FD6818 RF section (AFC off in FM,
  DMR receive levels, gain and squelch per band) and a new radio.
- Dual watch: upstream's Left and Right step the selected channel's zone on a radio with an A/B key (#1526). With
  three or more watch slots they still select the previous and next slot, because the A/B key only moves forward.
- The two radios this fork runs on keep every fork feature. With GCC 15 the image of the one with 720 KB of code space
  has about 9 KB free (6.6 KB before).
- Radios this fork doesn't test: upstream turned YSF on for two of them, so the watch slots are off by default there
  (dual watch stays upstream's two channels). Two task stacks grew by 8 and 32 bytes for the fork's features, and one
  radio keeps YSF off for RAM ([FORK.md](FORK.md#fork-only-changes) lists each).
- The Chinese images of the two radios with 720 KB of code space leave out the screensaver, so they still fit.
- Debug link: the fork's setting item ids each moved up by one, after upstream's Hand mic speaker (FORK.md). They are
  not stored. The fork's view sections stay `leds` 45, `watch` 46 and `rxaudio` 47.

### Voice leveling and Voice EQ (#26)

2026-12-14. Radios with digital voice decoded on the processor ([docs/feature-matrix.md](docs/feature-matrix.md)).

- New: Settings > Sound > Voice leveling (Off, Quiet, Normal, Loud, Very loud). It brings digital callers (DMR, YSF,
  P25, NXDN) to about the same loudness. The radio remembers the last ten callers' levels, so a known caller starts at
  the right volume. FM is not affected. It comes from upstream pull request #1008 (by dbehnke), merged here before
  upstream merges it, with one choice for every mode, YSF added, and no readout on the receive screen.
- New: Settings > Sound > Voice EQ (Flat, Clean, Mid, Boost, Max). It shapes the tone of digital voice for the speaker.
  With Voice leveling off, Boost and Max also make the voice louder, up to 8 dB, without clipping. If the radio feeds
  a network over USB, choose Flat here and Off for Voice leveling.
- Both default to off and Flat, which sound as before. Both are stored in settings byte 430, which was spare.
- Debug link: view section 47 `rxaudio` reads the choices and, per mode, the leveler's levels and gain.
- Cost, with both switches on versus off: 3,928 B of flash and 456 B of RAM on the radio with 880 KB of code space
  (its amateur variant), and 3,444 B and 464 B on the one with 720 KB, whose default image then leaves 6,580 B free.
  Each switch builds clean off ([FORK.md](FORK.md#fork-only-changes)). Three radios have both off by default
  because they don't fit: one is out of RAM, and two are out of flash.

### Screensaver time (#25)

2026-12-13. Radios with the screensaver ([docs/feature-matrix.md](docs/feature-matrix.md)).

- New: Settings > Display > Screensaver time (No limit, 5 min, 15 min, 30 min). After that long, the rain stops and
  the screen turns off. On radios whose keys share the screen's light, the keys go dark too. Any key or call wakes the
  screen, and the rain starts again the next time the screen would turn off. No limit, the default, keeps the rain running as before.

### The web flasher's satellite test passes again (#27)

2026-12-17. No firmware change.

- Fixed: the web flasher's satellite test failed on every run from 2026-12-13, so `PR checks` failed on every pull
  request. Two of its checks built a TLE bundle on the clock, and the test's sample TLE had passed the 30-day age limit.
  They now use the test's own date. This is upstream's fix (#1812, `f1f677586`), taken ahead of the next sync.

### YSF (System Fusion), from upstream's open pull request (#24)

2026-12-12. Radios with DMR and an air interface ([docs/feature-matrix.md](docs/feature-matrix.md)).

- New: YSF voice in DN and VW, DG-IDs, Rooms through a hotspot, your position in DN calls (off by default), and YSF
  channels in the codeplug and the Codeplug Editor. It comes from upstream pull request #1358 (with #999 and #1059),
  merged here at `09a83ed57` before upstream merges it. The soft modem's adaptive receive options (an equalizer, and a
  CTCSS and DCS remover that YSF channels use) come with it.
- Set your YSF callsign first, on the radio (Settings > My radio) or on the Codeplug Editor's Radio tab. The radio
  won't transmit on YSF without one.
- A YSF channel can sit in a dual watch slot like any other channel.
- One radio now leaves out hotspot mode by default, to make room for YSF. Where YSF doesn't fit beside this fork's
  features, or its voice path isn't written for the radio yet, it is off instead ([FORK.md](FORK.md#fork-only-changes)
  lists each radio).
- Fixed in the merge: the end of a YSF transmission no longer calls a check that YSF didn't provide, and a build
  without YSF keeps P25's smaller voice transmit queue, which saves 96 bytes of RAM.
- Debug link: this fork's view sections moved to `leds` 45 and `watch` 46, after YSF's three. The fork's settings
  item ids moved up one, after YSF's position setting (FORK.md).
- CI: the 160x128 radio's maximal build leaves out hotspot mode instead of the backlight tests (#23), so the backlight
  tests build there again.

### Satellite tracking turns dual watch off (#23)

2026-12-11. Radios with satellite tracking.

- Fixed: with dual watch on (or a scan running), choosing a satellite pass or pressing OK to track left the detail
  screen at "Tracking: Off" with no reason given, because the radio doesn't track during a scan. Starting tracking now
  turns dual watch off or stops the scan first. The screen then says "Dual watch turned off for tracking" or "Scan
  stopped for tracking", and the Doppler-corrected frequencies appear. Dual watch stays off after tracking ends.
- Translated into Spanish, Italian, French and Chinese.
- CI: the 160x128 radio's maximal build leaves out the backlight tests now. With this change it was 236 bytes over its
  app region; its default build, which has no backlight tests, keeps about 3.5 KB free (FORK.md).

### Fork settings reset to their defaults when a sync moves them (#22)

2026-12-10. Every radio.

- Fixed: after an update across an upstream sync that moved this fork's settings, the standby blink, Dim during
  receive, the dual watch's slot list, Up/Down selects slot and the time offset loaded whatever byte now sat where they
  moved, such as a 2-second blink or Dim during receive switched off. They now load their defaults instead, and keep
  your values on every update that doesn't move them. The theme and the screensaver keep their values, as they haven't
  moved.
- The settings record's last byte now names the layout of this fork's settings (`fork_layout`, docs/spec/settings-store.md
  3). A sync that moves them bumps it (FORK.md).

### GPS clock on the OK menu (#20)

2026-12-08. Radios with a GPS receiver.

- New: the OK menu shows the date (left) and time (right) above item 1, `2026-12-08    19:42 UTC`, from the GPS (or a computer's GPS over
  USB) and only while it has a fix. Without one, or a minute after the last sentence, it reads "No GPS time". On a narrow
  screen the year, then the date, is dropped. The rows keep their numbers and their count (they sit one text line lower); a 160x120 panel with an inset
  scrolls to item 7. A radio without a GPS receiver is unchanged.
- Settings > Location > Time offset, last row: -12:00 to +14:00 in 15-minute steps with Up, Down or the knob, shown
  "UTC", "UTC-6", "UTC+5:30". UTC by default. No daylight saving: change it by hand.
- Switch `CONFIG_GPS_CLOCK` (on with `CONFIG_GPS`). Costs 844 B of flash and 40 B of RAM on the 240x320 radio, 764 B and
  48 B on the 160x128 one (switch on vs off, same commit). Off by default, and out of the maximal build, on the one
  radio whose RAM it overflowed (by 8 bytes; FORK.md). The 240x320 radio's maximal CI build leaves out the Italian
  catalog now: with the clock it was 144 bytes over its code space (its default build has no Italian).
- Settings byte 429 (`time_offset_q`, quarter hours) takes the first spare byte after the watch slots; two are left.
  New screen flag `SF_BODY_LINE` (0x80) and settings id `UI_SET_TIME_OFFSET` (170); FORK.md lists them.
- Simulator and tests: `clock:` and `timeoffset:` script keys, `expect:tzoff`, gallery screens `hub_clock` and
  `hub_clock_offset`.
- CI: the unit tests job may run 25 minutes, not upstream's 15. This fork's runs take 12.5 to 14.5 minutes, and two
  were cancelled past 15 with nothing failed (FORK.md).

### Dual watch with up to five slots (#19)

2026-12-06. Radios with dual watch.

- New: dual watch holds up to five slots, not two. **#** **6** (Add slot) adds one; the radio visits them in turn and
  holds on a call. Each slot is any channel or a VFO (two VFO slots at most, one per VFO) and keeps its own changes for
  now. With both VFOs in other slots, Copy to VFO and Find's Tune VFO say so and change nothing. With two slots nothing
  changes except the new **#** **6**.
- With three to five slots Home is a list: number, name, frequency or talk target, six signal bars and the state (RX,
  Busy, TX, how long ago its last call ended) for each slot, with the strip saying W3 to W5. The selected slot's filled
  number and arrow mark where PTT goes. Under the list the last calls, as many as fit (one with five slots on
  160x128). The bars come from a floor each slot keeps, so an empty channel reads empty; traffic on a slot doesn't
  raise its floor, and a strong signal on one slot doesn't pull the others' floors down. On the 240x320 radios two
  lines a slot; on 160x128 one 16 px row.
- Keys: A/B, SK2 and **#** **1** go to the next slot, Left to the previous one (with two slots Left and Right still
  select A and B). **#** actions with three or more: 1 Next slot (during talk back, Back to slot N), 2 Change slot N,
  3 Remove slot N, 4 Caller, 5 Stop, 6 Add slot.
- Settings > Talk > Up/Down selects slot (off by default, as before): on, a short press of Up / Down selects the slot
  above or below; held, they still step the selected slot's channel, and the knob does too.
- Talk back follows a call to any slot and returns to the slot selected before the first jump 10 s after the last call
  or reply there. A slot that can't be watched any more (a codeplug write) is dropped with a toast.
- A radio with a second receiver alternates its first one over three or more slots.
- Limits: on 160x128 a name over 10 letters uses the small font, an unselected VFO slot shows "VFO" without its
  frequency, and a selected slot that is receiving shows RX and PTT but no bars.
- Switch `CONFIG_WATCH_SLOTS` (on with `CONFIG_DUAL_WATCH`): off, dual watch is upstream's two channels. Costs 10,180 B
  of flash and 2,240 B of RAM on the 240x320 radio, 9,968 B and 2,024 B on the 160x128 one (switch on vs off, same
  commit).
- Settings bytes 417 (`dual_slots`: count and selected slot), 418-427 (`dual_slot[5]`) and 428 (`watch_flags`), 429-431
  spare; `settings_t` is 432 bytes. `dual_b` and `dual_state` are still written, so an older firmware starts a plain
  two-slot watch. FORK.md lists the upstream files this changes.
- Debug link: view section 43 `watch` (slots, selection, each slot's level, floor and age), `radio scan slots POS...`
  (scan command 9; upstream has 8 for its VFO pair) and `select 1..5`. The HIL test
  `test_watch_slots_debug_link` is opt-in and untested on a radio until the owner flashes it; it leaves a three-slot
  list stored, as the debug link can't read or restore the stored slots.
- CI: no `MAXIMAL_SKIP` change for the two radios this fork runs on; the 160x128 radio's maximal build still fits. One
  of the radios the 2026-12-09 sync brought has no RAM for it: off by default there and out of its maximal build
  (FORK.md).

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
