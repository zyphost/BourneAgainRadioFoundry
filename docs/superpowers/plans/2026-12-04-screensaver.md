<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 The Bourne Again RadioFoundry Authors -->

# Screensaver (digital rain): implementation plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or
> superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** With Settings > Display > Screensaver set to Rain, the backlight's off step shows falling characters at the
dim level until a key or the radio wakes the screen; behind `CONFIG_SCREENSAVER`.

**Architecture:** A pure, seeded rain engine (`core/ui/ui_rain.c`: drops, cells, 50 ms steps) and the screensaver
state (`core/ui/ui_saver.c`) owned by the UI behavior code. The saver is an overlay state of `ui_app`, as hotspot mode
is, not a stack screen. It starts when the backlight target the UI glue computes reaches 0 (the off time) with the
battery OK, and ends when that target is lit again or a key arrives. `ui.c` passes the target through
`ui_saver_light`, which keeps the light at the dim level while the rain shows. The host simulator gains the same
backlight model, so the flows drive the real path.

**Tech Stack:** C (gnu99), FreeRTOS glue in `core/ui/ui.c` only; host tests in `tests/host` (uiFlowTest, uiSim, a new
uiRainTest, radioCoreTest, settingsTest); pytest HIL in `tests/hil`; Python tools (`tools/i18n.py`,
`tools/boards.py`, `site/build.py`).

**Spec:** [docs/superpowers/specs/2026-12-04-screensaver-design.md](../specs/2026-12-04-screensaver-design.md)

## Global Constraints

- `CONFIG_SCREENSAVER`, declared like the other UI switches (`config/features.mk`, `core/config.h`), on by default.
  Off: no rows, no screen, the backlight behaves exactly as upstream's.
- Defaults: Screensaver Off, Rain color Theme, Rain speed Medium, Rain density Medium. A stored 0 means them. Only
  bytes 413-415 (`fork_reserved`) change; upstream's bytes are not touched.
- Colors: Green 0,255,0; Red 255,0,0; Orange 255,150,0; Yellow 255,230,0; Cyan 0,230,255; Blue 80,140,255; Pink
  255,96,192; White 230,230,230. Theme: the Night theme's color when a Night theme is in force (upstream's red or a
  fork Night color), green for every other theme.
- Font 6x12 below the 240 px class, 8x16 at 240 px and wider. Background black.
- Speed 5, 10, 20 rows a second (Slow, Medium, Fast), each drop 0.6 to 1.4 times that. Density: an idle column starts
  a drop with chance 1.5 %, 4 %, 10 % per 50 ms, trails 4-9, 6-14, 10-22 rows (Sparse, Medium, Dense).
- At most 10 frames a second (one every 100 ms); the rain advances by the time since its last step.
- At 16 colors at most 8: black, the head, six trail shades, claimed in the same order every frame. Glyph pixels drawn
  one by one from the font's bitmap, any coverage counted as ink. A one-bit panel draws ink without the fade.
- Screen name `saver`. Low battery: the light goes off at the off time as today, and the saver doesn't run or stops.
- The first key only wakes; PTT, MONITOR and EMERGENCY reach the radio as they do while dark
  (`ui_app_key_while_dark`). Whatever lights the screen today ends the saver at once.
- AGENTS.md: generic (core/ui only, no radio name or define, in code, tests and docs); no RTOS calls outside `ui.c`;
  zero warnings in every configuration; US English; `TR`/`TRN` keys in every catalog; guard a definition with the same
  condition as its callers; a new feature gets a `tests/hil/features.toml` entry.
- Fork files start `// SPDX-License-Identifier: MIT` and `// Copyright (c) 2026 The Bourne Again RadioFoundry Authors`.
  Upstream files get only small `#if CONFIG_SCREENSAVER` hooks.
- Boards: "each board in the README's fork notice", with the `make` line given there. Firmware builds may use the
  ccache prefix `ARM_GCC_DIR=$HOME/opt/ccache-arm/ CSKY_GCC_DIR=$HOME/toolchains/ccache-csky/`.
- Python steps run with `PATH=~/.venvs/rfoundry/bin:$PATH`. Remove `build/t-*` and `build/ci` when done with them.
- Work on `feat/screensaver`; check `git branch --show-current` before each commit (index.lock can make a switch
  fail). Every commit message ends with `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`. Never touch a
  radio: flashing is the owner's call, after this plan.
- Not in this plan: battery thresholds for the fork radio that lacks them (spec, "Before it": a separate change).

## Review Focus

1. A message banner or emergency while the rain shows: the saver ends in the same UI pass and the banner is seen, light
   at full brightness. Task 3, flow "SV a message banner ends it at once".
2. A held key while the rain shows (LONG, then REPEAT): the first event only wakes; long BACK must not also go Home.
   Task 3, flow "SV long BACK only wakes".
3. The battery drops to low while the rain shows: the saver stops and the light goes off. Task 3, flow "SV the battery
   going low stops it".
4. The volume knob turned while the rain shows: the volume bar asks for the light, so the saver ends. Task 3, flow
   "SV the volume knob ends it".
5. A UI pass that stalls for seconds (a long flash write): the next tick must not run a burst of rain steps. Task 2,
   `test_rain_step_quanta` (at most 1 s, 20 steps, per call).

---

## File Structure

