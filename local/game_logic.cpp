#include "game_logic.h"

#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>

using namespace std;

// ============================================================================
// 1. Global Game State Definitions (1D/2D & Parallel Arrays - Lec 10/11)
// ============================================================================

// Screen & settings
int gameScreen = SCREEN_MENU;
int gameMode = MODE_SOLO;
int activeNameField = 0;
char nameBuffers[MAX_PLAYERS][MAX_NAME_LEN] = {"Player 1", "Player 2"};
int selectedSkins[MAX_PLAYERS] = {SKIN_EMERALD_VIPER, SKIN_CRIMSON_CORAL};
int winCounts[MAX_PLAYERS] = {0, 0};

int selectedDiff = 2; // 1 = Easy, 2 = Normal, 3 = Hard
int obsCount = 6;
bool soundEnabled = true;
int highScore = 0;
bool newHighScore = false;

// Round state
int speedDelayMs = 108;
float comboMaxTime = 4.2f;
bool gameOver = false;
bool isDemoMode = false;
int winnerIndex = -1;
string winReason = "";
float roundElapsed = 0.f;

// Snakes (parallel arrays indexed by 0 = P1, 1 = P2)
bool snakeActive[MAX_PLAYERS] = {false, false};
bool snakeAlive[MAX_PLAYERS] = {false, false};
string snakeName[MAX_PLAYERS] = {"Player 1", "Player 2"};
int snakeSkin[MAX_PLAYERS] = {SKIN_EMERALD_VIPER, SKIN_CRIMSON_CORAL};

int snakeScore[MAX_PLAYERS] = {0, 0};
int snakeApples[MAX_PLAYERS] = {0, 0};
int snakeBonus[MAX_PLAYERS] = {0, 0};
int snakeCombo[MAX_PLAYERS] = {0, 0};
int snakeMaxCombo[MAX_PLAYERS] = {0, 0};
float snakeComboTimer[MAX_PLAYERS] = {0.f, 0.f};
float snakeScorePulse[MAX_PLAYERS] = {0.f, 0.f};

int snakeX[MAX_PLAYERS][MAX_SNAKE_LEN];
int snakeY[MAX_PLAYERS][MAX_SNAKE_LEN];
int snakePrevX[MAX_PLAYERS][MAX_SNAKE_LEN];
int snakePrevY[MAX_PLAYERS][MAX_SNAKE_LEN];
int snakeLen[MAX_PLAYERS] = {4, 4};
int snakePrevLen[MAX_PLAYERS] = {4, 4};
int snakeDir[MAX_PLAYERS] = {DIR_RIGHT, DIR_LEFT};
int snakeQueue[MAX_PLAYERS][MAX_INPUT_QUEUE];
int snakeQueueCount[MAX_PLAYERS] = {0, 0};

// Snake animation parallel arrays
float snakeTongueTimer[MAX_PLAYERS] = {1.2f, 1.2f};
float snakeTongueExtend[MAX_PLAYERS] = {0.f, 0.f};
float snakeTongueWave[MAX_PLAYERS] = {0.f, 0.f};
float snakeBlinkTimer[MAX_PLAYERS] = {3.5f, 3.5f};
float snakeBlinkAmount[MAX_PLAYERS] = {0.f, 0.f};
bool snakeBlinkClosing[MAX_PLAYERS] = {true, true};
float snakeMouthOpen[MAX_PLAYERS] = {0.f, 0.f};
float snakeDeathAngle[MAX_PLAYERS] = {0.f, 0.f};
bool snakeCrashedWall[MAX_PLAYERS] = {false, false};
int snakeCrashedObs[MAX_PLAYERS] = {-1, -1};

// Digestion bulge animation arrays
bool bulgeActive[MAX_PLAYERS][MAX_BULGES];
float bulgeProgress[MAX_PLAYERS][MAX_BULGES];
float bulgeStrength[MAX_PLAYERS][MAX_BULGES];

// Timing & screen shake
double stepTimer = 0.0;
float moveProgress = 1.f;
float totalTime = 0.f;
float slitherPhase = 0.f;
float hitStopTimer = 0.f;
float deathTimer = 0.f;
float hudFlash = 0.f;
float shakeIntensity = 0.f;
float shakeOffsetX = 0.f;
float shakeOffsetY = 0.f;

// Food parallel arrays
bool foodActive[MAX_FOODS] = {false, false};
int foodX[MAX_FOODS] = {0, 0};
int foodY[MAX_FOODS] = {0, 0};
int foodType[MAX_FOODS] = {FOOD_NORMAL, FOOD_NORMAL};
int foodStepsLeft[MAX_FOODS] = {-1, -1};
int foodStepsTotal[MAX_FOODS] = {45, 45};
float foodSpawnAnim[MAX_FOODS] = {0.f, 0.f};

// Rock obstacles parallel arrays
int obsX[MAX_OBSTACLES];
int obsY[MAX_OBSTACLES];
int activeObsCount = 0;

// Particles parallel arrays
bool partActive[MAX_PARTICLES];
float partX[MAX_PARTICLES];
float partY[MAX_PARTICLES];
float partVX[MAX_PARTICLES];
float partVY[MAX_PARTICLES];
float partSize[MAX_PARTICLES];
float partLife[MAX_PARTICLES];
float partMaxLife[MAX_PARTICLES];
float partRot[MAX_PARTICLES];
float partRotSpeed[MAX_PARTICLES];
float partGravity[MAX_PARTICLES];
Color partColor[MAX_PARTICLES];
int partShape[MAX_PARTICLES];

// Floating popups parallel arrays
bool popupActive[MAX_POPUPS];
float popupX[MAX_POPUPS];
float popupY[MAX_POPUPS];
float popupVX[MAX_POPUPS];
float popupVY[MAX_POPUPS];
float popupLife[MAX_POPUPS];
float popupMaxLife[MAX_POPUPS];
int popupFontSize[MAX_POPUPS];
Color popupColor[MAX_POPUPS];
string popupText[MAX_POPUPS];

// Shockwave rings parallel arrays
bool waveActive[MAX_SHOCKWAVES];
float waveX[MAX_SHOCKWAVES];
float waveY[MAX_SHOCKWAVES];
float waveRadius[MAX_SHOCKWAVES];
float waveMaxRadius[MAX_SHOCKWAVES];
float waveLife[MAX_SHOCKWAVES];
float waveMaxLife[MAX_SHOCKWAVES];
Color waveColor[MAX_SHOCKWAVES];

// Fireflies parallel arrays
float flyX[MAX_FIREFLIES];
float flyY[MAX_FIREFLIES];
float flyVX[MAX_FIREFLIES];
float flyVY[MAX_FIREFLIES];
float flyPhase[MAX_FIREFLIES];
float flySpeed[MAX_FIREFLIES];
float flySize[MAX_FIREFLIES];

// Sound event flags
bool evAteNormal = false;
bool evAteBonus = false;
int evAteCombo = 1;
bool evCrashed = false;
bool evMatchWon = false;
bool evBonusSpawned = false;
bool evBonusExpired = false;

