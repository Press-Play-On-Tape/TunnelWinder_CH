#line 1 "/Users/simonholmes/projects/TunnelWinder_CH/src/Sounds.h"
#pragma once

#include <CHGame.h>

// ----------------------------------------------------------------------------
//  The sound effects: the original's ArduboyTones calls as CHGame step tables
//  (a pitch, the pitch it sweeps to, a length in ms). A higher priority cuts
//  off a lower one that is still sounding.
//
enum class Sfx : uint8_t {
	Shoot,
	Hit,       // enemy destroyed
	Ding,      // drone hit but not destroyed
	Crash,
	Loop,
	Gate,
	Count,
};

namespace Sounds {

	AUDIO_STEPS(SHOOT) = { AUDIO_STEP(1600, 0, 12), AUDIO_STEP(1100, 0, 12) };
	AUDIO_STEPS(HIT)   = { AUDIO_STEP(500, 0, 20), AUDIO_STEP(300, 0, 30) };
	AUDIO_STEPS(DING)  = { AUDIO_STEP(900, 0, 15) };
	AUDIO_STEPS(CRASH) = { AUDIO_STEP(180, 0, 80), AUDIO_STEP(120, 0, 120), AUDIO_STEP(70, 0, 200) };
	AUDIO_STEPS(LOOP)  = { AUDIO_STEP(880, 0, 60), AUDIO_STEP(1175, 0, 60), AUDIO_STEP(1760, 0, 120) };
	AUDIO_STEPS(GATE)  = { AUDIO_STEP(1320, 0, 25) };

	// In the order of Sfx
	static const audio::Effect Effects[] = {
		AUDIO_EFFECT(SHOOT, 1),
		AUDIO_EFFECT(HIT, 3),
		AUDIO_EFFECT(DING, 2),
		AUDIO_EFFECT(CRASH, 5),
		AUDIO_EFFECT(LOOP, 4),
		AUDIO_EFFECT(GATE, 2),
	};

	inline void play(Sfx s) { audio::sfx((uint8_t)s); }

} // namespace Sounds
