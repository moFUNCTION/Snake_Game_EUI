#include "raylib.h"
#include "game_logic.h"
#include "game_assets.h"
#include "game_renderer.h"

#include <cstdlib>
#include <ctime>
#include <algorithm>

int main() {
    srand(static_cast<unsigned int>(time(nullptr)));

    SetConfigFlags(FLAG_MSAA_4X_HINT);
    InitWindow(WINDOW_WIDTH, WINDOW_HEIGHT, "Serpent Meadow - Realistic Snake");
    SetTargetFPS(60);

    GameAssets assets = LoadGameAssets();
    GameState state;
    InitGameState(state);

    while (!WindowShouldClose()) {
        float dt = std::min(GetFrameTime(), 0.05f);

        UpdateGame(state, dt);

        // Trigger synthesized audio from emitted game logic events
        if (state.soundEvents.ateBonus) {
            PlayEatSound(assets, state.soundEnabled, true, state.comboCount);
        } else if (state.soundEvents.ateNormal) {
            PlayEatSound(assets, state.soundEnabled, false, state.comboCount);
        }
        if (state.soundEvents.bonusSpawned) {
            PlayBonusSpawnSound(assets, state.soundEnabled);
        }
        if (state.soundEvents.crashed) {
            PlayCrashSound(assets, state.soundEnabled);
        }

        UIActions actions = RenderGameFrame(state, assets);

        if (actions.clickedUI) {
            PlayClickSound(assets, state.soundEnabled);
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
            if (state.screen == SCREEN_PLAYING) state.screen = SCREEN_PAUSED;
            else if (state.screen == SCREEN_PAUSED) state.screen = SCREEN_PLAYING;
        }
    }

    UnloadGameAssets(assets);
    CloseWindow();
    return 0;
}
