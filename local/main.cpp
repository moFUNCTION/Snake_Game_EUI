#include "raylib.h"
#include "game_logic.h"
#include "game_assets.h"
#include "game_renderer.h"

#include <cstdlib>
#include <ctime>

// Plays any sounds triggered during the latest game update
static void HandleSoundEvents(const GameState& state, const GameAssets& assets) {
    if (state.soundEvents.ateBonus) {
        PlayEatSound(assets, state.soundEnabled, true, state.soundEvents.ateCombo);
    } else if (state.soundEvents.ateNormal) {
        PlayEatSound(assets, state.soundEnabled, false, state.soundEvents.ateCombo);
    }

    if (state.soundEvents.bonusSpawned) {
        PlayBonusSpawnSound(assets, state.soundEnabled);
    }

    if (state.soundEvents.matchWon) {
        PlayWinSound(assets, state.soundEnabled);
    } else if (state.soundEvents.crashed) {
        PlayCrashSound(assets, state.soundEnabled);
    }
}

// Responds to menu, pause, and game-over buttons clicked in the last frame
static void HandleUIActions(GameState& state, const GameAssets& assets, const UIActions& actions) {
    if (actions.clickedUI) {
        PlayClickSound(assets, state.soundEnabled);
    }

    if (actions.modeChanged) {
        StartNewRound(state, true);
        state.screen = SCREEN_MENU;
    }

    if (actions.startGame) {
        PlayStartSound(assets, state.soundEnabled);
        StartNewRound(state, false);
    } else if (actions.playAgain) {
        PlayStartSound(assets, state.soundEnabled);
        StartNewRound(state, false);
    } else if (actions.backToMenu) {
        StartNewRound(state, true);
        state.screen = SCREEN_MENU;
    } else if (actions.togglePause) {
        if (state.screen == SCREEN_PLAYING) {
            state.screen = SCREEN_PAUSED;
        } else if (state.screen == SCREEN_PAUSED) {
            state.screen = SCREEN_PLAYING;
        }
    }
}

int main() {
    // Seed random number generator once at startup
    srand((unsigned int)time(nullptr));

    // Create the game window
    SetConfigFlags(FLAG_MSAA_4X_HINT);
    InitWindow(WINDOW_WIDTH, WINDOW_HEIGHT, "Serpent Meadow - 1P & 2P Snake");
    SetTargetFPS(60);

    // Load textures, sounds, and starting game state
    GameAssets assets = LoadGameAssets();
    GameState state;
    InitGameState(state);

    // Main game loop: Update -> Play Sounds -> Draw -> Handle UI
    while (!WindowShouldClose()) {
        float dt = MinFloat(GetFrameTime(), 0.05f);

        UpdateGame(state, dt);
        HandleSoundEvents(state, assets);

        UIActions actions = RenderGameFrame(state, assets);
        HandleUIActions(state, assets, actions);
    }

    // Free loaded resources before closing
    UnloadGameAssets(assets);
    CloseWindow();
    return 0;
}
