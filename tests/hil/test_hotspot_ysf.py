# SPDX-License-Identifier: MIT
# Copyright (c) 2026 The RadioFoundry Authors
"""The YSF hotspot (docs/spec/mmdvm-protocol.md 2.15): a SET_CONFIG with YSF and without DMR starts a YSF session, and
a call from the host goes on air. The MMDVM client keeps DTR clear (see test_hotspot.py); what the radio counted is in
the debug link's hs_ysf view.

test_hotspot_ysf_session: nothing is sent on air. The status shows modes 04 and 14 frames of YSF space, and the view
hs.ysf=1.

test_hotspot_ysf_call (opt-in: --allow-rf --ysf-mhz MHz --callsign CALL; the radio transmits at the lowest power): a
2 s call of ysftool.py's frames with CALL as the caller, written at their air pace while the status has room. One
keying (hs.ysf_tx_keys), every frame taken (hs.ysf_net_frames), no gap or time-out (hs.ysf_tx_gaps,
hs.ysf_tx_timeouts), and the TX flag set during the call and clear after it. What is on air isn't received here."""
import contextlib
import time

import pytest

from rfoundry_hil import DebugLinkError, skip
from hil_config import rig

from mmdvm_cmd import GET_VERSION, GET_STATUS, SET_CONFIG, SET_FREQ, YSF_DATA

MODE_BIT_YSF = 0x04     # GET_STATUS modes (mmdvm-protocol.md 2.4)
STATUS_TX = 0x01        # GET_STATUS flags: transmitting
SPACE_IDLE = 14         # YSF space with nothing queued (2.15)
CALL_VOICE_FRAMES = 90  # ysftool.py gen: 5 a frame, so with the header and terminator 20 frames, 2 s


def need_ysf_hotspot(radio):
    if "HOTSPOT" not in radio.features():
        skip("not_built", "built without the hotspot")
    try:
        v = radio.view(["hs_ysf"])
    except DebugLinkError as e:
        if e.status is None:        # no answer at all, not a firmware without the section
            raise
        v = {}
    if "hs.ysf" not in v:
        skip("not_built", "built without the YSF hotspot")


def status(link):
    kind, f = link.request(GET_STATUS, timeout=1.0)
    assert kind == "reply" and len(f) >= 13, f"GET_STATUS: {kind} {f!r}"
    return f


@contextlib.contextmanager
def ysf_session(radio, hz, rf_level):
    """The port as a YSF host's, the session set up and its receiver running; yields the link"""
    import mmdvm_probe
    import mmdvm_hotspot
    with radio.released() as port:
        link = mmdvm_probe.Link(port, dtr=False)
        try:
            assert link.request(GET_VERSION, timeout=2.0)[0] == "reply"
            assert link.request(SET_FREQ, mmdvm_hotspot.freq_payload(hz, rf_level))[0] == "ack"
            assert link.request(SET_CONFIG, mmdvm_hotspot.YSF_CONFIG)[0] == "ack"
            end = time.monotonic() + 5
            f = status(link)
            while f[9] != SPACE_IDLE and time.monotonic() < end:
                time.sleep(0.25)
                f = status(link)
            assert f[3] == MODE_BIT_YSF and f[7] == 0 and f[8] == 0, f"status of a YSF session: {f.hex()}"
            assert f[9] == SPACE_IDLE, f"YSF space {f[9]}, not {SPACE_IDLE}: {f.hex()}"
            yield link
        finally:
            link.s.close()


def leave_hotspot(radio):
    radio.link.hotspot_exit()
    radio.wait_for(lambda v: v.get("hostlink") == "idle", 5, sections=("hotspot",), what="hotspot left")


@pytest.mark.feature("hotspot_ysf")
def test_hotspot_ysf_session(radio):
    need_ysf_hotspot(radio)
    radio.go_home()
    radio.lowest_power()
    hz = int(radio.core()["tx_hz"])
    try:
        with ysf_session(radio, hz, radio.hotspot_rf_level()):
            pass
        v = radio.view(["hs_ysf"])
        assert v.get("hs.ysf") == "1" and v.get("hs.ysf_space") == str(SPACE_IDLE), v
    finally:
        leave_hotspot(radio)


@pytest.mark.feature("hotspot_ysf")
@pytest.mark.rf
@pytest.mark.radio_tx
def test_hotspot_ysf_call(radio, pytestconfig, tmp_path):
    need_ysf_hotspot(radio)
    import mmdvm_probe
    import mmdvm_hotspot
    import ysftool
    hz = round(rig(pytestconfig, "ysf-mhz") * 1e6)
    call = rig(pytestconfig, "callsign").upper()
    path = str(tmp_path / "call.dibits")
    ysftool.gen(path, call, 0, CALL_VOICE_FRAMES)
    frames = mmdvm_hotspot.ysf_frames(path)
    radio.go_home()
    radio.lowest_power()
    before = radio.view(["hs_ysf"])
    keyed = False
    try:
        with ysf_session(radio, hz, radio.hotspot_rf_level()) as link:
            sent, due, end = 0, time.monotonic(), time.monotonic() + 10
            while sent < len(frames) and time.monotonic() < end:
                time.sleep(max(0, due - time.monotonic()))
                due = time.monotonic() + 0.1
                f = status(link)
                keyed |= bool(f[5] & STATUS_TX)
                if f[9] > 1:
                    link.s.write(mmdvm_probe.frame(YSF_DATA, b"\x00" + frames[sent]))
                    sent += 1
            assert sent == len(frames), f"room for {sent} of {len(frames)} frames: {f.hex()}"
            end = time.monotonic() + 10
            f = status(link)
            while f[5] & STATUS_TX and time.monotonic() < end:
                keyed = True
                time.sleep(0.2)
                f = status(link)
            assert keyed and not f[5] & STATUS_TX, f"TX flag {'still set' if keyed else 'never set'}: {f.hex()}"
        v = radio.view(["hs_ysf"])

        def counted(key):
            return int(v[key]) - int(before[key])
        assert counted("hs.ysf_tx_keys") == 1, v
        assert counted("hs.ysf_net_frames") == len(frames), v
        assert counted("hs.ysf_tx_gaps") == 0 and counted("hs.ysf_tx_timeouts") == 0, v
    finally:
        leave_hotspot(radio)
