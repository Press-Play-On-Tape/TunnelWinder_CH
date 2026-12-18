#line 1 "/Users/simonholmes/projects/TunnelWinder_CH/src/Types.h"
#pragma once

#include <stdint.h>
#include <FixedPoints.h>
#include <FixedPointsCommon.h>

using Fixed16 = SQ15x16; // physics, distances
using Fixed8  = SQ7x8;   // speed, track curvature

// A screen or cross-section point (Arduboy2 had one of these built in)
struct Point {
	int16_t x;
	int16_t y;

	Point() = default;
	constexpr Point(int16_t x, int16_t y) : x(x), y(y) {}
};
