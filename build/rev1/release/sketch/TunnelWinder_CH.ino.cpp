#include <Arduino.h>
#line 1 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_CH.ino"
// =====================================================================
//  TUNNEL WINDER  -  a time-vortex racer, for CHGame
//
//  Speed down a twisting, swirling vortex tunnel in first person.
//  Steer left/right to ride up the tunnel walls. Go fast enough and you
//  can loop right over the top. Too slow and you'll fall off the ceiling.
//
//  Controls
//    LEFT / RIGHT : ride up the walls
//    UP / DOWN    : throttle / brake
//    B            : fire
//    A            : boost
//    Title screen : A = start, B = toggle sound
//    START (hold 3 s) : back to the SD game menu
//
//  Ported from the Arduboy original (kept in original/). The 128 x 64
//  view is now 128 x 112 at the same scale - nothing is stretched, you
//  just see more of the tunnel - with a 16-pixel HUD strip under it. The
//  tunnel is shaded by depth, bright blue up close fading to deep navy.
//
//  The art is in art/*.png: edit those, then run
//    python3 scripts/make_art.py
//  to rebuild src/images/Images.*. The colours are in src/Palette.h.
//
//  All maths is fixed point (Pharap's FixedPoints library + integers).
//  Angles are in "brads": 256 per full turn.
// =====================================================================

// Arduino finds libraries from the sketch's own includes, so both are named here.
#include <CHGame.h>
#include <CHGfx.h>

#include "src/Types.h"
#include "src/Enums.h"
#include "src/Maths.h"
#include "src/Palette.h"
#include "src/Sounds.h"
#include "src/Enemy.h"
#include "src/Bullet.h"
#include "src/Part.h"
#include "src/Camera.h"
#include "src/Player.h"
#include "src/images/Images.h"

// ---------------------------------------------------------------------
//  Functions in the other tabs (Arduino would generate these; the PC
//  simulator joins the tabs as they are, so they are listed here)
// ---------------------------------------------------------------------
int16_t hash16(uint16_t n, uint8_t seed);
void numStr(uint32_t n, char *buf);
void splashUpdate();
void splashRender();
void titleUpdate();
void titleRender();
void gameOverUpdate();
void gameOverRender();
void drawParts();
void viewClip();
void screenClip();
void drawTunnel();
void drawObjects();
void drawShip(Point at);
void drawHitFlash();
void drawMessage();
void drawHudPanel();
void drawHUD();
void drawImage(const uint8_t *img, int16_t x, int16_t y);
void fastRect(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t col);
void plot(int16_t x, int16_t y, uint8_t col);
void plot(Point p, uint8_t col);
int16_t textP(int16_t x, int16_t y, const char *p, uint8_t col);
int16_t textR(int16_t x, int16_t y, const char *p, uint8_t col);
void textRightR(int16_t x, int16_t y, const char *p, uint8_t col);
int16_t textWidthP(const char *p);
void textCentreP(int16_t y, const char *str, uint8_t col);

// ---------------------------------------------------------------------
//  Game state
// ---------------------------------------------------------------------
GameState state = GameState::Splash;

uint16_t segIdx; // which tunnel segment the camera is in
Fixed8 segPos;   // how far through it (0..SegmentLength)
Player player;   // the player's ship: angle, speed, lives, boost, score
Camera camera;   // first-person camera (position, roll, falling)

// Per-ring data, rebuilt every frame
uint16_t ringZq[Constants::RingCount];  // depth, 1/16 units
uint16_t ringSc[Constants::RingCount];  // FocalLength / z as 8.8
Point ringCentre[Constants::RingCount]; // ring centre in the cross-section (world units)
uint16_t ringIdx0;

// Bend curvature cache, rebuilt when we enter a new segment
PointFixed8 ringBend[Constants::RingCount + 1]; // x = left/right, y = up/down
uint16_t cacheSeg = 0xFFFF;
Fixed8 curvNow;

uint8_t spin;
uint8_t trackSeed;
uint32_t hiscore;
uint8_t stateTimer, msgTimer, spawnTimer;
const char *msg;

Enemy en[Constants::MaxEnemies];
Bullet bl[Constants::MaxBullets];
Part pt[Constants::MaxParticles];
Point hitFlashAt;           // where the last enemy was destroyed
uint8_t hitFlashAge = 0xFF; // frames since then (0xFF = no flash)

// ---------------------------------------------------------------------
//  Saving: the best score and the sound setting, in flash
// ---------------------------------------------------------------------
struct SaveData {
	uint32_t hiscore;
	uint8_t soundOn;
	uint8_t reserved[3];
};

constexpr uint32_t SaveMagic   = save::magic("TWND");
constexpr uint8_t SaveVersion = 1;
bool saveDirty                = false;

#line 123 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_CH.ino"
void loadSave();
#line 132 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_CH.ino"
void flushSave();
#line 143 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_CH.ino"
Fixed8 curvature(uint16_t k, uint8_t ch);
#line 158 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_CH.ino"
void cacheCurves();
#line 168 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_CH.ino"
void buildTunnel();
#line 200 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_CH.ino"
bool prepZ(uint16_t z);
#line 230 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_CH.ino"
Point toScreen(int16_t px, int16_t py, uint16_t sc);
#line 237 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_CH.ino"
Point toScreen(Point p, uint16_t sc);
#line 240 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_CH.ino"
Point projA(int16_t rad, uint8_t a);
#line 247 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_CH.ino"
void burst(Point at, uint8_t n, uint8_t power);
#line 264 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_CH.ino"
void stepParts();
#line 285 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_CH.ino"
void sfxShoot();
#line 286 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_CH.ino"
void sfxHit();
#line 287 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_CH.ino"
void sfxCrash();
#line 288 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_CH.ino"
void sfxLoop();
#line 289 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_CH.ino"
void sfxGate();
#line 291 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_CH.ino"
void showMsg(const char *m);
#line 299 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_CH.ino"
void clearObjects();
#line 306 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_CH.ino"
void resetPlayer();
#line 311 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_CH.ino"
void startGame();
#line 325 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_CH.ino"
void saveHiscore();
#line 333 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_CH.ino"
void crash();
#line 341 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_CH.ino"
void startFall();
#line 349 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_CH.ino"
uint8_t enemyWidth(uint8_t t);
#line 353 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_CH.ino"
uint8_t level();
#line 358 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_CH.ino"
void spawnEnemy(uint8_t type, uint8_t ang);
#line 371 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_CH.ino"
void spawnWave();
#line 398 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_CH.ino"
void updateEnemies();
#line 434 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_CH.ino"
void updateBullets();
#line 466 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_CH.ino"
void fire();
#line 479 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_CH.ino"
void updatePlayer();
#line 546 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_CH.ino"
void updateFall();
#line 551 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_CH.ino"
void advance();
#line 563 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_CH.ino"
void playUpdate();
#line 612 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_CH.ino"
void playRender();
#line 633 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_CH.ino"
void update();
#line 646 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_CH.ino"
void render();
#line 661 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_CH.ino"
void setup();
#line 678 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_CH.ino"
void loop();
#line 41 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_Render.ino"
uint8_t depthColour(uint16_t z);
#line 48 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_Render.ino"
uint8_t railColour(uint16_t z);
#line 57 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_Render.ino"
void setPix(uint8_t x, uint8_t y, uint8_t c);
#line 64 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_Render.ino"
void hfill(uint8_t x0, uint8_t x1, uint8_t y, uint8_t c);
#line 104 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_Render.ino"
int16_t halfWidth(uint16_t ady, int16_t r, uint16_t inv);
#line 113 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_Render.ino"
void maskReset();
#line 130 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_Render.ino"
int32_t chordSide(int16_t x, int16_t y);
#line 134 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_Render.ino"
int32_t chordSide(Point p);
#line 137 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_Render.ino"
void maskedSpan(int16_t x0, int16_t x1, uint8_t y, uint8_t c);
#line 148 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_Render.ino"
bool ringMask(uint8_t j, bool draw, uint8_t c);
#line 244 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_Render.ino"
bool visibleAt(int16_t x, int16_t y, uint16_t z);
#line 257 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_Render.ino"
bool visibleAt(Point p, uint16_t z);
#line 262 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_Render.ino"
uint8_t outcode(int16_t x, int16_t y);
#line 271 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_Render.ino"
void mplot(int16_t x, int16_t y, uint8_t c);
#line 277 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_Render.ino"
void rawLine(uint8_t x0, uint8_t y0, uint8_t x1, uint8_t y1, uint8_t col, bool masked);
#line 306 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_Render.ino"
void clipLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint8_t col, bool masked);
#line 352 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_Render.ino"
void hspan(int16_t x0, int16_t x1, uint8_t y, uint8_t col);
#line 365 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_Render.ino"
int32_t edgeSlope(int16_t dx, int16_t dy);
#line 371 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_Render.ino"
void fastTriangle(int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t x2, int16_t y2, uint8_t col, uint8_t rowMask);
#line 413 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_Render.ino"
void fastTriangle(Point a, Point b, Point c, uint8_t col, uint8_t rowMask);
#line 417 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_Render.ino"
void cline(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint8_t col);
#line 421 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_Render.ino"
void cline(Point a, Point b, uint8_t col);
#line 423 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_Render.ino"
void mline(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint8_t col);
#line 427 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_Render.ino"
void mline(Point a, Point b, uint8_t col);
#line 445 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_Render.ino"
int16_t drawChar3(int16_t x, int16_t y, char c, uint8_t col);
#line 582 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_Render.ino"
void drawEnemy(uint8_t idx);
#line 700 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_Render.ino"
void drawBullet(uint8_t i);
#line 842 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_Render.ino"
uint8_t dialAngle(Fixed8 s);
#line 847 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_Render.ino"
Point dialPoint(uint8_t b, int16_t r);
#line 856 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_Render.ino"
void drawSpeedDial();
#line 10 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_Title.ino"
void drawLogo();
#line 123 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_CH.ino"
void loadSave() {
	SaveData d = { 0, 1, { 0, 0, 0 } };
	save::load(SaveMagic, SaveVersion, d);
	hiscore = d.hiscore;
	audio::setOn(d.soundOn != 0);
}