// ============================================================================
// 2. Simple Math & String Helpers (CS111 style)
// ============================================================================

int AbsInt(int value) {
    if (value < 0) return -value;
    return value;
}

int ClampInt(int value, int minVal, int maxVal) {
    if (value < minVal) return minVal;
    if (value > maxVal) return maxVal;
    return value;
}

float ClampFloat(float value, float minVal, float maxVal) {
    if (value < minVal) return minVal;
    if (value > maxVal) return maxVal;
    return value;
}

float MinFloat(float a, float b) {
    if (a < b) return a;
    return b;
}

float MaxFloat(float a, float b) {
    if (a > b) return a;
    return b;
}

double ClampDouble(double value, double minVal, double maxVal) {
    if (value < minVal) return minVal;
    if (value > maxVal) return maxVal;
    return value;
}

// Converts an integer to a string using a simple while loop
string IntToStr(int value) {
    if (value == 0) return "0";

    bool negative = false;
    if (value < 0) {
        negative = true;
        value = -value;
    }

    string reversed = "";
    while (value > 0) {
        char digit = static_cast<char>('0' + (value % 10));
        reversed += digit;
        value /= 10;
    }

    string result = "";
    if (negative) {
        result += '-';
    }
    for (int i = static_cast<int>(reversed.length()) - 1; i >= 0; i--) {
        result += reversed[i];
    }
    return result;
}

// ============================================================================
// 3. Random Number Helpers (rand() from Lec 12)
// ============================================================================

float RandRange(float minVal, float maxVal) {
    float t = static_cast<float>(rand()) / static_cast<float>(RAND_MAX);
    return minVal + t * (maxVal - minVal);
}

int RandInt(int minVal, int maxVal) {
    if (maxVal <= minVal) return minVal;
    return minVal + (rand() % (maxVal - minVal + 1));
}

// ============================================================================
// 4. Coordinate, Direction, and Lookup Helpers
// ============================================================================

void GridToWorldCenter(int gx, int gy, float& outX, float& outY) {
    outX = static_cast<float>(ARENA_PAD + gx * CELL_SIZE + CELL_SIZE * 0.5f);
    outY = static_cast<float>(HUD_HEIGHT + ARENA_PAD + gy * CELL_SIZE + CELL_SIZE * 0.5f);
}

void DirToDelta(int dir, int& dx, int& dy) {
    dx = 0;
    dy = 0;
    switch (dir) {
        case DIR_LEFT:  dx = -1; break;
        case DIR_RIGHT: dx = 1;  break;
        case DIR_UP:    dy = -1; break;
        case DIR_DOWN:  dy = 1;  break;
        default: break;
    }
}

int OppositeDir(int dir) {
    switch (dir) {
        case DIR_LEFT:  return DIR_RIGHT;
        case DIR_RIGHT: return DIR_LEFT;
        case DIR_UP:    return DIR_DOWN;
        case DIR_DOWN:  return DIR_UP;
        default:        return DIR_NONE;
    }
}

int GetDifficultyDelayMs(int difficulty) {
    switch (difficulty) {
        case 1: return 155;
        case 3: return 68;
        default: return 108;
    }
}

string GetDifficultyName(int difficulty) {
    switch (difficulty) {
        case 1: return "Easy";
        case 3: return "Hard";
        default: return "Normal";
    }
}

string GetSkinName(int skinId) {
    switch (skinId) {
        case SKIN_GOLDEN_PYTHON: return "Golden Python";
        case SKIN_CRIMSON_CORAL: return "Crimson Coral";
        default: return "Emerald Viper";
    }
}

// ============================================================================
// 5. Visual Effect Emitters
// ============================================================================

void ClearSoundEvents() {
    evAteNormal = false;
    evAteBonus = false;
    evAteCombo = 1;
    evCrashed = false;
    evMatchWon = false;
    evBonusSpawned = false;
    evBonusExpired = false;
}

void EmitParticle(float px, float py, float vx, float vy, float size,
                  float life, Color color, int shape, float gravity, float rotSpeed) {
    for (int i = 0; i < MAX_PARTICLES; i++) {
        if (!partActive[i]) {
            partActive[i] = true;
            partX[i] = px;
            partY[i] = py;
            partVX[i] = vx;
            partVY[i] = vy;
            partSize[i] = size;
            partLife[i] = life;
            partMaxLife[i] = life;
            partRot[i] = RandRange(0.f, 360.f);
            partRotSpeed[i] = rotSpeed;
            partGravity[i] = gravity;
            partColor[i] = color;
            partShape[i] = shape;
            return;
        }
    }
}

void EmitPopup(float px, float py, string text, Color color, int fontSize) {
    for (int i = 0; i < MAX_POPUPS; i++) {
        if (!popupActive[i]) {
            popupActive[i] = true;
            popupX[i] = px;
            popupY[i] = py;
            popupVX[i] = RandRange(-10.f, 10.f);
            popupVY[i] = -52.f;
            popupLife[i] = 1.05f;
            popupMaxLife[i] = 1.05f;
            popupFontSize[i] = fontSize;
            popupColor[i] = color;
            popupText[i] = text;
            return;
        }
    }
}

void EmitShockwave(float px, float py, float maxRadius, float life, Color color) {
    for (int i = 0; i < MAX_SHOCKWAVES; i++) {
        if (!waveActive[i]) {
            waveActive[i] = true;
            waveX[i] = px;
            waveY[i] = py;
            waveRadius[i] = 6.f;
            waveMaxRadius[i] = maxRadius;
            waveLife[i] = life;
            waveMaxLife[i] = life;
            waveColor[i] = color;
            return;
        }
    }
}

void EmitBulge(int p, float strength) {
    for (int i = 0; i < MAX_BULGES; i++) {
        if (!bulgeActive[p][i]) {
            bulgeActive[p][i] = true;
            bulgeProgress[p][i] = 0.25f;
            bulgeStrength[p][i] = strength;
            return;
        }
    }
    // If all slots are busy, reuse slot 0
    bulgeActive[p][0] = true;
    bulgeProgress[p][0] = 0.25f;
    bulgeStrength[p][0] = strength;
}

void SpawnBonusEatBurst(float cx, float cy) {
    EmitShockwave(cx, cy, 86.f, 0.55f, {255, 224, 102, 255});
    EmitShockwave(cx, cy, 52.f, 0.35f, {255, 250, 200, 255});

    for (int i = 0; i < 28; i++) {
        float angle = RandRange(0.f, 2.f * 3.14159265f);
        float spd = RandRange(55.f, 195.f);

        Color c;
        if (i % 3 == 0) {
            c = {255, 245, 175, 255};
        } else if (i % 3 == 1) {
            c = {255, 196, 48, 255};
        } else {
            c = {255, 145, 25, 255};
        }

        int shape = 2;
        if (i % 2 == 0) {
            shape = 1;
        }

        EmitParticle(cx, cy, cosf(angle) * spd, sinf(angle) * spd,
                     RandRange(3.f, 6.5f), RandRange(0.45f, 0.95f),
                     c, shape, 130.f, RandRange(-280.f, 280.f));
    }
}

