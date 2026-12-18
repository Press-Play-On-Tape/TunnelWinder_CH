#line 1 "/Users/simonholmes/projects/TunnelWinder_CH/original/src/Camera.h"
#pragma once

#include <stdint.h>
#include <Arduboy2.h>
#include "Types.h"
#include "Enums.h"
#include "Maths.h"

// The first-person camera: where it sits in the tunnel's cross-section and
// how far it's rolled. Normally it rides on the wall with the player; when
// the player falls off it flies free under gravity until it hits the wall.
class Camera {

  public:
	Point pos;       // position in the tunnel cross-section (world units)
	Fixed16 roll;    // roll (brads)
	uint16_t roll16; // roll as 8.8 brads      } cached by update()
	int16_t cosRoll; // cos of roll (x32512)   }
	int16_t sinRoll; // sin of roll (x32512)   }

	PointFixed16 fallPos; // position while falling (sub-pixel)
	PointFixed16 fallVel; // velocity while falling
	Fixed16 rollRate;     // roll speed while falling

	// Recalculate the cached roll values - call once per frame before drawing
	void update() {

		roll16  = angle16(roll);
		cosRoll = cos16(roll16);
		sinRoll = sin16(roll16);
	}

	// Sit on the wall at angle 'theta', rolled to match
	void placeOnWall(Fixed16 theta) {

		uint16_t a = angle16(theta);
		pos.x      = mulSin(Constants::CameraRadius, sin16(a));
		pos.y      = mulSin(Constants::CameraRadius, cos16(a));
		roll       = theta;
	}

	// Fly off the wall at angle 'theta', moving round it at 'omega'
	void startFall(Fixed16 theta, Fixed16 omega) {

		uint16_t a = angle16(theta);
		Fixed16 sp = omega * Constants::FallSpeedScale;
		fallVel.x  = fixSin(sp, cos16(a));
		fallVel.y  = -fixSin(sp, sin16(a));
		fallPos.x  = pos.x;
		fallPos.y  = pos.y;
		rollRate   = omega;
	}

	// One frame of falling. Returns true when the camera hits the wall.
	bool updateFall() {

		fallPos.x += fallVel.x;
		fallPos.y += fallVel.y;
		fallVel.y += Constants::FallGravity;
		roll += rollRate;
		rollRate += rollRate >> 6;
		pos.x = fallPos.x.getInteger();
		pos.y = fallPos.y.getInteger();
		return pos.y > 0 && (int32_t)pos.x * pos.x + (int32_t)pos.y * pos.y >= (int32_t)Constants::CameraRadius * Constants::CameraRadius;
	}
};
