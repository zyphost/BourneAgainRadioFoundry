<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 The RadioFoundry Authors -->
# Screensaver Time Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Settings > Display > Screensaver time (No limit, 5 min, 15 min, 30 min): after that long in the rain, the
rain ends and the backlight goes off, so keys that share the backlight go dark too.

**Architecture:** The time is a two-bit code in the screensaver's own settings byte (`settings_t.saver` bits 5-6), a
new `UI_SET_SAVER_TIME` id, and a latch in `ui_saver_light` (`core/ui/ui_saver.c`): past the time it ends the rain and
returns 0 until the screen is woken. `ui.c` and the host simulator already route the backlight through
`ui_saver_light`, so neither changes; a dark screen then behaves as the off step does today.

**Tech Stack:** C (firmware core, host tests with the UI simulator), gettext catalogs, Markdown docs.

**Spec:** `docs/superpowers/specs/2026-12-13-saver-time-design.md`

## Global Constraints

- Branch `feat/saver-time`, worktree `/home/aarong/code/zyphost/rf-saver-time`. Build with
  `RFOUNDRY_THIRD_PARTY=/home/aarong/code/zyphost/BourneAgainRadioFoundry/third_party`.
- `settings_t.saver` bits 5-6, `SETTINGS_SAVER_TIME_SHIFT 5`: 0 No limit, 1 5 min, 2 15 min, 3 30 min. An older record
  has 0 there, so it reads No limit. No byte moves; `SETTINGS_FORK_LAYOUT` stays 1.
- `UI_SET_SAVER_TIME` appended after `UI_SET_TIME_OFFSET` (171), so 172. Not stored by id. Flow tests write it `set172`.
- The time counts from the rain's start. Waking is unchanged: a key or the radio lights the screen as from the off step
  today, and the cycle starts over (full, dim, rain, dark).
- Row text "Screensaver time"; values "No limit", "5 min", "15 min", "30 min" (reuse `VALUE_5_MIN`, `VALUE_15_MIN`,
  `VALUE_30_MIN`). Translated into every catalog (`core/ui/lang/*.po`).
- Under `CONFIG_SCREENSAVER` only (no new switch). Every build `tools/ci.sh` makes stays at zero warnings, the switch
  off included.
- SPDX headers on new files, US English, tabs, comments say why (AGENTS.md).
- Commits end with `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`.

## Review Focus

1. The time setting is changed while the rain shows and the new time is already past: the rain ends on the next pass,
   not after a whole new period (Task 2, `SV a shorter time set during the rain ends it`).
2. A call arrives while the screen is dark after the time: the screen lights, and once the call is over the rain comes
   back at the off time (Task 2, `SV after the time a call wakes and the rain returns`).
3. Rain turned Off while the time latch is set, then on again: the next off step starts the rain normally (Task 2,
   `SV Rain off and on clears the time`).
4. `hal_millis` wrap: elapsed time is `now - start` in `uint32_t` (Task 2, no separate test; the reviewer checks the
   arithmetic).
5. A low battery during the dark period: the light stays off, as today (covered by the existing `SV a low battery`
   flows; Task 2 must keep them passing).

---

### Task 1: The stored setting

**Files:**
- Modify: `core/settings/settings.h` (the `SETTINGS_SAVER_*` block near line 463, and the `saver` field comment near
  line 270)
- Modify: `core/ui/ui_svc.h:530-536` (append `UI_SET_SAVER_TIME` after `UI_SET_TIME_OFFSET`)
- Modify: `core/ui/ui_svc_storage.c` (get near line 339, set near line 558)
- Modify: `core/ui/ui_app.c:2248-2251` (dispatch), `core/ui/ui_saver.c` (`ui_saver_setting`, `ui_saver_reset`)
- Modify: `tests/host/sim/ui_sim.c` (a `savertime:<code>` setup token, documented in the token list near line 68)
- Test: `tests/host/radioCoreTest.c` (the screensaver block near line 6743)