// Called between gfx_wait() and the next flush (flash writes use the
// display's scratch buffer)
void flushSave() {
	if (!saveDirty) return;
	saveDirty  = false;
	SaveData d = { hiscore, (uint8_t)(audio::on() ? 1 : 0), { 0, 0, 0 } };
	save::store(SaveMagic, SaveVersion, d);
}

// ---------------------------------------------------------------------
//  Track generation: smooth value noise -> bend curvature
// ---------------------------------------------------------------------
// ch 0 = left/right, ch 1 = up/down
Fixed8 curvature(uint16_t k, uint8_t ch) {
	uint8_t seed  = trackSeed + ch * 101;
	uint16_t knot = k >> Constants::BendKnotShift;
	int32_t a = hash16(knot, seed), b = hash16(knot + 1, seed);
	int32_t n = a + (((b - a) * Constants::SmoothStepTable[k & 7]) >> 8);
	if (n > Constants::BendDeadZone) n -= Constants::BendDeadZone;
	else if (n < -Constants::BendDeadZone) n += Constants::BendDeadZone;
	else return 0;                                          // straight section
	int32_t amp = Constants::BendAmplitudeStart + (k >> 1); // bends tighten as you go
	if (amp > Constants::BendAmplitudeMax) amp = Constants::BendAmplitudeMax;
	// vertical: big dips, gentler rises (rises push the far end off the top)
	if (ch) amp = (n < 0) ? amp / 2 : amp * 3 / 4;
	return Fixed8::fromInternal((int16_t)(n * amp / Constants::BendNoiseSpan));
}

void cacheCurves() {
	if (cacheSeg == segIdx) return;
	cacheSeg = segIdx;
	for (uint8_t i = 0; i <= Constants::RingCount; i++) {
		ringBend[i].x = curvature(segIdx + i, 0);
		ringBend[i].y = curvature(segIdx + i, 1);
	}
}

// Work out where each ring's centre is, relative to the camera axis.
void buildTunnel() {
	cacheCurves();
	curvNow = ringBend[0].x;

	// first (partial) segment up to ring 0
	Fixed8 t           = (Constants::SegmentLengthFixed - segPos) / Constants::SegmentLengthFixed;
	Fixed8 tt          = t * t;
	PointFixed16 pos   = { toFix(ringBend[0].x * tt) >> 1, toFix(ringBend[0].y * tt) >> 1 };
	PointFixed16 slope = { toFix(ringBend[0].x * t), toFix(ringBend[0].y * t) };
	uint16_t z0        = (Constants::SegmentLength * 16) - (segPos.getInternal() >> 4);

	for (uint8_t j = 0; j < Constants::RingCount; j++) {
		uint16_t z = z0 + j * (Constants::SegmentLength * 16);
		if (z < 16) z = 16;
		ringZq[j]     = z;
		ringSc[j]     = (uint16_t)(Constants::FocalLength << 10) / (z >> 2);
		ringCentre[j] = Point(pos.x.getInteger(), pos.y.getInteger());
		Fixed16 cx = toFix(ringBend[j + 1].x), cy = toFix(ringBend[j + 1].y);
		pos.x += slope.x + (cx >> 1);
		slope.x += cx;
		pos.y += slope.y + (cy >> 1);
		slope.y += cy;
	}
	ringIdx0 = segIdx + 1;
}

// ---------------------------------------------------------------------
//  Projection
// ---------------------------------------------------------------------
Point projOffset; // ring centre at the current depth, relative to the camera
uint16_t psc;

bool prepZ(uint16_t z) { // z in 1/16 units
	if (z < 6 * 16) return false;
	Point w     = ringCentre[Constants::RingCount - 1];
	uint16_t z0 = 0;
	Point prev(0, 0);
	for (uint8_t j = 0; j < Constants::RingCount; j++) {
		if (z <= ringZq[j]) {
			int16_t d = z - z0;
			if (j == 0) { // partial first segment
				int16_t span = ringZq[0];
				w.x          = (int16_t)((int32_t)ringCentre[0].x * d / span);
				w.y          = (int16_t)((int32_t)ringCentre[0].y * d / span);
			}
			else { // rings are SegmentLength*16 apart: multiply, don't divide
				uint16_t t = (uint16_t)(((uint32_t)d * (65536UL / (Constants::SegmentLength * 16))) >> 8); // 0..256
				w.x        = prev.x + (int16_t)(((int32_t)(ringCentre[j].x - prev.x) * t) >> 8);
				w.y        = prev.y + (int16_t)(((int32_t)(ringCentre[j].y - prev.y) * t) >> 8);
			}
			break;
		}
		z0   = ringZq[j];
		prev = ringCentre[j];
	}
	projOffset.x = w.x - camera.pos.x;
	projOffset.y = w.y - camera.pos.y;
	psc          = (uint16_t)(Constants::FocalLength << 10) / (z >> 2);
	return true;
}

// Rotate a cross-section point into screen space and project it
inline Point toScreen(int16_t px, int16_t py, uint16_t sc) {
	int16_t rx = ((int32_t)px * camera.cosRoll - (int32_t)py * camera.sinRoll) >> 15;
	int16_t ry = ((int32_t)px * camera.sinRoll + (int32_t)py * camera.cosRoll) >> 15;
	return Point(Constants::ScreenCentreX + (int16_t)(((int32_t)rx * sc) >> 8),
	             Constants::HorizonY + (int16_t)(((int32_t)ry * sc) >> 8));
}

inline Point toScreen(Point p, uint16_t sc) { return toScreen(p.x, p.y, sc); }

// Project a point 'rad' from the tunnel axis at world angle 'a'
Point projA(int16_t rad, uint8_t a) {
	return toScreen(projOffset.x + ((rad * isin(a)) >> 7), projOffset.y + ((rad * icos(a)) >> 7), psc);
}

// ---------------------------------------------------------------------
//  Particles
// ---------------------------------------------------------------------
void burst(Point at, uint8_t n, uint8_t power) {

	for (uint8_t i = 0; i < Constants::MaxParticles && n; i++) {

		if (pt[i].life) continue;

		uint8_t a  = random(256);
		uint8_t p  = random(power / 3, power);
		pt[i].pos  = Point(at.x << 4, at.y << 4);
		pt[i].vx   = (isin(a) * p) >> 7;
		pt[i].vy   = ((icos(a) * p) >> 7) - 8;
		pt[i].life = random(15, 40);
		n--;
	}
}

// Move the sparks (once per logic tick); drawParts() draws them
void stepParts() {

	for (uint8_t i = 0; i < Constants::MaxParticles; i++) {

		Part &p = pt[i];

		if (!p.life) continue;

		p.life--;
		p.pos.x += p.vx;
		p.pos.y += p.vy;
		if (p.vy < 40) p.vy++;
		int16_t x = p.pos.x >> 4, y = p.pos.y >> 4;

		if (x < -1 || x > Constants::ViewRight || y < -1 || y > Constants::ViewBottom) p.life = 0;
	}
}

// ---------------------------------------------------------------------
//  Sound helpers
// ---------------------------------------------------------------------
void sfxShoot() { Sounds::play(Sfx::Shoot); }
void sfxHit() { Sounds::play(Sfx::Hit); }
void sfxCrash() { Sounds::play(Sfx::Crash); }
void sfxLoop() { Sounds::play(Sfx::Loop); }
void sfxGate() { Sounds::play(Sfx::Gate); }

void showMsg(const char *m) {
	msg      = m;
	msgTimer = 60;
}

// ---------------------------------------------------------------------
//  Game flow
// ---------------------------------------------------------------------
void clearObjects() {
	for (uint8_t i = 0; i < Constants::MaxEnemies; i++) en[i].type = E_NONE;
	for (uint8_t i = 0; i < Constants::MaxBullets; i++) bl[i].on = false;
	for (uint8_t i = 0; i < Constants::MaxParticles; i++) pt[i].life = 0;
	hitFlashAge = 0xFF;
}

void resetPlayer() {
	player.reset();
	camera.placeOnWall(player.theta);
}

void startGame() {
	randomSeed(micros()); // the player has pressed a button: a different game each time
	segIdx    = 0;
	segPos    = 0;
	cacheSeg  = 0xFFFF;
	trackSeed = random(256);
	player.newGame();
	camera.placeOnWall(player.theta);
	clearObjects();
	spawnTimer = 90;
	msgTimer   = 0;
	state      = GameState::Play;
}

void saveHiscore() {

	if (player.score > hiscore) {
		hiscore   = player.score;
		saveDirty = true;
	}
}

void crash() {

	state      = GameState::Crash;
	stateTimer = 80;
	burst(Point(Constants::ShipScreenX, Constants::ShipScreenY), Constants::MaxParticles, 60);
	sfxCrash();
}

void startFall() {

	state = GameState::Fall;
	camera.startFall(player.theta, player.omega);
	showMsg("TOO SLOW");
}


uint8_t enemyWidth(uint8_t t) {
	return t == E_GATE ? Constants::GateHalfWidth : (t == E_DRONE ? Constants::DroneHalfWidth : Constants::MineHalfWidth);
}

uint8_t level() {
	uint16_t l = segIdx / 150;
	return l > 8 ? 8 : l;
}

