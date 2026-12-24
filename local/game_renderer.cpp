#include "game_renderer.h"
#include "game_logic.h"
#include "game_assets.h"

#include <cmath>
#include <cstring>
#include <string>

using namespace std;

// ============================================================================
// 1. UI Action Flags & Smooth Snake Spine Parallel Arrays (Lec 11)
// ============================================================================

bool uiStartGame = false;
bool uiPlayAgain = false;
bool uiBackToMenu = false;
bool uiTogglePause = false;
bool uiClicked = false;

const float RAD2DEG_F = 57.2957795f;
const float PI_F = 3.14159265f;
const int SPINE_SUBDIV = 7;
const int MAX_SPINE_POINTS = (MAX_SNAKE_LEN - 1) * SPINE_SUBDIV + 1;

// Parallel arrays for snake control points and smooth spine points
float ctrlX[MAX_SNAKE_LEN];
float ctrlY[MAX_SNAKE_LEN];

float spineX[MAX_SPINE_POINTS];
float spineY[MAX_SPINE_POINTS];
float spineTanX[MAX_SPINE_POINTS];
float spineTanY[MAX_SPINE_POINTS];
float spineNormX[MAX_SPINE_POINTS];
float spineNormY[MAX_SPINE_POINTS];
float spineRadius[MAX_SPINE_POINTS];
float spineSegIdx[MAX_SPINE_POINTS];
float spineArc[MAX_SPINE_POINTS];
int spineCount = 0;

// ============================================================================
// 2. Simple Math, Color, and Sprite Drawing Helpers
// ============================================================================

float Clamp01(float v) {
    return ClampFloat(v, 0.f, 1.f);
}

float SmoothStep(float edge0, float edge1, float x) {
    float t = Clamp01((x - edge0) / (edge1 - edge0));
    return t * t * (3.f - 2.f * t);
}

Color WithAlpha(Color c, unsigned char a) {
    return {c.r, c.g, c.b, a};
}

Color BlendColor(Color a, Color b, float t) {
    t = Clamp01(t);
    Color result;
    result.r = static_cast<unsigned char>(a.r + (b.r - a.r) * t);
    result.g = static_cast<unsigned char>(a.g + (b.g - a.g) * t);
    result.b = static_cast<unsigned char>(a.b + (b.b - a.b) * t);
    result.a = static_cast<unsigned char>(a.a + (b.a - a.a) * t);
    return result;
}

// Smooth curve point between p1 and p2 using neighbors p0 and p3
void CatmullRom(float p0x, float p0y, float p1x, float p1y,
                float p2x, float p2y, float p3x, float p3y,
                float t, float& outX, float& outY) {
    float t2 = t * t;
    float t3 = t2 * t;
    outX = 0.5f * ((2.f * p1x) +
                   (-p0x + p2x) * t +
                   (2.f * p0x - 5.f * p1x + 4.f * p2x - p3x) * t2 +
                   (-p0x + 3.f * p1x - 3.f * p2x + p3x) * t3);
    outY = 0.5f * ((2.f * p1y) +
                   (-p0y + p2y) * t +
                   (2.f * p0y - 5.f * p1y + 4.f * p2y - p3y) * t2 +
                   (-p0y + 3.f * p1y - 3.f * p2y + p3y) * t3);
}

Vector2 TransformPoint(Vector2 origin, Vector2 local, float angleRad) {
    float c = cosf(angleRad);
    float s = sinf(angleRad);
    return {origin.x + (local.x * c - local.y * s),
            origin.y + (local.x * s + local.y * c)};
}

void DrawShadowSprite(Vector2 center, float w, float h, float alpha) {
    Rectangle src = {0.f, 0.f, static_cast<float>(shadowTex.width), static_cast<float>(shadowTex.height)};
    Rectangle dst = {center.x, center.y, w, h};
    unsigned char a = static_cast<unsigned char>(Clamp01(alpha) * 255.f);
    DrawTexturePro(shadowTex, src, dst, {w * 0.5f, h * 0.5f}, 0.f, {255, 255, 255, a});
}

void DrawGlowSprite(Vector2 center, float size, Color tint) {
    Rectangle src = {0.f, 0.f, static_cast<float>(glowTex.width), static_cast<float>(glowTex.height)};
    Rectangle dst = {center.x, center.y, size, size};
    DrawTexturePro(glowTex, src, dst, {size * 0.5f, size * 0.5f}, 0.f, tint);
}

void DrawScaleSprite(Vector2 center, float length, float width, float angleDeg, Color tint) {
    Rectangle src = {0.f, 0.f, static_cast<float>(scaleTex.width), static_cast<float>(scaleTex.height)};
    Rectangle dst = {center.x, center.y, width, length};
    DrawTexturePro(scaleTex, src, dst, {width * 0.5f, length * 0.5f}, angleDeg + 90.f, tint);
}

// Draws a rounded button and returns true on the frame it is clicked
bool DrawGlassButton(Rectangle rect, string text, Color baseColor, int fontSize, bool highlighted) {
    Vector2 mouse = GetMousePosition();
    bool hovered = CheckCollisionPointRec(mouse, rect);
    bool pressed = hovered && IsMouseButtonDown(MOUSE_LEFT_BUTTON);

    float lift = 0.f;
    if (hovered && !pressed) lift = -2.f;
    else if (pressed) lift = 1.f;

    Rectangle r = {rect.x, rect.y + lift, rect.width, rect.height};

    unsigned char shadowAlpha = 80;
    if (hovered) shadowAlpha = 115;
    DrawRectangleRounded({r.x, r.y + 4.f, r.width, r.height}, 0.28f, 10, {0, 0, 0, shadowAlpha});

    Color fill = baseColor;
    if (hovered) fill = ColorBrightness(baseColor, 0.14f);
    if (pressed) fill = ColorBrightness(baseColor, -0.10f);
    DrawRectangleRounded(r, 0.28f, 10, fill);

    unsigned char shineAlpha = 24;
    if (hovered) shineAlpha = 42;
    DrawRectangleRounded({r.x + 3.f, r.y + 2.f, r.width - 6.f, r.height * 0.42f},
                         0.35f, 8, {255, 255, 255, shineAlpha});

    Color border = {255, 255, 255, 72};
    float borderWidth = 1.6f;
    if (highlighted) {
        border = {255, 224, 112, 235};
        borderWidth = 2.5f;
    } else if (hovered) {
        border = {240, 248, 235, 210};
    }
    DrawRectangleRoundedLinesEx(r, 0.28f, 10, borderWidth, border);

    int textW = MeasureText(text.c_str(), fontSize);
    int tx = static_cast<int>(r.x + (r.width - textW) * 0.5f);
    int ty = static_cast<int>(r.y + (r.height - fontSize) * 0.5f);
    DrawText(text.c_str(), tx + 1, ty + 2, fontSize, {0, 0, 0, 120});
    DrawText(text.c_str(), tx, ty, fontSize, WHITE);

    return hovered && IsMouseButtonPressed(MOUSE_LEFT_BUTTON);
}

// ============================================================================
// 3. Smooth Snake Spine Builder
// ============================================================================

