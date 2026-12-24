#ifndef GAME_LOGIC_H
#define GAME_LOGIC_H

#include "raylib.h"
#include <string>

// ============================================================================
// 1. Board, Window, and Array Size Constants (Global Constants - Lec 10/11)
// ============================================================================

const int BOARD_WIDTH = 24;
const int BOARD_HEIGHT = 18;
const int CELL_SIZE = 36;
const int ARENA_PAD = 18;
const int HUD_HEIGHT = 72;

const int MAX_PLAYERS = 2;
const int MAX_FOODS = 2;
const int MAX_SNAKE_LEN = BOARD_WIDTH * BOARD_HEIGHT;
const int MAX_OBSTACLES = 20;
const int MAX_PARTICLES = 220;
const int MAX_POPUPS = 32;
const int MAX_SHOCKWAVES = 16;
const int MAX_BULGES = 8;
const int MAX_FIREFLIES = 28;
const int MAX_INPUT_QUEUE = 3;
const int MAX_NAME_LEN = 32;

const int WINDOW_WIDTH = BOARD_WIDTH * CELL_SIZE + ARENA_PAD * 2;
const int WINDOW_HEIGHT = HUD_HEIGHT + BOARD_HEIGHT * CELL_SIZE + ARENA_PAD * 2;

// ============================================================================
// 2. Game State Constants (instead of enum)
// ============================================================================

const int SCREEN_MENU = 0;
const int SCREEN_PLAYING = 1;
const int SCREEN_PAUSED = 2;
const int SCREEN_GAMEOVER = 3;

const int MODE_SOLO = 0;
const int MODE_VERSUS = 1;

const int DIR_NONE = 0;
const int DIR_LEFT = 1;
const int DIR_RIGHT = 2;
const int DIR_UP = 3;
const int DIR_DOWN = 4;

const int FOOD_NORMAL = 1;
const int FOOD_BONUS = 2;

const int SKIN_EMERALD_VIPER = 0;
const int SKIN_GOLDEN_PYTHON = 1;
const int SKIN_CRIMSON_CORAL = 2;
const int SKIN_COUNT = 3;

// ============================================================================
// 3. Shared Game Data (Plain Variables, 1D/2D & Parallel Arrays - Lec 11)
// ============================================================================

// Screen & settings
extern int gameScreen;
extern int gameMode;
extern int activeNameField; // 0 = P1, 1 = P2
extern char nameBuffers[MAX_PLAYERS][MAX_NAME_LEN];
extern int selectedSkins[MAX_PLAYERS];
extern int winCounts[MAX_PLAYERS];

extern int selectedDiff; // 1 = Easy, 2 = Normal, 3 = Hard
extern int obsCount;
extern bool soundEnabled;
extern int highScore;
extern bool newHighScore;

// Round state
extern int speedDelayMs;
extern float comboMaxTime;
extern bool gameOver;
extern bool isDemoMode;
extern int winnerIndex; // -1 = draw, 0 = P1, 1 = P2
extern std::string winReason;
extern float roundElapsed;

// Snakes (parallel 1D and 2D arrays indexed by player index 0 or 1)
extern bool snakeActive[MAX_PLAYERS];
extern bool snakeAlive[MAX_PLAYERS];
extern std::string snakeName[MAX_PLAYERS];
extern int snakeSkin[MAX_PLAYERS];

extern int snakeScore[MAX_PLAYERS];
extern int snakeApples[MAX_PLAYERS];
extern int snakeBonus[MAX_PLAYERS];
extern int snakeCombo[MAX_PLAYERS];
extern int snakeMaxCombo[MAX_PLAYERS];
extern float snakeComboTimer[MAX_PLAYERS];
extern float snakeScorePulse[MAX_PLAYERS];

extern int snakeX[MAX_PLAYERS][MAX_SNAKE_LEN];
extern int snakeY[MAX_PLAYERS][MAX_SNAKE_LEN];
extern int snakePrevX[MAX_PLAYERS][MAX_SNAKE_LEN];
extern int snakePrevY[MAX_PLAYERS][MAX_SNAKE_LEN];
extern int snakeLen[MAX_PLAYERS];
extern int snakePrevLen[MAX_PLAYERS];
extern int snakeDir[MAX_PLAYERS];
extern int snakeQueue[MAX_PLAYERS][MAX_INPUT_QUEUE];
extern int snakeQueueCount[MAX_PLAYERS];

// Snake animation arrays
extern float snakeTongueTimer[MAX_PLAYERS];
extern float snakeTongueExtend[MAX_PLAYERS];
extern float snakeTongueWave[MAX_PLAYERS];
extern float snakeBlinkTimer[MAX_PLAYERS];
extern float snakeBlinkAmount[MAX_PLAYERS];
extern bool snakeBlinkClosing[MAX_PLAYERS];
extern float snakeMouthOpen[MAX_PLAYERS];
extern float snakeDeathAngle[MAX_PLAYERS];
extern bool snakeCrashedWall[MAX_PLAYERS];
extern int snakeCrashedObs[MAX_PLAYERS];

