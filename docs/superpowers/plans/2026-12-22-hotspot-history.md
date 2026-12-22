<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 The RadioFoundry Authors -->
# Hotspot call history and screen wake: implementation plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or
> superpowers:executing-plans to implement this plan task by task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** the hotspot screen lists the hotspot's recent callers, and, with a setting on, the screen wakes while a
call is on the air through the hotspot.

**Architecture:** UI only. Each UI tick in hotspot mode reads `hotspot_get_view()`. The tick updates a small list of
callers in a host-testable module (`core/ui/hs_history.c`) and asks for a wake while a call is on the air. The draw
path renders the list in the hotspot screen's free space. The hotspot engine, the host link and the radio core stay as
they are.

**Tech stack:** C (firmware UI), host tests (`tests/host`), the UI simulator (`tests/host/sim/ui_sim.c`).

**Spec:** `docs/superpowers/specs/2026-12-22-hotspot-history-design.md`

## Global constraints

- **Build switch:** `CONFIG_HOTSPOT_HISTORY` in `config/features.mk`, `core/config.h` and `docs/build-config.md`. It
  defaults to `$(CONFIG_HOTSPOT)` and is an error with HOTSPOT off, as `CONFIG_HOTSPOT_YSF` is. Add it to `FEATURES`
  after `HOTSPOT_YSF`. Every build stays clean with it off.
- **The screen wake** (Task 3) is a setting, Off by default, with its own switch `CONFIG_HOTSPOT_WAKE` (= HOTSPOT).
- **Guards:** guard each definition with the same condition as its callers. `draw_history_row`
  (`core/ui/ui_screens.c`, now `#if CONFIG_HOME_HISTORY`) becomes `#if CONFIG_HOME_HISTORY || CONFIG_HOTSPOT_HISTORY`
  if Task 2 uses it.
- **Translations:** text a user reads is marked `TR(KEY, "English")`, run `python3 tools/i18n.py --sync`, and is
  translated into `core/ui/lang/{es,fr,it,zh}.po`. The radio has no "now" string yet. Add one, for example
  `TR(PART_NOW, "now")`, following docs/dev/translating.md key names.
- **Sample callsigns** in the simulator, the tests and the gallery are fictitious, Q0 prefix (`Q0TEST`, `Q0ALF`,
  `Q0BRV`, `Q0CHL`). Never a real callsign.
- **Docs:** generic docs name no radio (`tools/check_generic.py`). Run `python3 tools/check_doc_links.py`.
- **Firmware:** `make BOARD=dm32 VARIANT=amateur`, `make BOARD=mduv380` and `make BOARD=md9600` each build with 0
  warnings. The MD-9600 had 92 B free on main e4146dbe. If it overflows, set `CONFIG_HOTSPOT_HISTORY ?= n` in
  `boards/md9600/config.mk` with a one-line reason, as `boards/dm1701/config.mk` does for HOTSPOT_YSF. If the wake
  alone overflows it, report that.
- **Environment for every build or test command:**
  `export RFOUNDRY_THIRD_PARTY=/home/aarong/code/zyphost/BourneAgainRadioFoundry/third_party ARM_GCC_DIR=$HOME/opt/ccache-arm/ CSKY_GCC_DIR=$HOME/toolchains/ccache-csky/ PATH=~/.venvs/rfoundry/bin:$PATH`
- **Commits:** SPDX headers on new files. The last line of each commit message is
  `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`.
- **Never** push, touch a radio, a serial port or a service, or run HIL beyond `--collect-only`. Clean room: never open
  MMDVMHost or other GPL radio firmware source.

## Review focus

1. **A YSF call joined late:** the view has `ysf` set and an empty `ysf_call` until a header is heard. No empty row
   appears, and the caller is added once the callsign shows. (Task 1 test.)
2. **Back-to-back room calls on a busy room:** caller A, then B, then A again. The list reads A, B. A's age is "now"
   while A talks. Nothing is duplicated. (Task 1 test.)
3. **A session switch between YSF and DMR:** entries of both kinds stay. A DMR ID never matches a YSF callsign entry.
   (Task 1 test.)
4. **`hal_millis()` wrap:** ages use unsigned subtraction (`now - ms`). There is no ordering by comparing times.
   (Task 1 test with times near `UINT32_MAX`.)
