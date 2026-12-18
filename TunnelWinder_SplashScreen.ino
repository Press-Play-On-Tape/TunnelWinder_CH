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
