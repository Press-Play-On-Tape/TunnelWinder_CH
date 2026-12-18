#line 1 "/Users/simonholmes/projects/TunnelWinder_CH/original/src/Player.h"
#pragma once

#include <stdint.h>
#include "Types.h"
#include "Enums.h"

// The player's ship: where it is round the tunnel wall, how fast it's
// going, and its lives, boost, gun and score.
class Player {

  public:
	Fixed8 speed;     // forward speed (track units per frame)
	Fixed16 theta;    // angle around the tunnel (brads, 0 = floor, +ve = right wall)
	Fixed16 omega;    // speed around the tunnel (brads per frame)
	int8_t steerDir;  // -1 left, 0 straight, 1 right (also picks the ship frame)
	uint8_t boost;    // boost fuel, 0..BoostMax
	bool boosting;    // boost firing this frame
	uint8_t fireCool; // frames until the gun can fire again
	uint8_t invuln;   // frames of invulnerability left after losing a life
	uint8_t lives;
	uint32_t score;

	// Angle round the tunnel as a whole brad (0..255)
	uint8_t angle() const { return (uint8_t)theta.getInteger(); }

	// Back on the floor at the starting speed (start of a game, or after a crash) ..

	void reset() {

		theta    = 0;
		omega    = 0;
		speed    = Constants::StartSpeed;
		boost    = Constants::BoostMax;
		steerDir = 0;

	}

	// A fresh game: full lives, no score ..

	void newGame() {

		score  = 0;
		lives  = 3;
		invuln = 0;
		reset();

	}

};
