#line 1 "/Users/simonholmes/projects/TunnelWinder_CH/original/src/Bullet.h"
#pragma once

#include <stdint.h>
#include "Types.h"

struct Bullet {
	Fixed16 z;
	uint8_t ang;
	bool on;
};
