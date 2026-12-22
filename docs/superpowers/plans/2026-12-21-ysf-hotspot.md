<!-- SPDX-License-Identifier: MIT -->
<!-- Copyright (c) 2026 The RadioFoundry Authors -->
# YSF Hotspot Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or
> superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** A radio whose air interface can send and receive YSF works as a simplex YSF MMDVM modem when the host enables
YSF without DMR (`CONFIG_HOTSPOT_YSF`).

**Architecture:** A new engine, `core/hotspot/hotspotYsf.c`, keeps the downlink queue, the space, the keying rules and
the uplink ring. It runs in the host link task and makes no RTOS call. `mmdvm.c` and `hotspot.c` pick a DMR or YSF
session from SET_CONFIG and send YSF frames to the engine. The radio core's new `core/radio/radio_hs_ysf.c` owns a
YSF air session (`air_session.h`, `ysf_air_mode`) on `board.air` in the radio task. Its receive hooks and `tx_fill`
run in the provider's task and call the engine's `hotspot_ysf_air_*` functions. `radio_sm.c` keys and unkeys on
posted requests, as it already does for the DMR hotspot and the air modes.

**Tech Stack:** C (firmware and host tests), Python (bench tool, HIL test), Markdown docs.

**Spec:** `docs/spec/mmdvm-protocol.md` section 2.15 and tests Y-1 to Y-13 in section 7.8. The wire format comes from
the capture summarized in `~/Dropbox/HAM/BARF-previews/ysf-hotspot/captures/FINDINGS.md`. That file holds no
foreign code, but never open any MMDVMHost source.

## Global Constraints

- Work only in `/home/aarong/code/zyphost/rf-ysfhotspot`, branch `feat/ysf-hotspot`. Commit there; never push, never
  open a PR, never touch a radio, the WPSD box or any service.
- AGENTS.md applies in full: clean room (never open MMDVMHost, OpenRTX or any GPL or other firmware source), an SPDX
  header on every new file in its neighbors' style, zero warnings, US English, tabs, comments that say why, no RTOS
  call in `core/hotspot` or in a host-tested `core/radio` file, `core/` never includes a specific board's or
  platform's header (`hal/board.h`, the generic `board_t`, is fine in `core/radio` as `radio_ysf.c` uses it) and never
  tests a radio define. `core/hotspot` stays free of `board.h`: it reaches the radio only through `hotspot_radio_ops_t`.
- Everything new is under `CONFIG_HOTSPOT_YSF` (needs `CONFIG_HOTSPOT` and `CONFIG_YSF`). The build stays clean with
  it off; all existing tests pass unchanged with it off.
- Tests and tools never write a protocol command number: firmware tests use `mmdvm.h` names, Python uses
  `tools/bench/mmdvm_cmd.py` (`tools/check_protocol_ids.py` checks both).
- Values, verbatim: frame 120 bytes (`YSF_FRAME_BYTES`); downlink `E0 7C 20 00 <120>`; uplink `E0 7E 20 01 <120>
  <RSSI hi> <RSSI lo>`, always 126 bytes, RSSI `00 <raw>` from `hotspot_rssi_byte`, `00 00` when unknown; YSF_LOST
  `E0 03 21`; modes bit `0x04`; state `03`; status YSF space at frame offset 9 (`p[6]` in `get_status`); queue 16
  frames; space = free - 2 (14 idle); key at 3 queued frames or a queued terminator; preamble 480 symbols of the idle
  pattern (byte `0x77`); gap fill up to 10 idle frames (1 s) then end; transmit limit 1800 frames (180 s); a queue
  never keyed is dropped 1000 ms after its last frame; uplink ring 8 frames; YSF_LOST at the framer's `rx_lost`.
- Build env for every firmware build in a worktree: `RFOUNDRY_THIRD_PARTY=/home/aarong/code/zyphost/BourneAgainRadioFoundry/third_party
  ARM_GCC_DIR=$HOME/opt/ccache-arm/ CSKY_GCC_DIR=$HOME/toolchains/ccache-csky/ PATH=~/.venvs/rfoundry/bin:$PATH`.
  The fork's two radios' images: the build commands are in each task's dispatch (this doc names no radio, AGENTS.md
  rule 4). Remove any `build/t-*` tree you make.
- Host tests: `make -C tests/host -j4 <target>` and `./tests/host/<target>`. The whole suite: `make -C tests/host -j4`.

## Review Focus

1. A host that writes frames already in flight after reading the space (start of a call, 13 frames in one burst
   plus 2 more before the next status) gets every one taken: the queue holds 16 though the space says 14 (Task 1 test
   `test_inflight_margin`).
2. Back-to-back calls: the next call's header arrives while the previous terminator is still queued. The first
   transmission ends after its terminator; the second keys again with its own preamble (Task 1
   `test_back_to_back`).