5. **The backlight on a quiet hotspot:** with no call on the air, the screen dims and goes off on the user's timers as
   today. With the setting on, a call wakes the screen, and the timers restart from the call's end. With the setting
   off, nothing changes. (Task 3 flow tests.)

---

### Task 1: The caller list, its switch and its tests

**Files:**
- Create: `core/ui/hs_history.h`, `core/ui/hs_history.c` (no RTOS calls, no drawing)
- Modify: `config/features.mk`, `core/config.h`, `docs/build-config.md`, the firmware build's source list (wherever
  `core/ui/*.c` files are listed, if not by wildcard)
- Test: `tests/host/hsHistoryTest.c`, plus its target in `tests/host/Makefile` (add it to the default test list)

**Interfaces (produces):**
```c
#define HS_HISTORY_MAX 10	// rows for the tallest screen
typedef struct {
	char call[YSF_CS_LEN + 1];	// a YSF caller's callsign; "" for DMR
	uint32_t id;			// a DMR caller's ID; 0 for YSF
	bool ysf;
	bool net;			// last heard from the network (else from RF)
	bool live;			// on the air at the last note
	uint32_t ms;			// last heard: the last note while live, else when added
} hs_history_entry_t;
typedef struct {
	hs_history_entry_t e[HS_HISTORY_MAX];
	uint8_t n;
} hs_history_t;
void hs_history_note(hs_history_t *h, const hotspot_view_t *v, uint32_t now_ms);
uint8_t hs_history_count(const hs_history_t *h);
const hs_history_entry_t *hs_history_get(const hs_history_t *h, uint8_t i);	// 0 = newest; NULL past the end
```

The rules of `hs_history_note`:
- **The caller:** `v->ysf && v->ysf_call[0]` gives the YSF callsign; `!v->ysf && v->src != 0` gives the DMR ID.
  Anything else changes nothing.
- **live:** `v->from_net ? v->transmitting : v->receiving`.
- **Top entry:** if the caller is the top entry, update `net` and `live`, and set `ms = now_ms` when live.
- **Earlier entry:** if the caller is an earlier entry, move it to the top and update it as above.
- **New caller:** insert at the top with `ms = now_ms`, dropping the oldest past `HS_HISTORY_MAX`.
- **Others:** an entry that is not the caller now is never live.

- [ ] **Step 1: Write the failing tests** in `tests/host/hsHistoryTest.c`, using the CHECK style of the other host
  tests. Each builds `hotspot_view_t` values by hand:
  - `empty_view_adds_nothing`: a view with no caller leaves `n == 0`.
  - `ysf_late_entry`: `ysf=true`, `ysf_call=""`, receiving: `n == 0`; then `ysf_call="Q0TEST"`: `n == 1`,
    `call == "Q0TEST"`, `net == false`, `live == true`.
  - `repeat_moves_to_top`: Q0ALF, Q0BRV, then Q0ALF from the net. Order Q0ALF, Q0BRV, `n == 2`, Q0ALF's `net == true`.
  - `age_from_end`: Q0ALF live at t=1000 and 5000, then not live at 9000: `ms == 5000`.
  - `capacity`: 12 different callers: `n == HS_HISTORY_MAX`, newest first, the two oldest dropped.
  - `dmr_and_ysf_apart`: DMR src 3100001 and a YSF call give two entries, and neither matches the other.
  - `wrap`: notes at `UINT32_MAX - 10` and then at 20 keep the order and give `ms == 20` for the live entry.
- [ ] **Step 2: Run and see them fail.** `make -C tests/host hsHistoryTest && tests/host/hsHistoryTest` fails to
  build or fails its checks.
- [ ] **Step 3: Implement** `hs_history.c` with the rules above, and add the switch. The file compiles to nothing with
  `CONFIG_HOTSPOT_HISTORY` off.
- [ ] **Step 4: Run and see them pass.** Then `make -C tests/host -j4` exits 0 with no "warning:" lines.
- [ ] **Step 5: Commit** as "Hotspot: a list of recent callers (CONFIG_HOTSPOT_HISTORY)".

### Task 2: The list on the hotspot screen