| File | Responsibility |
|---|---|
| `core/ui/ui_rain.c`, `ui_rain.h` (new) | The rain: drops, cells, characters, seeded steps, shades. No gfx calls, no RTOS |
| `core/ui/ui_saver.c`, `ui_saver.h` (new) | The saver's state: start and stop from the light, key wake, frame pacing, drawing |
| `core/ui/ui_app.c` | Hooks: init, settings, key, tick, draw, status |
| `core/ui/ui.c` | Hook: the backlight target through `ui_saver_light` |
| `core/ui/ui_menus.c` | Four Display rows |
| `core/ui/ui_svc.h`, `core/ui/ui_svc_storage.c` | Ids 164-167 and their storage |
| `core/settings/settings.h` | Bytes 413 `saver`, 414 `saver_color` |
| `config/features.mk`, `core/config.h`, `core/hostlink/build_info.c` | The switch |
| `core/debuglink/debuglink_view_radio.c` | Keys in the fork's `leds` section for the HIL test |
| `tests/host/uiRainTest.c` (new), `tests/host/Makefile` | Rain unit tests; UIAPP sources; NoScreensaver variant |
| `tests/host/sim/ui_sim.c`, `ui_sim.h` | Backlight model, tokens, expect keys |
| `tests/host/uiFlowTest.c`, `tests/host/uiSim.c` | Flows, checks, the gallery screen |
| `tests/host/settingsTest.c`, `tests/host/radioCoreTest.c` | Layout, storage, the `leds` section |
| `tests/hil/test_ui.py`, `tests/hil/features.toml` | HIL test and its feature |
| `core/ui/lang/*.po`, `site/i18n/*.json`, `site/data/screens.json` | Translations, captions, gallery screen |
| `docs/spec/ui.md`, `settings-store.md`, `debuglink.md`, `docs/build-config.md`, `docs/feature-matrix.md`, `docs/user/17-settings.md`, `docs/i18n/zh/user/17-settings.md`, `FORK.md`, `CHANGELOG.md` | Docs |

---

### Task 1: Switch, settings bytes and ids

**Files:**
- Modify: `config/features.mk` (after `CONFIG_UI_EXTRA_THEMES`, and `FEATURES` after `UI_EXTRA_THEMES`),
  `core/config.h` (next to `CONFIG_UI_EXTRA_THEMES`), `core/hostlink/build_info.c` (after `"UI_EXTRA_THEMES,"`)
- Modify: `core/settings/settings.h:269-270`, `core/ui/ui_svc.h:467`, `core/ui/ui_svc_storage.c` (getter near the
  `UI_SET_RX_DIM` case at 324, setter near 512), `tests/host/sim/ui_sim.c` (`sim_reset` defaults near 2775)
- Test: `tests/host/settingsTest.c:965`, `tests/host/radioCoreTest.c` (`test_ui_settings`, 5853)
- Docs: `docs/spec/settings-store.md` (the fork row at 181), `docs/build-config.md` (fork switch rows, after
  `CONFIG_BARF_SPLASH`), `FORK.md` (Fork-owned numbers)

**Interfaces:**
- Produces: `settings_t.saver` (byte 413), `settings_t.saver_color` (414), `fork_reserved[1]` (415);
  `SETTINGS_SAVER_RAIN 0x01u`, `SETTINGS_SAVER_SPEED_SHIFT 1`, `SETTINGS_SAVER_DENSITY_SHIFT 3` (two bits each);
  `UI_SET_SAVER` (164: 0 Off, 1 Rain), `UI_SET_SAVER_COLOR` (165: 0 Theme, 1 Green, 2 Red, 3 Orange, 4 Yellow,
  5 Cyan, 6 Blue, 7 Pink, 8 White), `UI_SET_SAVER_SPEED` (166: 0 Medium, 1 Slow, 2 Fast), `UI_SET_SAVER_DENSITY`
  (167: 0 Medium, 1 Sparse, 2 Dense), after `UI_SET_RX_DIM`. The UI value is the stored code.

- [ ] **Step 1: Write the failing tests.** settingsTest layout table: `{ offsetof(settings_t, saver), 413 }`,
  `{ offsetof(settings_t, saver_color), 414 }`, `{ offsetof(settings_t, fork_reserved), 415 }`; `sizeof` stays 416.
  In `test_ui_settings` add a block:
  ```c
  CHECK(ui_svc_setting_get(UI_SET_SAVER) == 0 && ui_svc_setting_get(UI_SET_SAVER_COLOR) == 0);	// a new record
  CHECK(ui_svc_setting_set(UI_SET_SAVER, 1) && ui_svc_setting_set(UI_SET_SAVER_SPEED, 2) &&
        ui_svc_setting_set(UI_SET_SAVER_DENSITY, 1) && ui_svc_setting_set(UI_SET_SAVER_COLOR, 6));
  // byte 413: bit 0 Rain, bits 1-2 speed, bits 3-4 density; byte 414 the color
  CHECK(settings_begin()->saver == (1u | 2u << 1 | 1u << 3) && settings_begin()->saver_color == 6);	// settings_end each
  CHECK(ui_svc_setting_get(UI_SET_SAVER_SPEED) == 2 && ui_svc_setting_get(UI_SET_SAVER_DENSITY) == 1);
  CHECK(ui_svc_setting_set(UI_SET_SAVER_SPEED, 0) && ui_svc_setting_get(UI_SET_SAVER) == 1);	// other bits kept
  CHECK(ui_svc_setting_set(UI_SET_SAVER_COLOR, 9) && ui_svc_setting_get(UI_SET_SAVER_COLOR) == 0);	// out of range: 0
  CHECK(ui_svc_setting_set(UI_SET_SAVER_DENSITY, 3) && ui_svc_setting_get(UI_SET_SAVER_DENSITY) == 0);
  ```
  Also a stored speed field of 3 (written into the byte directly) reads 0. Restore all four to 0 at the end.
- [ ] **Step 2: Run** `make -C tests/host -j4 settingsTest radioCoreTest`. Expected: compile errors (no `saver`, no
  `UI_SET_SAVER`).