void FillControlPoints() {
    float prog = moveProgress;
    for (int i = 0; i < snakeLen; i++) {
        float ax = 0.f;
        float ay = 0.f;
        float bx = 0.f;
        float by = 0.f;
        GridToWorldCenter(snakePrevX[i], snakePrevY[i], ax, ay);
        GridToWorldCenter(snakeX[i], snakeY[i], bx, by);
        ctrlX[i] = ax + (bx - ax) * prog;
        ctrlY[i] = ay + (by - ay) * prog;
    }

    // Small head bounce back right after crashing
    if (!snakeAlive && deathTimer < 0.45f) {
        float recoil = sinf(deathTimer * 28.f) * expf(-deathTimer * 6.5f) * 4.5f;
        ctrlX[0] -= cosf(snakeDeathAngle) * recoil;
        ctrlY[0] -= sinf(snakeDeathAngle) * recoil;
    }
}

void SampleSmoothSpine(int count) {
    float startExtX = ctrlX[0] + (ctrlX[0] - ctrlX[1]);
    float startExtY = ctrlY[0] + (ctrlY[0] - ctrlY[1]);
    float endExtX = ctrlX[count - 1] + (ctrlX[count - 1] - ctrlX[count - 2]);
    float endExtY = ctrlY[count - 1] + (ctrlY[count - 1] - ctrlY[count - 2]);

    spineCount = 0;
    for (int i = 0; i < count - 1; i++) {
        float p0x = startExtX;
        float p0y = startExtY;
        if (i > 0) {
            p0x = ctrlX[i - 1];
            p0y = ctrlY[i - 1];
        }

        float p3x = endExtX;
        float p3y = endExtY;
        if (i + 2 < count) {
            p3x = ctrlX[i + 2];
            p3y = ctrlY[i + 2];
        }

        int steps = SPINE_SUBDIV;
        if (i == count - 2) steps = SPINE_SUBDIV + 1;

        for (int s = 0; s < steps; s++) {
            float t = static_cast<float>(s) / SPINE_SUBDIV;
            CatmullRom(p0x, p0y, ctrlX[i], ctrlY[i], ctrlX[i + 1], ctrlY[i + 1],
                       p3x, p3y, t, spineX[spineCount], spineY[spineCount]);
            spineSegIdx[spineCount] = i + t;
            spineCount++;
        }
    }
}

void ComputeSpineDirectionsAndLength(int fallbackDir) {
    float totalArc = 0.f;
    for (int i = 0; i < spineCount; i++) {
        int prevIdx = 0;
        if (i > 0) prevIdx = i - 1;

        int nextIdx = spineCount - 1;
        if (i + 1 < spineCount) nextIdx = i + 1;

        float dx = spineX[nextIdx] - spineX[prevIdx];
        float dy = spineY[nextIdx] - spineY[prevIdx];
        float len = sqrtf(dx * dx + dy * dy);

        if (len < 0.0001f) {
            int fx = 0;
            int fy = 0;
            DirToDelta(fallbackDir, fx, fy);
            spineTanX[i] = static_cast<float>(fx);
            spineTanY[i] = static_cast<float>(fy);
        } else {
            spineTanX[i] = -dx / len;
            spineTanY[i] = -dy / len;
        }
        spineNormX[i] = -spineTanY[i];
        spineNormY[i] = spineTanX[i];

        if (i > 0) {
            float ddx = spineX[i] - spineX[i - 1];
            float ddy = spineY[i] - spineY[i - 1];
            totalArc += sqrtf(ddx * ddx + ddy * ddy);
        }
        spineArc[i] = totalArc;
    }
}

void ApplySlitherAndThickness() {
    float maxSeg = static_cast<float>(snakeLen - 1);

    for (int i = 0; i < spineCount; i++) {
        float seg = spineSegIdx[i];

        // Gentle side-to-side wave damped near head and tail tip
        float headDamp = SmoothStep(0.05f, 1.85f, seg);
        float tailDamp = SmoothStep(maxSeg, maxSeg - 1.4f, seg);
        float slither = sinf(spineArc[i] * 0.048f - slitherPhase * 2.f * PI_F)
                      * 3.1f * headDamp * tailDamp;
        spineX[i] += spineNormX[i] * slither;
        spineY[i] += spineNormY[i] * slither;

        // Body thickness: slim neck -> full middle -> tapered tail
        float r = 13.6f;
        if (seg < 1.15f) {
            float t = seg / 1.15f;
            r = 10.6f + 3.0f * SmoothStep(0.f, 1.f, t);
        } else {
            float bodyT = (seg - 1.15f) / MaxFloat(0.5f, maxSeg - 1.15f);
            if (bodyT < 0.42f) {
                r = 13.6f + sinf((bodyT / 0.42f) * PI_F) * 0.8f;
            } else {
                float tailT = (bodyT - 0.42f) / 0.58f;
                float curve = powf(tailT, 1.45f);
                r = 13.6f * (1.f - curve) + 2.2f * curve;
            }
        }

        // Swell around recently eaten apples moving down the body
        for (int b = 0; b < MAX_BULGES; b++) {
            if (!bulgeActive[b]) continue;
            float dist = seg - bulgeProgress[b];
            float swell = expf(-(dist * dist) / 0.72f) * 4.8f * bulgeStrength[b];
            r += swell;
        }

        spineRadius[i] = r;
    }

    // Recompute tangent/normal after applying slither offsets
    for (int i = 0; i < spineCount; i++) {
        int prevIdx = 0;
        if (i > 0) prevIdx = i - 1;

        int nextIdx = spineCount - 1;
        if (i + 1 < spineCount) nextIdx = i + 1;

        float dx = spineX[prevIdx] - spineX[nextIdx];
        float dy = spineY[prevIdx] - spineY[nextIdx];
        float len = sqrtf(dx * dx + dy * dy);
        if (len > 0.0001f) {
            spineTanX[i] = dx / len;
            spineTanY[i] = dy / len;
            spineNormX[i] = -spineTanY[i];
            spineNormY[i] = spineTanX[i];
        }
    }
}

void BuildSnakeSpine() {
    FillControlPoints();
    SampleSmoothSpine(snakeLen);
    ComputeSpineDirectionsAndLength(snakeDir);
    ApplySlitherAndThickness();
}

// ============================================================================
// 4. Snake Head Drawing Helpers
// ============================================================================

void DrawHeadBaseShape(Vector2 pos, float angle, float expand, Color col) {
    DrawCircleV(TransformPoint(pos, {-2.5f, -8.5f}, angle), 9.2f + expand, col);
    DrawCircleV(TransformPoint(pos, {-2.5f, 8.5f}, angle), 9.2f + expand, col);
    DrawCircleV(TransformPoint(pos, {13.f, 0.f}, angle), 7.6f + expand, col);
    DrawCircleV(TransformPoint(pos, {3.f, 0.f}, angle), 11.2f + expand, col);
    DrawCircleV(TransformPoint(pos, {-8.f, 0.f}, angle), 9.8f + expand, col);

    DrawTriangle(
        TransformPoint(pos, {-4.f, -(14.5f + expand)}, angle),
        TransformPoint(pos, {14.5f + expand * 0.5f, -(6.2f + expand * 0.4f)}, angle),
        TransformPoint(pos, {14.5f + expand * 0.5f, (6.2f + expand * 0.4f)}, angle),
        col
    );
    DrawTriangle(
        TransformPoint(pos, {-4.f, -(14.5f + expand)}, angle),
        TransformPoint(pos, {14.5f + expand * 0.5f, (6.2f + expand * 0.4f)}, angle),
        TransformPoint(pos, {-4.f, (14.5f + expand)}, angle),
        col
    );
}

