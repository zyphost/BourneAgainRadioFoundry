<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 The Bourne Again RadioFoundry Authors -->

# Working on this fork

Bourne Again RadioFoundry is a personal fork of [RadioFoundry](https://github.com/radiofoundry/radiofoundry). This page
covers how its branches, merges and upstream syncs work. The rules for the code itself are upstream's:
[AGENTS.md](AGENTS.md) and [docs/dev/contributing.md](docs/dev/contributing.md).

## Branches

| Branch | Holds | Changes by |
|---|---|---|
| `main` | Upstream plus this fork's changes. It always builds clean, and the radios are flashed from it. | Pull request only, merged with a merge commit |
| `feat/<topic>` | One modification | Commits, then a pull request into `main` |
| `fix/<topic>` | One bug fix | The same |
| `chore/<topic>` | Fork housekeeping: docs, tooling, repository settings | The same |
| `sync/upstream-<yyyymmdd>` | `main` with upstream's `main` merged in | A pull request into `main` |

A topic branch starts from the current `main` and holds one change. It lives until its pull request is merged, and
GitHub deletes it then.

## Rules on `main`

A repository ruleset ("Protect main") enforces these:

- No direct pushes, force pushes or deletion.
- Every change arrives through a pull request. No approval is required, since one person develops here.
- Merge commits only. Squash and rebase merging are off. Either one would rewrite upstream's commits during a sync, and
  every later sync would then conflict. `git log --first-parent main` lists each change and sync in order.
- No bypass, not even for the owner. Scripts and coding agents push with the owner's account, so a bypass would apply
  to them too.

## Making a change

Check upstream first ([Checking upstream before new work](#checking-upstream-before-new-work)).

```
git switch main && git pull
git switch -c feat/<topic>
# edit, then build and test as in AGENTS.md, "Build and test"
git push -u origin feat/<topic>
gh pr create -R zyphost/BourneAgainRadioFoundry --base main --fill
```

Before merging:

- Every radio in the README's [Radios this fork releases](README.md#radios-this-fork-releases) builds with zero warnings.
- `make -C tests/host` passes.
- The local CI tier for the change passes ([CI](#ci)), and so does `PR checks` on the pull request.
- For a UI change, the gallery is regenerated (`make -C tests/host ui-gallery`), with only the intended PNGs committed.
- For a behavior change, it has been tried on a radio.
- [CHANGELOG.md](CHANGELOG.md) has the change's entry, under **Unreleased**.

Then merge on GitHub ("Create a merge commit").

## Syncing with upstream

```
git fetch upstream
git switch -c sync/upstream-$(date +%Y%m%d) origin/main
git merge upstream/main          # resolve any conflicts here, then build and test as above
git push -u origin HEAD
gh pr create -R zyphost/BourneAgainRadioFoundry --base main --title "Sync upstream $(date +%Y-%m-%d)" --body ""
```

Sync through a branch instead of GitHub's "Sync fork" button. The merge then gets built and tested before it reaches
`main`.

`README.md` is the fork's own, so a sync conflicts there whenever upstream changed it. Keep the fork's version
(`git checkout --ours README.md`), copy upstream's changes into the parts the fork keeps as upstream wrote them (What
RadioFoundry gives you, Clean room and licensing, the acknowledgements, Layout), then regenerate the radio table with
`tools/boards.py docs`. `README.zh.md` stays upstream's: take theirs.

### When upstream covers something the fork has

Before the merge drops, replaces or changes what one of the fork's features does, ask the maintainer. Do this during the
sync, not in its notes afterwards. Say:

- what the fork's feature does now, and what upstream's does, with a picture of each screen that changes
- what would be lost by taking upstream's, and what it would cost to keep the fork's
- which of the two you recommend

Until the maintainer answers, the sync pull request stays a draft. Its description lists each such feature and the
decision.

## Checking upstream before new work

Upstream moves fast, and some features have been started there and here at the same time. Before designing a feature or
a fix:

1. Fetch `upstream` and look for the same thing in its open pull requests, its open issues and the commits since the
   last sync. Search by the feature's words, and by the files the change would touch:

   ```
   git fetch upstream
   git log --oneline --no-merges main..upstream/main -- core/ui themes
   gh pr list -R RadioFoundry/RadioFoundry --state open --search "call history"
   gh issue list -R RadioFoundry/RadioFoundry --state open --search "call history"
   gh pr list -R RadioFoundry/RadioFoundry --state open --limit 200 --json number,title,files \
     --jq '.[] | select(any(.files[].path; startswith("core/ui/"))) | "\(.number) \(.title)"'
   ```

2. Write what you found in the design, with the pull request and issue numbers, and the choice: use upstream's, wait
   for it, or build the fork's own and why. Where both will exist, say which files will conflict at the next sync.
3. Look again just before opening the pull request. A large upstream change can be opened and merged within the hour.

Reading upstream is fine; posting there is not ([Upstream](#upstream)). Commit messages and pull requests here give
upstream's numbers as plain text without a link, since a link shows up on upstream's page.

## Upstream

- The `upstream` remote is fetch-only: its push URL is `DISABLE`
  (`git remote set-url --push upstream DISABLE`).
- This fork sends no pull requests, issues or comments upstream for now.
- In this fork, `gh` defaults to the parent repository. Pass `-R zyphost/BourneAgainRadioFoundry` every time.

## Upstream pull requests this fork carries

Open upstream pull requests merged into this fork before upstream merges them.

| Upstream PR | Merged at | Contains | At each sync |
|---|---|---|---|
| #1008 (digital receive voice leveling, by dbehnke) | head `29ce516ea` | none | Until upstream merges it, resolve conflicts and keep both sides. The fork changed it: moved to `core/dsp/rx_agc.[ch]` and called from `core/dsp/rx_voice.[ch]`, after the fork's Voice EQ; one choice for every mode (Off, Quiet -33, Normal -27, Loud -21, Very loud -15 dBFS) in settings byte 430 `rx_audio` in place of the four per-mode bytes; YSF DN and VW added as modes; the receive-screen row and `rx_audio_levels` left out; debug link section 50; and `rx_agc_process` gained a fourth argument, `halved`, which `tests/host/rxAgcTest.c` passes as `false`. The Voice EQ hands the leveler a block taken down 6 dB that the limiter doubles after it: with `halved` the leveler measures, remembers and shows the level as it plays and halves its raw-RMS and peak ceilings for that block. Without it, the -55 dBFS gate and the +24 dB gain limit lose 6 dB of reach with every preset but Flat, and a preset changes loudness, not only tone. Once upstream has merged leveling, take upstream's, keep the `halved` argument (or an equal one) while the Voice EQ runs before the leveler, map the fork's byte onto its settings (or reset it with a `SETTINGS_FORK_LAYOUT` bump), keep the Voice EQ, and remove this row |

## Fork-only changes

Branding is kept small so upstream merges stay clean:

- The About page's firmware name (`core/ui/ui_menus.c`).
- The BARF boot splash, in its own file (`core/ui/ui_splash_barf.c`, `CONFIG_BARF_SPLASH`). Upstream's
  `ui_draw_splash` only gains one call to it, and `ui_task` (`core/ui/ui.c`) one call that puts the saved theme in
  force before the splash, so a change to upstream's splash or boot path still merges.
- The title of the radio's two web pages (`core/net/http_assets/index.html`, `core/net/webctl_assets/index.html`).
- `README.md`, the fork's own since v26.12. It keeps upstream's radio status table (which `tools/boards.py docs`
  writes), its feature and layout tables, and its clean-room text and acknowledgements as upstream wrote them.
- This file and `CHANGELOG.md`.
- `boards/d578uv/config.mk`: the screensaver, the watch slots, the GPS clock, voice leveling and voice EQ off by default
  and out of the maximal build. That radio's RAM is full; the screensaver overflowed it by 1.2 KB, the watch slots by
  2 KB (dual watch stays upstream's two channels there), the GPS clock by 8 bytes, voice leveling and voice EQ by 480
  bytes (its baseband plays DMR and NXDN voice, so they would change P25 only). The fork's settings block costs 60 bytes
  of RAM even with them off (the record's five copies), so the maximal build also leaves out smoothed fonts and the
  French, Italian and Chinese catalogs. YSF is on, as upstream has it since the 2026-12-17 sync; the default image then
  keeps 664 bytes of RAM.
- `boards/dm1701/config.mk`: voice leveling, voice EQ and the watch slots are off by default and out of the maximal
  build. Upstream turned YSF on there at the 2026-12-17 sync, and with the watch slots the default image then ran
  1,704 bytes over the app region (dual watch stays upstream's two channels).
  With voice leveling and voice EQ it had run 1,024 bytes over (144 bytes with leveling alone).
- `boards/dm1701/board.toml`, `boards/mduv380/board.toml`, `boards/dm1701/config.mk`, `docs/user/23-radios.md`: the
  Chinese image (the `chinese` CI extra and the documented command) also leaves out the screensaver. With it the image
  ran 792 bytes over the app region on one and 1,064 on the other (2026-12-17 sync).
- `boards/md9600/config.mk`: voice leveling, voice EQ and the watch slots are off by default and out of the maximal
  build. With leveling and the EQ the default image ran 2,596 bytes over the app region (272 bytes with the EQ alone);
  with the watch slots and upstream's YSF, 6,960 bytes over.
- `boards/dm1701/config.mk`: the YSF hotspot (`CONFIG_HOTSPOT_YSF`) is off by default. With it the default image ran
  3,120 bytes over the app region. The maximal build still has it.
- `boards/dm1701/config.mk`: the hotspot screen's list of recent callers (`CONFIG_HOTSPOT_HISTORY`) and Wake on hotspot
  call (`CONFIG_HOTSPOT_WAKE`) are off by default. With them the `bench-diag` CI extra ran 356 bytes over the app
  region (188 bytes without the wake alone). The maximal build still has both.
- `boards/md9600/config.mk`: the hotspot screen's list of recent callers (`CONFIG_HOTSPOT_HISTORY`) is off by default.
  With it the default image ran 656 bytes over the app region. The maximal build still has it.
- `boards/md9600/config.mk`: Wake on hotspot call (`CONFIG_HOTSPOT_WAKE`) is off by default too. With it the default
  image ran 120 bytes over the app region. The maximal build still has it.
- `boards/dm32/config.mk`: the YSF hotspot is out of the maximal build, which ran 2,476 bytes over the app region with
  it. It is on by default, so `MAXIMAL_VARS` sets `CONFIG_HOTSPOT_YSF=n` as well. The default images keep it.
  So is the hotspot screen's list of recent callers (`CONFIG_HOTSPOT_HISTORY`), since the call history under a call
  coming in: the image ran 72 bytes over with both.
- `boards/mduv380/config.mk`: hotspot mode (the radio as an MMDVM modem for a host) is off by default and out of the
  maximal build, to make room for YSF. The owner's hotspot has a modem of its own. It frees 35,240 B of flash and
  6,888 B of RAM. With hotspot mode the maximal build overflowed the 720 KB app region (by 236 bytes after #23, which
  left out the backlight tests for it).
- `boards/mduv380/config.mk`: audio linking (USRP, the radio as the RF side of an AllStarLink or DVSwitch node on a
  computer) is off by default. With it, the 2026-12-21 sync and Call history together ran 1,368 bytes over the app
  region. The maximal build still has it.
- `boards/dm1701/config.mk`: the TFTP codeplug server (`CONFIG_TFTP`) is off by default since the 2026-12-27 sync. With
  it the default image ran 2,556 bytes over the app region. Upstream turned it off on `boards/mduv380` itself.
- Free space in the default images after the 2026-12-27 sync: `boards/mduv380` 5,056 bytes,
  `boards/dm1701` 5,876 and `boards/md9600` 19,568. The overflows above were measured before that sync, so some of what
  `boards/md9600` leaves out may fit again.
- `site/static/js/flasher/switchsince.js`: the time each of this fork's switches came in. A new switch needs its row.
- `boards/*/board.toml`: `ram_static`, the most static RAM each default image may use, is this fork's own figure
  (`docs/dev/ram.md`). At a sync, keep ours, build each default and record the figure `tools/ci.sh` prints.
- `boards/db25d/config.mk`: Italian is out of the maximal build, which ran 1,592 bytes over the app region with it.
- `boards/dm1801pro/config.mk`: Portuguese is out of the maximal build, which ran 15,500 bytes over with it.
- `boards/dm36/config.mk`: French stays out of the maximal build (upstream has it there), which ran over with it.
- `boards/dm1701/config.mk`: audio linking and Caller ID size are off by default. With them and the former YSF
  call screen the image ran 3,540 bytes over the app region after the 2026-12-21 sync.
- `boards/md9600/config.mk`: audio linking and SNMP are off by default. With them the image ran 7,488 bytes over the app
  region after the 2026-12-21 sync. The maximal build still has both.
- `boards/db25d/config.mk`, `boards/dm1701/config.mk`, `boards/mduv380/config.mk`, `boards/dm1701/board.toml`,
  `boards/mduv380/board.toml`: P25 trunking is out of these maximal builds, the Chinese images and the
  `debuglink-dmrip` CI extra since the 2026-12-21 sync. It is on by default, so `MAXIMAL_VARS` sets
  `CONFIG_P25_TRUNK=n`: `MAXIMAL_SKIP` alone only keeps the build from forcing it on.
- Voice leveling and Voice EQ (`CONFIG_RX_AGC`, `CONFIG_VOICE_EQ`, both on with DMR): the two together cost 3,928 B of
  flash and 456 B of RAM on the radio with 880 KB of code space (its amateur variant), and 3,444 B and 464 B on the one
  with 720 KB (GCC 13.3). Per switch, in `docs/feature-matrix.md`.
- `boards/gd88/config.mk`: YSF off by default and out of the maximal build. With it the RAM overflows by 920 bytes
  (GCC 15, at the 2026-12-17 sync).
- The code themes (Settings > Display > Theme, 30..37) make an exception to upstream's principle P5 ("colors carry
  meaning only", above `ui_colors_t` in `core/ui/ui_screens.h`): in a code theme, decoration may use the scheme's
  colors that carry no meaning. TX, RX and warnings keep the scheme's red, green, and orange or yellow; Home's other elements
  each take one of the scheme's other colors (`docs/spec/ui.md` 8).
- `core/imbe/imbeVoice.h`: the full-rate voice path's transmit queue holds 16 frames, YSF's, only in a build with YSF,
  and 8, P25's, without it, which keeps 96 bytes of RAM there. Upstream always gives it 16.

Internal names stay upstream's on purpose: `rfoundry_*` images, `RFOUNDRY_*` macros, the `rfoundry` tool, and the USB,
host link and protocol identity strings. Tools and other software read those.

## Fork-owned numbers

The standby blink and the extra themes take numbers upstream may use for something else. They will conflict textually
at an upstream sync and must be renumbered then.

| Number | Where | Use |
|---|---|---|
| SETTING 200 | debug link, RADIO op 24 (`core/debuglink/debuglink_view_radio.c`, `tools/rfoundry_debug.py`) | `standby_blink_s`. Ids from 200 are the fork's |
| View section 53, `leds` | debug link view sections (`DL_VIEW_TABLE` in `core/debuglink/debuglink.h`) | the LEDs and the blink count, then the screensaver's `saver.built`, `set.saver`, `set.saver_color`, `set.backlight_dim_s` and `set.backlight_off_s`. Since the 2026-12-09 sync upstream fixes every section's number (#1491), with `dmrip` at 40 and `sensors` at 41, and `tests/hil/test_view_sections.py` pins them, so `leds` moved from 40 to 42, after upstream's last. YSF (upstream #1358, merged upstream since the 2026-12-17 sync) took 42 to 44, so `leds` moved to 45, and at the 2026-12-21 sync Bluetooth, FOTA and `aprs_rx` took 45 to 47, so it moved to 48. At the 2026-12-27 sync upstream took 48 to 52 (`dmr_modem` to `board_more`), so it moved to 53. The next upstream section takes 53: renumber `leds` then, in the table, `VIEW_SECTIONS` in `tools/rfoundry_debug.py` and `PINNED` in that test |
| Settings byte 415, `rs_blink` | settings store page 1 (`core/settings/settings.h`), after `saver_color` | the blink interval + 1, 0 the default. It was byte 406 (`reserved11[0]`) until the 2026-12-09 sync, when upstream gave that byte to `bt_off`. A record this fork wrote before then holds the interval there, which a radio with a Bluetooth module reads once as Bluetooth off (Settings > Connections > Bluetooth turns it back on), and the blink goes back to its default |
| `UI_SET_STANDBY_BLINK_S` | `core/ui/ui_svc.h` | the id after the last upstream id (`UI_SET_POS_FIXED_ALT`, 170, so 171 since the 2026-12-27 sync; it was 170 since the 2026-12-21 sync, when upstream's Bluetooth ids took five more before it), just before the fork's other ids, so upstream's ids keep their numbers. A new upstream id lands in the same place and moves the fork's up by one. These ids are not stored |
| View section 54, `watch` | debug link view sections (`DL_VIEW_TABLE` in `core/debuglink/debuglink.h`), after `leds` | dual watch's slots: `watch.built`, `watch.n`, `watch.sel`, `watch.at`, `watch.busy` and per slot `watch.k`, `.lvl`, `.floor`, `.age_ms` (`docs/spec/debuglink.md`). It is 54 in every build (0 and nothing else without `CONFIG_WATCH_SLOTS`). It was 42, after `dmrip`, until the 2026-12-09 sync fixed upstream's numbers, then 43 until YSF (upstream #1358) took 42 to 44, then 46 until the 2026-12-21 sync (Bluetooth, FOTA, `aprs_rx`), then 49 until the 2026-12-27 sync; a new upstream section takes 53 and moves it, with `VIEW_SECTIONS` in `tools/rfoundry_debug.py` and `PINNED` in `tests/hil/test_view_sections.py`. RADIO op 20 gains select slots a..e (cmd 7) and cmd 9 slots; upstream took cmd 8 for the VFO pair in the same sync |
| Themes 16..37 | `UI_THEME_*` in `core/ui/ui_screens.h` | 16 Night (green), 17 Night (blue), 18 Night (yellow), 19 Night (cyan), 20 Night (pink), 21 Night (orange), 22 Mono Blue (was Monochrome), 23 Mono Green, 24 Mono Gray, 25 Mono Black, 26 Mono Pink, 27 Mono Orange, 28 Mono Yellow, 29 Mono Cyan, 30 Monokai, 31 Sunburst, 32 Xcode Midnight, 33 Dracula, 34 Solarized Dark, 35 Nord, 36 Gruvbox, 37 One Dark. Upstream's next theme would be 4, so neither the menu nor a stored value collides |
| Settings byte 416, `disp_flags` | settings store page 1 (`core/settings/settings.h`), after `rs_blink` | display flags; bit 0 Dim during receive, bit 1 Caller ID size Large, bit 2 reserved (it was the YSF call screen's until the 2026-12-31 sync), bit 5 Call history; bits 3-4 held more sizes in test builds and are cleared when the size is set. It was byte 407 (`reserved11[1]`) until the 2026-12-09 sync, which left 407 upstream's `reserved11`; upstream made 407 `bt_flags` in the 2026-12-21 sync, so a record this fork wrote before 2026-12-09 gives a radio with a Bluetooth module its old display flags as Bluetooth options once |
| `UI_SET_RX_DIM` | `core/ui/ui_svc.h` | Dim during receive, after `UI_SET_STANDBY_BLINK_S` |
| `UI_SET_SAVER`..`UI_SET_SAVER_DENSITY` | `core/ui/ui_svc.h` | the screensaver's style, color, speed and density (173..176), after `UI_SET_RX_DIM` (172) |
| Settings byte 412, `theme_x` | settings store page 1 (`core/settings/settings.h`), appended after upstream's last field | the fork theme, 0 for an upstream one. `theme` bits 0-1 keep the nearest upstream theme, and `theme_x` counts only while they still hold it, so a theme chosen in firmware without it wins. It was byte 399 until the 2026-12-02 sync, when upstream gave that byte to `aprs_cp_freq` (#1185). Upstream's next appended field lands here too: move this block after it at that sync |
| Settings bytes 413-414, `saver` and `saver_color` | settings store page 1, after `theme_x` | the screensaver: `saver` bit 0 Rain, bits 1-2 speed, bits 3-4 density, bits 5-6 time; `saver_color` 0 theme, 1..8 a fixed color. Move the block with `theme_x` when upstream appends a field |
| Settings byte 417 `dual_slots`, bytes 418-427 `dual_slot[5]`, byte 428 `watch_flags`, bytes 429-431 (the next rows) | settings store page 1, after `disp_flags` | dual watch's slot list: `dual_slots` bits 0-2 the count (0 = none stored), bits 3-5 the selected index; `dual_slot[i]` in `dual_b`'s encoding; `watch_flags` bit 0 Up/Down selects slot, bit 1 Compact dual watch; then the time offset, `rx_audio` and `fork_layout`, `sizeof(settings_t)` 432. They were 415-427 until the 2026-12-09 sync. Move them with `theme_x` when upstream appends a field |
| `UI_SET_WATCH_UPDOWN` | `core/ui/ui_svc.h` | Up/Down selects slot (Settings > Talk, 0 Off, 1 On), after `UI_SET_SAVER_DENSITY` (177) |
| Settings byte 429, `time_offset_q` | settings store page 1, after `watch_flags` | the GPS clock's offset from UTC in quarter hours, int8 -48..56 (outside reads 0). It took the first of `fork_reserved[3]` (was 427 until the 2026-12-09 sync); byte 430 is `rx_audio`, and no spare byte is left before `sizeof(settings_t)` 432 grows. Move it with `theme_x` when upstream appends a field |
| Settings byte 431, `fork_layout`, and `SETTINGS_FORK_LAYOUT` (1) | settings store page 1, always `settings_t`'s last byte; `core/settings/settings.c` `fork_fields` | the fork block's layout of the firmware that wrote the record, read from the record's own end. A field that moved after the record's layout loads as its default instead of another field's bytes (`docs/spec/settings-store.md` 3). **When a sync moves the block: bump `SETTINGS_FORK_LAYOUT`, give each moved field the new number in `fork_fields`, and keep `fork_layout` last** |
| `UI_SET_TIME_OFFSET` | `core/ui/ui_svc.h` | Settings > Location > Time offset, in minutes (-720..840, step 15), after `UI_SET_WATCH_UPDOWN` (178) |
| `UI_SET_SAVER_TIME` | `core/ui/ui_svc.h` | Settings > Display > Screensaver time (0 No limit, 1 5 min, 2 15 min, 3 30 min), after `UI_SET_TIME_OFFSET` (179) |
| Settings byte 430, `rx_audio` | settings store page 1, after `time_offset_q` | bits 0-2 the Voice leveling choice (0 Off, 1 Quiet, 2 Normal, 3 Loud, 4 Very loud), bits 3-5 the Voice EQ preset (0 Flat, 1 Clean, 2 Mid, 3 Boost, 4 Max), bits 6-7 kept 0; a value above 4 reads as 0. It took the second of `fork_reserved[2]` (the last spare byte), so `FORK_FIELD(rx_audio, 1)`: a record of the older fork layout reads Off and Flat. Move it with `theme_x` when upstream appends a field. Upstream's #1008 appends four bytes of its own to upstream's block; they are not taken |
| `UI_SET_VOICE_LEVELING`, `UI_SET_VOICE_EQ` | `core/ui/ui_svc.h` | Settings > Sound > Voice leveling (0..4) and Voice EQ (0..4), after `UI_SET_SAVER_TIME` (180, 181) |
| `UI_SET_BIG_CALLER` | `core/ui/ui_svc.h` | Settings > Display > Caller ID size (0 Small, 1 Large), after `UI_SET_VOICE_EQ` (182) |
| `UI_SET_HOME_HISTORY` | `core/ui/ui_svc.h` | Settings > Display > Call history (0, 1), after `UI_SET_BIG_CALLER` (183) |
| `UI_SET_HOTSPOT_WAKE` | `core/ui/ui_svc.h` | Settings > Display > Wake on hotspot call (0, 1), after `UI_SET_HOME_HISTORY` (184) |
| `UI_SET_WATCH_COMPACT` | `core/ui/ui_svc.h` | Settings > Talk > Compact dual watch (0, 1), after `UI_SET_HOTSPOT_WAKE` (185) |
| View section 55, `rxaudio` | debug link view sections (`DL_VIEW_TABLE` in `core/debuglink/debuglink.h`), after `watch` | the stored choices and, per mode, the leveler's levels and gain (`docs/spec/rx-agc.md` 4). It is 55 in every build (`built=0` without both switches, `bench_views.built=0` without `CONFIG_BENCH_VIEWS`); it was 47 until the 2026-12-21 sync and 50 until the 2026-12-27 one. A new upstream section takes 53 and moves it, with `VIEW_SECTIONS` in `tools/rfoundry_debug.py` and `PINNED` in `tests/hil/test_view_sections.py` |
| View section 56, `hs_ysf` | debug link view sections (`DL_VIEW_TABLE` in `core/debuglink/debuglink.h`), after `rxaudio` | the YSF hotspot's counters (`docs/spec/debuglink.md`). It was 51 until the 2026-12-27 sync. It is 56 in every build (`built=0` without `CONFIG_HOTSPOT_YSF`). A new upstream section moves it with the other fork sections, with `VIEW_SECTIONS` in `tools/rfoundry_debug.py` and `PINNED` in `tests/hil/test_view_sections.py` |
| `SF_BODY_LINE` | `core/ui/ui_nav.h`, screen flag 0x80 | a one-line list body drawn without the separator (the Hub's clock line). 0x80 is the last bit of `ui_scr_def_t.flags` (`uint8_t`): if upstream takes it, widen `flags` to `uint16_t` and move this flag to 0x100 |

## Upstream files this fork changes

Most fork code is in files of its own. These upstream files carry fork edits, so an upstream sync that touches them
needs a look. The first group is the watch slots (`CONFIG_WATCH_SLOTS`, dual watch with up to five slots, 2026-12-06);
resolve a conflict in these against `docs/ux/dual-watch.md` section 8 and `docs/spec/radio-features.md` 2.1.

| Subsystem | Files | What changed |
|---|---|---|
| Radio core | `core/radio/radio.h`, `radio_sm.c`, `radio_sm.h`, `radio_task.c` | `RADIO_DUAL_SLOTS`, the slot list API (`radio_req_dual_slots`, `radio_get_dual_slots`), `dual[]` and `dual_keep[]` sized by it, the rotation and looks over N slots, each slot's level and floor in the view |
| Settings | `core/settings/settings.h`, `settings.c` | bytes 417-431 (above) |
| UI, dual watch | `core/ui/ui_dual.c`, `ui_screens.c`, `ui_screens.h`, `ui_nav.h`, `ui_app.c`, `ui_find.c` | slots in place of A and B on the paths that can have three or more, the `#` actions, talk back with a return slot, the drop rule, the strip chip, `ui_draw_home_dual` handing off to the list Home (`core/ui/ui_watch.c`, new); Copy to VFO and Find's Tune VFO ask `ui_dual_vfo_free` first |
| UI services | `core/ui/ui_svc.h`, `ui_svc_radio.c`, `ui_svc_stub.c`, `ui_svc_storage.c` | `ui_svc_dual_slots`, `_get`, `_level`, `_slots_load`, `_slots_save` |
| Debug link | `core/debuglink/debuglink.h`, `debuglink_view.c`, `debuglink_view_radio.c`, `tools/rfoundry_debug.py` | view section 49, RADIO op 20 cmd 7 and 9, `scan slots`, `select 1..5` |
| Build | `config/features.mk`, `core/config.h`, `boards/rt10/config.mk` (`BOARD_UNSUPPORTED`) | `CONFIG_WATCH_SLOTS`, `CONFIG_GPS_CLOCK` (also in every board's `BOARD_UNSUPPORTED` that lists GPS) |
| Site | `site/data/screens.json`, `site/i18n/*.json` | the list Home and watch actions screens of the gallery, and their names |
| GPS clock (`CONFIG_GPS_CLOCK`, 2026-12-08) | `core/position/position.{c,h}`, `core/ui/ui_menus.c`, `ui_app.c`, `ui_nav.h`, `ui_screens.{c,h}` (`ui_draw_list`'s separator, `ui_list_rows`, the quick-list initializer), `ui_svc.h`, `ui_svc_position.c`, `ui_svc_storage.c`, `ui_svc_stub.c`, `core/settings/settings.h`, `core/config.h`, `docs/spec/{position,ui,settings-store}.md` | `position_utc_fix`, the Hub's `body` and `SF_BODY_LINE`, Settings > Location > Time offset, byte 427 |
| Screensaver time (`CONFIG_SCREENSAVER`, 2026-12-13) | `core/ui/ui_app.{c,h}` (`ui_app_status_t.saver_left_s`), `core/debuglink/debuglink_view.c` (`ui.saver_left_s` in the `link` section, after `ui.backlight`) | the seconds until the rain ends, for the debug link |
| Voice leveling and EQ (`CONFIG_RX_AGC`, `CONFIG_VOICE_EQ`, 2026-12-14) | `core/dmr/ambe/ambeVoice.{c,h}`, `core/imbe/imbeVoice.{c,h}` (the chain call in place of `miclimit_play_block`; the call's begin, identify and end), `core/radio/radio_{nxdn,p25,ysf}.c` (each call's caller for the leveler), `core/radio/radio_sm.c` (the stored choices to the chain, `rx_voice_configure`), `core/radio/voice_gain.h` (a comment: the gain is the chain's set gain), `core/settings/settings.{c,h}`, `core/ui/ui_menus.c`, `ui_svc_storage.c`, `ui_svc.h`, `core/debuglink/debuglink*`, `tools/rfoundry_debug.py`, `config/features.mk`, `core/config.h`, `Makefile` (`core/dsp` in `CORE_DIRS`), the catalogs | the shared receive chain in place of `miclimit_play_block`, byte 430, Settings > Sound, view section 50 |
| Code themes (`CONFIG_UI_EXTRA_THEMES`, 2026-12-19) | `core/ui/ui_screens.{c,h}` (the roles `zone`, `name`, `talk`, `chip`, `caller`, `caller_live`, `dbm` in `ui_colors_t`, used in dual watch in place of `fg` or `rx`; `ui_theme_signature`), `core/ui/ui_themes_extra.{c,h}` (the fork's own: every extra theme's colors), `core/ui/theme/registry.toml` and `themes/default/theme.toml` (the roles as color tokens 18 to 24, in each palette and on Home's items), `core/ui/ui_watch.c` (the same roles in the list of watch slots), `core/ui/gfx.{c,h}` (`gfx_solid_reserve`, the palette's entries for solid colors), `core/ui/ui_menus.c` (the theme list), `core/ui/ui_saver.c` (the rain's Theme color), `tests/host/sim/ui_sim.{c,h}`, `tests/host/uiSim.c` (the nearest-color check), `site/rfoundrysite/build.py` and `site/i18n/*.json` (the gallery's theme names) | eight more themes; an upstream change to a Home element's color takes the role in its place |
| Caller ID size (`CONFIG_BIG_CALLER`, 2026-12-20) | `core/ui/ui_screens.{c,h}` (`ui_big_caller_*`, `ui_dual_big_caller`, the call in `ui_draw_home_dual`, `ui_dual_pane_t.named`), `core/ui/ui_dual.c` (`named` set beside the caller text), `core/ui/ui_app.c` (the setting applied), `ui_menus.c`, `ui_svc.h`, `ui_svc_storage.c`, `core/settings/settings.h`, `boards/mduv380/config.mk` (off by default) | the callsign in the channel name's font during a call in dual watch (`docs/spec/ui.md` 2.7); `ui_watch.c` is the fork's own |
| Frame draw time and faster fills (2026-12-21) | `core/ui/ui.c` (`draw_timed` around `ui_app_draw`), `core/ui/ui_app.h` (`ui_app_status_t.draw_us`, `draw_max_us`), `core/debuglink/debuglink_view.c` (`ui.draw_us`, `ui.draw_max_us` after `ui.dual`), `core/ui/gfx.c` (`span` filling whole bytes at bpp 4) | how long a frame takes to draw, on the debug link; fills on 16-color panels two pixels a byte |
| Call history (`CONFIG_HOME_HISTORY`, 2026-12-21) | `core/ui/ui_screens.{c,h}` (`ui_home_history_*`, `hist_get`, `hist_field`, the `HISTORY` flag in `theme_flags`), `core/ui/theme/registry.toml` (fields 200 to 212, condition 31), `themes/default/theme.toml` (the one_of with `when = "history"` in Home's activity area, `component.hist_rest`), `tools/theme.py` (`--cfg HOME_HISTORY`), `Makefile`, `core/ui/ui_app.c` (the setting applied), `ui_menus.c`, `ui_svc.h`, `ui_svc_storage.c`, `core/settings/settings.h`, `config/features.mk`, `core/config.h` | the callers before the last one on Home (`docs/spec/ui.md` 2.9) |
| Hotspot callers (`CONFIG_HOTSPOT_HISTORY`, 2026-12-22) | `core/ui/ui_screens.{c,h}` (`ui_draw_hotspot`'s `calls` parameter and `noinline`, `draw_hotspot_last` split out of it, `draw_hotspot_row` and `draw_hotspot_calls` before it, `ui_dual_right`'s guard), `core/ui/ui_app.c` (`hotspot_tick`: the view taken each tick and the list noted from it; the draw uses that view), `config/features.mk`, `core/config.h`, `boards/md9600/config.mk` and `boards/dm1701/config.mk` (off by default), `tests/host/gfxTest.c` | the hotspot's recent callers (`docs/spec/ui.md` 2.10); `core/ui/hs_history.c` is the fork's own |
| Wake on hotspot call (`CONFIG_HOTSPOT_WAKE`, 2026-12-22) | `core/ui/ui_app.c` (`hs_wake`, the check in `hotspot_tick`, the setting applied), `ui_menus.c`, `ui_svc.h`, `ui_svc_storage.c`, `core/settings/settings.h`, `core/radio/radio_sm.c` (a comment in `radio_view_wakes`), `core/hotspot/hotspot.{c,h}` (the view's `cw` and `rf_call`, `view_state`, `hotspot_view_on_air`; also read by the recent callers), `config/features.mk`, `core/config.h`, `boards/md9600/config.mk` and `boards/dm1701/config.mk` (off by default) | a hotspot call lights the screen (`docs/spec/ui.md` 2.11) |
| Compact dual watch (`CONFIG_WATCH_COMPACT`, 2027-01-01) | `core/ui/ui_screens.{c,h}` (`ui_dual_list`, `UI_DUAL_CALLS`, `ui_dual_t.compact`; the strip says W2), `core/ui/ui_dual.c` (`NUMBERED()` and `COMPACT()` beside `MANY()`), `ui_app.c`, `ui_menus.c`, `ui_svc.h`, `ui_svc_storage.c`, `core/settings/settings.h`, `config/features.mk`, `core/config.h` | two slots shown as the list of three or more (`docs/ux/dual-watch.md` 8.8) |
| Bench views (`CONFIG_BENCH_VIEWS`, 2027-01-02) | `config/features.mk`, `core/config.h`, `core/hostlink/build_info.c`, `core/debuglink/debuglink_view.c`, `debuglink_view_radio.c`, `core/ui/ui.c` (`draw_timed`) | the fork's `leds`, `watch` and `rxaudio` sections, `ui.draw_us`, `ui.draw_max_us` and `ui.saver_left_s` are built only for the radio tests. Their section numbers stay taken in every build |
| Hotspot stop holds (2026-12-22) | `core/hostlink/hostlink.{c,h}`, `hostlink_policy.c` (`hostlink_gate_t` in place of `hotspot_allowed`; `hostlink_hotspot_stop`, `_resume`, `_held`), `core/ui/ui_app.c` (`hotspot_key`), `ui_menus.c` (Tools > Hotspot's Start hotspot row and body), `core/debuglink/debuglink_view.c` (`hostlink.held` after `hostlink.left`), `tests/host/sim/ui_sim.c` (`hotspot:host`, `hsheld`), `docs/spec/{debuglink,mmdvm-protocol,open-firmware-cps,ui}.md` | a stop on the radio holds the hotspot off until Start hotspot, Hotspot allowed off, or a restart; the debug link's exit (op 14) still lets the next session start it |
| Tests and docs | `tests/host/*`, `tests/hil/*`, `docs/spec/{radio-features,debuglink,settings-store}.md`, `docs/ux/dual-watch.md`, `docs/user/12-scan.md`, `docs/build-config.md`, `docs/feature-matrix.md`, the translation catalogs | flows, HIL, the gallery |

## Releases

The fork releases images for its two radios by hand, under upstream's release names (`vYY.M`, `vYY.M.N`, `vYY.MbN`:
[docs/dev/release.md](docs/dev/release.md#release-names)). A release holds each image the README's
[Radios this fork releases](README.md#radios-this-fork-releases) lists, its manifest and one `SHA256SUMS`, as
`tools/release.py` writes them. `rfoundry flash --release <tag> --repo zyphost/BourneAgainRadioFoundry` and the web
installer's own-build fields both read these files. **No file in a release carries the codec**: never attach a
`*_codec.bin`.

1. A pull request moves the `CHANGELOG.md` entries from **Unreleased** to a heading for the release, and the owner
   merges it.
2. Tag `main` and push the tag:
   ```
   git tag -a v26.12 -m "Bourne Again RadioFoundry v26.12"
   git push origin v26.12
   ```
3. In a clean checkout of the tag (no tracked changes), build each image with `RELEASE=<tag>`:
   `make BOARD=<id> RELEASE=v26.12`, plus `VARIANT=<name>` or the build option (`NAME=value`) its file name carries.
   Then package it with the same choice:
   ```
   tools/release.py --board <id> [--variant <name>] [--build-option NAME=value] --version v26.12 --out dist
   ```
   Each run reports the codec as "not included". If one doesn't, stop.
4. Create the release with the files and the release's changelog entries as its notes:
   ```
   gh release create v26.12 dist/* -R zyphost/BourneAgainRadioFoundry --verify-tag \
       --title "Bourne Again RadioFoundry v26.12" --notes-file NOTES.md
   ```
5. Check the release with `rfoundry flash --release v26.12 --repo zyphost/BourneAgainRadioFoundry --board <id>
   --dry-run --no-probe` for each radio, then remove `dist/`.

## CI

### GitHub Actions

Pull requests and `main` are built and tested by upstream's workflows, on GitHub's hosted runners (free for a public
repository). Repository settings:

- Settings > Actions: Actions on, GitHub's own actions only, full-length commit SHAs required (as upstream has it).
- Repository variable `RFOUNDRY_CI_GITHUB` = `true`. Upstream's `ci.yml` and `nightly.yml` run on GitHub only when it
  is set ([docs/dev/ci.md](docs/dev/ci.md)).

| Workflow | Runs on | What it does |
|---|---|---|
| `pr-tests.yml` | every pull request | host tests, Python and license checks, every board's default build with zero warnings (one job per toolchain), the manual check. `PR checks` fails when any of them failed |
| `ci.yml` | a push to `main` that changes the build; by hand | the same jobs, on `main` |
| `nightly.yml` | 07:17 UTC daily, when `main` changed since the last run that passed; by hand | every board's feature matrix, the long local run |
| `ui-gallery.yml`, `ui-gallery-comment.yml` | a pull request that changes the UI | renders the gallery and comments with the changed screens. The pictures live on the `ui-previews` branch, which the workflow rebuilds on each run |
| `beep-reel.yml` | a pull request that changes the beeps | before and after videos, as an artifact |

Turned off (Actions > the workflow > Disable workflow), since they don't apply to this fork:

| Workflow | Why |
|---|---|
| `release.yml`, `manual.yml` | They publish upstream-style releases on a `v*` tag: every radio, and rfoundry executables that download upstream's images. The fork makes its releases by hand ([Releases](#releases)) |
| `site.yml` | It deploys upstream's web site, with upstream's secret |
| `hil.yml` | It needs a self-hosted runner with a radio attached |

GitHub's runners have no AMBE codec, so they build the images without it. The images to flash are built locally.

### Locally

A full `tools/ci.sh` takes about 4.5 hours on the developer's Raspberry Pi 5, nearly all of it every board's feature
matrix. `nightly.yml` covers that now. Before pushing, run the tier that fits the change. `<ids>` is the board ids in
the [README's Building section](README.md#building), comma separated:

| Change | Command | Time on the Pi |
|---|---|---|
| Any change | `tools/ci.sh --quick --board <ids>` | about 25 minutes, most of it the host tests and Python checks |
| Code under a `CONFIG_` switch | also each switch touched, off: `make BOARD=<b> CONFIG_X=n BUILD=build/t-x` ([AGENTS.md](AGENTS.md), "How to work here") | a minute or two each |
| An upstream sync | `tools/ci.sh --board <ids>` | about 2.5 hours |
| Only when choosing to | `tools/ci.sh` (every board) | about 4.5 hours |

On GitHub, a pull request's checks take about 25 minutes, most of it the unit tests. The fork's time limits are longer than
upstream's: 45 minutes for the unit tests, 150 for each half of the nightly matrix.

Put the rfoundry virtual environment first on `PATH`, or the Python steps skip (`PATH=~/.venvs/rfoundry/bin:$PATH`).
Remove `build/ci` once the run passes.

### Compiler cache

The firmware builds go through [ccache](https://ccache.dev), so building a configuration again compiles only what
changed. A clean build of a board without link time optimization (LTO) takes about 27 s on the Pi, and 5 s once the
cache holds it. Two limits:

- The feature matrix gains almost nothing. Each of its configurations passes a different set of `-D` switches, and
  `-g3` writes them into the debug information, so ccache can't share an object between two configurations.
- With LTO, only the third-party files are cached. GCC writes no call graph for an LTO compile, so ccache won't store
  it, and leaving the flag out changes the image.

The Makefile reads the cross compilers from `ARM_GCC_DIR` and `CSKY_GCC_DIR`. A directory per toolchain puts ccache in
front of the compiler and links the other tools, and those two variables point at it:

```
sudo apt install ccache && ccache --set-config max_size=20G
mkwrap() {   # wrapper dir, the toolchain's bin dir, its prefix
  mkdir -p "$1"
  for t in "$2/$3"*; do ln -sf "$t" "$1/"; done
  for c in gcc g++; do
    rm -f "$1/$3$c"
    printf '#!/bin/sh\nexec /usr/bin/ccache %s "$@"\n' "$2/$3$c" > "$1/$3$c" && chmod +x "$1/$3$c"
  done
}
mkwrap ~/opt/ccache-arm ~/opt/arm-gnu-toolchain-13.3.rel1-aarch64-arm-none-eabi/bin arm-none-eabi-
mkwrap ~/toolchains/ccache-csky ~/toolchains/csky-elf/bin csky-elf-
# in ~/.profile:
export ARM_GCC_DIR="$HOME/opt/ccache-arm/" CSKY_GCC_DIR="$HOME/toolchains/ccache-csky/"
```

Rebuild the wrapper directory when a toolchain moves to a new version. Without the two variables the build uses the
compilers directly.
