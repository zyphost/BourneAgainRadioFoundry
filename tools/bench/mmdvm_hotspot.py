#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 The RadioFoundry Authors
"""
Adapted from our earlier bench tool hotspot_test.py.

Talk to the radio under test as an MMDVM modem (the public MMDVM serial protocol, as a standard host drives a modem), for
bench tests of its hotspot and single frequency repeater (SFR) modes (CONFIG_HOTSPOT, CONFIG_SFR).

    mmdvm_hotspot.py [--port /dev/tty.usbmodemXXXX | --udp 192.168.x.y:3334 [--local :3335]]
                     --freq MHZ --cc CC [--power 12] [--seconds 20] [--simplex | --sfr]
                     [--debug flags,framing[,reg10[,reg12[,rssiMin[,reg11[,flags2]]]]]]
                     [--json]
    mmdvm_hotspot.py --port ... --freq MHZ --ysf FILE [--power 12] [--seconds 20] [--json]

What it does: SET_FREQ, SET_CONFIG (simplex flag set with --simplex, the default; duplex with RX = TX with --sfr,
which is how our firmware's SFR is turned on: core/dmr/sfr.c sfrMmdvmTrigger), SET_MODE DMR; then GET_STATUS every
250 ms, logging every frame the radio sends up (DMR_DATA1/2, DMR_LOST1/2, NAK) and status changes, for --seconds.

--ysf FILE (CONFIG_HOTSPOT_YSF, docs/spec/mmdvm-protocol.md 2.15): a YSF session instead. SET_FREQ, then SET_CONFIG
for simplex with YSF alone (7.8), then FILE's frames as YSF_DATA, one each 100 ms and only while the status' YSF space
is above 1. FILE is a dibit file as `ysftool.py gen` writes it: 120 bytes a frame, the preamble ahead of the header not
sent (the radio sends its own). YSF_DATA and YSF_LOST coming up are logged for --seconds.

Transports: --port is a serial port (USB CDC ACM, 115200 8N1, the standard MMDVM link). --udp is MMDVMHost's UDP
modem transport (MMDVMHost [Modem] Protocol=udp, ModemAddress / ModemPort; also what the bench gateway's UDP port speaks), for a
radio that offers MMDVM over a USB network interface; optional.

Our MMDVM extensions (RadioFoundry, not part of MMDVM; only sent / parsed when asked):
  * vendor command 0xD5 (--debug): SFR experiment switches, payload flags, framing, reg10, reg12, rssiMin, reg11,
    flags2 (drivers/modem/hrc6000/sfr_glue/hrcSfr.h hrcSfrDebugSet; HRC_SFR_DEBUG_* and HRC_SFR_DEBUG2_* bits);
  * extra GET_STATUS bytes from frame offset 13 on: the SFR counters (hrcSfrDebug_t, same header). Printed as
    DEBUG lines when present (the status reply is longer than 13 bytes).
"""
import argparse
import json
import os
import socket
import threading
import time

from mmdvm_cmd import (FRAME_START, GET_VERSION, GET_STATUS, SET_CONFIG, SET_MODE, SET_FREQ, DMR_DATA1,  # noqa: F401
                       DMR_LOST1, DMR_DATA2, DMR_LOST2, DMR_SHORTLC, DMR_START, DMR_ABORT, YSF_DATA, YSF_LOST, ACK, NAK,
                       RFOUNDRY_SFR_DEBUG)
NAMES = {GET_VERSION: "VERSION", GET_STATUS: "STATUS", SET_CONFIG: "SET_CONFIG", SET_MODE: "SET_MODE",
         SET_FREQ: "SET_FREQ", DMR_DATA1: "DMR_DATA1", DMR_LOST1: "DMR_LOST1", DMR_DATA2: "DMR_DATA2",
         DMR_LOST2: "DMR_LOST2", DMR_SHORTLC: "DMR_SHORTLC", DMR_START: "DMR_START", DMR_ABORT: "DMR_ABORT", ACK: "ACK",
         YSF_DATA: "YSF_DATA", YSF_LOST: "YSF_LOST", NAK: "NAK", RFOUNDRY_SFR_DEBUG: "RFOUNDRY_SFR_DEBUG"}

