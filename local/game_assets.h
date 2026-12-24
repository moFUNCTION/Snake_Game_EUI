#ifndef GAME_ASSETS_H
#define GAME_ASSETS_H

#include "raylib.h"
#include "game_logic.h"

// ============================================================================
// 1. Snake Color Theme Parallel Arrays (indexed by skinId 0..2)
// ============================================================================

extern const Color palBodyBase[SKIN_COUNT];
extern const Color palBodyDark[SKIN_COUNT];
extern const Color palBodyLight[SKIN_COUNT];
extern const Color palBelly[SKIN_COUNT];
extern const Color palPatternDark[SKIN_COUNT];
extern const Color palPatternAccent[SKIN_COUNT];
extern const Color palHeadBase[SKIN_COUNT];
extern const Color palHeadMark[SKIN_COUNT];
extern const Color palIris[SKIN_COUNT];
extern const Color palPupil[SKIN_COUNT];
extern const Color palTongue[SKIN_COUNT];
extern const Color palSwatch[SKIN_COUNT];

// ============================================================================
// 2. Loaded Textures and Sound Effects
// ============================================================================

extern bool texturesLoaded;
extern bool audioReady;

extern Texture2D boardTex;
extern Texture2D rockTex;
extern Texture2D appleTex;
extern Texture2D bonusTex;
extern Texture2D glowTex;
extern Texture2D shadowTex;
extern Texture2D scaleTex;

extern Sound sfxEat;
extern Sound sfxBonus;
extern Sound sfxCrash;
extern Sound sfxClick;
extern Sound sfxStart;
extern Sound sfxBonusSpawn;
extern Sound sfxWin;

// Safe palette index helper
int ValidSkinIndex(int skinId);

// Load and free all textures and sounds
void LoadGameAssets();
void UnloadGameAssets();

// Safe sound playback functions
void PlayEatSound(bool enabled, bool isBonus, int comboCount);
void PlayCrashSound(bool enabled);
void PlayClickSound(bool enabled);
void PlayStartSound(bool enabled);
void PlayBonusSpawnSound(bool enabled);
void PlayWinSound(bool enabled);

#endif
