<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 The Bourne Again RadioFoundry Authors -->

# Dual watch with up to five slots: design

Status: approved by the owner, 2026-12-06 (the list Home layout below on 2026-12-06). Size: a project.

## Intent

The owner uses PMG (Primary Memory Group) on two Yaesu radios. Up to five channels are watched for activity. One
screen shows all five, each with its own signal bars, so traffic is easy to see. The owner can move between the five
easily, and PTT transmits on the one in use. When a channel gets traffic, the radio jumps to it, so a reply is one PTT
press. The owner wants the same on this fork's two radios (a 240x320 one and a 160x128 one): "essentially making Dual Watch a 5-slot".

It is designed from the owner's description of how the feature behaves in use. No other firmware's code or
documentation beyond that description was read (clean room).

## What exists

Dual watch (`docs/ux/dual-watch.md`, `docs/spec/radio-features.md` 2.1) already does this for two channels, A and B:

- Each is any channel of any zone, or a VFO (two VFOs exist, one per channel).
- One receiver alternates between them with the scan's timing and holds on a call (FM squelch, a DMR call).
- After a call, the wait (`dual_delay_ms`) keeps the receiver on that channel for a reply, with short looks at the
  other. A signal found there sets its bit in `dual_busy` (Busy on screen) and is played when the wait ends.
- Each channel keeps its changes for now (power, squelch, tones, talk target and the like, `dual_keep[]`) over each hop.
- PTT talks on the selected channel. With Settings > Talk > Dual watch talk back on, PTT moves to the channel that just
  had a call for 10 s, then goes back.
- The last B and the on/off state survive power off (`settings_t.dual_b`, `dual_state`).

Two is assumed throughout: `radio_dual_ref_t ref[2]` in the API, `dual[2]` and `dual_keep[2]` in the radio core,
`dual_sel` 0/1, two bits of `dual_busy`, the A/B panes in `core/ui/ui_dual.c`, the debug link's `select a|b`.

## Goals

- Dual watch takes 2 to 5 slots. Two slots behave, look and take keys exactly as today.
- With 3 to 5 slots, Home is a list of the slots, each with its signal bars and its state, readable at a glance.
- One key moves PTT to the next slot. PTT transmits on the selected slot.
- Talk back follows traffic on any slot, and returns to the slot selected before the jump.
- The slots survive power off, as the last B does now.
- Both of the fork's radios, and every board that builds dual watch (generic code).

## Non-goals

- More than five slots, or more than one group.
- Groups defined in the codeplug or by a CPS. Slots are set on the radio.
- Hearing more than two slots at once on a radio with a second receiver (below).
- A priority slot visited more often than the others.

## Anti-goals

- Any change to two-slot dual watch: its screens, keys, press budgets (dual-watch.md 6) and flows stay as they are.
- A transmission on a slot the user didn't expect. The PTT slot must always be obvious on screen.
- A separate copy of dual watch's logic (AGENTS.md: one way to do a thing).

## Approaches

| Approach | Trade-off | Chosen |
|---|---|---|
| A. Grow dual watch itself to 2-5 slots | One code path: DMR call detection, Busy looks, talk back and per-slot changes come along. Cheapest in flash (estimate 4-6 KB). Our changes sit inside upstream's dual watch code, so syncs that touch it have conflicts to resolve by hand (upstream changed `ui_dual.c` 9 times in November) | **Yes** (owner) |
| B. A separate fork-owned "watch 5" mode beside dual watch | Upstream's code untouched, easy syncs. A second copy of most of dual watch, about 8-12 KB, which may not fit the 160x128 radio beside the screensaver; upstream's dual watch fixes don't reach it | No |
| C. Keep dual watch at two and cycle B through slots 2-5 from the UI | Cheap, but the hop timing would be guessed by the UI, and a call on a slot not in the pair at the time is missed | No |

## Behavior

Decided by the owner:

- **Start and stop** as dual watch: `*` `7`, hold SK2, Back twice. Slot 1 is the channel the radio is on. The radio
  remembers the slots over power off.
- **Rotate.** The key that switches A and B today (SK2 press, Left / Right on the 240x320 radio, the A/B key, `#` `1`) moves
  PTT to the next slot (Left: the previous one).
- **Up / Down** and the knob change the selected slot's channel, as they change A or B now. That is also how a slot is
  filled.
- **Traffic.** The receiver holds on a slot with a call and plays it.
- **Talk back** (the existing setting): when a call ends on a slot that isn't selected, that slot becomes the selected
  one, so PTT answers there. **10 s after the last call or reply there, the selection returns to the slot that was
  selected before the jump** (owner, 2026-12-06).

