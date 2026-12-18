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
