// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bourne Again RadioFoundry Authors
// The list Home of three to five watch slots (core/ui/ui_watch.c): a slot's bars from its level and its own floor,
// and when its last reading is too old to show
#include <stdio.h>
#include "ui/ui_watch.h"

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

// 6 dB a bar above the slot's floor, the first at 6 dB; none without a reading or a floor (0: none yet)
static void test_watch_bars(void)
{
	CHECK(ui_watch_bars(-120, -120) == 0);
	CHECK(ui_watch_bars(-115, -120) == 0);
	CHECK(ui_watch_bars(-114, -120) == 1);
	CHECK(ui_watch_bars(-108, -120) == 2);
	CHECK(ui_watch_bars(-80, -120) == 6);
	CHECK(ui_watch_bars(0, -120) == 0);
	CHECK(ui_watch_bars(-80, 0) == 0);
}

// Not read for more than a pass over the slots (1.5 s each at most) and the wait after a call
static void test_watch_stale(void)
{
	CHECK(!ui_watch_stale(5500, 3, 1000));
	CHECK(ui_watch_stale(5501, 3, 1000));
}

int main(void)
{
	test_watch_bars();
	test_watch_stale();
	printf(fails ? "# FAILED uiWatchTest: %d\n" : "# PASSED uiWatchTest\n", fails);
	return fails != 0;
}
