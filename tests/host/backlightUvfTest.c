// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bourne Again RadioFoundry Authors
// The UV380 family's backlight timing (boards/uv380_family/backlight_uvf.h): when the pin is held fully on, and the
// PWM compare for a brightness. Pure, no hardware
#include <stdio.h>
#include "backlight_uvf.h"

static int failures, checks;
#define CHECK(cond) do { checks++; if (!(cond)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #cond); failures++; } } while (0)

int main(void)
{
	// Held fully on: always while transmitting; while receive audio plays unless Dim during receive is on
	CHECK(!uvf_bl_quiet(false, false, false));
	CHECK(!uvf_bl_quiet(false, false, true));
	CHECK(uvf_bl_quiet(false, true, false));
	CHECK(!uvf_bl_quiet(false, true, true));	// Dim during receive: the PWM stays
	CHECK(uvf_bl_quiet(true, false, false));
	CHECK(uvf_bl_quiet(true, false, true));		// transmit is never dimmed (adjacent channel sidebands)
	CHECK(uvf_bl_quiet(true, true, false));
	CHECK(uvf_bl_quiet(true, true, true));
	// 40 % dims (the compare inside the period, short of the tail) unless held; 0 % stays off when held
	uint16_t dim = uvf_bl_compare(40, uvf_bl_quiet(false, true, true));
	CHECK(dim > 0 && dim < UVF_BL_PERIOD && dim == 40u * UVF_BL_PERIOD / 100u - UVF_BL_TAIL);
	CHECK(uvf_bl_compare(40, uvf_bl_quiet(false, true, false)) == UVF_BL_PERIOD);
	CHECK(uvf_bl_compare(40, uvf_bl_quiet(true, true, true)) == UVF_BL_PERIOD);
	CHECK(uvf_bl_compare(0, uvf_bl_quiet(true, true, true)) == 0);
	printf("# backlightUvfTest: %d checks, %s\n", checks, failures ? "FAILED" : "PASSED");
	return failures != 0;
}
