#include "game_logic.h"

#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>

// ============================================================================
// 1. Simple Math Helpers (easy alternatives to std::min / std::max / clamp)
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

// ============================================================================
// 2. Random Number Helpers
// ============================================================================

static float RandRange(float minVal, float maxVal) {
    float t = (float)rand() / (float)RAND_MAX;
    return minVal + t * (maxVal - minVal);
}

static int RandInt(int minVal, int maxVal) {
    if (maxVal <= minVal) return minVal;
    return minVal + (rand() % (maxVal - minVal + 1));
}

// ============================================================================
// 3. Coordinate and Direction Helpers
// ============================================================================

Vector2 GridToWorldCenter(int gx, int gy) {
    Vector2 center;
    center.x = (float)(ARENA_PAD + gx * CELL_SIZE + CELL_SIZE * 0.5f);
    center.y = (float)(HUD_HEIGHT + ARENA_PAD + gy * CELL_SIZE + CELL_SIZE * 0.5f);
    return center;
}

Vector2 DirToVec(Direction d) {
    switch (d) {
        case DIR_LEFT:  return {-1.f, 0.f};
        case DIR_RIGHT: return {1.f, 0.f};
        case DIR_UP:    return {0.f, -1.f};
        case DIR_DOWN:  return {0.f, 1.f};
        default:        return {0.f, 0.f};
    }
}