void spawnEnemy(uint8_t type, uint8_t ang) {
	for (uint8_t i = 0; i < Constants::MaxEnemies; i++) {
		if (en[i].type) continue;
		en[i].type   = type;
		en[i].ang    = ang;
		en[i].z      = Constants::SpawnDistance - toFix(segPos);
		en[i].hp     = (type == E_DRONE) ? 2 : 1;
		en[i].flash  = 0;
		en[i].passed = false;
		return;
	}
}

void spawnWave() {
	uint8_t lvl = level();
	uint8_t r   = random(100);

	if (r < 35) {
		spawnEnemy(E_MINE, player.angle() + (int8_t)random(-30, 31));
	}
	else if (r < 50) {
		uint8_t b = random(256);
		spawnEnemy(E_MINE, b);
		spawnEnemy(E_MINE, b + 85);
		spawnEnemy(E_MINE, b + 170);
	}
	else if (r < 75) {
		spawnEnemy(E_DRONE, random(256));
	}
	else {
		// Gates: mostly across the floor, so you must climb the walls
		uint8_t ga = (random(3) == 0) ? (uint8_t)random(256) : (uint8_t)0;
		spawnEnemy(E_GATE, ga);
		if (lvl >= 3 && random(2)) spawnEnemy(E_MINE, ga + 128);
	}
	int16_t t = 80 - lvl * 7 + random(30);
	if (t < 22) t = 22;
	spawnTimer = t;
}

void updateEnemies() {
	uint8_t pa     = player.angle();
	Fixed16 vf     = toFix(player.speed);
	Fixed16 droneV = vf + Constants::DroneSpeed + Constants::DroneSpeedIncrement * level();
	for (uint8_t i = 0; i < Constants::MaxEnemies; i++) {
		Enemy &e = en[i];
		if (!e.type) continue;
		if (e.flash) e.flash--;
		if (e.type == E_DRONE) {
			e.z -= droneV;
			if ((chgame.frameCount & 1) && !e.passed) {
				int8_t dd = (int8_t)(uint8_t)(pa - e.ang);
				if (dd > 2) e.ang++;
				else if (dd < -2) e.ang--;
			}
		}
		else {
			e.z -= vf;
		}
		if (!e.passed && e.z < Constants::ShipDistance) {
			e.passed = true;
			if (state == GameState::Play && !player.invuln &&
			    angDiff(e.ang, pa) < enemyWidth(e.type) + Constants::ShipHalfWidth) {
				e.type = E_NONE;
				crash();
				continue;
			}
			if (e.type == E_GATE && state == GameState::Play) {
				player.score += 25;
				sfxGate();
			}
		}
		if (e.z < 2) e.type = E_NONE;
	}
}

void updateBullets() {
	Fixed16 reach = toFix(player.speed) + 5;
	for (uint8_t i = 0; i < Constants::MaxBullets; i++) {
		Bullet &b = bl[i];
		if (!b.on) continue;
		Fixed16 old = b.z;
		b.z += Constants::BulletSpeed;
		for (uint8_t j = 0; j < Constants::MaxEnemies && b.on; j++) {
			Enemy &e = en[j];
			if (!e.type || e.passed || e.type == E_GATE) continue; // bullets fly through gates
			if (e.z > b.z + 2 || e.z + reach < old) continue;
			if (angDiff(e.ang, b.ang) >= enemyWidth(e.type) + 3) continue;
			b.on = false;
			Point hit(Constants::ScreenCentreX, Constants::HorizonY);
			if (prepZ(zq(e.z))) hit = projA(Constants::ShipRadius, e.ang);
			if (--e.hp == 0) {
				player.score += (e.type == E_DRONE) ? 100 : 50;
				burst(hit, 12, 48);
				hitFlashAt  = hit;
				hitFlashAge = 0;
				e.type      = E_NONE;
				sfxHit();
			}
			else {
				e.flash = 8;
				Sounds::play(Sfx::Ding);
			}
		}
		if (zq(b.z) > ringZq[Constants::RingCount - 1]) b.on = false;
	}
}

void fire() {
	for (uint8_t i = 0; i < Constants::MaxBullets; i++) {
		if (bl[i].on) continue;
		bl[i].on        = true;
		bl[i].z         = Constants::ShipDistance;
		bl[i].ang       = player.angle();
		player.fireCool = 7;
		sfxShoot();
		return;
	}
}

// Speed, steering and the wall-riding physics
void updatePlayer() {
	// throttle
	if (chgame.pressed(UP_BUTTON)) player.speed += Constants::Acceleration;
	if (chgame.pressed(DOWN_BUTTON)) player.speed -= Constants::Deceleration;

	player.boosting = chgame.pressed(A_BUTTON) && player.boost > 0;
	if (player.boosting) {
		player.speed += Constants::BoostAcceleration;
		player.boost -= 2;
		if (player.boost > Constants::BoostMax) player.boost = 0;
	}
	else if (player.boost < Constants::BoostMax && (chgame.frameCount & 1)) player.boost++;

	Fixed8 cap = player.boosting ? Constants::BoostSpeed : Constants::MaxSpeed;
	if (player.speed > cap) {
		player.speed -= Constants::Drag;
		if (!player.boosting && player.speed < Constants::MaxSpeed) player.speed = Constants::MaxSpeed;
	}
	if (player.speed < Constants::MinSpeed) player.speed = Constants::MinSpeed;

	// steering thrust - weaker and capped lower when you're slow
	player.steerDir = 0;
	if (chgame.pressed(LEFT_BUTTON)) player.steerDir = -1;
	if (chgame.pressed(RIGHT_BUTTON)) player.steerDir = 1;

	Fixed16 vf = toFix(player.speed);
	if (player.steerDir) {
		Fixed16 thrust = Constants::SteerThrustBase + Constants::SteerThrustPerSpeed * vf;
		Fixed16 wrel   = (player.steerDir > 0) ? player.omega : -player.omega;
		if (wrel > 0) {
			Fixed16 eff = Fixed16(1) - wrel / (Constants::MaxAngularRatePerSpeed * vf);
			if (eff < 0) eff = 0;
			thrust = thrust * eff;
		}
		if (player.steerDir > 0) player.omega += thrust;
		else player.omega -= thrust;
	}
	else {
		player.omega -= player.omega >> 5; // tyres grip: drift back to the floor
	}

	uint16_t a = angle16(player.theta);
	player.omega -= fixSin(Constants::Gravity, sin16(a));                                         // gravity
	player.omega -= fixSin(vf * vf * Constants::BendCentrifugalForce * toFix(curvNow), cos16(a)); // bends fling you outward
	player.theta += player.omega;

	if (player.theta >= 128 || player.theta < -128) { // went over the top: a full loop!
		if (player.theta > 0) player.theta -= 256;
		else player.theta += 256;
		player.score += 250;
		showMsg("LOOP!");
		sfxLoop();
	}

	// Not enough speed to stick to the ceiling? You fall off.
	int16_t c = cos16(angle16(player.theta));
	if (c < 0 && player.omega * player.omega < fixSin(Constants::DetachThreshold, -c)) {
		startFall();
		return;
	}

	camera.placeOnWall(player.theta);

	if (player.fireCool) player.fireCool--;
	if (chgame.pressed(B_BUTTON) && !player.fireCool) fire();
}

void updateFall() {
	player.steerDir = 0;
	if (camera.updateFall()) crash();
}

void advance() {
	segPos += player.speed;
	while (segPos >= Constants::SegmentLengthFixed) {
		segPos -= Constants::SegmentLengthFixed;
		segIdx++;
		if (state == GameState::Play) player.score++;
	}
}

// ---------------------------------------------------------------------
//  Screens
// ---------------------------------------------------------------------
void playUpdate() {

	if (hitFlashAge < Constants::HitFlashFrames) hitFlashAge++;
	if (msgTimer) msgTimer--;

	switch (state) {

		case GameState::Play:
			updatePlayer();
			if (state == GameState::Play && --spawnTimer == 0) spawnWave();
			break;

		case GameState::Fall:
			updateFall();
			break;

		case GameState::Crash:
			player.speed -= player.speed >> 4;
			if (--stateTimer == 0) {
				if (--player.lives == 0) {
					saveHiscore();
					state      = GameState::Over;
					stateTimer = 40;
					return;
				}
				else {
					resetPlayer();
					clearObjects();
					player.invuln = 120;
					spawnTimer    = 60;
					state         = GameState::Play;
				}
			}
			break;

		default:
			break;
	}

	if (player.invuln) player.invuln--;

	advance();
	camera.update();
	buildTunnel();
	updateEnemies();
	updateBullets();
	stepParts();
}

void playRender() {

	viewClip();
	drawTunnel();
	drawObjects();

	if (state == GameState::Play || state == GameState::Fall) {
		if (!player.invuln || (chgame.frameCount & 4)) drawShip(Point(Constants::ShipScreenX, Constants::ShipScreenY));
	}

	drawHitFlash();
	drawParts();
	drawMessage();

	if (state == GameState::Crash && stateTimer > 74) fastRect(0, 0, Constants::ViewWidth, Constants::ViewHeight, Colour::White);

	screenClip();
	drawHUD();
}

// One logic tick (50 a second, whatever the drawing does)
void update() {

	spin += 2;

	switch (state) {
		case GameState::Splash: splashUpdate(); break;
		case GameState::Title: titleUpdate(); break;
		case GameState::Over: gameOverUpdate(); break;
		default: playUpdate(); break;
	}
}

// Draw the current state into the framebuffer
void render() {

	gfx_clear(Colour::Black);

	switch (state) {
		case GameState::Splash: splashRender(); break;
		case GameState::Title: titleRender(); break;
		case GameState::Over: gameOverRender(); break;
		default: playRender(); break;
	}
}

