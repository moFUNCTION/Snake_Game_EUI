#include "raylib.h"
#include "game_logic.h"
#include "game_assets.h"
#include "game_renderer.h"

#include <cstdlib>
#include <ctime>

// Plays any sounds triggered during the latest game update
void HandleSoundEvents() {
    if (evAteBonus) {
        PlayEatSound(soundEnabled, true, evAteCombo);
    } else if (evAteNormal) {
        PlayEatSound(soundEnabled, false, evAteCombo);
    }

    if (evBonusSpawned) {
        PlayBonusSpawnSound(soundEnabled);
    }

    if (evMatchWon) {
        PlayWinSound(soundEnabled);
    } else if (evCrashed) {
        PlayCrashSound(soundEnabled);
    }
}

// Responds to menu, pause, and game-over buttons clicked in the last frame
void HandleUIActions() {
    if (uiClicked) {
        PlayClickSound(soundEnabled);
    }

    if (uiModeChanged) {
        StartNewRound(true);
        gameScreen = SCREEN_MENU;
    }

    if (uiStartGame || uiPlayAgain) {
        PlayStartSound(soundEnabled);
        StartNewRound(false);
    } else if (uiBackToMenu) {
        StartNewRound(true);
        gameScreen = SCREEN_MENU;
    } else if (uiTogglePause) {
        if (gameScreen == SCREEN_PLAYING) {
            gameScreen = SCREEN_PAUSED;
        } else if (gameScreen == SCREEN_PAUSED) {
            gameScreen = SCREEN_PLAYING;
        }
    }
}

int main() {
    // Seed random number generator once at startup
    srand(static_cast<unsigned int>(time(0)));

    // Create the game window
    SetConfigFlags(FLAG_MSAA_4X_HINT);
    InitWindow(WINDOW_WIDTH, WINDOW_HEIGHT, "Serpent Meadow - 1P & 2P Snake");
    SetTargetFPS(60);

    // Load textures, sounds, and starting game state
    LoadGameAssets();
    InitGameState();

    // Main game loop: Update -> Play Sounds -> Draw -> Handle UI
    while (!WindowShouldClose()) {
        float dt = MinFloat(GetFrameTime(), 0.05f);

        UpdateGame(dt);
        HandleSoundEvents();

        RenderGameFrame();
        HandleUIActions();
    }

    // Free loaded resources before closing
    UnloadGameAssets();
    CloseWindow();
    return 0;
}
