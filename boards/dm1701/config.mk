# SPDX-License-Identifier: MIT
# Copyright (c) 2026 The RadioFoundry Authors
# DM-1701 feature defaults (config/features.mk lists them all). 720 KB for code and read-only data: flash sectors 3-9,
# 0x0800C000 to 0x080BFFFF; the codec runs in place in sectors 10 and 11, which the app never links into
# (boards/dm1701/memory.ld, docs/spec/codec-dm1701.md). docs/feature-matrix.md has the image's size
# 160x120 display. The fault trace, the large font and LTO follow the platform (platform/stm32f4/config.mk)
# APRS receive takes the HR_C6000's FM receive audio from the I2S stream (docs/spec/aprs.md 5.3). The iGate (RF to
# APRS-IS through tools/aprs_gate.py, 1.9 KB) is off by default
CONFIG_APRS_IGATE ?= n
# SNMP (about 7 KB), rig control over the network (rigctld, about 4 KB) and the split duplex repeater (about 18 KB) are
# off by default: since P25 trunking and Phase 2 came in, the app region holds YSF, the soft modem's receive options and
# the single frequency repeater only without them. Web control stays. A build that wants one turns it on and makes room
# elsewhere, CONFIG_YSF=n or CONFIG_LANG_ES=n (docs/user/23-radios.md)
CONFIG_SNMP ?= n
CONFIG_NET_RIGCTL ?= n
CONFIG_HOTSPOT_SPLIT ?= n
# Tier III telephone calls through a site's telephone gateway (about 3.5 KB) are off by default too: the app region has
# no room left for them beside the rest. Trunking itself stays
CONFIG_DMR_TRUNK_GW ?= n
# This fork (FORK.md): voice leveling and voice EQ are off by default here: with them the image ran 1,024 bytes over
# the app region (144 bytes with leveling alone)
CONFIG_RX_AGC ?= n
CONFIG_VOICE_EQ ?= n
# ... and the watch slots (about 10 KB): dual watch stays upstream's two channels here. With YSF on, as upstream has it
# since the 2026-12-17 sync, the image ran 1,704 bytes over the app region with them
CONFIG_WATCH_SLOTS ?= n
# ... and audio linking (USRP, about 3.3 KB; the maximal build still has it) and Caller ID size: with
# them the image ran 3,540 bytes over the app region after the 2026-12-21 sync
CONFIG_NET_USRP ?= n
# This fork's (FORK.md): the TFTP codeplug server (about 8 KB) is off by default too. With it the image runs over the app
# region since the sync of 2026-12-27
CONFIG_TFTP ?= n
CONFIG_BIG_CALLER ?= n
# ... and the YSF hotspot (about 5 KB): with it the image ran 3,120 bytes over the app region (the maximal build has it)
CONFIG_HOTSPOT_YSF ?= n
# ... and the hotspot's recent callers and Wake on hotspot call: with them the bench-diag CI extra ran 356 bytes over the
# app region, 188 without the wake alone (the maximal build has both)
CONFIG_HOTSPOT_WAKE ?= n
CONFIG_HOTSPOT_HISTORY ?= n
# tools/ci.sh's maximal configuration links the third-party code with LTO too (about 3 KB smaller): with this fork's
# features (CHANGELOG.md), a build with every switch on no longer fits the app region without it
# P25 trunking (about 14 KB) is on by default but out of the maximal build, which ran past the app region with it
MAXIMAL_VARS := LTO=1 LTO_3P=1 CONFIG_P25_TRUNK=n
# Left out of tools/ci.sh's maximal configuration: PPP stands in for the USB network adapter on UART-only radios
# (docs/spec/ppp.md), and this one has the adapter; the APRS iGate is off by default (above); French, off by default, so
# that the maximal build keeps satellite tracking and still fits the app region, and Italian, off by default too, for
# YSF and the soft modem's options (about 20 KB; the HR_C7000 radios' maximal builds keep Italian); Chinese stays out
# too (its glyph table does not fit beside the rest); SNMP, rig control and split duplex, off by default (above), stay
# out as well, and so do smooth text and the larger text that needs it and trunked telephone calls, off by default too
MAXIMAL_SKIP := NET_PPP APRS_IGATE LANG_FR LANG_PT LANG_DEFAULT_PT LANG_IT LANG_DEFAULT_IT LANG_ZH LANG_DEFAULT_ZH SNMP NET_RIGCTL HOTSPOT_SPLIT FONT_AA \
	DMR_TRUNK_GW
