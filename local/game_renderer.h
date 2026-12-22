#pragma once

#include "game_logic.h"
#include "game_assets.h"

struct UIActions {
    bool startGame = false;
    bool playAgain = false;
    bool backToMenu = false;
    bool togglePause = false;
    bool clickedUI = false;
};

// Renders the full current frame (arena, realistic snake, food, FX, HUD, overlays)
UIActions RenderGameFrame(GameState& state, const GameAssets& assets);
