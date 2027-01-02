// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bourne Again RadioFoundry Authors
// The list Home of watch slots (CONFIG_WATCH_SLOTS, docs/ux/dual-watch.md): with three to five slots, and with
// two when Compact dual watch is on, Home lists them all in slot order, one row a slot (two lines on tall displays), each with its number, name, signal bars and state,
// then the state line and the last calls where there is room. Two slots keep the two panes (ui_screens.c)
#ifndef UI_WATCH_H
#define UI_WATCH_H

#include <stdbool.h>
#include <stdint.h>
#include "config.h"
#include "ui_screens.h"

#if CONFIG_WATCH_SLOTS
// A slot's bars, 0..6: 6 dB a bar above the slot's own floor, the first at 6 dB. 0 without a reading or a floor (dBm,
// 0: none yet)
uint8_t ui_watch_bars(int16_t lvl_dbm, int16_t floor_dbm);
// A reading too old to show: not read for more than a pass over n slots (1.5 s each at most) and the wait after a
// call (delay_ms, Settings > Talk & listen > Dual watch delay)
bool ui_watch_stale(uint32_t age_ms, uint8_t n, uint16_t delay_ms);
// A slot's six bars from x, y: seg wide every pitch, h high, the first lit ones in the RX color
void ui_watch_draw_bars(int x, int y, int seg, int pitch, int h, uint8_t lit);
// Home's rows and the lines under them, between the status strip and the hint row (ui_draw_home_dual draws those)
void ui_draw_home_watch(const radio_view_t *v, const ui_state_t *s);
// The hint: # options, or during talk back the way back ("# 1 back to 1")
const char *ui_watch_hint(const ui_state_t *s);
#ifdef GFX_FIT_TRACE
// Host builds: each slot's lit bars as Home last drew them (the simulator's bars= key), and what its state shows
// (states=): T TX, R RX, B Busy, b the way back, a how long ago, - nothing
extern uint8_t ui_watch_drawn[RADIO_DUAL_SLOTS];
extern char ui_watch_state[RADIO_DUAL_SLOTS];
#endif
#endif

#endif