3. A network stall over 1 s mid-call ends the transmission. The frames that follow have no header and still key a
   new one at 3 frames (Task 1 `test_stall_late_entry`).
4. SET_MODE 00, SET_FREQ or the host going while a key request is posted but not yet primed: exactly one
   `hotspot_ysf_air_tx_done` follows, the queue is empty after it, and the TX flag clears (Task 1
   `test_abort_before_prime`, Task 3 `test_y12_*`).
5. A long call on air while the host link task stalls: the uplink ring overflows (counted, RX overflow flag), but the
   call's YSF_LOST is never lost (Task 2 `test_lost_never_dropped`).

---

### Task 1: Switch and downlink engine

**Files:**
- Modify: `config/features.mk`, `core/config.h`, `docs/build-config.md` (the switch, its rules and its row)
- Modify: `core/hotspot/mmdvm.h` (`MMDVM_YSF_LOST 0x21`, `MMDVM_MODE_BIT_YSF 0x04`), `tools/bench/mmdvm_cmd.py`
  (`YSF_LOST = 0x21` next to `YSF_DATA`)
- Modify: `docs/spec/mmdvm-protocol.md` 2.15 and 7.8 (rulings below)
- Create: `core/hotspot/hotspotYsf.h`, `core/hotspot/hotspotYsf.c` (whole file under `#if CONFIG_HOTSPOT_YSF`)
- Create: `tests/host/hotspotYsfTest.c`; Modify: `tests/host/Makefile` (target `hotspotYsfTest`, `-DCONFIG_HOTSPOT_YSF=1
  -DCONFIG_YSF=1`, sources `hotspotYsf.c` plus `$(YSF)`, the YSF frame codec and its FEC as `ysfCodeplugTest` or
  `radioCoreTestAir` link them)

**Interfaces:**
- Consumes: `hotspot_radio_ops_t` (core/hotspot/hotspot.h) and the new optional ops below, which this task adds to it
  under `#if CONFIG_HOTSPOT_YSF`:
  ```c
  bool (*ysf_can)(void);         // published: the board's air interface fits YSF receive and transmit
  void (*ysf_session)(bool on);  // posted: open the YSF air session on the hotspot frequency (DMR keying released) / close it
  bool (*ysf_ready)(void);       // published: the YSF air session is open and receiving
  void (*ysf_key)(void);         // posted: prime, key on the hotspot TX frequency and power, go. Every call is answered by exactly one hotspot_ysf_air_tx_done
  void (*ysf_abort)(void);       // posted: stop the transmission at once (its tx_done still follows)
  ```
  `ysf_fich_get` and `ysf_fich_t` (core/ysf/ysf.h) for the FI of each host frame; `hotspot_send_fn`.
- Produces (hotspotYsf.h):
  ```c
  typedef enum { HS_YSF_TX_FRAME, HS_YSF_TX_IDLE, HS_YSF_TX_END } hs_ysf_tx_t;
  typedef struct {
  	uint32_t net_frames, net_calls, net_full, rx_drops, stale_drops, tx_keys, tx_refused, tx_gaps, tx_timeouts;
  	uint32_t rf_frames_up, rf_lost, up_overflow;	// Task 2 fills these
  } hotspot_ysf_stats_t;
  void hotspot_ysf_init(const hotspot_radio_ops_t *radio, hotspot_send_fn send);
  void hotspot_ysf_begin(void);		// session start: everything empty
  void hotspot_ysf_end(void);		// session end: transmission aborted, everything dropped
  uint8_t hotspot_ysf_net_frame(const uint8_t frame[YSF_FRAME_BYTES], uint32_t now_ms);	// 0 or MMDVM_NAK_FULL
  uint8_t hotspot_ysf_space(void);	// 0 until ysf_ready, 0 while receiving, else free - 2
  bool hotspot_ysf_transmitting(void);	// from the first frame queued until the transmission's tx_done
  void hotspot_ysf_idle(void);		// SET_MODE 00: transmission ends at once, queue dropped
  void hotspot_ysf_retune(void);	// SET_FREQ: as idle (Task 2 adds the uplink side)
  void hotspot_ysf_poll(uint32_t now_ms);
  bool hotspot_ysf_tx_overflow(void);	// sticky until read
  void hotspot_ysf_get_stats(hotspot_ysf_stats_t *s);
  // Provider's task (the radio task while it primes): the next frame to send into frame
  hs_ysf_tx_t hotspot_ysf_air_tx_next(uint8_t frame[YSF_FRAME_BYTES]);
  // Radio task: the transmission asked for by ysf_key is over (sent: it went on air; false: refused or failed)
  void hotspot_ysf_air_tx_done(bool sent);
  ```

Rulings (write them into the spec in this task):
- Y-8 becomes: "18 frames in one write, ignoring space: 16 taken, `E0 05 7F 20 05` for each of the other 2, TX overflow
  (08) in one status". The 2 frames of margin exist for frames already in flight, so the queue takes them.