# hrcSfrDebug_t (drivers/modem/hrc6000/sfr_glue/hrcSfr.h), from GET_STATUS frame offset 13. (name, length, hex?)
SFR_STATUS = [
    ("txInterrupts", 1, 0), ("burstsWritten", 1, 0), ("rxBursts", 1, 0), ("rxRepeated", 1, 0),
    ("sendRejected", 1, 0), ("switchSkipped", 1, 0), ("sysAfterTsMs", 1, 0), ("txAfterTsMs", 1, 0),
    ("burstOnMs", 1, 0), ("tsPeriodMs", 1, 0), ("reg42Rx", 1, 1), ("state", 1, 1), ("flags", 1, 1),
    ("uplinkOverflow", 1, 0), ("reg42Tx", 1, 1), ("rxEcho", 1, 0), ("rxIgnored", 1, 0), ("rxDuplicate", 1, 0),
    ("lastRx", 1, 1), ("lastRxCC", 1, 1), ("txSwitch10us", 1, 0), ("rxSwitch10us", 1, 0), ("reg10", 1, 1),
    ("reg12", 1, 1), ("rxIgnoredCC", 1, 0), ("rxIgnoredSync", 1, 0), ("rxIgnoredNoCrc", 1, 0),
    ("rejectedType", 1, 1), ("rejected", 12, 1), ("rxWeak", 1, 0), ("lastRssi", 1, 1), ("rssiMin", 1, 1),
    ("rereadDiffers", 1, 0), ("pendingWas", 1, 1), ("pendingIs", 1, 1), ("rawKinds", 1, 1), ("rawArea", 1, 1),
    ("rawData", 1, 0), ("rawVoiceA", 1, 0), ("rawEmb", 1, 0), ("rawNone", 1, 0), ("rxEchoContent", 1, 0),
    ("raw", 33, 1), ("rxLcRebuilt", 1, 0), ("rxNoCall", 1, 0), ("spiFail", 1, 0), ("reg56", 1, 1),
    ("reg57", 1, 1), ("outAtReject", 1, 0), ("outAtRebuild", 1, 0), ("reg11", 1, 1), ("flags2", 1, 1),
    ("headerAsVoiceA", 1, 0), ("voiceAWas", 1, 1), ("voiceAIs", 1, 1), ("rxSameSlot", 1, 0),
    ("headerFilled", 1, 0), ("staleVoice", 1, 0), ("resyncs", 1, 0), ("outOfStepMs", 1, 0), ("relocks", 1, 0),
    ("lateEntryHeld", 1, 0), ("dataHeld", 1, 0), ("hangCut", 1, 0), ("rxDataEcho", 1, 0),
]
SFR_STATUS_OFFSET = 13

YSF_FRAME_BYTES = 120           # a YSF frame as on air (ysf.md 2)
YSF_FRAME_S = 0.1               # its air time
YSF_STALL_S = 5.0               # no room for this long: give up on the file
# SET_CONFIG's payload for a YSF session: simplex, YSF alone (docs/spec/mmdvm-protocol.md 7.8)
YSF_CONFIG = bytes.fromhex("80 04 0A 00 80 80 01 00 80 80 80 80 80 80 80 80 04 80 80 05 05 00 00")


def frame(cmd: int, payload: bytes = b"") -> bytes:
    return bytes([FRAME_START, len(payload) + 3, cmd]) + payload


def parse_sfr_status(d: bytes):
    """Our SFR counters from a GET_STATUS reply (whole frame), or None when the radio sent none."""
    if len(d) <= SFR_STATUS_OFFSET:
        return None
    out, i = {}, SFR_STATUS_OFFSET
    for name, n, hx in SFR_STATUS:
        if i + n > len(d):
            break
        v = d[i:i + n]
        out[name] = v.hex() if n > 1 else (f"{v[0]:02X}" if hx else v[0])
        i += n
    return out


class Transport:
    """One MMDVM link: a serial port or the UDP modem transport. recv() returns whole frames or None."""

    def __init__(self, port: str = None, udp: str = None, local: str = ":3335"):
        self.buf = bytearray()
        if udp:
            host, p = udp.rsplit(":", 1)
            lhost, lp = local.rsplit(":", 1)
            self.peer = (host, int(p))
            self.s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
            self.s.bind((lhost, int(lp)))
            self.s.settimeout(0.05)
            self.ser = None
        else:
            import serial
            self.ser = serial.serial_for_url(port, 115200, timeout=0.05)    # a device or a URL (rfc2217://)
            try:    # an FTDI cable passes received bytes on after 1 ms, not 16 (Linux only)
                self.ser.set_low_latency_mode(True)
            except (AttributeError, NotImplementedError, OSError, ValueError):
                pass
            self.s = None

    def send(self, b: bytes) -> None:
        if self.s is not None:
            self.s.sendto(b, self.peer)
        else:
            self.ser.write(b)

    def recv(self):
        if self.s is not None:
            try:
                return self.s.recv(600)
            except socket.timeout:
                return None
        while True:
            # Serial: resynchronize on FRAME_START, then wait for the length byte's worth
            while self.buf and self.buf[0] != FRAME_START:
                del self.buf[0]
            if len(self.buf) >= 2 and len(self.buf) >= self.buf[1]:
                n = self.buf[1]
                out = bytes(self.buf[:n])
                del self.buf[:n]
                return out
            chunk = self.ser.read(max(1, self.ser.in_waiting))
            if not chunk:
                return None
            self.buf += chunk

    def close(self) -> None:
        if self.s is not None:
            self.s.close()
        else:
            self.ser.close()


