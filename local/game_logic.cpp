#include "game_logic.h"

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>

using namespace std;

// Lookup tables (replace switch statements)
const int DIR_DX[5] = {0, -1, 1, 0, 0};
const int DIR_DY[5] = {0, 0, 0, -1, 1};
const int OPP_DIR[5] = {DIR_NONE, DIR_RIGHT, DIR_LEFT, DIR_DOWN, DIR_UP};
const int DIFF_DELAY[4] = {108, 155, 108, 68};
const string SKIN_NAMES[SKIN_COUNT] = {"Emerald Viper", "Golden Python", "Crimson Coral"};
const float TWO_PI = 6.2831853f;

// Global game state (plain variables & 1D parallel arrays)
int gameScreen = SCREEN_MENU, selectedSkin = SKIN_EMERALD_VIPER, selectedDiff = 2;
int obsCount = 6, highScore = 0, speedDelayMs = 108;
char nameBuffer[MAX_NAME_LEN] = "Player 1";
bool soundEnabled = true, newHighScore = false, gameOver = false;
float comboMaxTime = 4.2f;

bool snakeAlive = true, snakeBlinkClosing = true;
string snakeName = "Player 1";
int snakeSkin = SKIN_EMERALD_VIPER, snakeScore = 0, snakeApples = 0, snakeBonus = 0;
int snakeCombo = 0, snakeMaxCombo = 0, snakeLen = 4, snakeDir = DIR_RIGHT;
int snakeQueueCount = 0, snakeCrashedObs = -1;
int snakeX[MAX_SNAKE_LEN], snakeY[MAX_SNAKE_LEN], snakePrevX[MAX_SNAKE_LEN], snakePrevY[MAX_SNAKE_LEN];
int snakeQueue[MAX_INPUT_QUEUE];
float snakeComboTimer = 0.f, snakeScorePulse = 0.f, snakeTongueTimer = 1.2f;
float snakeTongueExtend = 0.f, snakeTongueWave = 0.f, snakeBlinkTimer = 3.5f;
float snakeBlinkAmount = 0.f, snakeMouthOpen = 0.f, snakeDeathAngle = 0.f;
bool bulgeActive[MAX_BULGES];
float bulgeProgress[MAX_BULGES], bulgeStrength[MAX_BULGES];

double stepTimer = 0.0;
float moveProgress = 1.f, totalTime = 0.f, slitherPhase = 0.f, hitStopTimer = 0.f;
float deathTimer = 0.f, hudFlash = 0.f, shakeIntensity = 0.f, shakeOffsetX = 0.f, shakeOffsetY = 0.f;

bool foodActive = false;
int foodX = 0, foodY = 0, foodType = FOOD_NORMAL, foodStepsLeft = -1, foodStepsTotal = 45, activeObsCount = 0;
int obsX[MAX_OBSTACLES], obsY[MAX_OBSTACLES];
float foodSpawnAnim = 0.f;

bool partActive[MAX_PARTICLES], popupActive[MAX_POPUPS], waveActive[MAX_SHOCKWAVES];
float partX[MAX_PARTICLES], partY[MAX_PARTICLES], partVX[MAX_PARTICLES], partVY[MAX_PARTICLES];
float partSize[MAX_PARTICLES], partLife[MAX_PARTICLES], partMaxLife[MAX_PARTICLES];
float partRot[MAX_PARTICLES], partRotSpeed[MAX_PARTICLES], partGravity[MAX_PARTICLES];
int partShape[MAX_PARTICLES], popupFontSize[MAX_POPUPS];
Color partColor[MAX_PARTICLES], popupColor[MAX_POPUPS], waveColor[MAX_SHOCKWAVES];
float popupX[MAX_POPUPS], popupY[MAX_POPUPS], popupVX[MAX_POPUPS], popupVY[MAX_POPUPS];
float popupLife[MAX_POPUPS], popupMaxLife[MAX_POPUPS];
string popupText[MAX_POPUPS];
float waveX[MAX_SHOCKWAVES], waveY[MAX_SHOCKWAVES], waveRadius[MAX_SHOCKWAVES];
float waveMaxRadius[MAX_SHOCKWAVES], waveLife[MAX_SHOCKWAVES], waveMaxLife[MAX_SHOCKWAVES];
float flyX[MAX_FIREFLIES], flyY[MAX_FIREFLIES], flyVX[MAX_FIREFLIES], flyVY[MAX_FIREFLIES];
float flyPhase[MAX_FIREFLIES], flySpeed[MAX_FIREFLIES], flySize[MAX_FIREFLIES];

