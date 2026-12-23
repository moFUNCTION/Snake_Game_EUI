#pragma once

#include "game_logic.h"
#include "game_assets.h"

// Button/keyboard actions returned by the renderer each frame
struct UIActions {
    bool startGame = false;
    bool playAgain = false;
    bool backToMenu = false;
    bool togglePause = false;
    bool modeChanged = false;
    bool clickedUI = false;
};

// Draws the entire frame (board, snakes, food, effects, HUD, and menus)
UIActions RenderGameFrame(GameState& state, const GameAssets& assets);