def config_payload(cc: int, simplex: bool) -> bytes:
    cfg = bytearray(23)
    cfg[0], cfg[1], cfg[2], cfg[3] = (0x80 if simplex else 0x00), 0x02, 10, 2   # simplex/duplex, DMR, 100 ms, DMR
    cfg[4], cfg[5], cfg[6], cfg[7], cfg[8], cfg[10], cfg[13], cfg[14] = 128, 128, cc, 0, 128, 128, 128, 128
    return bytes(cfg)


def freq_payload(hz: int, power: int) -> bytes:
    return b"\x00" + hz.to_bytes(4, "little") * 2 + bytes([power]) + hz.to_bytes(4, "little")


def ysf_frames(path: str) -> list:
    """The frames of a `ysftool.py gen` dibit file, without the preamble (idle symbols) ahead of the header"""
    with open(path, "rb") as f:
        data = f.read()
    if len(data) % YSF_FRAME_BYTES:
        raise ValueError(f"{path}: not a whole number of {YSF_FRAME_BYTES}-byte frames")
    frames = [data[i:i + YSF_FRAME_BYTES] for i in range(0, len(data), YSF_FRAME_BYTES)]
    while frames and frames[0] == b"\x77" * YSF_FRAME_BYTES:
        del frames[0]
    if not frames:
        raise ValueError(f"{path}: no YSF frames")
    return frames


class MmdvmLink:
    """The radio as a standard host's modem: configured, polled every 250 ms, everything it sends recorded."""

    def __init__(self, transport: Transport, freq_hz: int, cc: int, power: int, simplex: bool = True,
                 debug: bytes = None, log=None, ysf: bool = False):
        self.t = transport
        self.frames = []            # (t, cmd, bytes) of everything but ACKs and status
        self.naks = []
        self.space = [0, 0]
        self.ysf = ysf
        self.ysf_space = 0
        self.flags = 0
        self.sfr = None
        self.status_raw = None
        self.lock = threading.Lock()
        self.stop = False
        self.log = log or (lambda *a: None)
        cmds = [(SET_FREQ, freq_payload(freq_hz, power))]
        if ysf:
            cmds.append((SET_CONFIG, YSF_CONFIG))
        else:
            cmds += [(SET_CONFIG, config_payload(cc, simplex)), (SET_MODE, b"\x02")]
        if debug:
            cmds.append((RFOUNDRY_SFR_DEBUG, debug))
        for cmd, p in cmds:
            self.t.send(frame(cmd, p))
            time.sleep(0.15)
        threading.Thread(target=self._loop, daemon=True).start()
        time.sleep(1.0)

    def send(self, b: bytes) -> None:
        self.t.send(b)

    def _loop(self):
        next_status = 0.0
        while not self.stop:
            now = time.monotonic()
            if now >= next_status:
                self.t.send(frame(GET_STATUS))
                next_status = now + 0.25
            d = self.t.recv()
            if not d or len(d) < 3:
                continue
            cmd = d[2]
            with self.lock:
                if cmd == GET_STATUS and len(d) >= 9:
                    self.flags, self.space = d[5], [d[7], d[8]]
                    if len(d) > 9:
                        self.ysf_space = d[9]
                    if d[3:13] != self.status_raw:
                        self.status_raw = d[3:13]
                        self.log("STATUS", d[3:13].hex(), f"flags {d[5]:02X} space1 {d[7]} space2 {d[8]}"
                                 + (f" ysf {self.ysf_space}" if self.ysf else ""))
                    sfr = parse_sfr_status(d)
                    if sfr is not None and sfr != self.sfr:
                        self.sfr = sfr
                        self.log("DEBUG", " ".join(f"{k}={v}" for k, v in sfr.items()))
                elif cmd == NAK:
                    self.naks.append((time.monotonic(), d[3] if len(d) > 3 else -1, d[4] if len(d) > 4 else 0))
                    self.log("NAK", d[3:].hex())
                elif cmd != ACK:
                    self.frames.append((time.monotonic(), cmd, d))
                    if cmd in (DMR_DATA1, DMR_DATA2):
                        self.log(NAMES[cmd], f"control {d[3]:02X}", "rssi", d[37:].hex())
                    elif cmd == YSF_DATA and len(d) > 4 + YSF_FRAME_BYTES:
                        self.log(NAMES[cmd], f"control {d[3]:02X}", d[4:4 + YSF_FRAME_BYTES].hex(),
                                 "rssi", d[4 + YSF_FRAME_BYTES:].hex())
                    else:
                        self.log(NAMES.get(cmd, hex(cmd)), d[3:].hex())

    def mark(self):
        with self.lock:
            return len(self.frames), len(self.naks)

    def since(self, mark):
        with self.lock:
            return self.frames[mark[0]:], self.naks[mark[1]:]

    def take_space(self, slot: int = 2) -> bool:
        with self.lock:
            if self.space[slot - 1] > 1:
                self.space[slot - 1] -= 1     # one less per frame until the next status
                return True
            return False

    def take_ysf_space(self) -> bool:
        with self.lock:
            if self.ysf_space > 1:
                self.ysf_space -= 1
                return True
            return False

    def transmitting(self) -> bool:
        with self.lock:
            return bool(self.flags & 0x01)