- [ ] **Step 3: Implement.** The switch: a commented `CONFIG_SCREENSAVER ?= y` (the comment is the site's help text:
  digital rain in place of the backlight's off step, `core/ui/ui_saver.c`, Settings > Display, docs/spec/ui.md 2.6;
  off, the settings are still stored, so a choice survives a reflash), `SCREENSAVER` in `FEATURES`, `#ifndef
  CONFIG_SCREENSAVER` / `#define CONFIG_SCREENSAVER 1`, `"SCREENSAVER,"` in build_info under the guard. Settings: the
  two fields with their comments, the three defines. Storage get/set stay unconditional (a choice survives a build
  without the switch), as `UI_SET_RX_DIM` does; an out-of-range value stores 0, as a 3 read back reads 0.
  `sim_reset` sets ids 164-167 to 0.
- [ ] **Step 4: Run** `make -C tests/host -j4 settingsTest radioCoreTest && cd tests/host && ./settingsTest &&
  ./radioCoreTest`. Expected: `# PASSED (0 failures)` and `# radioCoreTest: ... checks, PASSED`, no warnings.
- [ ] **Step 5: Docs.** settings-store.md row 181: 413 `saver` (bits as above), 414 `saver_color`, 415
  `fork_reserved[1]` (0). build-config.md: a `CONFIG_SCREENSAVER` row (y; what it is; off: no rows, no screen, the
  backlight as upstream's, the setting still stored). FORK.md: split the 412-415 row (412 `theme_x`, 413 `saver`, 414
  `saver_color`, 415 spare) and add `UI_SET_SAVER`..`UI_SET_SAVER_DENSITY` after `UI_SET_RX_DIM`. Run
  `python3 tools/check_doc_links.py` and `python3 tools/check_generic.py`. Expected: clean.
- [ ] **Step 6: Commit** `git add` the files above; message "Screensaver: switch, settings bytes 413-414, ids
  164-167".

### Task 2: The rain engine

**Files:**
- Create: `core/ui/ui_rain.h`, `core/ui/ui_rain.c` (whole file under `#if CONFIG_SCREENSAVER` after its own include,
  as `ui_splash_barf.c` does), `tests/host/uiRainTest.c`
- Modify: `tests/host/Makefile` (`uiRainTest: uiRainTest.c $(CORE)/ui/ui_rain.c` with `$(UIFLAGS)`, in `TESTS` and
  `run-ui`)

**Interfaces:**
- Produces (`ui_rain.h`):
  ```c
  #define UI_RAIN_COLS_MAX	40	// 240 px of 6x12, 320 px of 8x16
  #define UI_RAIN_ROWS_MAX	26	// 320 px of 6x12; a column has rows + 1 cells, the last cut by the panel's bottom
  #define UI_RAIN_SHADES	7	// 0 the head, 1..6 the trail, brightest first
  #define UI_RAIN_STEP_MS	50
  enum { UI_RAIN_MEDIUM, UI_RAIN_LOW, UI_RAIN_HIGH };	// the stored codes: LOW Slow / Sparse, HIGH Fast / Dense
  typedef struct { uint16_t head, speed; uint8_t trail; } ui_rain_drop_t;	// Q8 rows, Q8 rows a step; trail 0: none
  typedef struct {
  	uint32_t rng;		// xorshift32, never 0
  	uint16_t rest_ms;	// time not yet stepped
  	uint8_t cols, rows, speed, density;
  	ui_rain_drop_t drop[UI_RAIN_COLS_MAX];
  	uint8_t cell[UI_RAIN_COLS_MAX][UI_RAIN_ROWS_MAX + 1];	// bits 0-5 index into ui_rain_chars, bit 7 mirrored
  } ui_rain_t;
  extern const char ui_rain_chars[];	// "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ$+-*/=<>:."
  void ui_rain_init(ui_rain_t *r, uint8_t cols, uint8_t rows, uint8_t speed, uint8_t density, uint32_t seed);
  void ui_rain_step(ui_rain_t *r, uint32_t ms);
  int ui_rain_cell(const ui_rain_t *r, uint8_t col, uint8_t row, char *ch, bool *mirror);	// shade 0..6, -1 dark
  void ui_rain_shades(uint8_t red, uint8_t green, uint8_t blue, color_t out[UI_RAIN_SHADES]);
  ```

- [ ] **Step 1: Write the failing tests** in `uiRainTest.c` (`CHECK` macro and `# PASSED uiRainTest` /
  `# FAILED` ending as the other host tests), each its own function called from `main`:
  - `test_rain_chars`: `strlen(ui_rain_chars) == 46`; after `ui_rain_init` every cell's index < 46; mirrored cells
    35-65 % of all cells.
  - `test_rain_same_seed_same_frames`: two inits with seed 42, 300 `ui_rain_step(r, 50)` each: `memcmp == 0`; seed
    43: differs.
  - `test_rain_inside_grid`: 26x10, every density, 2000 steps: `ui_rain_cell` returns -1..6 for `col < cols`,
    `row <= rows`, and -1 for `col >= cols` or `row > rows`; a lit cell's `ch` is in `ui_rain_chars`.
  - `test_rain_clamp`: `ui_rain_init(&r, 50, 30, ...)`: `r.cols == 40 && r.rows == 26`.
  - `test_rain_prewarm`: 26x10 Medium/Medium seed 1: at least one lit cell straight after init.
  - `test_rain_speed`: for (code, Q8 base) (LOW, 64), (MEDIUM, 128), (HIGH, 256), Dense, 2000 steps: every new
    drop's `speed` in `[base * 0.6, base * 1.4]` (integer bounds `speed * 10 >= base * 6 - 10`,
    `speed * 10 <= base * 14 + 10`); the mean over new drops within 5 % of base; a drop alive before and after one
    50 ms step moved exactly `speed`.
  - `test_rain_density`: for (code, per mille, trail min, max) (LOW, 15, 4, 9), (MEDIUM, 40, 6, 14),
    (HIGH, 100, 10, 22), 40x26, 5000 steps: spawns / idle column-steps within 15 % of the per mille; every new
    drop's trail in min..max.
  - `test_rain_step_quanta`: init seed 42 then `ui_rain_step(&a, 120)` equals 50, 50, 20 on `b` (`memcmp`);
    `ui_rain_step(&c, 60000)` equals twenty 50 ms steps on `d` (a call runs at most 1000 ms).
  - `test_rain_shades`: `ui_rain_shades(0, 255, 0, s)`: `s[0] == RGB565(165, 255, 165)`, `s[1] == RGB565(0, 255, 0)`,
    `s[2] == RGB565(0, 214, 0)`, `s[6] == RGB565(0, 51, 0)`.
