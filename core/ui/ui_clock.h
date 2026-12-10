// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// The GPS date and time above item 1 of the Hub (CONFIG_GPS_CLOCK, docs/spec/ui.md): NMEA's UTC moved to a zone
// offset, and the text of the line. Pure, so the host tests run it
#ifndef UI_CLOCK_H
#define UI_CLOCK_H

#include <stdbool.h>
#include <stdint.h>
#include "config.h"
#include "fmt.h"

#if CONFIG_GPS_CLOCK
typedef struct { uint16_t year; uint8_t month, day, hour, minute; } ui_clock_t;

// NMEA's UTC (date ddmmyy, years 2000-2099; time hhmmss) moved by offset_min: false when the fields aren't a date
// and time (month 0 or 13, day 0 or past the month's end, hour 24, minute 60)
bool ui_clock_local(uint32_t date_ddmmyy, uint32_t utc_hms, int16_t offset_min, ui_clock_t *out);
// "UTC", "UTC-6", "UTC+5:30", "UTC+14"
void ui_clock_zone(sbuf_t *b, int16_t offset_min);
// The line: form 0 "2026-12-08  13:42 UTC-6", 1 "12-08  13:42 UTC-6", 2 "13:42 UTC-6". The two spaces split it: the
// Hub draws the date at the left edge and the time at the right (ui_body_line_width)
void ui_clock_text(sbuf_t *b, const ui_clock_t *c, int16_t offset_min, uint8_t form);
#endif

#endif