- 2.15 Frames table, uplink row: add "`00 00` when the RSSI is unknown; the frame is always 126 bytes".
- 2.15 Downlink: add "Frames queued but never keyed (fewer than 3, no terminator) are dropped 1 s after the last one
  (`hs.ysf_stale`). A keying the radio refuses (TX inhibit, no TX frequency) drops the queue up to the call's
  terminator (`hs.ysf_tx_refused`)."

Threading: the queue is a single-producer, single-consumer ring. The host link task writes the head, and whoever runs
`hotspot_ysf_air_tx_next` reads the tail. Use `__atomic_load_n`/`__atomic_store_n` with acquire and release. The host
link task empties the queue itself only when no key request is outstanding; otherwise it sets an abort flag, and
`air_tx_next` returns END. `hotspot_ysf_air_tx_done` only sets volatile flags, which `hotspot_ysf_poll` acts on (clear
the keyed state, drop the queue after an abort or a refusal). A transmission's frame count, gap count and terminator
flag live on the consumer side. Each queue slot records whether its FICH decoded as a terminator (FI 2) or a header
(FI 0, counted in `net_calls`), decoded at `net_frame` time with the engine's own `ysf_fec_work_t`. A frame whose FICH
fails counts as a communications frame.

`air_tx_next` sequence per transmission: first call IDLE (the preamble), then the queued frames as FRAME, byte for byte.
An empty queue gives IDLE, counted; the 10th in a row gives END and `tx_gaps++`. The call after a terminator FRAME gives
END. After 1800 FRAMEs it gives END, `tx_timeouts++`, and `net_frame` drops this call's frames up to and including its
terminator. Abort gives END. IDLE fills `frame` with `0x77` bytes.

Keying (in `hotspot_ysf_poll`): not keyed, `ysf_ready`, not receiving (Task 2; false for now), and 3 or more frames
queued or a terminator queued: call `ysf_key`, `tx_keys++`.

- [ ] **Step 1: Write the failing tests** in `tests/host/hotspotYsfTest.c`, with a fake `hotspot_radio_ops_t` that
  records `ysf_key`/`ysf_abort` calls, and frames from `ysf_fich_put` (FI 0 header, 1 comms, 2 terminator) after
  `ysf_frame_begin`. Tests and their assertions:
  - `test_space_idle`: ready true, nothing queued: space 14; ready false: space 0.
  - `test_key_at_three`: 2 frames then poll: no key; 3rd frame then poll: one `ysf_key`.
  - `test_key_on_terminator`: header + terminator only: poll keys.
  - `test_tx_sequence`: header, 20 comms, terminator queued and keyed; repeated `air_tx_next` gives IDLE (all bytes
    0x77), then the 22 frames as FRAME with identical bytes, then END.
  - `test_inflight_margin`: 16 frames accepted (0 each) with space shown 14 before; the 17th and 18th return
    `MMDVM_NAK_FULL`; `hotspot_ysf_tx_overflow()` true once, then false.
  - `test_gap_fill`: keyed, 3 frames sent, queue empty: 9 IDLEs then END on the 10th, `tx_gaps` 1; with a frame
    queued after 5 IDLEs it comes out as FRAME and the gap count restarts.
  - `test_back_to_back`: call A (header, 3 comms, terminator) and call B's header queued before keying: A's 5 frames,
    END; `air_tx_done(true)`, poll: a second `ysf_key`; next `air_tx_next` IDLE (preamble), then B's header.
  - `test_stall_late_entry`: after an END for the gap, 3 comms frames with no header queued: poll keys again.
  - `test_timeout`: 1801 frames fed and pulled: END after FRAME 1800, `tx_timeouts` 1; later frames of the call are
    dropped up to its terminator; a new header after it is queued.
  - `test_stale`: 2 frames at t=0, poll at t=999: still queued; poll at t=1000: queue empty, `stale_drops` 2, TX
    flag false.
  - `test_abort_before_prime`: 3 frames, poll (key posted), `hotspot_ysf_idle()`: `ysf_abort` called, `air_tx_next`
    returns END, `air_tx_done(false)`, poll: queue empty, transmitting false, no second key.
  - `test_refused`: key posted, `air_tx_done(false)` without abort: queue dropped up to the terminator,
    `tx_refused` 1, frames of the next call are kept.
  - `test_transmitting_flag`: false idle; true after the first frame queued; true through the transmission; false
    after `air_tx_done(true)` and poll.

- [ ] **Step 2: Run it to make sure it fails.** `make -C tests/host hotspotYsfTest`: fails to compile (no
  hotspotYsf.h).