// ---------------------------------------------------------------------
//  Arduino entry points
// ---------------------------------------------------------------------
void setup() {

	chgame.boot();
	dbg::begin("TWND 1.0");
	gfx_begin(GFX_DIV2, GFX_12BPP);
	pal::init(Palettes::Splash); // the splash's own colours; the game's come in after it
	pal::setCycling(false);      // 14 and 15 are the game's colours, not FX_A / FX_B
	chgame.setFrameRate(Constants::FrameRate);

	audio::begin(Sounds::Effects, (uint8_t)Sfx::Count);
	loadSave();
	trackSeed = random(256);
	resetPlayer();
	camera.update();
	buildTunnel(); // so the first title frame has a tunnel to draw
}

void loop() {

	dbg::poll();
	if (!chgame.nextFrame()) return;

	// The game logic runs at a fixed 50 Hz. If a heavy frame made the
	// drawing fall behind, catch up (up to three ticks) before drawing
	// again, so the game never slows down. It runs before gfx_wait(), while
	// the last frame is still going out to the panel.
	uint8_t ticks = 0;
	do {
		chgame.pollButtons();
		pal::tick();
		audio::update();
		update();
	} while (++ticks < 3 && chgame.nextFrame());

	gfx_wait(); // the last frame has gone out: draw this one
	dbg::markRenderStart();
	flushSave();
	pal::commit();
	render();
	dbg::markRenderEnd();
	gfx_flushAsync();
}

#line 1 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_GameOver.ino"
// =====================================================================
//  TunnelWinder - game over screen
//
//  The tunnel keeps drifting and spinning behind a GAME OVER banner,
//  with the final score and the best score right-aligned beneath it.
//  A returns to the title screen.
// =====================================================================

void gameOverUpdate() {
	player.speed = 2;
	advance();
	camera.roll += Constants::GameOverDrift;
	camera.update();
	buildTunnel();
	stepParts();

	if (stateTimer) stateTimer--;
	else if (chgame.justPressed(A_BUTTON)) state = GameState::Title;
}

void gameOverRender() {
	viewClip();
	drawTunnel();
	drawParts();

	// GAME OVER image (68x40) with a score box under it, 2 pixels bigger than the text all round
	drawImage(Images::GameOver, 30, 20);
	fastRect(39, 64, 49, 17, Colour::Black);
	char buf[11];
	textP(41, 66, "SCORE", Colour::Grey);
	numStr(player.score, buf);
	textRightR(86, 66, buf, Colour::White);
	textP(41, 74, "BEST", Colour::Grey);
	numStr(hiscore, buf);
	textRightR(86, 74, buf, Colour::Yellow);

	screenClip();
	drawHUD();
}

#line 1 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_Render.ino"
// =====================================================================
//  TunnelWinder - rendering
//
//  Everything that draws to the screen: the occlusion mask, the line,
//  rectangle, triangle and text primitives (straight into CHGfx's 4-bit
//  framebuffer, gfx_fb: two pixels a byte, even x in the low nibble), the
//  tunnel, enemies, bullets, ship, HUD and title logo.
//
//  The tunnel view is the top 128 x 112 of the screen (Constants::View*);
//  the HUD strip is the 16 rows under it. viewClip() keeps the CHGfx calls
//  (rectangles, circles, images) out of the HUD while the view is drawn;
//  the primitives here clip to the view themselves.
//
//  Arduino joins this tab onto the end of TunnelWinder_CH.ino and makes the
//  function prototypes itself, so nothing needs forward-declaring here.
// =====================================================================

// The hot loops - the ring spans, line drawing and line clipping - run from
// SRAM (RAMFUNC), about twice as fast as from flash; the small helpers they
// call are forced inline so they come along. The lookup tables they read
// are in RAM too (src/Enums.h).
#define ALWAYS_INLINE inline __attribute__((always_inline))
// keeps GCC from turning hfill()'s loop back into a memset() call
#define NO_MEMSET __attribute__((optimize("no-tree-loop-distribute-patterns")))

void viewClip() { gfx_setClip(0, 0, Constants::ViewWidth, Constants::ViewHeight); }
void screenClip() { gfx_resetClip(); }

// ---------------------------------------------------------------------
//  Depth shading
//
//  Rings, spiral streaks and the floor track are coloured by how far away
//  they are: bright icy blue up close, fading through the blues to deep
//  navy at the far end (Colour::Tunnel0 .. Tunnel5, src/Palette.h).
//  Indexed by depth in ring spacings (z / 768), so a ring brightens
//  smoothly as it comes towards you rather than jumping when the rings
//  renumber.
// ---------------------------------------------------------------------
const uint8_t DepthShade[16] = { 0, 0, 1, 1, 2, 2, 2, 3, 3, 3, 4, 4, 4, 5, 5, 5 };

inline uint8_t depthColour(uint16_t z) { // z in 1/16 units
	uint16_t k = z / (Constants::SegmentLength * 16);
	if (k > 15) k = 15;
	return Colour::Tunnel0 + DepthShade[k];
}

// The floor track: a step brighter than the walls around it, so it reads
inline uint8_t railColour(uint16_t z) {
	uint8_t c = depthColour(z);
	return c > Colour::Tunnel0 ? c - 1 : c;
}

// ---------------------------------------------------------------------
//  Pixels and spans straight into the framebuffer
// ---------------------------------------------------------------------
// set a pixel (x 0..127, y 0..127, no clipping)
inline __attribute__((always_inline)) void setPix(uint8_t x, uint8_t y, uint8_t c) {
	uint8_t *p = gfx_fb + (uint16_t)y * GFX_FB_STRIDE + (x >> 1);
	if (x & 1) *p = (*p & 0x0F) | (uint8_t)(c << 4);
	else *p = (*p & 0xF0) | c;
}

// fill x0..x1 (x0 <= x1, both on screen) of row y, a byte (two pixels) at a time
ALWAYS_INLINE void hfill(uint8_t x0, uint8_t x1, uint8_t y, uint8_t c) {
	uint8_t *row = gfx_fb + (uint16_t)y * GFX_FB_STRIDE;
	if (x0 & 1) {
		row[x0 >> 1] = (row[x0 >> 1] & 0x0F) | (uint8_t)(c << 4);
		if (x0 == x1) return;
		x0++;
	}
	if (!(x1 & 1)) {
		row[x1 >> 1] = (row[x1 >> 1] & 0xF0) | c;
		if (x0 == x1) return;
		x1--;
	}
	// whole bytes: a plain loop, not memset() (which lives in flash)
	uint8_t v = c * 0x11;
	for (uint8_t *p = row + (x0 >> 1), *e = row + ((x1 + 1) >> 1); p < e;) *p++ = v;
}

// ---------------------------------------------------------------------
//  Occlusion mask
//
//  Looking down a tube, a point is only visible if the line of sight to
//  it passes through the opening of every ring in front of it. On screen
//  each ring's opening is a disc, so the visible area is the intersection
//  of the discs of all nearer rings. We draw the tunnel near-to-far,
//  shrinking a per-row [left, right] span as we go, so the far end gets
//  hidden by the walls when the tunnel bends, dips or rises.
// ---------------------------------------------------------------------
uint8_t mL[Constants::ViewHeight], mR[Constants::ViewHeight]; // visible span per row (empty if mL > mR)
Point ringScreen[Constants::RingCount];                       // ring disc centres on screen
int16_t srd[Constants::RingCount];                            // ring disc radii (< 0 = not drawn)

// Rings that actually cut into the view this frame (near to far), and the
// depth beyond which nothing at all can be seen.
uint8_t partRing[Constants::RingCount], nPart;
uint16_t hiddenZ;
uint8_t yTop, yBot; // rows outside this range are already empty


// Half-width of a disc of radius r, ady rows from its centre (ady <= r).
// inv = 65535 / r. All table lookups - no square roots.
ALWAYS_INLINE int16_t halfWidth(uint16_t ady, int16_t r, uint16_t inv) {
	if (ady >= (uint16_t)r) return 0;
	uint16_t f = (uint16_t)(ady * inv); // ady/r as 0..65535
	uint8_t c  = (f >= 61440) ? Constants::CircleEdgeHalfWidths[(f >> 6) - 960]
	                          : Constants::CircleHalfWidths[f >> 8];
	return (r < 256) ? (int16_t)(((uint16_t)(uint8_t)r * c) >> 8)
	                 : (int16_t)(((uint32_t)r * c) >> 8);
}

void maskReset() {
	for (uint8_t y = 0; y < Constants::ViewHeight; y++) {
		mL[y] = 0;
		mR[y] = Constants::ViewRight;
	}
	nPart   = 0;
	hiddenZ = 0xFFFF;
	yTop    = 0;
	yBot    = Constants::ViewBottom;
}

// Road crop: when on, ring pixels beyond the chord between the two rail
// points (i.e. on the road) are skipped. cSide = which side the centre is on.
bool cropOn;
Point chordL, chordR; // left / right rail points of the current ring
int32_t cSide;

inline int32_t chordSide(int16_t x, int16_t y) {
	return (int32_t)(chordR.x - chordL.x) * (y - chordL.y) - (int32_t)(chordR.y - chordL.y) * (x - chordL.x);
}

inline int32_t chordSide(Point p) { return chordSide(p.x, p.y); }

// Fill part of a row, limited to the visible span
ALWAYS_INLINE void maskedSpan(int16_t x0, int16_t x1, uint8_t y, uint8_t c) {
	if (x0 < mL[y]) x0 = mL[y];
	if (x1 > mR[y]) x1 = mR[y];
	if (x0 > x1) return;
	hfill(x0, x1, y, c);
}

