<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 The RadioFoundry Authors -->
# YSF on the handhelds, from upstream's open pull request: design

Draft for the owner's approval (2026-12-11), after a builder check. The owner chose the approach: "go with 1, YSF now".

## Intent

The owner's two handhelds are called B1 and B2 here, as in CLAUDE.local.md's Builds table (this file is generic,
tools/check_generic.py): B1 is the HR_C7000 radio with 880 KB of code space (radio 2 is one), B2 the Arm radio with 720
KB.

The owner's base and mobile radios are Yaesu System Fusion radios, and their WPSD hotspot stays in YSF mode. The
B1 and B2 should speak YSF too. Then every radio the owner has works through the same hotspot and rooms, and
the handhelds can talk directly to the Yaesus.

D-STAR is wanted as well, to try some rooms, and on B1 only. That is a separate, later step (Non-goals).

## Where YSF comes from

YSF isn't in upstream's `main` yet. It is in three open upstream pull requests, all MIT and written under the project's
clean-room rules:

| Upstream PR | What | State on 2026-12-11 |
|---|---|---|
| #999 | YSF basic: frame structure, DN voice, DG-IDs, data, Rooms | open, 59 commits behind upstream `main`, conflicts there |
| #1358 | YSF full set: VW voice, positions in DN calls, V/D mode 1 receive. Contains all of #999 | open, head `09a83ed57` |
| #1059 | Soft modem: CTCSS and DCS removal for YSF receive through repeaters | open; its branch is already in #1358's history, so it comes along |

Upstream's figures for #1358, with #1059's receive options (`CONFIG_AIR_RX_ADAPT`, on with YSF when `CONFIG_SUBTONE`
is on): YSF costs 28,076 B of flash on B1 and 25,712 B on another Arm radio, like B2. #999 alone costs about 3.4 KB of RAM on B1. #999 says it was tested on the air on a B1 and on
boards of B2's model, direct and through a hotspot.

Two GPL repositories are related and must never be opened: `donttellmeimcute/DM32-nxdn-p25` (GPL-3.0) and
`lycanananas/RadioFoundryC4FM`, the proof of concept #999 says it rewrote under MIT.

## Goals

- Both radios receive and transmit YSF DN and VW, with DG-IDs, the callsign and the radio ID, and Rooms through a
  hotspot. This is everything #1358 does.
- Everything the fork already has keeps working. That includes YSF channels in the watch slots, satellite tracking,
  the GPS clock, the standby blink, the themes, the screensaver and Dim during receive.
- Both default images fit with 0 warnings. So do the builds `tools/ci.sh` makes for the two radios, and builds with
  `CONFIG_YSF=n`.

## Non-goals