- [ ] **Step 3: Add the switch.** `config/features.mk`: `CONFIG_HOTSPOT_YSF ?= $(if $(and $(filter
  y,$(CONFIG_HOTSPOT)),$(filter y,$(CONFIG_YSF))),y,n)` next to `CONFIG_HOTSPOT_SPLIT`, an `$(error ...)` rule each for
  HOTSPOT and YSF in the style of HOTSPOT_SPLIT's, and the name in the FEATURES list after HOTSPOT_SPLIT. `core/config.h`:
  default 0 as `CONFIG_HOTSPOT_SPLIT` (host tests opt in). `docs/build-config.md`: its row where HOTSPOT_SPLIT's is.

- [ ] **Step 4: Implement hotspotYsf.h/.c** to the interfaces and rules above. The constants go in the header with
  the spec's names in their comments: `HS_YSF_QUEUE 16`, `HS_YSF_MARGIN 2`, `HS_YSF_KEY_FRAMES 3`,
  `HS_YSF_GAP_FRAMES 10`, `HS_YSF_TX_MAX_FRAMES 1800`, `HS_YSF_STALE_MS 1000`, `HS_YSF_UP_FRAMES 8`,
  `HS_YSF_IDLE_BYTE 0x77`.

- [ ] **Step 5: Run the tests and make sure they pass.** `make -C tests/host hotspotYsfTest && ./tests/host/hotspotYsfTest`.
  Then `make -C tests/host -j4` (whole suite still passes) and `python3 tools/check_protocol_ids.py`.

- [ ] **Step 6: Commit.** `git add` the files above, then `git commit -m "Hotspot: the YSF downlink engine
  (CONFIG_HOTSPOT_YSF)"` with a body saying what it holds and why (queue, margin, keying, gap fill, time limit).

### Task 2: Uplink engine

**Files:**
- Modify: `core/hotspot/hotspotYsf.h`, `core/hotspot/hotspotYsf.c`
- Modify: `core/hotspot/hotspot.h`, `core/hotspot/hotspot.c`: `hotspot_rssi_byte` declared and defined under
  `CONFIG_HOTSPOT_SPLIT || CONFIG_HOTSPOT_YSF` (today: SPLIT only)
- Test: `tests/host/hotspotYsfTest.c` (it links `hotspot.c` now, or a test stub of `hotspot_rssi_byte`; pick the one
  that keeps the test small and say which in the report)

**Interfaces:**
- Consumes: Task 1's engine; `hotspot_rssi_byte(int16_t rssi_dbm, uint8_t *raw)`; `ysf_csd_get` (CSD1 = destination
  then source, 10 bytes each, space padded).
- Produces:
  ```c
  // Provider's task: a frame the framer cut (YSF_FRAME_BYTES as received), and the framer's rx_lost
  void hotspot_ysf_air_rx(const uint8_t hard[YSF_FRAME_BYTES], int16_t rssi_dbm);
  void hotspot_ysf_air_lost(void);
  bool hotspot_ysf_receiving(void);	// from the first frame drained until its YSF_LOST is drained
  bool hotspot_ysf_rx_overflow(void);	// sticky until read
  void hotspot_ysf_set_uplink(bool on);	// false (POCSAG state): drained and dropped, nothing goes up, no YSF_LOST
  // The last call either way, for the hotspot screen: source callsign from its header's CSD1 (trailing spaces cut,
  // "" until a header was seen), from_net true for a host call
  void hotspot_ysf_last_call(char out[YSF_CS_LEN + 1], bool *from_net);
  ```

Rules: an 8-entry single-producer, single-consumer ring of frame, RSSI and a lost flag. A full ring drops the frame
(`up_overflow++`, RX overflow flag). `air_lost` on a full ring sets a sticky `lost_pending` that the drain handles after
the ring empties, so no YSF_LOST is ever lost. `hotspot_ysf_poll` drains everything. A frame goes up as `YSF_DATA`,
payload `01`, the 120 bytes, then `00 raw` or `00 00` (`rf_frames_up++`). A lost entry sends `YSF_LOST` (empty payload)
if a call was open (`rf_lost++`) and ends receiving. While receiving: `net_frame` drops each frame and returns 0
(`rx_drops++`), the space is 0, and no keying starts. `hotspot_ysf_retune()` now also sends YSF_LOST first when a call
is open and empties the ring. A frame whose FICH decodes as a header (either direction) updates the last call through
`ysf_csd_get`.

