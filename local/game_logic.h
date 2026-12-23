#pragma once

#include "raylib.h"
#include <string>

// ============================================================================
// Design Pattern: Modular Separation of Concerns (MVC-style) + Game Loop
//   - game_logic    (Model)      : game data, rules, movement, collisions
//   - game_assets   (Assets)     : textures, colors, and sound effects
//   - game_renderer (View / UI)  : drawing the world, HUD, and menus
//   - main          (Controller) : main loop connecting input, logic, & view
// ============================================================================

// ============================================================================
// 1. Board, Window, and Array Size Constants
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

const int WINDOW_WIDTH = BOARD_WIDTH * CELL_SIZE + ARENA_PAD * 2;
const int WINDOW_HEIGHT = HUD_HEIGHT + BOARD_HEIGHT * CELL_SIZE + ARENA_PAD * 2;

// ============================================================================
// 2. Game State Enums
// ============================================================================

enum GameScreen {
    SCREEN_MENU = 0,
    SCREEN_PLAYING,
    SCREEN_PAUSED,
    SCREEN_GAMEOVER
};

enum GameMode {
    MODE_SOLO = 0,
    MODE_VERSUS = 1
};

enum Direction {
    DIR_NONE = 0,
    DIR_LEFT,
    DIR_RIGHT,
    DIR_UP,
    DIR_DOWN
};

enum FoodType {
    FOOD_NORMAL = 1,
    FOOD_BONUS = 2
};

enum SnakeSkinId {
    SKIN_EMERALD_VIPER = 0,
    SKIN_GOLDEN_PYTHON = 1,
    SKIN_CRIMSON_CORAL = 2,
    SKIN_COUNT = 3
};

// ============================================================================
// 3. Data Structs
// ============================================================================

struct GridPos {
    int x = 0;
    int y = 0;
};

struct FoodItem {
    bool active = false;
    GridPos pos = {0, 0};
    FoodType type = FOOD_NORMAL;
    int bonusStepsLeft = -1;
    int bonusStepsTotal = 45;
    float spawnAnim = 0.f; // 0 to 1 bounce-in scale
};

struct Particle {
    bool active = false;
    Vector2 pos = {0.f, 0.f};
    Vector2 vel = {0.f, 0.f};
    float size = 3.f;
    float life = 0.f;
    float maxLife = 1.f;
    float rotation = 0.f;
    float rotSpeed = 0.f;
    float gravity = 0.f;
    Color color = WHITE;
    int shape = 0; // 0 = circle, 1 = diamond/leaf, 2 = glowing spark
};

struct FloatingPopup {
    bool active = false;
    Vector2 pos = {0.f, 0.f};
    Vector2 vel = {0.f, -35.f};
    float life = 0.f;
    float maxLife = 1.f;
    int fontSize = 20;
    Color color = WHITE;
    std::string text;
};

struct Shockwave {
    bool active = false;
    Vector2 pos = {0.f, 0.f};
    float radius = 4.f;
    float maxRadius = 60.f;
    float life = 0.f;
    float maxLife = 0.45f;
    Color color = GOLD;
};

struct DigestionBulge {
    bool active = false;
    float progress = 0.f; // 0.0 at neck -> segment count at tail
    float strength = 1.f; // 1.05 normal apple, 1.45 golden bonus
};

struct Firefly {
    Vector2 pos = {0.f, 0.f};
    Vector2 baseVel = {0.f, 0.f};
    float phase = 0.f;
    float speed = 1.f;
    float size = 2.f;
};

struct SoundEventFlags {
    bool ateNormal = false;
    bool ateBonus = false;
    int ateCombo = 1;
    bool crashed = false;
    bool matchWon = false;
    bool bonusSpawned = false;
    bool bonusExpired = false;
};

struct SnakeEntity {
    bool active = false;
    bool alive = true;
    int id = 0; // 0 = P1, 1 = P2
    std::string name = "Player 1";
    SnakeSkinId skinId = SKIN_EMERALD_VIPER;

    int score = 0;
    int applesEaten = 0;
    int bonusEaten = 0;
    int comboCount = 0;
    int maxCombo = 0;
    float comboTimer = 0.f;
    float scorePulse = 0.f;

