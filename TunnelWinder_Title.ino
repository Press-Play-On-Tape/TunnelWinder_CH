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
