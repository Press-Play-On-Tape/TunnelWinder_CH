#line 1 "/Users/simonholmes/projects/TunnelWinder_CH/original/src/Enums.h"
#pragma once

#include <stdint.h>
#include <Arduboy2.h>
#include "Types.h"

struct PointFixed16 {
	Fixed16 x;
	Fixed16 y;
};

struct PointFixed8 {
	Fixed8 x;
	Fixed8 y;
};

enum class GameState : uint8_t {
	Splash,
	Title,
	Play,
	Fall,
	Crash,
	Over,
};

namespace Constants {

	// ---------------------------------------------------------------------
	//  Display / camera
	// ---------------------------------------------------------------------
	constexpr int16_t FrameRate = 50;

	constexpr int16_t TunnelRadius   = 100; // tunnel radius (world units)
	constexpr int16_t CameraRadius   = 75;  // camera distance from tunnel axis (25 above wall)
	constexpr int16_t ShipRadius     = 94;  // ship / enemy distance from axis (6 above wall)
	constexpr int16_t FocalLength    = 60;  // focal length (pixels)
	constexpr int16_t ScreenCentreX  = 64;  // screen centre x
	constexpr int16_t HorizonY       = 22;  // vanishing point y
	constexpr int16_t SegmentLength  = 48;  // distance between tunnel rings
	constexpr int16_t RingCount      = 15;  // number of rings (view distance RingCount * SegmentLength = 720)
	constexpr int16_t NearClipZ      = 20;  // don't draw rings closer than this
	constexpr int16_t ShipDistance   = 38;  // ship distance ahead of camera
	constexpr int16_t ShipScreenX    = 64;
	constexpr int16_t ShipScreenY    = 52; // = HorizonY + eye-ship height (19) * FocalLength / ShipDistance
	constexpr int16_t VortexTwist    = 13; // vortex twist per ring (brads)
	constexpr int16_t SpiralArmCount = 4;  // spiral arms
	constexpr int16_t RailHalfWidth  = 14; // floor track half-width (brads)
	constexpr int16_t BendKnotShift  = 3;  // a new bend every 2^3 = 8 rings

	// ---------------------------------------------------------------------
	//  Wall-riding physics (brads, per frame)
	// ---------------------------------------------------------------------
	constexpr Fixed16 Gravity                = 0.0489;   // gravity as angular accel (g / R)
	constexpr Fixed16 SteerThrustBase        = 0.0163;   // steering thrust base
	constexpr Fixed16 SteerThrustPerSpeed    = 0.00489;  // steering thrust per unit speed
	constexpr Fixed16 MaxAngularRatePerSpeed = 0.3667;   // max angular rate per unit speed
	constexpr Fixed16 DetachThreshold        = 1.992;    // fall-off threshold (Gravity * brads/radian)
	constexpr Fixed16 BendCentrifugalForce   = 0.000032; // centrifugal push on bends
	constexpr Fixed16 FallSpeedScale         = 1.841;    // brads/frame -> world units/frame at CameraRadius
	constexpr Fixed16 FallGravity            = 0.12;     // gravity while falling (world units)
	constexpr Fixed16 GameOverDrift          = 0.4;      // game-over camera spin
	constexpr Fixed16 DroneSpeed             = 1.0;
	constexpr Fixed16 DroneSpeedIncrement    = 0.15;
	constexpr Fixed16 BulletSpeed            = 9;
	constexpr Fixed16 SpawnDistance          = (RingCount - 1) * SegmentLength;

	// ---------------------------------------------------------------------
	//  Forward speed and boost
	// ---------------------------------------------------------------------
	constexpr Fixed8 MinSpeed           = 2;
	constexpr Fixed8 StartSpeed         = 4;
	constexpr Fixed8 MaxSpeed           = 10;
	constexpr Fixed8 BoostSpeed         = 13;
	constexpr Fixed8 Acceleration       = 0.05;
	constexpr Fixed8 Deceleration       = 0.1;
	constexpr Fixed8 BoostAcceleration  = 0.2;
	constexpr Fixed8 Drag               = 0.06;
	constexpr Fixed8 SegmentLengthFixed = SegmentLength;

