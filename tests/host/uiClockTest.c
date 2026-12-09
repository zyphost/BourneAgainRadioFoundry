// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The RadioFoundry Authors
// The GPS clock's local date and time (core/ui/ui_clock.c): NMEA's UTC moved by a zone offset, and the line's text
#include <stdio.h>
#include <string.h>
#include "ui/ui_clock.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

// Local time of a date and time, then the line in a form; true when the line equals want
static bool line(uint32_t date, uint32_t hms, int16_t off, uint8_t form, const char *want)
{
	ui_clock_t c;
	char buf[40];
	sbuf_t b;
	if (!ui_clock_local(date, hms, off, &c)) {
		return false;
	}
	sb_init(&b, buf, sizeof buf);
	ui_clock_text(&b, &c, off, form);
	if (strcmp(buf, want)) {
		printf("  got \"%s\", want \"%s\"\n", buf, want);
		return false;
	}
	return true;
}

static void test_local(void)
{
	CHECK(line(81226, 194200, 0, 0, "2026-12-08  19:42 UTC"));
	CHECK(line(81226, 34200, -360, 0, "2026-12-07  21:42 UTC-6"));
	CHECK(line(10126, 30000, -360, 0, "2025-12-31  21:00 UTC-6"));
	CHECK(line(280224, 220000, 330, 0, "2024-02-29  03:30 UTC+5:30"));
	CHECK(line(280200, 220000, 330, 0, "2000-02-29  03:30 UTC+5:30"));	// 2000 is a leap year (divisible by 400)
	CHECK(line(280226, 220000, 330, 0, "2026-03-01  03:30 UTC+5:30"));
	CHECK(line(311226, 235900, 840, 0, "2027-01-01  13:59 UTC+14"));
	CHECK(line(10100, 0, -720, 0, "1999-12-31  12:00 UTC-12"));
	CHECK(line(81226, 194200, -570, 0, "2026-12-08  10:12 UTC-9:30"));
	CHECK(line(81226, 194200, 345, 0, "2026-12-09  01:27 UTC+5:45"));
}

static void test_forms(void)
{
	CHECK(line(81226, 34200, -360, 1, "12-07  21:42 UTC-6"));
	CHECK(line(81226, 34200, -360, 2, "21:42 UTC-6"));
}

// Fields that aren't a date and time
static void test_invalid(void)
{
	ui_clock_t c;
	CHECK(!ui_clock_local(0, 120000, 0, &c));
	CHECK(!ui_clock_local(320126, 120000, 0, &c));
	CHECK(!ui_clock_local(301326, 120000, 0, &c));
	CHECK(!ui_clock_local(300226, 120000, 0, &c));
	CHECK(!ui_clock_local(81226, 240000, 0, &c));
	CHECK(!ui_clock_local(81226, 126000, 0, &c));
}

static void test_zone(void)
{
	static const struct { int16_t off; const char *s; } t[] = {
		{ 0, "UTC" }, { -360, "UTC-6" }, { 330, "UTC+5:30" }, { 840, "UTC+14" }, { -15, "UTC-0:15" },
	};
	for (unsigned i = 0; i < sizeof t / sizeof t[0]; i++) {
		char buf[16];
		sbuf_t b;
		sb_init(&b, buf, sizeof buf);
		ui_clock_zone(&b, t[i].off);
		CHECK(!strcmp(buf, t[i].s));
	}
}

int main(void)
{
	test_local();
	test_forms();
	test_invalid();
	test_zone();
	printf(fails ? "# FAILED uiClockTest: %d\n" : "# PASSED uiClockTest\n", fails);
	return fails != 0;
}
