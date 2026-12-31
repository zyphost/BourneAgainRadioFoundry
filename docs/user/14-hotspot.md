<!-- SPDX-License-Identifier: MIT -->

# Hotspot Mode

In hotspot mode the radio is a DMR modem for a computer running MMDVMHost, Pi-Star or a similar host. The host
connects the radio to a DMR network (BrandMeister, TGIF and others). The radio carries the calls to and from radios
nearby on one frequency. The radio speaks the MMDVM modem protocol over its serial port. On radios with USB this is
the USB serial port. On radios without USB it is the programming cable ([Radio reference](23-radios.md)).

Some radios can also be a YSF hotspot ([YSF hotspot](#ysf-hotspot)).

Some radios leave hotspot mode out of their default image. On those radios **Tools > Hotspot** is dimmed. The
[Radio reference](23-radios.md) lists them and says where hotspot mode is verified.

## What you need

- A computer with MMDVMHost (Linux, macOS), or a Pi-Star style image on a Raspberry Pi.
- The radio's USB cable, or its programming cable on a radio without USB.
- The codec isn't needed: the radio passes the DMR frames through without decoding the voice.
- **Settings > Connections > Hotspot allowed** on (the default).

## Setting up MMDVMHost

Point MMDVMHost's modem at the radio's serial port and run it as a simplex DMR hotspot. The parts of `MMDVM.ini` that
matter:

```
[General]
Duplex=0

[Info]
RXFrequency=438800000
TXFrequency=438800000

[Modem]
Protocol=uart
UARTPort=/dev/ttyACM0
UARTSpeed=115200

[DMR]
Enable=1
ColorCode=1

[DMR Network]
Enable=1
Slot1=0
Slot2=1
```

- On USB the port is `/dev/ttyACM0` (or the next number) on Linux and `/dev/cu.usbmodem...` on macOS. The radio's
  USB ID is 1FC9:0094.
- Use the same frequency for receive and transmit, inside the radio's bands ([Radio reference](23-radios.md)).
- The radio uses timeslot 2 only: enable network slot 2 and disable slot 1.
- The baud rate is ignored on USB. 115200 works.
- Transmit power: with `RFLevel` in `[Modem]` left at 100 (the default), the radio transmits at the power set on the
  radio before the hotspot starts. A lower `RFLevel` picks a power step instead: 0 is the lowest step, and the steps
  spread evenly up to 99 %.
- Leave the other modes (D-Star, YSF, P25, NXDN, POCSAG, FM) off. With DMR on, the radio is a DMR hotspot only and
  ignores the other modes, including YSF. POCSAG is accepted, but the radio never transmits pages. For a YSF hotspot,
  turn DMR off and follow [YSF hotspot](#ysf-hotspot).

On Pi-Star style images, choose a USB MMDVM modem on the radio's serial port and the settings above.

The radio reports itself to the host as "RadioFoundry", the radio model (for example "RadioFoundry XR-100UV")
and the firmware version.

## Starting

The radio enters hotspot mode by itself when the host opens the port and sends its first MMDVM request. The screen
changes to the hotspot screen.

<img src="../ux/screens/160x120i5/hotspot.png" width="200" alt="The hotspot screen">

The hotspot screen shows:

- the state: STARTING, READY, RX RF while a radio nearby talks, TX NET while a network call goes out;
- the frequency, the color code and the power the hotspot transmits at;
- the recent callers, newest first, a line each: where the call came from ("RF" for a radio nearby, "Net" for the
  network), the caller's DMR ID and how long ago. A call still on the air shows "now". The newest line also shows the
  talkgroup. On a narrow screen, a line with a long ID or talkgroup leaves out the time or "now".

A caller heard again moves to the top. The screen lists as many callers as it has room for, up to 10. The list stays
when the hotspot stops and starts again, and clears when the radio turns off. On a screen too small for a list, the
hotspot screen shows the current or last call only, with its source, the caller and the talkgroup.

To light the screen while a call is on the air, turn on **Wake on hotspot call** in Settings > Display
([Settings](17-settings.md)). The setting is off by default.

**OK**, **6** (Tools), **3** (Hotspot) shows how to start hotspot mode. While it runs, the page has a "Stop hotspot"
row. After you stop the hotspot on the radio, the page has a "Start hotspot" row instead ([Stopping](#stopping)).

## YSF hotspot

The radio can also be the modem of a YSF hotspot, so nearby YSF radios can talk to YSF rooms through your computer.
The radio passes the YSF frames through, so no voice codec is needed. The [feature matrix](../feature-matrix.md) shows
which radios offer the YSF hotspot (`HOTSPOT_YSF`).

The radio runs one mode at a time and takes the mode from the host. With YSF enabled and DMR disabled, the radio is a
YSF hotspot. With DMR enabled, the radio is a DMR hotspot, even if YSF is enabled too.

On the host, run a simplex hotspot with the same frequency for receive and transmit. The parts of `MMDVM.ini` that
matter for YSF:

```
[General]
Duplex=0

[Info]
RXFrequency=438800000
TXFrequency=438800000

[DMR]
Enable=0

[DMR Network]
Enable=0

[System Fusion]
Enable=1

[System Fusion Network]
Enable=1
```

The serial port settings in `[Modem]` stay as above. On Pi-Star style images, turn YSF mode on and every DMR option
off. Transmit power also works as for DMR: with `RFLevel` left at 100, the radio uses the power set on the radio.

Pick the YSF room on the host, not on the radio. On the radios that talk to the hotspot, select YSF mode on the
hotspot frequency and leave **RX DG-ID** at 00 ([YSF in the VFO](07-channels-zones-vfo.md#ysf-in-the-vfo)).

The hotspot screen looks as it does for DMR, with these differences:

- on larger screens, the status bar shows YSF as the mode;
- "YSF" and the transmit power take the place of the color code and power;
- the callers are listed by callsign, such as "RF N1ABC" for a radio nearby or "Net N1ABC" for a network call,
  instead of by ID and talkgroup.

<img src="../ux/screens/240x320/hotspot_ysf_history.png" width="200" alt="The hotspot screen listing recent YSF callers">

<img src="../ux/screens/160x120i5/hotspot_ysf.png" width="200" alt="The hotspot screen in a YSF hotspot">

Starting and stopping work as for DMR.

## While in hotspot mode

- **\*** switches between the hotspot screen and the diagnostics page.
- **PTT** doesn't transmit ("Hotspot mode: PTT off").
- Any other key shows "Hotspot on: OK stops it".
- If the host asks for a CW ID, the radio sends it in Morse on FM on the hotspot frequency, then resumes the DMR or YSF
  hotspot. The Morse is 20 words per minute at 800 Hz.

## Stopping

Press **OK** or hold **Back** on the hotspot screen to stop the hotspot ("Hotspot stopped"). The radio returns to its
channel, and the hotspot stays stopped while the host keeps running. To let the host start the hotspot again, open
**Tools > Hotspot** and select **Start hotspot** ("The computer can start the hotspot now"). Restarting the radio, or
turning **Settings > Connections > Hotspot allowed** off and on again, also lets the host start the hotspot again.

While the hotspot is stopped, the radio doesn't answer the host. MMDVMHost quits after about 20 seconds without an
answer. If the hotspot doesn't start after you select **Start hotspot**, restart MMDVMHost on the computer. Some hotspot
systems, such as WPSD, restart MMDVMHost automatically within a few minutes.

The radio also leaves hotspot mode and returns to its channel when:

- the host closes the port, or the USB cable is unplugged;
- a host that checks the radio regularly, as MMDVMHost and Pi-Star do, sends nothing for 20 s.

Some hotspot programs, such as BlueDV, send nothing between calls, so the radio can't tell a quiet program from a closed
one. The radio then stays in hotspot mode for as long as the program is quiet. It notices when the program closes the
USB port or the USB cable is unplugged. If the screen still shows hotspot mode after you close the program, press **OK**.
With a programming cable, always press **OK** after you close such a program. Until then the radio stays on the hotspot
frequency, doesn't receive on its own channel, and codeplug programs can't connect. The radio doesn't transmit while the
program is silent.

In those cases the host's next request starts the hotspot again.

To stop the radio from entering hotspot mode at all, turn **Settings > Connections > Hotspot allowed** off.

## MMDVM SFR (single frequency repeater)

In MMDVM SFR the hotspot repeats a call heard on timeslot 1 on timeslot 2 of the same frequency. It also sends the
call to the network. Radios nearby in direct mode hear both. It isn't on every radio ([Radio reference](23-radios.md)).

The host turns MMDVM SFR on by running duplex with the receive and transmit frequencies equal (`Duplex=1`,
`RXFrequency` = `TXFrequency`). Setting `Duplex=0` or different frequencies turns it off.

The repeat timing measured on air is in the [Radio reference](23-radios.md).
## Standalone SFR

Experimental: calls through a standalone SFR don't come through reliably yet, between some radios not at all. What
fails, on which radio, and the workarounds are in [Known issues by radio](../spec/sfr.md#6-known-issues-by-radio).

A channel can be a single frequency repeater, or a radio using one, without a host. Set the channel's SFR role in the
Codeplug Editor. The channel must have one frequency (receive = transmit).

The VFO can take a role too, with no codeplug change. In the DMR VFO open **Tools > Single-freq repeater**: **Role**
steps through Off, User, User (ERDM), Repeater and Repeater (ERDM style); **Inbound slot** switches TS1 and TS2. The
VFO keeps its role, also after power off. It works only in DMR with one frequency: with a TX offset the page says the
role is off. The VFO's color code is the repeater's on both slots. **Copy to VFO** brings a channel's role along.

| Role | What the radio does |
|---|---|
| Repeater (Rpt, Rpt Moto) | Repeats every call heard on the inbound slot on the other slot, 90 ms later. Encrypted speech is repeated about 0.2 s later, because the repeater first receives the call's encryption header. PTT is off ("Repeater channel"). The radio shows receiving while it repeats; the red LED lights while it sends. It stays an ordinary channel while transmit is inhibited, the battery is critical or a scan or dual watch runs, and repeats again once that clears. **Settings > Talk & listen > SFR CW ID** makes it send its callsign in Morse every 5 to 30 minutes, after traffic |
| User (User, ERDM) | Talks on the inbound slot, in step with the repeater. Plays the repeater's copy of a call. **Settings > Talk & listen > SFR receive** can also take the talker's own copy: the first to arrive, or both, with each damaged frame taken from the other copy (Dual-path RX). A radio that can hear only one copy of a call plays the copy found first, whichever setting is chosen. With Repeater, such a radio takes text messages and other data from the repeater only ([Radio reference](23-radios.md)) |

All radios on the frequency must use the same inbound slot. A user with inbound slot 2 listens on slot 1, so it still
hears a user set to inbound slot 1: two set-ups can't share a frequency. There is no CACH on an SFR: users follow the
repeater's slot sync. **Tools > Single-freq repeater** shows the channel's role, its slots and what the repeater is
doing. Details are in [docs/spec/sfr.md](../spec/sfr.md).

## Two radios as a duplex repeater

Experimental: two radios, each on its own port of one computer, act as one full duplex repeater. One receives, the
other transmits. Both need split duplex in their image. The [feature matrix](../feature-matrix.md) shows which radios offer it. The computer runs
`tools/split_duplex_host.py`. The slot numbering is still being checked on the bench. Details are in
[docs/spec/split-duplex.md](../spec/split-duplex.md).
