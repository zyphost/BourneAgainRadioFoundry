// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// The GPS date and time above item 1 of the Hub: NMEA's UTC moved to a zone offset, and the line's text
#include "config.h"
#if CONFIG_GPS_CLOCK
#include "ui_clock.h"

static bool leap(uint16_t y)
{
	return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0;
}

static uint8_t month_days(uint16_t y, uint8_t m)
{
	static const uint8_t d[12] = { 31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
	return (m == 2 && leap(y)) ? 29 : d[m - 1];
}

bool ui_clock_local(uint32_t date_ddmmyy, uint32_t utc_hms, int16_t offset_min, ui_clock_t *out)
{
	uint32_t day = date_ddmmyy / 10000, mon = date_ddmmyy / 100 % 100, yy = date_ddmmyy % 100;
	uint32_t hour = utc_hms / 10000, min = utc_hms / 100 % 100;
	uint16_t year = (uint16_t)(2000 + yy);
	if (date_ddmmyy > 311299 || mon < 1 || mon > 12 || day < 1 || day > month_days(year, (uint8_t)mon) || hour > 23 ||
	    min > 59) {
		return false;
	}
	// The offset is under a day, so the date moves one day at most
	int32_t t = (int32_t)(hour * 60 + min) + offset_min;
	int d = (int)day, m = (int)mon, y = year;
	if (t < 0) {
		t += 1440;
		if (--d < 1) {
			if (--m < 1) {
				m = 12;
				y--;
			}
			d = month_days((uint16_t)y, (uint8_t)m);
		}
	} else if (t >= 1440) {
		t -= 1440;
		if (++d > month_days((uint16_t)y, (uint8_t)m)) {
			d = 1;
			if (++m > 12) {
				m = 1;
				y++;
			}
		}
	}
	out->year = (uint16_t)y;
	out->month = (uint8_t)m;
	out->day = (uint8_t)d;
	out->hour = (uint8_t)(t / 60);
	out->minute = (uint8_t)(t % 60);
	return true;
}

void ui_clock_zone(sbuf_t *b, int16_t offset_min)
{
	sb_str(b, "UTC");
	if (offset_min == 0) {
		return;
	}
	int32_t a = offset_min < 0 ? -(int32_t)offset_min : offset_min;
	sb_chr(b, offset_min < 0 ? '-' : '+');
	sb_u32(b, (uint32_t)(a / 60), 1);
	if (a % 60) {
		sb_chr(b, ':');
		sb_u32(b, (uint32_t)(a % 60), 2);
	}
}

void ui_clock_text(sbuf_t *b, const ui_clock_t *c, int16_t offset_min, uint8_t form)
{
	if (form == 0) {
		sb_u32(b, c->year, 4);
		sb_chr(b, '-');
	}
	if (form <= 1) {
		sb_u32(b, c->month, 2);
		sb_chr(b, '-');
		sb_u32(b, c->day, 2);
		sb_str(b, "  ");
	}
	sb_u32(b, c->hour, 2);
	sb_chr(b, ':');
	sb_u32(b, c->minute, 2);
	sb_chr(b, ' ');
	ui_clock_zone(b, offset_min);
}
#endif