# This fork (FORK.md): voice leveling, voice EQ, the watch slots and Caller ID size are off by default
# here (above); P25 trunking is turned off by MAXIMAL_VARS
MAXIMAL_SKIP += RX_AGC VOICE_EQ WATCH_SLOTS BIG_CALLER P25_TRUNK P25_PHASE2

# What the radio's hardware can't do, one switch per line with the reason (tools/boards.py checks there is one;
# docs/build-config.md, "Unsupported, not written, unconfirmed"): ci's maximal configuration leaves these off
BOARD_UNSUPPORTED += FONT_XL	# the 160x120 panel is too small for the large font (it is for 240 px and wider)
BOARD_UNSUPPORTED += FONT_BIG	# the 9x18 font is drawn only on panels 220 px and wider; this one is 160x120
CONFIG_AM_RX ?= n
BOARD_UNSUPPORTED += AM_RX	# no air band receiver: the AT1846S is FM only (docs/spec/airband-and-broadcast.md)
CONFIG_BCAST_FM ?= n
BOARD_UNSUPPORTED += BCAST_FM	# no broadcast receiver (docs/spec/airband-and-broadcast.md)
BOARD_UNSUPPORTED += NAND_STORAGE	# the data flash is a 16 MB SPI NOR (docs/spec/hardware-dm1701.md, the overview)
BOARD_UNSUPPORTED += VIBRATE	# no vibration motor (docs/user/23-radios.md, What the DM-1701 lacks)
BOARD_UNSUPPORTED += BT	# no Bluetooth module
BOARD_UNSUPPORTED += BT_AUDIO	# no Bluetooth module
BOARD_UNSUPPORTED += BT_HOSTLINK	# no Bluetooth module
BOARD_UNSUPPORTED += BT01	# no Bluetooth module
BOARD_UNSUPPORTED += SPEAKER_SELECT	# no speaker besides the one in the radio
BOARD_UNSUPPORTED += FAULT_TRACE	# needs a host UART: the host port is USB, and the one UART is the GPS line
# GPS stays on: no module from the factory, but owners fit one on PA10 / PA9 (hardware-dm1701.md 14.2). Detected at run
# time in the background: a radio without one stops listening after 5 s of silence

# Chinese (CONFIG_LANG_ZH, docs/build-config.md): a line of it needs 16 px, and this class draws its words in the 6x12
# font, so core/ui/ui_screens.c moves lists, labels, the strip, the hints and the text pages up to the 8x16 font while a
# wide language is in use; Home then has no room for the zone line and a list shows 5 rows instead of 7 on the 160x120
# panel (docs/spec/ui.md 2.5). Off by default like on every radio. Its glyph table (about 27 KB, docs/feature-matrix.md)
# is far smaller than the old GB2312 one: the `chinese` CI extra builds it beside the default build
#
#	make BOARD=dm1701 CONFIG_LANG_ZH=y CONFIG_LANG_DEFAULT_ZH=y CONFIG_SATELLITE_TLE=n CONFIG_NXDN=n CONFIG_SNMP=n \
#		CONFIG_SCREENSAVER=n CONFIG_P25_TRUNK=n
#
# board.toml's "chinese" ci extra builds exactly that. The web flasher offers Chinese to a browser that asks for it
# (docs/user/02-installing.md); the build keeps Spanish, and leaves out satellite tracking, NXDN, SNMP and this fork's
# screensaver to make room for the glyph table beside YSF (docs/user/23-radios.md)
