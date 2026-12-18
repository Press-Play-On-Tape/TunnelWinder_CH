#line 1 "/Users/simonholmes/projects/TunnelWinder_CH/src/Palette.h"
#pragma once

#include <stdint.h>

// ----------------------------------------------------------------------------
//  The palettes, RGB444 (one hex digit each for red, green and blue).
//
//  scripts/make_art.py reads both tables from this file, so a PNG in art/ is
//  matched against the same colours the game shows: change a colour here,
//  then run  python3 scripts/make_art.py  and rebuild.
//
//  Colour 15 is never drawn: it is "clear" in the art.
//
namespace Palettes {

	static const uint16_t Game[16] = {
		0x000, //  0 black
		0xFFF, //  1 white
		0x9EF, //  2 tunnel: nearest (bright icy blue)
		0x4BF, //  3 tunnel
		0x28E, //  4 tunnel
		0x15B, //  5 tunnel
		0x139, //  6 tunnel
		0x126, //  7 tunnel: farthest (deep navy)
		0xF33, //  8 red
		0xF92, //  9 orange
		0xFE4, // 10 yellow
		0x89A, // 11 grey (HUD labels)
		0x113, // 12 HUD panel
		0x5FF, // 13 cyan
		0xF5D, // 14 pink
		0xF0F, // 15 clear: never drawn
	};

	// The Press Play On Tape splash's own colours (from Curse of Astarok).
	static const uint16_t Splash[16] = {
		0x000, //  0 black
		0xFFF, //  1 white
		0x00F, //  2 blue
		0x29F, //  3 light blue
		0xF04, //  4 red
		0xF91, //  5 orange
		0xFF1, //  6 yellow
		0x174, //  7 dark green
		0x000, 0x000, 0x000, 0x000, 0x000, 0x000, 0x000,
		0xF0F, // 15 clear: never drawn
	};

} // namespace Palettes

namespace Colour {

	constexpr uint8_t Black     = 0;
	constexpr uint8_t White     = 1;
	constexpr uint8_t Tunnel0   = 2; // nearest
	constexpr uint8_t Tunnel1   = 3;
	constexpr uint8_t Tunnel2   = 4;
	constexpr uint8_t Tunnel3   = 5;
	constexpr uint8_t Tunnel4   = 6;
	constexpr uint8_t Tunnel5   = 7; // farthest
	constexpr uint8_t Red       = 8;
	constexpr uint8_t Orange    = 9;
	constexpr uint8_t Yellow    = 10;
	constexpr uint8_t Grey      = 11;
	constexpr uint8_t Panel     = 12;
	constexpr uint8_t Cyan      = 13;
	constexpr uint8_t Pink      = 14;
	constexpr uint8_t Clear     = 15;

	constexpr uint8_t SplashWhite = 1;

} // namespace Colour