void SpawnNormalEatBurst(float cx, float cy) {
    EmitShockwave(cx, cy, 44.f, 0.32f, {255, 130, 105, 220});

    for (int i = 0; i < 18; i++) {
        float angle = RandRange(0.f, 2.f * 3.14159265f);
        float spd = RandRange(40.f, 150.f);

        Color c;
        if (i % 4 == 0) {
            c = {95, 195, 75, 255};
        } else if (i % 3 == 0) {
            c = {255, 180, 150, 255};
        } else {
            c = {230, 62, 52, 255};
        }

        int shape = 0;
        if (i % 4 == 0) {
            shape = 1;
        }

        EmitParticle(cx, cy, cosf(angle) * spd, sinf(angle) * spd,
                     RandRange(2.5f, 5.5f), RandRange(0.32f, 0.72f),
                     c, shape, 185.f, RandRange(-240.f, 240.f));
    }
}

void SpawnEatBurst(float cx, float cy, bool isBonus) {
    if (isBonus) {
        SpawnBonusEatBurst(cx, cy);
    } else {
        SpawnNormalEatBurst(cx, cy);
    }
}

void SpawnCrashBurst(float cx, float cy) {
    EmitShockwave(cx, cy, 78.f, 0.5f, {255, 110, 75, 255});

    for (int i = 0; i < 34; i++) {
        float angle = RandRange(0.f, 2.f * 3.14159265f);
        float spd = RandRange(45.f, 210.f);

        Color c;
        if (i % 4 == 0) {
            c = {255, 215, 130, 255};
        } else if (i % 3 == 0) {
            c = {180, 175, 160, 255};
        } else {
            c = {115, 170, 95, 255};
        }

        int shape = 0;
        if (i % 2 == 0) {
            shape = 1;
        }

        EmitParticle(cx, cy, cosf(angle) * spd, sinf(angle) * spd,
                     RandRange(3.f, 7.f), RandRange(0.45f, 1.05f),
                     c, shape, 210.f, RandRange(-320.f, 320.f));
    }
}

void SpawnFoodDust(float cx, float cy, bool isBonus) {
    Color col = {160, 230, 125, 255};
    if (isBonus) {
        col = {255, 225, 120, 255};
    }

    for (int i = 0; i < 8; i++) {
        float angle = i * (2.f * 3.14159265f / 8.f) + RandRange(-0.2f, 0.2f);
        float spd = RandRange(24.f, 52.f);
        EmitParticle(cx, cy, cosf(angle) * spd, sinf(angle) * spd,
                     RandRange(2.f, 3.8f), RandRange(0.28f, 0.52f),
                     col, 0, -10.f, 0.f);
    }
}

// ============================================================================
// 6. Board Setup Helpers (Fireflies, Rocks, Food)
// ============================================================================

void InitFireflies() {
    for (int i = 0; i < MAX_FIREFLIES; i++) {
        flyX[i] = RandRange(static_cast<float>(ARENA_PAD), static_cast<float>(WINDOW_WIDTH - ARENA_PAD));
        flyY[i] = RandRange(static_cast<float>(HUD_HEIGHT + ARENA_PAD), static_cast<float>(WINDOW_HEIGHT - ARENA_PAD));
        flyVX[i] = RandRange(-12.f, 12.f);
        flyVY[i] = RandRange(-9.f, 9.f);
        flyPhase[i] = RandRange(0.f, 6.28318f);
        flySpeed[i] = RandRange(0.9f, 2.2f);
        flySize[i] = RandRange(1.8f, 3.4f);
    }
}

bool IsNearSpawnArea(int ox, int oy) {
    int cx = BOARD_WIDTH / 2;
    int cy = BOARD_HEIGHT / 2;

    if (gameMode == MODE_VERSUS) {
        return (AbsInt(oy - cy) <= 1 && ox >= 1 && ox <= BOARD_WIDTH - 2);
    }
    return (AbsInt(oy - cy) <= 1 && ox >= cx - 6 && ox <= cx + 6);
}

void InitObstacles() {
    int requested = obsCount;
    if (isDemoMode) {
        requested = 4;
    }
    activeObsCount = ClampInt(requested, 0, MAX_OBSTACLES);

    for (int i = 0; i < activeObsCount; i++) {
        int guards = 0;
        while (guards < 600) {
            guards++;
            int ox = 2 + (rand() % (BOARD_WIDTH - 4));
            int oy = 2 + (rand() % (BOARD_HEIGHT - 4));

            bool nearSpawn = IsNearSpawnArea(ox, oy);
            bool duplicate = false;
            bool tooClose = false;

            for (int j = 0; j < i; j++) {
                if (obsX[j] == ox && obsY[j] == oy) {
                    duplicate = true;
                    break;
                }
                if (AbsInt(obsX[j] - ox) <= 1 && AbsInt(obsY[j] - oy) <= 1) {
                    tooClose = true;
                }
            }

            if (!nearSpawn && !duplicate && (!tooClose || guards > 250)) {
                obsX[i] = ox;
                obsY[i] = oy;
                break;
            }
        }
    }
}

bool IsDuplicateFoodPosition(int skipSlot, int x, int y) {
    for (int k = 0; k < MAX_FOODS; k++) {
        if (k != skipSlot && foodActive[k] && foodX[k] == x && foodY[k] == y) {
            return true;
        }
    }
    return false;
}

bool HasOtherBonusFood(int skipSlot) {
    for (int k = 0; k < MAX_FOODS; k++) {
        if (k != skipSlot && foodActive[k] && foodType[k] == FOOD_BONUS) {
            return true;
        }
    }
    return false;
}

void SpawnFoodInSlot(int slot, bool allowBonus) {
    if (slot < 0 || slot >= MAX_FOODS) return;

    int attempts = 0;
    while (attempts < 2000) {
        attempts++;
        int fx = rand() % BOARD_WIDTH;
        int fy = rand() % BOARD_HEIGHT;

        if (IsAnySnakeAt(fx, fy) || IsObstacleAt(fx, fy)) {
            continue;
        }
        if (IsDuplicateFoodPosition(slot, fx, fy)) {
            continue;
        }

        foodActive[slot] = true;
        foodX[slot] = fx;
        foodY[slot] = fy;
        foodSpawnAnim[slot] = 0.f;

        float wx = 0.f;
        float wy = 0.f;
        GridToWorldCenter(fx, fy, wx, wy);

        bool alreadyHasBonus = HasOtherBonusFood(slot);
        if (allowBonus && !alreadyHasBonus && !isDemoMode && (rand() % 5 == 0)) {
            foodType[slot] = FOOD_BONUS;
            foodStepsTotal[slot] = 45;
            foodStepsLeft[slot] = 45;
            evBonusSpawned = true;
            SpawnFoodDust(wx, wy, true);
        } else {
            foodType[slot] = FOOD_NORMAL;
            foodStepsLeft[slot] = -1;
            SpawnFoodDust(wx, wy, false);
        }
        return;
    }
}

// ============================================================================
// 7. Input Queue and Simple AI (used on the Menu background demo)
// ============================================================================