- [ ] **Step 1: Write the failing tests:**
  - `test_uplink_frames`: three `air_rx` frames (header, comms, terminator, RSSI -80 at 438.55 MHz), poll: three
    sends of `MMDVM_YSF_DATA`, each 123 payload bytes, byte 0 `01`, bytes 1-120 identical, bytes 121-122 `00` and
    `-80 + 151`.
  - `test_rssi_unknown`: RSSI 0 and a radio op `rssi_dbm` that returns 0: bytes 121-122 `00 00`.
  - `test_lost_after_call`: frames then `air_lost`, poll: one `MMDVM_YSF_LOST` with empty payload after the last frame;
    `air_lost` with no call open: nothing sent.
  - `test_receiving_blocks_tx`: one frame drained: receiving true, space 0, `net_frame` returns 0 and `rx_drops` 1,
    no key even with 3 frames queued before; after the LOST: space 14 and keying again.
  - `test_lost_never_dropped`: 12 `air_rx` without a poll, then `air_lost`: poll sends 8 frames and one YSF_LOST,
    `up_overflow` 4, `hotspot_ysf_rx_overflow()` true once.
  - `test_uplink_off`: `set_uplink(false)`: frames and lost drained, nothing sent; on again: next call goes up.
  - `test_retune_sends_lost`: a call open, `hotspot_ysf_retune()`: YSF_LOST sent at once, ring empty, receiving false.
  - `test_last_call`: an uplink header with source `KF0ZYR` gives `"KF0ZYR"`, from_net false; a host header with
    `N0CALL` gives `"N0CALL"`, from_net true.
- [ ] **Step 2: Run them and make sure they fail** (undefined `hotspot_ysf_air_rx`).
- [ ] **Step 3: Implement** to the rules above.
- [ ] **Step 4: Run** `make -C tests/host hotspotYsfTest && ./tests/host/hotspotYsfTest`, then the whole suite.
- [ ] **Step 5: Commit** `"Hotspot: the YSF uplink (frames, RSSI, YSF_LOST)"`.

### Task 3: Protocol and session (mmdvm.c, hotspot.c)