Proposed (the builder's or the author's call, for the owner to check):

- **Order.** The receiver visits the slots in turn, 1 to N, each the same (round robin), with dual watch's stop timing.
  No priority: the owner wants activity on every slot visible. On FM a pass over five takes about 1 s; a DMR slot
  with a signal can take up to 1.5 s to identify its call, so a DMR call can be joined a second or two late.
- **The wait after a call** stays on that slot for `dual_delay_ms` and looks at the other slots in turn, one per
  look, as it looks at the other channel today. Each look sets or clears that slot's Busy bit.
- **Talk back edges** follow today's two-slot rules in `ui_dual.c` (`talk_back`, `talk_back_poll`, `TALK_BACK_MS`),
  reading "the other channel" as "the slot selected before the jump":
  - The 10 s start and restart as they do today (each call or reply there).
  - A call ending on a third slot during talk back moves the selection there; the slot to return to stays the one
    selected before the first jump.
  - Any rotate key (SK2, A/B, Left or Right, `#` `1`) during talk back returns at once to that slot and ends talk
    back, as A/B does today.
  - Anything else the user does to the selection or the selected slot's channel during talk back (Up / Down, a
    channel picked that is another slot, a select over the debug link) ends talk back where the user put it, without
    the return.
  - If the slot to return to is removed or dropped, talk back ends and the selection stays where it is.
- **Adding and removing slots.** In the `#` actions: Add slot (the next channel of the selected slot's zone that isn't
  already a slot, as B is chosen the first time; it becomes selected so Up / Down can change it) and Remove slot (the
  selected one; not offered at two slots, where Stop is the way out). The exact numbering of the `#` menu is left to
  the builder, with two slots keeping today's items and numbers.
- **A slot can't repeat another's channel**, as A can't be B today. At most two slots are VFOs, one per VFO.
- **The status strip** shows the slot count with three or more ("W3" .. "W5"; "DUAL" stays for two). Decided at the
  final review: "W3" .. "W5" stay untranslated, like the PTT, TX and MON chips (a letter and a digit, short in every
  language).
- **Slot order is fixed** with three or more slots. Rows never move on screen; rotating, a talk back jump or a
  stop moves only the PTT mark. Slots visit, list and number in that order (`select 1..5` names a row). Remove slot
  closes the gap. Two slots keep today's A/B rules (B becomes A at a stop with B selected).
- **The selected slot follows the radio's channel.** Up / Down change it while the watch runs, and outside the watch
  the radio's channel is the selected slot's. So a stop with slot 3 selected leaves the radio on slot 3's channel, and
  a later start puts the radio's channel back in slot 3 (the channel may have changed meanwhile). If the radio's
  channel is another slot's, that slot becomes the selected one instead. The first start of all: slot 1 is the
  radio's channel and slot 2 the next channel of the zone, as B today.