- [ ] **Step 2: Run** `make -C tests/host uiRainTest`. Expected: FAIL to compile (no `ui_rain.h`).
- [ ] **Step 3: Implement** in `ui_rain.c`:
  - `ui_rain_init`: `memset` the struct, clamp `cols` and `rows`, seed `seed ? seed : 1`, every cell a random
    character (mirrored on a coin flip), then 200 steps (10 s) so the screen starts mid-rain.
  - The generator: xorshift32 (13, 17, 5) in the style of `mbe_rand` in `core/mbe/mbe_dsp.h`; `rnd() % n` for a
    choice.
  - One step, columns in order. An idle column starts a drop if `rnd() % 1000 <` the per mille, with head 0,
    `speed = base * (154 + rnd() % 205) / 256` (Q8 base 64, 128, 256) and a trail in the density's range. A live
    drop adds `speed` to `head`, gives each row it entered (`<= rows`) a new random character, and ends when
    `(head >> 8) - trail > rows`. Then `cols / 3` random cells (row `0..rows`) get a new character.
  - `ui_rain_step`: `rest_ms += min(ms, 1000)`, then one step per whole 50 ms.
  - `ui_rain_cell`: with `h = head >> 8`, rows `max(0, h - trail + 1)..min(h, rows)` are lit; `dist = h - row`;
    shade 0 at `dist == 0`, else `1 + min(5, dist * 6 / trail)`.
  - `ui_rain_shades`: `out[0]` per channel `min(255, (c * 35 + 255 * 65) / 100)`, `out[1 + k] = c * (25 - 4 * k) / 25`
    for k 0..5, each through `RGB565`.
- [ ] **Step 4: Run** `make -C tests/host uiRainTest && cd tests/host && ./uiRainTest`. Expected: `# PASSED uiRainTest`,
  no warnings.
- [ ] **Step 5: Commit** "Screensaver: the rain engine, pure and seeded, with its unit test".

### Task 3: The screensaver in the UI

**Files:**
- Create: `core/ui/ui_saver.h`, `core/ui/ui_saver.c` (whole file under `#if CONFIG_SCREENSAVER`)
- Modify: `core/ui/ui_app.c` (`ui_app_init` 1958, `ui_apply_setting` 2045, `ui_app_key` 2156, end of `ui_app_tick`
  before `bool d = dirty;` at 2789, `draw_screen` 2814, `ui_app_status` 2849), `core/ui/ui.c:179`