void DrawSnakeTongue(Vector2 pos, float angle, int skin) {
    if (snakeTongueExtend <= 0.02f) return;

    float ext = snakeTongueExtend * 22.f;
    float wiggle = sinf(totalTime * 44.f) * 2.2f * snakeTongueExtend;
    Vector2 base = TransformPoint(pos, {15.5f, 0.f}, angle);
    Vector2 mid = TransformPoint(pos, {15.5f + ext * 0.58f, wiggle * 0.55f}, angle);
    Vector2 forkBase = TransformPoint(pos, {15.5f + ext * 0.78f, wiggle}, angle);
    Vector2 tipL = TransformPoint(pos, {15.5f + ext * 1.18f, wiggle - 4.2f}, angle);
    Vector2 tipR = TransformPoint(pos, {15.5f + ext * 1.18f, wiggle + 4.2f}, angle);

    Color tongueCol = palTongue[skin];
    Color tongueDark = BlendColor(tongueCol, BLACK, 0.45f);
    DrawLineEx(base, mid, 3.0f, tongueDark);
    DrawLineEx(mid, forkBase, 2.5f, tongueDark);
    DrawLineEx(base, mid, 1.8f, tongueCol);
    DrawLineEx(mid, forkBase, 1.5f, tongueCol);
    DrawLineEx(forkBase, tipL, 1.3f, tongueCol);
    DrawLineEx(forkBase, tipR, 1.3f, tongueCol);
}

void DrawSnakeMouth(Vector2 pos, float angle) {
    if (snakeMouthOpen <= 0.05f) return;

    float gape = snakeMouthOpen * 7.5f;
    Vector2 mBack = TransformPoint(pos, {4.f, 0.f}, angle);
    Vector2 mTop = TransformPoint(pos, {17.5f, -gape * 0.85f}, angle);
    Vector2 mBot = TransformPoint(pos, {17.5f, gape * 0.85f}, angle);
    DrawTriangle(mBack, mBot, mTop, {112, 22, 34, 255});
    DrawTriangle(mBack,
                 TransformPoint(pos, {15.f, gape * 0.45f}, angle),
                 TransformPoint(pos, {15.f, -gape * 0.45f}, angle),
                 {185, 52, 68, 255});

    if (snakeMouthOpen > 0.28f) {
        DrawTriangle(TransformPoint(pos, {12.5f, -gape * 0.55f}, angle),
                     TransformPoint(pos, {14.8f, -gape * 0.12f}, angle),
                     TransformPoint(pos, {15.8f, -gape * 0.72f}, angle), RAYWHITE);
        DrawTriangle(TransformPoint(pos, {12.5f, gape * 0.55f}, angle),
                     TransformPoint(pos, {15.8f, gape * 0.72f}, angle),
                     TransformPoint(pos, {14.8f, gape * 0.12f}, angle), RAYWHITE);
    }
}

void DrawSnakeHeadDetails(Vector2 pos, float angle, float angleDeg, int skin) {
    // Soft light and shadow across the skull
    DrawCircleV(TransformPoint(pos, {4.5f, -3.5f}, angle), 8.2f, WithAlpha(palBodyLight[skin], 95));
    DrawCircleV(TransformPoint(pos, {-1.5f, 4.5f}, angle), 7.8f, WithAlpha(palBodyDark[skin], 80));

    // Layered head scales
    DrawScaleSprite(TransformPoint(pos, {-4.5f, -5.2f}, angle), 9.5f, 8.2f, angleDeg, palBodyBase[skin]);
    DrawScaleSprite(TransformPoint(pos, {-4.5f, 5.2f}, angle), 9.5f, 8.2f, angleDeg, palBodyBase[skin]);
    DrawScaleSprite(TransformPoint(pos, {1.5f, -6.5f}, angle), 8.8f, 7.2f, angleDeg, palBodyLight[skin]);
    DrawScaleSprite(TransformPoint(pos, {1.5f, 6.5f}, angle), 8.8f, 7.2f, angleDeg, palBodyBase[skin]);
    DrawScaleSprite(TransformPoint(pos, {2.f, 0.f}, angle), 11.f, 9.2f, angleDeg, palHeadBase[skin]);
    DrawScaleSprite(TransformPoint(pos, {9.2f, 0.f}, angle), 8.8f, 7.8f, angleDeg, palBodyLight[skin]);

    // Crown diamond marking
    DrawTriangle(TransformPoint(pos, {7.8f, 0.f}, angle),
                 TransformPoint(pos, {-6.2f, -6.2f}, angle),
                 TransformPoint(pos, {-6.2f, 6.2f}, angle),
                 WithAlpha(palHeadMark[skin], 195));
    DrawTriangle(TransformPoint(pos, {3.8f, 0.f}, angle),
                 TransformPoint(pos, {-4.5f, -3.2f}, angle),
                 TransformPoint(pos, {-4.5f, 3.2f}, angle),
                 WithAlpha(palPatternAccent[skin], 130));

    // Specular snout highlights and nostrils
    DrawCircleV(TransformPoint(pos, {10.5f, -2.5f}, angle), 3.4f, {255, 255, 240, 88});
    DrawCircleV(TransformPoint(pos, {6.5f, -4.5f}, angle), 2.2f, {255, 255, 245, 72});
    DrawCircleV(TransformPoint(pos, {15.5f, -3.2f}, angle), 1.35f, {14, 18, 14, 225});
    DrawCircleV(TransformPoint(pos, {15.5f, 3.2f}, angle), 1.35f, {14, 18, 14, 225});
}

