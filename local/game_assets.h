#pragma once

#include "raylib.h"
#include "game_logic.h"

struct SnakePalette {
    const char* name;
    Color bodyBase;       // Main dorsal scale color
    Color bodyDark;       // Flank shadow / deep scale edge
    Color bodyLight;      // Sunlit upper ridge color
    Color belly;          // Ventral cream underbelly
    Color patternDark;    // Dorsal diamond / saddle mark
    Color patternAccent;  // Secondary ring / spot highlight
    Color headBase;       // Head top base tone
    Color headMark;       // Crown arrowhead / stripe
    Color irisColor;      // Eye iris tint
    Color pupilColor;     // Vertical slit pupil
    Color tongueColor;    // Forked tongue color
    Color swatchColor;    // UI swatch color
};

struct GameAssets {
    bool texturesLoaded = false;
    bool audioReady = false;

    // Procedural high-detail textures (no external files required)
    Texture2D boardTex = {0};
    Texture2D rockTex = {0};
    Texture2D appleTex = {0};
    Texture2D bonusTex = {0};
    Texture2D glowTex = {0};
    Texture2D shadowTex = {0};
    Texture2D scaleTex = {0};

    // Procedural synthesized sound effects
    Sound sfxEat = {0};
    Sound sfxBonus = {0};
    Sound sfxCrash = {0};
    Sound sfxClick = {0};
    Sound sfxStart = {0};
    Sound sfxBonusSpawn = {0};
};

// Theme palette access
const SnakePalette& GetSnakePalette(SnakeSkinId skinId);

// Load / unload all procedural textures and sounds
GameAssets LoadGameAssets();
void UnloadGameAssets(GameAssets& assets);

// Safe audio playback helpers
void PlayEatSound(const GameAssets& assets, bool enabled, bool isBonus, int comboCount);
void PlayCrashSound(const GameAssets& assets, bool enabled);
void PlayClickSound(const GameAssets& assets, bool enabled);
void PlayStartSound(const GameAssets& assets, bool enabled);
void PlayBonusSpawnSound(const GameAssets& assets, bool enabled);