- Modify: `tests/host/sim/ui_sim.c` (`step` 2572, `check` at `"wake"` 3077, tokens, the header's token list),
  `tests/host/Makefile` (UIAPP gains `$(CORE)/ui/ui_saver.c $(CORE)/ui/ui_rain.c $(CORE)/radio/battery.c`; new
  `uiFlowTestNoScreensaver` as `uiFlowTestNoColor` with `-DCONFIG_SCREENSAVER=0`, in `TESTS` and `run-ui`)
- Test: `tests/host/uiFlowTest.c` (flows table, `saver_checks()` called from `main` under the guard)
- Docs: `docs/spec/ui.md` (new 2.6 Screensaver; the backlight row of 4; a 5 row; the 7 token and expect-key lists)

**Interfaces:**
- Consumes: Task 1's ids and codes; Task 2's `ui_rain_*`; `batt_backlight_pct` (`core/radio/battery.h`),
  `ui_app_brightness`, `ui_app_key_while_dark` (`ui_app.h`), `ui_view`, `ui_dirty` (`ui_nav.h`), `ui_theme_get`.
- Produces (`ui_saver.h`):
  ```c
  void ui_saver_reset(void);			// ui_app_init: hidden, the four settings read with ui_svc_setting_get
  void ui_saver_setting(uint8_t id, int32_t v);	// ui_apply_setting, for ids 164-167
  uint8_t ui_saver_light(uint8_t pct, uint32_t now);	// the backlight target in, the level to set out
  bool ui_saver_on(void);
  bool ui_saver_key(const input_event_t *ev);	// true: the key is spent (it only woke the screen)
  bool ui_saver_tick(uint32_t now);		// true: a frame is due
  void ui_saver_draw(void);
  ```
  Simulator tokens `backlight:<v>` (Display > Backlight Dim/Off's value: `ui_svc_setting_set` and `ui_svc_apply`),
  `saver:<mode>[,<color>[,<speed>[,<density>]]]` (set and `ui_apply_setting` each), `battlevel:ok|low|critical`
  (`view.battery`); expect key `backlight` (the level the model set last).

- [ ] **Step 1: Write the failing flows** in `uiFlowTest.c`'s flows table, under `#if CONFIG_SCREENSAVER` (budget,
  writes false; `backlight:5` dims at 5 s and goes dark at 20 s; brightness 100 dims to 20):

  | Name | Setup | Script | Expect | Budget |
  |---|---|---|---|---|
  | SV starts at the off time, at the dim level | `backlight:5 saver:1` | `wait:19900 expect:screen=home expect:backlight=20 wait:200` | `screen=saver backlight=20` | 0 |
  | SV a key brings back the screen and does nothing else | `backlight:5 saver:1 ok 7` | `wait:20100 expect:screen=saver ok` | `screen=settings depth=2` | 1 |
  | SV long BACK only wakes | `backlight:5 saver:1 ok 7` | `wait:20100 long:back` | `screen=settings depth=2` | 1 |
  | SV PTT still transmits | `backlight:5 saver:1` | `wait:20100 pttdown expect:tx=1 pttup` | `screen=home` | 1 |
  | SV a received call ends it at once | `backlight:5 saver:1` | `wait:20100 rx:9991234,91,g wait:50` | `screen=home backlight=100` | 0 |
  | SV a message banner ends it at once | `backlight:5 saver:1` | `wait:20100 msg:9991234,Hi wait:50` | `screen=home backlight=100 wake=1` | 0 |
  | SV a low battery turns the light off instead | `backlight:5 saver:1 battlevel:low` | `wait:20100` | `screen=home backlight=0` | 0 |
  | SV the battery going low stops it | `backlight:5 saver:1` | `wait:20100 expect:screen=saver battlevel:low wait:50` | `screen=home backlight=0` | 0 |
  | SV never without an off time | `backlight:-10 saver:1` | `wait:60000` | `screen=home backlight=20` | 0 |
  | SV Off: the light goes off as before | `backlight:5` | `wait:20100` | `screen=home backlight=0` | 0 |
  | SV the volume knob ends it (`CONFIG_VOLUME_BAR`) | `knob:50 backlight:5 saver:1` | `wait:20100 knob:60` | `screen=home backlight=100` | 0 |

  Under `#else`: "SV not built: the light goes off as upstream's", `backlight:5`, `wait:20100`,
  `screen=home backlight=0`. Add `saver_checks()` (160x128, then each color class, then 128x64):
  - Palette (160x128, bpp 4): after `backlight:5 saver:1 wait:20200`, `gfx_palette(0..7)` is black then
    `ui_rain_shades(0, 255, 0)[0..6]`, and the same after `wait:100`.
  - Every color class: at most 8 distinct `gfx_get_pixel` colors on the saver frame.
  - Pacing: `ui_app_status` draws rise by exactly 10 over `wait:1000` from the start (start at 20000 ms).
  - Grid: on 160x128 no ink at `x < 2` or `x >= 158` (26 columns of 6 px, centered).
  - Theme color: `theme:night_blue` gives palette entry 1 `== ui_rain_shades(80, 140, 255)[0]`, `theme:night` red,
    `theme:mono` green, `saver:1,6` under `theme:dark` blue.
  - Same frames: the frame buffer after the same script twice is identical (`memcmp`).
  - 128x64 (1 bpp): the saver frame has ink, and only 0 and 1.
- [ ] **Step 2: Run** `make -C tests/host -j4 uiFlowTest && cd tests/host && ./uiFlowTest`. Expected: FAIL (unknown
  token `backlight:`).
- [ ] **Step 3: Implement `ui_saver.c`.**
  - `ui_saver_light`: with pct 0, Rain, `ui_view() != NULL` and its `battery == RADIO_BATT_OK`, start if hidden
    (`ui_rain_init` with the grid below and seed `now | 1`, last frame `now`) and return the dim level
    `batt_backlight_pct(ui_app_brightness(), 1, 0, 1000, RADIO_BATT_OK)`. Otherwise hide if showing and return pct.
    Each start or end calls `ui_dirty()`.
  - `ui_saver_key`: hidden: false; showing: hide, `ui_dirty()`, return `!ui_app_key_while_dark(ev)`.
  - `ui_saver_tick`: showing and `now - last >= 100`: `ui_rain_step(&rain, now - last)`, `last = now`, true.
  - `ui_saver_draw`: font as `ui_screens.c` picks its f6/f8 (anti-aliased on a color panel, `font_aa_on` in the
    simulator), 8x16 when `gfx_width() >= 220` (the 240 px class's rule; a 240 px panel behind a bezel draws 220),
    else 6x12. Grid `cols = w / fw`, `rows = h / fh` (clamped by `ui_rain_init`), `xoff = (w - cols * fw) / 2`.
    `gfx_clear(0)`; at bpp 4 claim the palette in order by drawing pixel (0, 0) in the head, each trail shade, then
    black. Glyphs from `font_glyph` by hand (bpp 1: bit `7 - x % 8`; bpp 2: `(row[x / 4] >> (6 - 2 * (x % 4))) & 3`,
    any nonzero is ink), mirrored as `fw - 1 - x`. On a 1 bpp panel every lit cell is ink.
  - The color: 1..8 the table in the constraints; 0 (Theme) maps `ui_theme_get()` `UI_THEME_NIGHT` to Red and
    `UI_THEME_NIGHT_GREEN`..`UI_THEME_NIGHT_ORANGE` to their named colors (the same values as their text), else Green.
- [ ] **Step 4: Hooks (each under `#if CONFIG_SCREENSAVER`).**
  - `ui_app.c`: `ui_saver_reset()` in init; the four ids in `ui_apply_setting` call `ui_saver_setting`.
  - `ui_app_key`: `if (ui_saver_key(ev)) return;` first, before the home-key mapping.
  - End of `ui_app_tick`: `if (ui_saver_on()) dirty = ui_saver_tick(now);` (only the rain is on the screen, so the
    periodic refresh doesn't add frames).
  - `draw_screen`: `if (ui_saver_on()) { ui_saver_draw(); return; }` first.
  - `ui_app_status`: `s->screen = "saver"` after the hotspot line.
  - `ui.c:179`: note `ui_saver_on()`, `set_backlight(ui_saver_light(backlight_target(now), now))`, and set the pass's
    `dirty` when `ui_saver_on()` changed (so the rain or the screen under it is drawn in this pass).
- [ ] **Step 5: Simulator.** In `step()`, after `ui_app_tick` and before the draw, as the firmware does:
  - `ui_app_take_wake()` sets `wake_seen` and the active time; so does a change in `presses`, and a radio wake as
    `radio_view_wakes` (`core/radio/radio_sm.c:438`) has it, mirrored in a `sim_radio_wakes()`.
  - The level: `batt_backlight_pct(ui_app_brightness(), dim, off, now_ms - active, view.battery)` with
    `v = ui_svc_setting_get(UI_SET_BACKLIGHT_S)`: v > 0 dims at v and goes off at 4 v; v < 0 dims at -v, never off;
    0 neither.
  - The guarded `ui_saver_light`; draw when the tick asked or `ui_saver_on()` changed.
  - `expect:wake` reads and clears `wake_seen || ui_app_take_wake()`. `sim_reset` clears the model (active = now).
  - Document the three tokens and the `backlight` key in the header comment.
- [ ] **Step 6: Run** `make -C tests/host -j4 uiFlowTest uiFlowTestNoColor uiFlowTestNoScreensaver uiSim && cd
  tests/host && ./uiFlowTest && ./uiFlowTestNoColor && ./uiFlowTestNoScreensaver && ./uiSim --layout`. Expected:
  `# PASSED uiFlowTest` in each, no warnings, every existing flow unchanged.
- [ ] **Step 7: Firmware.** For each board in the README's fork notice, its `make` line, then the same with
  `CONFIG_SCREENSAVER=n BUILD=build/t-saver`. Expected: both link, 0 warnings. `rm -rf build/t-saver`.
- [ ] **Step 8: Spec.** ui.md 2.6 Screensaver (behavior, the rain's numbers, pacing, palette, the overlay state and
  why), the backlight row of 4, a 5 row, the 7 tokens and expect keys. Run `python3 tools/check_doc_links.py` and
  `python3 tools/check_generic.py`. Expected: clean.
- [ ] **Step 9: Commit** "Screensaver: digital rain in place of the backlight's off step".

### Task 4: Settings rows, translations, gallery, user docs, size

**Files:**
- Modify: `core/ui/ui_menus.c` (`s_display`, after Standby blink, before Language), `core/ui/lang/{es,fr,it,zh}.po`
- Modify: `tests/host/uiFlowTest.c` (row flows; the standby blink flows at 481-483 and `rx_dim_checks` at 2818
  count from the bottom), `tests/host/uiSim.c` (`gallery[]`, `gallery_color[]`), `site/data/screens.json`,
  `site/i18n/{en,es,it,zh}.json`, `docs/ux/screens/*/` (generated)
- Docs: `docs/user/17-settings.md` (Display table, after Standby blink), `docs/i18n/zh/user/17-settings.md`,
  `docs/feature-matrix.md` (User interface size table; the generated defaults block)

**Interfaces:**
- Consumes: ids 164-167 and codes (Task 1); `saver:` and `backlight:` tokens (Task 3).
- Produces: rows "Screensaver" (`UI_SET_SAVER`), "Rain color" (`UI_SET_SAVER_COLOR`, under `CONFIG_UI_COLOR`),
  "Rain speed", "Rain density"; gallery screen `saver`.

- [ ] **Step 1: Write the failing flows.** Define, by the switches, `SAVER_UPS` (`" up up up up"`, `" up up up"`
  without `CONFIG_UI_COLOR`, `""` without the switch) and `SAVER_UPS_N` (4, 3, 0): the rows between Standby blink and
  Language. The standby blink flows become `"ok 7 2 up" SAVER_UPS " up ..."` with budget `+ SAVER_UPS_N`;
  `rx_dim_checks` uses `"ok 7 2 up" SAVER_UPS " up up ..."`. A budget is the flow's press count. Under
  `#if CONFIG_SCREENSAVER`:

  | Name | Script | Expect | Budget |
  |---|---|---|---|
  | S screensaver: Off by default | `"ok 7 2 up" SAVER_UPS` | `focus=Screensaver set164=0` | `4 + SAVER_UPS_N` |
  | S screensaver: Rain | `"ok 7 2 up" SAVER_UPS " ok"` | `set164=1 shows=Rain` | `5 + SAVER_UPS_N` |
  | S rain density: Dense, then Sparse | `ok 7 2 up up expect:focus=Rain_density expect:set167=0 ok expect:set167=2 ok` | `set167=1 shows=Sparse` | 7 |
  | S rain speed: Fast | `ok 7 2 up up up expect:focus=Rain_speed expect:set166=0 ok` | `set166=2 shows=Fast` | 7 |
  | S rain color: Green (`CONFIG_UI_COLOR`) | `ok 7 2 up up up up expect:focus=Rain_color expect:set165=0 ok` | `set165=1 shows=Green` | 8 |

- [ ] **Step 2: Run** `make -C tests/host -j4 uiFlowTest && cd tests/host && ./uiFlowTest`. Expected: FAIL on the
  S screensaver flows (no row).
- [ ] **Step 3: Implement the rows** under `#if CONFIG_SCREENSAVER`, LISTs with these values and names (OK steps to
  the next):
  - Screensaver `{0, 1}`: `VALUE_OFF`, `SET_VALUE_SAVER_RAIN` "Rain".
  - Rain color `{0..8}`: `SET_LABEL_THEME` "Theme", `SET_VALUE_COLOR_GREEN` "Green", `SET_VALUE_ACCENT_RED`,
    `SET_VALUE_ACCENT_ORANGE`, `SET_VALUE_ACCENT_YELLOW`, `SET_VALUE_COLOR_CYAN` "Cyan", `SET_VALUE_COLOR_BLUE`
    "Blue", `SET_VALUE_ACCENT_PINK`, `SET_VALUE_COLOR_WHITE` "White".
  - Rain speed `{1, 0, 2}`: `SET_VALUE_RAIN_SLOW` "Slow", `SET_VALUE_RAIN_MEDIUM` "Medium", `SET_VALUE_RAIN_FAST`
    "Fast".
  - Rain density `{1, 0, 2}`: `SET_VALUE_RAIN_SPARSE` "Sparse", `SET_VALUE_RAIN_MEDIUM`, `SET_VALUE_RAIN_DENSE`
    "Dense".
  - Labels `SET_LABEL_SCREENSAVER`, `SET_LABEL_RAIN_COLOR`, `SET_LABEL_RAIN_SPEED`, `SET_LABEL_RAIN_DENSITY`. Search
    words "screen saver digital rain idle" and "screensaver digital rain"; if a Find flow's count moves, change the
    words, not the flow.
  - A comment says why the rows sit above Language (it stays last) and below the rows already there (the spec).
- [ ] **Step 4: Translations.** `python3 tools/i18n.py --sync`, then fill every catalog:

  | English | es | fr | it | zh |
  |---|---|---|---|---|
  | Screensaver | Salvapantallas | Écran de veille | Salvaschermo | 屏保 |
  | Rain color | Color lluvia | Couleur pluie | Colore pioggia | 屏保颜色 |
  | Rain speed | Velocidad lluvia | Vitesse pluie | Velocità pioggia | 屏保速度 |
  | Rain density | Densidad lluvia | Densité pluie | Densità pioggia | 屏保密度 |
  | Rain | Lluvia | Pluie | Pioggia | 数码 |
  | Green / Cyan / Blue / White | Verde / Cian / Azul / Blanco | Vert / Cyan / Bleu / Blanc | Verde / Ciano / Blu / Bianco | 森林 / 青 / 蓝 / 白 |
  | Slow / Medium / Fast | Lenta / Media / Rápida | Lente / Moyenne / Rapide | Lenta / Media / Veloce | 低速 / 中 / 高速 |
  | Sparse / Dense | Dispersa / Densa | Éparse / Dense | Rada / Fitta | 少 / 多 |

  The zh words use only characters already in `core/ui/cjk_font_data.c` (雨 and 绿 are not; the Night (green) theme
  is 森林 for the same reason). Run `python3 tools/i18n.py --check`. Expected: no missing key, translation or
  character.
- [ ] **Step 5: Run** `make -C tests/host -j4 uiFlowTest uiFlowTestNoColor uiFlowTestNoScreensaver uiSim && cd
  tests/host && ./uiFlowTest && ./uiFlowTestNoColor && ./uiFlowTestNoScreensaver && ./uiSim --layout`. Expected:
  `# PASSED uiFlowTest` each; the layout audit lists no new shortened text.
- [ ] **Step 6: Gallery and site.** uiSim `gallery[]`: `{ "saver", "backlight:5 saver:1 wait:21000" }` under the
  guard; `gallery_color[]`: `{ "saver", G_COLOR }` (color classes only). `make -C tests/host ui-gallery`; commit the
  new `saver.png` files and the `settings_display` ones whose rows changed, and no other PNG (find out why any other
  moved). `screens.json`: `"saver": {"group": "home", "needs": ["SCREENSAVER"]}`. `screen.saver` in the four site
  catalogs: "Screensaver (digital rain)", "Salvapantallas (lluvia digital)", "Salvaschermo (pioggia digitale)",
  "屏保（数码雨）". Run `python3 site/build.py --strict --out /tmp/site-saver`. Expected: exit 0.
- [ ] **Step 7: User docs.** Four rows in the Display table of 17-settings.md after Standby blink (values, default,
  what it does: the off step shows falling characters at the dim level; any key brings the screen back and does
  nothing else; a call, a banner or your own transmission ends it; not on a low battery; Status Works), the same in
  the zh page.
- [ ] **Step 8: Size.** Build each board of the feature matrix's two Bytes columns (the column headers name them) and
  each board in the README's fork notice with and without `CONFIG_SCREENSAVER=n BUILD=build/t-saver`; the cost is the
  difference in `text + data` of the two ELF files (`arm-none-eabi-size`, or `csky-elf-size` on the C-SKY board).
  Add the row to the User interface size table ("Screensaver (digital rain), Settings > Display", `SCREENSAVER`, the
  two reference figures; Notes: the fork boards' figures, GCC versions, about 1.4 KB of RAM, as the `BARF_SPLASH` row
  does). Run `python3 tools/boards.py docs`; keep only the feature matrix's change. Remove `build/t-saver`.
- [ ] **Step 9: Check** `python3 tools/check_doc_links.py` and `python3 tools/check_generic.py`. Expected: clean.
- [ ] **Step 10: Commit** "Screensaver: Settings > Display rows, translations, gallery, user docs".

### Task 5: Debug link keys, HIL test, CI fit, changelog

**Files:**
- Modify: `core/debuglink/debuglink_view_radio.c` (`debuglink_view_leds`, 130), `tests/host/radioCoreTest.c`
  (`test_leds_section_fits_reply`, 3192), `tests/hil/test_ui.py`, `tests/hil/features.toml`
- Maybe modify: `boards/<b>/config.mk` (`MAXIMAL_SKIP`)
- Docs: `docs/spec/debuglink.md` (section 40 row), `docs/feature-matrix.md` (figures), `CHANGELOG.md`, `FORK.md`

**Interfaces:**
- Consumes: `settings_t.saver`, `saver_color` (Task 1); `ui.screen` `saver` and `ui.backlight` in the link section;
  rows "Backlight Dim/Off" and "Screensaver" (Task 4).
- Produces: `leds` section keys `saver.built` (1 with the switch, else only `saver.built=0`), `set.saver` (byte 413
  as stored), `set.saver_color`, `set.backlight_dim_s`, `set.backlight_off_s` (`radio_settings_t`).

- [ ] **Step 1: Write the failing tests.** In `test_leds_section_fits_reply`, under the guard:
  `CHECK(strstr(buf, "saver.built=1\nset.saver=") != NULL && strstr(buf, "set.backlight_off_s=") != NULL)`, still
  within the room. In `test_ui.py`:
  ```python
  @pytest.mark.feature("screensaver")
  @pytest.mark.needs_switch("SCREENSAVER")
  @pytest.mark.needs_switch("UI_SETTINGS")
  def test_screensaver(home):
  ```
  It reads the `leds` section (skip `not_built` unless `saver.built == "1"`), notes the Backlight Dim/Off and
  Screensaver values, opens Settings > Display (`ok 7 2`), presses down until `ui.focus` is "Backlight Dim/Off" and
  OK until `set.backlight_dim_s == 5` and `set.backlight_off_s == 20` (at most 10), then up until `ui.focus` is
  "Screensaver" and OK if `set.saver` bit 0 is clear, then long BACK. It waits up to 40 s for `ui.screen == "saver"`
  and asserts `ui.backlight == max(set.brightness // 5, 5)` (`audio` section; `> 0` when it is absent). One raw key,
  `r.link.key("ok")` and `r.link.wait_keys_idle()` (not `r.press`, whose wake would end the saver first), must give
  `ui.screen == "home"` and `ui.depth == "0"`. `finally` puts both settings back as found.
- [ ] **Step 2: Run** `make -C tests/host -j4 radioCoreTest && cd tests/host && ./radioCoreTest`. Expected: FAIL at
  the new check. `python3 -m pytest tests/hil/test_ui.py -k screensaver -rs`. Expected: SKIPPED (no radio).
- [ ] **Step 3: Implement** the keys in `debuglink_view_leds`: `radio_settings_t s` and `radio_get_settings` under
  `CONFIG_STANDBY_BLINK || CONFIG_SCREENSAVER` (the same condition as their users); the settings bytes read in place
  with `settings_begin()` / `settings_end(hal_millis())`, as the storage section does. `features.toml`:
  `[feature.screensaver]` `switch = "SCREENSAVER"`, `spec = "docs/spec/ui.md"`, `source = ["core/ui/ui_saver.c",
  "core/ui/ui_rain.c", "core/debuglink/debuglink_view_radio.c"]`. debuglink.md section 40: the new keys.
- [ ] **Step 4: Run** `make -C tests/host -j4 radioCoreTest radioCoreTestNoStandbyBlink && cd tests/host &&
  ./radioCoreTest && ./radioCoreTestNoStandbyBlink`. Expected: `PASSED` in both, the leds line under 1002 bytes.
- [ ] **Step 5: CI fit.** `JOBS=4 tools/ci.sh --quick --steps firmware --board <ids>` for the fork's boards, then the
  same for every other board whose `MAXIMAL_SKIP` already lists `LANG_FR` (the tight ones). Expected: `all checks
  passed`. If a maximal build overflows its flash, add `LANG_IT` to that board's `MAXIMAL_SKIP` with a comment
  (the screensaver; the images people flash are unchanged) and run it again.
- [ ] **Step 6: Re-measure** the Task 4 Step 8 figures with the debug link keys in; update the feature matrix row.
- [ ] **Step 7: Changelog and FORK.md.** A `CHANGELOG.md` entry at the top of Unreleased, "Screensaver: digital rain
  (#<PR>)", dated, saying what users get, the switch, the settings bytes and the `leds` keys. FORK.md's `leds` row
  names the new keys.
- [ ] **Step 8: Whole check.** `JOBS=4 tools/ci.sh --quick --board <ids>`, then each fork board with
  `CONFIG_SCREENSAVER=n BUILD=build/t-saver`. Expected: `all checks passed`, 0 warnings. `rm -rf build/ci
  build/t-saver`. `python3 tools/check_doc_links.py` and `python3 tools/check_generic.py`: clean.
- [ ] **Step 9: Commit** "Screensaver: debug link keys, HIL test, CI fit, changelog". The PR says the HIL test and the
  look on a radio are untested until the owner flashes it.

---

## Self-Review

- **Spec coverage.** Behavior: Task 3 (start, dim not off, low battery, key wake, radio wake, `saver`). Settings and
  packing: Tasks 1 and 4. The look and pacing: Tasks 2 and 3. Switch and size: Tasks 1, 4 and 5. Constraints:
  generic core/ui files, the seeded engine, state in `ui_app`, small guarded hooks, translations. Tests: flow (3),
  rain (2), builds (3, 5), gallery (4), HIL (5). Docs: Tasks 1, 3, 4 and 5. The battery thresholds are a separate
  change, as the spec says.
- **Departures, each from what the spec leaves open or from the code.** `ui.c` passes the target through
  `ui_saver_light` and the waking key is spent in `ui_app_key`, not in `ui.c`: the light is at the dim level, not 0,
  so `ui.c` passes the key on, and the simulator then runs the real path. The rows sit after Standby blink but above
  Language, which its own comment keeps last. The font rule follows the drawable width (220), the display classes'
  rule. The debug link keys go in the fork's `leds` section, which has room; the storage and features sections are
  full or nearly.
- **Type consistency.** Ids 164-167, codes 0 = default, `UI_RAIN_LOW/MEDIUM/HIGH` equal to the stored codes,
  `ui_saver_light(uint8_t, uint32_t)` in `ui.c` and the simulator, `ui_rain_shades` taking 8-bit channels.
- **Review Focus.** Each line has its test in Tasks 2 and 3.
- **Proportion.** Code blocks are interfaces and assertions; bodies are left to the implementer except the rain's
  numbers, which the spec fixes.