void DrawSnakeEyes(Vector2 pos, float angle, int skin, Color contour) {
    const float eyeOffsets[2] = {-7.6f, 7.6f};
    for (int e = 0; e < 2; e++) {
        Vector2 eyePos = TransformPoint(pos, {6.6f, eyeOffsets[e]}, angle);
        DrawCircleV(eyePos, 5.1f, contour);
        DrawCircleV(TransformPoint(pos, {6.8f, eyeOffsets[e] * 0.88f}, angle), 4.8f, palBodyDark[skin]);

        if (!snakeAlive) {
            // X-shaped knocked-out eyes
            DrawCircleV(eyePos, 4.0f, BlendColor(palIris[skin], GRAY, 0.35f));
            DrawLineEx(TransformPoint(eyePos, {-2.2f, -2.2f}, angle),
                       TransformPoint(eyePos, {2.2f, 2.2f}, angle), 1.8f, palPupil[skin]);
            DrawLineEx(TransformPoint(eyePos, {-2.2f, 2.2f}, angle),
                       TransformPoint(eyePos, {2.2f, -2.2f}, angle), 1.8f, palPupil[skin]);
        } else if (snakeBlinkAmount > 0.65f) {
            // Closed blinking eyelid
            DrawCircleV(eyePos, 4.1f, palHeadBase[skin]);
            DrawLineEx(TransformPoint(eyePos, {-3.4f, 0.f}, angle),
                       TransformPoint(eyePos, {3.4f, 0.f}, angle), 1.5f, contour);
        } else {
            // Open eye with vertical slit pupil and shine dots
            DrawCircleV(eyePos, 4.1f, palIris[skin]);
            DrawCircleV(eyePos, 2.7f, {255, 240, 145, 110});
            DrawLineEx(TransformPoint(eyePos, {0.f, -3.1f}, angle),
                       TransformPoint(eyePos, {0.f, 3.1f}, angle), 1.95f, palPupil[skin]);
            DrawCircleV(eyePos, 1.45f, palPupil[skin]);
            DrawCircleV(TransformPoint(eyePos, {1.4f, -1.5f}, angle), 1.25f, WHITE);
            DrawCircleV(TransformPoint(eyePos, {-1.1f, 1.3f}, angle), 0.7f, {255, 255, 255, 190});

            if (snakeBlinkAmount > 0.05f) {
                float lidR = 4.2f * snakeBlinkAmount;
                float lidOffset = 4.f - lidR;
                if (e == 0) lidOffset = -4.f + lidR;
                DrawCircleV(TransformPoint(eyePos, {0.f, lidOffset}, angle), lidR, palHeadBase[skin]);
            }
        }
    }
}

void DrawSnakeHead(int skin) {
    Vector2 pos = {spineX[0], spineY[0]};
    float angle = atan2f(spineTanY[0], spineTanX[0]);
    float angleDeg = angle * RAD2DEG_F;
    Color contour = BlendColor(palBodyDark[skin], BLACK, 0.42f);

    DrawShadowSprite({pos.x + 5.f, pos.y + 7.f}, 44.f, 36.f, 0.50f);
    DrawSnakeTongue(pos, angle, skin);
    DrawSnakeMouth(pos, angle);
    DrawHeadBaseShape(pos, angle, 2.0f, contour);
    DrawHeadBaseShape(pos, angle, 0.0f, palHeadBase[skin]);
    DrawSnakeHeadDetails(pos, angle, angleDeg, skin);
    DrawSnakeEyes(pos, angle, skin, contour);
}

// ============================================================================
// 5. Snake Body Drawing Helpers
// ============================================================================

void DrawSnakeShadow() {
    for (int i = spineCount - 1; i >= 0; i -= 2) {
        float sSize = spineRadius[i] * 2.6f;
        DrawShadowSprite({spineX[i] + 4.5f, spineY[i] + 6.5f}, sSize, sSize * 0.92f, 0.36f);
    }
}

void DrawSnakeOutlineAndBase(int skin, Color contour) {
    for (int i = spineCount - 1; i >= 0; i--) {
        DrawCircleV({spineX[i], spineY[i]}, spineRadius[i] + 1.85f, contour);
    }

    for (int i = spineCount - 1; i >= 0; i--) {
        float r = spineRadius[i];
        DrawCircleV({spineX[i] + 1.4f, spineY[i] + 1.8f}, r * 0.98f, palBelly[skin]);
        DrawCircleV({spineX[i], spineY[i]}, r * 0.96f, palBodyDark[skin]);
        DrawCircleV({spineX[i] - 0.8f, spineY[i] - 0.8f}, r * 0.88f, palBodyBase[skin]);
    }
}

void DrawSnakeScales(int skin) {
    const float scaleStepPx = 5.4f;
    float nextArc = spineArc[spineCount - 1];
    int rowIdx = 0;

    for (int i = spineCount - 1; i >= 0; i--) {
        if (spineArc[i] > nextArc + 0.5f && i != 0) continue;
        nextArc = spineArc[i] - scaleStepPx;

        float angleDeg = atan2f(spineTanY[i], spineTanX[i]) * RAD2DEG_F;
        float r = spineRadius[i];
        bool isStagger = (rowIdx % 2 == 1);

        float bandWave = sinf(spineArc[i] * 0.088f);
        bool isDarkBand = (bandWave > 0.36f);
        bool isAccentRim = (bandWave > 0.14f && bandWave <= 0.36f);

        Color dorsalCol = palBodyBase[skin];
        if (isDarkBand) dorsalCol = palPatternDark[skin];
        else if (isAccentRim) dorsalCol = palPatternAccent[skin];

        Color flankColTop = palBodyLight[skin];
        Color flankColBot = palBodyDark[skin];
        if (isDarkBand) {
            flankColTop = BlendColor(palPatternDark[skin], palBodyLight[skin], 0.32f);
            flankColBot = BlendColor(palPatternDark[skin], palBodyDark[skin], 0.4f);
        }

        float sLen = MaxFloat(5.5f, r * 0.95f);
        float sWid = MaxFloat(4.5f, r * 0.72f);

        if (r > 6.2f) {
            if (isStagger) {
                DrawScaleSprite({spineX[i] + spineNormX[i] * (r * 0.46f), spineY[i] + spineNormY[i] * (r * 0.46f)},
                                sLen * 0.92f, sWid * 0.85f, angleDeg, flankColTop);
                DrawScaleSprite({spineX[i] - spineNormX[i] * (r * 0.46f), spineY[i] - spineNormY[i] * (r * 0.46f)},
                                sLen * 0.92f, sWid * 0.85f, angleDeg, flankColBot);
                DrawScaleSprite({spineX[i], spineY[i]}, sLen * 0.96f, sWid * 0.95f, angleDeg, dorsalCol);
            } else {
                DrawScaleSprite({spineX[i] + spineNormX[i] * (r * 0.56f), spineY[i] + spineNormY[i] * (r * 0.56f)},
                                sLen * 0.84f, sWid * 0.76f, angleDeg, BlendColor(palBodyLight[skin], palBelly[skin], 0.25f));
                DrawScaleSprite({spineX[i] - spineNormX[i] * (r * 0.56f), spineY[i] - spineNormY[i] * (r * 0.56f)},
                                sLen * 0.84f, sWid * 0.76f, angleDeg, palBodyDark[skin]);
                DrawScaleSprite({spineX[i], spineY[i]}, sLen * 1.05f, sWid * 1.02f, angleDeg, dorsalCol);
            }
        } else {
            DrawScaleSprite({spineX[i], spineY[i]}, sLen * 1.15f, sWid * 1.08f, angleDeg, dorsalCol);
        }

        rowIdx++;
    }
}