**Interfaces:**
- Produces: `SETTINGS_SAVER_TIME_SHIFT` (5); `UI_SET_SAVER_TIME` (172), `ui_svc_setting_get/set` for it returning or
  taking the code 0..3; `ui_saver_setting(UI_SET_SAVER_TIME, code)` stores the code in `ui_saver.c`; sim token
  `savertime:<code>` stores the code and applies it (as the `saver:` token does).

- [ ] **Step 1: Write the failing test** in `tests/host/radioCoreTest.c`, after the existing screensaver checks and
  before they reset the byte:

```c
	// Screensaver time (this fork's): byte 413 bits 5-6, 0 No limit (an older record), 1 5 min, 2 15 min, 3 30 min
	CHECK(ui_svc_setting_get(UI_SET_SAVER_TIME) == 0);
	CHECK(ui_svc_setting_set(UI_SET_SAVER, 1) && ui_svc_setting_set(UI_SET_SAVER_DENSITY, 2) &&
	      ui_svc_setting_set(UI_SET_SAVER_TIME, 3));
	sav = settings_begin();
	packed = sav->saver == (1u | 2u << 3 | 3u << 5);
	settings_end(0);
	CHECK(packed);
	CHECK(ui_svc_setting_get(UI_SET_SAVER_TIME) == 3 && ui_svc_setting_get(UI_SET_SAVER_DENSITY) == 2);
	CHECK(ui_svc_setting_set(UI_SET_SAVER_TIME, 1) && ui_svc_setting_get(UI_SET_SAVER) == 1);	// other bits kept
	CHECK(ui_svc_setting_set(UI_SET_SAVER_TIME, 4) && ui_svc_setting_get(UI_SET_SAVER_TIME) == 0);	// out of range: 0
	CHECK(ui_svc_setting_set(UI_SET_SAVER_TIME, -1) && ui_svc_setting_get(UI_SET_SAVER_TIME) == 0);
	CHECK(ui_svc_setting_set(UI_SET_SAVER_TIME, 0));
```

  The existing reset line after it also sets `UI_SET_SAVER_TIME` to 0 if it doesn't already leave bits 5-6 clear.

- [ ] **Step 2: Run it to see it fail**

  Run: `make -C tests/host radioCoreTest && (cd tests/host && ./radioCoreTest | tail -3)`
  Expected: compile error, `UI_SET_SAVER_TIME` undeclared.

- [ ] **Step 3: Implement** the shift in `settings.h`, the id in `ui_svc.h` (comment: `0 No limit, 1 5 min, 2 15 min,
  3 30 min (settings_t.saver bits 5-6)`), get and set in `ui_svc_storage.c` in the style of `UI_SET_SAVER_SPEED`
  (mask `3u << SETTINGS_SAVER_TIME_SHIFT`; a value outside 0..3 stores 0), the `case UI_SET_SAVER_TIME:` dispatch to
  `ui_saver_setting` in `ui_app.c`, the code kept in a `static uint8_t time_code` in `ui_saver.c` and read in
  `ui_saver_reset`, and the sim token. Update the `saver` field comment and the debug link comment in
  `core/debuglink/debuglink_view_radio.c` ("bit 0 Rain, bits 1-2 speed, bits 3-4 density, bits 5-6 time").

- [ ] **Step 4: Run it to see it pass**

  Run: `make -C tests/host radioCoreTest && (cd tests/host && ./radioCoreTest | tail -3)`
  Expected: the summary line reports 0 failures.

- [ ] **Step 5: Commit**

```bash
git add core/settings/settings.h core/ui/ui_svc.h core/ui/ui_svc_storage.c core/ui/ui_app.c core/ui/ui_saver.c \
	core/debuglink/debuglink_view_radio.c tests/host/sim/ui_sim.c tests/host/radioCoreTest.c
git commit -m "Screensaver time: the stored setting (saver bits 5-6, UI_SET_SAVER_TIME)"
```

### Task 2: The rain ends after the time