bool evAteNormal = false, evAteBonus = false, evCrashed = false, evBonusSpawned = false;
int evAteCombo = 1;

// Built-in math, string, and coordinate helpers
float ClampFloat(float v, float lo, float hi) { return max(lo, min(v, hi)); }
float MinFloat(float a, float b) { return min(a, b); }
float MaxFloat(float a, float b) { return max(a, b); }
string IntToStr(int v) { return to_string(v); }
float RandRange(float lo, float hi) { return lo + (static_cast<float>(rand()) / RAND_MAX) * (hi - lo); }

void GridToWorldCenter(int gx, int gy, float& outX, float& outY) {
    outX = ARENA_PAD + (gx + 0.5f) * CELL_SIZE;
    outY = HUD_HEIGHT + ARENA_PAD + (gy + 0.5f) * CELL_SIZE;
}

void DirToDelta(int dir, int& dx, int& dy) {
    int i = (dir >= 0 && dir <= 4) ? dir : 0;
    dx = DIR_DX[i];
    dy = DIR_DY[i];
}

int OppositeDir(int dir) { return (dir >= 0 && dir <= 4) ? OPP_DIR[dir] : DIR_NONE; }
int GetDifficultyDelayMs(int d) { return (d >= 1 && d <= 3) ? DIFF_DELAY[d] : 108; }
string GetSkinName(int s) { return (s >= 0 && s < SKIN_COUNT) ? SKIN_NAMES[s] : SKIN_NAMES[0]; }

// Visual effect emitters
void EmitParticle(float px, float py, float vx, float vy, float size,
                  float life, Color color, int shape, float gravity, float rotSpeed) {
    for (int i = 0; i < MAX_PARTICLES; i++) {
        if (partActive[i]) continue;
        partActive[i] = true;
        partX[i] = px; partY[i] = py; partVX[i] = vx; partVY[i] = vy;
        partSize[i] = size; partLife[i] = partMaxLife[i] = life;
        partRot[i] = RandRange(0.f, 360.f); partRotSpeed[i] = rotSpeed;
        partGravity[i] = gravity; partColor[i] = color; partShape[i] = shape;
        return;
    }
}

void EmitPopup(float px, float py, string text, Color color, int fontSize) {
    for (int i = 0; i < MAX_POPUPS; i++) {
        if (popupActive[i]) continue;
        popupActive[i] = true;
        popupX[i] = px; popupY[i] = py;
        popupVX[i] = RandRange(-10.f, 10.f); popupVY[i] = -52.f;
        popupLife[i] = popupMaxLife[i] = 1.05f;
        popupFontSize[i] = fontSize; popupColor[i] = color; popupText[i] = text;
        return;
    }
}

void EmitShockwave(float px, float py, float maxRadius, float life, Color color) {
    for (int i = 0; i < MAX_SHOCKWAVES; i++) {
        if (waveActive[i]) continue;
        waveActive[i] = true;
        waveX[i] = px; waveY[i] = py;
        waveRadius[i] = 6.f; waveMaxRadius[i] = maxRadius;
        waveLife[i] = waveMaxLife[i] = life; waveColor[i] = color;
        return;
    }
}

void EmitBulge(float strength) {
    int slot = 0;
    for (int i = 0; i < MAX_BULGES; i++) {
        if (!bulgeActive[i]) { slot = i; break; }
    }
    bulgeActive[slot] = true;
    bulgeProgress[slot] = 0.25f;
    bulgeStrength[slot] = strength;
}