void DrawSnakeHighlightAndBulges() {
    // Glossy sunlit stripe along the snake's back
    for (int i = spineCount - 1; i > 0; i--) {
        Vector2 ha = {spineX[i] - spineRadius[i] * 0.34f, spineY[i] - spineRadius[i] * 0.38f};
        Vector2 hb = {spineX[i - 1] - spineRadius[i - 1] * 0.34f, spineY[i - 1] - spineRadius[i - 1] * 0.38f};
        float thick = MaxFloat(1.2f, spineRadius[i] * 0.26f);
        DrawLineEx(ha, hb, thick, {255, 255, 238, 62});
        DrawLineEx({ha.x - 0.5f, ha.y - 0.5f}, {hb.x - 0.5f, hb.y - 0.5f},
                   thick * 0.42f, {255, 255, 255, 75});
    }

    // Soft highlight glow on moving food bulges
    for (int b = 0; b < MAX_BULGES; b++) {
        if (!bulgeActive[b]) continue;
        float target = bulgeProgress[b];
        for (int i = 0; i < spineCount; i++) {
            if (fabsf(spineSegIdx[i] - target) < 0.16f) {
                DrawGlowSprite({spineX[i] - 3.f, spineY[i] - 4.f},
                               spineRadius[i] * 1.7f, {255, 255, 225, 75});
                break;
            }
        }
    }
}

void DrawRealisticSnake() {
    if (snakeLen < 2) return;

    BuildSnakeSpine();
    if (spineCount < 2) return;

    int skin = ValidSkinIndex(snakeSkin);
    Color contour = BlendColor(palBodyDark[skin], BLACK, 0.42f);

    DrawSnakeShadow();
    DrawSnakeOutlineAndBase(skin, contour);
    DrawSnakeScales(skin);
    DrawSnakeHighlightAndBulges();
    DrawSnakeHead(skin);
}

// ============================================================================
// 6. Rocks, Food, Sunlight, Fireflies, and Particle Effects
// ============================================================================

void DrawObstacles() {
    for (int i = 0; i < activeObsCount; i++) {
        float cx = 0.f;
        float cy = 0.f;
        GridToWorldCenter(obsX[i], obsY[i], cx, cy);

        bool bumped = (gameOver && deathTimer < 0.4f && snakeCrashedObs == i);
        if (bumped) {
            cx += sinf(deathTimer * 52.f) * expf(-deathTimer * 8.f) * 4.5f;
        }

        DrawShadowSprite({cx + 4.f, cy + 6.f}, 44.f, 36.f, 0.55f);
        Rectangle src = {0.f, 0.f, static_cast<float>(rockTex.width), static_cast<float>(rockTex.height)};
        float size = CELL_SIZE + 6.f;
        Rectangle dst = {cx, cy, size, size};
        DrawTexturePro(rockTex, src, dst, {size * 0.5f, size * 0.5f}, 0.f, WHITE);
    }
}

void DrawBonusFruitAura(Vector2 drawPos, float popIn) {
    float aura = 64.f + sinf(totalTime * 6.5f) * 10.f;
    DrawGlowSprite(drawPos, aura * popIn, {255, 215, 72, 130});

    float totalSteps = MaxFloat(1.f, static_cast<float>(foodStepsTotal));
    float ratio = Clamp01(foodStepsLeft / totalSteps);
    Color ringCol = {255, 224, 96, 225};
    if (ratio < 0.25f) {
        ringCol = {255, 86, 66, 235};
    }

    DrawRing(drawPos, 19.f, 22.f, -90.f, -90.f + ratio * 360.f, 36, ringCol);
    DrawRing(drawPos, 19.f, 22.f, -90.f + ratio * 360.f, 270.f, 36, {0, 0, 0, 75});

    for (int k = 0; k < 3; k++) {
        float a = totalTime * 3.1f + k * (2.f * PI_F / 3.f);
        Vector2 sp = {drawPos.x + cosf(a) * 20.f, drawPos.y + sinf(a) * 14.f};
        DrawGlowSprite(sp, 11.f, {255, 250, 190, 210});
    }
}

void DrawFoodItem() {
    if (!foodActive) return;

    float cx = 0.f;
    float cy = 0.f;
    GridToWorldCenter(foodX, foodY, cx, cy);
    bool isBonus = (foodType == FOOD_BONUS);

    float s = foodSpawnAnim;
    float bounceScale = 1.f;
    if (s < 1.f) {
        bounceScale = 1.f + sinf(s * PI_F * 1.45f) * (1.f - s) * 0.45f;
    }
    float popIn = MinFloat(1.f, s * 1.35f) * bounceScale;

    float bobRate = 3.4f;
    float bobAmp = 1.5f;
    float pulseAmp = 0.04f;
    float pulseRate = 3.4f;
    if (isBonus) {
        bobRate = 5.2f;
        bobAmp = 2.6f;
        pulseAmp = 0.08f;
        pulseRate = 6.0f;
    }

    float bob = sinf(totalTime * bobRate) * bobAmp;
    float pulse = 1.f + sinf(totalTime * pulseRate) * pulseAmp;

    float shadowScale = 1.f - (bob * 0.04f);
    DrawShadowSprite({cx + 2.f, cy + 10.f},
                     30.f * shadowScale * popIn, 16.f * shadowScale * popIn, 0.52f);

    Vector2 drawPos = {cx, cy + bob};
    if (isBonus) {
        DrawBonusFruitAura(drawPos, popIn);
    } else {
        DrawGlowSprite(drawPos, 42.f * popIn, {255, 110, 82, 55});
    }

    Texture2D tex = appleTex;
    float extraSize = 4.f;
    float swayAmp = 3.5f;
    if (isBonus) {
        tex = bonusTex;
        extraSize = 6.f;
        swayAmp = 6.f;
    }
    float drawSize = (CELL_SIZE + extraSize) * popIn * pulse;
    float swayDeg = sinf(totalTime * 2.8f) * swayAmp;

    Rectangle src = {0.f, 0.f, static_cast<float>(tex.width), static_cast<float>(tex.height)};
    Rectangle dst = {drawPos.x, drawPos.y, drawSize, drawSize};
    DrawTexturePro(tex, src, dst, {drawSize * 0.5f, drawSize * 0.5f}, swayDeg, WHITE);
}

void DrawDappledSunlight() {
    float drift = sinf(totalTime * 0.25f) * 22.f;
    for (int i = 0; i < 3; i++) {
        float x = 140.f + i * 270.f + drift * (0.7f + i * 0.2f);
        DrawTriangle({x, static_cast<float>(HUD_HEIGHT)}, {x - 160.f, static_cast<float>(WINDOW_HEIGHT)},
                     {x + 95.f, static_cast<float>(HUD_HEIGHT)}, {255, 248, 200, 10});
        DrawTriangle({x + 95.f, static_cast<float>(HUD_HEIGHT)}, {x - 160.f, static_cast<float>(WINDOW_HEIGHT)},
                     {x - 50.f, static_cast<float>(WINDOW_HEIGHT)}, {255, 248, 200, 10});
    }

    for (int i = 0; i < MAX_FIREFLIES; i++) {
        float pulse = 0.35f + 0.65f * (0.5f + 0.5f * sinf(flyPhase[i] * 2.4f));
        unsigned char aGlow = static_cast<unsigned char>(pulse * 125.f);
        unsigned char aCore = static_cast<unsigned char>(pulse * 220.f);
        DrawGlowSprite({flyX[i], flyY[i]}, flySize[i] * 8.5f, {255, 242, 160, aGlow});
        DrawCircleV({flyX[i], flyY[i]}, flySize[i] * 0.62f, {255, 252, 210, aCore});
    }
}