    GridPos segments[MAX_SNAKE_LEN];
    GridPos prevSegments[MAX_SNAKE_LEN];
    int length = 4;
    int prevLength = 4;
    Direction dir = DIR_RIGHT;
    Direction inputQueue[MAX_INPUT_QUEUE];
    int inputQueueCount = 0;

    // Animation state
    float tongueTimer = 1.2f;
    float tongueExtend = 0.f;
    float tongueWave = 0.f;
    float blinkTimer = 3.5f;
    float blinkAmount = 0.f;
    bool blinkClosing = true;
    float mouthOpen = 0.f;
    float deathCauseAngle = 0.f;
    bool crashedIntoWall = false;
    int crashedObsIndex = -1;

    DigestionBulge bulges[MAX_BULGES];
};

struct GameState {
    // Screen & persistent settings
    GameScreen screen = SCREEN_MENU;
    GameMode mode = MODE_SOLO;
    int activeNameField = 0; // 0 = P1, 1 = P2
    char nameBuffers[MAX_PLAYERS][32] = {"Player 1", "Player 2"};
    SnakeSkinId selectedSkins[MAX_PLAYERS] = {SKIN_EMERALD_VIPER, SKIN_CRIMSON_CORAL};
    int winCounts[MAX_PLAYERS] = {0, 0};

    int selectedDiff = 2; // 1 = Easy, 2 = Normal, 3 = Hard
    int obsCount = 6;
    bool soundEnabled = true;
    int highScore = 0;
    bool newHighScore = false;

    // Active round state
    int speedDelayMs = 108;
    float comboMaxTime = 4.2f;
    bool gameOver = false;
    bool isDemoMode = false;
    int winnerIndex = -1; // -1 = draw, 0 = P1, 1 = P2
    std::string winReason;
    float roundElapsed = 0.f;

    // Snakes (index 0 = P1, index 1 = P2)
    SnakeEntity snakes[MAX_PLAYERS];

    // Timing & animation
    double stepTimer = 0.0;
    float moveProgress = 1.f;
    float totalTime = 0.f;
    float slitherPhase = 0.f;
    float hitStopTimer = 0.f;
    float deathTimer = 0.f;
    float hudFlash = 0.f;

    // Food & rock obstacles
    FoodItem foods[MAX_FOODS];
    GridPos obstacles[MAX_OBSTACLES];
    int activeObsCount = 0;

    // Screen shake
    float shakeIntensity = 0.f;
    Vector2 shakeOffset = {0.f, 0.f};

    // Visual effects arrays
    Particle particles[MAX_PARTICLES];
    FloatingPopup popups[MAX_POPUPS];
    Shockwave shockwaves[MAX_SHOCKWAVES];
    Firefly fireflies[MAX_FIREFLIES];

    // Flags read by main.cpp to trigger sound effects
    SoundEventFlags soundEvents;
};

// ============================================================================
// 4. Shared Simple Math & Coordinate Helpers
// ============================================================================

int AbsInt(int value);
int ClampInt(int value, int minVal, int maxVal);
float ClampFloat(float value, float minVal, float maxVal);
float MinFloat(float a, float b);
float MaxFloat(float a, float b);
double ClampDouble(double value, double minVal, double maxVal);

Vector2 GridToWorldCenter(int gx, int gy);
Vector2 DirToVec(Direction d);
Direction OppositeDir(Direction d);

// ============================================================================
// 5. High Score File I/O
// ============================================================================

void LoadHighScore(GameState& state);
void SaveHighScore(const GameState& state);

// ============================================================================
// 6. Game Lifecycle & Update
// ============================================================================

void InitGameState(GameState& state);
void StartNewRound(GameState& state, bool demoMode);
void HandleGameplayInput(GameState& state);
void UpdateGame(GameState& state, float dt);

// ============================================================================
// 7. Read-Only Query Functions
// ============================================================================

int GetActivePlayerCount(const GameState& state);
int FindObstacleAt(const GameState& state, int x, int y);
bool IsObstacleAt(const GameState& state, int x, int y);
bool IsSnakeBodyAt(const GameState& state, int playerIdx, int x, int y,
                   bool includeHead, bool excludeTailTip);
bool IsAnySnakeAt(const GameState& state, int x, int y);
int FindFoodAt(const GameState& state, int x, int y);
int FindActiveBonusFood(const GameState& state);
int GetDifficultyDelayMs(int difficulty);
const char* GetDifficultyName(int difficulty);
const char* GetSkinName(SnakeSkinId skin);
