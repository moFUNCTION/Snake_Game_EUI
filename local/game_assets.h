#pragma once

#include "raylib.h"
#include "game_logic.h"

// ============================================================================
// Snake Color Theme (one palette per skin)
// ============================================================================

struct SnakePalette {
    const char* name;
    Color bodyBase;       // Main back scale color
    Color bodyDark;       // Side shadow / deep scale edge
    Color bodyLight;      // Highlighted upper ridge color
    Color belly;          // Underbelly cream color
    Color patternDark;    // Dark saddle stripe color
    Color patternAccent;  // Secondary highlight stripe color
    Color headBase;       // Head top base color
    Color headMark;       // Crown mark on top of head
    Color irisColor;      // Eye iris color
    Color pupilColor;     // Eye vertical pupil color
    Color tongueColor;    // Forked tongue color
    Color swatchColor;    // Color shown on menu/HUD badges
};

// ============================================================================
// All Loaded Textures and Sound Effects
// ============================================================================

struct GameAssets {
    bool texturesLoaded = false;
    bool audioReady = false;

    // Generated textures (no external image files needed)
    Texture2D boardTex = {0};
    Texture2D rockTex = {0};
    Texture2D appleTex = {0};
    Texture2D bonusTex = {0};
    Texture2D glowTex = {0};
    Texture2D shadowTex = {0};
    Texture2D scaleTex = {0};

    // Generated sound effects (no external audio files needed)
    Sound sfxEat = {0};
    Sound sfxBonus = {0};
    Sound sfxCrash = {0};
    Sound sfxClick = {0};
    Sound sfxStart = {0};
    Sound sfxBonusSpawn = {0};
    Sound sfxWin = {0};
};

// Palette lookup
const SnakePalette& GetSnakePalette(SnakeSkinId skinId);

// Load and free all textures and sounds
GameAssets LoadGameAssets();
void UnloadGameAssets(GameAssets& assets);

// Safe sound playback functions
void PlayEatSound(const GameAssets& assets, bool enabled, bool isBonus, int comboCount);
void PlayCrashSound(const GameAssets& assets, bool enabled);
void PlayClickSound(const GameAssets& assets, bool enabled);
void PlayStartSound(const GameAssets& assets, bool enabled);
void PlayBonusSpawnSound(const GameAssets& assets, bool enabled);
void PlayWinSound(const GameAssets& assets, bool enabled);