- D-STAR (upstream #809). It comes after this, for B1 only, once upstream merges it or as a second fork step.
  #809 and #1358 conflict with each other in 60 files.
- Group Monitor, News, images, or any YSF behavior #1358 doesn't have.
- A sync with upstream's newer `main` (23 commits). That is its own sync PR (FORK.md).

## Anti-goals

- YSF code that drifts from #1358. When upstream merges YSF, the sync must be able to take upstream's version and drop
  the fork's. So the merge resolves conflicts and integrates with the fork, and doesn't redesign. A YSF bug found here
  gets a minimal fix, marked as fork-only in the CHANGELOG. Nothing is posted upstream (the owner's rule).
- Losing DMR, FM, or any fork feature on either radio.
- Any transmission in a test without `--allow-rf` and the owner present.

## Approaches (chosen in the conversation)

1. **Chosen: YSF now from #1358, D-STAR once upstream merges #809.** It gets the everyday mode now without the 60-file
   collision between the two pull requests. The cost is about 37 conflicted files now and some again at each sync until
   upstream merges YSF.
2. Both now. The same, plus resolving the YSF and D-STAR collision, which upstream will settle its own way later.
3. Wait for upstream for both. No merge work, but no date: #999 is stale upstream.

## Decided

- Branch `feat/ysf` from `main`, one pull request into the fork. Merge commits only (FORK.md). #1358's head `09a83ed57`
  is merged with `git merge`, so its commits and authors are kept. The merge message and the CHANGELOG name the PR
  numbers, the head commit and the authors.
- Conflicts resolve to "both": upstream's changes since #1358's base (`a8941a69`), the fork's changes, and YSF. The
  merge is three-way from `a8941a69`, so it brings only #1358's own changes. Upstream's later changes already in the
  fork stay, and the pull request's older copies of upstream files don't replace them.
- **#1358's board changes are taken as they are.** On B2, web control now follows `CONFIG_NET_HTTP_GZIP`, which is
  on, so it stays. The maximal build turns SNMP off and leaves Italian out.
- **B2 leaves out hotspot mode by default** (`CONFIG_HOTSPOT ?= n` in `boards/<B2>/config.mk`, with the
  reason). On main `95e25772` B2 has 3,832 B of flash and 2,260 B of RAM free. Leaving out hotspot mode frees
  35,240 B of flash and 6,888 B of RAM. Hotspot mode means the radio acting as a Pi-Star modem. The owner's WPSD has its
  own modem, so they don't use it. Leaving it out also drops `CONFIG_HOTSPOT_SPLIT` and nothing else. B1 keeps
  hotspot mode: it has about 113 KB of flash free.
- **B2's default image keeps every other feature it has today.** If it still doesn't fit, P25 trunking goes next
  (`CONFIG_P25_TRUNK=n`, 13,964 B), with its reason in `config.mk`. Any cut beyond that goes back to the owner first.
- **Settings:** #1358 adds only a bit (`SETTINGS_APRS2_YSF_GPS`, 0x80 in an existing byte) and no new settings bytes.
  So the fork block stays at 412-431, `sizeof(settings_t)` stays 432 and `SETTINGS_FORK_LAYOUT` stays 1.
  `tests/host/settingsTest.c`'s offset table must pass unchanged. If it doesn't, follow FORK.md (bump the layout).
- **Codeplugs:** #1358 adds a YSF channel kind and a YSF record, and leaves existing channels as they are. The owner's
  codeplugs keep working: the host codeplug tests pass, and after each flash a codeplug read matches the one before.
- **Shared numbers:** YSF takes the numbers upstream would give it, after upstream's last ones. The fork's own numbers
  move after YSF's, as FORK.md's table says to do at a sync. That covers debug link view sections (YSF adds `ysf`,
  `ysf_rx` and `ysf_rooms`; the fork has `leds` 42 and `watch` 43), RADIO ops (YSF adds `DL_OP_YSF` 44) and `UI_SET`
  ids. None of these numbers is stored on the radio, so moving them loses no setting. FORK.md's table,
  `VIEW_SECTIONS` in `tools/rfoundry_debug.py` and `PINNED` in `tests/hil/test_view_sections.py` are updated to match.
- **The callsign** YSF sends comes from the codeplug's YSF record, and the radio ID from the MCU's unique ID. Without a
  callsign, PTT is refused. The owner's codeplugs get the YSF record and YSF channels after the flash (Rollout).
- **FORK.md** gets a section for upstream pull requests the fork carries. It names #1358 at `09a83ed57` and says what to
  do at each sync: resolve against upstream until upstream merges YSF, then take upstream's version.

## Testing

- Host: the full `make -C tests/host`, including #1358's YSF tests, the UI flows and the fork's own tests.
- Firmware: `tools/ci.sh --quick --board <B1>,<B2> --steps firmware`, both radios with `CONFIG_YSF=n`, and each
  other switch the merge touched built off. Zero warnings and the stack check.
- `tools/i18n.py --check`, `tools/check_doc_links.py`, `tools/check_generic.py`, `tools/boards.py docs`.
- On the air, with the owner, after they say to flash:
  1. Each handheld to the Yaesu base or mobile, direct in DN, both directions. Each side shows the other's callsign.
  2. VW: the Yaesu set to VW, then received on each handheld; a handheld's VW received on the Yaesu.
  3. Through WPSD in YSF mode: key up and see the callsign and BER on the WPSD dashboard, hear the room, and change
     rooms from the radio.
  4. Dual watch with a YSF slot and a DMR or FM slot.
  5. Not broken: DMR receive on K0NXA, FM receive, and the fork's features from the Goals.
- `tests/hil/test_ysf.py` needs the SDR bench's 4FSK receiver. Run it only if that bench is set up. The WPSD dashboard's
  BER reading stands in for it.

## Rollout (each step only when the owner says, with the button sequence first)

1. Back up each radio. Flash B1 (radio 2) and B2 with the merged build.
2. Add the YSF record (callsign KF0ZYR) and a YSF channel on the hotspot's frequency to each codeplug, with the Codeplug
   Editor scripts. Then read before, write, verify, read after.
3. Run the on-air checks above. Record them in each radio's `NOTES.md` under `~/Dropbox/HAM`.

## Left to the builder

- How each conflict is resolved, within the rules above.
- Where the fork's numbers land, following the rule above.
- What B2's and B1's maximal builds leave out to fit, measured, with the reason in each board's
  `config.mk` and FORK.md. Upstream's #1358 leaves SNMP out of some of them.
- Whether the user docs need a fork note on B2 without hotspot mode. The feature matrix shows it once
  `tools/boards.py docs` runs, and generic docs never name a radio.