- **A slot that can't be watched any more** (a codeplug write removed its channel): with three or more slots, that
  slot is dropped, with a toast naming it; slots are found again by channel number first, as B is today. Down to two
  slots, today's rules apply. Two slots keep today's rules exactly (the radio's channel replaces a gone channel, or
  the watch stops with today's message).

## Home with three to five slots

One row per slot, in slot order. Each row: the slot number, its name, its frequency (FM) or talk target (digital),
its signal bars, and its state. The selected slot is marked as clearly as PTT is today (filled number, arrow or
reverse video). Under the rows, as room allows: the state line and the last calls, as the two-slot Home has.

| State | Shown |
|---|---|
| Selected | the PTT mark |
| Receiving (the receiver holds here, a call plays) | RX, green |
| Busy (found during the wait, not played yet) | Busy, green |
| Heard recently | "Heard 7s ago" where it fits, as dual watch shows it |
| Transmitting | TX, red |

A sketch on the 160x128 class:

```
 W5                 12:41
>KC0RPT   146.940 ▮▮▮▮▮░ RX
 SIMPLEX  146.520 ░░░░░░
 TG3129   DMR     ▮▮░░░░ Busy
 W0RPT    147.090 ░░░░░░
 VFO      446.000 ░░░░░░
```

- **Bars** show the last strength read on that slot at its last visit or look, past the settle. Each slot keeps its
  own floor (the lowest reading of a visit, rising 1 dB a visit while the readings stay higher and the visit heard
  nothing: traffic doesn't raise it, owner 2026-12-08 after the readings; a visit while a slot on another frequency heard
  something at its last visit leaves it, and one visit lowers it 3 dB at most, since a strong signal cuts the gain on the other slots:
  owner 2026-12-09 after the second radio's readings), and the bars count
  from it in 6 dB steps, so an empty channel reads empty and not as an uncalibrated noise floor (gotchas 17.3, 17.4).
  Ruling at planning: the scan's own floor ring is fed only on digital stops and mixes every channel's band, so it
  can't serve an FM slot or a VHF slot beside a UHF one.
  A DMR slot shows its bars while its call is being identified, and a slot found Busy on a look shows that look's
  reading. A slot not visited for more than a pass and a wait shows empty bars. The radio core publishes each slot's
  last reading and its time in the view.
- **The bars are checked on both radios first.** The plan's first task reads each slot's strength over the debug
  link on both of the fork's radios, empty and with a signal, FM and DMR. If the readings don't tell a signal from an
  empty channel on a radio, its rows show the states only (RX, Busy, Heard) and the owner is told before the screen
  is built.
- **Per display class**, as dual-watch.md 3.2 does for two: 240x320 has room for two lines per slot and the
  last calls; 160x128 and 160x120i5 one line per slot and one line under; 128x64 one line per slot in the small font
  and nothing under. The layout never uses a smaller font for a row than the normal Home uses for it, except on 128x64
  where five rows need the small font.
- **Mockups** of the two classes with a fork radio (240x320, 160x128) are drawn with this repository's fonts into the
  owner's `BARF-previews/watch-slots`. The owner approves them before the screen is built: the plan puts the radio
  core, storage and debug link first and the list Home last, and holds there for the approval. The other classes
  follow the same rules without mockups, and their gallery screens are reviewed with the PR.

### Approved layout (owner, 2026-12-06)

Drawn from mockups in the Dark and Night (green) themes, with this repository's fonts; the owner chose variant A on
160x128 and approved the rest as drawn.

- **Status strip:** "W3".."W5" in the chip where "DUAL" is today.
- **240x320:** two lines a slot, 44 px each with a 1 px divider. A 40 px tag box at the left holds the slot number;
  the selected slot's box is filled, with an arrow under the number (red while TX, green while RX, a green outline
  while Busy). Line 1 in the 12x24 font: the name, and the TX pill at the right while transmitting. Line 2 in 8x16:
  the frequency or talk target (the caller while a call plays), six bars, and the state at the right (RX pill, Busy,
  "7s ago" on every slot heard and "back 8s" in amber). Under the rows in 8x16: the state line (Receiving on 1,
  TALKING on 2 with the timer, Talk back on 3 / back to 1 in 8s), then the last calls, up to four lines in all. The
  12x24 name font is used at every count (three slots would fit 16x32, but rows would then differ between W3 and W5).
- **160x128 (variant A):** one 16 px row a slot. The arrow, the number in a box and the name (10 characters) in
  8x16, six bars 2 px wide, the state in 6x12 at the right. One line under in 6x12: the selected slot's talk target
  and frequency while idle, else the state line ("Talk back on 3, 1 in 8s"). With three or four slots the last calls
  fit under it too; with five, the last call takes that one line once there is one.
- **Owner, 2026-12-08, after using it:** no PTT pill (the filled box and the arrow already mark where PTT goes, and the
  pill cramped the selected slot's row while it received); "7s ago" on every slot a call was heard on, not only the
  last one's; with five slots on 160x128, the last call in the line under the rows. Also a setting, Settings > Talk >
  Up/Down selects slot (off by default): on, a short Up / Down press selects the slot above or below and a held one
  still steps the channel (settings byte 426 `watch_flags`).
- **Talk back:** the hint reads "# 1 back to 1"; on 240x320 the slot to return to shows "back 8s".
- **Night (green):** the selected slot and TX use the theme's brightest green, as the theme maps them; the arrow and
  the words TX and RX tell them apart.
- 160x120i5 follows 160x128; 128x64 uses one line a slot in the small font and nothing under. Their gallery screens
  are reviewed with the PR.

## Radio with a second receiver

`ui_svc_receivers()` > 1 (dual-watch.md 3.1): with two slots, nothing changes. With three or more, the radio
alternates its first receiver over all the slots, as a one-receiver radio does, and the second receiver is not used.
The fork's radios have one receiver; this is the simplest rule that keeps such radios correct. Using the second
receiver for the slots not selected is left for later.

## Storage

One rule: **the stored list is all the slots in slot order, and the selection is an index into it.**

- Settings byte 415 (now `fork_reserved[0]`, fork-owned, FORK.md): bits 0-2 the slot count (0 means none stored: two
  slots, read from `dual_b` and `dual_state` as today), bits 3-5 the selected slot's index.
- Appended after it: five `uint16_t`, the slots in order, in `dual_b`'s encoding (a channel number 1..1024, or a VFO).
  `settings_t` grows by 10 bytes, still inside page 1.
- The radio's channel at power on is the selected slot's, as today.
- `dual_b` and `dual_state` keep being written for upstream firmware as a two-slot watch of the selected slot and
  the slot after it (`SETTINGS_DUAL_B_SEL` clear). Upstream firmware reading a record this fork wrote starts a plain
  dual watch of those two; this fork reads the list when byte 415 has a count.
- With two slots the list is written too, so a later third slot keeps the first two in place.
- FORK.md's table of fork-owned numbers gets the new bytes, and they move with `theme_x` when upstream appends a field.

## Interfaces that change

| Where | Today | With slots |
|---|---|---|
| `radio_req_dual`, `radio_get_dual` (`radio.h`) | `ref[2]`, `sel` 0/1 | up to 5 refs and a count, `sel` 0..4 |
| `radio_sm.h` | `dual[2]`, `dual_keep[2]` | sized by a define: 5 with the switch on, 2 off |
| View | `dual_sel` 0/1, `dual_busy` bits 0-1 | `dual_sel` 0..4, `dual_busy` bits 0-4, a slot count, each slot's last strength and its time |
| Debug link | `radio scan dual POS`, `radio scan select a\|b` | also a slot list, and `select 1..5` (`a`/`b` stay) |
| UI | the A/B panes in `ui_dual.c` | the list Home beside them; the panes stay for two slots |

## Build switch and size

- `CONFIG_WATCH_SLOTS`, needs `CONFIG_DUAL_WATCH`, on by default in this fork (`config/features.mk`,
  `core/config.h`). Off: dual watch is exactly upstream's, the arrays sized for two.
- Estimate 4-6 KB of flash. The 160x128 radio has about 23 KB free with the screensaver. Measure it and add its row to the
  feature matrix.
- That radio's maximal CI build (every switch on) has almost no room. If it doesn't fit, that build leaves one more
  switch out (`MAXIMAL_SKIP`). The images people flash are unchanged by that.
- RAM: three more `radio_dual_keep_t` and refs. Measure it.

## Constraints

- Generic: core and UI code only; no radio's name or define. The screen follows the display class.
- Protocol and UI behavior code stays free of RTOS calls, so the host tests run it.
- Fork code stays in its own files where it can. Upstream's dual watch files get the changes this approach needs;
  each is listed in FORK.md so syncs know where to look.
- Every new string in every catalog (`core/ui/lang/*.po`, `site/i18n/*.json` where the site shows it).
- Upstream's open dual watch work (#1509 broadcast with a second receiver, #1263 clipping after PTT, #1057 B in A's
  zone) touches the same code: a sync that brings any of them in is resolved against this.

## Tests

- **Radio core** (`radioCoreTest`): 3-5 slot rotation and holds; looks over the other slots in the wait and their Busy
  bits; talk back from slot 1 to slot 4 and back to slot 1 after 10 s; a jump during talk back keeps the first return
  slot; per-slot changes kept over hops; two VFO slots at most; a slot removed by a codeplug write; save and restore
  over power off, a record with byte 415 = 0 read as two slots, and `dual_b` written as the selected slot's next.
- **UI flows** (`uiFlowTest`): start with three, rotate, add and remove a slot, Up / Down on a slot, PTT on the
  selected slot, talk back return, power off and on. Every two-slot flow and press budget passes unchanged. A
  `uiFlowTestNoWatchSlots` variant with the switch off.
- **Gallery**: the list Home on every class, with RX, Busy and TX states.
- **Firmware**: the switch on and off, zero warnings, both radios.
- **HIL** (opt-in, radio only): set three slots over the debug link, check the rotation in the view (`scan=dual`,
  `dual_sel`), a key moves the selection. A `tests/hil/features.toml` entry.

## Docs

`docs/ux/dual-watch.md` (a section for three or more slots, its press budgets and the decisions above),
`docs/spec/radio-features.md` 2.1, `docs/spec/settings-store.md`, `docs/user/12-scan.md`, `docs/build-config.md`,
the feature matrix, FORK.md's fork-owned numbers and upstream files touched, and a CHANGELOG entry.

## Left to the builder

The define and type names, the exact `#` menu numbering (two slots unchanged), the status strip text, how the view
packs each slot's strength and age, the debug link's command spelling, and the row layout within each class once the
owner has approved the mockups.