void QueueDirection(int p, int newDir) {
    if (newDir == DIR_NONE || !snakeActive[p] || !snakeAlive[p]) return;

    int lastDir = snakeDir[p];
    if (snakeQueueCount[p] > 0) {
        lastDir = snakeQueue[p][snakeQueueCount[p] - 1];
    }

    // Ignore same direction or instant 180-degree reversal
    if (newDir == lastDir || newDir == OppositeDir(lastDir)) return;

    if (snakeQueueCount[p] < MAX_INPUT_QUEUE) {
        snakeQueue[p][snakeQueueCount[p]] = newDir;
        snakeQueueCount[p]++;
    } else {
        snakeQueue[p][MAX_INPUT_QUEUE - 1] = newDir;
    }
}

bool IsSafeCellForAI(int x, int y) {
    if (x < 0 || x >= BOARD_WIDTH || y < 0 || y >= BOARD_HEIGHT) return false;
    if (IsObstacleAt(x, y)) return false;

    for (int i = 0; i < MAX_PLAYERS; i++) {
        if (!snakeActive[i] || !snakeAlive[i]) continue;
        if (IsSnakeBodyAt(i, x, y, true, true)) return false;
    }
    return true;
}

int CountOpenNeighbors(int x, int y) {
    int count = 0;
    const int dx[4] = {1, -1, 0, 0};
    const int dy[4] = {0, 0, 1, -1};

    for (int i = 0; i < 4; i++) {
        if (IsSafeCellForAI(x + dx[i], y + dy[i])) {
            count++;
        }
    }
    return count;
}

void FindNearestFood(int fromX, int fromY, int& bestX, int& bestY) {
    bestX = BOARD_WIDTH / 2;
    bestY = BOARD_HEIGHT / 2;
    int bestDist = 100000;

    for (int i = 0; i < MAX_FOODS; i++) {
        if (!foodActive[i]) continue;
        int d = AbsInt(foodX[i] - fromX) + AbsInt(foodY[i] - fromY);
        if (d < bestDist) {
            bestDist = d;
            bestX = foodX[i];
            bestY = foodY[i];
        }
    }
}

void ChooseDemoDirection(int p) {
    if (!snakeActive[p] || !snakeAlive[p]) return;

    int targetX = 0;
    int targetY = 0;
    FindNearestFood(snakeX[p][0], snakeY[p][0], targetX, targetY);

    const int candidates[4] = {DIR_UP, DIR_DOWN, DIR_LEFT, DIR_RIGHT};
    int bestDir = snakeDir[p];
    int bestScore = -100000;

    for (int i = 0; i < 4; i++) {
        int d = candidates[i];
        if (d == OppositeDir(snakeDir[p])) continue;

        int dx = 0;
        int dy = 0;
        DirToDelta(d, dx, dy);
        int nx = snakeX[p][0] + dx;
        int ny = snakeY[p][0] + dy;
        if (!IsSafeCellForAI(nx, ny)) continue;

        int distToFood = AbsInt(nx - targetX) + AbsInt(ny - targetY);
        int freedom = CountOpenNeighbors(nx, ny);
        int straightBonus = 0;
        if (d == snakeDir[p]) {
            straightBonus = 2;
        }

        int score = -distToFood * 4 + freedom * 8 + straightBonus + RandInt(-2, 2);
        if (freedom == 0) {
            score -= 60;
        }

        if (score > bestScore) {
            bestScore = score;
            bestDir = d;
        }
    }

    snakeQueueCount[p] = 0;
    QueueDirection(p, bestDir);
}

// ============================================================================
// 8. Visual Effect Update Helpers
// ============================================================================

void UpdateParticles(float dt) {
    for (int i = 0; i < MAX_PARTICLES; i++) {
        if (!partActive[i]) continue;

        partLife[i] -= dt;
        if (partLife[i] <= 0.f) {
            partActive[i] = false;
            continue;
        }

        partVY[i] += partGravity[i] * dt;
        partVX[i] *= (1.f - 1.5f * dt);
        partX[i] += partVX[i] * dt;
        partY[i] += partVY[i] * dt;
        partRot[i] += partRotSpeed[i] * dt;
    }
}

void UpdatePopups(float dt) {
    for (int i = 0; i < MAX_POPUPS; i++) {
        if (!popupActive[i]) continue;

        popupLife[i] -= dt;
        if (popupLife[i] <= 0.f) {
            popupActive[i] = false;
            continue;
        }

        popupVY[i] *= (1.f - 1.6f * dt);
        popupX[i] += popupVX[i] * dt;
        popupY[i] += popupVY[i] * dt;
    }
}

void UpdateShockwaves(float dt) {
    for (int i = 0; i < MAX_SHOCKWAVES; i++) {
        if (!waveActive[i]) continue;

        waveLife[i] -= dt;
        if (waveLife[i] <= 0.f) {
            waveActive[i] = false;
            continue;
        }

        float t = 1.f - (waveLife[i] / waveMaxLife[i]);
        float eased = 1.f - (1.f - t) * (1.f - t);
        waveRadius[i] = 6.f + (waveMaxRadius[i] - 6.f) * eased;
    }
}

void UpdateFireflies(float dt) {
    for (int i = 0; i < MAX_FIREFLIES; i++) {
        flyPhase[i] += dt * flySpeed[i];
        flyX[i] += (flyVX[i] + sinf(flyPhase[i] * 1.1f) * 14.f) * dt;
        flyY[i] += (flyVY[i] + cosf(flyPhase[i] * 0.85f) * 12.f) * dt;

        // Wrap around the arena edges
        if (flyX[i] < ARENA_PAD - 8.f) {
            flyX[i] = static_cast<float>(WINDOW_WIDTH - ARENA_PAD + 8.f);
        }
        if (flyX[i] > WINDOW_WIDTH - ARENA_PAD + 8.f) {
            flyX[i] = static_cast<float>(ARENA_PAD - 8.f);
        }
        if (flyY[i] < HUD_HEIGHT + ARENA_PAD - 8.f) {
            flyY[i] = static_cast<float>(WINDOW_HEIGHT - ARENA_PAD + 8.f);
        }
        if (flyY[i] > WINDOW_HEIGHT - ARENA_PAD + 8.f) {
            flyY[i] = static_cast<float>(HUD_HEIGHT + ARENA_PAD - 8.f);
        }
    }
}

void UpdateScreenShake(float dt) {
    if (shakeIntensity > 0.f) {
        shakeIntensity = MaxFloat(0.f, shakeIntensity - dt * 28.f);
        shakeOffsetX = RandRange(-shakeIntensity, shakeIntensity);
        shakeOffsetY = RandRange(-shakeIntensity, shakeIntensity);
    } else {
        shakeOffsetX = 0.f;
        shakeOffsetY = 0.f;
    }
}

void UpdateFoodAnimations(float dt) {
    if (hudFlash > 0.f) {
        hudFlash = MaxFloat(0.f, hudFlash - dt * 3.0f);
    }

    for (int i = 0; i < MAX_FOODS; i++) {
        if (foodActive[i] && foodSpawnAnim[i] < 1.f) {
            foodSpawnAnim[i] = MinFloat(1.f, foodSpawnAnim[i] + dt * 4.2f);
        }
    }
}