void SpawnBurst(float cx, float cy, int kind) {
    int count = (kind == 2) ? 34 : (kind == 1 ? 28 : 18);
    float spdMin = (kind == 1) ? 55.f : (kind == 2 ? 45.f : 40.f);
    float spdMax = (kind == 1) ? 195.f : (kind == 2 ? 210.f : 150.f);
    float szMin = (kind == 0) ? 2.5f : 3.f, szMax = (kind == 2) ? 7.f : (kind == 1 ? 6.5f : 5.5f);
    float lifeMin = (kind == 0) ? 0.32f : 0.45f, lifeMax = (kind == 2) ? 1.05f : (kind == 1 ? 0.95f : 0.72f);
    float grav = (kind == 1) ? 130.f : (kind == 2 ? 210.f : 185.f);
    float rotMax = (kind == 1) ? 280.f : (kind == 2 ? 320.f : 240.f);

    if (kind == 1) {
        EmitShockwave(cx, cy, 86.f, 0.55f, {255, 224, 102, 255});
        EmitShockwave(cx, cy, 52.f, 0.35f, {255, 250, 200, 255});
    } else if (kind == 2) {
        EmitShockwave(cx, cy, 78.f, 0.5f, {255, 110, 75, 255});
    } else {
        EmitShockwave(cx, cy, 44.f, 0.32f, {255, 130, 105, 220});
    }

    for (int i = 0; i < count; i++) {
        float a = RandRange(0.f, TWO_PI), spd = RandRange(spdMin, spdMax);
        Color c;
        int shape;
        if (kind == 1) {
            c = (i % 3 == 0) ? Color{255, 245, 175, 255} : (i % 3 == 1 ? Color{255, 196, 48, 255} : Color{255, 145, 25, 255});
            shape = (i % 2 == 0) ? 1 : 2;
        } else if (kind == 2) {
            c = (i % 4 == 0) ? Color{255, 215, 130, 255} : (i % 3 == 0 ? Color{180, 175, 160, 255} : Color{115, 170, 95, 255});
            shape = (i % 2 == 0) ? 1 : 0;
        } else {
            c = (i % 4 == 0) ? Color{95, 195, 75, 255} : (i % 3 == 0 ? Color{255, 180, 150, 255} : Color{230, 62, 52, 255});
            shape = (i % 4 == 0) ? 1 : 0;
        }
        EmitParticle(cx, cy, cosf(a) * spd, sinf(a) * spd, RandRange(szMin, szMax),
                     RandRange(lifeMin, lifeMax), c, shape, grav, RandRange(-rotMax, rotMax));
    }
}

void SpawnFoodDust(float cx, float cy, bool isBonus) {
    Color col = isBonus ? Color{255, 225, 120, 255} : Color{160, 230, 125, 255};
    for (int i = 0; i < 8; i++) {
        float a = i * (TWO_PI / 8.f) + RandRange(-0.2f, 0.2f), spd = RandRange(24.f, 52.f);
        EmitParticle(cx, cy, cosf(a) * spd, sinf(a) * spd, RandRange(2.f, 3.8f), RandRange(0.28f, 0.52f), col, 0, -10.f, 0.f);
    }
}

// Board setup: fireflies, rocks, food
void InitObstacles() {
    activeObsCount = max(0, min(obsCount, MAX_OBSTACLES));
    int cx = BOARD_WIDTH / 2, cy = BOARD_HEIGHT / 2;

    for (int i = 0; i < activeObsCount; i++) {
        for (int guards = 0; guards < 600; guards++) {
            int ox = 2 + (rand() % (BOARD_WIDTH - 4)), oy = 2 + (rand() % (BOARD_HEIGHT - 4));
            bool nearSpawn = (abs(oy - cy) <= 1 && ox >= cx - 6 && ox <= cx + 6);
            bool dup = false, tooClose = false;
            for (int j = 0; j < i; j++) {
                if (obsX[j] == ox && obsY[j] == oy) { dup = true; break; }
                if (abs(obsX[j] - ox) <= 1 && abs(obsY[j] - oy) <= 1) tooClose = true;
            }
            if (!nearSpawn && !dup && (!tooClose || guards > 250)) {
                obsX[i] = ox; obsY[i] = oy;
                break;
            }
        }
    }
}

void SpawnFood(bool allowBonus) {
    for (int attempts = 0; attempts < 2000; attempts++) {
        int fx = rand() % BOARD_WIDTH, fy = rand() % BOARD_HEIGHT;
        if (IsSnakeBodyAt(fx, fy, true, false) || IsObstacleAt(fx, fy)) continue;

        foodActive = true; foodX = fx; foodY = fy; foodSpawnAnim = 0.f;
        bool bonus = allowBonus && (rand() % 5 == 0);
        foodType = bonus ? FOOD_BONUS : FOOD_NORMAL;
        foodStepsTotal = 45;
        foodStepsLeft = bonus ? 45 : -1;
        if (bonus) evBonusSpawned = true;

        float wx = 0.f, wy = 0.f;
        GridToWorldCenter(fx, fy, wx, wy);
        SpawnFoodDust(wx, wy, bonus);
        return;
    }
}

