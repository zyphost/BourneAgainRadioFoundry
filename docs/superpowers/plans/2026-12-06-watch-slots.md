<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 The Bourne Again RadioFoundry Authors -->

# Dual watch with up to five slots: implementation plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or
> superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Dual watch takes 2 to 5 slots, with a list Home showing each slot's signal bars and state, a key to move PTT
between slots, and talk back that returns to the slot selected before the jump.

**Architecture:** Dual watch's pair becomes a list sized by `RADIO_DUAL_SLOTS` (5 with `CONFIG_WATCH_SLOTS`, 2
without). The radio core rotates its one receiver over the list with the existing scan timing, and records each
slot's last strength and its own noise floor. The UI's dual watch model (`ui_dual.c`) grows to the list; two slots keep
today's panes, three or more draw a new list Home (`ui_watch.c`).

**Tech Stack:** C (gnu99) firmware, host tests in `tests/host` (radioFeaturesTest, radioCoreTest, uiFlowTest, the UI
simulator and gallery), Python HIL tests in `tests/hil`, `tools/rfoundry_debug.py`.

**Spec:** `docs/superpowers/specs/2026-12-06-watch-slots-design.md` (approved by the owner 2026-12-06).

## Global Constraints

- **Precondition:** PR #17 (screensaver) is merged into `main`, and `main` is merged into `feat/watch-slots` before
  Task 1 (`git fetch origin && git merge origin/main`). Byte 415 (`fork_reserved[1]`) only exists after it. If #17 is
  still open, stop and ask the owner.
- AGENTS.md hard rules: clean room; SPDX header on new files as in `core/ui/ui_saver.c`; zero warnings in every
  configuration; US English; generic code (no radio name or define in `core/`); `CONFIG_` switch for the flash cost.
- **Two slots behave, look and take keys exactly as today.** Every existing dual watch test, flow, press budget and
  gallery screen passes unchanged, with the switch on and off.
- `CONFIG_WATCH_SLOTS`, needs `CONFIG_DUAL_WATCH`, defaults to `$(CONFIG_DUAL_WATCH)`; off, dual watch is upstream's.
- `RADIO_DUAL_SLOTS` is 5 with the switch on, 2 off. `UI_DUAL_SLOTS` equals it.
- Slot order is fixed with three or more slots; the selection is an index. Slot letters in tests and the debug link
  are a..e (A..E), on screen the numbers 1..5.
