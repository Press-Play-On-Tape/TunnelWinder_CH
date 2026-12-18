#line 1 "/Users/simonholmes/projects/TunnelWinder_CH/original/src/Part.h"
#pragma once

#include <stdint.h>
#include <Arduboy2.h>

// Explosion / spark particle
struct Part {
	Point pos; // 1/16 pixel
	int8_t vx, vy;
	uint8_t life;
};
