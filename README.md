# Bourne Again RadioFoundry

**English** · [简体中文 (RadioFoundry's README, in Chinese)](README.zh.md)

**Bourne Again RadioFoundry (BARF)** is a fork of [RadioFoundry](https://github.com/radiofoundry/radiofoundry), the
free, MIT-licensed multi-mode firmware for affordable digital radios. It keeps everything RadioFoundry does and adds
features for everyday use: a YSF hotspot, a call history on the home screen, a larger caller ID, code editor themes,
voice leveling and EQ for digital calls, a dual watch of up to five channels, a GPS clock and a screensaver. It is
built, flashed and used daily on two handhelds, the **Baofeng DM-32UV** and the **Retevis RT3S**.

**[Install](#install)** · **[What's new in this fork](#whats-new-in-this-fork)** · **[Changelog](CHANGELOG.md)** ·
**[User manual](docs/user/README.md)** · **[Credits](#acknowledgements)**

## Screenshots

These features are this fork's additions to RadioFoundry.

<table>
<tr>
<td align="center" valign="top" width="25%"><img src="docs/ux/screens/240x320i10x5/hotspot_ysf_history.png" width="180" alt="The YSF hotspot screen on the air, with the last five callers and how long ago each was heard"><br><sub><b>YSF hotspot</b> with its recent callers</sub></td>
<td align="center" valign="top" width="25%"><img src="docs/ux/screens/240x320i10x5/home_history.png" width="180" alt="The home screen with the last four callers and how long ago each was heard"><br><sub><b>Call history</b> on the home screen</sub></td>
<td align="center" valign="top" width="25%"><img src="docs/ux/screens/240x320i10x5/home_dual_big.png" width="180" alt="Dual watch with the caller's callsign in the large font under the two channels"><br><sub><b>Caller ID size</b>: Large, in dual watch</sub></td>
<td align="center" valign="top" width="25%"><img src="docs/ux/screens/240x320i10x5/home_watch5_heard.png" width="180" alt="Dual watch with five channels, two of them heard recently"><br><sub><b>Dual watch</b> with five channels</sub></td>
</tr>
<tr>
<td align="center" valign="top" width="25%"><img src="docs/ux/screens/240x320i10x5/saver.png" width="180" alt="The digital rain screensaver"><br><sub><b>Rain</b> screensaver</sub></td>
<td align="center" valign="top" width="25%"><img src="docs/ux/screens/240x320i10x5/hub_clock.png" width="180" alt="The OK menu with the GPS date and time at the top"><br><sub><b>GPS clock</b> in the OK menu</sub></td>
<td align="center" valign="top" width="25%"><img src="docs/ux/screens/240x320i10x5/boot.png" width="180" alt="The BARF boot screen in the Night (green) theme"><br><sub><b>Boot screen</b> in your theme's colors</sub></td>
</tr>
</table>

### Code editor themes

Eight color schemes from code editors, in **Settings > Display > Theme**. Channel names, talkgroups, frequencies and
callers each have their own color, as syntax highlighting does for code.

<table>
<tr>
<td align="center" valign="top" width="25%"><img src="docs/ux/screens/240x320i10x5/home_dual_two_rx__monokai.png" width="180" alt="Dual watch receiving on both channels, in the Monokai theme"><br><sub>Monokai</sub></td>
<td align="center" valign="top" width="25%"><img src="docs/ux/screens/240x320i10x5/home_dmr__dracula.png" width="180" alt="The home screen in the Dracula theme"><br><sub>Dracula</sub></td>
<td align="center" valign="top" width="25%"><img src="docs/ux/screens/240x320i10x5/home_dual_rx_b__nord.png" width="180" alt="Dual watch receiving on channel B, in the Nord theme"><br><sub>Nord</sub></td>
<td align="center" valign="top" width="25%"><img src="docs/ux/screens/240x320i10x5/rx_group__solarized.png" width="180" alt="A received call in the Solarized Dark theme"><br><sub>Solarized Dark</sub></td>
</tr>
<tr>
<td align="center" valign="top" width="25%"><img src="docs/ux/screens/240x320i10x5/rx_group__gruvbox.png" width="180" alt="A received call in the Gruvbox theme"><br><sub>Gruvbox</sub></td>
<td align="center" valign="top" width="25%"><img src="docs/ux/screens/240x320i10x5/tx__one_dark.png" width="180" alt="Transmitting, in the One Dark theme"><br><sub>One Dark</sub></td>
<td align="center" valign="top" width="25%"><img src="docs/ux/screens/240x320i10x5/channels__sunburst.png" width="180" alt="The channel list in the Sunburst theme"><br><sub>Sunburst</sub></td>
<td align="center" valign="top" width="25%"><img src="docs/ux/screens/240x320i10x5/channels__midnight.png" width="180" alt="The channel list in the Xcode Midnight theme"><br><sub>Xcode Midnight</sub></td>
</tr>
</table>

<sub>DM-32UV screens, rendered by the UI simulator (`make -C tests/host ui-gallery`). The RT3S shows the same features on
its 160x128 screen, except where [the table below](#whats-new-in-this-fork) says otherwise.</sub>

## Built on RadioFoundry

Nearly all of this firmware is RadioFoundry's work: the DMR, P25 and NXDN voice stacks, the user interface, the
codeplug, the hotspot, the radio drivers, the tools and the documentation. The credit for it belongs to the
RadioFoundry authors and contributors ([AUTHORS](AUTHORS), [radiofoundry.org](https://radiofoundry.org)). This fork
follows RadioFoundry's `main` branch, merges it regularly and carries a small set of changes on top
([CHANGELOG.md](CHANGELOG.md) lists every one).

- **This is not an official RadioFoundry build.** Report problems with these images to this fork, never to RadioFoundry.
- **For any other radio, or for RadioFoundry's own builds,** use [radiofoundry.org](https://radiofoundry.org).
- **The same license and rules apply.** The fork is MIT licensed and follows RadioFoundry's clean-room rules
  ([below](#clean-room-and-licensing)).

## What's new in this fork

New in v26.12.1:

| Area | What it adds | Where to find it |
|---|---|---|
| **YSF hotspot** | The radio is the modem of a YSF (System Fusion) hotspot, with a computer running MMDVMHost or Pi-Star. The hotspot screen lists the recent callers, and a hotspot you stop on the radio stays stopped until you start it again. DM-32UV | [YSF hotspot](docs/user/14-hotspot.md#ysf-hotspot) in the user manual; Settings > Display > Wake on hotspot call |
| **Call history** | The home screen lists the last callers and how long ago each was heard, also while someone talks. Off by default | Settings > Display > Call history |
| **Caller ID size** | Large shows the callsign in the channel name's large font, so you can read it from farther away. DM-32UV. Builds after v26.12.1 always do that outside dual watch, and the setting is for dual watch only | Settings > Display > Caller ID size |
| **YSF call screen** | A received YSF call fills the screen, as a DMR call does. Off by default. DM-32UV. Builds after v26.12.1 show the caller of every call in large letters, without a setting | Settings > Display > YSF call screen (v26.12.1 only) |
| **Code editor themes** | Monokai, Sunburst, Xcode Midnight, Dracula, Solarized Dark, Nord, Gruvbox and One Dark. Dual watch keeps the theme's colors too | Settings > Display > Theme |

Also in this fork:

| Area | What it adds | Where to find it |
|---|---|---|
| **Voice leveling** | Brings quiet and loud digital callers (DMR, YSF, P25, NXDN) to about the same loudness. The radio remembers the last ten callers, so a known caller starts at the right volume. FM is not changed. From RadioFoundry pull request #1008 | Settings > Sound > Voice leveling: Off, Quiet, Normal, Loud, Very loud |
| **Voice EQ** | Five tone presets for digital voice on the speaker | Settings > Sound > Voice EQ: Flat, Clean, Mid, Boost, Max |
| **Dual watch with five slots** | Watch up to five channels instead of two. With three or more, Home is a list with signal bars, the last caller and when they were heard | **#** then **6** (Add slot) on Home |
| **GPS clock** | The date and time from the GPS at the top of the OK menu, with your own offset from UTC | Settings > Location > Time offset |
| **BARF boot screen** | The fork's boot screen, drawn in the colors of your theme | At power-on |
| **More themes** | Seven Night colors and eight two-color Mono themes | Settings > Display > Theme |
| **Screensaver** | Digital rain when the backlight would turn off, in a color you choose. Screensaver time stops it after 5, 15 or 30 minutes and turns the screen off | Settings > Display > Screensaver, Screensaver time |
| **Standby blink** | The green LED blinks every 2, 5 or 10 seconds while the radio is on and idle, so you can see it is on | Settings > Display > Standby blink |
| **Dim during receive** | Keeps the screen at its Brightness setting during a call, instead of going to full brightness (RT3S), as asked in RadioFoundry issue #1122 | Settings > Display > Dim during receive |
| **Fixes** | Choosing a satellite pass stops dual watch or a scan first. The backlight's dim step is at least 10 %, so the RT3S screen no longer goes dark when it dims | |

[CHANGELOG.md](CHANGELOG.md) describes each change in full, with its date and pull request. [FORK.md](FORK.md) is how
the fork works: its branches, its CI and how it merges RadioFoundry.

## Radios this fork releases

This fork releases images for the two radios it is tested on. RadioFoundry supports more radios
([all of them, below](#radios-and-status)): for those, use [radiofoundry.org](https://radiofoundry.org).

| | Baofeng DM-32UV | Retevis RT3S (TYT MD-UV380, MD-UV390) |
|---|---|---|
| Image | `rfoundry-dm32-<version>.bin` | `rfoundry-mduv380-<version>.bin`; for the 10 W MD-UV390 Plus, `rfoundry-mduv380-10w-<version>.bin` |
| Cable | The USB programming cable (the radio has no USB port of its own) | The radio's USB programming cable |
| Keys for flashing | Hold **PTT** and **SK1** while you turn the radio on. The green LED lights (update mode) | Hold **PTT** and **SK1**, the side key above PTT, while you turn the radio on. The screen stays dark (bootloader) |
| Stock firmware file, for the codec | Baofeng's `DM32.01.01.049.bin` | Any supported TYT or Retevis file, such as the RT3S's V219.60 ([the list](docs/spec/codec-mduv380.md#stock-files)) |
| More | [DM-32UV in the user manual](docs/user/23-radios.md#baofeng-dm-32uv) | [MD-UV380 in the user manual](docs/user/23-radios.md#tyt-md-uv380) |

The DM-32UV release also has `rfoundry-dm32-amateur-<version>.bin`, the amateur build these radios run here. It leaves
out features meant for commercial service, such as encryption ([variants](docs/build-config.md#variants)).

## Install

### Before you start

- **Download the firmware** from the [latest release](https://github.com/zyphost/BourneAgainRadioFoundry/releases/latest):
  the image for your radio (table above), its `.json` manifest of the same name and `SHA256SUMS`. To check the
  download, run `sha256sum --check --ignore-missing SHA256SUMS` in the folder that holds them.
- **Get your radio's stock firmware file** (table above) from the radio's manufacturer. DMR voice needs DVSI's AMBE+2
  codec, which this fork never distributes. The web installer or `rfoundry` takes the codec from that file on your
  computer and writes it to the radio. Without it, FM works but DMR voice does not.
- **Back up your codeplug** with the program you use now, such as the manufacturer's CPS. If you come from the stock
  firmware, you need that backup to go back to it.

You can install with RadioFoundry's web installer in a browser, or with `rfoundry` on the command line. Both install
this fork's image only when you give it to them: by default they install RadioFoundry's own builds.

### With the web installer

You need Chrome or Edge on Windows, macOS, Linux or Android.

1. Open RadioFoundry's [web installer](https://radiofoundry.org/flash/index.html) and select **Install**.
2. Under **Radio**, select your radio: Baofeng DM-32UV, or the Retevis RT3S.
3. Under **Build**, open **Use my own firmware build**. Select the `.json` manifest under **Manifest (.json,
   optional)** first, then the image under **Firmware file (.bin)**.
4. Follow the page through the remaining steps. It backs up the radio, asks for the stock firmware file when it needs
   the codec, and tells you when to hold the keys for flashing.
5. Keep the cable plugged in until the page says the installation is complete. The page then shows the version it
   wrote and "DMR voice is ready".

The web installer is RadioFoundry's page. If it offers to send a problem report about this fork's image, don't send it:
report the problem to this fork instead.

### With rfoundry on the command line

You need Python 3.8 or later and git. Install `rfoundry` from a copy of this repository, because the DM-32UV's
flashing route uses scripts from it:

```
git clone --depth 1 https://github.com/zyphost/BourneAgainRadioFoundry.git
cd BourneAgainRadioFoundry
python3 -m venv .venv
.venv/bin/pip install -e tools/rfoundry
```

On Windows, use `.venv\Scripts\pip` and `.venv\Scripts\rfoundry`. On Linux, if `rfoundry` says it can't open the radio,
it prints the udev rule to add; for the DM-32UV's cable, add yourself to the `dialout` group (`sudo usermod -aG dialout
$USER`), then log in again.

Each command below downloads the image from this fork's latest release (`--repo`), checks it, and prints what it will
erase and write. Run it with `--dry-run` first to see that plan without touching the radio, then run it again without
`--dry-run`. `--no-reporting` keeps rfoundry from sending problem reports to RadioFoundry.

**Retevis RT3S.** Connect the radio, then run:

```
.venv/bin/rfoundry flash --release latest --repo zyphost/BourneAgainRadioFoundry --board mduv380 --stock STOCK.bin --no-reporting --dry-run
```

`STOCK.bin` is your TYT or Retevis stock firmware file. For the 10 W MD-UV390 Plus, add `--option POWER=10w`.
`rfoundry` then asks you to turn the radio off and hold **PTT** and **SK1** while you turn it on, and writes when it
finds the bootloader.

**Baofeng DM-32UV, from the stock firmware.** Put the radio in update mode first: unplug the cable, turn the radio
off, hold **PTT** and **SK1**, turn it on (the green LED lights), let go of the keys and plug the cable back in. Then
run:

```
.venv/bin/rfoundry flash --release latest --repo zyphost/BourneAgainRadioFoundry --board dm32 --stock DM32.01.01.049.bin --port /dev/ttyUSB0 --no-reporting --dry-run
```

`--port` is the cable's serial port: `/dev/ttyUSB0` on Linux, `COM3` or similar on Windows. Update mode erases the
whole firmware area, so `rfoundry` writes the codec from the stock file with the firmware.

**Baofeng DM-32UV that already runs this fork or RadioFoundry.** Leave the radio on as usual, with the cable plugged
in, and run the same command. When the radio's firmware offers it, `rfoundry` updates the radio over the cable without
the keys, writes only what changed and keeps the codec already in the radio. Otherwise it asks you to put the radio in
update mode.

**A file you downloaded.** Instead of `--release latest --repo ...`, give the image's path, with its `.json` manifest
next to it: `rfoundry flash rfoundry-dm32-amateur-<version>.bin --board dm32 ...`.

When the radio restarts, `rfoundry` checks the version the radio reports and whether DMR voice is ready.

### Updating

Use the same steps with the newer release. Your channels and settings stay on the radio, and `rfoundry` keeps the
codec already in the radio when it can. Keep `--stock` in the command anyway: `rfoundry` uses the file only when it
needs it.

### Going back

To RadioFoundry's own builds, install from [radiofoundry.org](https://radiofoundry.org). To the stock firmware, see
[Going back to the stock firmware](docs/user/02-installing.md#going-back-to-the-stock-firmware).

## Building

You need make and Python 3.11 or later, plus a compiler for each radio: `csky-elf` GCC 15 for the DM-32UV
(`tools/build-csky-toolchain.sh` builds it) and the Arm GNU Toolchain 15.2 (`arm-none-eabi-gcc`,
`tools/install-arm-toolchain.sh`) for the RT3S. This fork's radios are the board ids `dm32` and `mduv380`:

```
make BOARD=dm32 VARIANT=amateur   # DM-32UV, the amateur build: build/dm32-amateur/rfoundry_dm32.bin
make BOARD=mduv380                # RT3S (5 W): build/mduv380/rfoundry_mduv380.bin
make -C tests/host                # host tests
```

With your stock firmware file in `codecs/`, the build also writes an image with the codec merged in, for your own radio
only: never share it. Toolchains and each radio's flashing route: [building](docs/dev/building.md). The fork's
workflow and CI: [FORK.md](FORK.md).

## Documentation

| | |
|---|---|
| [User manual](docs/user/README.md) | RadioFoundry's manual, with this fork's features added: installing, keys and screens, FM, DMR, YSF, messages, hotspot, settings |
| [CHANGELOG.md](CHANGELOG.md) | Every change this fork makes to RadioFoundry |
| [FORK.md](FORK.md) | How this fork is maintained: branches, numbers it owns, CI, merging RadioFoundry |
| [Developer docs](docs/dev/README.md), [specs](docs/spec/README.md) | Architecture, building, testing, protocols. Everything: [docs/README.md](docs/README.md) |

More about RadioFoundry itself, such as how it interoperates with other radios and software, how it is tested and its
FAQ, is in [RadioFoundry's README](https://github.com/radiofoundry/radiofoundry#readme).

## What RadioFoundry gives you

Everything below is RadioFoundry's work and comes with this fork. On the RT3S, this fork leaves the hotspot out of the
build to make room for its own features.

| Feature | What it does |
|---|---|
| **DMR voice** | Group and private calls, talker alias, basic privacy ([dmr-voice](docs/spec/dmr-voice.md)) |
| **DMR data** | Text messages, wireless zone & channel sharing, ARS, LRRP, call alert, radio check ([dmr-data](docs/spec/dmr-data.md), [zone-share](docs/spec/zone-share.md)) |
| **Emergency** | Alarm, emergency call with hot mic, alerts ([dmr-emergency](docs/spec/dmr-emergency.md)) |
| **FM** | CTCSS/DCS, roger beep, 1750 Hz burst ([radio-features](docs/spec/radio-features.md)) |
| **YSF (System Fusion)** | DN and VW voice, DG-IDs, Rooms through a hotspot and YSF channels in the codeplug ([ysf](docs/spec/ysf.md)) |
| **Dual watch, scan, VFO** | Two channels at once; zone, VFO and dual watch scan that stops for DMR calls in progress; any frequency by hand in FM or DMR ([radio-features](docs/spec/radio-features.md)) |
| **Roaming** | Moves to the strongest repeater of a zone, surveying sites during idle beacons ([dmr-roaming](docs/spec/dmr-roaming.md)) |
| **APRS** | Position, status and messages on FM, positions over DMR to an APRS gateway, KISS TNC ([aprs](docs/spec/aprs.md)) |
| **Hotspot** | The radio is an MMDVM modem over USB, including MMDVM single frequency repeating ([mmdvm-protocol](docs/spec/mmdvm-protocol.md), [sfr](docs/spec/sfr.md)) |
| **USB network** | The radio is a USB network adapter that routes IP over DMR, with a status page, rigctld, KISS over TCP, APRS-IS, mDNS, TFTP and SNMP on the link ([usb-network](docs/spec/usb-network.md), [tcp-services](docs/spec/tcp-services.md)) |
| **Split duplex repeater** | Experimental: two radios on one MMDVM host as a full duplex repeater ([split-duplex](docs/spec/split-duplex.md)) |
| **Programming** | The Codeplug Editor on the web site, or qdmr ([cps-protocol](docs/spec/cps-protocol.md)) |
| **UI** | Designed from first principles, the same on a 128x64 mono LCD or a 240x320 color panel, keypad or knob, with press budgets checked by the host tests ([principles](docs/ux/principles.md), [screens](docs/ux/screens/)) |

What each radio supports is in the [feature matrix](docs/feature-matrix.md). Every feature that costs flash has a

## Radios and status

RadioFoundry's status for every radio it supports. This fork releases images only for the DM-32UV and the RT3S
([Radios this fork releases](#radios-this-fork-releases)); for the others, use [radiofoundry.org](https://radiofoundry.org).

<!-- generated: tools/boards.py docs radios; edit boards/*/board.toml [status] and docs/spec/radios.md -->
| Radio | Builds | Host tests | On the radio | Support |
|---|:---:|:---:|:---:|---|
| [Baofeng DM-32UV](docs/testing/dm32-bringup.md) | ● | ● | ● | FM and DMR voice both ways, CTCSS/DCS, APRS both ways, GPS, the hotspot and each split duplex half work on air. Open: both slots through a duplex hotspot. |
| [Baofeng DM-1701](docs/spec/hardware-dm1701.md), Retevis RT84 | ● | ● | ● | FM, DMR voice and data, text messages, alerts, emergency, scan, the hotspot, single frequency repeating, each split duplex half and the USB network services work on air. Open: standalone SFR and a two-radio split duplex pair. |
| [Baofeng DM-1801 Pro](docs/testing/dm1801pro-bringup.md) | ● | ● | ● | FM with CTCSS/DCS, DMR voice with the radio's own codec, DMR data and text, the hotspot, single frequency repeating, the PPP network services and each split duplex half work on air. Open: VHF transmit and VOX. |
| [Radioddity DB25-D PRO](docs/spec/hardware-db25d.md), Kydera CDR-300UV (mobile) | ● | ● | ● | FM and DMR voice both ways, the hotspot, the DMR VFO, the PPP network services, cable programming and settings storage work on the radio. The older FD6818 batches run the same image, untested on a radio. Open: the Retevis RT73. |
| [TYT MD-380](docs/testing/md380-bringup.md), MD-390, Retevis RT3 | ● | ● | ● | FM with CTCSS both ways, DMR voice and SMS in simplex and through a repeater or hotspot on either slot, P25 (conventional and trunked), NXDN and YSF voice, and codeplug and ID database programming work on a UHF radio. Open: DCS, the tone deviation and the untested VHF image. |
| [TYT MD-UV380](docs/testing/mduv380-bringup.md), MD-UV390, Retevis RT3S, MD-UV390 Plus 5 W, MD-UV390 Plus 10 W | ● | ● | ● | Built on the UV380 family code, with the MD-UV380's keys, display, power tables and GPS. Run on radios by community testers. |
| [TYT MD-9600](docs/spec/hardware-md9600.md), Retevis RT90 (mobile) | ● | ● | ● | One image serves every board revision. On a V1-V3 radio, FM and DMR on both bands, DMR voice and data, text messages, roaming, scan, dual watch, APRS, the hotspot, each split duplex half and the USB network services work on air, with every power level measured on both bands. V4A/V5 boards are detected; on older boards the radio asks for the revision once. Open: V4 boards have not run on a radio, one V4A/V5 report has DMR transmit dropping out (#750), and SFR loses inbound voice frames. |
| Radioddity GD-88, Kydera DR-880UV | ● | ● | ◐ | Broadcast FM receive, analog FM, DMR voice and data, P25 Phase 1+2 and NXDN voice, dual watch on the second receiver, transmit, saved settings and the host link work on the radio. Open: a wattmeter check of the power levels. |
| AnyTone AT-D578UV, AT-D578UV PRO, AT-D578UV PLUS (mobile) | ● | ● | ◐ | FM, DMR voice, text messages and positions, P25 and NXDN voice, dual watch, GPS and the flash stub work on the GD32F303 radios. Open: air band AM on a radio with the KTMicro receiver. The AT32 radios take the d578uva beta build. |
| [Retevis RT10](docs/spec/hardware-rt10.md) | ● | ● | ● | Boots from the boot ROM with the host link, stub entry, the watchdog and the crash log. FM receive with CTCSS/DCS decode, FM transmit, DMR transmit and receive with the radio's own codec, P25 (conventional and trunked, Phase 1 and 2), NXDN, YSF and DMR Tier III trunking on stored channels, and APRS transmit work on the radio. |
| [Baofeng DM-36](docs/spec/hardware-dm36.md), DM36UV, DM36PRO, DM36 PLUS, DM36Ultra, MD36UV, AT36D, GT36D | ● | ● | ◐ | Boot and debug link verified over the programming cable. Two-way FM and DMR voice checks are pending on this build. |
| AnyTone AT-D878UV, AT-D878UV Plus, AT-D878UVII Plus, AT-D868UV v2b (96 KB RAM) | ◐ | ◐ | ◐ | In progress ([#391](https://github.com/radiofoundry/radiofoundry/pull/391)). FM, DMR, GPS, APRS, display, keys, settings, codeplug, USB programming and beeps work on the AT-D878UV; AT-D868UV v2b is untested. Open: Bluetooth. |
| Radioddity GD-77 / GD-77S, TYT MD-760, Baofeng DM-1801 (2018-2021) / DM-860, RD-5R | ◐ | ◐ | ◐ | In progress ([#181](https://github.com/radiofoundry/radiofoundry/pull/181)). 128x64 UI, keys, power, FM receive and DMR data work. Open: transmit, codec and update path on a radio (the DM-1801 v2 / DR-1801UV and the DM-1801 Pro are different hardware). |
| AnyTone AT-D890UV, BTECH DA-7X2 / DA-7X2 PRO, BridgeCom Maverick / Maverick Pro | ◐ | ◐ | ◐ | In progress ([#2009](https://github.com/radiofoundry/radiofoundry/pull/2009)). Partly tested on a radio. DA-7X2 (#639) and Maverick (#871) are the same radio. |
| AnyTone AT-D168UV / AT-D168UV PRO, Radioddity GD-168 / GD-168 PRO | ◐ | ◐ | ◐ | In progress ([#2129](https://github.com/radiofoundry/radiofoundry/pull/2129)). Partly tested on a radio. GD-168 (#743) is the same radio. |
| TYT MD-2017 / Retevis RT82 | ◐ | ◐ | ○ | In progress ([#297](https://github.com/radiofoundry/radiofoundry/pull/297)). Builds on the UV380 family with the MD-2017's pins, keys, navigation ring and second AT1846S; second receiver rests. Open: every function on air. |
| Radioddity DB40-D, Kydera CDR-700UV (mobile) | ○ | ○ | ○ | Planned. Hardware needed. Dual HR_C7000-class SoCs (A and B); follows the GD-88 port. |
| AnyTone AT-D868UV (64 KB RAM) | ○ | ○ | ○ | Planned. Follows the AT-D878UV port; needs a build that fits 64 KB RAM. |
| BTECH DMR-6X2 / DMR-6X2 PRO, Alinco DJ-MD5, Radioddity GD-AT10G | ○ | ○ | ○ | Planned. Follows the AT-D878UV port. |
<!-- end generated -->

● done&nbsp;&nbsp; ◐ partly, or only in the linked pull request so far&nbsp;&nbsp; ○ not yet

- **What has been checked on the air**, per feature and per radio: [on-air coverage](docs/testing/on-air-coverage.md)
  and the [feature matrix](docs/feature-matrix.md#checked-on-each-radio). "Host-tested" means it works against
  simulated chips, not yet on air.
- **Check TX frequency** against an external reference (counter, service monitor or MMDVMCal) before relying on it:
  accuracy comes from each radio's factory calibration, and one MD-380 measured 1.9 kHz high
  ([#108](https://github.com/radiofoundry/radiofoundry/issues/108)).
- The chips in each radio: [docs/spec/radios.md](docs/spec/radios.md).

## Clean room and licensing

This fork follows the same rules as RadioFoundry, and its own changes are MIT licensed too. RadioFoundry is MIT licensed ([LICENSE](LICENSE)) and a clean-room project: code is written from prose specs, datasheets and
public standards, independent of earlier radio firmwares. No GPL code, no non-commercial code, no vendor SDKs. The
rules and checks: [docs/CLEANROOM.md](docs/CLEANROOM.md). Third-party code in `third_party/` (FreeRTOS, TinyUSB, ST's
HAL and CMSIS) keeps its own permissive license ([LICENSES/](LICENSES/)). So do the few files in the tree ported from
permissively licensed code, each under its original notice: the full-rate voice decoder's dequantizer and tables come
from mbelib (ISC). One file is under a stricter license: the SCT3258 boot block
([drivers/modem/sct/sct3258_boot.c](drivers/modem/sct/sct3258_boot.c), BSD-3-Clause-Attribution): every copy, source
or binary, carries its notice and acknowledgment. To build on RadioFoundry in
another project: [using RadioFoundry in your project](FORKING.md).

## Acknowledgements

This firmware is RadioFoundry's work first. Thanks to the RadioFoundry maintainers and contributors
([AUTHORS](AUTHORS), [contributors](https://github.com/radiofoundry/radiofoundry/graphs/contributors)), and to the
authors of the RadioFoundry pull requests this fork took before RadioFoundry merged them: #1008 (voice leveling, by
dbehnke), and #1358, #999 and #1059 (YSF, by lycanananas).

RadioFoundry's own acknowledgements, which hold for this fork too:

RadioFoundry builds on years of community work that opened these radios up. None of that code is in RadioFoundry (see above), but
the reverse engineering and documentation behind it made this project possible. Thanks to:

- Travis Goodspeed KK4VCZ and the md380tools contributors, for the first open work on the MD-380 family.
- Warren Merkel KD4Z, for md380tools-vm and for support of the open DMR software development community.
- Roger Clark VK3KYY, Kai Ludwig DG4KLU, Daniel Caujolle-Bert F1RMB and the OpenGD77 contributors, for open
  firmware on the GD-77, MD-UV380, DM-1701, MD-9600 and others.
- The OpenRTX team, for their hardware documentation.
- The OpenDM32 project, for its DM-32UV research.
- Jonathan Naylor G4KLX and the MMDVM and MMDVMHost contributors, for open hotspots and repeaters.
- Cort Buffington N0MJS and the HBlink contributors, for open DMR networking.
- Hannes Matuschek DM3MAT and the qdmr contributors, for qdmr, which RadioFoundry radios work with.

And to the author of mbelib, whose ISC-licensed decoder the full-rate voice decoder's dequantizer is ported from.

## Contributing

Bug reports about this fork's images belong here. Changes that would help RadioFoundry on every radio are best sent to
[RadioFoundry](https://github.com/radiofoundry/radiofoundry) itself ([contributing](docs/dev/contributing.md)). Changes
to this fork follow [FORK.md](FORK.md): read [docs/CLEANROOM.md](docs/CLEANROOM.md) first, keep radio-specific code out
of `core/` and put anything that costs flash behind a `CONFIG_` switch. To build on this code in your own project, see
[FORKING.md](FORKING.md).

## Layout

| Path | What |
|---|---|
| `core/` | Radio-independent code: DMR stack (`core/dmr`), radio state machine (`core/radio`), UI (`core/ui`), hotspot, host link, codeplug, settings, CPS, debug link |
| `hal/` | Interfaces the core uses (modem, RF, audio, codec, flash, display, input), and the `board_t` descriptor |
| `drivers/` | Chip drivers shared across radios |
| `platform/` | Per-SoC startup, clocks, interrupts and RTOS glue (`stm32f4`, `hrc7000`) |
| `boards/` | One directory per radio: board descriptor, pins, feature defaults, linker script, codec hosting |
| `boot/` | BL2s in front of the application, for radios whose loader starts it directly (`boot/db25d`, `boot/gd88`, `boot/gd88b`; the common part in `boot/hrc7000`) |
| `config/` | Build-time feature switches |
| `third_party/` | Permissively licensed upstream code, as submodules (FreeRTOS, ST HAL and CMSIS, TinyUSB) |
| `tools/` | Flashing (`rfoundry`), release packaging, codec merge, CPS client, debug link client (`rfoundry_debug.py`), CI, SDR bench tools |
| `tests/host/` | Unit and SIL tests, the UI simulator (`tests/host/sim`) |
| `tests/hil/` | HIL tests: pytest against a radio and the SDR bench |
| `docs/spec/` | Behavior, hardware facts and protocols; `gotchas.md` indexes past bugs, one page per subsystem in `gotchas/` |
| `docs/ux/` | UI principles, flows, the screenshot gallery |
| `docs/user/`, `docs/dev/`, `docs/testing/` | User manual (built to PDF on release tags), developer documentation, test procedures |
