#line 1 "/Users/simonholmes/projects/TunnelWinder_CH/original/src/Enemy.h"
#pragma once

#include <stdint.h>
#include "Types.h"

enum : uint8_t { E_NONE,
                 E_MINE,
                 E_DRONE,
                 E_GATE };

struct Enemy {
	Fixed16 z; // distance ahead of the camera
	uint8_t type, ang, hp, flash;
	bool passed;
};