void UpdateVisualFX(float dt) {
    UpdateParticles(dt);
    UpdatePopups(dt);
    UpdateShockwaves(dt);
    UpdateFireflies(dt);
    UpdateScreenShake(dt);
    UpdateFoodAnimations(dt);
}

// ============================================================================
// 9. Snake Idle Animation Helpers (Mouth, Tongue, Blink, Digestion Bulge)
// ============================================================================

void UpdateMouthAnimation(int p, float dt, bool facingFood, bool aligned, int manhattan) {
    float targetMouth = 0.f;
    if (snakeAlive[p] && !gameOver && facingFood && aligned && manhattan <= 2) {
        if (manhattan == 1) {
            targetMouth = 1.f;
        } else {
            targetMouth = 0.45f;
        }
    }
    snakeMouthOpen[p] += (targetMouth - snakeMouthOpen[p]) * MinFloat(1.f, dt * 16.f);
}

void UpdateTongueAnimation(int p, float dt, int manhattan) {
    if (!snakeAlive[p] || gameOver) {
        snakeTongueExtend[p] = 0.f;
        return;
    }

    snakeTongueTimer[p] -= dt;
    if (snakeTongueTimer[p] <= 0.f) {
        if (manhattan <= 4) {
            snakeTongueTimer[p] = RandRange(0.65f, 1.35f);
        } else {
            snakeTongueTimer[p] = RandRange(1.8f, 3.8f);
        }
        snakeTongueExtend[p] = 0.001f;
        snakeTongueWave[p] = 0.f;
    }

    if (snakeTongueExtend[p] <= 0.f) return;

    snakeTongueWave[p] += dt * 4.2f;
    if (snakeTongueWave[p] >= 1.f) {
        snakeTongueExtend[p] = 0.f;
        snakeTongueWave[p] = 0.f;
    } else {
        float prog = snakeTongueWave[p];
        if (prog < 0.2f) {
            snakeTongueExtend[p] = prog / 0.2f;
        } else if (prog < 0.8f) {
            snakeTongueExtend[p] = 0.85f + 0.15f * sinf((prog - 0.2f) * 35.f);
        } else {
            snakeTongueExtend[p] = (1.f - prog) / 0.2f;
        }
    }
}

void UpdateBlinkAnimation(int p, float dt) {
    snakeBlinkTimer[p] -= dt;
    if (snakeBlinkTimer[p] <= 0.f && snakeBlinkAmount[p] <= 0.f) {
        snakeBlinkTimer[p] = RandRange(2.4f, 5.2f);
        snakeBlinkAmount[p] = 0.001f;
        snakeBlinkClosing[p] = true;
    }

    if (snakeBlinkAmount[p] <= 0.f) return;

    if (snakeBlinkClosing[p]) {
        snakeBlinkAmount[p] += dt * 11.f;
        if (snakeBlinkAmount[p] >= 1.f) {
            snakeBlinkAmount[p] = 1.f;
            snakeBlinkClosing[p] = false;
        }
    } else {
        snakeBlinkAmount[p] -= dt * 9.f;
        if (snakeBlinkAmount[p] <= 0.f) {
            snakeBlinkAmount[p] = 0.f;
            snakeBlinkClosing[p] = true;
        }
    }
}

void UpdateBulges(int p, float dt) {
    float bulgeSpeed = 0.f;
    if (snakeAlive[p] && !gameOver) {
        bulgeSpeed = (1000.f / speedDelayMs) * 0.48f;
    }

    for (int i = 0; i < MAX_BULGES; i++) {
        if (!bulgeActive[p][i]) continue;
        bulgeProgress[p][i] += dt * bulgeSpeed;
        if (bulgeProgress[p][i] > snakeLen[p] + 1.5f) {
            bulgeActive[p][i] = false;
        }
    }
}

void UpdateSnakeAnimations(int p, float dt) {
    if (!snakeActive[p]) return;

    if (snakeScorePulse[p] > 0.f) {
        snakeScorePulse[p] = MaxFloat(0.f, snakeScorePulse[p] - dt * 4.5f);
    }

    int nearX = 0;
    int nearY = 0;
    FindNearestFood(snakeX[p][0], snakeY[p][0], nearX, nearY);
    int dx = nearX - snakeX[p][0];
    int dy = nearY - snakeY[p][0];
    int manhattan = AbsInt(dx) + AbsInt(dy);

    int fx = 0;
    int fy = 0;
    DirToDelta(snakeDir[p], fx, fy);
    bool facingFood = (dx * fx + dy * fy) > 0;
    bool aligned = (fx != 0 && dy == 0) || (fy != 0 && dx == 0);

    UpdateMouthAnimation(p, dt, facingFood, aligned, manhattan);
    UpdateTongueAnimation(p, dt, manhattan);
    UpdateBlinkAnimation(p, dt);
    UpdateBulges(p, dt);
}

// ============================================================================
// 10. Snake Setup and Match Ending
// ============================================================================

void FinalizeMatch(int winnerIdx, string reason) {
    gameOver = true;
    winnerIndex = winnerIdx;
    winReason = reason;
    hitStopTimer = 0.09f;
    shakeIntensity = 12.f;
    gameScreen = SCREEN_GAMEOVER;

    if (gameMode == MODE_VERSUS) {
        if (winnerIdx >= 0 && winnerIdx < MAX_PLAYERS) {
            winCounts[winnerIdx]++;
            evMatchWon = true;
        } else {
            evCrashed = true;
        }
    } else {
        evCrashed = true;
    }
}

void InitSnake(int p, bool active, string name, int skin,
               int startX, int startY, int startDir, int len) {
    snakeActive[p] = active;
    snakeAlive[p] = active;
    snakeName[p] = name;
    snakeSkin[p] = skin;
    snakeScore[p] = 0;
    snakeApples[p] = 0;
    snakeBonus[p] = 0;
    snakeCombo[p] = 0;
    snakeMaxCombo[p] = 0;
    snakeComboTimer[p] = 0.f;
    snakeScorePulse[p] = 0.f;
    snakeLen[p] = len;
    snakePrevLen[p] = len;
    snakeDir[p] = startDir;
    snakeQueueCount[p] = 0;
    snakeTongueTimer[p] = RandRange(0.8f, 2.2f);
    snakeTongueExtend[p] = 0.f;
    snakeTongueWave[p] = 0.f;
    snakeBlinkTimer[p] = RandRange(2.0f, 4.5f);
    snakeBlinkAmount[p] = 0.f;
    snakeBlinkClosing[p] = true;
    snakeMouthOpen[p] = 0.f;
    snakeDeathAngle[p] = 0.f;
    snakeCrashedWall[p] = false;
    snakeCrashedObs[p] = -1;

    int backX = 0;
    int backY = 0;
    DirToDelta(OppositeDir(startDir), backX, backY);
    for (int i = 0; i < len; i++) {
        snakeX[p][i] = startX + backX * i;
        snakeY[p][i] = startY + backY * i;
        snakePrevX[p][i] = snakeX[p][i];
        snakePrevY[p][i] = snakeY[p][i];
    }

    for (int i = 0; i < MAX_BULGES; i++) {
        bulgeActive[p][i] = false;
    }
}

