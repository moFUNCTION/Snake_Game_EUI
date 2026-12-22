#include "game_logic.h"

#include <cmath>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <algorithm>

namespace {

float RandRange(float minVal, float maxVal) {
    float t = static_cast<float>(rand()) / static_cast<float>(RAND_MAX);
    return minVal + t * (maxVal - minVal);
}

int RandInt(int minVal, int maxVal) {
    if (maxVal <= minVal) return minVal;
    return minVal + (rand() % (maxVal - minVal + 1));
}

void ClearSoundEvents(GameState& state) {
    state.soundEvents = SoundEventFlags{};
}

void EmitParticle(GameState& state,
                  Vector2 pos,
                  Vector2 vel,
                  float size,
                  float life,
                  Color color,
                  int shape = 0,
                  float gravity = 0.f,
                  float rotSpeed = 0.f) {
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

void EmitPopup(GameState& state, Vector2 pos, const std::string& text, Color color, int fontSize = 20) {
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

void EmitShockwave(GameState& state, Vector2 pos, float maxRadius, float life, Color color) {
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

void EmitBulge(GameState& state, float strength) {
    for (int i = 0; i < MAX_BULGES; i++) {
        if (!state.bulges[i].active) {
            state.bulges[i].active = true;
            state.bulges[i].progress = 0.25f;
            state.bulges[i].strength = strength;
            return;
        }
    }
    // Overwrite oldest if full
    state.bulges[0].active = true;
    state.bulges[0].progress = 0.25f;
    state.bulges[0].strength = strength;
}

void SpawnEatBurst(GameState& state, Vector2 center, bool isBonus) {
    if (isBonus) {
        EmitShockwave(state, center, 86.f, 0.55f, Color{255, 224, 102, 255});
        EmitShockwave(state, center, 52.f, 0.35f, Color{255, 250, 200, 255});
        for (int i = 0; i < 28; i++) {
            float angle = RandRange(0.f, 2.f * 3.14159265f);
            float spd = RandRange(55.f, 195.f);
            Color c = (i % 3 == 0) ? Color{255, 245, 175, 255}
                    : (i % 3 == 1) ? Color{255, 196, 48, 255}
                                   : Color{255, 145, 25, 255};
            EmitParticle(state, center, {cosf(angle) * spd, sinf(angle) * spd},
                         RandRange(3.f, 6.5f), RandRange(0.45f, 0.95f),
                         c, (i % 2 == 0) ? 1 : 2, 130.f, RandRange(-280.f, 280.f));
        }
    } else {
        EmitShockwave(state, center, 44.f, 0.32f, Color{255, 130, 105, 220});
        for (int i = 0; i < 18; i++) {
            float angle = RandRange(0.f, 2.f * 3.14159265f);
            float spd = RandRange(40.f, 150.f);
            Color c = (i % 4 == 0) ? Color{95, 195, 75, 255}
                    : (i % 3 == 0) ? Color{255, 180, 150, 255}
                                   : Color{230, 62, 52, 255};
            EmitParticle(state, center, {cosf(angle) * spd, sinf(angle) * spd},
                         RandRange(2.5f, 5.5f), RandRange(0.32f, 0.72f),
                         c, (i % 4 == 0) ? 1 : 0, 185.f, RandRange(-240.f, 240.f));
        }
    }
}

void SpawnCrashBurst(GameState& state, Vector2 center) {
    EmitShockwave(state, center, 78.f, 0.5f, Color{255, 110, 75, 255});
    for (int i = 0; i < 34; i++) {
        float angle = RandRange(0.f, 2.f * 3.14159265f);
        float spd = RandRange(45.f, 210.f);
        Color c;
        if (i % 4 == 0) c = Color{255, 215, 130, 255};
        else if (i % 3 == 0) c = Color{180, 175, 160, 255};
        else c = Color{115, 170, 95, 255};
        EmitParticle(state, center, {cosf(angle) * spd, sinf(angle) * spd},
                     RandRange(3.f, 7.f), RandRange(0.45f, 1.05f),
                     c, (i % 2 == 0) ? 1 : 0, 210.f, RandRange(-320.f, 320.f));
    }
}

void SpawnFoodDust(GameState& state, Vector2 center, bool isBonus) {
    Color col = isBonus ? Color{255, 225, 120, 255} : Color{160, 230, 125, 255};
    for (int i = 0; i < 8; i++) {
        float angle = (float)i * (2.f * 3.14159265f / 8.f) + RandRange(-0.2f, 0.2f);
        float spd = RandRange(24.f, 52.f);
        EmitParticle(state, center, {cosf(angle) * spd, sinf(angle) * spd},
                     RandRange(2.f, 3.8f), RandRange(0.28f, 0.52f), col, 0, -10.f);
    }
}

void InitFireflies(GameState& state) {
    for (int i = 0; i < MAX_FIREFLIES; i++) {
        Firefly& f = state.fireflies[i];
        f.pos = {
            RandRange((float)ARENA_PAD, (float)(WINDOW_WIDTH - ARENA_PAD)),
            RandRange((float)(HUD_HEIGHT + ARENA_PAD), (float)(WINDOW_HEIGHT - ARENA_PAD))
        };
        f.baseVel = {RandRange(-12.f, 12.f), RandRange(-9.f, 9.f)};
        f.phase = RandRange(0.f, 6.28318f);
        f.speed = RandRange(0.9f, 2.2f);
        f.size = RandRange(1.8f, 3.4f);
    }
}

void InitObstacles(GameState& state) {
    state.activeObsCount = std::clamp(state.isDemoMode ? 4 : state.obsCount, 0, MAX_OBSTACLES);
    int cx = BOARD_WIDTH / 2;
    int cy = BOARD_HEIGHT / 2;

    for (int i = 0; i < state.activeObsCount; i++) {
        int guards = 0;
        while (guards < 600) {
            guards++;
            int ox = 2 + (rand() % (BOARD_WIDTH - 4));
            int oy = 2 + (rand() % (BOARD_HEIGHT - 4));

            bool nearSpawn = (std::abs(oy - cy) <= 1 && ox >= cx - 6 && ox <= cx + 6);
            bool dup = false;
            for (int j = 0; j < i; j++) {
                if (state.obstacles[j].x == ox && state.obstacles[j].y == oy) {
                    dup = true;
                    break;
                }
            }
            // Also avoid blocking adjacent clusters too tightly (keep gaps breathable)
            bool adjacentCluster = false;
            for (int j = 0; j < i; j++) {
                if (std::abs(state.obstacles[j].x - ox) <= 1 &&
                    std::abs(state.obstacles[j].y - oy) <= 1) {
                    adjacentCluster = true;
                    break;
                }
            }

            if (!nearSpawn && !dup && (!adjacentCluster || guards > 250)) {
                state.obstacles[i] = {ox, oy};
                break;
            }
        }
    }
}

void SpawnFood(GameState& state, bool allowBonus = true) {
    int attempts = 0;
    while (attempts < 2000) {
        attempts++;
        int fx = rand() % BOARD_WIDTH;
        int fy = rand() % BOARD_HEIGHT;

        if (IsSnakeBodyAt(state, fx, fy, true, false) || IsObstacleAt(state, fx, fy)) {
            continue;
        }

        state.foodPos = {fx, fy};
        state.foodSpawnAnim = 0.f;

        if (allowBonus && !state.isDemoMode && (rand() % 5 == 0)) {
            state.foodType = FOOD_BONUS;
            state.bonusStepsTotal = 45;
            state.bonusStepsLeft = 45;
            state.soundEvents.bonusSpawned = true;
            SpawnFoodDust(state, GridToWorldCenter(fx, fy), true);
        } else {
            state.foodType = FOOD_NORMAL;
            state.bonusStepsLeft = -1;
            SpawnFoodDust(state, GridToWorldCenter(fx, fy), false);
        }
        return;
    }
}

void QueueDirection(GameState& state, Direction newDir) {
    if (newDir == DIR_NONE) return;
    Direction lastDir = (state.inputQueueCount > 0)
                            ? state.inputQueue[state.inputQueueCount - 1]
                            : state.dir;
    if (newDir == lastDir || newDir == OppositeDir(lastDir)) return;
    if (state.inputQueueCount < MAX_INPUT_QUEUE) {
        state.inputQueue[state.inputQueueCount++] = newDir;
    } else {
        // Replace latest queued turn if player presses super fast
        state.inputQueue[MAX_INPUT_QUEUE - 1] = newDir;
    }
}

bool IsSafeCell(const GameState& state, int x, int y) {
    if (x < 0 || x >= BOARD_WIDTH || y < 0 || y >= BOARD_HEIGHT) return false;
    if (IsObstacleAt(state, x, y)) return false;
    if (IsSnakeBodyAt(state, x, y, true, true)) return false;
    return true;
}

int CountOpenNeighbors(const GameState& state, int x, int y) {
    int count = 0;
    const int dx[4] = {1, -1, 0, 0};
    const int dy[4] = {0, 0, 1, -1};
    for (int i = 0; i < 4; i++) {
        if (IsSafeCell(state, x + dx[i], y + dy[i])) count++;
    }
    return count;
}

void ChooseDemoDirection(GameState& state) {
    const Direction candidates[4] = {DIR_UP, DIR_DOWN, DIR_LEFT, DIR_RIGHT};
    Direction bestDir = state.dir;
    int bestScore = -100000;

    for (int i = 0; i < 4; i++) {
        Direction d = candidates[i];
        if (d == OppositeDir(state.dir)) continue;

        Vector2 v = DirToVec(d);
        int nx = state.segments[0].x + (int)v.x;
        int ny = state.segments[0].y + (int)v.y;

        if (!IsSafeCell(state, nx, ny)) continue;

        int distToFood = std::abs(nx - state.foodPos.x) + std::abs(ny - state.foodPos.y);
        int freedom = CountOpenNeighbors(state, nx, ny);
        int straightBonus = (d == state.dir) ? 2 : 0;
        int score = -distToFood * 4 + freedom * 7 + straightBonus + RandInt(-2, 2);

        if (freedom == 0) score -= 50;
        if (score > bestScore) {
            bestScore = score;
            bestDir = d;
        }
    }

    state.inputQueueCount = 0;
    QueueDirection(state, bestDir);
}

void UpdateVisualFX(GameState& state, float dt) {
    // Particles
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

    // Popups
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

    // Shockwaves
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

    // Fireflies drifting over meadow
    for (int i = 0; i < MAX_FIREFLIES; i++) {
        Firefly& f = state.fireflies[i];
        f.phase += dt * f.speed;
        f.pos.x += (f.baseVel.x + sinf(f.phase * 1.1f) * 14.f) * dt;
        f.pos.y += (f.baseVel.y + cosf(f.phase * 0.85f) * 12.f) * dt;

        if (f.pos.x < ARENA_PAD - 8.f) f.pos.x = (float)(WINDOW_WIDTH - ARENA_PAD + 8.f);
        if (f.pos.x > WINDOW_WIDTH - ARENA_PAD + 8.f) f.pos.x = (float)(ARENA_PAD - 8.f);
        if (f.pos.y < HUD_HEIGHT + ARENA_PAD - 8.f) f.pos.y = (float)(WINDOW_HEIGHT - ARENA_PAD + 8.f);
        if (f.pos.y > WINDOW_HEIGHT - ARENA_PAD + 8.f) f.pos.y = (float)(HUD_HEIGHT + ARENA_PAD - 8.f);
    }

    // Screen shake decay
    if (state.shakeIntensity > 0.f) {
        state.shakeIntensity = std::max(0.f, state.shakeIntensity - dt * 28.f);
        state.shakeOffset.x = RandRange(-state.shakeIntensity, state.shakeIntensity);
        state.shakeOffset.y = RandRange(-state.shakeIntensity, state.shakeIntensity);
    } else {
        state.shakeOffset = {0.f, 0.f};
    }

    // UI pulses
    if (state.scorePulse > 0.f) state.scorePulse = std::max(0.f, state.scorePulse - dt * 4.5f);
    if (state.hudFlash > 0.f) state.hudFlash = std::max(0.f, state.hudFlash - dt * 3.0f);
    if (state.foodSpawnAnim < 1.f) state.foodSpawnAnim = std::min(1.f, state.foodSpawnAnim + dt * 4.2f);
}

void UpdateSnakeAnimations(GameState& state, float dt) {
    // Check proximity to food for excited tongue flick & mouth-opening lunge
    int dx = state.foodPos.x - state.segments[0].x;
    int dy = state.foodPos.y - state.segments[0].y;
    int manhattan = std::abs(dx) + std::abs(dy);
    Vector2 fv = DirToVec(state.dir);
    bool facingFood = (dx * (int)fv.x + dy * (int)fv.y) > 0;
    bool aligned = (fv.x != 0.f && dy == 0) || (fv.y != 0.f && dx == 0);

    float targetMouth = (!state.gameOver && facingFood && aligned && manhattan <= 2) ? (manhattan == 1 ? 1.f : 0.45f) : 0.f;
    state.mouthOpen += (targetMouth - state.mouthOpen) * std::min(1.f, dt * 16.f);

    // Tongue flicking (more frequent near food)
    if (!state.gameOver) {
        state.tongueTimer -= dt;
        if (state.tongueTimer <= 0.f) {
            state.tongueTimer = (manhattan <= 4) ? RandRange(0.7f, 1.4f) : RandRange(1.8f, 3.8f);
            state.tongueExtend = 0.001f; // trigger active flick cycle
            state.tongueWave = 0.f;
        }

        if (state.tongueExtend > 0.f) {
            state.tongueWave += dt * 4.2f;
            if (state.tongueWave >= 1.f) {
                state.tongueExtend = 0.f;
                state.tongueWave = 0.f;
            } else {
                // Fast out, quick double flick, fast back
                float p = state.tongueWave;
                if (p < 0.2f) state.tongueExtend = p / 0.2f;
                else if (p < 0.8f) state.tongueExtend = 0.85f + 0.15f * sinf((p - 0.2f) * 35.f);
                else state.tongueExtend = (1.f - p) / 0.2f;
            }
        }
    } else {
        state.tongueExtend = 0.f;
    }

    // Periodic blinking
    state.blinkTimer -= dt;
    if (state.blinkTimer <= 0.f && state.blinkAmount <= 0.f) {
        state.blinkTimer = RandRange(2.4f, 5.2f);
        state.blinkAmount = 0.001f;
    }
    if (state.blinkAmount > 0.f) {
        static bool closing = true;
        if (closing) {
            state.blinkAmount += dt * 11.f;
            if (state.blinkAmount >= 1.f) {
                state.blinkAmount = 1.f;
                closing = false;
            }
        } else {
            state.blinkAmount -= dt * 9.f;
            if (state.blinkAmount <= 0.f) {
                state.blinkAmount = 0.f;
                closing = true;
            }
        }
    }

    // Slither wave phase advances proportional to movement speed
    float slitherRate = state.gameOver ? 0.f : (1000.f / (float)state.speedDelayMs) * 0.58f;
    state.slitherPhase += dt * slitherRate;

    // Digestion bulge travel
    float bulgeSpeed = state.gameOver ? 0.f : (1000.f / (float)state.speedDelayMs) * 0.48f;
    for (int i = 0; i < MAX_BULGES; i++) {
        if (!state.bulges[i].active) continue;
        state.bulges[i].progress += dt * bulgeSpeed;
        if (state.bulges[i].progress > (float)state.length + 1.5f) {
            state.bulges[i].active = false;
        }
    }
}

void StepSnake(GameState& state) {
    if (state.isDemoMode) {
        ChooseDemoDirection(state);
    }

    // Pop next valid buffered direction
    if (state.inputQueueCount > 0) {
        Direction next = state.inputQueue[0];
        for (int i = 1; i < state.inputQueueCount; i++) {
            state.inputQueue[i - 1] = state.inputQueue[i];
        }
        state.inputQueueCount--;
        if (next != OppositeDir(state.dir)) {
            state.dir = next;
        }
    }

    // Save previous positions for smooth frame interpolation
    state.prevLength = state.length;
    for (int i = 0; i < state.length; i++) {
        state.prevSegments[i] = state.segments[i];
    }

    Vector2 fv = DirToVec(state.dir);
    GridPos newHead = {state.segments[0].x + (int)fv.x, state.segments[0].y + (int)fv.y};

    // Wall collision
    if (newHead.x < 0 || newHead.x >= BOARD_WIDTH || newHead.y < 0 || newHead.y >= BOARD_HEIGHT) {
        if (state.isDemoMode) {
            StartNewRound(state, true);
            return;
        }
        state.gameOver = true;
        state.crashedIntoWall = true;
        state.crashedObsIndex = -1;
        state.deathCauseAngle = atan2f(fv.y, fv.x);
        state.hitStopTimer = 0.085f;
        state.shakeIntensity = 11.f;
        state.soundEvents.crashed = true;
        SpawnCrashBurst(state, GridToWorldCenter(state.segments[0].x, state.segments[0].y));
        state.screen = SCREEN_GAMEOVER;
        return;
    }

    // Obstacle collision
    int obsIdx = -1;
    if (IsObstacleAt(state, newHead.x, newHead.y, &obsIdx)) {
        if (state.isDemoMode) {
            StartNewRound(state, true);
            return;
        }
        state.gameOver = true;
        state.crashedIntoWall = false;
        state.crashedObsIndex = obsIdx;
        state.deathCauseAngle = atan2f(fv.y, fv.x);
        state.hitStopTimer = 0.085f;
        state.shakeIntensity = 11.f;
        state.soundEvents.crashed = true;
        SpawnCrashBurst(state, GridToWorldCenter(newHead.x, newHead.y));
        state.screen = SCREEN_GAMEOVER;
        return;
    }

    bool willEat = (newHead.x == state.foodPos.x && newHead.y == state.foodPos.y);

    // Self collision (allow moving into tail tip if not eating, because tail vacates it)
    if (IsSnakeBodyAt(state, newHead.x, newHead.y, false, !willEat)) {
        if (state.isDemoMode) {
            StartNewRound(state, true);
            return;
        }
        state.gameOver = true;
        state.crashedIntoWall = false;
        state.crashedObsIndex = -1;
        state.deathCauseAngle = atan2f(fv.y, fv.x);
        state.hitStopTimer = 0.085f;
        state.shakeIntensity = 10.f;
        state.soundEvents.crashed = true;
        SpawnCrashBurst(state, GridToWorldCenter(newHead.x, newHead.y));
        state.screen = SCREEN_GAMEOVER;
        return;
    }

    // Advance segments forward
    int oldTailX = state.segments[state.length - 1].x;
    int oldTailY = state.segments[state.length - 1].y;
    for (int i = state.length - 1; i > 0; i--) {
        state.segments[i] = state.segments[i - 1];
    }
    state.segments[0] = newHead;

    if (willEat) {
        bool isBonus = (state.foodType == FOOD_BONUS);
        if (state.length < MAX_SNAKE_LEN - 1) {
            state.segments[state.length] = {oldTailX, oldTailY};
            state.prevSegments[state.length] = {oldTailX, oldTailY};
            state.length++;
        }

        Vector2 eatWorld = GridToWorldCenter(newHead.x, newHead.y);
        SpawnEatBurst(state, eatWorld, isBonus);
        EmitBulge(state, isBonus ? 1.45f : 1.05f);

        if (!state.isDemoMode) {
            if (state.comboTimer > 0.f) {
                state.comboCount++;
            } else {
                state.comboCount = 1;
            }
            state.comboTimer = state.comboMaxTime;
            if (state.comboCount > state.maxCombo) state.maxCombo = state.comboCount;

            int basePoints = isBonus ? 30 : 10;
            int comboBonus = (state.comboCount > 1) ? (state.comboCount - 1) * (isBonus ? 10 : 5) : 0;
            int gained = basePoints + comboBonus;
            state.score += gained;
            if (isBonus) state.bonusEaten++;
            else state.applesEaten++;

            if (state.score > state.highScore) {
                state.highScore = state.score;
                state.newHighScore = true;
                SaveHighScore(state);
            }

            state.scorePulse = 1.f;
            state.hudFlash = isBonus ? 1.f : 0.45f;
            state.shakeIntensity = isBonus ? 5.5f : 2.2f;

            std::string label = "+" + std::to_string(gained);
            if (state.comboCount >= 2) {
                label += " x" + std::to_string(state.comboCount);
            }
            EmitPopup(state, {eatWorld.x, eatWorld.y - 14.f}, label,
                      isBonus ? Color{255, 224, 92, 255} : Color{255, 245, 220, 255},
                      isBonus ? 24 : 20);

            if (isBonus) state.soundEvents.ateBonus = true;
            else state.soundEvents.ateNormal = true;
        } else {
            // Keep demo snake from growing absurdly huge forever
            if (state.length > 16) {
                state.length = 16;
            }
        }

        SpawnFood(state, !state.isDemoMode);
    } else if (state.foodType == FOOD_BONUS && !state.isDemoMode) {
        state.bonusStepsLeft--;
        if (state.bonusStepsLeft <= 0) {
            state.soundEvents.bonusExpired = true;
            SpawnFood(state, false);
        }
    }
}

} // namespace

Vector2 GridToWorldCenter(int gx, int gy) {
    return {
        (float)(ARENA_PAD + gx * CELL_SIZE + CELL_SIZE * 0.5f),
        (float)(HUD_HEIGHT + ARENA_PAD + gy * CELL_SIZE + CELL_SIZE * 0.5f)
    };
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
        case 1: return 155; // Easy
        case 3: return 68;  // Hard
        default: return 108; // Normal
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

bool IsObstacleAt(const GameState& state, int x, int y, int* outIndex) {
    for (int i = 0; i < state.activeObsCount; i++) {
        if (state.obstacles[i].x == x && state.obstacles[i].y == y) {
            if (outIndex) *outIndex = i;
            return true;
        }
    }
    return false;
}

bool IsSnakeBodyAt(const GameState& state, int x, int y, bool includeHead, bool excludeTailTip) {
    int start = includeHead ? 0 : 1;
    int end = excludeTailTip ? (state.length - 1) : state.length;
    for (int i = start; i < end; i++) {
        if (state.segments[i].x == x && state.segments[i].y == y) {
            return true;
        }
    }
    return false;
}

void InitGameState(GameState& state) {
    LoadHighScore(state);
    InitFireflies(state);
    StartNewRound(state, true);
    state.screen = SCREEN_MENU;
}

void StartNewRound(GameState& state, bool demoMode) {
    state.isDemoMode = demoMode;
    state.gameOver = false;
    state.newHighScore = false;
    state.score = 0;
    state.applesEaten = 0;
    state.bonusEaten = 0;
    state.comboCount = 0;
    state.maxCombo = 0;
    state.comboTimer = 0.f;
    state.speedDelayMs = demoMode ? 125 : GetDifficultyDelayMs(state.selectedDiff);
    state.dir = DIR_RIGHT;
    state.inputQueueCount = 0;
    state.stepTimer = 0.0;
    state.moveProgress = 1.f;
    state.hitStopTimer = 0.f;
    state.deathTimer = 0.f;
    state.tongueExtend = 0.f;
    state.tongueTimer = 1.0f;
    state.mouthOpen = 0.f;
    state.scorePulse = 0.f;
    state.hudFlash = 0.f;
    state.shakeIntensity = 0.f;
    state.shakeOffset = {0.f, 0.f};
    state.crashedIntoWall = false;
    state.crashedObsIndex = -1;

    int cx = BOARD_WIDTH / 2;
    int cy = BOARD_HEIGHT / 2;
    state.length = demoMode ? 9 : 4;
    state.prevLength = state.length;
    for (int i = 0; i < state.length; i++) {
        state.segments[i] = {cx - i, cy};
        state.prevSegments[i] = {cx - i, cy};
    }

    for (int i = 0; i < MAX_PARTICLES; i++) state.particles[i].active = false;
    for (int i = 0; i < MAX_POPUPS; i++) state.popups[i].active = false;
    for (int i = 0; i < MAX_SHOCKWAVES; i++) state.shockwaves[i].active = false;
    for (int i = 0; i < MAX_BULGES; i++) state.bulges[i].active = false;

    InitObstacles(state);
    SpawnFood(state, false);
    if (!demoMode) {
        state.screen = SCREEN_PLAYING;
    }
}

void HandleGameplayInput(GameState& state) {
    if (IsKeyPressed(KEY_W) || IsKeyPressed(KEY_UP))    QueueDirection(state, DIR_UP);
    if (IsKeyPressed(KEY_S) || IsKeyPressed(KEY_DOWN))  QueueDirection(state, DIR_DOWN);
    if (IsKeyPressed(KEY_A) || IsKeyPressed(KEY_LEFT))  QueueDirection(state, DIR_LEFT);
    if (IsKeyPressed(KEY_D) || IsKeyPressed(KEY_RIGHT)) QueueDirection(state, DIR_RIGHT);

    if (IsKeyPressed(KEY_P) || IsKeyPressed(KEY_SPACE)) {
        state.screen = SCREEN_PAUSED;
    }
    if (IsKeyPressed(KEY_X)) {
        state.gameOver = true;
        state.screen = SCREEN_GAMEOVER;
        state.soundEvents.crashed = true;
        state.shakeIntensity = 6.f;
    }
}

void UpdateGame(GameState& state, float dt) {
    ClearSoundEvents(state);
    state.totalTime += dt;

    if (state.screen == SCREEN_PAUSED) {
        // Keep fireflies gently alive even while paused? Or subtle pause freeze:
        if (IsKeyPressed(KEY_P) || IsKeyPressed(KEY_SPACE)) {
            state.screen = SCREEN_PLAYING;
        }
        return;
    }

    if (state.hitStopTimer > 0.f) {
        state.hitStopTimer -= dt;
        UpdateVisualFX(state, dt * 0.25f);
        return;
    }

    UpdateVisualFX(state, dt);

    if (state.screen == SCREEN_GAMEOVER) {
        state.deathTimer += dt;
        UpdateSnakeAnimations(state, dt);
        return;
    }

    if (state.screen == SCREEN_PLAYING) {
        HandleGameplayInput(state);
        if (state.screen != SCREEN_PLAYING) return;

        if (state.comboTimer > 0.f) {
            state.comboTimer -= dt;
            if (state.comboTimer <= 0.f) {
                state.comboTimer = 0.f;
                state.comboCount = 0;
            }
        }
    }

    // Advance fixed-step grid simulation for both Playing and Menu Demo
    double stepDuration = state.speedDelayMs / 1000.0;
    state.stepTimer += dt;
    while (state.stepTimer >= stepDuration) {
        state.stepTimer -= stepDuration;
        StepSnake(state);
        if (state.gameOver) break;
    }

    state.moveProgress = (float)std::clamp(state.stepTimer / stepDuration, 0.0, 1.0);
    UpdateSnakeAnimations(state, dt);
}