	constexpr int16_t BoostMax      = 120;
	constexpr int16_t BoostPipCount = 5;
	constexpr int16_t BoostPipX     = 128 - BoostPipCount * 5;

	// ---------------------------------------------------------------------
	//  Track bends (SQ7x8 internal units: curvature x SegmentLength^2)
	// ---------------------------------------------------------------------
	constexpr int16_t BendDeadZone       = 4915;  // dead zone in the noise -> straights
	constexpr int16_t BendNoiseSpan      = 27853; // 32768 - BendDeadZone
	constexpr int16_t BendAmplitudeStart = 1008;  // ~3.9 units / seg^2
	constexpr int16_t BendAmplitudeMax   = 1656;  // ~6.5 units / seg^2

	// ---------------------------------------------------------------------
	//  Enemy widths (half width, brads)
	// ---------------------------------------------------------------------
	constexpr int16_t MineHalfWidth  = 12;
	constexpr int16_t DroneHalfWidth = 6;
	constexpr int16_t GateHalfWidth  = 24;
	constexpr int16_t ShipHalfWidth  = 5;
	constexpr int16_t GateStep       = 6;
	constexpr int16_t GateStepCount  = 2 * GateHalfWidth / GateStep + 1; // 9 steps across a gate

	// ---------------------------------------------------------------------
	//  Object pools
	// ---------------------------------------------------------------------
	constexpr uint8_t MaxEnemies     = 7;
	constexpr uint8_t MaxBullets     = 4;
	constexpr uint8_t MaxParticles   = 24;
	constexpr uint8_t HitFlashFrames = 8; // length of the destroyed-enemy flash

	// ---------------------------------------------------------------------
	//  Save data
	// ---------------------------------------------------------------------
	constexpr uint16_t EepromAddress = EEPROM_STORAGE_SPACE_START + 420;
	constexpr uint8_t EepromMagic    = 0x7E;

	// ---------------------------------------------------------------------
	//  Font3x5 glyph indices
	// ---------------------------------------------------------------------
	constexpr uint8_t FontDigitIndex       = 26;
	constexpr uint8_t FontExclamationIndex = 36;
	constexpr uint8_t FontDotIndex         = 37;
	constexpr uint8_t FontColonIndex       = 38;

	// ---------------------------------------------------------------------
	//  Title screen
	// ---------------------------------------------------------------------
	constexpr int16_t LogoX = (128 - 100) / 2;
	constexpr int16_t LogoY = 10;