**Files:**
- Modify: `core/ui/ui_saver.c` (`saver_start`, `ui_saver_light`, `ui_saver_setting`), `core/ui/ui_saver.h`
- Modify: `core/ui/ui_app.h` (`ui_app_status_t`), `core/ui/ui_app.c` (`ui_app_status`),
  `core/debuglink/debuglink_view.c` (`link_section`), `tools/rfoundry_debug.py` only if it lists view keys
- Test: `tests/host/uiFlowTest.c` (the `SV` flows near line 1246, and one C check beside `saver_go`)

**Interfaces:**
- Consumes: `time_code` and `UI_SET_SAVER_TIME` from Task 1; sim token `savertime:<code>`.
- Produces: `uint16_t ui_saver_left_s(void)`: whole seconds until the rain ends, 0 when the rain isn't showing or the
  time is No limit; updated by `ui_saver_light` each pass (no clock read of its own). `ui_app_status_t.saver_left_s`
  (`uint16_t`, under `CONFIG_SCREENSAVER`), printed by the debug link as `ui.saver_left_s=<s>` after the existing `ui.*`
  keys, only in a build with the screensaver.

- [ ] **Step 1: Write the failing flows** in the `SV` block. Times: `backlight:5` reaches the off time at 20 s, so the
  rain starts at 20 s; 5 min = 300000 ms.

```c
	{ "SV time 5 min: dark after it", "backlight:5 saver:1 savertime:1",
	  "wait:20100 expect:screen=saver wait:299800 expect:screen=saver wait:400", "screen=home backlight=0", 0, false },
	{ "SV time 30 min: rain until then", "backlight:5 saver:1 savertime:3",
	  "wait:20100 wait:1799000 expect:screen=saver wait:1200", "screen=home backlight=0", 0, false },
	{ "SV no limit: rain after 31 min", "backlight:5 saver:1", "wait:1880000", "screen=saver backlight=20", 0, false },
	{ "SV after the time a key wakes and the cycle starts over", "backlight:5 saver:1 savertime:1",
	  "wait:320500 expect:backlight=0 ok wait:100 expect:backlight=100 wait:20100", "screen=saver backlight=20", 1,
	  false },
	{ "SV after the time a call wakes and the rain returns", "backlight:5 saver:1 savertime:1",
	  "wait:320500 expect:backlight=0 rx:9991234,91,g wait:50 expect:backlight=100 rxend wait:20100",
	  "screen=saver", 0, false },
	{ "SV a shorter time set during the rain ends it", "backlight:5 saver:1",
	  "wait:400000 expect:screen=saver savertime:1 wait:200", "screen=home backlight=0", 0, false },
	{ "SV Rain off and on clears the time", "backlight:5 saver:1 savertime:1",
	  "wait:320500 expect:backlight=0 saver:0 saver:1 ok wait:100 wait:20100", "screen=saver", 1, false },
```

  The fifth field counts the script's key presses, as in the existing flows. The key after the dark acts as a key on
  a dark screen does today (`ui_app_key_while_dark`); the flow checks only the light and the screen that follows.

  Add the C check beside `saver_go`, run from the test's main where the other saver checks run:

```c
// The time left that the debug link shows: 5 min from the rain's start at 20 s, read 60 s into it
static void saver_left_test(const sim_geom_t *g)
{
	if (!saver_go(g, "backlight:5 saver:1 savertime:1 wait:80100"))
		return;
	uint16_t left = ui_saver_left_s();
	if (left < 239 || left > 240) {
		printf("FAIL saver left: %u s, want 240\n", (unsigned)left);
		fails++;
	}
	if (saver_go(g, "backlight:5 saver:1 wait:80100") && ui_saver_left_s() != 0) {
		printf("FAIL saver left with no limit: %u s\n", (unsigned)ui_saver_left_s());
		fails++;
	}
}
```

  Call it with the geometry the existing `saver_go(g160, ...)` calls near line 3392 use.