- Talk back returns to the slot selected before the first jump, `TALK_BACK_MS` (10 s) after the last call or reply.
- A slot can't repeat another's channel; at most two slots are VFOs, one per VFO.
- With three or more slots a radio with a second receiver alternates one receiver over all slots (no rx2).
- **Ruling (refines the spec's "bars count from the scan's floor"):** each slot keeps its own floor. The scan's floor
  ring is fed only on digital stops (`radio_sm.c` ~5389) and mixes every channel's band, so it can't serve an FM slot
  or a VHF slot beside a UHF one. Task 3 records this in the spec.
- Settings: byte 415 becomes `dual_slots` (bits 0-2 count, 0 = none stored; bits 3-5 the selected index), then
  `uint16_t dual_slot[5]` appended in `dual_b`'s encoding; `sizeof(settings_t)` 416 to 426. `dual_b` / `dual_state`
  keep being written as a two-slot watch of the selected slot and the next (`SETTINGS_DUAL_B_SEL` clear).
- Debug link view section 42, `watch` (`DL_VIEW_WATCH`, after `DL_VIEW_DMRIP`), fork-owned: listed in FORK.md.
- Every new user-visible string uses `TR(KEY, "English")` and is translated into every catalog
  (`python3 tools/i18n.py --sync`); keys named `AREA_ROLE_MEANING`.
- Build with the venv and ccache: `export PATH=~/.venvs/rfoundry/bin:$PATH ARM_GCC_DIR=$HOME/opt/ccache-arm/
  CSKY_GCC_DIR=$HOME/toolchains/ccache-csky/`. Firmware: `make BOARD=dm32 VARIANT=amateur -j4`,
  `make BOARD=mduv380 -j4`. Remove `build/t-*` and `build/ci` when done.
- No radio is touched (flash, debug link) except in Task 3, and only when the owner says so.
- Every commit message ends with `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`.

## Review Focus

1. A codeplug write that removes or renumbers a slot's channel while three or more slots run: slots are found again by
   channel number, the lost one is dropped with a toast, the selection stays valid, no crash (Task 5 flow).
2. A call ends on another slot while the user is transmitting: no talk back jump during TX, as today (Task 5 flow).
3. A third VFO slot, or both slots on one VFO: refused with a message, the slot keeps its channel (Task 1 test, Task 5
   flow).
4. Add slot at five slots, or in a zone where every channel is already a slot: the item is dim or says why; nothing
   changes (Task 5 flows).
5. The `watch` view section for five slots fits one debug link reply (Task 2 test).

---

### Task 1: The switch, the slot list and rotation in the radio core

**Files:**
- Modify: `config/features.mk` (beside `CONFIG_DUAL_WATCH`, lines ~217 and the needs check ~412), `core/config.h`
  (beside `CONFIG_DUAL_WATCH` ~237), `docs/build-config.md` (row after `DUAL_WATCH`)
- Modify: `core/radio/radio.h`, `core/radio/radio_sm.h`, `core/radio/radio_sm.c`, `core/radio/radio_task.c`
- Test: `tests/host/radioFeaturesTest.c`; `tests/host/Makefile` (a `radioFeaturesTestNoWatchSlots` target like
  `radioFeaturesTestNoDual`, with `-DCONFIG_WATCH_SLOTS=0`); stubs in `tests/host/radioCoreTest.c` (~4631)

**Interfaces:**
- Produces, `radio.h`:
  - `#define RADIO_DUAL_SLOTS (CONFIG_WATCH_SLOTS ? 5 : 2)`
  - `void radio_req_dual_slots(const radio_dual_ref_t *ref, uint8_t n, uint8_t sel);`: `ref` NULL stops on the
    selected slot, as `radio_req_dual(NULL, sel)`; `n` 2..`RADIO_DUAL_SLOTS`.
  - `bool radio_get_dual_slots(radio_dual_ref_t ref[RADIO_DUAL_SLOTS], uint8_t *n, uint8_t *sel, uint8_t *at);`
  - `radio_get_dual` (two refs) returns false while more than two slots run.
  - View: `uint8_t dual_n` (0 off, else 2..5); `dual_sel` 0..n-1; `dual_busy` bit i for slot i.
- Produces, `radio_sm.h`: request type `RREQ_DUAL_SLOTS` (arg = `sel`); `void radio_sm_dual_slots(radio_sm_t *sm,
  const radio_dual_ref_t *ref, uint8_t n, uint8_t sel, uint32_t now_ms);`; state `dual[RADIO_DUAL_SLOTS]`,
  `dual_keep[RADIO_DUAL_SLOTS]`, `uint8_t dual_n`, `uint8_t dual_look` (the next slot a look visits).
- Transport: `radio_req_t` can carry only two refs. `radio_req_dual_slots` copies the list into a staging buffer in
  `radio_task.c` under `view_lock` and posts `RREQ_DUAL_SLOTS`. The radio task, on that request, takes the newest
  staged list under the lock and calls `radio_sm_dual_slots`. A second request finding the same list is "the same
  pair again" (selection only). Host tests call `radio_sm_dual_slots` directly.

- [ ] **Step 1: Write the failing tests** in `radioFeaturesTest.c`, under `#if CONFIG_WATCH_SLOTS`, using the
  existing `dual()` helpers' style (~1986):
  - `test_watch_slots_start`: 3 refs, sel 1, so `view.scan == 3`, `view.dual_n == 3`, `view.dual_sel == 1`.
    Refused, with `dual_n` unchanged: n 1; n 6; a channel twice; three VFO refs; two refs on the same VFO.
  - `test_watch_slots_round_robin`: 4 FM slots, no signal. Over 8 hops the receiver's slot (`dual_at`) is
    0,1,2,3,0,1,2,3 from slot 0.
  - `test_watch_slots_wait_looks`: a signal on slot 2 holds there; after it ends the wait looks at slots 3, 0, 1 in
    turn (never 2). A signal during the look at slot 0 sets `dual_busy` bit 0 and isn't played. When the wait ends
    the rotation goes on.
  - `test_watch_slots_keep`: a power change on slot 1 is still there after a full pass; slot 3 keeps its own.
  - `test_watch_slots_ptt_selected`: sel 0, the receiver on slot 2; PTT tunes slot 0 and transmits there.
  - `test_watch_slots_no_rx2`: a board with a second receiver; 3 slots, so `view.rx2` false; 2 slots, so the
    existing rx2 behavior (`test_dual_rx2`).
- [ ] **Step 2: Run and see them fail.** `make -C tests/host -j4 radioFeaturesTest && tests/host/radioFeaturesTest`.
  Expected: build errors for `radio_sm_dual_slots`, `dual_n`.
- [ ] **Step 3: Implement.**
  - Declare the switch as `CONFIG_STANDBY_BLINK` is declared, with the needs check as for `CONFIG_DUAL_WATCH`.
    `core/config.h`: `#define CONFIG_WATCH_SLOTS CONFIG_DUAL_WATCH` when undefined.
  - In `radio_sm.c`, replace each two-channel idiom with the list:
    - `!dual_at` in `scan_step`: `(dual_at + 1) % dual_n`.
    - The look in `dual_wait_service`: `dual_look` steps round robin over the slots other than `dual_at`.
    - `for i<2` in `dual_start`, `follow_zones`, `detour_mark` / `detour_return`, and keep invalidation: `i < dual_n`.
    - `vfo_pick`'s `dual[!dual_sel]`.
    - `rx2_engage` / `rx2_service` only when `dual_n == 2`.
  - `dual_start(ref, n, sel)` takes the count. `dual_request` and `scan_request` keep building two.
  - The `scan_request` `RSCAN_DUAL` path and `radio_req_dual` are unchanged (n = 2).
- [ ] **Step 4: Run and see them pass**, plus the variants:
  `make -C tests/host -j4 radioFeaturesTest radioFeaturesTestNoWatchSlots radioFeaturesTestNoDual radioCoreTest` and
  run each binary. Expected: each ends `PASSED`, 0 warnings.
- [ ] **Step 5: Firmware builds** `make BOARD=dm32 VARIANT=amateur -j4` and `make BOARD=mduv380 -j4`, then each with
  `CONFIG_WATCH_SLOTS=n BUILD=build/t-nows-<board>`. Expected: 0 warnings.
- [ ] **Step 6: Commit** "Dual watch: a list of up to five slots in the radio core (CONFIG_WATCH_SLOTS)".

### Task 2: Each slot's strength, the `watch` view section and debug link commands

**Files:**
- Modify: `core/radio/radio.h` (view), `core/radio/radio_sm.c` (sampling in `scan_service` and
  `dual_wait_service`)
- Modify: `core/debuglink/debuglink.h` (`DL_VIEW_WATCH` after `DL_VIEW_DMRIP`), `core/debuglink/debuglink_view.c`
  (name `"watch"`, ~610), `core/debuglink/debuglink_view_radio.c` (the section printer; `DL_SCAN_DUAL_SELECT` accepts
  0..n-1; new `DL_SCAN_DUAL_SLOTS 8`), `tools/rfoundry_debug.py` (~218 view names, ~255 `SCAN_CMDS`, ~1396
  `scan()`, ~2197 CLI), `docs/spec/debuglink.md`
- Test: `tests/host/radioFeaturesTest.c`, `tests/host/radioCoreTest.c` (beside the reply-size check ~4809),
  `tests/hil/test_radio_features.py`, `tests/hil/features.toml`

**Interfaces:**
- Consumes: Task 1's list and `dual_n`.
- Produces, view:
  - `int16_t dual_lvl[RADIO_DUAL_SLOTS]`: dBm at the slot's last reading, 0 none.
  - `int16_t dual_floor[RADIO_DUAL_SLOTS]`: 0 none.
  - `uint32_t dual_lvl_ms[RADIO_DUAL_SLOTS]`.
- Sampling rule, in every mode, FM included:
  - While the receiver is on slot i (a stop, a hold or a look), take each poll's non-zero `st->rssi_dbm` from
    `SCAN_SETTLE_MS` after the tune: `dual_lvl[i]` = the reading, `dual_lvl_ms[i]` = now, and track the visit's minimum.
  - When the receiver leaves slot i after at least one reading: `dual_floor[i]` = the visit's minimum if that is lower
    or the floor is 0, else `min(dual_floor[i] + 1, visit minimum)`.
  - The scan's own `scan_level` feed is unchanged.
- Produces, `watch` section:
  - Keys: `watch.built` (0 without the switch, then nothing else), `watch.n`, `watch.sel`, `watch.at` (0-based), and
    `watch.busy` (the bit mask).
  - Per slot k = 1..n: `watch.k=<zone>:<pos>` or `vfo<0|1>`, `watch.k.lvl`, `watch.k.floor`, `watch.k.age_ms`.
- Produces, debug link: `radio scan slots POS [POS ...]` (1 to 4 zone positions; slot 1 is the current channel, as
  `scan dual POS`), and `radio scan select a..e|1..5`.
- `features.toml`: `[feature.watch_slots]`, `switch = "WATCH_SLOTS"`, `requires = ["dual_watch"]`, `spec =
  "docs/spec/radio-features.md"`.

- [ ] **Step 1: Failing tests.**
  - `test_watch_slots_levels`: an FM slot reads -120 dBm for two visits, then -80. So `dual_lvl` -80 and
    `dual_floor` -120. Readings inside the first 50 ms after a tune are ignored. A look records its reading. Visits
    reading -110 raise the floor 1 dB a visit from -120.
  - In radioCoreTest, `test_watch_section_fits`: five slots, every key at its longest, still fit one reply (as the
    features check ~4809 does).
- [ ] **Step 2: Run, see them fail** (as Task 1 Step 2).
- [ ] **Step 3: Implement** the sampling, the section and the commands. In `rfoundry_debug.py`, `select` takes
  `a`..`e` or `1`..`5`; `a|b` keep working.
- [ ] **Step 4: HIL test** `test_watch_slots_debug_link` (opt-in, `@pytest.mark.feature("watch_slots")`, skips with
  `rfoundry_hil.skip` when `watch.built` != 1):
  - Start three slots with `scan slots` on the next two positions, wait 3 s.
  - `watch.at` has taken all of 0, 1, 2; each `watch.k.lvl` is non-zero.
  - `scan select 3` gives `watch.sel=2`.
  - `scan stop` in a `finally`.
  - `python3 -m pytest tests/hil --collect-only -q -k watch_slots` collects it.
- [ ] **Step 5: Run** the host suite (`make -C tests/host -j4`), both firmware builds and `python3
  tools/check_doc_links.py`. Expected: all pass, 0 warnings.
- [ ] **Step 6: Commit** "Dual watch slots: each slot's strength, the watch view section, scan slots / select".

### Task 3: Owner checkpoint: real readings on both radios, and the mockups (STOP)

No code is committed until the owner answers. Do both parts, then report and wait.

- [ ] **Step 1: Mockups.**
  - Write `$CLAUDE_JOB_DIR/tmp/watch/watch_mock.py`, modeled on `$CLAUDE_JOB_DIR/tmp/rain/rain_mock.py`, which renders
    with this repository's fonts.
  - Draw the list Home on 240x320 (DM-32UV) and 160x128 (RT3S) in the Night (green) and Dark themes:
    - three idle slots;
    - five slots with slot 2 selected, RX on slot 1 and Busy on slot 4;
    - TX on the selected slot;
    - talk back on slot 3 ("Talk back on 3").
  - Each row: number, name, frequency or talk target, six bars, state (spec "Home with three to five slots"). The
    selected row is marked as the two-slot Home marks PTT.
  - PNGs go to `~/Dropbox/HAM/BARF-previews/watch-slots/`.
- [ ] **Step 2: Readings.**
  - Build both images (Task 2 state) and tell the owner.
  - Only when the owner says so: flash each radio with CLAUDE.local.md's procedure, backup first.
  - Run `rfoundry_debug.py radio scan slots` on three of the owner's channels (a quiet FM channel, an FM channel with
    the owner's other radio keyed on low power, a DMR channel), reading `view --section watch` every second for 30 s.
  - Record `lvl` and `floor` for empty and signal, per radio, in each radio's notes (`~/Dropbox/HAM/*/NOTES.md`).
  - Bars pass on a radio when a signal reads at least 12 dB over the floor and an empty channel stays within 6 dB.
- [ ] **Step 3: STOP.**
  - Show the owner the mockups and the readings.
  - Record the approved layout (and any changes) in the spec's "Home with three to five slots" section, and the
    per-slot floor ruling (Global Constraints) in its Bars paragraph.
  - If a radio fails the bars check, ask how its rows should look before Task 6.
  - Commit the spec edit: "Design: watch slots layout approved, readings on both radios".

### Task 4: Storing the slots

**Files:**
- Modify: `core/settings/settings.h` (byte 415, append the list), `core/settings/settings.c` (size assert 416 to
  426), `core/ui/ui_svc.h`, `core/ui/ui_svc_storage.c`, `core/ui/ui_svc_stub.c`, `tests/host/sim/ui_sim.c`
- Modify: `docs/spec/settings-store.md` (section 3), `FORK.md` (fork-owned numbers: byte 415 and bytes 416-425)
- Test: `tests/host/radioCoreTest.c` (beside the `UI_SET_DUAL_B` round trip ~5450)

**Interfaces:**
- Produces, `settings.h`:
  - Byte 415 becomes `uint8_t dual_slots;`.
  - `SETTINGS_DUAL_SLOTS_N 0x07u`, `SETTINGS_DUAL_SLOTS_SEL_SHIFT 3`.
  - Then `uint16_t dual_slot[5];` (codes as `dual_b`: 1..1024 a channel number, `SETTINGS_DUAL_VFO` + n a VFO).
- Produces, `ui_svc.h`:
  - `#define UI_DUAL_SLOTS RADIO_DUAL_SLOTS`
  - `bool ui_svc_dual_slots_load(uint16_t code[UI_DUAL_SLOTS], uint8_t *n, uint8_t *sel);`: false when none is
    stored (count 0), so the two-slot path reads `dual_b` as today.
  - `bool ui_svc_dual_slots_save(const uint16_t *code, uint8_t n, uint8_t sel, bool on);`: writes the list, count
    and selection; sets or clears `SETTINGS_DUAL_ON`; writes `dual_b` = `code[(sel + 1) % n]` and clears
    `SETTINGS_DUAL_B_SEL`.
- The fields exist in every build (the record layout never depends on a switch). The functions are under
  `CONFIG_WATCH_SLOTS`.

- [ ] **Step 1: Failing test** `test_dual_slots_store`:
  - Save 4 codes {3, 7, 1025, 12}, sel 2, on, then load: the same 4, n 4, sel 2.
  - Byte 415 & 7 == 4, (byte 415 >> 3) & 7 == 2.
  - `dual_b == 12`; `dual_state & SETTINGS_DUAL_ON`; `!(dual_state & SETTINGS_DUAL_B_SEL)`.
  - With byte 415 = 0, load returns false.
  - `sizeof(settings_t) == 426`.
- [ ] **Step 2: Run, see it fail.** `make -C tests/host -j4 radioCoreTest && tests/host/radioCoreTest`.
- [ ] **Step 3: Implement**, the docs and FORK.md rows.
- [ ] **Step 4: Run** radioCoreTest and the whole host suite. Expected: PASSED, 0 warnings.
- [ ] **Step 5: Commit** "Dual watch slots: stored in the fork's settings bytes, dual_b kept for upstream".

### Task 5: The UI's dual watch with N slots (keys, actions, talk back, power on)

With three or more slots, Home still draws the two-pane Home (the selected slot and the next) until Task 6. Every
existing dual flow must pass unchanged.

**Files:**
- Modify: `core/ui/ui_screens.h` (`ui_dual_t`: arrays to `UI_DUAL_SLOTS`, `uint8_t n`), `core/ui/ui_dual.c`
  (file-level `[2]` state, every `!sel` / `!i` / `ref[!i]`), `core/ui/ui_svc.h`, `core/ui/ui_svc_radio.c`,
  `core/ui/ui_svc_stub.c`
- Modify: `tests/host/sim/ui_sim.c` (slots a..e in `sim_dual`, `sim_keep`, `sim_drx`, and the tokens and expect keys),
  `tests/host/uiFlowTest.c`, `tests/host/Makefile` (`uiFlowTestNoWatchSlots`, `-DCONFIG_WATCH_SLOTS=0`)
- Modify: `core/ui/lang/*.po`, `site/i18n/*.json` if the site lists them (`tools/i18n.py --sync`)

**Interfaces:**
- Consumes: Task 1 (`radio_req_dual_slots`, `radio_get_dual_slots`, `dual_n`), Task 2 (levels in the view), Task 4
  (load/save).
- Produces, `ui_svc.h`:
  - `bool ui_svc_dual_slots(const ui_dual_ref_t *ref, uint8_t n, uint8_t sel);`
  - `bool ui_svc_dual_slots_get(ui_dual_ref_t ref[UI_DUAL_SLOTS], uint8_t *n, uint8_t *sel, uint8_t *at);`
  - `bool ui_svc_dual_level(uint8_t slot, int16_t *lvl_dbm, int16_t *floor_dbm, uint32_t *age_ms);`
- Produces, `ui_dual.c`: `void ui_dual_rotate(int8_t dir);` (+1 next, -1 previous); `bool ui_dual_add_slot(void);`;
  `bool ui_dual_remove_slot(void);`.
- `#` actions, numbers fixed:
  - Two slots: 1 Talk on B/A, 2 Change A, 3 Change B, 4 Caller, 5 Stop (all as today), plus 6 Add slot.
  - Three or more: 1 Next slot, 2 Change slot N (the picker for the selected slot), 3 Remove slot N, 4 Caller,
    5 Stop, 6 Add slot (dim at five).
  - Hint "1-6 pick".
- Keys with three or more slots:
  - A/B, an SK2 press, `#` `1` and Right: next slot. Left: previous.
  - With two slots, Left/Right keep selecting A/B.
- Add slot appends the next channel of the selected slot's zone that isn't a slot (as `b_default`), and selects it.
  None free: a toast saying so, nothing changes.
- Remove slot selects the slot before it.
- Talk back: `back_to` holds the slot selected before the first jump.
  - A jump during talk back keeps `back_to`.
  - A rotate key during talk back selects `back_to` and ends it.
  - Up/Down, a picked channel or a debug link select during talk back ends it without the return.
  - `back_to` removed or dropped: talk back ends, the selection stays.
  - No jump while transmitting.
- Start with stored slots: the radio's channel goes into the stored selected slot; if it is another slot's channel,
  that slot is selected instead (spec: the selected slot follows the radio's channel).
- Power on: `resume_poll` reads `ui_svc_dual_slots_load` first, else `dual_b` as today. `state_save` also calls
  `ui_svc_dual_slots_save` (two slots included).
- Drop rule with three or more slots: `watch_lost` / `find_again` drop the slot with a toast; slots are found again by
  channel number first.
- Simulator:
  - Tokens `rxa:`..`rxe:`, `rxaend`..`rxeend`, `tune:a..e`, `hop:a..e`, `busy:a..e|none`, `dlsel:a..e`.
  - Expect keys `n=` (slot count), `sel=A..E`, and `cpos`/`dpos`/`epos` beside `apos`/`bpos`.

- [ ] **Step 1: Failing flows** in `uiFlowTest.c`'s `flows[]`, named "W watch: …".
  - Positions assume the simulator zone used by the "11 dual watch" flows (slot A on position 1, B the next). Adjust
    a position only if that zone differs, keeping each rule:
  ```c
  { "W watch: add a third slot", "quick 7", "ctx 6", "dual=1 n=3 sel=C uipos=3", 2, false },
  { "W watch: five slots", "quick 7 ctx 6 ctx 6", "ctx 6", "dual=1 n=5 sel=E uipos=5", 2, false },
  { "W watch: no sixth slot", "quick 7 ctx 6 ctx 6 ctx 6", "ctx 6", "n=5 sel=E", 2, false },
  { "W watch: next slot wraps", "quick 7 ctx 6", "abkey", "n=3 sel=A uipos=1", 1, false },
  { "W watch: Up changes the selected slot", "quick 7 ctx 6", "up", "n=3 sel=C uipos=4", 1, false },
  { "W watch: remove a slot", "quick 7 ctx 6", "ctx 3", "dual=1 n=2 sel=B uipos=2", 2, false },
  { "W watch: PTT on the selected slot", "quick 7 ctx 6 hop:a", "pttdown expect:tx=1 pttup", "sel=C uipos=3", 2, false },
  { "W watch: talk back jumps", TALK_BACK " quick 7 ctx 6 abkey", "rxc:9991234,91,g rxcend", "sel=C", 0, false },
  { "W watch: talk back returns after 10 s", TALK_BACK " quick 7 ctx 6 abkey", "rxc:9991234,91,g rxcend wait:10100", "sel=A", 0, false },
  { "W watch: a second jump keeps the return", TALK_BACK " quick 7 ctx 6 abkey", "rxc:9991234,91,g rxcend rxb:9991234,91,g rxbend wait:10100", "sel=A", 0, false },
  { "W watch: rotate during talk back goes back", TALK_BACK " quick 7 ctx 6 abkey", "rxc:9991234,91,g rxcend abkey", "sel=A", 0, false },
  { "W watch: no jump while transmitting", TALK_BACK " quick 7 ctx 6 abkey", "pttdown rxc:9991234,91,g rxcend pttup", "sel=A", 0, false },
  { "W watch: power off keeps the slots", "quick 7 ctx 6", "reboot", "dual=1 n=3 sel=C", 0, false },
  { "W watch: a start puts the channel in the selected slot", "quick 7 ctx 6 ctx 5 up", "quick 7", "dual=1 n=3 sel=C uipos=4", 2, false },
  ```
  - Each with the expect named, scripts composed from the existing tokens:
    - "W watch: a deleted channel drops its slot": 3 slots, delete slot C's channel with the codeplug token the
      "11 dual watch" cpdel flow uses. Expect `dual=1 n=2`.
    - "W watch: a third VFO is refused": slots A and B on the two VFOs, then the VFO key on C. Expect C keeps its
      channel and `n=3`.
    - "W watch: Add slot when the zone is full": a zone whose channels are all slots. Expect `n` unchanged.
- [ ] **Step 2: Run, see them fail.** `make -C tests/host -j4 uiFlowTest && tests/host/uiFlowTest`. Expected: the "W
  watch" flows fail, the others pass.
- [ ] **Step 3: Implement** the model, keys, actions, talk back, storage use, simulator and strings. Run
  `python3 tools/i18n.py --sync` and translate the new keys into every catalog.
- [ ] **Step 4: Run** `make -C tests/host -j4` (all, including `uiFlowTestNoWatchSlots`). Expected: all pass, 0
  warnings; every "11 dual watch" flow and press budget unchanged.
- [ ] **Step 5: Firmware** both radios, switch on and off. Expected: 0 warnings.
- [ ] **Step 6: Commit** "Dual watch slots: three to five slots in the UI, keys, # actions, talk back, power on".

### Task 6: The list Home

**Files:**
- Create: `core/ui/ui_watch.c`, `core/ui/ui_watch.h` (SPDX as `ui_saver.c`); add to the UI source lists (firmware
  makefile and `tests/host/Makefile`'s `UIAPP`, as `ui_saver.c` was)
- Modify: `core/ui/ui_screens.c` (`ui_draw_home_dual` ~3089 hands off with `d->n > 2`; status strip chip ~600:
  "W3".."W5" with three or more)
- Modify: `core/ui/ui_screens.h` (`ui_dual_pane_t`: `lvl_dbm`, `floor_dbm`, `age_ms` filled from
  `ui_svc_dual_level`)
- Test: `tests/host/uiWatchTest.c` (new, plus its Makefile target), `tests/host/uiSim.c` (`gallery[]` ~184), gallery
  PNGs in `docs/ux/screens/*/`

**Interfaces:**
- Consumes: Task 5's `ui_dual_t` with `n` and the per-slot level fields; Task 3's approved layout.
- Produces, `ui_watch.h`:
  - `uint8_t ui_watch_bars(int16_t lvl_dbm, int16_t floor_dbm);`: 0 when either is 0 or `lvl - floor < 6`, else
    `min(6, 1 + (lvl - floor - 6) / 6)`.
  - `bool ui_watch_stale(uint32_t age_ms, uint8_t n, uint16_t delay_ms);`: `age_ms > n * 1500 + delay_ms`.
  - `void ui_draw_home_watch(const ui_state_t *s);`
- Layout per class: the approved mockups (Task 3).
  - 240x320: two lines a slot, then the last calls.
  - 160x128 and 160x120i5: one line a slot, then one line.
  - 128x64: one line a slot in the small font.
  - States: RX green, Busy green, TX red, Heard as dual watch shows it; the selected slot marked as PTT is.
  - A radio that failed the bars check (Task 3) gets what the owner chose.

- [ ] **Step 1: Failing unit test** `uiWatchTest.c`:
  - `ui_watch_bars`: (-120,-120) 0; (-115,-120) 0; (-114,-120) 1; (-108,-120) 2; (-80,-120) 6; (0,-120) 0;
    (-80,0) 0.
  - `ui_watch_stale`: (5500,3,1000) false; (5501,3,1000) true.
- [ ] **Step 2: Run, see it fail.** `make -C tests/host -j4 uiWatchTest && tests/host/uiWatchTest`.
- [ ] **Step 3: Implement** the functions and the drawing.
- [ ] **Step 4: Flows** in `uiFlowTest.c` that draw the list on the simulator's default class:
  - "W watch: list Home" (3 slots): expect `screen=home n=3`.
  - "W watch: list Home, RX and Busy" (5 slots, `rxa:`, `busy:d`): expect `screen=home n=5 rx=A`.
- [ ] **Step 5: Gallery entries** `home_watch3`, `home_watch5_rx_busy`, `home_watch5_tx`, `home_watch5_talk_back`,
  `home_watch5_large_text`, `dual_actions_watch`. Run `make -C tests/host ui-gallery` and commit only the new PNGs (no
  existing PNG may change).
- [ ] **Step 6: Run** the host suite and both firmware builds, switch on and off. Expected: all pass, 0 warnings.
- [ ] **Step 7: Commit** "Dual watch slots: the list Home with each slot's bars and state".

### Task 7: Docs, size, CI and the PR

**Files:**
- Modify: `docs/ux/dual-watch.md` (a section "Three to five slots": keys, `#` actions, talk back return, press budgets,
  per class, decisions dated 2026-12-06), `docs/spec/radio-features.md` 2.1, `docs/user/12-scan.md`,
  `docs/build-config.md`, `docs/feature-matrix.md` (its generator if it has one), `FORK.md` (view section 42 and the
  upstream files this changes), `CHANGELOG.md` (an entry on top)
- Modify if needed: the RT3S's and DM-32UV's `MAXIMAL_SKIP` in their `config.mk`

- [ ] **Step 1: Docs**, then `python3 tools/check_doc_links.py` and `python3 tools/check_generic.py`. Expected: 0
  broken links, no radio named.
- [ ] **Step 2: Measure** flash and RAM for both radios, switch on and off (`make ... CONFIG_WATCH_SLOTS=n
  BUILD=build/t-ws`). Put the numbers in the CHANGELOG and the feature matrix.
- [ ] **Step 3: CI.** `JOBS=4 tools/ci.sh --quick --board dm32,mduv380` (the venv first on PATH). If a maximal build
  overflows, add the next `MAXIMAL_SKIP` entry (FORK.md, CI) and re-run. Expected: "ci: all checks passed". Then
  `rm -rf build/ci build/t-*`.
- [ ] **Step 4: Commit** "Dual watch slots: docs, feature matrix, changelog".
- [ ] **Step 5: PR.**
  - Push `feat/watch-slots` and open a PR into `main` in the fork with
    `gh pr create -R zyphost/BourneAgainRadioFoundry`.
  - Body: what, the owner's decisions, the Task 3 readings, tests, and size.
  - Open tasks: the owner's on-radio check and `python3 -m pytest tests/hil -k watch_slots -rs`.
  - Never merge it.
