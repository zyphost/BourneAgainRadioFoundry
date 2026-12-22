#!/usr/bin/env python3
# SPDX-License-Identifier: MIT
# Copyright (c) 2026 The RadioFoundry Authors
"""tools/bench/mmdvm_hotspot.py --ysf against a stand-in for the radio's port, no hardware: what the tool writes
(docs/spec/mmdvm-protocol.md 2.15, 7.8), when it writes frames, and what it logs."""
import contextlib
import io
import os
import sys
import tempfile
import threading
import time

sys.path.insert(0, os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "tools", "bench"))
import mmdvm_hotspot  # noqa: E402
from mmdvm_cmd import FRAME_START, GET_STATUS, SET_CONFIG, SET_FREQ, YSF_DATA, YSF_LOST  # noqa: E402

CONFIG = bytes.fromhex("E0 1A 02 80 04 0A 00 80 80 01 00 80 80 80 80 80 80 80 80 04 80 80 05 05 00 00")
SYNC = bytes.fromhex("D471C9634D")
PREAMBLE = b"\x77" * 120


class FakeRadio:
    """The tool's transport: every GET_STATUS is answered with the next YSF space of the list (the last one stays)"""

    def __init__(self, spaces, uplink=()):
        self.spaces = list(spaces)
        self.sent = []                  # (time, bytes) of everything but GET_STATUS
        self.polls = []                 # (time, the space answered)
        self.replies = list(uplink)
        self.lock = threading.Lock()

    def send(self, b):
        with self.lock:
            if b[2] != GET_STATUS:
                self.sent.append((time.monotonic(), bytes(b)))
                return
            space = self.spaces.pop(0) if len(self.spaces) > 1 else self.spaces[0]
            self.polls.append((time.monotonic(), space))
            self.replies.append(bytes([FRAME_START, 13, GET_STATUS, 4, 0, 0, 0, 0, 0, space, 0, 0, 0]))

    def recv(self):
        with self.lock:
            if self.replies:
                return self.replies.pop(0)
        time.sleep(0.005)
        return None

    def close(self):
        pass


def frames(n):
    return [SYNC + bytes([i]) * 115 for i in range(n)]


def dibit_file(tmp, data):
    path = os.path.join(tmp, "call.dibits")
    with open(path, "wb") as f:
        f.write(data)
    return path


def run_tool(radio, path, seconds):
    real, argv = mmdvm_hotspot.Transport, sys.argv
    mmdvm_hotspot.Transport = lambda *a: radio
    sys.argv = ["mmdvm_hotspot.py", "--port", "fake", "--freq", "433.45", "--ysf", path, "--seconds", str(seconds)]
    out = io.StringIO()
    try:
        with contextlib.redirect_stdout(out):
            mmdvm_hotspot.main()
    finally:
        mmdvm_hotspot.Transport, sys.argv = real, argv
    return out.getvalue()


def test_session_and_frames(tmp):
    want = frames(6)
    up = [bytes([FRAME_START, 126, YSF_DATA, 1]) + want[0] + b"\x01\x23", bytes([FRAME_START, 3, YSF_LOST])]
    # Space 0 while the receiver starts, then 1 (the last place is never used), then room
    radio = FakeRadio([0] * 4 + [1] * 4 + [14], up)
    log = run_tool(radio, dibit_file(tmp, PREAMBLE + b"".join(want)), 4.5)
    cmds = [b[2] for _, b in radio.sent]
    assert cmds == [SET_FREQ, SET_CONFIG] + [YSF_DATA] * 6, cmds
    hz = (433450000).to_bytes(4, "little")
    assert radio.sent[0][1] == bytes([FRAME_START, 17, SET_FREQ, 0]) + hz + hz + bytes([12]) + hz, radio.sent[0][1]
    assert radio.sent[1][1] == CONFIG, radio.sent[1][1].hex()
    data = radio.sent[2:]
    assert [b for _, b in data] == [bytes([FRAME_START, 124, YSF_DATA, 0]) + f for f in want]
    room = next(t for t, s in radio.polls if s > 1)
    assert data[0][0] >= room, "a frame was written before the status had room for it"
    gaps = [b[0] - a[0] for a, b in zip(data, data[1:])]
    assert min(gaps) >= 0.045 and data[-1][0] - data[0][0] >= 0.48, gaps
    assert "YSF_DATA control 01" in log and "rssi 0123" in log and "YSF_LOST" in log, log
    assert "6 of 6 YSF frames sent" in log, log


def test_no_space(tmp):
    radio = FakeRadio([1])
    mmdvm_hotspot.YSF_STALL_S, stall = 0.5, mmdvm_hotspot.YSF_STALL_S
    try:
        log = run_tool(radio, dibit_file(tmp, b"".join(frames(2))), 1.0)
    finally:
        mmdvm_hotspot.YSF_STALL_S = stall
    assert [b[2] for _, b in radio.sent] == [SET_FREQ, SET_CONFIG], radio.sent
    assert "0 of 2 YSF frames sent" in log, log


def test_bad_file(tmp):
    for data in (b"", PREAMBLE, frames(1)[0] + b"\x00"):
        try:
            mmdvm_hotspot.ysf_frames(dibit_file(tmp, data))
        except ValueError:
            continue
        raise AssertionError(f"{len(data)} bytes taken as YSF frames")


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as tmp:
        for test in (test_session_and_frames, test_no_space, test_bad_file):
            test(tmp)
    print("mmdvmHotspotTest: ok")
