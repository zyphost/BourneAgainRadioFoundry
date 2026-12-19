<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 The RadioFoundry Authors -->
# A bigger caller on Home: implementation plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or
> superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** Make the caller easy to read on Home and on the DMR call screen: the caller line in the talk line's font,
YSF callers without "DN:"/"VW:", P25/NXDN keeping the caller's ID, and a DMR caller with no name named by their
talker alias.

**Architecture:** The DMR alias name is a pure helper in the talker alias code (`dmr_lc.c`), applied where the radio
state machine names a caller (`copy_call`) and by the UI simulator's fake caller. Everything else is drawing code in
`core/ui/ui_screens.c` and `core/ui/ui_dual.c`, choosing fonts from `ui_layout` so every radio with room gets it.

**Tech Stack:** C (firmware core, host-built tests), the UI simulator in `tests/host/sim/`, Make.

**Spec:** `docs/superpowers/specs/2026-12-19-caller-prominence-design.md` (approved by the owner 2026-12-19).

A throwaway spike did part of this (branch `spike/code-themes`, commit f4eb2f15e: `air_call_line` font, last heard
fonts, an alias name on the call screen only). It may be read for orientation; this plan and the spec decide.

## Global Constraints

- Branch `feat/caller-prominence`, worktree `/home/aarong/code/zyphost/rf-caller`. Builds there need
  `export RFOUNDRY_THIRD_PARTY=/home/aarong/code/zyphost/BourneAgainRadioFoundry/third_party`.
- Host tests: `make -C tests/host -j4 <target>` builds one test; `make -C tests/host -j4` runs them all (about 4 min).
  A test passes when it exits 0 and prints no `FAIL` line.
- Font rule, live caller: `ui_layout.medium` where `ui_layout.activity_h >= 2 * ui_layout.medium->h`, else
  `ui_layout.small`.
- Font rule, last heard (DMR and YSF): the caller line in `ui_layout.medium` where
  `ui_layout.activity_h >= ui_layout.medium->h + ui_layout.small->h`; the line under it stays small and dim.
- YSF prefixes: "DN: " and "VW: " go from Home (live, last heard) and the dual watch panes; "DATA: " stays; the Heard
  (Recent) list keeps every prefix.
- P25/NXDN order: the full line, then the caller alone (`[ENC ]ID <src>`), then cut to fit. The caller's ID is never
  dropped before the destination.
- DMR alias name: the first word of the talker alias (leading spaces and commas skipped, ended by a space, a comma or
  the end), only once complete (followed by a space or comma, or the alias complete), at most the name field's
  length. Used only when no contact and no ID database entry names the caller. Only with `CONFIG_DMR_TALKER_ALIAS`.
- A caller named by their alias is not "saved": the actions still offer "Save as contact".
- Generic: no radio named in code; fonts and sizes from `ui_layout`. No new `CONFIG_` switch unless the image grows
  by more than 1 KB on either radio (then rule and ledger it).
- Zero warnings. Tabs, the file's naming and comment density. Comments say why. US English.
- No new user-visible strings are planned; any that appear need `TR(...)` and `python3 tools/i18n.py --sync`.
- Commit messages end with `Co-Authored-By: Claude Opus 5.5 <noreply@anthropic.com>`.

## Review Focus

1. The alias arrives seconds into a call: the call screen's big line changes from the ID to the callsign, and the ID
   moves to the line under it, without leftovers. (Task 2: the core test checks the name is empty, then set.)
2. A second caller with no alias right after an alias caller shows their own ID, never the previous callsign.
   (Task 2: core test.)
3. A caller named by their alias is offered "Save as contact", not shown "In contacts". (Task 2: flow.)
4. Long text in the bigger font (a 10-character YSF callsign with a distance, an 8-digit P25 talkgroup, a 20-character
   alias word) keeps the caller whole or cut at the line's end, never over the dBm or the distance. (Tasks 2, 4, 5.)
5. A screen without room for the bigger font (128x64, 160x120i5) keeps today's layout, with no overlap. (Task 5: the
   font check asserts the small font and no layout issues there.)

---

### Task 1: The alias name helper

**Files:**
- Modify: `core/dmr/call/dmr_lc.h` (beside `dmr_ta_encode`), `core/dmr/call/dmr_lc.c`
- Test: `tests/host/dmrCallTest.c`

