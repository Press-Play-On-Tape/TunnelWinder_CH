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
