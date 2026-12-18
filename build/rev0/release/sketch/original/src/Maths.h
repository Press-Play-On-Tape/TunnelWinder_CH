#line 1 "/Users/simonholmes/projects/TunnelWinder_CH/original/src/Maths.h"
#pragma once

#include <stdint.h>
#include <avr/pgmspace.h>
#include "Types.h"
#include "Enums.h"

// Integer / fixed-point trig on 256-brad angles and conversions between
// the fixed-point types.

inline int8_t isin(uint8_t a) { return (int8_t)pgm_read_byte(&Constants::SineTable[a]); }
inline int8_t icos(uint8_t a) { return isin((uint8_t)(a + 64)); }

// Interpolated sine of an 8.8 brad angle, result x32512
inline int16_t sin16(uint16_t a) {
	uint8_t i = a >> 8, f = a & 0xFF;
	int16_t s0 = isin(i), s1 = isin(i + 1);
	return (s0 << 8) + (s1 - s0) * f;
}
inline int16_t cos16(uint16_t a) { return sin16(a + 0x4000); }

// r * sin, where s comes from sin16()
inline int16_t mulSin(int16_t r, int16_t s) { return ((int32_t)r * s) >> 15; }

// Same, 16-bit only (r up to ~500): fine for drawing
inline int16_t mulSinFast(int16_t r, int16_t s) { return ((r >> 1) * (int8_t)(s >> 8)) >> 6; }

// Fixed16 * sin, where s comes from sin16()
inline Fixed16 fixSin(Fixed16 x, int16_t s) {
	return Fixed16::fromInternal(((x.getInternal() >> 4) * (int32_t)s) >> 11);
}

inline uint16_t angle16(Fixed16 a) { return (uint16_t)(a.getInternal() >> 8); }
inline Fixed16 toFix(Fixed8 s) { return static_cast<Fixed16>(s); }
inline uint16_t zq(Fixed16 z) { return (uint16_t)(z.getInternal() >> 12); }

inline int16_t angDiff(uint8_t a, uint8_t b) {
	int16_t d = (int8_t)(uint8_t)(a - b);
	return d < 0 ? -d : d;
}