// ============================================================================
// 11. Core Simulation Step
// ============================================================================

void SavePreviousSnakePositions(int p) {
    snakePrevLen[p] = snakeLen[p];
    for (int i = 0; i < snakeLen[p]; i++) {
        snakePrevX[p][i] = snakeX[p][i];
        snakePrevY[p][i] = snakeY[p][i];
    }
}

void ApplyNextDirection(int p) {
    if (isDemoMode) {
        ChooseDemoDirection(p);
    }

    if (snakeQueueCount[p] > 0) {
        int next = snakeQueue[p][0];
        for (int i = 1; i < snakeQueueCount[p]; i++) {
            snakeQueue[p][i - 1] = snakeQueue[p][i];
        }
        snakeQueueCount[p]--;

        if (next != OppositeDir(snakeDir[p])) {
            snakeDir[p] = next;
        }
    }
}

void ComputeNextHeadsAndFood(int pCount, int newHeadX[], int newHeadY[], int foodHit[]) {
    for (int p = 0; p < pCount; p++) {
        int dx = 0;
        int dy = 0;
        DirToDelta(snakeDir[p], dx, dy);
        newHeadX[p] = snakeX[p][0] + dx;
        newHeadY[p] = snakeY[p][0] + dy;
        foodHit[p] = FindFoodAt(newHeadX[p], newHeadY[p]);
    }
}

void CheckHeadOnCollision(int pCount, const int newHeadX[], const int newHeadY[],
                          bool crashed[], string crashReason[]) {
    if (pCount != 2 || !snakeAlive[0] || !snakeAlive[1]) return;

    bool sameCell = (newHeadX[0] == newHeadX[1] && newHeadY[0] == newHeadY[1]);
    bool swapped = (newHeadX[0] == snakeX[1][0] && newHeadY[0] == snakeY[1][0] &&
                    newHeadX[1] == snakeX[0][0] && newHeadY[1] == snakeY[0][0]);

    if (sameCell || swapped) {
        crashed[0] = true;
        crashed[1] = true;
        crashReason[0] = "Head-on collision!";
        crashReason[1] = "Head-on collision!";
    }
}

void CheckPlayerCollisions(int p, int pCount, const int newHeadX[], const int newHeadY[],
                           const int foodHit[], bool crashed[], string crashReason[]) {
    if (!snakeActive[p] || !snakeAlive[p] || crashed[p]) return;

    int nx = newHeadX[p];
    int ny = newHeadY[p];
    int obsIdx = FindObstacleAt(nx, ny);
    bool eating = (foodHit[p] >= 0);

    if (nx < 0 || nx >= BOARD_WIDTH || ny < 0 || ny >= BOARD_HEIGHT) {
        crashed[p] = true;
        snakeCrashedWall[p] = true;
        crashReason[p] = snakeName[p] + " hit the wall!";
    } else if (obsIdx >= 0) {
        crashed[p] = true;
        snakeCrashedObs[p] = obsIdx;
        crashReason[p] = snakeName[p] + " hit a rock!";
    } else if (IsSnakeBodyAt(p, nx, ny, false, !eating)) {
        crashed[p] = true;
        crashReason[p] = snakeName[p] + " bit itself!";
    } else if (pCount == 2) {
        int other = 1 - p;
        bool otherEating = (foodHit[other] >= 0);
        if (IsSnakeBodyAt(other, nx, ny, true, !otherEating)) {
            crashed[p] = true;
            crashReason[p] = snakeName[p] + " crashed into " + snakeName[other] + "!";
        }
    }
}

void HandleCrashOutcome(int pCount, const bool crashed[], const string crashReason[]) {
    if (isDemoMode) {
        StartNewRound(true);
        return;
    }

    for (int p = 0; p < pCount; p++) {
        if (!crashed[p]) continue;
        int dx = 0;
        int dy = 0;
        DirToDelta(snakeDir[p], dx, dy);
        snakeAlive[p] = false;
        snakeDeathAngle[p] = atan2f(static_cast<float>(dy), static_cast<float>(dx));

        float wx = 0.f;
        float wy = 0.f;
        GridToWorldCenter(snakeX[p][0], snakeY[p][0], wx, wy);
        SpawnCrashBurst(wx, wy);
    }

    if (gameMode == MODE_SOLO) {
        FinalizeMatch(-1, crashReason[0]);
        return;
    }

    if (crashed[0] && !crashed[1]) {
        FinalizeMatch(1, crashReason[0]);
    } else if (crashed[1] && !crashed[0]) {
        FinalizeMatch(0, crashReason[1]);
    } else {
        // Both crashed on the same step: higher score wins, otherwise draw
        if (snakeScore[0] > snakeScore[1]) {
            FinalizeMatch(0, "Double crash - higher score wins!");
        } else if (snakeScore[1] > snakeScore[0]) {
            FinalizeMatch(1, "Double crash - higher score wins!");
        } else {
            FinalizeMatch(-1, "Head-on crash - Draw!");
        }
    }
}

void ApplyFoodEaten(int p, int foodIdx, int headX, int headY, int oldTailX, int oldTailY) {
    bool isBonus = (foodType[foodIdx] == FOOD_BONUS);

    // Grow snake by keeping its old tail position
    if (snakeLen[p] < MAX_SNAKE_LEN - 1) {
        snakeX[p][snakeLen[p]] = oldTailX;
        snakeY[p][snakeLen[p]] = oldTailY;
        snakePrevX[p][snakeLen[p]] = oldTailX;
        snakePrevY[p][snakeLen[p]] = oldTailY;
        snakeLen[p]++;
    }

    float eatX = 0.f;
    float eatY = 0.f;
    GridToWorldCenter(headX, headY, eatX, eatY);
    SpawnEatBurst(eatX, eatY, isBonus);
    if (isBonus) {
        EmitBulge(p, 1.45f);
    } else {
        EmitBulge(p, 1.05f);
    }

    // In menu demo mode, keep length capped and skip scoring
    if (isDemoMode) {
        if (snakeLen[p] > 14) {
            snakeLen[p] = 14;
        }
        return;
    }

    // Update combo counter
    if (snakeComboTimer[p] > 0.f) {
        snakeCombo[p]++;
    } else {
        snakeCombo[p] = 1;
    }
    snakeComboTimer[p] = comboMaxTime;
    if (snakeCombo[p] > snakeMaxCombo[p]) {
        snakeMaxCombo[p] = snakeCombo[p];
    }

    // Calculate score gained
    int basePts = 10;
    int bonusPerCombo = 5;
    if (isBonus) {
        basePts = 30;
        bonusPerCombo = 10;
    }

    int comboPts = 0;
    if (snakeCombo[p] > 1) {
        comboPts = (snakeCombo[p] - 1) * bonusPerCombo;
    }
    int gained = basePts + comboPts;
    snakeScore[p] += gained;

    if (isBonus) {
        snakeBonus[p]++;
    } else {
        snakeApples[p]++;
    }

    // Save high score immediately in Solo mode
    if (gameMode == MODE_SOLO && snakeScore[p] > highScore) {
        highScore = snakeScore[p];
        newHighScore = true;
        SaveHighScore();
    }

    // Trigger HUD flash, shake, popup text, and sound flag
    snakeScorePulse[p] = 1.f;
    if (isBonus) {
        hudFlash = MaxFloat(hudFlash, 1.f);
        shakeIntensity = MaxFloat(shakeIntensity, 5.5f);
    } else {
        hudFlash = MaxFloat(hudFlash, 0.35f);
        shakeIntensity = MaxFloat(shakeIntensity, 2.2f);
    }

    string label = "+" + IntToStr(gained);
    if (snakeCombo[p] >= 2) {
        label += " x" + IntToStr(snakeCombo[p]);
    }

    Color popCol = {240, 255, 232, 255};
    if (isBonus) {
        popCol = {255, 224, 92, 255};
    } else if (gameMode == MODE_VERSUS && p == 1) {
        popCol = {255, 168, 152, 255};
    }

    int popSize = 20;
    if (isBonus) {
        popSize = 24;
    }
    EmitPopup(eatX, eatY - 14.f, label, popCol, popSize);

    if (isBonus) {
        evAteBonus = true;
    } else {
        evAteNormal = true;
    }
    if (snakeCombo[p] > evAteCombo) {
        evAteCombo = snakeCombo[p];
    }
}