def send_ysf(link: MmdvmLink, frames: list) -> int:
    """frames as YSF_DATA at their air pace, each only while there is room; how many went out"""
    due = last = time.monotonic()
    sent = 0
    while sent < len(frames) and time.monotonic() - last < YSF_STALL_S:
        now = time.monotonic()
        if now >= due and link.take_ysf_space():
            link.send(frame(YSF_DATA, b"\x00" + frames[sent]))
            sent += 1
            # the pace starts again after a wait for room: no frames in a clump to catch up
            due, last = (due if now - due < YSF_FRAME_S / 2 else now) + YSF_FRAME_S, now
        time.sleep(0.005)
    return sent


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--port", default=None, help="serial port of the radio's USB CDC MMDVM link")
    ap.add_argument("--udp", default=None, help="host:port of an MMDVM UDP modem (optional transport)")
    ap.add_argument("--local", default=":3335", help="local host:port for --udp")
    ap.add_argument("--freq", type=float, default=os.environ.get("RFOUNDRY_BENCH_FREQ"), required="RFOUNDRY_BENCH_FREQ" not in os.environ,
                    help="MHz ($RFOUNDRY_BENCH_FREQ): the rig's test frequency, no default")
    ap.add_argument("--cc", type=int, default=os.environ.get("RFOUNDRY_BENCH_CC"),
                    help="color code ($RFOUNDRY_BENCH_CC), no default; not used with --ysf")
    ap.add_argument("--power", type=int, default=12, help="SET_FREQ RF level 0-255")
    ap.add_argument("--seconds", type=float, default=20)
    mode = ap.add_mutually_exclusive_group()
    mode.add_argument("--simplex", action="store_true", help="normal simplex hotspot (default)")
    mode.add_argument("--sfr", action="store_true", help="duplex with RX = TX: our SFR mode")
    mode.add_argument("--ysf", metavar="FILE", help="a YSF session, sending the frames of this `ysftool.py gen` file")
    ap.add_argument("--debug", default=None, help="our 0xD5 extension: hex bytes, e.g. 04,00")
    ap.add_argument("--json", action="store_true", help="log lines as JSON")
    args = ap.parse_args()
    if not (args.port or args.udp):
        ap.error("give --port (USB CDC serial) or --udp host:port")
    if args.cc is None and not args.ysf:
        ap.error("give --cc (or $RFOUNDRY_BENCH_CC)")
    if args.ysf and args.debug:
        ap.error("--debug is for --sfr, not --ysf")
    try:
        frames = ysf_frames(args.ysf) if args.ysf else None
    except (OSError, ValueError) as e:
        ap.error(str(e))        # before the port opens: a bad file must not start a session

    t0 = time.monotonic()

    def log(*a):
        if args.json:
            print(json.dumps({"t": round(time.monotonic() - t0, 3), "what": a[0], "text": " ".join(map(str, a[1:]))}),
                  flush=True)
        else:
            print(f"{time.monotonic() - t0:7.3f}", *a, flush=True)

    debug = bytes(int(x, 16) for x in args.debug.split(",")) if args.debug else None
    link = MmdvmLink(Transport(args.port, args.udp, args.local), int(round(args.freq * 1e6)), args.cc, args.power,
                     simplex=not args.sfr, debug=debug, log=log, ysf=frames is not None)
    if frames is not None:
        log("YSF", f"{send_ysf(link, frames)} of {len(frames)} YSF frames sent")
    while time.monotonic() - t0 < args.seconds:
        time.sleep(0.005)
    link.stop = True
    log("done")


if __name__ == "__main__":
    main()