void DrawFX() {
    for (int i = 0; i < MAX_SHOCKWAVES; i++) {
        if (!waveActive[i]) continue;
        float t = waveLife[i] / waveMaxLife[i];
        Color c = WithAlpha(waveColor[i], static_cast<unsigned char>(t * 210.f));
        DrawRing({waveX[i], waveY[i]}, MaxFloat(0.f, waveRadius[i] - 4.f * t - 1.f),
                 waveRadius[i], 0.f, 360.f, 36, c);
    }

    for (int i = 0; i < MAX_PARTICLES; i++) {
        if (!partActive[i]) continue;
        float t = Clamp01(partLife[i] / partMaxLife[i]);
        Color c = WithAlpha(partColor[i], static_cast<unsigned char>(t * 255.f));
        float sz = partSize[i] * (0.4f + 0.6f * t);

        if (partShape[i] == 0) {
            DrawCircleV({partX[i], partY[i]}, sz, c);
        } else if (partShape[i] == 1) {
            DrawPoly({partX[i], partY[i]}, 4, sz * 1.25f, partRot[i], c);
        } else {
            DrawGlowSprite({partX[i], partY[i]}, sz * 3.8f,
                           WithAlpha(partColor[i], static_cast<unsigned char>(t * 170.f)));
            DrawCircleV({partX[i], partY[i]}, sz * 0.65f, c);
        }
    }

    for (int i = 0; i < MAX_POPUPS; i++) {
        if (!popupActive[i]) continue;
        float t = Clamp01(popupLife[i] / popupMaxLife[i]);
        unsigned char alpha = static_cast<unsigned char>(SmoothStep(0.f, 0.35f, t) * 255.f);
        int w = MeasureText(popupText[i].c_str(), popupFontSize[i]);
        int tx = static_cast<int>(popupX[i] - w * 0.5f);
        int ty = static_cast<int>(popupY[i]);
        DrawText(popupText[i].c_str(), tx + 1, ty + 2, popupFontSize[i],
                 {0, 0, 0, static_cast<unsigned char>(alpha * 0.72f)});
        DrawText(popupText[i].c_str(), tx, ty, popupFontSize[i], WithAlpha(popupColor[i], alpha));
    }
}

// ============================================================================
// 7. Top HUD Bar Drawing
// ============================================================================

void DrawBonusBar(int centerX) {
    float totalSteps = MaxFloat(1.f, static_cast<float>(foodStepsTotal));
    float ratio = Clamp01(foodStepsLeft / totalSteps);
    string title = "GOLDEN FRUIT +30";
    DrawText(title.c_str(), centerX - MeasureText(title.c_str(), 14) / 2, 16,
             14, {255, 226, 102, 255});

    float barW = 190.f;
    Rectangle bg = {centerX - barW * 0.5f, 38.f, barW, 11.f};
    DrawRectangleRounded(bg, 0.6f, 8, {42, 38, 24, 255});

    Color fillCol = {255, 206, 62, 255};
    if (ratio < 0.25f) fillCol = {255, 92, 68, 255};

    DrawRectangleRounded({bg.x + 2.f, bg.y + 2.f, (barW - 4.f) * ratio, bg.height - 4.f},
                         0.6f, 8, fillCol);
}

void DrawHUD() {
    DrawRectangleGradientV(0, 0, WINDOW_WIDTH, HUD_HEIGHT,
                           {24, 34, 24, 255}, {16, 24, 18, 255});
    DrawRectangle(0, HUD_HEIGHT - 3, WINDOW_WIDTH, 3, {68, 92, 62, 255});
    DrawRectangle(0, HUD_HEIGHT - 1, WINDOW_WIDTH, 1, {12, 18, 12, 255});

    if (hudFlash > 0.01f) {
        DrawRectangle(0, 0, WINDOW_WIDTH, HUD_HEIGHT - 3,
                      {255, 224, 112, static_cast<unsigned char>(hudFlash * 36.f)});
    }

    int centerX = WINDOW_WIDTH / 2;
    int skin = ValidSkinIndex(snakeSkin);

    DrawCircle(28, 36, 15, {38, 52, 38, 255});
    DrawCircleLines(28, 36, 15, WithAlpha(palSwatch[skin], 220));
    DrawCircle(28, 36, 7, palSwatch[skin]);
    DrawCircle(26, 33, 2, {255, 255, 255, 160});

    DrawText(snakeName.c_str(), 52, 14, 18, {216, 232, 212, 255});
    int scoreFont = static_cast<int>(26.f + snakeScorePulse * 8.f);
    Color scoreCol = WHITE;
    if (snakeScorePulse > 0.1f) scoreCol = {255, 232, 112, 255};
    DrawText("SCORE", 52, 42, 12, {148, 174, 144, 255});
    DrawText(IntToStr(snakeScore).c_str(), 100, 35 - static_cast<int>(snakeScorePulse * 4.f), scoreFont, scoreCol);

    if (HasActiveBonusFood()) {
        DrawBonusBar(centerX);
    } else if (snakeCombo >= 2 && snakeComboTimer > 0.f) {
        float ratio = Clamp01(snakeComboTimer / comboMaxTime);
        string cTxt = "COMBO x" + IntToStr(snakeCombo);
        DrawText(cTxt.c_str(), centerX - MeasureText(cTxt.c_str(), 18) / 2, 15, 18, {255, 212, 86, 255});
        float barW = 150.f;
        Rectangle bg = {centerX - barW * 0.5f, 40.f, barW, 8.f};
        DrawRectangleRounded(bg, 0.6f, 6, {42, 52, 40, 255});
        DrawRectangleRounded({bg.x + 1.f, bg.y + 1.f, (barW - 2.f) * ratio, bg.height - 2.f},
                             0.6f, 6, {255, 196, 54, 255});
    } else {
        string hint = "WASD / Arrows: Move   |   P / Space: Pause   |   X: End";
        DrawText(hint.c_str(), centerX - MeasureText(hint.c_str(), 13) / 2, 30, 13, {150, 174, 146, 195});
    }

    Rectangle appleSrc = {0.f, 0.f, static_cast<float>(appleTex.width), static_cast<float>(appleTex.height)};
    DrawTexturePro(appleTex, appleSrc, {WINDOW_WIDTH - 280.f, 20.f, 30.f, 30.f}, {0, 0}, 0.f, WHITE);
    string appleTxt = IntToStr(snakeApples + snakeBonus);
    DrawText(appleTxt.c_str(), WINDOW_WIDTH - 246, 25, 20, {236, 240, 232, 255});

    string hsTxt = "BEST " + IntToStr(highScore);
    DrawText(hsTxt.c_str(), WINDOW_WIDTH - 196, 25, 20, {255, 214, 88, 255});

    if (gameScreen == SCREEN_PLAYING || gameScreen == SCREEN_PAUSED) {
        string pauseIcon = "||";
        if (gameScreen == SCREEN_PAUSED) pauseIcon = ">";
        if (DrawGlassButton({WINDOW_WIDTH - 56.f, 18.f, 38.f, 36.f},
                            pauseIcon, {42, 62, 44, 220}, 16, false)) {
            uiTogglePause = true;
            uiClicked = true;
        }
    }
}

// ============================================================================
// 8. Menu Screen Drawing Helpers
// ============================================================================

