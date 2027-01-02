<!-- SPDX-License-Identifier: MIT -->
# Dual watch

Design for dual watch on Home ([#96](https://github.com/radiofoundry/radiofoundry/issues/96)). Built with
`CONFIG_DUAL_WATCH` (on with `CONFIG_SCAN`; [build-config.md](../build-config.md)). Code: `core/ui/ui_dual.c` (behavior and
its screens), `ui_draw_home_dual` in `core/ui/ui_screens.c` (Home), `ui_svc_dual` (the radio).

## 1. What it is

The radio listens on two channels, **A** and **B**, and you talk on one of them. Each can be any channel of any zone,
or the VFO: dual watch is two frequencies, not the two timeslots of one DMR frequency.

- **A** is the channel you were on when dual watch started. **B** starts as the next channel of A's zone that
  can be watched (else the first one of a later zone, else the VFO). Change either the way you change the channel on
  Home: select it, then Up / Down, digits, Find, Zones or the VFO key; or **#** **2** / **3**.
- One of them is **selected**. PTT transmits on it, and the dual watch keeps going after the transmission. Up / Down,
  the knob, digits, Quick settings, the talk target and the menus act on it, as they act on the one channel of the
  normal Home, even while the receiver is on the other channel. A quick setting changed on the selected channel keeps
  the watch on.
- Each channel keeps its changes for now (power, squelch, width, tones, timeslot, color code, talk target, hear all)
  while the receiver goes back and forth. A changed channel loses its changes when it is replaced or the watch stops.
- **Only the user stops it** (section 5).
- A radio with one receiver (every radio today) alternates between A and B, so a call on one can be missed while it
  is on the other. Home doesn't say so: the mode in the strip implies it, and the user guide has the caveat. A radio
  with two receivers (`ui_svc_receivers()` > 1, `ui_svc_dual_rx(pane)`) hears both at once (section 3.1). No radio
  reports two yet. The AT-D578UV, which has two receiver chips ([hardware-anytone.md](../spec/hardware-anytone.md)),
  would be the first.
- What the radio core does with the pair (any zone or the VFO, PTT, retunes) is in
  [radio-features.md 2.1](../spec/radio-features.md#21-dual-watch). The UI refuses only a channel the radio can't
  read, a trunked channel, or the same channel twice: "Can't watch that channel: pick another". A last B that has become
  one of these doesn't block the start: the default B takes its place.

## 2. Turning it on and off

| How | Does |
|---|---|
| **\***, **7** (Quick tile **Dual watch**) | On with the last B (2 presses), or with the default B (section 1) the first time and when the last B can't be watched; off while it runs. The tile says On or Off |
| Hold **SK2** (every radio with an SK2; the DB25-D PRO's tone key) | The same: on with the last B / off |
| **A/B** key (DM-1801 Pro's A/B key and the DM-1701's SK2 on a press; a side key function elsewhere) | On: selects the other channel. Off: "Turn on dual watch first" ("Dual watch is off" where that doesn't fit); it never starts it |
| **Dual watch** key (DM-1801 Pro's A/B key held; a side key function elsewhere) | On (last B, or the default B) / off |
| **Back** twice on Home (within 2 s) | Off, staying on the selected channel. Back first clears what it clears on the normal Home (VFO entry, a banner, the reply target, hear all, changes for now); then the first press says "Press Back again to stop dual watch" |
| Tools › Scan, the **Scan** key function | A zone scan (the band in the VFO) in its place: dual watch stops on the selected channel, then the scan starts |
| **#** **3** while it runs | Another B (**Change B**, the picker) |

A zone scan is in Tools › Scan only (and on a side key set to Scan): tile 7 and SK2 hold are dual watch.

<img src="screens/160x120i5/dual_pick.png" width="200" alt="B picker">
<img src="screens/160x120i5/dual_zones.png" width="200" alt="Zone for B">

The **B picker** (**#** **3**; **#** **2** for A) lists the channels of a zone, with their frequency and mode. The first row is the zone: OK on it
lists the VFO (with its frequency) and the zones; a zone goes back to the picker on that zone. The other pane's channel is shown dimmed with its letter ("A" when you pick B) and can't be picked. When the pane has a channel in this zone, it is focused and marked as the current one. Digits find a channel by number
or name, as in the zone's channel list.

## 3. Home

<img src="screens/240x320/home_dual.png" width="200" alt="Dual watch Home, 240x320">
<img src="screens/240x320/home_dual_rx_b.png" width="200" alt="A call on B">
<img src="screens/240x320/home_dual_tx.png" width="200" alt="Talking on A">
<img src="screens/240x320/home_dual_other_zone.png" width="200" alt="B in another zone">

Two panes of the same size, A over B: neither channel is second class. Each pane:

| Row | Shows |
|---|---|
| Tag | The letter in a box as tall as the pane; under the letter, an arrow (▶) on the selected pane only |
| 1 | Channel number and name (the VFO: its frequency); at the right, the PTT pill (selected pane) or TX |
| 2 | What PTT talks to (DMR: "TG 3100 USA"), or the frequency (FM); the VFO: "VFO" and its mode ("VFO FM", "VFO P25"). While a call comes in, the caller (without one: "FM signal", "AM signal", "P25 call", "NXDN call", "YSF call"), and the RX pill at the right |
| 3 | Frequency, timeslot and color code, or tone and width; P25: the NAC; NXDN: the RAN and rate; YSF: the DG-ID heard; in AM "Air Band AM" (where there is room) |
| 4 | The zone (where there is room: B may be in another zone than A). Where row 3 has room, the zone sits at its right instead |

On a display with no row 3, the NAC, RAN or DG-ID moves to the right of row 2 and gives up words first, never the
number ("RAN 1 9600", "RAN 1", "R1"; "NAC 293", "293"; "DG 05", "05").

While a frequency is typed for the selected VFO pane, row 1 shows the digits so far and blanks for the remaining places
in amber. The other pane keeps its frequency. Large text shows the same entry on the selected line. Back removes a
digit; OK or # tunes it.

<img src="screens/160x120i5/home_dual_vfo_entry.png" width="200" alt="Frequency entry on the selected B VFO pane">

**Which channel PTT uses** (asked for: "easy to tell which one transmits"): the selected pane's tag is filled and has
the arrow, and its row 1 always has the **PTT** pill. The other pane has neither. While transmitting, the tag and pill
turn red and say **TX**, and the line under the panes says "TALKING on A" with the time.

**Where a call is coming in**: that pane's tag and text turn green, row 2 names the caller with an **RX** pill at its
right, and the line under the panes says "Receiving on B" with the meter. On the selected pane the pane shows both
PTT (row 1) and RX (row 2). The other pane dims.

**Under the panes**: the state line (TALKING or Receiving) when there is one, then the last calls, newest first, each with its pane's letter: "B Joe
Smith TG 91 10s ago". Each pane says how long ago its own last call ended, "Heard 7s ago" (or "7s ago") at the right
of its first row where it fits whole: amber on the pane of the newest call, dim on the other. On displays without room
for the list (128x64) and no room in the first row, the newest call's pane says "7s ago" at the right of its second
row instead. A pane's age clears when its channel changes. For 10 s
after a call on the other channel, the hint row says "# 1 talk on B  Back stop"; during talk back (section 4.2) "# 1
back to A  Back stop"; otherwise "# options  Back stop".

**The wait after a call** (one receiver): when a call or signal ends, the receiver stays on that channel for the
reply, 1 s by default (**Settings › Talk › Dual watch delay**, 0.5-5 s). During the wait it takes short looks at the
other channel. A signal found there is not played and doesn't take the receiver away from the reply: that pane says
**Busy** in green at the right of its second row (its tag outline turns green where it isn't the selected one). When
the wait ends the watch goes on and the busy channel is heard. Without this, the other channel went unheard for the
whole wait, and with a conversation on one channel it was seldom checked at all.

<img src="screens/240x320/home_dual_busy.png" width="200" alt="Busy on A during the wait after a call on B">

The status strip shows **W2** (amber; **DUAL** in a build without `CONFIG_WATCH_SLOTS`) and the selected channel's mode (the radio's own mode alternates). The mode is the one the pane's channel is received in: AM for an FM channel or VFO in the air band on a radio that receives AM there ([airband-and-broadcast.md](../spec/airband-and-broadcast.md) 3), on the pane, in the strip and in the picker. It says RX while a call comes in on either pane. Every color comes with a word (P5).

**Large text** (Settings › Display): one line per channel, "A COUNTY DMR" / "B Metro DMR", as large as fits, the
selected one marked with an arrow at its left, green while a call comes in on it. The line receiving a call has its letter in a filled box.

### 3.1 Two receivers

With `ui_svc_receivers()` > 1, both panes can receive at once, each with its caller and RX pill. Under the panes there is
a line per receiving pane: "Receiving on A" with its meter, and "Receiving on B, muted" for the one that is not
heard; where there is room for one line only, "Receiving on A and B". The strip says RX. Gallery: `home_dual_two_rx`,
`home_dual_two_rx_large_text`. The simulator has `receivers:2`, `rxa:` / `rxb:` and the `rxaend` / `rxbend` tokens; uiFlowTest
checks a call on each, one ending (the other is then the one heard, and the ended call is listed), and talking on B.

<img src="screens/240x320/home_dual_two_rx.png" width="200" alt="Two receivers: a call on each">

### 3.2 Per display class

The layout picks the richest set of rows that fits, never a smaller font for a row than the normal Home uses for it,
and both names in one font (the largest both fit, never smaller than row 2; a longer name is shortened):

| Class | Rows per pane | Under the panes |
|---|---|---|
| 240x320, 240x320i10x5 (DM-32UV), 320x240 (GD-88) | name (medium or large), target (medium), details, zone | state and the last calls, as many as fit |
| 220x176 (GD-88, 220x176 panel) | name (medium or large), target (medium), details | one line |
| 160x128 | name, target (medium) | one line: the state, or the last call |
| 160x120i5 (DM-1701) | name, target (small) | one line |
| 128x64 (GD-77) | name, target (small) | none: the last call's age is in its pane |

Every screen in every class is in the gallery (`docs/ux/screens/*/home_dual*.png`, `dual_*.png`).

### 3.3 Caller ID size Large

With Settings › Display › Caller ID size set to Large, while the heard pane receives a call whose caller is known (a DMR
ID or name, a YSF voice call's callsign), the lines under the panes give way to the callsign: the pane's letter in a
small box, then the callsign in the channel name's font, or the medium font where that one doesn't fit
([ui.md](../spec/ui.md) 2.7). The newest call heard keeps one line at the bottom where there is room. Where no larger
font fits (the 160x128 class's single line) the usual lines stay. When the call ends the lines come back. Never while
transmitting or with Large text on. The slot list does the same under its rows, after the slot's number (section 8).
Gallery: `home_dual_big`, `home_watch4_big`.

## 4. Keys while it runs

| Key | Does |
|---|---|
| **PTT** | Transmits on the selected channel; dual watch goes on after |
| **Up / Down**, the knob | The selected channel moves through its zone (skipping the other one and trunked channels); on the VFO, a step. Nowhere to go: "Only one channel in this zone", or "No other channel here: A has it" |
| **Left / Right** (DM-1801 Pro, DM-32UV) | Zone keys, as without dual watch (below): both radios have an A/B key. A key map in use without an A/B action (Settings > Keys can move A/B off a side key, or onto one): selects A / B (a press) |
| **A/B** key | Selects the other channel |
| Zone keys (Next / Previous zone, the DM-1701's P1 / P2, Left / Right; Up / Down set to Zone in Settings › Keys) | The selected channel goes to the next / previous zone, on its first channel that isn't the other one or trunked ("A zone: Simplex"). A zone with no such channel is passed over. From the VFO: the zone the radio was last on. The knob still steps the channel |
| Up / Down set to Talk target (Settings › Keys) | On a selected DMR channel, the next talk target as on the single Home: its default talkgroup, then its listen list ("Talking to ..."). Nothing to step through, the VFO or another mode: the channel steps as above. The knob still steps the channel |
| Home zone key | The selected channel goes to the first zone, the same way |
| **Monitor** (held) | The receiver goes to the selected channel. Except on DMR, the watch waits while the key is held. On FM the squelch is open meanwhile; on P25, NXDN and YSF nothing else changes. On a DMR channel a press is digital monitor, as without dual watch |
| **#** | Dual watch actions: **1** Talk on B (or A), **2** Change A, **3** Change B, **4** Caller (the last caller and how long ago; OK opens their actions; dim until a call was heard), **5** Stop, stay on A (or B). Change A and B open the picker |
| **\*** | Quick settings of the selected channel |
| **VFO** key | The selected channel becomes its own VFO ("A: VFO"); again, back to the channel it was ("Back to channels"). Each channel has its own VFO: with the other channel on one, this one gets the second |
| Copy to VFO | The selected channel is copied into its own VFO, which becomes the selected channel. With the other channel on a VFO, the copy goes to the second; the other's frequency doesn't change |
| Find, Channels, Zones | A channel picked there becomes the selected channel; the other channel picked selects it. A zone picked there (Menu › Zones, a Find zone result) moves the selected channel to the zone's first channel that isn't the other one, as the zone keys do; a zone whose only channel is the other one leaves it where it is ("No other channel here: A has it"), and so does an empty zone ("Empty zone") |
| **Back**, twice | Stops, staying on the selected channel (section 2) |

<img src="screens/160x120i5/dual_actions.png" width="200" alt="Dual watch actions">

### 4.2 Talk back

**Settings › Talk › Dual watch talk back** (off by default). Off, a call on the other channel never moves PTT: "# 1
talk on B" is one press away. On, when a call ends on the other channel, that channel is selected ("Talk back on B")
so PTT answers there. The time starts over with each reply and each call there; 10 s after the last, the selection goes
back ("Talking on A"). **#** **1** or the A/B key go back at once and end it (Left / Right too on a board without an A/B key).

<img src="screens/240x320/home_dual_talk_back.png" width="200" alt="Talk back on B">

### 4.1 Per radio

SK2 held is Dual watch on every radio, and the DM-1801 Pro's A/B key is A/B (press) and Dual watch (hold). A press of SK2
is A/B on every radio (the DB25-D PRO's tone key too), so the pair is on one key; the talk target picker stays on
hold #. Every side key can take A/B or Dual watch in Settings › Keys (press or hold).

| Radio | Switch A / B | Start / stop |
|---|---|---|
| DM-1701 | **SK2** (a press), `#` **1** | `*` `7`, or hold SK2 |
| DM-1801 Pro | The **A/B** key | Hold **A/B**, `*` `7`, or hold SK2 (zones: Left / Right, or Zones) |
| DM-32UV | **SK2** (a press), `#` **1** (zones: Left / Right, printed P1 / P2) | `*` `7`, or hold SK2 |
| MD-380 | `#` **1**, or a side key set to A/B | `*` `7`, or hold SK2 |
| DB25-D PRO (no number keys) | A side key set to A/B | Hold the tone key, or a side key set to Dual watch |
| Radios planned (GD-77 family, MD-UV380, MD-9600) | Not decided: A/B on a side key or mic key | |

## 5. Rules

- Dual watch is a kind of scan to the radio: starting it stops a zone scan, and a zone scan (Tools › Scan, the Scan
  key) stops it.
- Only the user stops it: Back twice, `*` `7`, hold SK2, the Dual watch key, # 5, a zone scan, or a scan stop over the
  debug link (`rfoundry_debug.py radio scan stop`). Everything else keeps it going:

  | Event | Dual watch |
  |---|---|
  | A channel picked in Find, Channels or Zones, or set over the debug link | That channel becomes the selected one; the other channel picked selects it |
  | Dual watch started over the debug link (`radio scan dual POS`) | Home shows it and the same rules apply, as if started with `*` `7` ("Dual watch on"), also right after a scan stop over the debug link |
  | A or B selected over the debug link (`radio scan select a\|b`) | That one becomes the selected one ("Talking on B"), as with the A/B key: the debug link's channel, zone and frequency requests then change it |
  | Hotspot mode | Paused while it runs, then goes on |
  | A codeplug write | Goes on with the same channels, found again by number; a channel gone is replaced by the one the radio is on |
  | Power off and on | Starts again with the same A, B and selection |
  | A zone or band scan started over the debug link | Stops: "Dual watch off: scanning" |
  | A channel the radio can't watch any more | Stops and says where the radio is: "Dual watch off: on COUNTY DMR" |
- Quick settings, the talk target, hear all and Clear changes on the selected channel retune the receiver to it
  first, so they act on the right channel. Each channel's changes for now stay with it over each hop
  ([radio-features.md 2.1](../spec/radio-features.md#21-dual-watch)).
- A channel picked for A or B can't be the other one's.
- Stopped with B selected, the radio stays on B, which becomes A: the next start watches the same two channels, with
  the old A as B. A start on the last B's channel does the same.
- Changing A or B clears the calls listed for it (they were on the old channel).
- The last B is kept across power off (its channel number, or which VFO; settings-store.md 3), so `*` `7` starts with it
  at once. With the watch on at power off, the radio starts it again at power on, with the same selection. If its zone isn't known any more, the first zone holding that channel is used (A's zone first); a channel
  gone from the codeplug means the default B. The radio powers up on the selected channel, even when it was listening to
  the other one at the time.
- PTT is moved to the other channel by a call there only with talk back on (section 4.2), and only for its 10 s.

## 6. Press budgets (uiFlowTest)

| Task | Presses |
|---|---|
| Start with the last B (also after power off) | 2 (`* 7`), 1 (hold SK2) |
| Start, B the next channel (the first time) | 2 (`* 7`) |
| Start, then B by number | 6 (`* 7 # 3 5 OK`) |
| Start, B on the VFO | 5 (`* 7`, select B, VFO key) |
| Start, B in another zone | 5 (`* 7`, select B, next zone) |
| Talk on B | 1 (A/B key) or 2 (`# 1`) |
| Stop | 1 (hold SK2), 2 (Back Back, `* 7`) |
| Zone scan | 3 (Tools › Scan: `OK 6 1`; was 2 with `* 7`) |
| Talk back on | 11 (Settings › Talk) |

## 7. Decisions

Asked in this design's first round and decided by the owner (2026-10-21):

1. Tile 7 is Dual watch; a zone scan is in Tools › Scan only.
2. SK2 held is Dual watch (it was Scan).
3. A call on B keeps PTT on A by default; talk back (section 4.2) is a setting.
4. The last B is kept across power off.
5. The DM-1801 Pro's A/B key is A/B on a press and Dual watch on a hold (it was Next zone).
6. The SK2 press is A/B on every radio (it was Talk target, which is also hold #; owner, 2026-10-23). The A/B key with the watch off says
   "Turn on dual watch first" instead of starting it (owner, 2026-10-22).
7. The zone keys move the selected channel to another zone; they no longer end the watch (owner, 2026-10-22).
   Left / Right stay zone keys on a radio with an A/B key, which already switches A and B (#1434).
8. Nothing ends the watch but a deliberate stop, and power on resumes it (owner, 2026-10-22).
9. One Back doesn't stop it: two presses within 2 s do. A hold isn't used, since a long Back is Home from anywhere
   (owner, 2026-10-22).

## 8. Three to five slots

Built with `CONFIG_WATCH_SLOTS` (this fork; on with `CONFIG_DUAL_WATCH`). Dual watch takes up to five slots, numbered
1 to 5, and the receiver visits them in turn. Two slots behave, look and take keys as sections 1 to 6 say, with one
addition: `#` **6** Add slot. The rest of this section is for three to five.

### 8.1 What changes

- **Slots, not A and B.** Slot 1 is the channel the radio was on when the watch started. Each slot is any channel of
  any zone, or a VFO. A slot can't repeat another's channel. At most two slots are VFOs, one per VFO ("Both VFOs are in
  other slots" says no to a third). With both VFOs in other slots, Copy to VFO and Find's Tune VFO on the selected
  slot say the same and change nothing.
- **Order is fixed.** Rows never move: rotating, a talk back jump or a stop moves only the PTT mark. Remove slot closes
  the gap.
- **The selected slot follows the radio's channel.** Up / Down, the knob, digits and the picker change the selected
  slot, as they change A or B. Stopped with slot 3 selected, the radio stays on slot 3's channel. A later start puts the
  radio's channel in the selected slot, or selects the slot that already has it.
- **Power off.** The slots and the selection are kept ([settings-store.md](../spec/settings-store.md) 3). With the
  watch on at power off it starts again at power on.
- **One receiver.** The receiver goes through 1 to N with the scan's timing and holds on a call. A radio with a second
  receiver alternates its first one over all the slots, as one with a single receiver does; the second is not used.
  On FM a pass over five takes about 1 s; a DMR slot can need up to 1.5 s to identify a call, so a call can be joined
  a second or two late.
- **The wait after a call** works as in section 3, looking at the other slots in turn. Each one a look finds busy says
  **Busy**, and is played when the wait ends.
- **The status strip** says **W3**, **W4** or **W5**, as it says W2 with two slots.

### 8.2 Keys

| Key | Does |
|---|---|
| **A/B** key, **SK2** (press), **Right**, **#** **1** | The next slot (after 5, slot 1) |
| **Left** | The previous slot. With two slots Left and Right still select A and B |
| **Up / Down**, the knob | The selected slot's channel, as for A or B |
| **Up / Down** with Settings > Talk > Up/Down selects slot on | A short press selects the slot above or below, as Left / Right do (with two slots Up is A, Down is B). Held, they step the channel as above (or the zone or talk target, as Up/Down on Home says). The knob still steps the channel. Off by default: owner, 2026-12-08 |
| **PTT** | Transmits on the selected slot; the watch goes on |
| **#** | The actions below |

The **#** actions, with the number of slots shown in each row:

| Key | Two slots | Three to five |
|---|---|---|
| **1** | Talk on B (or A) | Next slot; during talk back, Back to slot N (the slot it returns to) |
| **2** | Change A | Change slot N (the picker, for the selected slot) |
| **3** | Change B | Remove slot N (the one before it is selected; after the first, the last) |
| **4** | Caller | Caller |
| **5** | Stop, stay on A (or B) | Stop, stay on slot N |
| **6** | Add slot | Add slot (dim at five) |

Add slot takes the next channel of the selected slot's zone that isn't a slot yet and can be watched (a trunked channel
is passed over), and selects it, so Up / Down can change it. At five slots, or with every channel of the zone already a
slot, it says so and does nothing. Remove slot at three slots leaves two, which then show the two-slot Home.

### 8.3 Home

One row per slot, in slot order: the number in a box, the name (a VFO slot: "VFO"), the talk target (digital) or the
frequency (FM), six bars and the state. The selected slot has a filled box and an arrow, so where PTT goes is never in
doubt; there is no PTT pill, which only took the name's room (owner, 2026-12-08). While transmitting, the box turns red
and the row says **TX**; while a call plays the row turns green with **RX**. **Busy** is green. Every slot a call was
heard on says how long ago its last call ended ("7s ago") in amber, as each pane does with two slots.

Each slot's bars are its last strength reading (past the settle) over its own floor, in 6 dB steps, so an empty channel
reads empty. A reading older than a pass plus the wait shows empty bars. The list redraws once a second.

| Class | Row | Under the rows |
|---|---|---|
| 240x320, 240x320i10x5 | Two lines (44 px): line 1 the name in the 12x24 font and, while transmitting, the TX pill; line 2 in 8x16 the caller, target or frequency, the bars and the state. A 40 px box holds the number and the arrow | State line (Receiving on N, TALKING on N with the time, Talk back on N and back to M in 8s), then the last calls, as many as fit (up to 10 are kept) |
| 160x128, 160x120i5 | One 16 px row: arrow, number box, name (10 letters), six 2 px bars, state in the small font | The state line, or the selected slot's target and frequency, then the last calls. With five slots only one line fits: the state line, else the last call once there is one, else the selected slot's target and frequency |
| 128x64 | One row in the small font | As on 160x128, in the lines left: three with two slots, none with five |

The same form is used at every count, so rows don't move between W3 and W5. Large text (Settings > Display) draws one
line per slot, as large as fits. Gallery: `home_watch3`, `home_watch5_heard`, `home_watch5_rx_busy`,
`home_watch5_rx_selected`, `home_watch5_tx`, `home_watch5_talk_back`, `home_watch5_large_text`, `home_watch4_big` (Large
caller ID, section 3.3), `dual_actions_watch`.

<img src="screens/240x320/home_watch5_rx_busy.png" width="200" alt="Five slots, a call on 1, Busy on 4">
<img src="screens/160x128/home_watch5_talk_back.png" width="200" alt="Five slots, talk back on 3">

Known limits:

- On 160x128 and 160x120i5 a name over 10 letters is drawn in the small font where that fits it whole, else cut.
- On 160x128, 160x120i5 and 128x64 a VFO slot that isn't selected shows "VFO" without its frequency. The 160 px
  classes show the selected slot's frequency in the line under the rows, with five slots only until a call is heard.
- On the narrow classes the selected slot, while it transmits, has its bars moved left or gone, as the TX pill needs
  the room.
- `back 8s` on the slot talk back returns to is on two-line rows only; the 160 px classes say it in the line under
  the rows and 128x64 in the hint.

### 8.4 Talk back

With **Settings > Talk > Dual watch talk back** on, a call that ends on a slot other than the selected one selects it
("Talk back on slot 3"), so PTT answers there. The slot selected before the first jump is the one to return to:

- 10 s after the last call or reply on the slot jumped to, the selection returns to it. Each call or reply there
  restarts the 10 s.
- A call ending on a third slot during talk back moves the selection there; the slot to return to stays the first.
- **#** **1**, the A/B key, SK2, Left or Right during talk back return at once and end it. The hint says
  "# 1 back to N", and `#` row 1 says "Back to slot N".
- Up / Down, a channel picked, or a select over the debug link end it where the user put the selection, without the
  return.
- If the slot to return to is removed or dropped, talk back ends and the selection stays.
- A call cut off by your own PTT, or one that ends while you transmit, doesn't jump.

### 8.5 A slot that can't be watched

When a codeplug write removes a slot's channel, or turns it into a trunked channel the radio can't watch, with three or
more slots that slot is dropped, with a toast naming it ("Slot dropped: " and the channel's name, or its number), and
the watch goes on. Slots are found again by channel number first, as B is today. Fewer than two left ends the watch.
With two slots today's rules apply (the radio's channel replaces a gone one, or the watch stops with today's message).

### 8.6 Press budgets (uiFlowTest)

| Task | Presses |
|---|---|
| Add a third slot to a running watch | 2 (`# 6`) |
| Five slots from two | 6 (`# 6` three times) |
| Next slot | 1 (A/B key, SK2, Right), 2 (`# 1`) |
| Previous slot | 1 (Left) |
| Remove the selected slot | 2 (`# 3`) |
| Change the selected slot's channel | 1 (Up) |
| Talk back, jump and return | 0 (the radio does it); returning early 1 (A/B key) |
| Stop | 2 (`# 5`), 1 (hold SK2), 2 (Back Back) |

Two-slot budgets in section 6 are unchanged.

### 8.7 Decisions (owner, 2026-12-06)

1. Dual watch grows to up to five slots instead of a separate mode (one code path; our changes sit inside upstream's
   dual watch files, listed in [FORK.md](../../FORK.md)).
2. Slot order is fixed; rows never move. Slot 1 is the radio's channel at the start.
3. The key that switched A and B now moves PTT to the next slot (Left: the previous one). With two slots Left and
   Right still select A and B.
4. Talk back returns to the slot selected before the first jump, 10 s after the last call or reply.
5. Bars come from each slot's own floor, not the scan's. They were designed from the host model; the readings on both
   fork radios are taken before the merge. A radio that fails them gets a state-only fallback (no bars).
6. 240x320: two lines a slot with the 12x24 name font at every count. 160x128: one 16 px row (variant A, 8x16 row
   font, 2 px bars). Night (green): the selected slot and TX use the same green, told apart by the arrow and the word
   TX. No PTT pill (owner, 2026-12-08).
7. A radio with a second receiver alternates one receiver over three or more slots.
8. A slot that can't be watched is dropped with a toast; fewer than two ends the watch.

### 8.8 Two slots as the list (Compact dual watch)

Settings > Talk > **Compact dual watch** (`UI_SET_WATCH_COMPACT`, off by default, `CONFIG_WATCH_COMPACT`) draws two slots
as the list of 8.3, so the calls heard get the room of the two panes (owner, 2027-01-01). `ui_dual_list()` says whether
dual watch is the list; the number of slots alone still says what the keys do.

| | Two panes | Two slots as the list |
|---|---|---|
| Names, messages, picker | A and B | 1 and 2 |
| **#** **1** | Talk on B (or A) | Next slot; during talk back, Back to slot N |
| **#** **2**, **3** | Change A, Change B | Change slot 1, Change slot 2 |
| **#** **5** | Stop, stay on A (or B) | Stop, stay on slot N. The next start has that channel as slot 1, as it has it as A |
| Calls shown, 240x320i10x5 / 240x320 / 160x128 / 128x64 | 3 / 5 / 1 / 0 | 9 / 10 / 4 / 2 |
| Two receivers, a call on each | Receiving on both, the second muted | RX on both rows, Receiving on the one played. Each row's bars are its call's strength over -120 dBm |
| The hint after a call on the other channel | # 1 talk on B, for 10 s | # options (the row says how long ago) |

Left and Right, Up / Down and the A/B key do what they do with the panes. Large text draws the two names as before.
Turned on or off while dual watch runs, it changes Home at once. Gallery: `home_watch2_compact`,
`home_watch2_compact_rx`, `dual_actions_compact`.

<img src="screens/240x320/home_watch2_compact.png" width="200" alt="Two slots as the list, with the last calls">
<img src="screens/160x128/home_watch2_compact.png" width="200" alt="The same on a 160x128 display">