void QueueDirection(int newDir) {
    if (newDir == DIR_NONE || !snakeAlive) return;
    int lastDir = (snakeQueueCount > 0) ? snakeQueue[snakeQueueCount - 1] : snakeDir;
    if (newDir == lastDir || newDir == OppositeDir(lastDir)) return;

    if (snakeQueueCount < MAX_INPUT_QUEUE) snakeQueue[snakeQueueCount++] = newDir;
    else snakeQueue[MAX_INPUT_QUEUE - 1] = newDir;
}

// Visual FX and snake animation updates
void UpdateFireflies(float dt) {
    float minX = ARENA_PAD - 8.f, maxX = WINDOW_WIDTH - ARENA_PAD + 8.f;
    float minY = HUD_HEIGHT + ARENA_PAD - 8.f, maxY = WINDOW_HEIGHT - ARENA_PAD + 8.f;
    for (int i = 0; i < MAX_FIREFLIES; i++) {
        flyPhase[i] += dt * flySpeed[i];
        flyX[i] += (flyVX[i] + sinf(flyPhase[i] * 1.1f) * 14.f) * dt;
        flyY[i] += (flyVY[i] + cosf(flyPhase[i] * 0.85f) * 12.f) * dt;
        if (flyX[i] < minX) flyX[i] = maxX; else if (flyX[i] > maxX) flyX[i] = minX;
        if (flyY[i] < minY) flyY[i] = maxY; else if (flyY[i] > maxY) flyY[i] = minY;
    }
}

void UpdateVisualFX(float dt) {
    for (int i = 0; i < MAX_PARTICLES; i++) {
        if (!partActive[i]) continue;
        if ((partLife[i] -= dt) <= 0.f) { partActive[i] = false; continue; }
        partVY[i] += partGravity[i] * dt;
        partVX[i] *= (1.f - 1.5f * dt);
        partX[i] += partVX[i] * dt; partY[i] += partVY[i] * dt;
        partRot[i] += partRotSpeed[i] * dt;
    }
    for (int i = 0; i < MAX_POPUPS; i++) {
        if (!popupActive[i]) continue;
        if ((popupLife[i] -= dt) <= 0.f) { popupActive[i] = false; continue; }
        popupVY[i] *= (1.f - 1.6f * dt);
        popupX[i] += popupVX[i] * dt; popupY[i] += popupVY[i] * dt;
    }
    for (int i = 0; i < MAX_SHOCKWAVES; i++) {
        if (!waveActive[i]) continue;
        if ((waveLife[i] -= dt) <= 0.f) { waveActive[i] = false; continue; }
        float t = 1.f - (waveLife[i] / waveMaxLife[i]);
        waveRadius[i] = 6.f + (waveMaxRadius[i] - 6.f) * (1.f - (1.f - t) * (1.f - t));
    }
    UpdateFireflies(dt);

    if (shakeIntensity > 0.f) {
        shakeIntensity = max(0.f, shakeIntensity - dt * 28.f);
        shakeOffsetX = RandRange(-shakeIntensity, shakeIntensity);
        shakeOffsetY = RandRange(-shakeIntensity, shakeIntensity);
    } else {
        shakeOffsetX = shakeOffsetY = 0.f;
    }
    hudFlash = max(0.f, hudFlash - dt * 3.0f);
    if (foodActive && foodSpawnAnim < 1.f) foodSpawnAnim = min(1.f, foodSpawnAnim + dt * 4.2f);
}

