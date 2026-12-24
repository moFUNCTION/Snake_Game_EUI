#ifndef GAME_RENDERER_H
#define GAME_RENDERER_H

// Button/keyboard action flags set by RenderGameFrame each frame
extern bool uiStartGame;
extern bool uiPlayAgain;
extern bool uiBackToMenu;
extern bool uiTogglePause;
extern bool uiClicked;

// Draws the entire frame (board, snake, food, effects, HUD, and menus)
void RenderGameFrame();

#endif