**Interfaces:**
- Produces: `bool dmr_ta_callsign(const char *alias, bool complete, char *out, size_t len);` writes the alias's first
  word to `out` (at most `len - 1` characters, NUL-terminated) and returns true; else writes "" and returns false.

- [ ] **Step 1: Write the failing test** `test_ta_callsign()` in `dmrCallTest.c`, called from its `main`:

```c
static void test_ta_callsign(void)
{
	char out[17];	// CODEPLUG_NAME_LEN + 1, the size of radio_dmr_call_t.src_name

	CHECK(dmr_ta_callsign("Q2PJW Joe", false, out, sizeof out) && strcmp(out, "Q2PJW") == 0);
	CHECK(dmr_ta_callsign("Q2PJW,Joe", false, out, sizeof out) && strcmp(out, "Q2PJW") == 0);
	CHECK(dmr_ta_callsign(" Q2PJW Joe", false, out, sizeof out) && strcmp(out, "Q2PJW") == 0);
	CHECK(dmr_ta_callsign("Q2PJW", true, out, sizeof out) && strcmp(out, "Q2PJW") == 0);
	CHECK(!dmr_ta_callsign("Q2P", false, out, sizeof out) && out[0] == '\0');	// still arriving
	CHECK(!dmr_ta_callsign("", true, out, sizeof out) && out[0] == '\0');
	CHECK(!dmr_ta_callsign(" , ", true, out, sizeof out) && out[0] == '\0');
	CHECK(dmr_ta_callsign("ABCDEFGHIJKLMNOPQRST", true, out, sizeof out) && strcmp(out, "ABCDEFGHIJKLMNOP") == 0);
}
```

- [ ] **Step 2: Run it.** `make -C tests/host -j4 dmrCallTest && tests/host/dmrCallTest`. Expected: build error,
  `dmr_ta_callsign` undeclared.
- [ ] **Step 3: Implement `dmr_ta_callsign`** in `dmr_lc.c`, declared in `dmr_lc.h` with a comment saying what a word
  is and why a partial one is refused (the alias arrives in pieces over several superframes).
- [ ] **Step 4: Run it.** Same command. Expected: exit 0, no `FAIL`.
- [ ] **Step 5: Commit** `dmr_lc.c`, `dmr_lc.h`, `dmrCallTest.c`: "DMR: the talker alias's first word, once complete".

### Task 2: A DMR caller with no name is named by their alias