void UpdateSnakeAnimations(float dt) {
    snakeScorePulse = max(0.f, snakeScorePulse - dt * 4.5f);

    int dx = foodX - snakeX[0], dy = foodY - snakeY[0], dist = abs(dx) + abs(dy);
    int fx = 0, fy = 0;
    DirToDelta(snakeDir, fx, fy);
    bool facing = foodActive && (dx * fx + dy * fy > 0);
    bool aligned = (fx != 0 && dy == 0) || (fy != 0 && dx == 0);

    // Mouth gape when approaching food
    float targetMouth = (snakeAlive && !gameOver && facing && aligned && dist <= 2) ? (dist == 1 ? 1.f : 0.45f) : 0.f;
    snakeMouthOpen += (targetMouth - snakeMouthOpen) * min(1.f, dt * 16.f);

    // Tongue flick
    if (!snakeAlive || gameOver) {
        snakeTongueExtend = 0.f;
    } else {
        if ((snakeTongueTimer -= dt) <= 0.f) {
            snakeTongueTimer = (dist <= 4) ? RandRange(0.65f, 1.35f) : RandRange(1.8f, 3.8f);
            snakeTongueExtend = 0.001f; snakeTongueWave = 0.f;
        }
        if (snakeTongueExtend > 0.f) {
            snakeTongueWave += dt * 4.2f;
            if (snakeTongueWave >= 1.f) snakeTongueExtend = snakeTongueWave = 0.f;
            else if (snakeTongueWave < 0.2f) snakeTongueExtend = snakeTongueWave / 0.2f;
            else if (snakeTongueWave < 0.8f) snakeTongueExtend = 0.85f + 0.15f * sinf((snakeTongueWave - 0.2f) * 35.f);
            else snakeTongueExtend = (1.f - snakeTongueWave) / 0.2f;
        }
    }

    // Eye blink
    if ((snakeBlinkTimer -= dt) <= 0.f && snakeBlinkAmount <= 0.f) {
        snakeBlinkTimer = RandRange(2.4f, 5.2f); snakeBlinkAmount = 0.001f; snakeBlinkClosing = true;
    }
    if (snakeBlinkAmount > 0.f) {
        snakeBlinkAmount += snakeBlinkClosing ? dt * 11.f : -dt * 9.f;
        if (snakeBlinkAmount >= 1.f) { snakeBlinkAmount = 1.f; snakeBlinkClosing = false; }
        else if (snakeBlinkAmount <= 0.f) { snakeBlinkAmount = 0.f; snakeBlinkClosing = true; }
    }

    // Digestion bulges
    float bulgeSpeed = (snakeAlive && !gameOver) ? (1000.f / speedDelayMs) * 0.48f : 0.f;
    for (int i = 0; i < MAX_BULGES; i++) {
        if (!bulgeActive[i]) continue;
        if ((bulgeProgress[i] += dt * bulgeSpeed) > snakeLen + 1.5f) bulgeActive[i] = false;
    }
}

// Core gameplay simulation
void EndRound() {
    gameOver = true;
    hitStopTimer = 0.09f;
    shakeIntensity = 12.f;
    gameScreen = SCREEN_GAMEOVER;
    evCrashed = true;
}

void ApplyFoodEaten(int headX, int headY, int oldTailX, int oldTailY) {
    bool isBonus = (foodType == FOOD_BONUS);
    if (snakeLen < MAX_SNAKE_LEN - 1) {
        snakeX[snakeLen] = snakePrevX[snakeLen] = oldTailX;
        snakeY[snakeLen] = snakePrevY[snakeLen] = oldTailY;
        snakeLen++;
    }

    float eatX = 0.f, eatY = 0.f;
    GridToWorldCenter(headX, headY, eatX, eatY);
    SpawnBurst(eatX, eatY, isBonus ? 1 : 0);
    EmitBulge(isBonus ? 1.45f : 1.05f);

    snakeCombo = (snakeComboTimer > 0.f) ? snakeCombo + 1 : 1;
    snakeComboTimer = comboMaxTime;
    snakeMaxCombo = max(snakeMaxCombo, snakeCombo);

    int gained = (isBonus ? 30 : 10) + (snakeCombo - 1) * (isBonus ? 10 : 5);
    snakeScore += gained;
    if (isBonus) snakeBonus++; else snakeApples++;

    if (snakeScore > highScore) {
        highScore = snakeScore;
        newHighScore = true;
        SaveHighScore();
    }

    snakeScorePulse = 1.f;
    hudFlash = max(hudFlash, isBonus ? 1.f : 0.35f);
    shakeIntensity = max(shakeIntensity, isBonus ? 5.5f : 2.2f);

    string label = "+" + to_string(gained) + (snakeCombo >= 2 ? " x" + to_string(snakeCombo) : "");
    EmitPopup(eatX, eatY - 14.f, label, isBonus ? Color{255, 224, 92, 255} : Color{240, 255, 232, 255}, isBonus ? 24 : 20);

    if (isBonus) evAteBonus = true; else evAteNormal = true;
    evAteCombo = snakeCombo;
}