// Draw ring j (if 'draw', in colour c) through the openings of the rings in
// front of it, then narrow the view to this ring's opening. One pass over
// its rows, using the half-width lookup table. Returns false once nothing
// is visible.
RAMFUNC(ringMask) NO_MEMSET bool ringMask(uint8_t j, bool draw, uint8_t c) {
	int16_t cx = ringScreen[j].x, cy = ringScreen[j].y, r = srd[j];
	// whole view inside the disc? (true for most near rings): the ring is
	// off screen and hides nothing
	int16_t mx = max(abs(cx), abs(Constants::ViewRight - cx)), my = max(abs(cy), abs(Constants::ViewBottom - cy));
	if ((int32_t)mx * mx + (int32_t)my * my <= (int32_t)r * r) return true;

	partRing[nPart++] = j;

	int16_t top = cy - r, bot = cy + r;
	int16_t y0 = top < yTop ? yTop : top, y1 = bot > yBot ? yBot : bot;
	// visible rows above/below the disc become hidden
	for (int16_t y = yTop; y <= yBot; y++)
		if (y < y0 || y > y1) {
			mL[y] = 128;
			mR[y] = 0;
		}

	uint16_t inv = 65535u / (uint16_t)r; // one divide per ring
	int16_t prev = (y0 > top) ? halfWidth(abs(y0 - 1 - cy), r, inv) : 0;
	// Road crop: where the rail-to-rail chord crosses each row (24.8 fixed
	// point, stepped down the rows), and which side of it to keep.
	bool crop  = draw && cropOn;
	int16_t cB = chordR.y - chordL.y, cA = chordR.x - chordL.x;
	int32_t xc = 0, xcStep = 0;
	bool keepLeft = false;
	if (crop && cB != 0) {
		xc       = ((int32_t)chordL.x << 8) + ((int32_t)(y0 - chordL.y) * cA * 256) / cB; // one divide per ring
		xcStep   = ((int32_t)cA << 8) / cB;
		keepLeft = (cB > 0) == (cSide > 0); // x < crossing is on the centre's side
	}

	bool any       = false;
	uint8_t newTop = Constants::ViewBottom, newBot = 0;
	for (int16_t y = y0; y <= y1; y++) {
		int16_t hw = halfWidth(abs(y - cy), r, inv);
		if (mL[y] <= mR[y] && draw) { // join this row to the last one
			int16_t hi = hw > prev ? hw : prev, lo = hw > prev ? prev : hw;
			int16_t keepL = -32767, keepR = 32767;
			if (crop) {
				if (cB != 0) {
					int16_t xi = (int16_t)(xc >> 8);
					if (keepLeft) keepR = xi;
					else keepL = xi + 1;
				}
				else if ((((int32_t)cA * (y - chordL.y)) ^ cSide) < 0) {
					keepL = 1;
					keepR = 0; // whole row is road
				}
			}
			int16_t a0 = cx - hi, a1 = cx - lo, b0 = cx + lo, b1 = cx + hi;
			if (a0 < keepL) a0 = keepL;
			if (a1 > keepR) a1 = keepR;
			if (b0 < keepL) b0 = keepL;
			if (b1 > keepR) b1 = keepR;
			maskedSpan(a0, a1, y, c);
			maskedSpan(b0, b1, y, c);
		}
		xc += xcStep;
		if (mL[y] <= mR[y]) {
			int16_t l = cx - hw - 1, rt = cx + hw + 1; // 1px slack for the ring's own edge
			if (l > Constants::ViewRight || rt < 0) {
				mL[y] = 128;
				mR[y] = 0;
			}
			else {
				if (l > mL[y]) mL[y] = l;
				if (rt < mR[y]) mR[y] = rt;
				if (mL[y] <= mR[y]) {
					any = true;
					if (y < newTop) newTop = y;
					newBot = y;
				}
			}
		}
		prev = hw;
	}
	if (!any) {
		hiddenZ = ringZq[j];
		return false;
	}
	for (uint8_t y = yTop; y < newTop; y++) {
		mL[y] = 128;
		mR[y] = 0;
	}
	for (uint8_t y = newBot + 1; y <= yBot; y++) {
		mL[y] = 128;
		mR[y] = 0;
	}
	yTop = newTop;
	yBot = newBot;
	return true;
}

// Is a screen point at depth z (1/16 units) visible through the rings in front?
// Only rings that cut into the view can hide anything.
bool visibleAt(int16_t x, int16_t y, uint16_t z) {
	if (z > hiddenZ) return false;
	for (uint8_t i = 0; i < nPart; i++) {
		uint8_t j = partRing[i];
		if (ringZq[j] >= z) break;
		int16_t r  = srd[j] + 1;
		int16_t dx = x - ringScreen[j].x, dy = y - ringScreen[j].y;
		if (dx > r || dx < -r || dy > r || dy < -r) return false;
		if ((int32_t)dx * dx + (int32_t)dy * dy > (int32_t)r * r) return false;
	}
	return true;
}

inline bool visibleAt(Point p, uint16_t z) { return visibleAt(p.x, p.y, z); }

// ---------------------------------------------------------------------
//  Line drawing: clipped to the view, optionally to the occlusion mask
// ---------------------------------------------------------------------
ALWAYS_INLINE uint8_t outcode(int16_t x, int16_t y) {
	uint8_t c = 0;
	if (x < 0) c |= 1;
	else if (x > Constants::ViewRight) c |= 2;
	if (y < 0) c |= 4;
	else if (y > Constants::ViewBottom) c |= 8;
	return c;
}

inline void mplot(int16_t x, int16_t y, uint8_t c) {
	if ((uint16_t)x < Constants::ViewWidth && (uint16_t)y < Constants::ViewHeight && x >= mL[y] && x <= mR[y]) setPix(x, y, c);
}

// Bresenham straight into the framebuffer. Coordinates must already be
// in the view. 'masked' = through the occlusion mask.
RAMFUNC(rawLine) void rawLine(uint8_t x0, uint8_t y0, uint8_t x1, uint8_t y1, uint8_t col, bool masked) {
	int16_t dx  = x1 > x0 ? x1 - x0 : x0 - x1;
	int16_t dy  = y1 > y0 ? y0 - y1 : y1 - y0; // negative
	int8_t sx   = x0 < x1 ? 1 : -1;
	int8_t sy   = y0 < y1 ? 1 : -1;
	int16_t err = dx + dy;
	for (;;) {
		if (!masked || (x0 >= mL[y0] && x0 <= mR[y0])) setPix(x0, y0, col);
		if (x0 == x1 && y0 == y1) return;
		int16_t e2 = 2 * err;
		if (e2 >= dy) {
			err += dy;
			x0 += sx;
		}
		if (e2 <= dx) {
			err += dx;
			y0 += sy;
		}
	}
}

// A single pixel, clipped to the view
void plot(int16_t x, int16_t y, uint8_t col) {
	if ((uint16_t)x >= Constants::ViewWidth || (uint16_t)y >= Constants::ViewHeight) return;
	setPix(x, y, col);
}

void plot(Point p, uint8_t col) { plot(p.x, p.y, col); }

RAMFUNC(clipLine) void clipLine(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint8_t col, bool masked) {
	uint8_t c0 = outcode(x0, y0), c1 = outcode(x1, y1);
	for (;;) {
		if (!(c0 | c1)) {
			rawLine(x0, y0, x1, y1, col, masked);
			return;
		}
		if (c0 & c1) return;
		uint8_t c  = c0 ? c0 : c1;
		int32_t dx = x1 - x0, dy = y1 - y0;
		int16_t x, y;
		if (c & 8) {
			x = x0 + dx * (Constants::ViewBottom - y0) / dy;
			y = Constants::ViewBottom;
		}
		else if (c & 4) {
			x = x0 + dx * (0 - y0) / dy;
			y = 0;
		}
		else if (c & 2) {
			y = y0 + dy * (Constants::ViewRight - x0) / dx;
			x = Constants::ViewRight;
		}
		else {
			y = y0 + dy * (0 - x0) / dx;
			x = 0;
		}
		if (c == c0) {
			x0 = x;
			y0 = y;
			c0 = outcode(x0, y0);
		}
		else {
			x1 = x;
			y1 = y;
			c1 = outcode(x1, y1);
		}
	}
}

// Filled rectangle (clipped by CHGfx's clip rectangle - see viewClip())
void fastRect(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t col) {
	gfx_fillRect(x, y, w, h, col);
}

// Horizontal span in the view
inline void hspan(int16_t x0, int16_t x1, uint8_t y, uint8_t col) {
	if (x0 > x1) {
		int16_t t = x0;
		x0        = x1;
		x1        = t;
	}
	if (x1 < 0 || x0 > Constants::ViewRight) return;
	if (x0 < 0) x0 = 0;
	if (x1 > Constants::ViewRight) x1 = Constants::ViewRight;
	hfill(x0, x1, y, col);
}

// Edge slope as 16.16 fixed point
inline int32_t edgeSlope(int16_t dx, int16_t dy) {
	return ((int32_t)dx << 16) / dy;
}

