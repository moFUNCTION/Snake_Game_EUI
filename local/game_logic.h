#ifndef GAME_LOGIC_H
#define GAME_LOGIC_H

#include "raylib.h"
#include <string>

// Board, window, and array size constants
const int BOARD_WIDTH = 24, BOARD_HEIGHT = 18, CELL_SIZE = 36, ARENA_PAD = 18, HUD_HEIGHT = 72;
const int MAX_SNAKE_LEN = BOARD_WIDTH * BOARD_HEIGHT, MAX_OBSTACLES = 20, MAX_PARTICLES = 220;
const int MAX_POPUPS = 32, MAX_SHOCKWAVES = 16, MAX_BULGES = 8, MAX_FIREFLIES = 28;
const int MAX_INPUT_QUEUE = 3, MAX_NAME_LEN = 32;
const int WINDOW_WIDTH = BOARD_WIDTH * CELL_SIZE + ARENA_PAD * 2;
const int WINDOW_HEIGHT = HUD_HEIGHT + BOARD_HEIGHT * CELL_SIZE + ARENA_PAD * 2;

// Game state constants (instead of enum)
const int SCREEN_MENU = 0, SCREEN_PLAYING = 1, SCREEN_PAUSED = 2, SCREEN_GAMEOVER = 3;
const int DIR_NONE = 0, DIR_LEFT = 1, DIR_RIGHT = 2, DIR_UP = 3, DIR_DOWN = 4;
const int FOOD_NORMAL = 1, FOOD_BONUS = 2;
const int SKIN_EMERALD_VIPER = 0, SKIN_GOLDEN_PYTHON = 1, SKIN_CRIMSON_CORAL = 2, SKIN_COUNT = 3;

// Screen, settings, and round state
extern int gameScreen, selectedSkin, selectedDiff, obsCount, highScore, speedDelayMs;
extern char nameBuffer[MAX_NAME_LEN];
extern bool soundEnabled, newHighScore, gameOver;
extern float comboMaxTime;

// Player snake state (1D parallel arrays)
extern bool snakeAlive, snakeBlinkClosing;
extern std::string snakeName;
extern int snakeSkin, snakeScore, snakeApples, snakeBonus, snakeCombo, snakeMaxCombo;
extern int snakeLen, snakeDir, snakeQueueCount, snakeCrashedObs;
extern int snakeX[MAX_SNAKE_LEN], snakeY[MAX_SNAKE_LEN];
extern int snakePrevX[MAX_SNAKE_LEN], snakePrevY[MAX_SNAKE_LEN], snakeQueue[MAX_INPUT_QUEUE];
extern float snakeComboTimer, snakeScorePulse, snakeTongueTimer, snakeTongueExtend, snakeTongueWave;
extern float snakeBlinkTimer, snakeBlinkAmount, snakeMouthOpen, snakeDeathAngle;
extern bool bulgeActive[MAX_BULGES];
extern float bulgeProgress[MAX_BULGES], bulgeStrength[MAX_BULGES];

// Timing & screen shake
extern double stepTimer;
extern float moveProgress, totalTime, slitherPhase, hitStopTimer, deathTimer, hudFlash;
extern float shakeIntensity, shakeOffsetX, shakeOffsetY;

// Food & rock obstacles
extern bool foodActive;
extern int foodX, foodY, foodType, foodStepsLeft, foodStepsTotal, activeObsCount;
extern int obsX[MAX_OBSTACLES], obsY[MAX_OBSTACLES];
extern float foodSpawnAnim;

// Visual effects parallel arrays
extern bool partActive[MAX_PARTICLES], popupActive[MAX_POPUPS], waveActive[MAX_SHOCKWAVES];
extern float partX[MAX_PARTICLES], partY[MAX_PARTICLES], partVX[MAX_PARTICLES], partVY[MAX_PARTICLES];
extern float partSize[MAX_PARTICLES], partLife[MAX_PARTICLES], partMaxLife[MAX_PARTICLES];
extern float partRot[MAX_PARTICLES], partRotSpeed[MAX_PARTICLES], partGravity[MAX_PARTICLES];
extern int partShape[MAX_PARTICLES], popupFontSize[MAX_POPUPS];
extern Color partColor[MAX_PARTICLES], popupColor[MAX_POPUPS], waveColor[MAX_SHOCKWAVES];
extern float popupX[MAX_POPUPS], popupY[MAX_POPUPS], popupVX[MAX_POPUPS], popupVY[MAX_POPUPS];
extern float popupLife[MAX_POPUPS], popupMaxLife[MAX_POPUPS];
extern std::string popupText[MAX_POPUPS];
extern float waveX[MAX_SHOCKWAVES], waveY[MAX_SHOCKWAVES], waveRadius[MAX_SHOCKWAVES];
extern float waveMaxRadius[MAX_SHOCKWAVES], waveLife[MAX_SHOCKWAVES], waveMaxLife[MAX_SHOCKWAVES];
extern float flyX[MAX_FIREFLIES], flyY[MAX_FIREFLIES], flyVX[MAX_FIREFLIES], flyVY[MAX_FIREFLIES];
extern float flyPhase[MAX_FIREFLIES], flySpeed[MAX_FIREFLIES], flySize[MAX_FIREFLIES];

// Sound event flags read by main.cpp
extern bool evAteNormal, evAteBonus, evCrashed, evBonusSpawned;
extern int evAteCombo;

// Shared helper, lifecycle, and query functions
float ClampFloat(float value, float minVal, float maxVal);
float MinFloat(float a, float b);
float MaxFloat(float a, float b);
std::string IntToStr(int value);

void GridToWorldCenter(int gx, int gy, float& outX, float& outY);
void DirToDelta(int dir, int& dx, int& dy);
int OppositeDir(int dir);

void LoadHighScore();
void SaveHighScore();
void InitGameState();
void StartNewRound();
void HandleGameplayInput();
void UpdateGame(float dt);

int FindObstacleAt(int x, int y);
bool IsObstacleAt(int x, int y);
bool IsSnakeBodyAt(int x, int y, bool includeHead, bool excludeTailTip);
bool HasActiveBonusFood();
int GetDifficultyDelayMs(int difficulty);
std::string GetSkinName(int skinId);

#endif