**Files:**
- Modify: `core/ui/ui_app.c` (a `static hs_history_t` noted each tick in hotspot mode, near the `in_hotspot()` block
  of `ui_app_tick` ~3153, and handed to the draw), `core/ui/ui_screens.c` (`ui_draw_hotspot` ~4520), `core/ui/ui.h` or
  `ui_nav.h` (the draw's new parameter or a getter)
- Modify: `tests/host/sim/ui_sim.c` (`hotspot_get_view` ~718, the `hotspot` command ~4691)
- Modify: `tests/host/uiSim.c` (gallery scenes ~283), `tests/host/uiFlowTest.c` (the "15 ... hotspot" flows ~1134)
- Modify: `docs/spec/ui.md` (a section after 2.9 on the hotspot screen's caller list), `docs/user/14-hotspot.md` and
  `docs/i18n/zh/user/14-hotspot.md` (the screen description), `CHANGELOG.md` (a new top entry, no PR number yet)

**Interfaces (consumes):** Task 1's `hs_history_*`, `draw_history_row(font, y, who, more, age_ms, color)`, `sb_age`.

The drawing:
- The rows start where today's last-call line is.
- **Row 0** is the current or last call, with the text today's line has (for DMR, the `src → TG dst` form). Its age is
  at the right: "now" while live, else `sb_age(now - ms)`.
- **Rows 1 and on** are the other entries, newest first: "Net " or "RF ", then the callsign or the DMR ID, with the age
  at the right. They continue while a row fits above the hint row.
- A screen with room for only one row draws today's line.
- With the list empty, "No calls yet" stays.
- The simulator needs a way to make calls. Add commands, for example `hscall:<CALL>:net|rf` (a live YSF call from that
  caller) and `hscall:end` (no call on the air). Its `hotspot_get_view` reports them. Times come from the simulator's
  clock (`wait:N`).

- [ ] **Step 1: Write the failing flow tests** in `uiFlowTest.c`:
  - "15 YSF hotspot list: three callers": calls from Q0ALF, Q0BRV and Q0CHL with waits between them. The screen shows
    all three, and `hides=No_calls_yet`. Use the flow table's existing checks; if one shows row order, check
    Q0CHL above Q0ALF.
  - "15 YSF hotspot list: a caller again moves up": Q0ALF, Q0BRV, then Q0ALF again. Q0ALF shows once.
  - "15 YSF hotspot list: now while talking": a live call shows "now".
- [ ] **Step 2: Run and see them fail:** `make -C tests/host uiFlowTest && tests/host/uiFlowTest`.
- [ ] **Step 3: Implement** the tick update, the drawing and the simulator commands. Add the "now" key and translate
  it into es, fr, it and zh.
- [ ] **Step 4: Gallery:** add a scene `hotspot_ysf_history` to the YSF-only gallery (uiSimYsf, `GALLERY_YSF_ONLY`)
  that makes four or five calls with waits, so the ages differ. Run `make -C tests/host ui-gallery`. Commit only the new
  `hotspot_ysf_history.png` files and any hotspot PNG whose change you meant, plus the gallery sheets if the generator
  rewrites them.
- [ ] **Step 5: Run** `make -C tests/host -j4` (0 warnings), `python3 tools/i18n.py --check` and
  `python3 tools/check_doc_links.py`, plus `python3 tools/check_generic.py`.
- [ ] **Step 6: Commit** as "UI: the hotspot screen lists its recent callers", with the docs in the same commit or a
  docs commit after it.

### Task 3: The screen wakes for a hotspot call, as a setting

**What the owner asked:** while a call is on the air through the hotspot, the screen lights, and the Backlight Dim and
Off timers run from the call's end. A toggle, **Off by default**, because a lit screen costs battery on a busy room.

**Pattern to copy:** the Call history toggle. `grep -rn "HOME_HISTORY\|SETTINGS_DISP_HISTORY"` lists every place it
is wired: `core/settings/settings.h`, `core/ui/ui_svc.h`, `core/ui/ui_svc_storage.c`, `core/ui/ui_menus.c`,
`config/features.mk`, `core/config.h`, `docs/build-config.md`, `docs/spec/ui.md`, `docs/spec/settings-store.md`,
`FORK.md`, `tests/host/sim/ui_sim.c`, `tests/host/uiFlowTest.c` and `tests/host/radioCoreTest.c`. Wire the new toggle
in each of those the same way, unless one plainly doesn't apply.

**Values:**
- Switch `CONFIG_HOTSPOT_WAKE`, default `$(CONFIG_HOTSPOT)`. It is an error with HOTSPOT off. Add it to `FEATURES`
  after `HOTSPOT_HISTORY`.
- Settings bit `SETTINGS_DISP_HS_WAKE 0x40u` in `settings_t.disp_flags`. Bit 6 is free; bits 3-4 are
  `SETTINGS_DISP_OLD_SIZE_MASK`, don't use them. A record without the bit reads Off.
- Id `UI_SET_HOTSPOT_WAKE`, right after `UI_SET_HOME_HISTORY` in `ui_svc.h`. Add a FORK.md row, as
  `UI_SET_HOME_HISTORY` has.
- The row is in Settings > Display, right after Call history: label "Wake for hotspot calls", values Off and On.
  Translate it into es, fr, it and zh.

**Behavior:** in `ui_app_tick`, when the setting is on, the radio is in hotspot mode and the hotspot view shows a
call on the air (`receiving || transmitting`), set `wake_req = true`. The UI task (`core/ui/ui.c` ~270) turns that
into `radio_active_ms = now`, so `backlight_target` keeps the light on. Leave `radio_view_wakes()`
(`core/radio/radio_sm.c:459`) unchanged, but add a line to its comment that points to the UI's own setting.

**Files:** the pattern files above; `core/ui/ui_app.c`; `docs/user/14-hotspot.md` and its zh page (one sentence each);
the Settings > Display section of the user docs (find it with `grep -rln "Call history" docs/user docs/i18n`).

- [ ] **Step 1: Write the failing flow tests** in `uiFlowTest.c`, using the backlight flows near uiFlowTest.c:1386 for
  the timing pattern and the default times:
  - "15 YSF hotspot: a call wakes the screen (setting on)": turn the setting on through the menu, then enter the YSF
    hotspot with no call. Wait past the Backlight Off time and expect `backlight=0`. Then `hscall:Q0ALF:net` and expect
    `backlight=100`. Then `hscall:end`, wait past the Dim time, and expect the dim level.
  - "15 YSF hotspot: a call leaves the screen dark (setting off, the default)": the same without the setting, and
    expect `backlight=0` after `hscall:Q0ALF:net`.
  - "S wake for hotspot calls to the setting": the menu row sets the value (copy Call history's flow test).
- [ ] **Step 2: Run and see them fail.**
- [ ] **Step 3: Implement** the setting, the row and the wake, then the doc lines. Run `python3 tools/i18n.py --sync`.
- [ ] **Step 4: Run** `make -C tests/host -j4` (0 warnings), then `python3 tools/i18n.py --check`,
  `python3 tools/check_doc_links.py` and `python3 tools/check_generic.py`.
- [ ] **Step 5: Gallery:** run `make -C tests/host ui-gallery`. The Settings > Display pages change by one row. Commit
  only the PNGs that show that page, plus the sheets if the generator rewrites them.
- [ ] **Step 6: Firmware sizes:** build dm32 amateur, mduv380 and md9600 (`BUILD=build/t-md9600`), each with 0 warnings.
  Then build dm32 amateur twice more: with `CONFIG_HOTSPOT_HISTORY=n BUILD=build/t-nohist` and with
  `CONFIG_HOTSPOT_WAKE=n BUILD=build/t-nowake`. Record each image size and each switch's cost on dm32 (on minus off).
  Put the costs in `docs/build-config.md`'s rows and the CHANGELOG entry. If md9600 overflows, turn off
  `CONFIG_HOTSPOT_WAKE` there first, then `CONFIG_HOTSPOT_HISTORY`, each with a one-line reason in
  `boards/md9600/config.mk`. Then `rm -rf build/t-*`.
- [ ] **Step 7: Commit** as "UI: Wake for hotspot calls (Settings > Display, off by default)".
- [ ] **Step 8: Matrix and checks.** After the last commit, run `python3 tools/boards.py docs`, and amend if the
  feature matrix changed. Then run `tools/boards.py docs --check --floor origin/main` ("docs current"),
  `python3 tools/check_protocol_ids.py`, `python3 -m pytest tests/hil --collect-only -q`, and
  `JOBS=4 tools/ci.sh --quick --board dm32,mduv380` ("all checks passed"). Then `rm -rf build/ci`.