Direction OppositeDir(Direction d) {
    switch (d) {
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

const char* GetDifficultyName(int difficulty) {
    switch (difficulty) {
        case 1: return "Easy";
        case 3: return "Hard";
        default: return "Normal";
    }
}

const char* GetSkinName(SnakeSkinId skin) {
    switch (skin) {
        case SKIN_GOLDEN_PYTHON: return "Golden Python";
        case SKIN_CRIMSON_CORAL: return "Crimson Coral";
        default: return "Emerald Viper";
    }
}

// ============================================================================
// 4. Visual Effect Emitters
// ============================================================================

static void ClearSoundEvents(GameState& state) {
    SoundEventFlags emptyFlags;
    state.soundEvents = emptyFlags;
}

static void EmitParticle(GameState& state,
                         Vector2 pos,
                         Vector2 vel,
                         float size,
                         float life,
                         Color color,
                         int shape,
                         float gravity,
                         float rotSpeed) {
    for (int i = 0; i < MAX_PARTICLES; i++) {
        if (!state.particles[i].active) {
            Particle& p = state.particles[i];
            p.active = true;
            p.pos = pos;
            p.vel = vel;
            p.size = size;
            p.life = life;
            p.maxLife = life;
            p.rotation = RandRange(0.f, 360.f);
            p.rotSpeed = rotSpeed;
            p.gravity = gravity;
            p.color = color;
            p.shape = shape;
            return;
        }
    }
}

static void EmitPopup(GameState& state, Vector2 pos, const std::string& text,
                      Color color, int fontSize) {
    for (int i = 0; i < MAX_POPUPS; i++) {
        if (!state.popups[i].active) {
            FloatingPopup& fp = state.popups[i];
            fp.active = true;
            fp.pos = pos;
            fp.vel = {RandRange(-10.f, 10.f), -52.f};
            fp.life = 1.05f;
            fp.maxLife = 1.05f;
            fp.fontSize = fontSize;
            fp.color = color;
            fp.text = text;
            return;
        }
    }
}

static void EmitShockwave(GameState& state, Vector2 pos, float maxRadius,
                          float life, Color color) {
    for (int i = 0; i < MAX_SHOCKWAVES; i++) {
        if (!state.shockwaves[i].active) {
            Shockwave& sw = state.shockwaves[i];
            sw.active = true;
            sw.pos = pos;
            sw.radius = 6.f;
            sw.maxRadius = maxRadius;
            sw.life = life;
            sw.maxLife = life;
            sw.color = color;
            return;
        }
    }
}

static void EmitBulge(SnakeEntity& snake, float strength) {
    for (int i = 0; i < MAX_BULGES; i++) {
        if (!snake.bulges[i].active) {
            snake.bulges[i].active = true;
            snake.bulges[i].progress = 0.25f;
            snake.bulges[i].strength = strength;
            return;
        }
    }
    // If all slots are busy, reuse the first slot
    snake.bulges[0].active = true;
    snake.bulges[0].progress = 0.25f;
    snake.bulges[0].strength = strength;
}

static void SpawnBonusEatBurst(GameState& state, Vector2 center) {
    EmitShockwave(state, center, 86.f, 0.55f, Color{255, 224, 102, 255});
    EmitShockwave(state, center, 52.f, 0.35f, Color{255, 250, 200, 255});

    for (int i = 0; i < 28; i++) {
        float angle = RandRange(0.f, 2.f * 3.14159265f);
        float spd = RandRange(55.f, 195.f);

        Color c;
        if (i % 3 == 0) {
            c = Color{255, 245, 175, 255};
        } else if (i % 3 == 1) {
            c = Color{255, 196, 48, 255};
        } else {
            c = Color{255, 145, 25, 255};
        }

        int shape = 2;
        if (i % 2 == 0) {
            shape = 1;
        }

        Vector2 vel = {cosf(angle) * spd, sinf(angle) * spd};
        EmitParticle(state, center, vel, RandRange(3.f, 6.5f),
                     RandRange(0.45f, 0.95f), c, shape, 130.f, RandRange(-280.f, 280.f));
    }
}

static void SpawnNormalEatBurst(GameState& state, Vector2 center) {
    EmitShockwave(state, center, 44.f, 0.32f, Color{255, 130, 105, 220});

    for (int i = 0; i < 18; i++) {
        float angle = RandRange(0.f, 2.f * 3.14159265f);
        float spd = RandRange(40.f, 150.f);

        Color c;
        if (i % 4 == 0) {
            c = Color{95, 195, 75, 255};
        } else if (i % 3 == 0) {
            c = Color{255, 180, 150, 255};
        } else {
            c = Color{230, 62, 52, 255};
        }

        int shape = 0;
        if (i % 4 == 0) {
            shape = 1;
        }

        Vector2 vel = {cosf(angle) * spd, sinf(angle) * spd};
        EmitParticle(state, center, vel, RandRange(2.5f, 5.5f),
                     RandRange(0.32f, 0.72f), c, shape, 185.f, RandRange(-240.f, 240.f));
    }
}

static void SpawnEatBurst(GameState& state, Vector2 center, bool isBonus) {
    if (isBonus) {
        SpawnBonusEatBurst(state, center);
    } else {
        SpawnNormalEatBurst(state, center);
    }
}

static void SpawnCrashBurst(GameState& state, Vector2 center) {
    EmitShockwave(state, center, 78.f, 0.5f, Color{255, 110, 75, 255});

    for (int i = 0; i < 34; i++) {
        float angle = RandRange(0.f, 2.f * 3.14159265f);
        float spd = RandRange(45.f, 210.f);

        Color c;
        if (i % 4 == 0) {
            c = Color{255, 215, 130, 255};
        } else if (i % 3 == 0) {
            c = Color{180, 175, 160, 255};
        } else {
            c = Color{115, 170, 95, 255};
        }

        int shape = 0;
        if (i % 2 == 0) {
            shape = 1;
        }

        Vector2 vel = {cosf(angle) * spd, sinf(angle) * spd};
        EmitParticle(state, center, vel, RandRange(3.f, 7.f),
                     RandRange(0.45f, 1.05f), c, shape, 210.f, RandRange(-320.f, 320.f));
    }
}

static void SpawnFoodDust(GameState& state, Vector2 center, bool isBonus) {
    Color col = Color{160, 230, 125, 255};
    if (isBonus) {
        col = Color{255, 225, 120, 255};
    }

    for (int i = 0; i < 8; i++) {
        float angle = (float)i * (2.f * 3.14159265f / 8.f) + RandRange(-0.2f, 0.2f);
        float spd = RandRange(24.f, 52.f);
        Vector2 vel = {cosf(angle) * spd, sinf(angle) * spd};
        EmitParticle(state, center, vel, RandRange(2.f, 3.8f),
                     RandRange(0.28f, 0.52f), col, 0, -10.f, 0.f);
    }
}

// ============================================================================
// 5. Board Setup Helpers (Fireflies, Rocks, Food)
// ============================================================================

static void InitFireflies(GameState& state) {
    for (int i = 0; i < MAX_FIREFLIES; i++) {
        Firefly& f = state.fireflies[i];
        f.pos.x = RandRange((float)ARENA_PAD, (float)(WINDOW_WIDTH - ARENA_PAD));
        f.pos.y = RandRange((float)(HUD_HEIGHT + ARENA_PAD), (float)(WINDOW_HEIGHT - ARENA_PAD));
        f.baseVel.x = RandRange(-12.f, 12.f);
        f.baseVel.y = RandRange(-9.f, 9.f);
        f.phase = RandRange(0.f, 6.28318f);
        f.speed = RandRange(0.9f, 2.2f);
        f.size = RandRange(1.8f, 3.4f);
    }
}

static bool IsNearSpawnArea(const GameState& state, int ox, int oy) {
    int cx = BOARD_WIDTH / 2;
    int cy = BOARD_HEIGHT / 2;

    if (state.mode == MODE_VERSUS) {
        return (AbsInt(oy - cy) <= 1 && ox >= 1 && ox <= BOARD_WIDTH - 2);
    }
    return (AbsInt(oy - cy) <= 1 && ox >= cx - 6 && ox <= cx + 6);
}

static void InitObstacles(GameState& state) {
    int requested = state.obsCount;
    if (state.isDemoMode) {
        requested = 4;
    }
    state.activeObsCount = ClampInt(requested, 0, MAX_OBSTACLES);

    for (int i = 0; i < state.activeObsCount; i++) {
        int guards = 0;
        while (guards < 600) {
            guards++;
            int ox = 2 + (rand() % (BOARD_WIDTH - 4));
            int oy = 2 + (rand() % (BOARD_HEIGHT - 4));

            bool nearSpawn = IsNearSpawnArea(state, ox, oy);
            bool duplicate = false;
            bool tooClose = false;

            for (int j = 0; j < i; j++) {
                if (state.obstacles[j].x == ox && state.obstacles[j].y == oy) {
                    duplicate = true;
                    break;
                }
                if (AbsInt(state.obstacles[j].x - ox) <= 1 &&
                    AbsInt(state.obstacles[j].y - oy) <= 1) {
                    tooClose = true;
                }
            }

            if (!nearSpawn && !duplicate && (!tooClose || guards > 250)) {
                state.obstacles[i].x = ox;
                state.obstacles[i].y = oy;
                break;
            }
        }
    }
}

static bool IsDuplicateFoodPosition(const GameState& state, int skipSlot, int x, int y) {
    for (int k = 0; k < MAX_FOODS; k++) {
        if (k != skipSlot && state.foods[k].active &&
            state.foods[k].pos.x == x && state.foods[k].pos.y == y) {
            return true;
        }
    }
    return false;
}

static bool HasOtherBonusFood(const GameState& state, int skipSlot) {
    for (int k = 0; k < MAX_FOODS; k++) {
        if (k != skipSlot && state.foods[k].active && state.foods[k].type == FOOD_BONUS) {
            return true;
        }
    }
    return false;
}

static void SpawnFoodInSlot(GameState& state, int slot, bool allowBonus) {
    if (slot < 0 || slot >= MAX_FOODS) return;

    int attempts = 0;
    while (attempts < 2000) {
        attempts++;
        int fx = rand() % BOARD_WIDTH;
        int fy = rand() % BOARD_HEIGHT;

        if (IsAnySnakeAt(state, fx, fy) || IsObstacleAt(state, fx, fy)) {
            continue;
        }
        if (IsDuplicateFoodPosition(state, slot, fx, fy)) {
            continue;
        }

        FoodItem& food = state.foods[slot];
        food.active = true;
        food.pos.x = fx;
        food.pos.y = fy;
        food.spawnAnim = 0.f;

        bool alreadyHasBonus = HasOtherBonusFood(state, slot);
        if (allowBonus && !alreadyHasBonus && !state.isDemoMode && (rand() % 5 == 0)) {
            food.type = FOOD_BONUS;
            food.bonusStepsTotal = 45;
            food.bonusStepsLeft = 45;
            state.soundEvents.bonusSpawned = true;
            SpawnFoodDust(state, GridToWorldCenter(fx, fy), true);
        } else {
            food.type = FOOD_NORMAL;
            food.bonusStepsLeft = -1;
            SpawnFoodDust(state, GridToWorldCenter(fx, fy), false);
        }
        return;
    }
}

// ============================================================================
// 6. Input Queue and Simple AI (used on the Menu background demo)
// ============================================================================

static void QueueDirection(SnakeEntity& snake, Direction newDir) {
    if (newDir == DIR_NONE || !snake.active || !snake.alive) return;

    Direction lastDir = snake.dir;
    if (snake.inputQueueCount > 0) {
        lastDir = snake.inputQueue[snake.inputQueueCount - 1];
    }

    // Ignore same direction or instant 180-degree reversal
    if (newDir == lastDir || newDir == OppositeDir(lastDir)) return;

    if (snake.inputQueueCount < MAX_INPUT_QUEUE) {
        snake.inputQueue[snake.inputQueueCount] = newDir;
        snake.inputQueueCount++;
    } else {
        snake.inputQueue[MAX_INPUT_QUEUE - 1] = newDir;
    }
}

static bool IsSafeCellForAI(const GameState& state, int x, int y) {
    if (x < 0 || x >= BOARD_WIDTH || y < 0 || y >= BOARD_HEIGHT) return false;
    if (IsObstacleAt(state, x, y)) return false;

    for (int i = 0; i < MAX_PLAYERS; i++) {
        if (!state.snakes[i].active || !state.snakes[i].alive) continue;
        if (IsSnakeBodyAt(state, i, x, y, true, true)) return false;
    }
    return true;
}

static int CountOpenNeighbors(const GameState& state, int x, int y) {
    int count = 0;
    const int dx[4] = {1, -1, 0, 0};
    const int dy[4] = {0, 0, 1, -1};

    for (int i = 0; i < 4; i++) {
        if (IsSafeCellForAI(state, x + dx[i], y + dy[i])) {
            count++;
        }
    }
    return count;
}

static GridPos FindNearestFood(const GameState& state, GridPos from) {
    GridPos best = {BOARD_WIDTH / 2, BOARD_HEIGHT / 2};
    int bestDist = 100000;

    for (int i = 0; i < MAX_FOODS; i++) {
        if (!state.foods[i].active) continue;
        int d = AbsInt(state.foods[i].pos.x - from.x) + AbsInt(state.foods[i].pos.y - from.y);
        if (d < bestDist) {
            bestDist = d;
            best = state.foods[i].pos;
        }
    }
    return best;
}

static void ChooseDemoDirection(GameState& state, SnakeEntity& snake) {
    if (!snake.active || !snake.alive) return;

    GridPos target = FindNearestFood(state, snake.segments[0]);
    const Direction candidates[4] = {DIR_UP, DIR_DOWN, DIR_LEFT, DIR_RIGHT};
    Direction bestDir = snake.dir;
    int bestScore = -100000;

    for (int i = 0; i < 4; i++) {
        Direction d = candidates[i];
        if (d == OppositeDir(snake.dir)) continue;

        Vector2 v = DirToVec(d);
        int nx = snake.segments[0].x + (int)v.x;
        int ny = snake.segments[0].y + (int)v.y;
        if (!IsSafeCellForAI(state, nx, ny)) continue;

        int distToFood = AbsInt(nx - target.x) + AbsInt(ny - target.y);
        int freedom = CountOpenNeighbors(state, nx, ny);
        int straightBonus = 0;
        if (d == snake.dir) {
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

    snake.inputQueueCount = 0;
    QueueDirection(snake, bestDir);
}

// ============================================================================
// 7. Visual Effect Update Helpers
// ============================================================================

static void UpdateParticles(GameState& state, float dt) {
    for (int i = 0; i < MAX_PARTICLES; i++) {
        Particle& p = state.particles[i];
        if (!p.active) continue;

        p.life -= dt;
        if (p.life <= 0.f) {
            p.active = false;
            continue;
        }

        p.vel.y += p.gravity * dt;
        p.vel.x *= (1.f - 1.5f * dt);
        p.pos.x += p.vel.x * dt;
        p.pos.y += p.vel.y * dt;
        p.rotation += p.rotSpeed * dt;
    }
}

static void UpdatePopups(GameState& state, float dt) {
    for (int i = 0; i < MAX_POPUPS; i++) {
        FloatingPopup& fp = state.popups[i];
        if (!fp.active) continue;

        fp.life -= dt;
        if (fp.life <= 0.f) {
            fp.active = false;
            continue;
        }

        fp.vel.y *= (1.f - 1.6f * dt);
        fp.pos.x += fp.vel.x * dt;
        fp.pos.y += fp.vel.y * dt;
    }
}

static void UpdateShockwaves(GameState& state, float dt) {
    for (int i = 0; i < MAX_SHOCKWAVES; i++) {
        Shockwave& sw = state.shockwaves[i];
        if (!sw.active) continue;

        sw.life -= dt;
        if (sw.life <= 0.f) {
            sw.active = false;
            continue;
        }

        float t = 1.f - (sw.life / sw.maxLife);
        float eased = 1.f - (1.f - t) * (1.f - t);
        sw.radius = 6.f + (sw.maxRadius - 6.f) * eased;
    }
}

static void UpdateFireflies(GameState& state, float dt) {
    for (int i = 0; i < MAX_FIREFLIES; i++) {
        Firefly& f = state.fireflies[i];
        f.phase += dt * f.speed;
        f.pos.x += (f.baseVel.x + sinf(f.phase * 1.1f) * 14.f) * dt;
        f.pos.y += (f.baseVel.y + cosf(f.phase * 0.85f) * 12.f) * dt;

        // Wrap around the arena edges
        if (f.pos.x < ARENA_PAD - 8.f) {
            f.pos.x = (float)(WINDOW_WIDTH - ARENA_PAD + 8.f);
        }
        if (f.pos.x > WINDOW_WIDTH - ARENA_PAD + 8.f) {
            f.pos.x = (float)(ARENA_PAD - 8.f);
        }
        if (f.pos.y < HUD_HEIGHT + ARENA_PAD - 8.f) {
            f.pos.y = (float)(WINDOW_HEIGHT - ARENA_PAD + 8.f);
        }
        if (f.pos.y > WINDOW_HEIGHT - ARENA_PAD + 8.f) {
            f.pos.y = (float)(HUD_HEIGHT + ARENA_PAD - 8.f);
        }
    }
}

static void UpdateScreenShake(GameState& state, float dt) {
    if (state.shakeIntensity > 0.f) {
        state.shakeIntensity = MaxFloat(0.f, state.shakeIntensity - dt * 28.f);
        state.shakeOffset.x = RandRange(-state.shakeIntensity, state.shakeIntensity);
        state.shakeOffset.y = RandRange(-state.shakeIntensity, state.shakeIntensity);
    } else {
        state.shakeOffset = {0.f, 0.f};
    }
}

static void UpdateFoodAnimations(GameState& state, float dt) {
    if (state.hudFlash > 0.f) {
        state.hudFlash = MaxFloat(0.f, state.hudFlash - dt * 3.0f);
    }

    for (int i = 0; i < MAX_FOODS; i++) {
        if (state.foods[i].active && state.foods[i].spawnAnim < 1.f) {
            state.foods[i].spawnAnim = MinFloat(1.f, state.foods[i].spawnAnim + dt * 4.2f);
        }
    }
}

static void UpdateVisualFX(GameState& state, float dt) {
    UpdateParticles(state, dt);
    UpdatePopups(state, dt);
    UpdateShockwaves(state, dt);
    UpdateFireflies(state, dt);
    UpdateScreenShake(state, dt);
    UpdateFoodAnimations(state, dt);
}

// ============================================================================
// 8. Snake Idle Animation Helpers (Mouth, Tongue, Blink, Digestion Bulge)
// ============================================================================

static void UpdateMouthAnimation(const GameState& state, SnakeEntity& snake,
                                 float dt, bool facingFood, bool aligned, int manhattan) {
    float targetMouth = 0.f;
    if (snake.alive && !state.gameOver && facingFood && aligned && manhattan <= 2) {
        if (manhattan == 1) {
            targetMouth = 1.f;
        } else {
            targetMouth = 0.45f;
        }
    }
    snake.mouthOpen += (targetMouth - snake.mouthOpen) * MinFloat(1.f, dt * 16.f);
}

static void UpdateTongueAnimation(const GameState& state, SnakeEntity& snake,
                                  float dt, int manhattan) {
    if (!snake.alive || state.gameOver) {
        snake.tongueExtend = 0.f;
        return;
    }

    snake.tongueTimer -= dt;
    if (snake.tongueTimer <= 0.f) {
        if (manhattan <= 4) {
            snake.tongueTimer = RandRange(0.65f, 1.35f);
        } else {
            snake.tongueTimer = RandRange(1.8f, 3.8f);
        }
        snake.tongueExtend = 0.001f;
        snake.tongueWave = 0.f;
    }

    if (snake.tongueExtend <= 0.f) return;

    snake.tongueWave += dt * 4.2f;
    if (snake.tongueWave >= 1.f) {
        snake.tongueExtend = 0.f;
        snake.tongueWave = 0.f;
    } else {
        float p = snake.tongueWave;
        if (p < 0.2f) {
            snake.tongueExtend = p / 0.2f;
        } else if (p < 0.8f) {
            snake.tongueExtend = 0.85f + 0.15f * sinf((p - 0.2f) * 35.f);
        } else {
            snake.tongueExtend = (1.f - p) / 0.2f;
        }
    }
}

static void UpdateBlinkAnimation(SnakeEntity& snake, float dt) {
    snake.blinkTimer -= dt;
    if (snake.blinkTimer <= 0.f && snake.blinkAmount <= 0.f) {
        snake.blinkTimer = RandRange(2.4f, 5.2f);
        snake.blinkAmount = 0.001f;
        snake.blinkClosing = true;
    }

    if (snake.blinkAmount <= 0.f) return;

    if (snake.blinkClosing) {
        snake.blinkAmount += dt * 11.f;
        if (snake.blinkAmount >= 1.f) {
            snake.blinkAmount = 1.f;
            snake.blinkClosing = false;
        }
    } else {
        snake.blinkAmount -= dt * 9.f;
        if (snake.blinkAmount <= 0.f) {
            snake.blinkAmount = 0.f;
            snake.blinkClosing = true;
        }
    }
}

static void UpdateBulges(const GameState& state, SnakeEntity& snake, float dt) {
    float bulgeSpeed = 0.f;
    if (snake.alive && !state.gameOver) {
        bulgeSpeed = (1000.f / (float)state.speedDelayMs) * 0.48f;
    }

    for (int i = 0; i < MAX_BULGES; i++) {
        if (!snake.bulges[i].active) continue;
        snake.bulges[i].progress += dt * bulgeSpeed;
        if (snake.bulges[i].progress > (float)snake.length + 1.5f) {
            snake.bulges[i].active = false;
        }
    }
}

static void UpdateSnakeAnimations(GameState& state, SnakeEntity& snake, float dt) {
    if (!snake.active) return;

    if (snake.scorePulse > 0.f) {
        snake.scorePulse = MaxFloat(0.f, snake.scorePulse - dt * 4.5f);
    }

    GridPos nearFood = FindNearestFood(state, snake.segments[0]);
    int dx = nearFood.x - snake.segments[0].x;
    int dy = nearFood.y - snake.segments[0].y;
    int manhattan = AbsInt(dx) + AbsInt(dy);

    Vector2 fv = DirToVec(snake.dir);
    bool facingFood = (dx * (int)fv.x + dy * (int)fv.y) > 0;
    bool aligned = (fv.x != 0.f && dy == 0) || (fv.y != 0.f && dx == 0);

    UpdateMouthAnimation(state, snake, dt, facingFood, aligned, manhattan);
    UpdateTongueAnimation(state, snake, dt, manhattan);
    UpdateBlinkAnimation(snake, dt);
    UpdateBulges(state, snake, dt);
}

// ============================================================================
// 9. Snake Setup and Match Ending
// ============================================================================

static void FinalizeMatch(GameState& state, int winnerIdx, const std::string& reason) {
    state.gameOver = true;
    state.winnerIndex = winnerIdx;
    state.winReason = reason;
    state.hitStopTimer = 0.09f;
    state.shakeIntensity = 12.f;
    state.screen = SCREEN_GAMEOVER;

    if (state.mode == MODE_VERSUS) {
        if (winnerIdx >= 0 && winnerIdx < MAX_PLAYERS) {
            state.winCounts[winnerIdx]++;
            state.soundEvents.matchWon = true;
        } else {
            state.soundEvents.crashed = true;
        }
    } else {
        state.soundEvents.crashed = true;
    }
}

static void InitSnakeEntity(SnakeEntity& s,
                            int id,
                            bool active,
                            const std::string& name,
                            SnakeSkinId skin,
                            int startX,
                            int startY,
                            Direction startDir,
                            int len) {
    s.active = active;
    s.alive = active;
    s.id = id;
    s.name = name;
    s.skinId = skin;
    s.score = 0;
    s.applesEaten = 0;
    s.bonusEaten = 0;
    s.comboCount = 0;
    s.maxCombo = 0;
    s.comboTimer = 0.f;
    s.scorePulse = 0.f;
    s.length = len;
    s.prevLength = len;
    s.dir = startDir;
    s.inputQueueCount = 0;
    s.tongueTimer = RandRange(0.8f, 2.2f);
    s.tongueExtend = 0.f;
    s.tongueWave = 0.f;
    s.blinkTimer = RandRange(2.0f, 4.5f);
    s.blinkAmount = 0.f;
    s.blinkClosing = true;
    s.mouthOpen = 0.f;
    s.deathCauseAngle = 0.f;
    s.crashedIntoWall = false;
    s.crashedObsIndex = -1;

    Vector2 back = DirToVec(OppositeDir(startDir));
    for (int i = 0; i < len; i++) {
        GridPos p = {startX + (int)back.x * i, startY + (int)back.y * i};
        s.segments[i] = p;
        s.prevSegments[i] = p;
    }

    for (int i = 0; i < MAX_BULGES; i++) {
        s.bulges[i].active = false;
    }
}

// ============================================================================
// 10. Core Simulation Step (broken into clear single-purpose functions)
// ============================================================================

static void SavePreviousSnakePositions(SnakeEntity& s) {
    s.prevLength = s.length;
    for (int i = 0; i < s.length; i++) {
        s.prevSegments[i] = s.segments[i];
    }
}

static void ApplyNextDirection(GameState& state, SnakeEntity& s) {
    if (state.isDemoMode) {
        ChooseDemoDirection(state, s);
    }

    if (s.inputQueueCount > 0) {
        Direction next = s.inputQueue[0];
        for (int i = 1; i < s.inputQueueCount; i++) {
            s.inputQueue[i - 1] = s.inputQueue[i];
        }
        s.inputQueueCount--;

        if (next != OppositeDir(s.dir)) {
            s.dir = next;
        }
    }
}

static void ComputeNextHeadsAndFood(const GameState& state, int pCount,
                                    GridPos newHead[], int foodHit[]) {
    for (int p = 0; p < pCount; p++) {
        const SnakeEntity& s = state.snakes[p];
        Vector2 fv = DirToVec(s.dir);
        newHead[p].x = s.segments[0].x + (int)fv.x;
        newHead[p].y = s.segments[0].y + (int)fv.y;
        foodHit[p] = FindFoodAt(state, newHead[p].x, newHead[p].y);
    }
}

static void CheckHeadOnCollision(const GameState& state, int pCount,
                                 const GridPos newHead[],
                                 bool crashed[], std::string crashReason[]) {
    if (pCount != 2 || !state.snakes[0].alive || !state.snakes[1].alive) return;

    bool sameCell = (newHead[0].x == newHead[1].x && newHead[0].y == newHead[1].y);
    bool swapped = (newHead[0].x == state.snakes[1].segments[0].x &&
                    newHead[0].y == state.snakes[1].segments[0].y &&
                    newHead[1].x == state.snakes[0].segments[0].x &&
                    newHead[1].y == state.snakes[0].segments[0].y);

    if (sameCell || swapped) {
        crashed[0] = true;
        crashed[1] = true;
        crashReason[0] = "Head-on collision!";
        crashReason[1] = "Head-on collision!";
    }
}

static void CheckPlayerCollisions(GameState& state, int p, int pCount,
                                  const GridPos newHead[], const int foodHit[],
                                  bool crashed[], std::string crashReason[]) {
    SnakeEntity& s = state.snakes[p];
    if (!s.active || !s.alive || crashed[p]) return;

    int nx = newHead[p].x;
    int ny = newHead[p].y;
    int obsIdx = FindObstacleAt(state, nx, ny);
    bool eating = (foodHit[p] >= 0);

    if (nx < 0 || nx >= BOARD_WIDTH || ny < 0 || ny >= BOARD_HEIGHT) {
        crashed[p] = true;
        s.crashedIntoWall = true;
        crashReason[p] = s.name + " hit the wall!";
    } else if (obsIdx >= 0) {
        crashed[p] = true;
        s.crashedObsIndex = obsIdx;
        crashReason[p] = s.name + " hit a rock!";
    } else if (IsSnakeBodyAt(state, p, nx, ny, false, !eating)) {
        crashed[p] = true;
        crashReason[p] = s.name + " bit itself!";
    } else if (pCount == 2) {
        int other = 1 - p;
        bool otherEating = (foodHit[other] >= 0);
        if (IsSnakeBodyAt(state, other, nx, ny, true, !otherEating)) {
            crashed[p] = true;
            crashReason[p] = s.name + " crashed into " + state.snakes[other].name + "!";
        }
    }
}

static void HandleCrashOutcome(GameState& state, int pCount,
                               const bool crashed[], const std::string crashReason[]) {
    if (state.isDemoMode) {
        StartNewRound(state, true);
        return;
    }

    for (int p = 0; p < pCount; p++) {
        if (!crashed[p]) continue;
        SnakeEntity& s = state.snakes[p];
        Vector2 fv = DirToVec(s.dir);
        s.alive = false;
        s.deathCauseAngle = atan2f(fv.y, fv.x);
        SpawnCrashBurst(state, GridToWorldCenter(s.segments[0].x, s.segments[0].y));
    }

    if (state.mode == MODE_SOLO) {
        FinalizeMatch(state, -1, crashReason[0]);
        return;
    }

    if (crashed[0] && !crashed[1]) {
        FinalizeMatch(state, 1, crashReason[0]);
    } else if (crashed[1] && !crashed[0]) {
        FinalizeMatch(state, 0, crashReason[1]);
    } else {
        // Both crashed on the same step: higher score wins, otherwise draw
        if (state.snakes[0].score > state.snakes[1].score) {
            FinalizeMatch(state, 0, "Double crash - higher score wins!");
        } else if (state.snakes[1].score > state.snakes[0].score) {
            FinalizeMatch(state, 1, "Double crash - higher score wins!");
        } else {
            FinalizeMatch(state, -1, "Head-on crash - Draw!");
        }
    }
}

static void ApplyFoodEaten(GameState& state, SnakeEntity& s, int playerIdx,
                           int foodIdx, GridPos headPos, GridPos oldTail) {
    bool isBonus = (state.foods[foodIdx].type == FOOD_BONUS);

    // Grow snake by keeping its old tail position
    if (s.length < MAX_SNAKE_LEN - 1) {
        s.segments[s.length] = oldTail;
        s.prevSegments[s.length] = oldTail;
        s.length++;
    }

    Vector2 eatWorld = GridToWorldCenter(headPos.x, headPos.y);
    SpawnEatBurst(state, eatWorld, isBonus);
    if (isBonus) {
        EmitBulge(s, 1.45f);
    } else {
        EmitBulge(s, 1.05f);
    }

    // In menu demo mode, keep length capped and skip scoring
    if (state.isDemoMode) {
        if (s.length > 14) {
            s.length = 14;
        }
        return;
    }

    // Update combo counter
    if (s.comboTimer > 0.f) {
        s.comboCount++;
    } else {
        s.comboCount = 1;
    }
    s.comboTimer = state.comboMaxTime;
    if (s.comboCount > s.maxCombo) {
        s.maxCombo = s.comboCount;
    }

    // Calculate score gained
    int basePts = 10;
    int bonusPerCombo = 5;
    if (isBonus) {
        basePts = 30;
        bonusPerCombo = 10;
    }

    int comboPts = 0;
    if (s.comboCount > 1) {
        comboPts = (s.comboCount - 1) * bonusPerCombo;
    }
    int gained = basePts + comboPts;
    s.score += gained;

    if (isBonus) {
        s.bonusEaten++;
    } else {
        s.applesEaten++;
    }

    // Save high score immediately in Solo mode
    if (state.mode == MODE_SOLO && s.score > state.highScore) {
        state.highScore = s.score;
        state.newHighScore = true;
        SaveHighScore(state);
    }

    // Trigger HUD flash, shake, popup text, and sound flag
    s.scorePulse = 1.f;
    if (isBonus) {
        state.hudFlash = MaxFloat(state.hudFlash, 1.f);
        state.shakeIntensity = MaxFloat(state.shakeIntensity, 5.5f);
    } else {
        state.hudFlash = MaxFloat(state.hudFlash, 0.35f);
        state.shakeIntensity = MaxFloat(state.shakeIntensity, 2.2f);
    }

    std::string label = "+" + std::to_string(gained);
    if (s.comboCount >= 2) {
        label += " x" + std::to_string(s.comboCount);
    }

    Color popCol = Color{240, 255, 232, 255};
    if (isBonus) {
        popCol = Color{255, 224, 92, 255};
    } else if (state.mode == MODE_VERSUS && playerIdx == 1) {
        popCol = Color{255, 168, 152, 255};
    }

    int popSize = 20;
    if (isBonus) {
        popSize = 24;
    }
    EmitPopup(state, {eatWorld.x, eatWorld.y - 14.f}, label, popCol, popSize);

    if (isBonus) {
        state.soundEvents.ateBonus = true;
    } else {
        state.soundEvents.ateNormal = true;
    }
    if (s.comboCount > state.soundEvents.ateCombo) {
        state.soundEvents.ateCombo = s.comboCount;
    }
}

static void UpdateFoodTimersAndRespawn(GameState& state, const bool eatenSlots[]) {
    int activeFoods = 1;
    if (state.mode == MODE_VERSUS) {
        activeFoods = 2;
    }

    for (int f = 0; f < activeFoods; f++) {
        if (eatenSlots[f]) {
            SpawnFoodInSlot(state, f, !state.isDemoMode);
        } else if (state.foods[f].active && state.foods[f].type == FOOD_BONUS && !state.isDemoMode) {
            state.foods[f].bonusStepsLeft--;
            if (state.foods[f].bonusStepsLeft <= 0) {
                state.soundEvents.bonusExpired = true;
                SpawnFoodInSlot(state, f, false);
            }
        }
    }
}

static void StepSimulation(GameState& state) {
    int pCount = GetActivePlayerCount(state);

    // Step 1: Choose next directions and save previous positions for smooth drawing
    for (int p = 0; p < pCount; p++) {
        SnakeEntity& s = state.snakes[p];
        if (!s.active || !s.alive) continue;

        ApplyNextDirection(state, s);
        SavePreviousSnakePositions(s);
    }

    // Step 2: Calculate proposed head positions and food hits at the same time
    GridPos newHead[MAX_PLAYERS];
    int foodHit[MAX_PLAYERS] = {-1, -1};
    bool crashed[MAX_PLAYERS] = {false, false};
    std::string crashReason[MAX_PLAYERS];

    ComputeNextHeadsAndFood(state, pCount, newHead, foodHit);

    // Step 3: Check head-on collisions in 2-player mode
    CheckHeadOnCollision(state, pCount, newHead, crashed, crashReason);

    // Step 4: Check wall, rock, self, and rival body collisions
    for (int p = 0; p < pCount; p++) {
        CheckPlayerCollisions(state, p, pCount, newHead, foodHit, crashed, crashReason);
    }

    // Step 5: Stop and handle game over if any snake crashed
    if (crashed[0] || crashed[1]) {
        HandleCrashOutcome(state, pCount, crashed, crashReason);
        return;
    }

    // Step 6: Move surviving snakes forward and apply any food eaten
    bool eatenSlots[MAX_FOODS] = {false, false};
    for (int p = 0; p < pCount; p++) {
        SnakeEntity& s = state.snakes[p];
        GridPos oldTail = s.segments[s.length - 1];

        for (int i = s.length - 1; i > 0; i--) {
            s.segments[i] = s.segments[i - 1];
        }
        s.segments[0] = newHead[p];

        int fIdx = foodHit[p];
        if (fIdx >= 0 && state.foods[fIdx].active && !eatenSlots[fIdx]) {
            eatenSlots[fIdx] = true;
            ApplyFoodEaten(state, s, p, fIdx, newHead[p], oldTail);
        }
    }

    // Step 7: Respawn eaten food and count down golden bonus timers
    UpdateFoodTimersAndRespawn(state, eatenSlots);
}

// ============================================================================
// 11. Public Query Functions & High Score File I/O
// ============================================================================

int GetActivePlayerCount(const GameState& state) {
    if (state.mode == MODE_VERSUS) {
        return 2;
    }
    return 1;
}

void LoadHighScore(GameState& state) {
    std::ifstream file("highscore.txt");
    if (file.is_open()) {
        int val = 0;
        if (file >> val && val >= 0) {
            state.highScore = val;
        }
    }
}

void SaveHighScore(const GameState& state) {
    std::ofstream file("highscore.txt", std::ios::trunc);
    if (file.is_open()) {
        file << state.highScore;
    }
}

int FindObstacleAt(const GameState& state, int x, int y) {
    for (int i = 0; i < state.activeObsCount; i++) {
        if (state.obstacles[i].x == x && state.obstacles[i].y == y) {
            return i;
        }
    }
    return -1;
}

bool IsObstacleAt(const GameState& state, int x, int y) {
    return (FindObstacleAt(state, x, y) >= 0);
}

bool IsSnakeBodyAt(const GameState& state, int playerIdx, int x, int y,
                   bool includeHead, bool excludeTailTip) {
    if (playerIdx < 0 || playerIdx >= MAX_PLAYERS) return false;

    const SnakeEntity& s = state.snakes[playerIdx];
    if (!s.active) return false;

    int start = 1;
    if (includeHead) {
        start = 0;
    }

    int end = s.length;
    if (excludeTailTip) {
        end = s.length - 1;
    }

    for (int i = start; i < end; i++) {
        if (s.segments[i].x == x && s.segments[i].y == y) {
            return true;
        }
    }
    return false;
}

bool IsAnySnakeAt(const GameState& state, int x, int y) {
    for (int p = 0; p < MAX_PLAYERS; p++) {
        if (state.snakes[p].active && IsSnakeBodyAt(state, p, x, y, true, false)) {
            return true;
        }
    }
    return false;
}

int FindFoodAt(const GameState& state, int x, int y) {
    for (int i = 0; i < MAX_FOODS; i++) {
        if (state.foods[i].active && state.foods[i].pos.x == x && state.foods[i].pos.y == y) {
            return i;
        }
    }
    return -1;
}

int FindActiveBonusFood(const GameState& state) {
    for (int i = 0; i < MAX_FOODS; i++) {
        if (state.foods[i].active &&
            state.foods[i].type == FOOD_BONUS &&
            state.foods[i].bonusStepsLeft > 0) {
            return i;
        }
    }
    return -1;
}

// ============================================================================
// 12. Public Game Lifecycle, Input, and Main Update Functions
// ============================================================================

void InitGameState(GameState& state) {
    LoadHighScore(state);
    InitFireflies(state);
    StartNewRound(state, true);
    state.screen = SCREEN_MENU;
}

static void ResetEffectsAndFood(GameState& state) {
    for (int i = 0; i < MAX_PARTICLES; i++) state.particles[i].active = false;
    for (int i = 0; i < MAX_POPUPS; i++) state.popups[i].active = false;
    for (int i = 0; i < MAX_SHOCKWAVES; i++) state.shockwaves[i].active = false;
    for (int i = 0; i < MAX_FOODS; i++) state.foods[i].active = false;
}

static void SetupPlayersForRound(GameState& state, bool demoMode) {
    std::string p1Name = "Player 1";
    if (strlen(state.nameBuffers[0]) > 0) {
        p1Name = state.nameBuffers[0];
    }

    std::string p2Name = "Player 2";
    if (strlen(state.nameBuffers[1]) > 0) {
        p2Name = state.nameBuffers[1];
    }

    int cy = BOARD_HEIGHT / 2;
    if (state.mode == MODE_VERSUS) {
        int len = 4;
        if (demoMode) len = 7;
        InitSnakeEntity(state.snakes[0], 0, true, p1Name, state.selectedSkins[0], 6, cy, DIR_RIGHT, len);
        InitSnakeEntity(state.snakes[1], 1, true, p2Name, state.selectedSkins[1], BOARD_WIDTH - 7, cy, DIR_LEFT, len);
    } else {
        int len = 4;
        if (demoMode) len = 9;
        InitSnakeEntity(state.snakes[0], 0, true, p1Name, state.selectedSkins[0], BOARD_WIDTH / 2, cy, DIR_RIGHT, len);
        InitSnakeEntity(state.snakes[1], 1, false, p2Name, state.selectedSkins[1], BOARD_WIDTH - 7, cy, DIR_LEFT, 4);
    }
}

void StartNewRound(GameState& state, bool demoMode) {
    state.isDemoMode = demoMode;
    state.gameOver = false;
    state.newHighScore = false;
    state.winnerIndex = -1;
    state.winReason.clear();
    state.roundElapsed = 0.f;

    if (demoMode) {
        state.speedDelayMs = 125;
    } else {
        state.speedDelayMs = GetDifficultyDelayMs(state.selectedDiff);
    }

    state.stepTimer = 0.0;
    state.moveProgress = 1.f;
    state.hitStopTimer = 0.f;
    state.deathTimer = 0.f;
    state.hudFlash = 0.f;
    state.shakeIntensity = 0.f;
    state.shakeOffset = {0.f, 0.f};

    SetupPlayersForRound(state, demoMode);
    ResetEffectsAndFood(state);

    InitObstacles(state);
    SpawnFoodInSlot(state, 0, false);
    if (state.mode == MODE_VERSUS) {
        SpawnFoodInSlot(state, 1, false);
    }

    if (!demoMode) {
        state.screen = SCREEN_PLAYING;
    }
}

static void HandleSoloInput(GameState& state) {
    if (IsKeyPressed(KEY_W) || IsKeyPressed(KEY_UP))    QueueDirection(state.snakes[0], DIR_UP);
    if (IsKeyPressed(KEY_S) || IsKeyPressed(KEY_DOWN))  QueueDirection(state.snakes[0], DIR_DOWN);
    if (IsKeyPressed(KEY_A) || IsKeyPressed(KEY_LEFT))  QueueDirection(state.snakes[0], DIR_LEFT);
    if (IsKeyPressed(KEY_D) || IsKeyPressed(KEY_RIGHT)) QueueDirection(state.snakes[0], DIR_RIGHT);
}

static void HandleVersusInput(GameState& state) {
    // Player 1: WASD
    if (IsKeyPressed(KEY_W)) QueueDirection(state.snakes[0], DIR_UP);
    if (IsKeyPressed(KEY_S)) QueueDirection(state.snakes[0], DIR_DOWN);
    if (IsKeyPressed(KEY_A)) QueueDirection(state.snakes[0], DIR_LEFT);
    if (IsKeyPressed(KEY_D)) QueueDirection(state.snakes[0], DIR_RIGHT);

    // Player 2: Arrow Keys
    if (IsKeyPressed(KEY_UP))    QueueDirection(state.snakes[1], DIR_UP);
    if (IsKeyPressed(KEY_DOWN))  QueueDirection(state.snakes[1], DIR_DOWN);
    if (IsKeyPressed(KEY_LEFT))  QueueDirection(state.snakes[1], DIR_LEFT);
    if (IsKeyPressed(KEY_RIGHT)) QueueDirection(state.snakes[1], DIR_RIGHT);
}

static void HandleRoundShortcuts(GameState& state) {
    if (IsKeyPressed(KEY_P) || IsKeyPressed(KEY_SPACE)) {
        state.screen = SCREEN_PAUSED;
    }

    if (IsKeyPressed(KEY_X)) {
        if (state.mode == MODE_VERSUS) {
            int winner = -1;
            if (state.snakes[0].score > state.snakes[1].score) {
                winner = 0;
            } else if (state.snakes[1].score > state.snakes[0].score) {
                winner = 1;
            }
            FinalizeMatch(state, winner, "Round ended early");
        } else {
            FinalizeMatch(state, -1, "Round ended early");
        }
    }
}

void HandleGameplayInput(GameState& state) {
    if (state.mode == MODE_SOLO) {
        HandleSoloInput(state);
    } else {
        HandleVersusInput(state);
    }
    HandleRoundShortcuts(state);
}

static void UpdateComboTimers(GameState& state, float dt) {
    int pCount = GetActivePlayerCount(state);
    for (int p = 0; p < pCount; p++) {
        SnakeEntity& s = state.snakes[p];
        if (s.comboTimer > 0.f) {
            s.comboTimer -= dt;
            if (s.comboTimer <= 0.f) {
                s.comboTimer = 0.f;
                s.comboCount = 0;
            }
        }
    }
}

void UpdateGame(GameState& state, float dt) {
    ClearSoundEvents(state);
    state.totalTime += dt;

    // Paused screen waits for resume key
    if (state.screen == SCREEN_PAUSED) {
        if (IsKeyPressed(KEY_P) || IsKeyPressed(KEY_SPACE)) {
            state.screen = SCREEN_PLAYING;
        }
        return;
    }

    // Brief freeze frame on crash for visual impact
    if (state.hitStopTimer > 0.f) {
        state.hitStopTimer -= dt;
        UpdateVisualFX(state, dt * 0.25f);
        return;
    }

    UpdateVisualFX(state, dt);

    // Game over screen only animates particles and snake idle state
    if (state.screen == SCREEN_GAMEOVER) {
        state.deathTimer += dt;
        for (int p = 0; p < MAX_PLAYERS; p++) {
            UpdateSnakeAnimations(state, state.snakes[p], dt);
        }
        return;
    }

    if (state.screen == SCREEN_PLAYING) {
        state.roundElapsed += dt;
        HandleGameplayInput(state);
        if (state.screen != SCREEN_PLAYING) return;
        UpdateComboTimers(state, dt);
    }

    // Run fixed-time simulation steps
    double stepDuration = state.speedDelayMs / 1000.0;
    state.stepTimer += dt;
    while (state.stepTimer >= stepDuration) {
        state.stepTimer -= stepDuration;
        StepSimulation(state);
        if (state.gameOver) break;
    }

    state.moveProgress = (float)ClampDouble(state.stepTimer / stepDuration, 0.0, 1.0);

    float slitherRate = 0.f;
    if (!state.gameOver) {
        slitherRate = (1000.f / (float)state.speedDelayMs) * 0.58f;
    }
    state.slitherPhase += dt * slitherRate;

    for (int p = 0; p < MAX_PLAYERS; p++) {
        UpdateSnakeAnimations(state, state.snakes[p], dt);
    }
}
