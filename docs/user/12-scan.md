<!-- SPDX-License-Identifier: MIT -->

# Scan and Dual Watch

Which radios have scan and dual watch verified is in the [Radio reference](23-radios.md).

## Starting and stopping

| Start | Stop |
|---|---|
| **OK**, **6** (Tools), **1** (Scan) | **Back** on Home |
| A side key set to **Scan** (Settings > Keys) | The same key again |

On a channel the radio scans the current zone ("Scanning this zone"). In the VFO it sweeps the band the VFO frequency
is in ("Scanning the band"). The status line shows SCAN, and the channel name changes as the scan moves.

A scan needs at least one other channel to go to. It doesn't run in hotspot mode or while you transmit.

If dual watch is running, starting a scan stops it. The radio stays on the selected channel and scans from there.

## How the scan moves

- The scan visits the zone's channels in order, from the one it started on. It skips empty positions and channels
  the codeplug marks to skip, and channels outside the radio's bands. FM, DMR, P25, NXDN and YSF channels can be mixed. P25 trunked channels are skipped.
- On each channel it listens for 150 ms. An FM channel stops the scan when the squelch opens (with the channel's tone,
  if it needs one). A DMR, P25, NXDN or YSF channel stops it when the radio plays a call. On a signal it listens up to
  1.5 s for a call it would play.
- Turn on [digital monitor](09-dmr.md) before you start the scan to stop on a call to any talkgroup, not only
  the channel's talkgroup and RX group list. It stays on at every channel and on the one the scan ends on. Pressing
  **Monitor** on a DMR channel during the scan turns it off or on for the rest of the scan.
- On a signal the scan holds. It moves on 2 s after the signal ends, and stays if the signal comes back.
- Holding **Monitor** pauses the scan.

## While scanning

| Key | Does |
|---|---|
| **PTT** | Stops on the channel that last held the scan and talks there. While the scan is still searching, it goes back to the start channel and talks there |
| **#** | Opens the scan actions for the channel that stopped the scan |
| **Back** | Stops the scan |
| Changing channel, zone or VFO yourself | Ends the scan where you put it |

<img src="../ux/screens/160x120i5/scan_actions.png" width="200" alt="Scan actions">

The scan actions:

| # | Action | Does |
|---|---|---|
| 1 | Skip channel for now | Skips the channel until the scan stops ("Skipped until the scan stops") |
| 2 | Stay here | Stops the scan on this channel |
| 3 | Always skip | Not built yet. Edit scan lists in qdmr |