// Filled triangle: clipped to the view, one divide per edge, no per-row multiplies
// rowMask 0 = solid, 1 = every other row (a mesh, half the cost)
void fastTriangle(int16_t x0, int16_t y0, int16_t x1, int16_t y1, int16_t x2, int16_t y2, uint8_t col, uint8_t rowMask) {
	int16_t t;
	if (y0 > y1) {
		t  = y0;
		y0 = y1;
		y1 = t;
		t  = x0;
		x0 = x1;
		x1 = t;
	}
	if (y1 > y2) {
		t  = y1;
		y1 = y2;
		y2 = t;
		t  = x1;
		x1 = x2;
		x2 = t;
	}
	if (y0 > y1) {
		t  = y0;
		y0 = y1;
		y1 = t;
		t  = x0;
		x0 = x1;
		x1 = t;
	}
	if (y2 < 0 || y0 > Constants::ViewBottom || y0 == y2) return;
	int32_t sLong  = edgeSlope(x2 - x0, y2 - y0);
	int32_t sA     = (y1 > y0) ? edgeSlope(x1 - x0, y1 - y0) : 0;
	int32_t sB     = (y2 > y1) ? edgeSlope(x2 - x1, y2 - y1) : 0;
	int16_t yStart = y0 < 0 ? 0 : y0, yEnd = y2 > Constants::ViewBottom ? Constants::ViewBottom : y2;
	int32_t xl = ((int32_t)x0 << 16) + sLong * (yStart - y0) + 0x8000;
	int32_t xs = (yStart < y1) ? ((int32_t)x0 << 16) + sA * (yStart - y0) + 0x8000
	                           : ((int32_t)x1 << 16) + sB * (yStart - y1) + 0x8000;
	for (int16_t y = yStart; y <= yEnd; y++) {
		if (y == y1) xs = ((int32_t)x1 << 16) + 0x8000;
		if (!(y & rowMask)) hspan((int16_t)(xl >> 16), (int16_t)(xs >> 16), y, col);
		xl += sLong;
		xs += (y < y1) ? sA : sB;
	}
}

inline void fastTriangle(Point a, Point b, Point c, uint8_t col, uint8_t rowMask) {
	fastTriangle(a.x, a.y, b.x, b.y, c.x, c.y, col, rowMask);
}

inline void cline(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint8_t col) {
	clipLine(x0, y0, x1, y1, col, false);
}

inline void cline(Point a, Point b, uint8_t col) { cline(a.x, a.y, b.x, b.y, col); }

inline void mline(int16_t x0, int16_t y0, int16_t x1, int16_t y1, uint8_t col) {
	clipLine(x0, y0, x1, y1, col, true);
}

inline void mline(Point a, Point b, uint8_t col) { mline(a.x, a.y, b.x, b.y, col); }

// ---------------------------------------------------------------------
//  Images (art/*.png via scripts/make_art.py): width, height, 4-bit pixels
// ---------------------------------------------------------------------
void drawImage(const uint8_t *img, int16_t x, int16_t y) {
	gfx_blit(img + 2, x, y, img[0], img[1], Colour::Clear);
}

// ---------------------------------------------------------------------
//  Text: the 3x5 font (art/Font3x5.png), anywhere on the screen
// ---------------------------------------------------------------------
constexpr uint8_t FontDigitIndex       = 26;
constexpr uint8_t FontExclamationIndex = 36;
constexpr uint8_t FontDotIndex         = 37;
constexpr uint8_t FontColonIndex       = 38;

// One character in colour 'col'. Returns the x for the next character.
int16_t drawChar3(int16_t x, int16_t y, char c, uint8_t col) {
	uint8_t idx;
	if (c >= 'a' && c <= 'z') c -= 32;
	if (c >= 'A' && c <= 'Z') idx = c - 'A';
	else if (c >= '0' && c <= '9') idx = FontDigitIndex + c - '0';
	else if (c == '!') idx = FontExclamationIndex;
	else if (c == '.') idx = FontDotIndex;
	else if (c == ':') idx = FontColonIndex;
	else return x + 3; // space (and anything unknown)
	const uint8_t *g = Images::Font3x5 + idx * 3;
	for (uint8_t i = 0; i < 3; i++, x++) {
		if ((uint16_t)x >= Constants::ScreenWidth) continue;
		uint8_t b = g[i];
		for (uint8_t r = 0; b; r++, b >>= 1)
			if ((b & 1) && (uint16_t)(y + r) < Constants::ScreenHeight) setPix(x, y + r, col);
	}
	return x + 1;
}

int16_t textP(int16_t x, int16_t y, const char *p, uint8_t col) {
	while (*p) x = drawChar3(x, y, *p++, col);
	return x;
}

int16_t textR(int16_t x, int16_t y, const char *p, uint8_t col) { return textP(x, y, p, col); }

// Right-aligned so the last character ends at x - 1
void textRightR(int16_t x, int16_t y, const char *p, uint8_t col) {
	textP(x - 4 * (int16_t)strlen(p), y, p, col);
}

// Width in pixels of a string (4 per character, 3 per space, no trailing gap)
int16_t textWidthP(const char *p) {
	int16_t w = -1;
	char c;
	while ((c = *p++)) w += (c == ' ') ? 3 : 4;
	return w;
}

// Centred on screen
void textCentreP(int16_t y, const char *str, uint8_t col) {
	textP(64 - textWidthP(str) / 2, y, str, col);
}

// ---------------------------------------------------------------------
//  Drawing: the vortex tunnel
// ---------------------------------------------------------------------
void drawTunnel() {
	for (uint8_t j = 0; j < Constants::RingCount; j++) {
		if (ringZq[j] < Constants::NearClipZ * 16) {
			srd[j] = -1;
			continue;
		}
		ringScreen[j] = toScreen(ringCentre[j].x - camera.pos.x, ringCentre[j].y - camera.pos.y, ringSc[j]);
		srd[j]        = (int16_t)(((uint32_t)Constants::TunnelRadius * ringSc[j]) >> 8);
	}

	maskReset();

	Point arm[Constants::SpiralArmCount];
	bool armHave      = false;
	uint8_t armOnRoad = 0; // bit per arm: last point was on the road

	Point railL0(0, 0), railR0(0, 0);
	bool railHave = false;
	uint16_t al   = ((uint16_t)(uint8_t)(-Constants::RailHalfWidth) << 8) - camera.roll16;
	uint16_t ar   = ((uint16_t)Constants::RailHalfWidth << 8) - camera.roll16;
	int16_t sl = sin16(al), cl = cos16(al), sR = sin16(ar), cR = cos16(ar);

	// Near to far: each piece is drawn through the openings of the rings in
	// front of it, then this ring's opening narrows the view further.
	bool open = true;
	for (uint8_t j = 0; j < Constants::RingCount; j++) {
		if (srd[j] < 0) continue;
		uint16_t w    = ringIdx0 + j;
		int16_t r     = srd[j];
		uint8_t shade = depthColour(ringZq[j]);

		// swirling spiral streaks - the time vortex
		if (j < Constants::RingCount - 3) {
			for (uint8_t k = 0; k < Constants::SpiralArmCount; k++) {
				uint8_t base = k * (256 / Constants::SpiralArmCount) + spin;
				uint16_t a   = ((uint16_t)(uint8_t)(base + w * Constants::VortexTwist) << 8) - camera.roll16;
				Point p(ringScreen[j].x + mulSinFast(r, sin16(a)), ringScreen[j].y + mulSinFast(r, cos16(a)));
				// keep the road clear: skip segments that touch it
				bool onRoad = j < Constants::RingCount - 4 && angDiff(base + w * Constants::VortexTwist, 0) <= Constants::RailHalfWidth;
				if (armHave && ((w + k) & 3) != 0 && !onRoad && !(armOnRoad & (1 << k)))
					mline(arm[k], p, shade);
				if (onRoad) armOnRoad |= 1 << k;
				else armOnRoad &= ~(1 << k);
				arm[k] = p;
			}
			armHave = true;
		}

		// the track along the floor - so you can see yourself climb the walls
		if (j < Constants::RingCount - 4) {
			uint8_t rail = railColour(ringZq[j]);
			Point railL(ringScreen[j].x + mulSinFast(r, sl), ringScreen[j].y + mulSinFast(r, cl));
			Point railR(ringScreen[j].x + mulSinFast(r, sR), ringScreen[j].y + mulSinFast(r, cR));
			if (railHave) {
				mline(railL0, railL, rail);
				mline(railR0, railR, rail);
			}
			if (w & 1) mline(railL, railR, rail);
			railL0   = railL;
			railR0   = railR;
			railHave = true;
			// crop this ring where it crosses the road
			chordL = railL;
			chordR = railR;
			cSide  = chordSide(ringScreen[j]);
			cropOn = (railL.x != railR.x || railL.y != railR.y) && cSide != 0;
		}
		else {
			cropOn = false;
		}

		// every other ring is drawn; every ring narrows the view
		if (!ringMask(j, (w & 1) == 0, shade)) {
			open = false;
			break;
		}
	}

	// the light at the end of the tunnel (if you can see that far)
	if (open) {
		Point c = ringScreen[Constants::RingCount - 1];
		for (int8_t dy = -2; dy <= 2; dy++)
			for (int8_t dx = -2; dx <= 2; dx++)
				if (dx * dx + dy * dy <= 5) mplot(c.x + dx, c.y + dy, Colour::White);
	}
}