**Files:**
- Modify: `core/hotspot/mmdvm.c`, `core/hotspot/mmdvm.h` (the header's opening comment: the YSF session),
  `core/hotspot/hotspot.c`, `core/hotspot/hotspot.h`
- Test: `tests/host/mmdvmTest.c` and a new Makefile target `mmdvmTestYsf` (the same sources plus `hotspotYsf.c` and
  the YSF codec, `-DCONFIG_HOTSPOT_YSF=1 -DCONFIG_YSF=1`); the existing `mmdvmTest` stays as it is

**Interfaces:**
- Consumes: Tasks 1 and 2.
- Produces (hotspot.h, under `CONFIG_HOTSPOT_YSF`): `void hotspot_set_ysf(bool on);` (from SET_CONFIG) and
  `bool hotspot_ysf_session(void);`. `hotspot_view_t` gains `bool ysf;` and `char ysf_call[YSF_CS_LEN + 1];`, filled
  by `hotspot_get_view` from `hotspot_ysf_last_call` (`from_net` too). Define them only under the switch, and keep the
  `#include` of ysf.h guarded.

Rules:
- `mmdvm.c` `set_config`: YSF session = modes byte has 04, has no 02, and `radio->ysf_can` is non-NULL and returns
  true. Then the modes kept are 04 plus 20 if asked, state 03 is accepted, and the ACK goes first, followed by
  `hotspot_set_ysf(true)`. Otherwise everything is as today and `hotspot_set_ysf(false)`. In a YSF session
  `EXT->config_changed` gets `simplex = true`, so the SFR (DMR only) never starts.
- `get_status` in a YSF session: `p[0]` modes, `p[1]` state, the flags from the engine (TX, CD = receiving, RX/TX
  overflow), `p[4]` and `p[5]` 0, `p[6]` `hotspot_ysf_space()` while running, else 0.
- `set_mode`: 03 ACK in a YSF session, NAK 4 otherwise; 02 NAK 4 in a YSF session; 00 in a YSF session calls
  `hotspot_ysf_idle()` when the state was not idle. `host_like` also takes 03 when the switch is built.
- `MMDVM_YSF_DATA`: NAK 2 outside a YSF session or in state 06; NAK 4 unless the payload is 121 bytes; state 00
  becomes 03; then `hotspot_ysf_net_frame(p + 1, now_ms)`, NAKed with its result when non-zero. No ACK.
- `hotspot.c`: `hotspot_start` in a YSF session enters the radio, skips the DMR modem, calls `radio->ysf_session(true)`
  and `hotspot_ysf_begin()`. `hotspot_set_ysf` while running switches: DMR to YSF sends DMR_LOST2 first if an uplink
  call is open, aborts the DMR transmission, stops the modem, and opens YSF. YSF to DMR calls `hotspot_ysf_end()` and
  `ysf_session(false)`, then starts the modem as `hotspot_start` does (factor that start into one helper rather than
  copying it). `hotspot_stop`, `hotspot_set_freq` (`hotspot_ysf_retune()` before `radio->set_freq`), `hotspot_net_idle`,
  `hotspot_set_uplink`, `hotspot_poll`, `hotspot_transmitting`, `hotspot_carrier`, the overflow getters and
  `hotspot_get_view` go to the engine in a YSF session.

- [ ] **Step 1: Write the failing tests** in `mmdvmTest.c` under `#if CONFIG_HOTSPOT_YSF`. The fake radio ops gain the
  five YSF ops (`ysf_can` true, `ysf_ready` set by the test). Each test feeds frames through `mmdvm_frame`:
  `test_y1_status`, `test_y2_set_mode`, `test_y3_dmr_session_naks` (modes 02, and 06), `test_y4_bad_length` (7B and
  7D), `test_y5_call_down` (keys after 3; `air_tx_next` gives the preamble and then 22 frames byte for byte; the TX flag
  clears after `air_tx_done(true)` and a status), `test_y8_overflow`, `test_y9_call_up`, `test_y11_rx_drop`,
  `test_y12_idle`, `test_y12_freq`, `test_y12_host_gone` (`mmdvm_end` while keyed: `ysf_abort` called), `test_y13_back_to_dmr`
  (then `DMR_DATA2` works as in S-1 and YSF_DATA gets NAK 2), `test_ysf_can_false` (modes 04 on a radio without
  `ysf_can`: DMR session, status modes 00, YSF_DATA NAK 2), `test_c12_dmr_session` (C-12 unchanged). Expected bytes
  are the spec's 7.8 rows.
- [ ] **Step 2: Run them and make sure they fail.** `make -C tests/host mmdvmTestYsf && ./tests/host/mmdvmTestYsf`.
- [ ] **Step 3: Implement** the rules above.
- [ ] **Step 4: Run** `mmdvmTestYsf`, `mmdvmTest`, `mmdvmTestSplit`, `hotspotSfrTest`, then the whole suite. Build the
  880 KB radio's amateur image (command in the dispatch) to check the switch-on build compiles with 0 warnings. It isn't
  wired to the radio yet: the ops stay NULL, so `ysf_can` is absent and every session stays DMR.
- [ ] **Step 5: Commit** `"MMDVM: the YSF session (SET_CONFIG, status, SET_MODE, YSF_DATA)"`.

### Task 4: Radio core (radio_hs_ysf.c, radio_hotspot.c, radio_sm.c)

**Files:**
- Create: `core/radio/radio_hs_ysf.h`, `core/radio/radio_hs_ysf.c` (whole file under `#if CONFIG_HOTSPOT_YSF`)
- Modify: `core/radio/radio_hotspot.c` and `.h` (the five ops), `core/radio/radio_sm.c`, `core/radio/radio_sm.h`
  (requests `RREQ_HS_YSF`, `RREQ_HS_YSF_KEY`, `RREQ_HS_YSF_ABORT` after `RREQ_HS_CWID`; `bool hs_ysf, hs_ysf_tx`)
- Test: `tests/host/radioCoreTest.c` and a new Makefile target `radioCoreTestHsYsf` (`radioCoreTestAir`'s sources and
  flags plus `radio_hs_ysf.c` and `hotspotYsf.c`, `-DCONFIG_HOTSPOT_YSF=1`)

**Interfaces:**
- Consumes: `hotspot_ysf_air_rx`, `hotspot_ysf_air_lost`, `hotspot_ysf_air_tx_next`, `hotspot_ysf_air_tx_done`
  (Tasks 1 and 2); `air_session_*`; `ysf_air_mode`, `ysf_rx_init`; `radio_air_engine_get`.
- Produces (radio_hs_ysf.h; radio task unless marked):
  ```c
  bool radio_hs_ysf_can(void);		// board.air fits ysf_air_mode with AIR_FIT_RX and AIR_FIT_TX (any task)
  bool radio_hs_ysf_open(void);		// the session on board.air, its memory from radio_air_engine_get; false: refused (counted)
  void radio_hs_ysf_close(void);
  bool radio_hs_ysf_is_open(void);	// any task
  void radio_hs_ysf_retuned(void);
  bool radio_hs_ysf_prime(void);	// air_session_tx_prime
  bool radio_hs_ysf_go(void);
  void radio_hs_ysf_abort(void);
  uint8_t radio_hs_ysf_tx_state(void);	// air_tx_state_t
  bool radio_hs_ysf_tx_failed(void);
  void radio_hs_ysf_tx_clear(void);
  ```

Rules:
- Memory: one struct holding `air_session_t`, `ysf_rx_t`, the framer's frame (`YSF_FRAME_BYTES`) and soft
  (`YSF_FRAME_SYMS`) buffers, and a transmit frame with its offset. It comes from `radio_air_engine_get`, with
  `_Static_assert(sizeof(it) <= sizeof(ysf_engine_t))` so it fits wherever the YSF engine does (no new RAM). The YSF
  engine is never running in hotspot mode: say where that is guaranteed (hotspot_enter's `dmr_end`) in a comment.
- `tx_fill`: while the provider takes symbols, send the transmit frame's remaining symbols (in pieces when the
  provider takes fewer than 480 at a time). When the frame is done, ask `hotspot_ysf_air_tx_next` for the next. END
  calls `air_session_tx_finish`.
- Receive hooks: `ysf_rx_init(&m->rx, frame, lost, ...)`. The frame hook passes `f->hard` and `f->rssi_dbm` to
  `hotspot_ysf_air_rx`, and lost calls `hotspot_ysf_air_lost`.
- `radio_sm.c`: `RREQ_HS_YSF` on (only in hotspot mode) releases the DMR keying (`dmr_keyed` off, `tx_off`, `rx` on
  `hs_rx_hz`), opens the session and sets `hs_ysf`. Off aborts, switches off, closes, clears `hs_ysf` and calls
  `hotspot_arm`. `hotspot_arm` returns at once while `hs_ysf`. `hotspot_freq` in YSF aborts a transmission and
  switches off, tunes `rx`, then calls `radio_hs_ysf_retuned()`, without arming. `RREQ_HS_YSF_KEY` is refused with
  `hotspot_ysf_air_tx_done(false)` when not `hs_ysf`, not open, already transmitting, with no `hs_tx_hz`, when
  `tx_held`, or when prime or `key_tx(sm, sm->hs_tx_hz, RADIO_BW_12K5, sm->hs_power, &none)` fails (abort first).
  Otherwise go and `view.state = RS_TX`. Each tick: an `AIR_TX_DONE` gives `tx_off`, clear, `RS_IDLE` and
  `hotspot_ysf_air_tx_done(!failed)`; `tx_held` while keyed gives an abort. `RREQ_HS_YSF_ABORT` calls
  `radio_hs_ysf_abort()`. `hotspot_leave` closes the YSF session first. A power change applies at the next keying.
- `radio_hotspot.c`: `ysf_can` and `ysf_ready` read values published in `radio_hs_publish`. `ysf_session`, `ysf_key`
  and `ysf_abort` post with `must = true`.

- [ ] **Step 1: Write the failing tests** in `radioCoreTest.c` under `#if CONFIG_HOTSPOT_YSF`, driving requests
  through the real state machine with the existing fake air provider:
  - `test_hs_ysf_open`: hotspot mode, then `RREQ_HS_YSF` on: DMR keying released (no `tx` armed), the session open,
    `ysf_ready` true after publish.
  - `test_hs_ysf_key_cycle`: 3 frames in the engine, `RREQ_HS_YSF_KEY`: keyed on `hs_tx_hz` at `hs_power`, provider
    tx_begin seen, RS_TX; the provider's queued symbols start with 480 idle symbols, then the frames' symbols; the fake
    provider's TX_DONE, tick: `tx_off`, RS_IDLE, the engine's transmitting flag false after its poll.
  - `test_hs_ysf_refused_inhibit`: TX inhibit on: `RREQ_HS_YSF_KEY` gives no keying and the engine sees
    `tx_done(false)`.
  - `test_hs_ysf_freq`: retune while keyed: `tx_off`, the new `rx` frequency, nothing armed.
  - `test_hs_ysf_off_rearms`: `RREQ_HS_YSF` off: the session closed, the DMR keying armed again as before.
  - `test_hs_ysf_leave`: `RREQ_HS_LEAVE` while open: closed, the channel back.
  - `test_hs_ysf_rx_up`: the fake provider delivers a YSF header frame's symbols: the engine's poll sends one
    `YSF_DATA` up.
- [ ] **Step 2: Run them and make sure they fail.** `make -C tests/host radioCoreTestHsYsf && ./tests/host/radioCoreTestHsYsf`.
- [ ] **Step 3: Implement** the rules above; register the ops in `radio_hs_ops`.
- [ ] **Step 4: Run** the new target, `radioCoreTest`, `radioCoreTestAir`, then the whole suite. Build both radios'
  images: 0 warnings each.
- [ ] **Step 5: Commit** `"Radio core: the YSF hotspot's air session and keying"`.

### Task 5: Hotspot screen and debug link keys

**Files:**
- Modify: `core/ui/ui_screens.c` (`ui_draw_hotspot`), `core/debuglink/debuglink_view.c` (the `hs.` block),
  `docs/spec/debuglink.md` (the keys), `tests/host/uiSim.c` plus the sim's hotspot view (a `hotspot_ysf` gallery
  entry), the gallery PNG it adds