void StepSimulation() {
    if (!snakeAlive) return;

    if (snakeQueueCount > 0) {
        int next = snakeQueue[0];
        for (int i = 1; i < snakeQueueCount; i++) snakeQueue[i - 1] = snakeQueue[i];
        snakeQueueCount--;
        if (next != OppositeDir(snakeDir)) snakeDir = next;
    }

    copy(snakeX, snakeX + snakeLen, snakePrevX);
    copy(snakeY, snakeY + snakeLen, snakePrevY);

    int dx = 0, dy = 0;
    DirToDelta(snakeDir, dx, dy);
    int nx = snakeX[0] + dx, ny = snakeY[0] + dy;
    bool eating = foodActive && foodX == nx && foodY == ny;

    int obsIdx = FindObstacleAt(nx, ny);
    bool hitWall = (nx < 0 || nx >= BOARD_WIDTH || ny < 0 || ny >= BOARD_HEIGHT);
    if (hitWall || obsIdx >= 0 || IsSnakeBodyAt(nx, ny, false, !eating)) {
        if (obsIdx >= 0) snakeCrashedObs = obsIdx;
        snakeAlive = false;
        snakeDeathAngle = atan2f(static_cast<float>(dy), static_cast<float>(dx));
        float wx = 0.f, wy = 0.f;
        GridToWorldCenter(snakeX[0], snakeY[0], wx, wy);
        SpawnBurst(wx, wy, 2);
        EndRound();
        return;
    }

    int oldTailX = snakeX[snakeLen - 1], oldTailY = snakeY[snakeLen - 1];
    for (int i = snakeLen - 1; i > 0; i--) { snakeX[i] = snakeX[i - 1]; snakeY[i] = snakeY[i - 1]; }
    snakeX[0] = nx; snakeY[0] = ny;

    if (eating) {
        ApplyFoodEaten(nx, ny, oldTailX, oldTailY);
        SpawnFood(true);
    } else if (foodActive && foodType == FOOD_BONUS && --foodStepsLeft <= 0) {
        SpawnFood(false);
    }
}

// High score file I/O & queries
void LoadHighScore() {
    ifstream file("highscore.txt");
    int val = 0;
    if (file.is_open() && (file >> val) && val >= 0) highScore = val;
}

void SaveHighScore() {
    ofstream file("highscore.txt", ios::trunc);
    if (file.is_open()) file << highScore;
}

int FindObstacleAt(int x, int y) {
    for (int i = 0; i < activeObsCount; i++) {
        if (obsX[i] == x && obsY[i] == y) return i;
    }
    return -1;
}

bool IsObstacleAt(int x, int y) { return FindObstacleAt(x, y) >= 0; }

bool IsSnakeBodyAt(int x, int y, bool includeHead, bool excludeTailTip) {
    int start = includeHead ? 0 : 1;
    int end = excludeTailTip ? snakeLen - 1 : snakeLen;
    for (int i = start; i < end; i++) {
        if (snakeX[i] == x && snakeY[i] == y) return true;
    }
    return false;
}

bool HasActiveBonusFood() { return foodActive && foodType == FOOD_BONUS && foodStepsLeft > 0; }

// Public lifecycle, input, and main update
void InitGameState() {
    LoadHighScore();
    for (int i = 0; i < MAX_FIREFLIES; i++) {
        flyX[i] = RandRange(static_cast<float>(ARENA_PAD), static_cast<float>(WINDOW_WIDTH - ARENA_PAD));
        flyY[i] = RandRange(static_cast<float>(HUD_HEIGHT + ARENA_PAD), static_cast<float>(WINDOW_HEIGHT - ARENA_PAD));
        flyVX[i] = RandRange(-12.f, 12.f); flyVY[i] = RandRange(-9.f, 9.f);
        flyPhase[i] = RandRange(0.f, TWO_PI); flySpeed[i] = RandRange(0.9f, 2.2f);
        flySize[i] = RandRange(1.8f, 3.4f);
    }
    gameScreen = SCREEN_MENU;
}