// ---------------------------------------------------------------------
//  Drawing: enemies, bullets, ship, HUD
// ---------------------------------------------------------------------
void drawEnemy(uint8_t idx) {
	Enemy &e = en[idx];
	if (e.z < 16) return;
	uint16_t z = zq(e.z);
	if (z > ringZq[Constants::RingCount - 1]) return;
	prepZ(z);

	if (e.type == E_GATE) {
		// project the barrier once: outer (wall) and inner edge at each step
		Point outer[Constants::GateStepCount], inner[Constants::GateStepCount];
		uint16_t vis = 0; // bit per step: both ends visible
		for (uint8_t k = 0; k < Constants::GateStepCount; k++) {
			uint8_t a = e.ang - Constants::GateHalfWidth + k * Constants::GateStep;
			outer[k]  = projA(Constants::TunnelRadius, a);
			inner[k]  = projA(Constants::TunnelRadius - 30, a);
			if (visibleAt(outer[k], z) && visibleAt(inner[k], z)) vis |= 1 << k;
		}
		// solid yellow barrier: two triangles per cell between the wall and inner edge
		for (uint8_t k = 1; k < Constants::GateStepCount; k++) {
			if ((vis & (3 << (k - 1))) != (3u << (k - 1))) continue;
			fastTriangle(outer[k - 1], outer[k], inner[k - 1], Colour::Yellow, 0);
			fastTriangle(outer[k], inner[k], inner[k - 1], Colour::Yellow, 0);
		}
		// black hazard stripes across it (doubled up when it's close)
		bool thick = psc > 512;
		for (uint8_t k = 1; k + 1 < Constants::GateStepCount; k++) {
			if ((vis & (3 << (k - 1))) != (3u << (k - 1))) continue;
			if (!(k & 1)) continue;
			cline(outer[k - 1], inner[k], Colour::Black);
			if (thick) cline(outer[k - 1].x + 1, outer[k - 1].y, inner[k].x + 1, inner[k].y, Colour::Black);
		}
		return;
	}

	Point at = projA(Constants::ShipRadius, e.ang);
	if (!visibleAt(at, z)) return; // hidden round a bend
	int16_t x = at.x, y = at.y;
	if (e.type == E_MINE) {
		// red ball with four orange spikes, ringed in black so it reads
		// against the tunnel lines even when far away
		int16_t r = (int16_t)((14 * (uint32_t)psc) >> 8);
		if (r < 4) {
			// distant: a tiny star that flips between + and x so it twinkles
			int8_t L = r < 2 ? 2 : 3;
			// black outline hugs the star shape (core + arms), not a square
			fastRect(x - 2, y - 2, 5, 5, Colour::Black);
			if (spin & 8) {
				for (int8_t o = -1; o <= 1; o += 2) {
					cline(x - L + o, y - L, x + L + o, y + L, Colour::Black);
					cline(x - L, y - L + o, x + L, y + L + o, Colour::Black);
					cline(x - L + o, y + L, x + L + o, y - L, Colour::Black);
					cline(x - L, y + L + o, x + L, y - L + o, Colour::Black);
				}
				cline(x - L, y - L, x + L, y + L, Colour::Orange);
				cline(x - L, y + L, x + L, y - L, Colour::Orange);
			}
			else {
				fastRect(x - L - 1, y - 1, 2 * L + 3, 3, Colour::Black);
				fastRect(x - 1, y - L - 1, 3, 2 * L + 3, Colour::Black);
				fastRect(x - L, y, 2 * L + 1, 1, Colour::Orange);
				cline(x, y - L, x, y + L, Colour::Orange);
			}
			fastRect(x - 1, y - 1, 3, 3, Colour::Red);
			return;
		}
		int16_t rc = (r * 3) >> 3; // ball radius
		int16_t w  = r / 6;        // extra spike width at the base
		Point tip[4];
		int8_t dx[4], dy[4];
		for (uint8_t i = 0; i < 4; i++) {
			uint8_t a = spin * 3 + i * 64;
			dx[i]     = isin(a);
			dy[i]     = icos(a);
			tip[i]    = Point(x + ((dx[i] * r) >> 7), y + ((dy[i] * r) >> 7));
		}
		// black outline: ball + each spike widened by a pixel all round
		gfx_fillCircle(x, y, rc + 2, Colour::Black);
		for (uint8_t i = 0; i < 4; i++)
			for (int8_t ox = -1; ox <= 2; ox++)
				for (int8_t oy = -1; oy <= 2; oy++)
					if (ox == -1 || ox == 2 || oy == -1 || oy == 2)
						cline(x + ox, y + oy, tip[i].x + ox, tip[i].y + oy, Colour::Black);
		// 2px-thick spikes (tapered wider at the base when close)
		for (uint8_t i = 0; i < 4; i++) {
			cline(at, tip[i], Colour::Orange);
			cline(x + 1, y, tip[i].x + 1, tip[i].y, Colour::Orange);
			cline(x, y + 1, tip[i].x, tip[i].y + 1, Colour::Orange);
			if (w) {
				int16_t bx = x + ((dx[i] * rc) >> 7), by = y + ((dy[i] * rc) >> 7);
				int16_t px = (dy[i] * w) >> 7, py = (dx[i] * w) >> 7;
				fastTriangle(tip[i], Point(bx + px, by - py), Point(bx - px, by + py), Colour::Orange, 0);
			}
		}
		gfx_fillCircle(x, y, rc, Colour::Red);
		if (rc >= 3) gfx_fillCircle(x, y, rc / 3, Colour::Yellow); // glowing core
	}
	else { // drone
		int16_t r = (int16_t)((10 * (uint32_t)psc) >> 8);
		if (r < 1) {
			fastRect(x - 1, y - 1, 3, 3, Colour::Black);
			plot(at, Colour::Pink);
			return;
		}
		gfx_fillCircle(x, y, r + 1, Colour::Black);
		if (e.flash & 2) {
			gfx_circle(x, y, r, Colour::White);
		}
		else {
			gfx_fillCircle(x, y, r, Colour::Pink);
			if (r >= 3) {
				gfx_fillCircle(x, y, r / 2, Colour::Black);
				uint8_t a = spin * 4;
				plot(x + ((isin(a) * (r / 3)) >> 7), y, Colour::White);
			}
		}
	}
}

void drawBullet(uint8_t i) {
	uint16_t z = zq(bl[i].z);
	if (!prepZ(z)) return;
	Point tail = projA(Constants::ShipRadius, bl[i].ang);
	prepZ(z + 18 * 16);
	Point head = projA(Constants::ShipRadius, bl[i].ang);
	if (!visibleAt(tail, z)) return;
	int16_t x1 = tail.x, y1 = tail.y, x2 = head.x, y2 = head.y;
	// black outline first so the bolt stands out against the tunnel,
	// then a 2px-wide bolt: a white core with a cyan edge
	for (int8_t oy = -1; oy <= 1; oy++) {
		cline(x1 - 1, y1 + oy, x2 - 1, y2 + oy, Colour::Black);
		cline(x1 + 2, y1 + oy, x2 + 2, y2 + oy, Colour::Black);
	}
	cline(x1, y1 - 1, x2, y2 - 1, Colour::Black);
	cline(x1 + 1, y1 - 1, x2 + 1, y2 - 1, Colour::Black);
	cline(x1, y1 + 1, x2, y2 + 1, Colour::Black);
	cline(x1 + 1, y1 + 1, x2 + 1, y2 + 1, Colour::Black);
	cline(tail, head, Colour::White);
	cline(x1 + 1, y1, x2 + 1, y2, Colour::Cyan);
}

// Enemies, gates and bullets, farthest first, so a solid gate hides
// whatever is behind it and nearer things draw over it.
void drawObjects() {
	uint16_t drawnE = 0;
	uint8_t drawnB  = 0;
	for (;;) {
		Fixed16 best  = -1;
		int8_t bi     = -1;
		bool isBullet = false;
		for (uint8_t i = 0; i < Constants::MaxEnemies; i++)
			if (en[i].type && !(drawnE & (1 << i)) && en[i].z > best) {
				best     = en[i].z;
				bi       = i;
				isBullet = false;
			}
		for (uint8_t i = 0; i < Constants::MaxBullets; i++)
			if (bl[i].on && !(drawnB & (1 << i)) && bl[i].z > best) {
				best     = bl[i].z;
				bi       = i;
				isBullet = true;
			}
		if (bi < 0) return;
		if (isBullet) {
			drawnB |= 1 << bi;
			drawBullet(bi);
		}
		else {
			drawnE |= 1 << bi;
			drawEnemy(bi);
		}
	}
}

// Player ship from art/Ship_00..02.png (bank left, straight, bank right)
// with the exhaust from art/ShipExhaust_00..07.png (0-3 normal, 4-7
// boosting). 'at' is the ship's centre point.
void drawShip(Point at) {
	drawImage(Images::Ship[player.steerDir + 1], at.x - 14, at.y - 4);
	uint8_t f = (chgame.frameCount & 3) + (player.boosting ? 4 : 0);
	drawImage(Images::ShipExhaust[f], at.x - 4, at.y + 5);
}

// Destroyed-enemy flash: a solid burst for two frames, then a ring that
// grows and fades, each ringed in black so it shows on the tunnel.
void drawHitFlash() {
	if (hitFlashAge >= Constants::HitFlashFrames) return;
	int16_t x = hitFlashAt.x, y = hitFlashAt.y;
	uint8_t age = hitFlashAge;
	if (age < 3) {
		// solid burst with a hot core, on a 2px black backing
		uint8_t r = 5 + age * 2;
		gfx_fillCircle(x, y, r + 2, Colour::Black);
		gfx_fillCircle(x, y, r, Colour::Yellow);
		gfx_fillCircle(x, y, age + 1, Colour::White);
	}
	else {
		// shock ring with 2px of black either side
		uint8_t r = 6 + age * 2;
		for (int8_t o = -2; o <= 2; o++)
			if (o) gfx_circle(x, y, r + o, Colour::Black);
		gfx_circle(x, y, r, Colour::Orange);
	}
}

// Sparks: all the black outlines first, then the hot centres, so one
// spark's outline never hides another. Young sparks are 2x2 and yellow,
// fading ones 1 pixel and orange. (stepParts() moves them.)
void drawParts() {
	for (uint8_t i = 0; i < Constants::MaxParticles; i++) {
		Part &p = pt[i];
		if (!p.life) continue;
		int16_t x = p.pos.x >> 4, y = p.pos.y >> 4;
		if (p.life > 12) fastRect(x - 1, y - 1, 4, 4, Colour::Black);
		else fastRect(x - 1, y - 1, 3, 3, Colour::Black);
	}
	for (uint8_t i = 0; i < Constants::MaxParticles; i++) {
		Part &p = pt[i];
		if (!p.life) continue;
		int16_t x = p.pos.x >> 4, y = p.pos.y >> 4;
		if (p.life > 12) fastRect(x, y, 2, 2, Colour::Yellow);
		else plot(x, y, Colour::Orange);
	}
}