void HandleMenuTextInput() {
    int key = GetCharPressed();
    int len = static_cast<int>(strlen(nameBuffer));
    while (key > 0) {
        if (key >= 32 && key <= 125 && len < 16) {
            nameBuffer[len] = static_cast<char>(key);
            nameBuffer[len + 1] = '\0';
            len++;
        }
        key = GetCharPressed();
    }
    if (IsKeyPressed(KEY_BACKSPACE) && len > 0) {
        nameBuffer[len - 1] = '\0';
    }
}

void DrawNameInputBox(Rectangle rect, string text, Color accentColor) {
    DrawRectangleRounded(rect, 0.22f, 8, {38, 54, 40, 248});
    DrawRectangleRoundedLinesEx(rect, 0.22f, 8, 2.2f, accentColor);
    DrawText(text.c_str(), static_cast<int>(rect.x) + 12, static_cast<int>(rect.y) + 10, 19, WHITE);

    if (fmodf(totalTime, 1.0f) < 0.55f) {
        int tw = MeasureText(text.c_str(), 19);
        DrawRectangle(static_cast<int>(rect.x) + 14 + tw, static_cast<int>(rect.y) + 9, 2, 22, accentColor);
    }
}

void DrawPlayerMenuSection(float colX, float& y, float colW, float gap) {
    string sub = "High Score: " + IntToStr(highScore) + "   |   " + GetSkinName(selectedSkin);
    DrawText(sub.c_str(), WINDOW_WIDTH / 2 - MeasureText(sub.c_str(), 15) / 2, static_cast<int>(y) - 4, 15,
             {245, 214, 106, 240});
    y += 22.f;

    DrawText("PLAYER NAME", static_cast<int>(colX), static_cast<int>(y), 13, {168, 196, 162, 255});
    Rectangle nameBox = {colX, y + 18.f, colW, 40.f};
    DrawNameInputBox(nameBox, nameBuffer, palSwatch[ValidSkinIndex(selectedSkin)]);
    y += 72.f;

    DrawText("SNAKE SPECIES", static_cast<int>(colX), static_cast<int>(y), 13, {168, 196, 162, 255});
    float bw3 = (colW - gap * 2.f) / 3.f;
    for (int s = 0; s < SKIN_COUNT; s++) {
        bool selected = (selectedSkin == s);
        Rectangle sr = {colX + (bw3 + gap) * s, y + 18.f, bw3, 38.f};

        string label = "Coral";
        if (s == 0) label = "Viper";
        else if (s == 1) label = "Python";

        Color btnCol = {44, 56, 46, 235};
        if (selected) btnCol = BlendColor(palBodyBase[s], {24, 34, 26, 255}, 0.25f);

        if (DrawGlassButton(sr, label, btnCol, 16, selected)) {
            selectedSkin = s;
            snakeSkin = s;
            uiClicked = true;
        }
        DrawCircle(static_cast<int>(sr.x) + 16, static_cast<int>(sr.y + sr.height * 0.5f), 6.f, palSwatch[s]);
    }
    y += 72.f;
}

void DrawDifficultyRow(float colX, float& y, float colW, float gap) {
    DrawText("DIFFICULTY", static_cast<int>(colX), static_cast<int>(y), 13, {168, 196, 162, 255});
    float bw = (colW - gap * 2.f) / 3.f;

    Color easyCol = {44, 56, 46, 235};
    if (selectedDiff == 1) easyCol = {56, 138, 72, 245};
    if (DrawGlassButton({colX, y + 18.f, bw, 38.f}, "Easy", easyCol, 17, selectedDiff == 1)) {
        selectedDiff = 1;
        uiClicked = true;
    }

    Color normCol = {44, 56, 46, 235};
    if (selectedDiff == 2) normCol = {196, 128, 34, 245};
    if (DrawGlassButton({colX + bw + gap, y + 18.f, bw, 38.f}, "Normal", normCol, 17, selectedDiff == 2)) {
        selectedDiff = 2;
        uiClicked = true;
    }

    Color hardCol = {44, 56, 46, 235};
    if (selectedDiff == 3) hardCol = {186, 54, 48, 245};
    if (DrawGlassButton({colX + (bw + gap) * 2.f, y + 18.f, bw, 38.f}, "Hard", hardCol, 17, selectedDiff == 3)) {
        selectedDiff = 3;
        uiClicked = true;
    }

    y += 72.f;
}

void DrawMenuToggles(float colX, float& y, float halfW, float gap) {
    string obsLabel = "Rocks: " + IntToStr(obsCount);
    if (DrawGlassButton({colX, y, halfW, 38.f}, obsLabel, {64, 72, 66, 240}, 17, false)) {
        if (obsCount == 0) obsCount = 1;
        else if (obsCount == 1) obsCount = 6;
        else if (obsCount == 6) obsCount = 12;
        else obsCount = 0;
        uiClicked = true;
    }

    string soundLabel = "Sound: OFF";
    Color soundCol = {54, 58, 56, 235};
    if (soundEnabled) {
        soundLabel = "Sound: ON";
        soundCol = {42, 108, 122, 240};
    }
    if (DrawGlassButton({colX + halfW + gap, y, halfW, 38.f}, soundLabel, soundCol, 17, false)) {
        soundEnabled = !soundEnabled;
        uiClicked = true;
    }

    y += 54.f;
}

void DrawMenuOverlay() {
    DrawRectangle(0, 0, WINDOW_WIDTH, WINDOW_HEIGHT, {10, 18, 12, 122});

    float panelW = 592.f;
    float panelH = 506.f;
    float px = (WINDOW_WIDTH - panelW) * 0.5f;
    float py = (WINDOW_HEIGHT - panelH) * 0.5f + 4.f;
    Rectangle panel = {px, py, panelW, panelH};

    DrawRectangleRounded({px + 6.f, py + 10.f, panelW, panelH}, 0.06f, 12, {0, 0, 0, 125});
    DrawRectangleRounded(panel, 0.06f, 12, {20, 30, 22, 232});
    DrawRectangleRoundedLinesEx(panel, 0.06f, 12, 2.f, {92, 146, 86, 175});
    DrawRectangleRounded({px + 28.f, py + 12.f, panelW - 56.f, 4.f}, 0.8f, 6, {88, 194, 102, 180});

    string title = "SERPENT MEADOW";
    int tw = MeasureText(title.c_str(), 42);
    DrawText(title.c_str(), WINDOW_WIDTH / 2 - tw / 2 + 2, static_cast<int>(py) + 26, 42, {0, 0, 0, 165});
    DrawText(title.c_str(), WINDOW_WIDTH / 2 - tw / 2, static_cast<int>(py) + 24, 42, {166, 240, 138, 255});

    float colX = px + 44.f;
    float colW = panelW - 88.f;
    float gap = 12.f;
    float halfW = (colW - gap) * 0.5f;
    float y = py + 82.f;

    HandleMenuTextInput();
    DrawPlayerMenuSection(colX, y, colW, gap);
    DrawDifficultyRow(colX, y, colW, gap);
    DrawMenuToggles(colX, y, halfW, gap);

    string legend = "Orchard Apple: +10   |   Golden Fruit: +30 (timed)   |   Combos multiply!";
    DrawText(legend.c_str(), WINDOW_WIDTH / 2 - MeasureText(legend.c_str(), 13) / 2,
             static_cast<int>(y), 13, {186, 206, 182, 210});
    y += 28.f;

    bool clickedStart = DrawGlassButton({WINDOW_WIDTH * 0.5f - 145.f, y, 290.f, 54.f},
                                        "START GAME", {44, 152, 74, 255}, 23, true);
    if (clickedStart || IsKeyPressed(KEY_ENTER)) {
        uiStartGame = true;
    }
}