**Files:**
- Modify: `core/radio/radio.h` (`radio_dmr_call_t`), `core/radio/radio_sm.c` (`copy_call`)
- Modify: `core/ui/ui_nav.h` (`ui_recent_t`), `core/ui/ui_app.c` (lines near 419, 447, 607, 2313: the `saved` flags
  and the Recent copy), `core/ui/ui_screens.c` (`draw_dmr_call`'s alias line)
- Modify: `tests/host/sim/ui_sim.c` (`rx_start`)
- Test: `tests/host/radioCoreTest.c`, `tests/host/uiFlowTest.c`

**Interfaces:**
- Consumes: `dmr_ta_callsign` (Task 1).
- Produces: `radio_dmr_call_t.src_alias` (`bool`: `src_name` came from the talker alias) and `ui_recent_t.name_alias`
  (the same for a Recent entry). Both false in every other case.

- [ ] **Step 1: Write the failing core test** `test_alias_caller_name()` in `radioCoreTest.c`, called from `main`
  beside the other DMR call tests. Use IDs with no contact and no database entry (9993441, 9993442, 9993443; the
  first `CHECK` proves it). Send the alias LCs from `dmr_ta_encode(text, DMR_TA_ISO8, ta)` as the embedded LC of
  burst F (`burst_voice(5, cc, ta[k])`), one per superframe, the way `hear_call` passes the voice LC. Assertions, in
  order:
  - After the headers and one superframe without an alias: `d->state == RDMR_RX`, `d->call.src_name[0] == '\0'`,
    `!d->call.src_alias`.
  - After every LC of "Q2PJW Joe": `strcmp(d->call.src_name, "Q2PJW") == 0 && d->call.src_alias`.
  - After the terminator: `strcmp(d->last.src_name, "Q2PJW") == 0 && d->last.src_alias`.
  - A call from 9993442 with "LONGCALLSIGN1 Joe", after its first LC only: `d->call.src_name[0] == '\0'`; after all of
    them: `strcmp(d->call.src_name, "LONGCALLSIGN1") == 0`.
  - A call from 9993443 with no alias: `d->call.src_name[0] == '\0' && !d->call.src_alias`.
  - A call from the contact the existing test names "QD9XYZ Robert Lo" (9996543), with the alias "Q2PJW Joe":
    `strcmp(d->call.src_name, "QD9XYZ Robert Lo") == 0 && !d->call.src_alias`.
- [ ] **Step 2: Write the failing UI tests** in `uiFlowTest.c`:
  - Three cases in `call_screen_checks()` (same table; the scripts receive instead of transmitting):
    - `{ "a caller named by the talker alias", "rx:9993441,91,g,Q2PJW_Joe", "shows=Q2PJW shows=9993441_TS1 shows=\"Q2PJW_Joe\"" }`
    - `{ "the alias is the callsign alone", "rx:9993441,91,g,Q2PJW", "shows=Q2PJW shows=9993441_TS1 hides=\"Q2PJW\"" }`
    - `{ "a long alias word", "rx:9993441,91,g,ABCDEFGHIJKLMNOPQRST", "shows=ABCDEF shows=9993441_TS1" }` (the word is cut to the big line's width; `sim_layout_issues` finds nothing)
    Where a geometry has no ID line under a contact's name today (check with `rx:9991234,91,g,Q1ABC_Joe`), drop
    `shows=9993441_TS1` for that geometry and say so in a comment.
  - One flow in `flows[]`, after "C saved from the actions, back on them":
    `{ "C save a caller named by the talker alias", "call:9993441,91,g,Q2PJW_Joe wait:11000 ctx", "7", "screen=contactedit shows=9993441", 1, false },`
- [ ] **Step 3: Run them.** `make -C tests/host -j4 radioCoreTest uiFlowTest && tests/host/radioCoreTest &&
  tests/host/uiFlowTest`. Expected: radioCoreTest fails to build (`src_alias` unknown); after a stub field, its alias
  checks FAIL; uiFlowTest FAILs the three call screen cases and the flow.
- [ ] **Step 4: Implement.**
  - `radio.h`: `bool src_alias;` in `radio_dmr_call_t`, after `src_name`, with a one-line comment; update the
    `src_name` comment ("codeplug contact, else the DMR ID database's text cut short, else the talker alias's first
    word, "" if unknown").
  - `copy_call`: after `find_name` for the source, `out->src_alias = false`; then, under `CONFIG_DMR_TALKER_ALIAS`, when
    `out->src_name[0] == '\0'`, `out->src_alias = dmr_ta_callsign(c->alias, c->alias_complete, out->src_name,
    sizeof out->src_name)`. Don't put the alias name in the lookup cache (it belongs to this call, not the ID).
  - `ui_sim.c` `rx_start`: when `contact_name(src, false)` is "", apply `dmr_ta_callsign(alias, true, ...)` to
    `view.dmr.call.src_name` and set `src_alias` (the simulator's alias is whole).
  - `ui_app.c`: copy `src_alias` into `r.name_alias` (Recent, near 447); `saved` is false when the name came from the
    alias (near 419, 607 and 2313; at 2313 a contact found by `ui_contact_name` still counts).
  - `draw_dmr_call`: leave the quoted alias line out when `strcmp(d->alias, d->call.src_name) == 0`.
- [ ] **Step 5: Run them.** Same command. Expected: both exit 0, no `FAIL`.
- [ ] **Step 6: Build the switch off.** `make BOARD=<a board with DMR> CONFIG_DMR_TALKER_ALIAS=n -j4 BUILD=build/t-ta`.
  Expected: builds, zero warnings. Then `rm -rf build/t-ta`.
- [ ] **Step 7: Commit:** "DMR: name a caller by their talker alias when nothing else does".

### Task 3: YSF callers without the voice mode on Home and the dual watch

**Files:**
- Modify: `core/ui/ui_screens.h`, `core/ui/ui_screens.c` (`air_call_line`'s YSF branch, `draw_last_heard_ysf`),
  `core/ui/ui_dual.c` (`caller_ysf`)
- Test: `tests/host/uiFlowTest.c`

**Interfaces:**
- Produces: `void sb_ysf_callsign(sbuf_t *b, uint8_t sub, const char *call);` (under `CONFIG_YSF`): the callsign alone
  ("?" while unknown), or "DATA: " and the callsign for `RADIO_YSF_SUB_DATA`. `sb_ysf_caller` stays, for the Heard list.

- [ ] **Step 1: Change the expectations** in `flows[]`:
  - "YSF home: a call": `"screen=home shows=N1ABC hides=DN: hides=DG-ID_12"`.
  - "YSF home: a VW call": `"screen=home shows=N1ABC hides=VW:"`.
  - "H YSF idle: the last call was VW": `"screen=home shows=N1ABC hides=VW:"`.
  - Add after it: `{ "H YSF idle: the last call heard, no mode", "dlmode:ysf ysfrx:N1ABC,12 ysfend", "", "screen=home shows=N1ABC hides=DN:", 0, false },`.
  - Keep "YSF home: a room data transmission" (`shows=DATA:_N0RPT`) and every `R` (Recent) flow as they are.
  - In `ysf_dual_flows`, every expectation of `DN:_` or `VW:_` on a pane becomes `shows=<callsign> hides=DN:` (or
    `VW:`).
- [ ] **Step 2: Run.** `make -C tests/host -j4 uiFlowTest && tests/host/uiFlowTest`. Expected: FAIL on the changed
  flows.
- [ ] **Step 3: Implement `sb_ysf_callsign`** next to `sb_ysf_caller`, and use it in `air_call_line`,
  `draw_last_heard_ysf` and `caller_ysf` (its alternatives become "N1ABC 12km" | "N1ABC"; update its comment).
- [ ] **Step 4: Run.** Same command. Expected: exit 0, no `FAIL`.
- [ ] **Step 5: Build the switch off.** `make BOARD=<a board with YSF> CONFIG_YSF=n -j4 BUILD=build/t-ysf`. Expected: clean.
  `rm -rf build/t-ysf`.
- [ ] **Step 6: Commit:** "YSF: Home and the dual watch show the caller without DN or VW".

### Task 4: P25 and NXDN keep the caller's ID

**Files:**
- Modify: `core/ui/ui_screens.c` (`air_call_line`, the part after the YSF branch)
- Test: `tests/host/uiFlowTest.c`

**Interfaces:** none new.

- [ ] **Step 1: Change and add flows:**
  - "P25 home: a unit call" becomes `"shows=ID_3101234"`.
  - Add: `{ "P25 home: a long call keeps the caller", "dlmode:p25", "p25rx:3101234,31655555", "screen=home shows=ID_3101234", 0, false },`.
- [ ] **Step 2: Run.** `make -C tests/host -j4 uiFlowTest && tests/host/uiFlowTest`. Expected: FAIL on a geometry
  where the full line is too wide (128x64 at least).
- [ ] **Step 3: Implement the order.** Replace the `with_id` loop:

```
line = [ENC ] + (src ? "ID <src> → " : "") + ("Private to " | "TG ") + <dst>
if line too wide and src != 0:
	line = [ENC ] + "ID <src>"
gfx_text_fit(line), as today
```
  Update the comment above it ("Too wide: the caller stays, the destination goes").
- [ ] **Step 4: Run.** Same command. Expected: exit 0, no `FAIL`.
- [ ] **Step 5: Commit:** "P25, NXDN: the caller's ID stays when the line is too wide".

### Task 5: The caller in the talk line's font

**Files:**
- Modify: `core/ui/ui_screens.c` (`draw_activity`'s RS_RX case, `draw_last_heard`, `draw_last_heard_ysf`)
- Test: `tests/host/uiFlowTest.c`

**Interfaces:** none new.

- [ ] **Step 1: Write the failing check** `caller_font_checks()` in `uiFlowTest.c`, called from `main` next to
  `meter_checks()`. For every geometry in `sim_geoms` (mono included), `sim_reset`, run each case, then:

```c
static const struct { const char *script, *text; bool idle; } cases[] = {
	{ "dlmode:ysf ysfrx:QE0CGR,0", "QE0CGR", false },
	{ "dlmode:ysf ysfrx:QE0CGR,0 ysfend", "QE0CGR", true },
	{ "call:9991234,91,g wait:11000", "Q1ABC Joe", true },
	{ "dlmode:p25 p25rx:3101234,7", "ID 3101234 " GLYPH_ARROW " TG 7", false },
};
// after sim_run(cases[i].script):
const ui_layout_t *L = &ui_layout;
bool big = cases[i].idle ? L->activity_h >= L->medium->h + L->small->h : L->activity_h >= 2 * L->medium->h;
int x, y, w, h;
if (!sim_text_bounds(cases[i].text, &x, &y, &w, &h)) {
	// only a one-line activity area may draw the caller cut or joined to other text
	if (L->activity_h >= L->medium->h + L->small->h) FAIL("caller not drawn")
	continue;
}
CHECK(h == (big ? L->medium->h : L->small->h));
CHECK(sim_layout_issues(issues, SIM_LAYOUT_MAX) == 0);
```
  Report a failure with the case, the geometry and the height found, as `meter_checks` does. Count the geometries
  checked with the big font and `FAIL` if that count is 0 (the check must not pass by skipping everything).
  Add the flow: `{ "YSF home: a long callsign with its distance", "dlmode:ysf", "ysfrx:N1ABCDEFGH,0 ysfgps:12300,45", "screen=home shows=N1ABCDEFGH", 0, false },`.
- [ ] **Step 2: Run.** `make -C tests/host -j4 uiFlowTest && tests/host/uiFlowTest`. Expected: FAIL on 160x128 and
  240x320i10x5 (the caller is in the small font today).
- [ ] **Step 3: Implement.**
  - RS_RX: `air_call_line(&ac, <medium by the live rule, else sm>, y2)`; check that `y2` puts it under the meter line
    in both fonts.
  - `draw_last_heard` and `draw_last_heard_ysf`: the two-line branch's condition becomes the last heard rule; the
    caller in `medium` (with `ysf_range` in the same font), the second line at `y + medium->h`. The one-line branch is
    unchanged.
- [ ] **Step 4: Run.** Same command. Expected: exit 0, no `FAIL`.
- [ ] **Step 5: Audits.** `make -C tests/host -j4 uiSim && cd tests/host && ./uiSim --layout && ./uiSim --ellipsis`.
  Expected: no new issue against `main` (run both on `main`'s build too if anything is reported).
- [ ] **Step 6: Commit:** "Home: the caller in the talk line's font where it fits".

### Task 6: Docs, gallery, sizes, CI

**Files:**
- Modify: `docs/spec/ui.md` (Home's activity area; the DMR call screen), `docs/spec/ysf.md` (the caller text), the DMR
  spec section that describes talker alias display (find it with `grep -rn "talker alias" docs/spec`), user docs that
  show "DN: N1ABC" on Home or the dual watch (`grep -rln "DN: " docs/user`; `07-channels-zones-vfo.md` and
  `12-scan.md` have hits), the user doc for the DMR call screen, `CHANGELOG.md` (`## Unreleased`).
- Modify: `docs/ux/screens/**` (regenerated PNGs).

- [ ] **Step 1: Docs.** Update each place to the new behavior: Home and dual watch callers without DN/VW, the
  Heard list unchanged; the bigger caller line and when it applies; P25/NXDN keep the ID; the alias name and when it
  shows. `docs/spec/radio-features.md` and `docs/spec/qdmr-yaml.md` also match "DN: ": change them only if they show
  Home or the dual watch. User text follows AGENTS.md's rules for text a user reads.
- [ ] **Step 2: CHANGELOG** entry under `## Unreleased`, in the file's style, naming the four changes; the PR number
  goes in when the PR opens.
- [ ] **Step 3: Gallery.** `make -C tests/host ui-gallery`, then `git status --short docs/ux/screens`. Expected: only
  PNGs of Home with a P25/NXDN/YSF caller or a last heard caller, the dual watch with a YSF caller, and the DMR call
  screen. Commit those; investigate anything else before committing.
- [ ] **Step 4: Checks.** `python3 tools/check_doc_links.py && python3 tools/check_generic.py`. Expected: both pass.
- [ ] **Step 5: Sizes.** build the fork's two radios (the 160 px one into `build/t-caller-a`, the 240x320 one into
  `build/t-caller-b`); compare the FLASH lines with `main`'s (the 160 px radio on main:
  726,372 B text). Expected: growth under 1 KB each; write both numbers into the PR description. `rm -rf build/t-caller-*`.
- [ ] **Step 6: Commit** docs, CHANGELOG and PNGs: "Docs and gallery: the bigger caller".
- [ ] **Step 7: CI.** `PATH=~/.venvs/rfoundry/bin:$PATH JOBS=4 tools/ci.sh --quick --board <the fork's two radios>`. Expected: ends
  with "all checks passed". Then `rm -rf build/ci`.