A noisy channel takes two presses this way (**#**, then **1**). Set a side key to **Scan skip** in
[Settings > Keys](17-settings.md), on its press or its long press, and one press does what action 1 does.
With no scan running the key only says "Not scanning".

## Dual watch

Dual watch listens on two channels, A and B, and you talk on one of them. Each can be any channel of any zone, or the
VFO. It is two frequencies, not the two timeslots of one DMR frequency.

- **A** is the channel you are on when you start. **B** is the one you add. The first time, B is the next channel of
  the zone.
- One of them is **selected**. **PTT** talks on it. Up, Down, the knob, the quick settings, the talk target and the
  menus act on it, as they do on the normal Home, even while the radio is listening to the other channel. Dual watch
  goes on after you transmit.
- Each channel keeps its changes for now (power, squelch, tones, talk target and the like) while the radio goes back
  and forth between them. If you save just the power on one channel, the other channel keeps its
  temporary power setting.
- The radio has one receiver, so it alternates between A and B. A call on one can be missed while the radio is on the
  other. A radio with two receivers would hear both and show a call on each channel at once. No radio has that yet
  ([Radio reference](23-radios.md#dual-watch-on-each-radio)).
- A or B can be a P25, NXDN or YSF channel, but not a trunked P25 channel or a channel outside the radio's bands. On a radio with two receivers, the second
  one doesn't take P25, NXDN or YSF: the radio alternates when the channel not selected is one of those.

### Start it

1. Go to the channel you want as A.
2. Press **\***, then **7** (the **Dual watch** quick tile). The first time, B is the next channel in A's zone
   (in a zone of one channel: the first channel of the next zone, or the VFO). Later it starts with the last B. Two
   presses are all it takes. Holding the **A/B** key does the same.

Home shows both channels, A over B, and "W2" in the status strip: two channels are watched. A radio built without more
slots says "DUAL" there. To see more of the last calls, turn on [Compact dual watch](#compact-dual-watch).

If dual watch is on when you switch the radio off, it starts again when you switch it on. The radio also keeps the
last B when you switch it off. It is found again by its channel number: in A's zone first, then in
the first zone that holds it. If the channel is gone from the codeplug, or is now a trunked channel or a
channel outside the radio's bands, which dual watch can't use, B is the next channel again. The radio never chooses such
a channel as B.

If you stop dual watch with B selected, the radio stays on B. The next start watches the same two channels.

### Change B

Select B (**A/B** key, or **#**, **1**) and change its channel the way you do on Home: **Up**, **Down**, the
knob, digits, Find, Zones, or the **VFO** key. The same goes for A.

Or press **#**, **3** (Change B) for the picker. The list shows the channels of the zone you are in, with their frequency and mode. Press a channel's number, type part
of its name, or move to it and press **OK**. The channel you are on is dimmed with "A": it can't be B.

<img src="../ux/screens/160x120i5/dual_pick.png" width="200" alt="Pick B: the channels of a zone">

For a channel of another zone, or the VFO, go up to the **Zone** row and press **OK**. The list shows **VFO** first,
then the zones. Pick a zone to see its channels, or **VFO** to watch a VFO frequency.

<img src="../ux/screens/160x120i5/dual_zones.png" width="200" alt="Zone for B: the VFO or a zone">

### Read Home

<img src="../ux/screens/240x320/home_dual_rx_b.png" width="200" alt="Dual watch Home, a call coming in on B">

Each channel has a letter, its name, what **PTT** talks to (the talkgroup, or the frequency on FM), its frequency and
its zone. The selected channel has an arrow under its letter.

Digital channels show their code where an FM channel shows its tone: the NAC on P25 (**NAC 293**), the RAN and the rate on
NXDN (**RAN 1 9600**) and the receive DG-ID on YSF (**DG 05**). Small displays shorten the code to **293**, **R1** or
**05**.

DMR AES-256 channels show **DMR**, with their timeslot and color code. When caller details are not available, an
incoming call says **DMR call**. For AES reception, the radio must hear the opening privacy header; alternating
between channels can miss the header. If AES calls remain silent, stop dual watch and stay on the AES channel before
the next call ([DMR privacy](09-dmr.md#privacy)).

| You see | It means |
|---|---|
| **PTT**, a filled letter and an arrow | This is the selected channel: **PTT** talks here |
| **TX** (red) and "TALKING on A" | You are transmitting on A |
| **RX** (green) and "Receiving on B" | A call is coming in on B. The channel shows who is calling, with RX at the right of that line |
| "B Joe Smith TG 91 10s ago" | The last calls, newest first, with their channel |
| "Heard 7s ago" (on the channel) | When the last call on this channel ended, where it fits: amber for the newest call, dim for the other channel |
| **Busy** (green, on the channel) | The radio is waiting for a reply on the other channel and found a call here. The call is not played yet: the radio goes to it when the wait ends. On an FM channel, any signal counts as a call. On a digital channel, a repeater with nobody talking doesn't |
| "# 1 talk on B" | A call came in on B in the last 10 s. **#**, **1** talks back there |
| "# 1 back to A" | Talk back is on and **PTT** is on B (see below) |

By default a call on the other channel never moves **PTT**. You choose.

### The wait after a call

The radio has one receiver, so it switches between A and B. When a call ends, it stays on that channel for 1 s so it
hears the reply. While it waits, it takes short looks at the other channel. A call there shows **Busy** but doesn't
interrupt: when the wait ends, the radio goes to it. Change the wait with **Settings > Talk > Dual watch delay**
(0.5 s to 5 s). Shorter finds the other channel sooner; longer keeps more of a reply that starts late.

When the other channel is a DMR repeater that keeps transmitting after a call, a look at it takes up to 0.65 s, and a
reply that starts during the look loses its beginning.

The signal bars at the top show the selected channel. While a call comes in on the other channel, they show that call.

### Talk back

Turn on **Settings > Talk > Dual watch talk back** (off by default) and **PTT** follows the call. When a call ends on
the other channel, that channel becomes the selected one ("Talk back on B"), so **PTT** answers there. The 10 s timer
starts over with each reply and each call there. After it, the selection goes back ("Talking on A"). **#**, **1**, the
**A/B** key, or **Left** / **Right** on a radio without one, go back at once. While it is on, the hint row says "# 1 back to A  Back stop".

<img src="../ux/screens/240x320/home_dual_talk_back.png" width="200" alt="Talk back on B">

### Talk on B

Press **#**, **1** ("Talk on B"). B is now the selected channel. On a radio with a Left / Right pair and no **A/B** key, **Right** selects B and **Left** selects A. A press of the **A/B** key
switches, and so does any side key set to **A/B** (Settings > Keys). With dual watch off, the **A/B** key only says "Turn on dual watch first". Hold **PTT** to talk. The watch goes on after you let go.

<img src="../ux/screens/160x120i5/home_dual_on_b.png" width="200" alt="Dual watch Home with B selected">

### Change A or B

Press **#** on Home. The actions are:

| # | Action | Does |
|---|---|---|
| 1 | Talk on B (or A) | Selects the other channel |
| 2 | Change A | Opens the picker for A |
| 3 | Change B | Opens the picker for B |
| 4 | Caller | The actions for the last caller (dim until a call was heard) |
| 5 | Stop, stay on A (or B) | Ends dual watch on the selected channel |
| 6 | Add slot | A third slot (see Three to five slots) |

<img src="../ux/screens/160x120i5/dual_actions.png" width="200" alt="Dual watch actions">

A channel can't be both A and B. Changing A or B clears the calls listed for it.

**Up** / **Down** and the knob move the selected channel through its zone, skipping the other channel,
trunked channels and channels outside the radio's bands. On the VFO they step the frequency. In a zone with no other channel to go to, the radio says so ("Only
one channel in this zone").

A channel you pick in Find, Channels or Zones becomes the selected channel; picking the other channel selects it. The
**VFO** key puts the selected channel on a VFO, and a second press takes it back to its channel. Copy to VFO copies
the selected channel into a VFO. A and B each get their own VFO, so both can be VFOs on different frequencies; the
radio remembers both. To set a VFO pane's frequency, select it and type the frequency. The digits appear on that pane
as you type; **Back** deletes a digit. Press **OK** or **#** to tune. Dual watch continues on the new frequency. With
no frequency being typed, **#** opens the dual watch actions. Hotspot mode and a codeplug write don't stop dual watch.

The zone keys (**Previous zone** and **Next zone**, and **Left** / **Right** on a radio with an **A/B** key) move the
selected channel to the previous or next zone, on the zone's first channel that isn't the other one ("A zone:
Simplex"). Dual watch goes on. The **Home zone** key moves it to the first zone. If **Up** / **Down** are set to **Zone** (Settings > Keys), they do
the same, and the knob still steps the channel. Picking a zone in **Menu** > **Zones** or in Find moves the selected
channel the same way. If the zone's only channel is the other one, the selected channel stays where it is and the
radio shows "No other channel here: A has it" (or "B has it").

### Three to five slots

In this fork, dual watch can hold up to five channels, called slots and numbered 1 to 5. Press **#**, **6** (**Add
slot**) to add one: it takes the next channel of the selected slot's zone that isn't a slot yet, passing over a trunked
channel, and selects it, so **Up** / **Down** can change it. The radio visits the slots in turn and holds on a call.
Slot 1 is the channel you started on. Each slot is any channel of any zone, or a VFO. At most two slots are VFOs, one
per VFO. When two other slots have both VFOs, the VFO key, Copy to VFO and Find's Tune VFO say "Both VFOs are in other
slots" and change nothing. A channel can't be in two slots. The slots are kept when you switch the radio off.

With three or more slots Home is a list, one row per slot: its number, name (a VFO slot says VFO), frequency or talk
target, signal bars and state. The selected slot has a filled number and an arrow: that is where **PTT** talks.
**RX** is a call playing, **Busy** a signal found while the radio waits after a call, **TX** your own transmission, and
"7s ago" how long ago the last call on that slot ended. Under the list are the last calls heard, as many as fit.
The status strip says **W3**, **W4** or **W5**. The bars show the last strength the radio read on that slot; an old
reading shows empty bars. On the smaller displays:

- A name over 10 letters is shown in a smaller font where it fits, or cut.
- A VFO slot that isn't selected shows "VFO" without its frequency on the 160 px wide screens and the smallest one.
- The selected slot, while it transmits, shows TX but may have no bars.

| Key | Does |
|---|---|
| **A/B** key, **SK2** (a press), **Right**, **#**, **1** | The next slot |
| **Left** | The previous slot (with two slots, **Left** and **Right** still select A and B) |
| **Up** / **Down**, the knob | The selected slot's channel moves through its zone |
| **Up** / **Down** with **Up/Down selects slot** on | A short press selects the slot above or below; held, they move the selected slot's channel. The knob still moves the channel |
| **PTT** | Talks on the selected slot |

The **#** actions with three or more slots:

| # | Action | Does |
|---|---|---|
| 1 | Next slot | Selects the next slot. During talk back it says Back to slot N and returns there |
| 2 | Change slot N | Opens the picker for the selected slot |
| 3 | Remove slot N | Removes the selected slot; the one before it is selected |
| 4 | Caller | The actions for the last caller |
| 5 | Stop, stay on slot N | Ends dual watch on the selected slot |
| 6 | Add slot | Adds a slot (dim at five) |

With **Dual watch talk back** on, **PTT** follows a call to any slot. When the call ends the slot is selected, and 10 s
after the last call or reply there the selection returns to the slot you had selected before the first jump. **#**,
**1**, the **A/B** key, **SK2** or **Left** / **Right** go back at once; **Up** / **Down** or picking a channel end it
where you put the selection. The hint row says "# 1 back to N".

If a codeplug write removes a slot's channel, the slot is dropped, Home says "Slot dropped" with the channel's name,
and the watch goes on with the others. A radio with a second receiver still uses one receiver for three or more slots,
so a call can be missed while it is on another slot.

### Compact dual watch

Settings > Talk > **Compact dual watch** (off by default) shows two channels as the list above: a row for each, and the
last calls heard in the room left. That is about nine calls on a 240x320 display and four on a 160x128 one, where the
two panes leave room for three and one. The smallest displays (128x64) show two calls.

- The channels are **1** and **2** instead of A and B, also in the messages and the **#** actions.
- The keys do what they do with the two panes. **Left** selects 1 and **Right** selects 2 (on a radio with an **A/B**
  key they still change the zone). **#** **2** changes slot 1 and **#** **3** changes slot 2.
- It changes nothing with three or more slots, and with **Large text** on the two names still fill the screen.

### Stop it

Press **Back** twice on Home. The first press says "Press Back again to stop dual watch", so a stray press doesn't stop
it. If you entered a frequency or changed a setting for now, **Back** clears that first. The radio stays on the
selected channel ("Dual watch off: on B"). These stop it too: **\***, **7**; holding the **A/B** key; **#**, **5**; and a side
key set to **Dual watch**. Starting a scan (**OK**, **6**, **1**, or the **Scan** key) stops it, staying on the selected
channel. Nothing else stops it. If the radio can't go on with a channel (it was deleted, for example), Home says where
the radio is: "Dual watch off: on COUNTY DMR".

### Keys

| Key | Does |
|---|---|
| **PTT** | Talks on the selected channel |
| **#** | The dual watch actions |
| **\*** | The quick settings of the selected channel |
| **Up** / **Down**, the knob | The selected channel moves through its zone (VFO: a step) |
| **A/B** key (a press, or Settings > Keys) | The other channel. With dual watch off, it says "Turn on dual watch first" |
| **Left** / **Right**, on a radio without an **A/B** key (a side key set to **A/B** in Settings > Keys counts as one) | A / B |
| **Previous zone**, **Next zone** (**Left** / **Right** with an **A/B** key), **Home zone** | The selected channel goes to another zone |
| **Monitor** (held) | Opens the squelch on the selected channel (FM). On FM, P25, NXDN and YSF dual watch waits there until you let go |
| **Dual watch** key (Settings > Keys), hold the **A/B** key | Starts (with the last B) and stops |
| **VFO** | The selected channel to the VFO, and back |
| **Back**, twice | Stops, staying on the selected channel |

Starting dual watch stops a zone scan. With **Large text** on (Settings > Display) Home shows one line per channel, the selected one
marked with an arrow.

[Design and layouts for every display](../ux/dual-watch.md)

The radio core can also scan a VFO range set by two frequencies. There is no menu item for that yet.