// ============================================================================
// 9. Pause and Game Over Overlays
// ============================================================================

void DrawPauseOverlay() {
    DrawRectangle(0, HUD_HEIGHT, WINDOW_WIDTH, WINDOW_HEIGHT - HUD_HEIGHT, {8, 14, 10, 148});

    float pw = 340.f;
    float ph = 220.f;
    float px = (WINDOW_WIDTH - pw) * 0.5f;
    float py = (WINDOW_HEIGHT - ph) * 0.5f + 24.f;
    DrawRectangleRounded({px, py, pw, ph}, 0.09f, 12, {22, 34, 24, 240});
    DrawRectangleRoundedLinesEx({px, py, pw, ph}, 0.09f, 12, 2.f, {112, 178, 104, 180});

    string t = "PAUSED";
    DrawText(t.c_str(), WINDOW_WIDTH / 2 - MeasureText(t.c_str(), 36) / 2,
             static_cast<int>(py) + 28, 36, {176, 240, 148, 255});

    if (DrawGlassButton({px + 50.f, py + 92.f, pw - 100.f, 46.f}, "Resume", {46, 142, 74, 255}, 20, true)) {
        uiTogglePause = true;
        uiClicked = true;
    }
    if (DrawGlassButton({px + 50.f, py + 150.f, pw - 100.f, 46.f}, "Main Menu", {68, 78, 86, 240}, 20, false)) {
        uiBackToMenu = true;
        uiClicked = true;
    }
}

void DrawGameOverOverlay() {
    float fade = SmoothStep(0.f, 0.45f, deathTimer);
    DrawRectangle(0, 0, WINDOW_WIDTH, WINDOW_HEIGHT, {10, 10, 12, static_cast<unsigned char>(fade * 172.f)});

    float pw = 460.f;
    float ph = 356.f;
    float px = (WINDOW_WIDTH - pw) * 0.5f;
    float py = (WINDOW_HEIGHT - ph) * 0.5f + 20.f - (1.f - fade) * 18.f;
    Rectangle panel = {px, py, pw, ph};

    Color borderCol = {210, 82, 72, 200};
    string title = "GAME OVER";
    Color titleCol = {242, 92, 82, 255};
    if (newHighScore) {
        borderCol = {255, 214, 86, 220};
        title = "NEW RECORD!";
        titleCol = {255, 224, 96, 255};
    }

    DrawRectangleRounded({px + 5.f, py + 8.f, pw, ph}, 0.07f, 12, {0, 0, 0, static_cast<unsigned char>(fade * 130.f)});
    DrawRectangleRounded(panel, 0.07f, 12, {24, 28, 24, static_cast<unsigned char>(fade * 240.f)});
    DrawRectangleRoundedLinesEx(panel, 0.07f, 12, 2.f, borderCol);

    DrawText(title.c_str(), WINDOW_WIDTH / 2 - MeasureText(title.c_str(), 42) / 2, static_cast<int>(py) + 28, 42, titleCol);

    string finalLine = snakeName + "   |   Score: " + IntToStr(snakeScore);
    DrawText(finalLine.c_str(), WINDOW_WIDTH / 2 - MeasureText(finalLine.c_str(), 22) / 2,
             static_cast<int>(py) + 86, 22, RAYWHITE);

    float cardGap = 12.f;
    float cw = (pw - 64.f - cardGap * 2.f) / 3.f;
    float cy = py + 132.f;

    int bestCombo = 1;
    if (snakeMaxCombo > 1) bestCombo = snakeMaxCombo;

    string labels[3] = {"BEST", "LENGTH", "MAX COMBO"};
    string vals[3] = {
        IntToStr(highScore),
        IntToStr(snakeLen),
        "x" + IntToStr(bestCombo)
    };
    Color valCols[3] = {{255, 218, 92, 255}, {154, 232, 134, 255}, {132, 216, 250, 255}};

    for (int i = 0; i < 3; i++) {
        Rectangle cr = {px + 32.f + (cw + cardGap) * i, cy, cw, 64.f};
        DrawRectangleRounded(cr, 0.2f, 8, {36, 44, 38, 235});
        DrawRectangleRoundedLinesEx(cr, 0.2f, 8, 1.f, {255, 255, 255, 36});
        DrawText(labels[i].c_str(), static_cast<int>(cr.x + (cr.width - MeasureText(labels[i].c_str(), 11)) * 0.5f),
                 static_cast<int>(cr.y) + 11, 11, {168, 184, 168, 255});
        DrawText(vals[i].c_str(), static_cast<int>(cr.x + (cr.width - MeasureText(vals[i].c_str(), 24)) * 0.5f),
                 static_cast<int>(cr.y) + 28, 24, valCols[i]);
    }

    bool replay = DrawGlassButton({px + 68.f, py + 220.f, pw - 136.f, 48.f},
                                  "PLAY AGAIN", {44, 148, 72, 255}, 21, true);
    if (replay || IsKeyPressed(KEY_ENTER)) {
        uiPlayAgain = true;
    }
    if (DrawGlassButton({px + 68.f, py + 280.f, pw - 136.f, 46.f},
                        "BACK TO MENU", {64, 76, 86, 240}, 19, false)) {
        uiBackToMenu = true;
        uiClicked = true;
    }
}

// ============================================================================
// 10. Public Entry Point: Render One Complete Frame
// ============================================================================

void RenderGameFrame() {
    uiStartGame = false;
    uiPlayAgain = false;
    uiBackToMenu = false;
    uiTogglePause = false;
    uiClicked = false;

    BeginDrawing();
    ClearBackground({16, 24, 16, 255});

    if (gameScreen == SCREEN_MENU) {
        // Static meadow background with drifting fireflies (no AI snake)
        DrawTexture(boardTex, 0, HUD_HEIGHT, WHITE);
        DrawDappledSunlight();
        DrawMenuOverlay();
        EndDrawing();
        return;
    }

    Camera2D cam = {0};
    cam.offset = {shakeOffsetX, shakeOffsetY};
    cam.target = {0.f, 0.f};
    cam.rotation = 0.f;
    cam.zoom = 1.f;

    BeginMode2D(cam);

    DrawTexture(boardTex, 0, HUD_HEIGHT, WHITE);
    DrawObstacles();
    DrawFoodItem();
    DrawRealisticSnake();
    DrawDappledSunlight();
    DrawFX();

    EndMode2D();

    DrawHUD();

    if (gameScreen == SCREEN_PAUSED) {
        DrawPauseOverlay();
    } else if (gameScreen == SCREEN_GAMEOVER) {
        DrawGameOverOverlay();
    }

    EndDrawing();
}