// "LOOP!", "TOO SLOW": flashes at the top of the view
void drawMessage() {
	if (!msgTimer) return;
	if (msgTimer > 20 || (msgTimer & 2)) {
		int16_t w = textWidthP(msg);
		fastRect(62 - w / 2, 9, w + 5, 9, Colour::Black);
		textP(64 - w / 2, 11, msg, Colour::Yellow);
	}
}

// ---------------------------------------------------------------------
//  The HUD: the 16-pixel strip under the view
//
//    SCORE    .-.    BOOST       LIVES
//    12345   / | \   #####     ^ ^ ^
//
//  The speed dial sweeps left to right from 0 to BoostSpeed. Its face
//  shows the zones - grey: too slow to climb far, orange: you'll climb but
//  fall off the ceiling, cyan: fast enough to loop. At loop speed the cyan
//  zone flashes white.
// ---------------------------------------------------------------------
void drawHudPanel() {
	fastRect(0, Constants::HudY, Constants::ScreenWidth, Constants::HudHeight, Colour::Panel);
	fastRect(0, Constants::HudY, Constants::ScreenWidth, 1, Colour::Tunnel2);
}

constexpr int16_t DialX = 46;                     // pivot
constexpr int16_t DialY = Constants::HudY + 14;
constexpr int16_t DialR = 11;

// The dial sweeps from DialLeft (speed 0) to DialRight (BoostSpeed), in
// brads: 128 = left, 64 = up, 0 = right. Not quite flat at either end, so
// the needle never lies along the bottom of the panel.
constexpr int16_t DialLeft  = 120;
constexpr int16_t DialRight = 8;

inline uint8_t dialAngle(Fixed8 s) {
	int16_t b = DialLeft - (int32_t)s.getInternal() * (DialLeft - DialRight) / Constants::BoostSpeed.getInternal();
	return b < DialRight ? DialRight : (b > DialLeft ? DialLeft : b);
}

inline Point dialPoint(uint8_t b, int16_t r) {
	return Point(DialX + (r * icos(b)) / 127, DialY - (r * isin(b)) / 127);
}

// The dial face is art/SpeedDial_00.png (a solid half-disc, its pivot
// DialR pixels in from the left and down from the top); SpeedDial_01.png
// is the same with the loop zone lit, swapped in to flash it at loop
// speed. The zones are painted in: if ClimbSpeed or LoopSpeed change,
// move the colour edges (brads from the right: loop zone to 35, orange to 68).
void drawSpeedDial() {
	bool fast = player.speed >= Constants::LoopSpeed;
	drawImage(Images::SpeedDial[fast && (chgame.frameCount & 8) ? 1 : 0], DialX - DialR, DialY - DialR);

	// the needle: 2 pixels of red with a black line either side, side by
	// side across the needle (left/right when it points mostly up, above/
	// below when it points mostly sideways), so it reads at every angle and
	// on every zone colour
	Point tip = dialPoint(dialAngle(player.speed), DialR - 2);
	bool steep = abs(tip.y - DialY) >= abs(tip.x - DialX);
	int8_t ox = steep ? 1 : 0, oy = steep ? 0 : 1;
	gfx_line(DialX - ox, DialY - oy, tip.x - ox, tip.y - oy, Colour::Black);
	gfx_line(DialX + 2 * ox, DialY + 2 * oy, tip.x + 2 * ox, tip.y + 2 * oy, Colour::Black);
	gfx_line(DialX, DialY, tip.x, tip.y, Colour::Red);
	gfx_line(DialX + ox, DialY + oy, tip.x + ox, tip.y + oy, Colour::Red);
	fastRect(DialX - 1, DialY - 1, 3, 3, Colour::White); // the hub
}

char scoreStr[11];
uint32_t scoreShown = 0xFFFFFFFF;

void drawHUD() {
	const int16_t labelY = Constants::HudY + 3;
	const int16_t valueY = Constants::HudY + 9;

	drawHudPanel();

	// score
	if (player.score != scoreShown) {
		scoreShown = player.score;
		numStr(player.score, scoreStr);
	}
	textP(3, labelY, "SCORE", Colour::Grey);
	textP(3, valueY, scoreStr, Colour::White);

	drawSpeedDial();

	// boost: pips, full = solid, empty = hollow, the one currently
	// draining/refilling blinks
	constexpr int16_t boostX = 80; // centre
	constexpr int16_t pipW   = Constants::BoostPipCount * 5 - 1;
	constexpr int16_t pipX   = boostX - pipW / 2;
	textP(boostX - textWidthP("BOOST") / 2, labelY, "BOOST", Colour::Grey);
	for (uint8_t i = 0; i < Constants::BoostPipCount; i++) {
		int16_t x  = pipX + i * 5;
		uint8_t lo = i * (Constants::BoostMax / Constants::BoostPipCount), hi = lo + Constants::BoostMax / Constants::BoostPipCount;
		bool full  = player.boost >= hi;
		bool part  = player.boost > lo && !full;
		uint8_t c  = player.boosting ? Colour::Yellow : Colour::Cyan;
		fastRect(x, valueY, 4, 4, c);
		if (!full && !(part && (chgame.frameCount & 8))) fastRect(x + 1, valueY + 1, 2, 2, Colour::Panel);
	}

	// lives
	textRightR(126, labelY, "LIVES", Colour::Grey);
	for (uint8_t i = 0; i < player.lives; i++)
		drawImage(Images::LifeIcon, 118 - i * 8, valueY);
}

#line 1 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_SplashScreen.ino"
// =====================================================================
//  TunnelWinder - the Press Play On Tape splash
//
//  Curse of Astarok's colour splash (art/Splash_*.png), in its own
//  palette (Palettes::Splash, loaded in setup()). The game's palette
//  comes in when it is left. A 1.6 s loop: a quarter is 20 frames.
// =====================================================================

static constexpr uint8_t ppotFrames = 80;

void splashUpdate() {

	// a press during start-up doesn't skip it
	if (chgame.frameCount > 16 && chgame.justPressed(0xFF)) {
		pal::init(Palettes::Game);
		chgame.clearButtonState();
		state = GameState::Title;
	}
}

void splashRender() {

	constexpr int16_t CentreY = 32;

	drawImage(Images::Splash_PPOT, 32, CentreY + 17);

	uint8_t y = 17;

	switch (chgame.frameCount % ppotFrames) {

		case (ppotFrames * 1 / 4)...(ppotFrames * 2 / 4) - 1:
			y = 30;
			[[fallthrough]];

		case 0 ...(ppotFrames * 1 / 4) - 1:
			drawImage(Images::Splash_Arrow, 91, CentreY + 25); // the 'Play' arrow flashes
			break;

		case (ppotFrames * 2 / 4)...(ppotFrames * 3 / 4) - 1:
			y = 31;
			break;

		default:
			y = 32;
			break;
	}

	// The tape spooling. At y = 17 the dot sits on the tape's border, so it is not drawn.
	if (y != 17) gfx_pixel(52, CentreY + y, Colour::SplashWhite);

	if (y % 2 == 0) drawImage(Images::Splash_Spindle, 45, CentreY + 28);
}

#line 1 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_Title.ino"
// =====================================================================
//  TunnelWinder - title screen
//
//  The swaying tunnel fly-through with the logo, a light-cycle line under
//  it, and "A: START  BEST n" and the sound toggle in the bottom strip.
// =====================================================================

// Title logo, drawn through its own clear pixels so it cuts cleanly
// into the tunnel behind it (no black box needed)
void drawLogo() {
	drawImage(Images::TunnelWinder, Constants::LogoX, Constants::LogoY);

	// horizon line with a light-cycle streak racing along it
	const int16_t ly = Constants::TitleLineY;
	fastRect(0, ly, 128, 3, Colour::Black);
	fastRect(2, ly + 1, 124, 1, Colour::Tunnel0);
	int16_t lx = 157 - (int16_t)((chgame.frameCount * 3) % 200); // races right to left
	fastRect(lx, ly, 24, 3, Colour::White);
	// pattern in front of it (to its left), breaking up the horizon line: reading out from the
	// streak, ....#....#...#..#.##.###.#### then the solid line (bit 0 = nearest)
	uint32_t tail = 0x1EED2210;
	for (uint8_t i = 0; i < 29; i++, tail >>= 1) {
		int16_t x = lx - 1 - i;
		if (x >= 2 && x <= 125) plot(x, ly + 1, (tail & 1) ? Colour::White : Colour::Black); // only over the line
	}
}

void titleUpdate() {
	player.speed = 5;
	advance();
	player.theta = Fixed16::fromInternal((int32_t)sin16((uint16_t)(chgame.frameCount * 209)) * 64); // gentle sway
	camera.placeOnWall(player.theta);
	camera.update();
	buildTunnel();

	if (chgame.justPressed(A_BUTTON)) startGame();
	else if (chgame.justPressed(B_BUTTON)) {
		audio::setOn(!audio::on());
		saveDirty = true;
	}
}

void titleRender() {
	viewClip();
	drawTunnel();
	drawLogo();
	screenClip();

	// The bottom strip: "A: START   BEST n" (only A: START blinks) and the sound icon
	drawHudPanel();
	char buf[11];
	numStr(hiscore, buf);
	const int16_t ty = Constants::HudY + 6;
	if ((chgame.frameCount >> 4) & 1) textP(6, ty, "A: START", Colour::White);
	textR(textP(48, ty, "BEST ", Colour::Grey), ty, buf, Colour::Yellow);
	drawImage(Images::Sound[audio::on() ? 0 : 1], 110, Constants::HudY + 5);
}

#line 1 "/Users/simonholmes/projects/TunnelWinder_CH/TunnelWinder_Utils.ino"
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