// Digestion bulge animation arrays (2D arrays: player x bulge slot)
extern bool bulgeActive[MAX_PLAYERS][MAX_BULGES];
extern float bulgeProgress[MAX_PLAYERS][MAX_BULGES];
extern float bulgeStrength[MAX_PLAYERS][MAX_BULGES];

// Timing & screen shake
extern double stepTimer;
extern float moveProgress;
extern float totalTime;
extern float slitherPhase;
extern float hitStopTimer;
extern float deathTimer;
extern float hudFlash;
extern float shakeIntensity;
extern float shakeOffsetX;
extern float shakeOffsetY;

// Food parallel arrays
extern bool foodActive[MAX_FOODS];
extern int foodX[MAX_FOODS];
extern int foodY[MAX_FOODS];
extern int foodType[MAX_FOODS];
extern int foodStepsLeft[MAX_FOODS];
extern int foodStepsTotal[MAX_FOODS];
extern float foodSpawnAnim[MAX_FOODS];

// Rock obstacles parallel arrays
extern int obsX[MAX_OBSTACLES];
extern int obsY[MAX_OBSTACLES];
extern int activeObsCount;

// Particles parallel arrays
extern bool partActive[MAX_PARTICLES];
extern float partX[MAX_PARTICLES];
extern float partY[MAX_PARTICLES];
extern float partVX[MAX_PARTICLES];
extern float partVY[MAX_PARTICLES];
extern float partSize[MAX_PARTICLES];
extern float partLife[MAX_PARTICLES];
extern float partMaxLife[MAX_PARTICLES];
extern float partRot[MAX_PARTICLES];
extern float partRotSpeed[MAX_PARTICLES];
extern float partGravity[MAX_PARTICLES];
extern Color partColor[MAX_PARTICLES];
extern int partShape[MAX_PARTICLES]; // 0 = circle, 1 = diamond/leaf, 2 = glowing spark

// Floating score popups parallel arrays
extern bool popupActive[MAX_POPUPS];
extern float popupX[MAX_POPUPS];
extern float popupY[MAX_POPUPS];
extern float popupVX[MAX_POPUPS];
extern float popupVY[MAX_POPUPS];
extern float popupLife[MAX_POPUPS];
extern float popupMaxLife[MAX_POPUPS];
extern int popupFontSize[MAX_POPUPS];
extern Color popupColor[MAX_POPUPS];
extern std::string popupText[MAX_POPUPS];

// Shockwave rings parallel arrays
extern bool waveActive[MAX_SHOCKWAVES];
extern float waveX[MAX_SHOCKWAVES];
extern float waveY[MAX_SHOCKWAVES];
extern float waveRadius[MAX_SHOCKWAVES];
extern float waveMaxRadius[MAX_SHOCKWAVES];
extern float waveLife[MAX_SHOCKWAVES];
extern float waveMaxLife[MAX_SHOCKWAVES];
extern Color waveColor[MAX_SHOCKWAVES];

// Fireflies parallel arrays
extern float flyX[MAX_FIREFLIES];
extern float flyY[MAX_FIREFLIES];
extern float flyVX[MAX_FIREFLIES];
extern float flyVY[MAX_FIREFLIES];
extern float flyPhase[MAX_FIREFLIES];
extern float flySpeed[MAX_FIREFLIES];
extern float flySize[MAX_FIREFLIES];

// Sound event flags read by main.cpp after UpdateGame
extern bool evAteNormal;
extern bool evAteBonus;
extern int evAteCombo;
extern bool evCrashed;
extern bool evMatchWon;
extern bool evBonusSpawned;
extern bool evBonusExpired;

// ============================================================================
// 4. Shared Simple Helper Functions (Prototypes - Lec 09/10)
// ============================================================================

int AbsInt(int value);
int ClampInt(int value, int minVal, int maxVal);
float ClampFloat(float value, float minVal, float maxVal);
float MinFloat(float a, float b);
float MaxFloat(float a, float b);
double ClampDouble(double value, double minVal, double maxVal);
std::string IntToStr(int value);

void GridToWorldCenter(int gx, int gy, float& outX, float& outY);
void DirToDelta(int dir, int& dx, int& dy);
int OppositeDir(int dir);

// High score file I/O
void LoadHighScore();
void SaveHighScore();

// Game lifecycle & update
void InitGameState();
void StartNewRound(bool demoMode);
void HandleGameplayInput();
void UpdateGame(float dt);

// Read-only query functions
int GetActivePlayerCount();
int FindObstacleAt(int x, int y);
bool IsObstacleAt(int x, int y);
bool IsSnakeBodyAt(int playerIdx, int x, int y, bool includeHead, bool excludeTailTip);
bool IsAnySnakeAt(int x, int y);
int FindFoodAt(int x, int y);
int FindActiveBonusFood();
int GetDifficultyDelayMs(int difficulty);
std::string GetDifficultyName(int difficulty);
std::string GetSkinName(int skinId);

#endif