- [ ] **Step 2: Run them to see them fail**

  Run: `make -C tests/host uiFlowTest && (cd tests/host && ./uiFlowTest | grep -E "FAIL|passed|failed" | tail -12)`
  Expected: FAIL on the four flows that expect dark after the time and on `saver left` (`ui_saver_left_s` undeclared
  first: add its declaration to the header so the test compiles, then see the failures).

- [ ] **Step 3: Implement** in `ui_saver.c`: `saver_start` records the start time; `ui_saver_light` computes the limit
  from `time_code` (`{ 0, 5, 15, 30 }` minutes), and once `now - start >= limit` it ends the rain (`saver_end`), sets a
  `timed_out` latch and returns 0; while `timed_out` and `pct == 0` it returns 0 without starting the rain; any
  `pct != 0` clears the latch. `UI_SET_SAVER` set to Off clears it too. `ui_saver_light` keeps the remaining whole
  seconds in a static that `ui_saver_left_s` returns (0 when not showing or No limit). Fill
  `ui_app_status_t.saver_left_s` in `ui_app_status` and print it in `link_section` under `CONFIG_SCREENSAVER`.
  Update `ui_saver.h`'s file comment and `ui_saver_light`'s comment for the time.

- [ ] **Step 4: Run them to see them pass, then the variants**

  Run: `make -C tests/host uiFlowTest uiFlowTestNoColor uiFlowTestNoScreensaver radioCoreTest && (cd tests/host && for t in uiFlowTest uiFlowTestNoColor uiFlowTestNoScreensaver radioCoreTest; do ./$t | tail -1; done)`
  Expected: each prints its summary with 0 failures; the existing `SV` flows (low battery, PTT, knob, banner) still
  pass.

- [ ] **Step 5: Commit**

```bash
git add core/ui/ui_saver.c core/ui/ui_saver.h core/ui/ui_app.h core/ui/ui_app.c core/debuglink/debuglink_view.c \
	tests/host/uiFlowTest.c
git commit -m "Screensaver time: the rain ends and the light goes off after the chosen time"
```

### Task 3: The settings row, translations, docs

**Files:**
- Modify: `core/ui/ui_menus.c` (`s_display` after the Rain density row near line 7180; value tables beside
  `n_rain_density` near line 7146)
- Modify: `core/ui/lang/es.po`, `fr.po`, `it.po`, `zh.po` (through `python3 tools/i18n.py --sync`, then fill)
- Modify: `tests/host/uiFlowTest.c` (`SAVER_UPS`, `SAVER_UPS_N` near line 44; the `S rain ...` flows near line 611)
- Modify: `docs/spec/ui.md` 2.6, `docs/spec/settings-store.md`, `docs/spec/debuglink.md` (the `ui.*` keys),
  `docs/user/17-settings.md` (Display table), `FORK.md` (fork-number table), `CHANGELOG.md`
- Regenerate: `docs/ux/screens/` PNGs of Settings > Display only

**Interfaces:**
- Consumes: `UI_SET_SAVER_TIME` (172) from Task 1.

- [ ] **Step 1: Write the failing flows.** The new row sits between Rain density and Language, so `SAVER_UPS` gains
  one ` up` (5 with color, 4 without; `SAVER_UPS_N` 5 and 4), and the `S rain density`, `S rain speed`, `S rain color`
  flows each gain one ` up`. Add:

```c
	{ "S screensaver time: No limit by default", "", "ok 7 2 up up expect:focus=Screensaver_time",
	  "set172=0 shows=No_limit", 5, false },
	{ "S screensaver time: 5 min", "", "ok 7 2 up up ok", "set172=1 shows=5_min", 6, false },
	{ "S screensaver time: back to No limit", "", "ok 7 2 up up ok ok ok ok", "set172=0 shows=No_limit", 9, false },
```

- [ ] **Step 2: Run them to see them fail**

  Run: `make -C tests/host uiFlowTest && (cd tests/host && ./uiFlowTest | grep -E "FAIL" | head)`
  Expected: FAIL on the three `S screensaver time` flows (focus is Rain density, no `set172` shown).