	// ---------------------------------------------------------------------
	//  Lookup tables
	// ---------------------------------------------------------------------
	// Sine over a full turn of 256 brads, scaled to +-127
	constexpr int8_t SineTable[256] PROGMEM = {
		0,
		3,
		6,
		9,
		12,
		16,
		19,
		22,
		25,
		28,
		31,
		34,
		37,
		40,
		43,
		46,
		49,
		51,
		54,
		57,
		60,
		63,
		65,
		68,
		71,
		73,
		76,
		78,
		81,
		83,
		85,
		88,
		90,
		92,
		94,
		96,
		98,
		100,
		102,
		104,
		106,
		107,
		109,
		111,
		112,
		113,
		115,
		116,
		117,
		118,
		120,
		121,
		122,
		122,
		123,
		124,
		125,
		125,
		126,
		126,
		126,
		127,
		127,
		127,
		127,
		127,
		127,
		127,
		126,
		126,
		126,
		125,
		125,
		124,
		123,
		122,
		122,
		121,
		120,
		118,
		117,
		116,
		115,
		113,
		112,
		111,
		109,
		107,
		106,
		104,
		102,
		100,
		98,
		96,
		94,
		92,
		90,
		88,
		85,
		83,
		81,
		78,
		76,
		73,
		71,
		68,
		65,
		63,
		60,
		57,
		54,
		51,
		49,
		46,
		43,
		40,
		37,
		34,
		31,
		28,
		25,
		22,
		19,
		16,
		12,
		9,
		6,
		3,
		0,
		-3,
		-6,
		-9,
		-12,
		-16,
		-19,
		-22,
		-25,
		-28,
		-31,
		-34,
		-37,
		-40,
		-43,
		-46,
		-49,
		-51,
		-54,
		-57,
		-60,
		-63,
		-65,
		-68,
		-71,
		-73,
		-76,
		-78,
		-81,
		-83,
		-85,
		-88,
		-90,
		-92,
		-94,
		-96,
		-98,
		-100,
		-102,
		-104,
		-106,
		-107,
		-109,
		-111,
		-112,
		-113,
		-115,
		-116,
		-117,
		-118,
		-120,
		-121,
		-122,
		-122,
		-123,
		-124,
		-125,
		-125,
		-126,
		-126,
		-126,
		-127,
		-127,
		-127,
		-127,
		-127,
		-127,
		-127,
		-126,
		-126,
		-126,
		-125,
		-125,
		-124,
		-123,
		-122,
		-122,
		-121,
		-120,
		-118,
		-117,
		-116,
		-115,
		-113,
		-112,
		-111,
		-109,
		-107,
		-106,
		-104,
		-102,
		-100,
		-98,
		-96,
		-94,
		-92,
		-90,
		-88,
		-85,
		-83,
		-81,
		-78,
		-76,
		-73,
		-71,
		-68,
		-65,
		-63,
		-60,
		-57,
		-54,
		-51,
		-49,
		-46,
		-43,
		-40,
		-37,
		-34,
		-31,
		-28,
		-25,
		-22,
		-19,
		-16,
		-12,
		-9,
		-6,
		-3,
	};

	// smoothstep over 8 steps, x256
	constexpr uint8_t SmoothStepTable[8] PROGMEM = { 0, 11, 40, 81, 128, 175, 216, 245 };

	// Single-bit masks for a screen-buffer byte (kept in RAM for speed)
	constexpr uint8_t BitMasks[8] = { 1, 2, 4, 8, 16, 32, 64, 128 };

	// Circle half-width lookup: CircleHalfWidths[i] = 255 * sqrt(1 - (i/256)^2)
	constexpr uint8_t CircleHalfWidths[256] PROGMEM = {
		255,
		255,
		255,
		255,
		255,
		255,
		255,
		255,
		255,
		255,
		255,
		255,
		255,
		255,
		255,
		255,
		255,
		254,
		254,
		254,
		254,
		254,
		254,
		254,
		254,
		254,
		254,
		254,
		253,
		253,
		253,
		253,
		253,
		253,
		253,
		253,
		252,
		252,
		252,
		252,
		252,
		252,
		252,
		251,
		251,
		251,
		251,
		251,
		250,
		250,
		250,
		250,
		250,
		249,
		249,
		249,
		249,
		249,
		248,
		248,
		248,
		248,
		247,
		247,
		247,
		247,
		246,
		246,
		246,
		246,
		245,
		245,
		245,
		244,
		244,
		244,
		244,
		243,
		243,
		243,
		242,
		242,
		242,
		241,
		241,
		241,
		240,
		240,
		239,
		239,
		239,
		238,
		238,
		238,
		237,
		237,
		236,
		236,
		236,
		235,
		235,
		234,
		234,
		233,
		233,
		233,
		232,
		232,
		231,
		231,
		230,
		230,
		229,
		229,
		228,
		228,
		227,
		227,
		226,
		226,
		225,
		225,
		224,
		224,
		223,
		223,
		222,
		221,
		221,
		220,
		220,
		219,
		218,
		218,
		217,
		217,
		216,
		215,
		215,
		214,
		213,
		213,
		212,
		212,
		211,
		210,
		209,
		209,
		208,
		207,
		207,
		206,
		205,
		204,
		204,
		203,
		202,
		201,
		201,
		200,
		199,
		198,
		197,
		197,
		196,
		195,
		194,
		193,
		192,
		192,
		191,
		190,
		189,
		188,
		187,
		186,
		185,
		184,
		183,
		182,
		181,
		180,
		179,
		178,
		177,
		176,
		175,
		174,
		173,
		172,
		171,
		170,
		169,
		168,
		166,
		165,
		164,
		163,
		162,
		160,
		159,
		158,
		157,
		155,
		154,
		153,
		151,
		150,
		149,
		147,
		146,
		144,
		143,
		141,
		140,
		138,
		137,
		135,
		134,
		132,
		130,
		129,
		127,
		125,
		123,
		122,
		120,
		118,
		116,
		114,
		112,
		110,
		108,
		106,
		103,
		101,
		99,
		96,
		94,
		91,
		89,
		86,
		83,
		80,
		77,
		74,
		71,
		67,
		63,
		59,
		55,
		50,
		45,
		39,
		32,
		23,
	};

