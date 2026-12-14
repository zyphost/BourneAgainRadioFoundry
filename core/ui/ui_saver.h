// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bourne Again RadioFoundry Authors
// The screensaver (CONFIG_SCREENSAVER, docs/spec/ui.md 2.6): with Settings > Display > Screensaver on Rain, the
// backlight's off step shows digital rain (ui_rain.h) at the dim level instead, until a key or the radio wakes the
// screen, or until Screensaver time has passed: then the light goes off as the off step's would (the keys of most radios
// share the backlight, so that is the only way they go dark). An overlay state of the UI's behavior, as hotspot mode is, not a screen on the stack: the screen under it
// comes back as it was. No RTOS: ui.c and the host simulator both drive it
#ifndef UI_SAVER_H
#define UI_SAVER_H

#include <stdbool.h>
#include <stdint.h>
#include "config.h"
#include "hal_input.h"

#if CONFIG_SCREENSAVER
// ui_app_init: hidden, the four settings read from the store
void ui_saver_reset(void);
// A setting changed (ui_apply_setting): UI_SET_SAVER .. UI_SET_SAVER_DENSITY and UI_SET_SAVER_TIME
void ui_saver_setting(uint8_t id, int32_t v);
// The backlight level the UI glue computed in (0 at the off time), the level to set out. At 0 with Rain chosen and the
// battery OK the rain starts and the light stays at the dim level; anything else ends it and passes the level on. Once
// the rain has run Screensaver time it ends and 0 passes on, until a level above 0 comes in (the screen was woken).
// The glue doesn't count a held key as activity while the rain shows (ui.c): the key's event ends it, ui_saver_key
uint8_t ui_saver_light(uint8_t pct, uint32_t now);
// The rain is showing
bool ui_saver_on(void);
// Whether input activity counts toward the backlight (ui.c and the host simulator both ask): always when the rain isn't
// showing; while it shows only input that has been quiet a moment with no event queued. A key sends an event, and the
// event ends the rain (ui_saver_key); the input layer counts the key from its press, and the light coming on first would
// end the rain and let the event through. What sent no event (the debug link's wake) ends it once it has been quiet
bool ui_saver_counts_input(uint32_t idle_ms, bool event_pending);
// A key event, before anything else sees it. True: the key is spent, it only woke the screen (and so are the repeats
// of a long press that woke it). PTT, MONITOR and EMERGENCY end the rain and act, as on a dark screen
bool ui_saver_key(const input_event_t *ev);
// Whole seconds until the rain ends and the light goes off (Screensaver time; the debug link's ui.saver_left_s), 0 when
// the rain isn't showing or the time is No limit. As of the last ui_saver_light
uint16_t ui_saver_left_s(void);
// Each UI pass while the rain shows: true when a frame is due (at most one every 100 ms), the rain stepped to now
bool ui_saver_tick(uint32_t now);
// The whole screen: the rain on black
void ui_saver_draw(void);
#endif

#endif