- [ ] **Step 3: Implement** the row:
  `LIST(TRN(SET_LABEL_SCREENSAVER_TIME, "Screensaver time"), "screensaver rain dark off keys", UI_SET_SAVER_TIME,
  v_saver_time, n_saver_time)` with `v_saver_time[] = { 0, 1, 2, 3 }` and
  `n_saver_time[] = { TRN(SET_VALUE_NO_LIMIT, "No limit"), TRN(VALUE_5_MIN, "5 min"), TRN(VALUE_15_MIN, "15 min"),
  TRN(VALUE_30_MIN, "30 min") }`, inside the existing `#if CONFIG_SCREENSAVER`. Run `python3 tools/i18n.py --sync`,
  then translate the two new keys in every catalog: es "Tiempo de salvapantallas" / "Sin límite", fr "Durée de
  l'économiseur" / "Sans limite", it "Durata salvaschermo" / "Nessun limite", zh "屏保时长" / "不限时".

- [ ] **Step 4: Run them to see them pass**

  Run: `make -C tests/host uiFlowTest uiFlowTestNoColor && (cd tests/host && ./uiFlowTest | tail -1 && ./uiFlowTestNoColor | tail -1)`
  Expected: 0 failures in both.

- [ ] **Step 5: Docs.** `docs/spec/ui.md` 2.6: the Light row says "the dim level while it shows, then off after
  Screensaver time"; add a Time row (codes, counted from the rain's start, the latch until a wake, a change applying at
  once). `docs/spec/settings-store.md`: the `saver` bits 5-6. `docs/spec/debuglink.md`: `ui.saver_left_s`.
  `docs/user/17-settings.md`: a Display row "Screensaver time | No limit, 5 min, 15 min, 30 min | No limit | After this
  long, the rain stops and the screen turns off. On radios whose keys share the screen's light, the keys go dark too.
  Any key or call wakes the screen, and the rain starts again at the next off time | Works". `FORK.md`: extend the
  settings bytes 413-414 row (bits 5-6 time) and add a `UI_SET_SAVER_TIME` row (172, after `UI_SET_TIME_OFFSET`).
  `CHANGELOG.md`: an entry at the top of Unreleased, "Screensaver time (#NN)", 2026-12-13, one bullet in the style of
  the others. Then `python3 tools/check_doc_links.py` and `python3 tools/check_generic.py`.
  Expected: `0 broken links`; `no radio named outside its own places`.

- [ ] **Step 6: Gallery.** Run `make -C tests/host ui-gallery`, then `git status --short docs/ux/screens`. Stage only
  PNGs of Settings > Display (the list now shows the new row); restore any other changed PNG with `git checkout --`.

- [ ] **Step 7: Commit**

```bash
git add core/ui/ui_menus.c core/ui/lang tests/host/uiFlowTest.c docs FORK.md CHANGELOG.md
git commit -m "Screensaver time: Settings > Display row, translations and docs"
```

### Task 4: Both radios build clean

**Files:** none changed unless a check fails.

- [ ] **Step 1: Host suite.**
  Run: `make -C tests/host -j4 > /tmp/claude-saver-host.log 2>&1; tail -3 /tmp/claude-saver-host.log`
  Expected: the suite's final line reports no failures.

- [ ] **Step 2: Firmware, both radios and the switch off** (`$B1`, `$B2`: the owner's two boards, from
  CLAUDE.local.md's Builds table).
  Run: `PATH=~/.venvs/rfoundry/bin:$PATH JOBS=4 tools/ci.sh --board "$B1,$B2" --matrix --steps firmware`
  Expected: ends with "all checks passed"; zero warnings, `CONFIG_SCREENSAVER=n` builds included. Note each radio's
  flash use against main 46543f0e in the ledger (expected well under 1 KB more). Then `rm -rf build/ci`.

- [ ] **Step 3: Commit** only if a fix was needed, with its test, in the style above.