	// Finer table for the last 1/16 near the top/bottom of a circle (t = 960..1023 / 1024)
	constexpr uint8_t CircleEdgeHalfWidths[64] PROGMEM = {
		89,
		88,
		87,
		87,
		86,
		85,
		85,
		84,
		83,
		82,
		82,
		81,
		80,
		79,
		79,
		78,
		77,
		76,
		76,
		75,
		74,
		73,
		72,
		71,
		71,
		70,
		69,
		68,
		67,
		66,
		65,
		64,
		63,
		62,
		61,
		60,
		59,
		58,
		57,
		56,
		55,
		54,
		53,
		51,
		50,
		49,
		48,
		46,
		45,
		43,
		42,
		41,
		39,
		37,
		36,
		34,
		32,
		30,
		28,
		25,
		23,
		20,
		16,
		11,
	};

	constexpr uint8_t Font3x5Glyphs[] PROGMEM = {
		0x1F,
		0x05,
		0x1F, // A
		0x1F,
		0x15,
		0x1B, // B
		0x1F,
		0x11,
		0x11, // C
		0x1F,
		0x11,
		0x0E, // D
		0x1F,
		0x15,
		0x11, // E
		0x1F,
		0x05,
		0x01, // F
		0x1F,
		0x11,
		0x1D, // G
		0x1F,
		0x04,
		0x1F, // H
		0x00,
		0x1F,
		0x00, // I
		0x10,
		0x10,
		0x1F, // J
		0x1F,
		0x04,
		0x1B, // K
		0x1F,
		0x10,
		0x10, // L
		0x1F,
		0x06,
		0x1F, // M
		0x1F,
		0x01,
		0x1F, // N
		0x1F,
		0x11,
		0x1F, // O
		0x1F,
		0x05,
		0x07, // P
		0x1F,
		0x31,
		0x1F, // Q
		0x1F,
		0x05,
		0x1B, // R
		0x17,
		0x15,
		0x1D, // S
		0x01,
		0x1F,
		0x01, // T
		0x1F,
		0x10,
		0x1F, // U
		0x0F,
		0x10,
		0x0F, // V
		0x1F,
		0x0C,
		0x1F, // W
		0x1B,
		0x04,
		0x1B, // X
		0x07,
		0x1C,
		0x07, // Y
		0x19,
		0x15,
		0x13, // Z
		0x1F,
		0x11,
		0x1F, // 0
		0x00,
		0x1F,
		0x00, // 1
		0x1D,
		0x15,
		0x17, // 2
		0x11,
		0x15,
		0x1F, // 3
		0x07,
		0x04,
		0x1F, // 4
		0x17,
		0x15,
		0x1D, // 5
		0x1F,
		0x15,
		0x1D, // 6
		0x01,
		0x01,
		0x1F, // 7
		0x1F,
		0x15,
		0x1F, // 8
		0x17,
		0x15,
		0x1F, // 9
		0x00,
		0x17,
		0x00, // !
		0x00,
		0x10,
		0x00, // .
		0x00,
		0x0A,
		0x00, // :   (added for this game)
	};

} // namespace Constants
