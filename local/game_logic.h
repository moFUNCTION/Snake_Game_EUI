#pragma once

#include "raylib.h"
#include <string>

// Board & window layout constants
constexpr int BOARD_WIDTH = 24;
constexpr int BOARD_HEIGHT = 18;
constexpr int CELL_SIZE = 36;
constexpr int ARENA_PAD = 18;
constexpr int HUD_HEIGHT = 72;
constexpr int MAX_SNAKE_LEN = BOARD_WIDTH * BOARD_HEIGHT;
constexpr int MAX_OBSTACLES = 20;
constexpr int MAX_PARTICLES = 180;
constexpr int MAX_POPUPS = 24;
constexpr int MAX_SHOCKWAVES = 12;
constexpr int MAX_BULGES = 8;
constexpr int MAX_FIREFLIES = 28;
constexpr int MAX_INPUT_QUEUE = 3;

constexpr int WINDOW_WIDTH = BOARD_WIDTH * CELL_SIZE + ARENA_PAD * 2;
constexpr int WINDOW_HEIGHT = HUD_HEIGHT + BOARD_HEIGHT * CELL_SIZE + ARENA_PAD * 2;

enum GameScreen {
    SCREEN_MENU = 0,
    SCREEN_PLAYING,
    SCREEN_PAUSED,
    SCREEN_GAMEOVER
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

struct GridPos {
    int x = 0;
    int y = 0;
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
    int shape = 0; // 0 = circle, 1 = diamond/leaf, 2 = spark line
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
    float strength = 1.f; // 1.0 normal, 1.35 bonus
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
    bool crashed = false;
    bool bonusSpawned = false;
    bool bonusExpired = false;
    bool levelCombo = false;
};

struct GameState {
    // Screen & persistent settings
    GameScreen screen = SCREEN_MENU;
    std::string playerName = "Player";
    char nameBuffer[32] = "Player";
    int selectedDiff = 2; // 1 = Easy, 2 = Normal, 3 = Hard
    int obsCount = 6;
    bool soundEnabled = true;
    SnakeSkinId skinId = SKIN_EMERALD_VIPER;
    int highScore = 0;
    bool newHighScore = false;

    // Active round state
    int score = 0;
    int applesEaten = 0;
    int bonusEaten = 0;
    int comboCount = 0;
    int maxCombo = 0;
    float comboTimer = 0.f;
    float comboMaxTime = 4.2f;
    int speedDelayMs = 105; // ms per grid step
    bool gameOver = false;
    bool isDemoMode = false;

    // Snake grid positions (index 0 = head)
    GridPos segments[MAX_SNAKE_LEN];
    GridPos prevSegments[MAX_SNAKE_LEN];
    int length = 4;
    int prevLength = 4;
    Direction dir = DIR_RIGHT;
    Direction inputQueue[MAX_INPUT_QUEUE];
    int inputQueueCount = 0;

    // Step & interpolation timing
    double stepTimer = 0.0;
    float moveProgress = 1.f; // 0.0 -> 1.0 smooth glide between prevSegments and segments
    float totalTime = 0.f;
    float slitherPhase = 0.f;
    float hitStopTimer = 0.f;
    float deathTimer = 0.f;
    float deathCauseAngle = 0.f;

    // Snake procedural animation state
    float tongueTimer = 1.2f;
    float tongueExtend = 0.f; // 0..1
    float tongueWave = 0.f;
    float blinkTimer = 3.5f;
    float blinkAmount = 0.f;  // 0 = open, 1 = closed
    float mouthOpen = 0.f;    // 0 = closed, 1 = wide lunge
    float scorePulse = 0.f;   // HUD score pop animation
    float hudFlash = 0.f;
    bool crashedIntoWall = false;
    int crashedObsIndex = -1;

    // Food & obstacles
    GridPos foodPos = {0, 0};
    FoodType foodType = FOOD_NORMAL;
    int bonusStepsLeft = -1;
    int bonusStepsTotal = 45;
    float foodSpawnAnim = 0.f; // 0..1 bounce-in scale

    GridPos obstacles[MAX_OBSTACLES];
    int activeObsCount = 0;

    // Screen shake
    float shakeIntensity = 0.f;
    Vector2 shakeOffset = {0.f, 0.f};

    // FX pools
    Particle particles[MAX_PARTICLES];
    FloatingPopup popups[MAX_POPUPS];
    Shockwave shockwaves[MAX_SHOCKWAVES];
    DigestionBulge bulges[MAX_BULGES];
    Firefly fireflies[MAX_FIREFLIES];

    // Events emitted during last update for audio triggers
    SoundEventFlags soundEvents;
};

// Coordinate helpers (grid center in screen pixels)
Vector2 GridToWorldCenter(int gx, int gy);
Vector2 DirToVec(Direction d);
Direction OppositeDir(Direction d);

// Persistence
void LoadHighScore(GameState& state);
void SaveHighScore(const GameState& state);

// Lifecycle & game control
void InitGameState(GameState& state);
void StartNewRound(GameState& state, bool demoMode = false);
void HandleGameplayInput(GameState& state);
void UpdateGame(GameState& state, float dt);

// Queries
bool IsObstacleAt(const GameState& state, int x, int y, int* outIndex = nullptr);
bool IsSnakeBodyAt(const GameState& state, int x, int y, bool includeHead, bool excludeTailTip);
int GetDifficultyDelayMs(int difficulty);
const char* GetDifficultyName(int difficulty);
const char* GetSkinName(SnakeSkinId skin);
