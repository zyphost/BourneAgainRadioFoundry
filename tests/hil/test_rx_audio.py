# SPDX-License-Identifier: MIT
# Copyright (c) 2026 The RadioFoundry Authors
"""Read-only receive voice leveling and EQ diagnostics (docs/spec/rx-agc.md): the rxaudio view section. It never
changes a setting and never transmits; listening for pumping, distortion and gaps stays with the owner. Modeled on
the read-only test in upstream RadioFoundry pull request #1008 (dbehnke)."""
import pytest

from rfoundry_hil import as_int, skip

MODES = 5   # DMR, P25, NXDN, YSF DN, YSF VW


@pytest.mark.feature("rx_audio")
def test_rx_audio_diagnostics(radio):
    v = radio.view(["rxaudio"])
    if v.get("rxaudio.built") != "1":
        skip("not_built", "no rxaudio section: built without CONFIG_BENCH_VIEWS, or without CONFIG_RX_AGC and CONFIG_VOICE_EQ")
    assert 0 <= as_int(v["rxaudio.level"]) <= 4, v
    assert 0 <= as_int(v["rxaudio.eq"]) <= 4, v
    if v.get("agc.built") != "1":
        skip("not_built", "built without CONFIG_RX_AGC")
    for mode in range(MODES):
        for field in ("enabled", "valid", "acquiring", "cached"):
            assert as_int(v[f"agc.{mode}.{field}"]) in (0, 1), (mode, field, v)
        for field in ("input", "output"):
            assert -96 <= as_int(v[f"agc.{mode}.{field}"]) <= 0, (mode, field, v)
        assert -48 <= as_int(v[f"agc.{mode}.gain"]) <= 48, (mode, v)