- Test: the gallery (`make -C tests/host ui-gallery`) and a `uiFlowTest` check that the hotspot screen in a YSF
  session draws (`screen=hotspot`)

**Interfaces:**
- Consumes: `hotspot_view_t.ysf`, `.ysf_call`, `.from_net` (Task 3); `hotspot_ysf_get_stats`, `hotspot_ysf_space`.

Rules: in a YSF session the second line reads `YSF <power>` in place of `CC<n> <power>`. The call line reads
`RF <callsign>` or `Net <callsign>` (the `HOTSPOT_BODY_FROM_NET` text as now), or the existing "No calls yet". No new
translated strings ("YSF" and callsigns are not translated). Debug link keys, all under `#if CONFIG_HOTSPOT_YSF`:
`hs.ysf` (1 in a YSF session), `hs.ysf_space`, `hs.ysf_net_frames`, `hs.ysf_net_calls`, `hs.ysf_net_full`,
`hs.ysf_rx_drops`, `hs.ysf_stale`, `hs.ysf_tx_keys`, `hs.ysf_tx_refused`, `hs.ysf_tx_gaps`, `hs.ysf_tx_timeouts`,
`hs.ysf_frames_up`, `hs.ysf_lost`, `hs.ysf_up_overflow`. They go in the same view section as the other `hs.` keys,
and that section's number does not change.