void UpdateFoodTimersAndRespawn(const bool eatenSlots[]) {
    int activeFoods = 1;
    if (gameMode == MODE_VERSUS) {
        activeFoods = 2;
    }

    for (int f = 0; f < activeFoods; f++) {
        if (eatenSlots[f]) {
            SpawnFoodInSlot(f, !isDemoMode);
        } else if (foodActive[f] && foodType[f] == FOOD_BONUS && !isDemoMode) {
            foodStepsLeft[f]--;
            if (foodStepsLeft[f] <= 0) {
                evBonusExpired = true;
                SpawnFoodInSlot(f, false);
            }
        }
    }
}

void StepSimulation() {
    int pCount = GetActivePlayerCount();

    // Step 1: Choose next directions and save previous positions for smooth drawing
    for (int p = 0; p < pCount; p++) {
        if (!snakeActive[p] || !snakeAlive[p]) continue;
        ApplyNextDirection(p);
        SavePreviousSnakePositions(p);
    }

    // Step 2: Calculate proposed head positions and food hits at the same time
    int newHeadX[MAX_PLAYERS] = {0, 0};
    int newHeadY[MAX_PLAYERS] = {0, 0};
    int foodHit[MAX_PLAYERS] = {-1, -1};
    bool crashed[MAX_PLAYERS] = {false, false};
    string crashReason[MAX_PLAYERS] = {"", ""};

    ComputeNextHeadsAndFood(pCount, newHeadX, newHeadY, foodHit);

    // Step 3: Check head-on collisions in 2-player mode
    CheckHeadOnCollision(pCount, newHeadX, newHeadY, crashed, crashReason);

    // Step 4: Check wall, rock, self, and rival body collisions
    for (int p = 0; p < pCount; p++) {
        CheckPlayerCollisions(p, pCount, newHeadX, newHeadY, foodHit, crashed, crashReason);
    }

    // Step 5: Stop and handle game over if any snake crashed
    if (crashed[0] || crashed[1]) {
        HandleCrashOutcome(pCount, crashed, crashReason);
        return;
    }

    // Step 6: Move surviving snakes forward and apply any food eaten
    bool eatenSlots[MAX_FOODS] = {false, false};
    for (int p = 0; p < pCount; p++) {
        int oldTailX = snakeX[p][snakeLen[p] - 1];
        int oldTailY = snakeY[p][snakeLen[p] - 1];

        for (int i = snakeLen[p] - 1; i > 0; i--) {
            snakeX[p][i] = snakeX[p][i - 1];
            snakeY[p][i] = snakeY[p][i - 1];
        }
        snakeX[p][0] = newHeadX[p];
        snakeY[p][0] = newHeadY[p];

        int fIdx = foodHit[p];
        if (fIdx >= 0 && foodActive[fIdx] && !eatenSlots[fIdx]) {
            eatenSlots[fIdx] = true;
            ApplyFoodEaten(p, fIdx, newHeadX[p], newHeadY[p], oldTailX, oldTailY);
        }
    }

    // Step 7: Respawn eaten food and count down golden bonus timers
    UpdateFoodTimersAndRespawn(eatenSlots);
}

// ============================================================================
// 12. Public Query Functions & High Score File I/O
// ============================================================================

int GetActivePlayerCount() {
    if (gameMode == MODE_VERSUS) {
        return 2;
    }
    return 1;
}

void LoadHighScore() {
    ifstream file("highscore.txt");
    if (file.is_open()) {
        int val = 0;
        if (file >> val && val >= 0) {
            highScore = val;
        }
    }
}

void SaveHighScore() {
    ofstream file("highscore.txt", ios::trunc);
    if (file.is_open()) {
        file << highScore;
    }
}

int FindObstacleAt(int x, int y) {
    for (int i = 0; i < activeObsCount; i++) {
        if (obsX[i] == x && obsY[i] == y) {
            return i;
        }
    }
    return -1;
}

bool IsObstacleAt(int x, int y) {
    return (FindObstacleAt(x, y) >= 0);
}

bool IsSnakeBodyAt(int playerIdx, int x, int y, bool includeHead, bool excludeTailTip) {
    if (playerIdx < 0 || playerIdx >= MAX_PLAYERS) return false;
    if (!snakeActive[playerIdx]) return false;

    int start = 1;
    if (includeHead) {
        start = 0;
    }

    int end = snakeLen[playerIdx];
    if (excludeTailTip) {
        end = snakeLen[playerIdx] - 1;
    }

    for (int i = start; i < end; i++) {
        if (snakeX[playerIdx][i] == x && snakeY[playerIdx][i] == y) {
            return true;
        }
    }
    return false;
}

bool IsAnySnakeAt(int x, int y) {
    for (int p = 0; p < MAX_PLAYERS; p++) {
        if (snakeActive[p] && IsSnakeBodyAt(p, x, y, true, false)) {
            return true;
        }
    }
    return false;
}

int FindFoodAt(int x, int y) {
    for (int i = 0; i < MAX_FOODS; i++) {
        if (foodActive[i] && foodX[i] == x && foodY[i] == y) {
            return i;
        }
    }
    return -1;
}

int FindActiveBonusFood() {
    for (int i = 0; i < MAX_FOODS; i++) {
        if (foodActive[i] && foodType[i] == FOOD_BONUS && foodStepsLeft[i] > 0) {
            return i;
        }
    }
    return -1;
}

// ============================================================================
// 13. Public Game Lifecycle, Input, and Main Update Functions
// ============================================================================

