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
