// =====================================================================
//  TunnelWinder - maths and supporting functions
//
//  The track noise hash and number formatting. The trig helpers are in
//  src/Maths.h.
// =====================================================================

// ---------------------------------------------------------------------
//  Hashing (track noise)
// ---------------------------------------------------------------------
int16_t hash16(uint16_t n, uint8_t seed) {
	uint32_t x = (uint32_t)n * 2654435761UL + (uint32_t)seed * 40503UL;
	x ^= x >> 13;
	x *= 0x5bd1e995UL;
	x ^= x >> 15;
	return (int16_t)x;
}

// ---------------------------------------------------------------------
//  Text support
// ---------------------------------------------------------------------
// Number to text (only when it changes, divides are slow)
void numStr(uint32_t n, char *buf) {
	char tmp[11];
	uint8_t i = 0;
	do {
		tmp[i++] = '0' + n % 10;
		n /= 10;
	} while (n);
	while (i) *buf++ = tmp[--i];
	*buf = 0;
}