- [ ] **Step 1:** Add the uiFlowTest case and the gallery entry; run them and see them fail (or draw the DMR layout).
- [ ] **Step 2:** Implement the screen and the keys; document the keys in `docs/spec/debuglink.md`.
- [ ] **Step 3:** `make -C tests/host -j4`, `make -C tests/host ui-gallery`; commit only the new PNG (check
  `git status` for others and restore them). `python3 tools/check_doc_links.py`, `python3 tools/check_generic.py`.
- [ ] **Step 4: Commit** `"UI, debug link: the YSF hotspot's screen and counters"`.

### Task 6: Bench tool and HIL test

**Files:**
- Modify: `tools/bench/mmdvm_hotspot.py` (`--ysf FILE`: a YSF session, frames from a `ysftool.py gen` dibit file)
- Modify: `docs/spec/mmdvm-protocol.md` section 4 (rows for YSF: frame lengths both ways, space use, YSF_LOST, the
  mode chosen by SET_CONFIG; standard host from 2.15, bench from the new `--ysf`)
- Create: `tests/hil/test_hotspot_ysf.py`; Modify: `tests/hil/features.toml` (`[feature.hotspot_ysf]`,
  switch `HOTSPOT_YSF`, spec `docs/spec/mmdvm-protocol.md`, sources `core/hotspot/hotspotYsf.c`,
  `core/radio/radio_hs_ysf.c`)

Rules: `--ysf FILE` sends SET_FREQ, then SET_CONFIG with the 7.8 bytes (modes 04, simplex), then the file's frames
(120 bytes each) at 100 ms, written only while the status space is above 1. It logs every YSF_DATA and YSF_LOST
coming up. Command numbers come from `mmdvm_cmd.py`. The HIL test follows `tests/hil/README.md`: it skips without a
radio or a build without `hs.ysf`. Without `--allow-rf` it checks the session (`hs.ysf=1`, space 14, status modes 04).
With it, it sends one 2 s call of generated frames at the lowest power and checks `hs.ysf_tx_keys` 1, the TX flag
cleared after the call, and `hs.ysf_net_frames` equal to the frames sent. Use `rfoundry_hil.skip(kind, reason)` and
`@pytest.mark.feature("hotspot_ysf")`.

- [ ] **Step 1:** Implement both; `python3 -m pytest tests/hil/test_hotspot_ysf.py -v -rs` (every test skips here: no
  radio).
- [ ] **Step 2:** `python3 tools/check_protocol_ids.py`; `ruff`/flake8 as `tools/ci.sh` runs them on Python files.
- [ ] **Step 3: Commit** `"Bench, HIL: the YSF hotspot"`.

### Task 7: Docs, every board's build, sizes

**Files:**
- Modify: `docs/user/14-hotspot.md` (a YSF section: on the host enable YSF only, simplex with RX = TX, then what the
  screen shows), `docs/feature-matrix.md` (via `tools/boards.py docs`, then re-add the fork's hand-kept cost rows if it
  drops them), `CHANGELOG.md` (a fork entry under the open section, as the others), `FORK.md` only if a fork-owned
  number was added (none is expected: say so in the report), board `config.mk` files only as below
- Run: every board's default build

Rules: build each board in `boards/` that has the switch on by default (`make BOARD=<b> -j4`, with each of its
variants that `tools/ci.sh` builds) with the switch on, and the 880 KB radio's amateur image with `CONFIG_HOTSPOT_YSF=n
BUILD=build/t-ysf`. Record flash and RAM for both of its builds and the cost of the switch. Where a board doesn't fit,
turn the switch off in its `config.mk` with a one-line reason. Where its air provider can't transmit YSF, use
`BOARD_UNSUPPORTED` with the reason (AGENTS.md rule 5). User text follows AGENTS.md "Text a user reads". Then
`tools/ci.sh` for the fork's two radios (command in the dispatch); it must end with "all checks passed".
Remove `build/ci` and every `build/t-*` afterwards.

- [ ] **Step 1:** Docs and CHANGELOG; `python3 tools/check_doc_links.py`, `python3 tools/check_generic.py`.
- [ ] **Step 2:** The builds and sizes (a table in the report).
- [ ] **Step 3:** ci.sh for both radios.
- [ ] **Step 4: Commit** `"Docs: the YSF hotspot; sizes"`.