void StartNewRound() {
    gameOver = newHighScore = false;
    speedDelayMs = GetDifficultyDelayMs(selectedDiff);
    stepTimer = 0.0; moveProgress = 1.f;
    hitStopTimer = deathTimer = hudFlash = shakeIntensity = shakeOffsetX = shakeOffsetY = 0.f;

    snakeAlive = snakeBlinkClosing = true;
    snakeName = (strlen(nameBuffer) > 0) ? nameBuffer : "Player 1";
    snakeSkin = selectedSkin;
    snakeScore = snakeApples = snakeBonus = snakeCombo = snakeMaxCombo = snakeQueueCount = 0;
    snakeLen = 4; snakeDir = DIR_RIGHT; snakeCrashedObs = -1;
    snakeComboTimer = snakeScorePulse = snakeTongueExtend = snakeTongueWave = snakeBlinkAmount = snakeMouthOpen = snakeDeathAngle = 0.f;
    snakeTongueTimer = RandRange(0.8f, 2.2f);
    snakeBlinkTimer = RandRange(2.0f, 4.5f);

    for (int i = 0; i < snakeLen; i++) {
        snakeX[i] = snakePrevX[i] = (BOARD_WIDTH / 2) - i;
        snakeY[i] = snakePrevY[i] = BOARD_HEIGHT / 2;
    }

    fill_n(bulgeActive, MAX_BULGES, false);
    fill_n(partActive, MAX_PARTICLES, false);
    fill_n(popupActive, MAX_POPUPS, false);
    fill_n(waveActive, MAX_SHOCKWAVES, false);
    foodActive = false;

    InitObstacles();
    SpawnFood(false);
    gameScreen = SCREEN_PLAYING;
}

void HandleGameplayInput() {
    if (IsKeyPressed(KEY_W) || IsKeyPressed(KEY_UP))    QueueDirection(DIR_UP);
    if (IsKeyPressed(KEY_S) || IsKeyPressed(KEY_DOWN))  QueueDirection(DIR_DOWN);
    if (IsKeyPressed(KEY_A) || IsKeyPressed(KEY_LEFT))  QueueDirection(DIR_LEFT);
    if (IsKeyPressed(KEY_D) || IsKeyPressed(KEY_RIGHT)) QueueDirection(DIR_RIGHT);
    if (IsKeyPressed(KEY_P) || IsKeyPressed(KEY_SPACE)) gameScreen = SCREEN_PAUSED;
    if (IsKeyPressed(KEY_X)) EndRound();
}

void UpdateGame(float dt) {
    evAteNormal = evAteBonus = evCrashed = evBonusSpawned = false;
    evAteCombo = 1;
    totalTime += dt;

    if (gameScreen == SCREEN_MENU) { UpdateFireflies(dt); return; }
    if (gameScreen == SCREEN_PAUSED) {
        if (IsKeyPressed(KEY_P) || IsKeyPressed(KEY_SPACE)) gameScreen = SCREEN_PLAYING;
        return;
    }
    if (hitStopTimer > 0.f) { hitStopTimer -= dt; UpdateVisualFX(dt * 0.25f); return; }

    UpdateVisualFX(dt);
    if (gameScreen == SCREEN_GAMEOVER) { deathTimer += dt; UpdateSnakeAnimations(dt); return; }

    HandleGameplayInput();
    if (gameScreen != SCREEN_PLAYING) return;

    if (snakeComboTimer > 0.f && (snakeComboTimer -= dt) <= 0.f) snakeComboTimer = 0.f, snakeCombo = 0;

    double stepDuration = speedDelayMs / 1000.0;
    stepTimer += dt;
    while (stepTimer >= stepDuration) {
        stepTimer -= stepDuration;
        StepSimulation();
        if (gameOver) break;
    }

    moveProgress = static_cast<float>(max(0.0, min(stepTimer / stepDuration, 1.0)));
    if (!gameOver) slitherPhase += dt * (1000.f / speedDelayMs) * 0.58f;
    UpdateSnakeAnimations(dt);
}
