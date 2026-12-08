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

```
git switch main && git pull
git switch -c feat/<topic>
# edit, then build and test as in AGENTS.md, "Build and test"
git push -u origin feat/<topic>
gh pr create -R zyphost/BourneAgainRadioFoundry --base main --fill
```

Before merging:

- Every radio listed in the [README's fork notice](README.md) builds with zero warnings.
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

## Upstream

- The `upstream` remote is fetch-only: its push URL is `DISABLE`
  (`git remote set-url --push upstream DISABLE`).
- This fork sends no pull requests, issues or comments upstream for now.
- In this fork, `gh` defaults to the parent repository. Pass `-R zyphost/BourneAgainRadioFoundry` every time.

## Fork-only changes

Branding is kept small so upstream merges stay clean:

- The About page's firmware name (`core/ui/ui_menus.c`).
- The BARF boot splash, in its own file (`core/ui/ui_splash_barf.c`, `CONFIG_BARF_SPLASH`). Upstream's
  `ui_draw_splash` only gains one call to it, and `ui_task` (`core/ui/ui.c`) one call that puts the saved theme in
  force before the splash, so a change to upstream's splash or boot path still merges.
- The title of the radio's two web pages (`core/net/http_assets/index.html`, `core/net/webctl_assets/index.html`).
- The banner at the top of `README.md`.
- This file and `CHANGELOG.md`.

Internal names stay upstream's on purpose: `rfoundry_*` images, `RFOUNDRY_*` macros, the `rfoundry` tool, and the USB,
host link and protocol identity strings. Tools and other software read those.

## Fork-owned numbers

The standby blink and the extra themes take numbers upstream may use for something else. They will conflict textually
at an upstream sync and must be renumbered then.

| Number | Where | Use |
|---|---|---|
| SETTING 200 | debug link, RADIO op 24 (`core/debuglink/debuglink_view_radio.c`, `tools/rfoundry_debug.py`) | `standby_blink_s`. Ids from 200 are the fork's |
| View section 40, `leds` | debug link view sections (`core/debuglink/debuglink.h`) | the LEDs and the blink count, then the screensaver's `saver.built`, `set.saver`, `set.saver_color`, `set.backlight_dim_s` and `set.backlight_off_s`. It sits in the contiguous range, after upstream's last section (39, `power`), so it can collide with the next upstream section. Inserting it moves `dmrip` from 40 to 41, and `VIEW_SECTIONS` in `tools/rfoundry_debug.py` follows, so this fork's tool and upstream's firmware disagree on sections 40 and 41: `dmrip status` against upstream firmware breaks. Section 41 (`dmrip`) is now reserved in every build: without `CONFIG_DEBUGLINK_DMRIP` it prints only `dmrip.built=0`, so the sections after it keep their numbers |
| View section 42, `watch` | debug link view sections (`core/debuglink/debuglink.h`), after `dmrip` | dual watch's slots: `watch.built`, `watch.n`, `watch.sel`, `watch.at`, `watch.busy` and per slot `watch.k`, `.lvl`, `.floor`, `.age_ms` (`docs/spec/debuglink.md`). It is 42 in every build (0 and nothing else without `CONFIG_WATCH_SLOTS`). It sits in the contiguous range, so it collides with the next upstream section: renumber it then, with `VIEW_SECTIONS` in `tools/rfoundry_debug.py`. RADIO op 20 gains cmd 7 select slots a..e and cmd 8 slots |
| Settings byte 406, `rs_blink` | settings store page 1 (`core/settings/settings.h`) | the blink interval + 1. It was `reserved11[0]`, so every record this fork writes has a non-zero byte 406, which upstream's firmware ignores as reserved |
| `UI_SET_STANDBY_BLINK_S` | `core/ui/ui_svc.h` | the id after the last upstream id, just before `UI_SET_COUNT`, so upstream's ids keep their numbers. A new upstream id lands in the same place |
| Themes 16..29 | `UI_THEME_*` in `core/ui/ui_screens.h` | 16 Night (green), 17 Night (blue), 18 Night (yellow), 19 Night (cyan), 20 Night (pink), 21 Night (orange), 22 Mono Blue (was Monochrome), 23 Mono Green, 24 Mono Gray, 25 Mono Black, 26 Mono Pink, 27 Mono Orange, 28 Mono Yellow, 29 Mono Cyan. Upstream's next theme would be 4, so neither the menu nor a stored value collides |
| Settings byte 407, `disp_flags` | settings store page 1 (`core/settings/settings.h`) | display flags; bit 0 Dim during receive. It was `reserved11[1]`, the last spare byte of page 1 |
| `UI_SET_RX_DIM` | `core/ui/ui_svc.h` | Dim during receive, after `UI_SET_STANDBY_BLINK_S` |
| `UI_SET_SAVER`..`UI_SET_SAVER_DENSITY` | `core/ui/ui_svc.h` | the screensaver's style, color, speed and density (164..167), after `UI_SET_RX_DIM` |
| Settings byte 412, `theme_x` | settings store page 1 (`core/settings/settings.h`), appended after upstream's last field | the fork theme, 0 for an upstream one. `theme` bits 0-1 keep the nearest upstream theme, and `theme_x` counts only while they still hold it, so a theme chosen in firmware without it wins. It was byte 399 until the 2026-12-02 sync, when upstream gave that byte to `aprs_cp_freq` (#1185). Upstream's next appended field lands here too: move this block after it at that sync |
| Settings bytes 413-414, `saver` and `saver_color` | settings store page 1, after `theme_x` | the screensaver: `saver` bit 0 Rain, bits 1-2 speed, bits 3-4 density; `saver_color` 0 theme, 1..8 a fixed color. Move them with `theme_x` when upstream appends a field |
| Settings byte 415 `dual_slots`, bytes 416-425 `dual_slot[5]`, byte 426 `watch_flags` | settings store page 1, after `saver_color` | dual watch's slot list: `dual_slots` bits 0-2 the count (0 = none stored), bits 3-5 the selected index; `dual_slot[i]` in `dual_b`'s encoding; `watch_flags` bit 0 Up/Down selects slot. Byte 427 is the next row. Move them with `theme_x` when upstream appends a field |
| `UI_SET_WATCH_UPDOWN` | `core/ui/ui_svc.h` | Up/Down selects slot (Settings > Talk, 0 Off, 1 On), after `UI_SET_SAVER_DENSITY` |
| Settings byte 427, `time_offset_q` | settings store page 1, after `watch_flags` | the GPS clock's offset from UTC in quarter hours, int8 -48..56 (outside reads 0). It was `fork_reserved[1]`, the last spare byte of the fork's block: the next fork setting grows the record past `sizeof(settings_t)` 428. Move it with `theme_x` when upstream appends a field |
| `UI_SET_TIME_OFFSET` | `core/ui/ui_svc.h` | Settings > Location > Time offset, in minutes (-720..840, step 15), after `UI_SET_WATCH_UPDOWN` |
| `SF_BODY_LINE` | `core/ui/ui_nav.h`, screen flag 0x80 | a one-line list body drawn without the separator (the Hub's clock line). 0x80 is the last bit of `ui_scr_def_t.flags` (`uint8_t`): if upstream takes it, widen `flags` to `uint16_t` and move this flag to 0x100 |

## Upstream files this fork changes

Most fork code is in files of its own. These upstream files carry fork edits, so an upstream sync that touches them
needs a look. The first group is the watch slots (`CONFIG_WATCH_SLOTS`, dual watch with up to five slots, 2026-12-06);
resolve a conflict in these against `docs/ux/dual-watch.md` section 8 and `docs/spec/radio-features.md` 2.1.

| Subsystem | Files | What changed |
|---|---|---|
| Radio core | `core/radio/radio.h`, `radio_sm.c`, `radio_sm.h`, `radio_task.c` | `RADIO_DUAL_SLOTS`, the slot list API (`radio_req_dual_slots`, `radio_get_dual_slots`), `dual[]` and `dual_keep[]` sized by it, the rotation and looks over N slots, each slot's level and floor in the view |
| Settings | `core/settings/settings.h`, `settings.c` | bytes 415-427 (above) |
| UI, dual watch | `core/ui/ui_dual.c`, `ui_screens.c`, `ui_screens.h`, `ui_nav.h`, `ui_app.c`, `ui_find.c` | slots in place of A and B on the paths that can have three or more, the `#` actions, talk back with a return slot, the drop rule, the strip chip, `ui_draw_home_dual` handing off to the list Home (`core/ui/ui_watch.c`, new); Copy to VFO and Find's Tune VFO ask `ui_dual_vfo_free` first |
| UI services | `core/ui/ui_svc.h`, `ui_svc_radio.c`, `ui_svc_stub.c`, `ui_svc_storage.c` | `ui_svc_dual_slots`, `_get`, `_level`, `_slots_load`, `_slots_save` |
| Debug link | `core/debuglink/debuglink.h`, `debuglink_view.c`, `debuglink_view_radio.c`, `tools/rfoundry_debug.py` | view section 42, RADIO op 20 cmd 7 and 8, `scan slots`, `select 1..5` |
| Build | `config/features.mk`, `core/config.h`, `boards/rt10/config.mk` (`BOARD_UNSUPPORTED`) | `CONFIG_WATCH_SLOTS`, `CONFIG_GPS_CLOCK` (also in every board's `BOARD_UNSUPPORTED` that lists GPS) |
| Site | `site/data/screens.json`, `site/i18n/*.json` | the list Home and watch actions screens of the gallery, and their names |
| GPS clock (`CONFIG_GPS_CLOCK`, 2026-12-08) | `core/position/position.{c,h}`, `core/ui/ui_menus.c`, `ui_app.c`, `ui_nav.h`, `ui_screens.{c,h}` (`ui_draw_list`'s separator, `ui_list_rows`, the quick-list initializer), `ui_svc.h`, `ui_svc_position.c`, `ui_svc_storage.c`, `ui_svc_stub.c`, `core/settings/settings.h`, `core/config.h`, `docs/spec/{position,ui,settings-store}.md` | `position_utc_fix`, the Hub's `body` and `SF_BODY_LINE`, Settings > Location > Time offset, byte 427 |
| Tests and docs | `tests/host/*`, `tests/hil/*`, `docs/spec/{radio-features,debuglink,settings-store}.md`, `docs/ux/dual-watch.md`, `docs/user/12-scan.md`, `docs/build-config.md`, `docs/feature-matrix.md`, the translation catalogs | flows, HIL, the gallery |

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
| `release.yml`, `manual.yml` | They publish upstream-style GitHub releases on a `v*` tag. The fork doesn't publish releases |
| `site.yml` | It deploys upstream's web site, with upstream's secret |
| `hil.yml` | It needs a self-hosted runner with a radio attached |

GitHub's runners have no AMBE codec, so they build the images without it. The images to flash are built locally.

### Locally

A full `tools/ci.sh` takes about 4.5 hours on the developer's Raspberry Pi 5, nearly all of it every board's feature
matrix. `nightly.yml` covers that now. Before pushing, run the tier that fits the change. `<ids>` is the board ids in
the [README's fork notice](README.md), comma separated:

| Change | Command | Time on the Pi |
|---|---|---|
| Any change | `tools/ci.sh --quick --board <ids>` | about 25 minutes, most of it the host tests and Python checks |
| Code under a `CONFIG_` switch | also each switch touched, off: `make BOARD=<b> CONFIG_X=n BUILD=build/t-x` ([AGENTS.md](AGENTS.md), "How to work here") | a minute or two each |
| An upstream sync | `tools/ci.sh --board <ids>` | about 2.5 hours |
| Only when choosing to | `tools/ci.sh` (every board) | about 4.5 hours |

On GitHub, a pull request's checks take about 10 minutes.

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