void InitGameState() {
    LoadHighScore();
    InitFireflies();
    StartNewRound(true);
    gameScreen = SCREEN_MENU;
}

void ResetEffectsAndFood() {
    for (int i = 0; i < MAX_PARTICLES; i++) partActive[i] = false;
    for (int i = 0; i < MAX_POPUPS; i++) popupActive[i] = false;
    for (int i = 0; i < MAX_SHOCKWAVES; i++) waveActive[i] = false;
    for (int i = 0; i < MAX_FOODS; i++) foodActive[i] = false;
}

void SetupPlayersForRound(bool demoMode) {
    string p1Name = "Player 1";
    if (strlen(nameBuffers[0]) > 0) {
        p1Name = nameBuffers[0];
    }

    string p2Name = "Player 2";
    if (strlen(nameBuffers[1]) > 0) {
        p2Name = nameBuffers[1];
    }

    int cy = BOARD_HEIGHT / 2;
    if (gameMode == MODE_VERSUS) {
        int len = 4;
        if (demoMode) len = 7;
        InitSnake(0, true, p1Name, selectedSkins[0], 6, cy, DIR_RIGHT, len);
        InitSnake(1, true, p2Name, selectedSkins[1], BOARD_WIDTH - 7, cy, DIR_LEFT, len);
    } else {
        int len = 4;
        if (demoMode) len = 9;
        InitSnake(0, true, p1Name, selectedSkins[0], BOARD_WIDTH / 2, cy, DIR_RIGHT, len);
        InitSnake(1, false, p2Name, selectedSkins[1], BOARD_WIDTH - 7, cy, DIR_LEFT, 4);
    }
}

void StartNewRound(bool demoMode) {
    isDemoMode = demoMode;
    gameOver = false;
    newHighScore = false;
    winnerIndex = -1;
    winReason = "";
    roundElapsed = 0.f;

    if (demoMode) {
        speedDelayMs = 125;
    } else {
        speedDelayMs = GetDifficultyDelayMs(selectedDiff);
    }

    stepTimer = 0.0;
    moveProgress = 1.f;
    hitStopTimer = 0.f;
    deathTimer = 0.f;
    hudFlash = 0.f;
    shakeIntensity = 0.f;
    shakeOffsetX = 0.f;
    shakeOffsetY = 0.f;

    SetupPlayersForRound(demoMode);
    ResetEffectsAndFood();

    InitObstacles();
    SpawnFoodInSlot(0, false);
    if (gameMode == MODE_VERSUS) {
        SpawnFoodInSlot(1, false);
    }

    if (!demoMode) {
        gameScreen = SCREEN_PLAYING;
    }
}

void HandleSoloInput() {
    if (IsKeyPressed(KEY_W) || IsKeyPressed(KEY_UP))    QueueDirection(0, DIR_UP);
    if (IsKeyPressed(KEY_S) || IsKeyPressed(KEY_DOWN))  QueueDirection(0, DIR_DOWN);
    if (IsKeyPressed(KEY_A) || IsKeyPressed(KEY_LEFT))  QueueDirection(0, DIR_LEFT);
    if (IsKeyPressed(KEY_D) || IsKeyPressed(KEY_RIGHT)) QueueDirection(0, DIR_RIGHT);
}

void HandleVersusInput() {
    // Player 1: WASD
    if (IsKeyPressed(KEY_W)) QueueDirection(0, DIR_UP);
    if (IsKeyPressed(KEY_S)) QueueDirection(0, DIR_DOWN);
    if (IsKeyPressed(KEY_A)) QueueDirection(0, DIR_LEFT);
    if (IsKeyPressed(KEY_D)) QueueDirection(0, DIR_RIGHT);

    // Player 2: Arrow Keys
    if (IsKeyPressed(KEY_UP))    QueueDirection(1, DIR_UP);
    if (IsKeyPressed(KEY_DOWN))  QueueDirection(1, DIR_DOWN);
    if (IsKeyPressed(KEY_LEFT))  QueueDirection(1, DIR_LEFT);
    if (IsKeyPressed(KEY_RIGHT)) QueueDirection(1, DIR_RIGHT);
}

void HandleRoundShortcuts() {
    if (IsKeyPressed(KEY_P) || IsKeyPressed(KEY_SPACE)) {
        gameScreen = SCREEN_PAUSED;
    }

    if (IsKeyPressed(KEY_X)) {
        if (gameMode == MODE_VERSUS) {
            int winner = -1;
            if (snakeScore[0] > snakeScore[1]) {
                winner = 0;
            } else if (snakeScore[1] > snakeScore[0]) {
                winner = 1;
            }
            FinalizeMatch(winner, "Round ended early");
        } else {
            FinalizeMatch(-1, "Round ended early");
        }
    }
}

void HandleGameplayInput() {
    if (gameMode == MODE_SOLO) {
        HandleSoloInput();
    } else {
        HandleVersusInput();
    }
    HandleRoundShortcuts();
}

void UpdateComboTimers(float dt) {
    int pCount = GetActivePlayerCount();
    for (int p = 0; p < pCount; p++) {
        if (snakeComboTimer[p] > 0.f) {
            snakeComboTimer[p] -= dt;
            if (snakeComboTimer[p] <= 0.f) {
                snakeComboTimer[p] = 0.f;
                snakeCombo[p] = 0;
            }
        }
    }
}

void UpdateGame(float dt) {
    ClearSoundEvents();
    totalTime += dt;

    // Paused screen waits for resume key
    if (gameScreen == SCREEN_PAUSED) {
        if (IsKeyPressed(KEY_P) || IsKeyPressed(KEY_SPACE)) {
            gameScreen = SCREEN_PLAYING;
        }
        return;
    }

    // Brief freeze frame on crash for visual impact
    if (hitStopTimer > 0.f) {
        hitStopTimer -= dt;
        UpdateVisualFX(dt * 0.25f);
        return;
    }

    UpdateVisualFX(dt);

    // Game over screen only animates particles and snake idle state
    if (gameScreen == SCREEN_GAMEOVER) {
        deathTimer += dt;
        for (int p = 0; p < MAX_PLAYERS; p++) {
            UpdateSnakeAnimations(p, dt);
        }
        return;
    }

    if (gameScreen == SCREEN_PLAYING) {
        roundElapsed += dt;
        HandleGameplayInput();
        if (gameScreen != SCREEN_PLAYING) return;
        UpdateComboTimers(dt);
    }

    // Run fixed-time simulation steps
    double stepDuration = speedDelayMs / 1000.0;
    stepTimer += dt;
    while (stepTimer >= stepDuration) {
        stepTimer -= stepDuration;
        StepSimulation();
        if (gameOver) break;
    }

    moveProgress = static_cast<float>(ClampDouble(stepTimer / stepDuration, 0.0, 1.0));

    float slitherRate = 0.f;
    if (!gameOver) {
        slitherRate = (1000.f / speedDelayMs) * 0.58f;
    }
    slitherPhase += dt * slitherRate;

    for (int p = 0; p < MAX_PLAYERS; p++) {
        UpdateSnakeAnimations(p, dt);
    }
}
