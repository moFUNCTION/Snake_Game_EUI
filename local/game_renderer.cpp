#include "game_renderer.h"

#include <cmath>
#include <cstring>
#include <string>

// ============================================================================
// 1. Constants & Simple Data Structs for Smooth Snake Spine
// ============================================================================

static const float RAD2DEG_F = 57.2957795f;
static const float PI_F = 3.14159265f;
static const int SPINE_SUBDIV = 7;
static const int MAX_SPINE_POINTS = (MAX_SNAKE_LEN - 1) * SPINE_SUBDIV + 1;

struct SpinePoint {
    Vector2 pos;
    Vector2 tangent;
    Vector2 normal;
    float radius;
    float segIndex;
    float arcDist;
};

// Fixed-size array wrapper (simpler than std::vector for beginners)
struct SnakeSpine {
    SpinePoint points[MAX_SPINE_POINTS];
    int count;
};

// ============================================================================
// 2. Simple Math, Color, and Sprite Drawing Helpers
// ============================================================================

static float Clamp01(float v) {
    return ClampFloat(v, 0.f, 1.f);
}

static float SmoothStep(float edge0, float edge1, float x) {
    float t = Clamp01((x - edge0) / (edge1 - edge0));
    return t * t * (3.f - 2.f * t);
}

static Color WithAlpha(Color c, unsigned char a) {
    return Color{c.r, c.g, c.b, a};
}

static Color BlendColor(Color a, Color b, float t) {
    t = Clamp01(t);
    Color result;
    result.r = (unsigned char)(a.r + (b.r - a.r) * t);
    result.g = (unsigned char)(a.g + (b.g - a.g) * t);
    result.b = (unsigned char)(a.b + (b.b - a.b) * t);
    result.a = (unsigned char)(a.a + (b.a - a.a) * t);
    return result;
}

// Smooth curve point between p1 and p2 using neighbors p0 and p3
static Vector2 CatmullRom(Vector2 p0, Vector2 p1, Vector2 p2, Vector2 p3, float t) {
    float t2 = t * t;
    float t3 = t2 * t;
    Vector2 out;
    out.x = 0.5f * ((2.f * p1.x) +
                    (-p0.x + p2.x) * t +
                    (2.f * p0.x - 5.f * p1.x + 4.f * p2.x - p3.x) * t2 +
                    (-p0.x + 3.f * p1.x - 3.f * p2.x + p3.x) * t3);
    out.y = 0.5f * ((2.f * p1.y) +
                    (-p0.y + p2.y) * t +
                    (2.f * p0.y - 5.f * p1.y + 4.f * p2.y - p3.y) * t2 +
                    (-p0.y + 3.f * p1.y - 3.f * p2.y + p3.y) * t3);
    return out;
}

static Vector2 RotateLocal(Vector2 local, float angleRad) {
    float c = cosf(angleRad);
    float s = sinf(angleRad);
    return {local.x * c - local.y * s, local.x * s + local.y * c};
}

static Vector2 TransformPoint(Vector2 origin, Vector2 local, float angleRad) {
    Vector2 r = RotateLocal(local, angleRad);
    return {origin.x + r.x, origin.y + r.y};
}

static void DrawShadowSprite(const GameAssets& assets, Vector2 center, float w, float h, float alpha) {
    Rectangle src = {0.f, 0.f, (float)assets.shadowTex.width, (float)assets.shadowTex.height};
    Rectangle dst = {center.x, center.y, w, h};
    unsigned char a = (unsigned char)(Clamp01(alpha) * 255.f);
    DrawTexturePro(assets.shadowTex, src, dst, {w * 0.5f, h * 0.5f}, 0.f, Color{255, 255, 255, a});
}

static void DrawGlowSprite(const GameAssets& assets, Vector2 center, float size, Color tint) {
    Rectangle src = {0.f, 0.f, (float)assets.glowTex.width, (float)assets.glowTex.height};
    Rectangle dst = {center.x, center.y, size, size};
    DrawTexturePro(assets.glowTex, src, dst, {size * 0.5f, size * 0.5f}, 0.f, tint);
}

static void DrawScaleSprite(const GameAssets& assets, Vector2 center, float length, float width,
                            float angleDeg, Color tint) {
    Rectangle src = {0.f, 0.f, (float)assets.scaleTex.width, (float)assets.scaleTex.height};
    Rectangle dst = {center.x, center.y, width, length};
    DrawTexturePro(assets.scaleTex, src, dst, {width * 0.5f, length * 0.5f}, angleDeg + 90.f, tint);
}

// Draws a rounded button and returns true on the frame it is clicked
static bool DrawGlassButton(Rectangle rect, const char* text, Color baseColor,
                            int fontSize, bool highlighted) {
    Vector2 mouse = GetMousePosition();
    bool hovered = CheckCollisionPointRec(mouse, rect);
    bool pressed = hovered && IsMouseButtonDown(MOUSE_LEFT_BUTTON);

    float lift = 0.f;
    if (hovered && !pressed) lift = -2.f;
    else if (pressed) lift = 1.f;

    Rectangle r = {rect.x, rect.y + lift, rect.width, rect.height};

    unsigned char shadowAlpha = 80;
    if (hovered) shadowAlpha = 115;
    DrawRectangleRounded({r.x, r.y + 4.f, r.width, r.height}, 0.28f, 10, Color{0, 0, 0, shadowAlpha});

    Color fill = baseColor;
    if (hovered) fill = ColorBrightness(baseColor, 0.14f);
    if (pressed) fill = ColorBrightness(baseColor, -0.10f);
    DrawRectangleRounded(r, 0.28f, 10, fill);

    unsigned char shineAlpha = 24;
    if (hovered) shineAlpha = 42;
    DrawRectangleRounded({r.x + 3.f, r.y + 2.f, r.width - 6.f, r.height * 0.42f},
                         0.35f, 8, Color{255, 255, 255, shineAlpha});

    Color border = Color{255, 255, 255, 72};
    float borderWidth = 1.6f;
    if (highlighted) {
        border = Color{255, 224, 112, 235};
        borderWidth = 2.5f;
    } else if (hovered) {
        border = Color{240, 248, 235, 210};
    }
    DrawRectangleRoundedLinesEx(r, 0.28f, 10, borderWidth, border);

    int textW = MeasureText(text, fontSize);
    int tx = (int)(r.x + (r.width - textW) * 0.5f);
    int ty = (int)(r.y + (r.height - fontSize) * 0.5f);
    DrawText(text, tx + 1, ty + 2, fontSize, Color{0, 0, 0, 120});
    DrawText(text, tx, ty, fontSize, WHITE);

    return hovered && IsMouseButtonPressed(MOUSE_LEFT_BUTTON);
}

// ============================================================================
// 3. Smooth Snake Spine Builder (4 short steps)
// ============================================================================

static void FillControlPoints(const SnakeEntity& snake, const GameState& state, Vector2 ctrl[]) {
    float p = state.moveProgress;
    for (int i = 0; i < snake.length; i++) {
        Vector2 a = GridToWorldCenter(snake.prevSegments[i].x, snake.prevSegments[i].y);
        Vector2 b = GridToWorldCenter(snake.segments[i].x, snake.segments[i].y);
        ctrl[i].x = a.x + (b.x - a.x) * p;
        ctrl[i].y = a.y + (b.y - a.y) * p;
    }

    // Small head bounce back right after crashing
    if (!snake.alive && state.deathTimer < 0.45f) {
        float recoil = sinf(state.deathTimer * 28.f) * expf(-state.deathTimer * 6.5f) * 4.5f;
        ctrl[0].x -= cosf(snake.deathCauseAngle) * recoil;
        ctrl[0].y -= sinf(snake.deathCauseAngle) * recoil;
    }
}

static void SampleSmoothSpine(const Vector2 ctrl[], int count, SnakeSpine& spine) {
    Vector2 startExt = {
        ctrl[0].x + (ctrl[0].x - ctrl[1].x),
        ctrl[0].y + (ctrl[0].y - ctrl[1].y)
    };
    Vector2 endExt = {
        ctrl[count - 1].x + (ctrl[count - 1].x - ctrl[count - 2].x),
        ctrl[count - 1].y + (ctrl[count - 1].y - ctrl[count - 2].y)
    };

    spine.count = 0;
    for (int i = 0; i < count - 1; i++) {
        Vector2 p0 = startExt;
        if (i > 0) p0 = ctrl[i - 1];
        Vector2 p1 = ctrl[i];
        Vector2 p2 = ctrl[i + 1];
        Vector2 p3 = endExt;
        if (i + 2 < count) p3 = ctrl[i + 2];

        int steps = SPINE_SUBDIV;
        if (i == count - 2) steps = SPINE_SUBDIV + 1;

        for (int s = 0; s < steps; s++) {
            float t = (float)s / (float)SPINE_SUBDIV;
            SpinePoint sp = {};
            sp.pos = CatmullRom(p0, p1, p2, p3, t);
            sp.segIndex = (float)i + t;
            spine.points[spine.count] = sp;
            spine.count++;
        }
    }
}

static void ComputeSpineDirectionsAndLength(SnakeSpine& spine, Direction fallbackDir) {
    float totalArc = 0.f;
    for (int i = 0; i < spine.count; i++) {
        int prevIdx = 0;
        if (i > 0) prevIdx = i - 1;

        int nextIdx = spine.count - 1;
        if (i + 1 < spine.count) nextIdx = i + 1;

        Vector2 a = spine.points[prevIdx].pos;
        Vector2 b = spine.points[nextIdx].pos;
        float dx = b.x - a.x;
        float dy = b.y - a.y;
        float len = sqrtf(dx * dx + dy * dy);

        if (len < 0.0001f) {
            spine.points[i].tangent = DirToVec(fallbackDir);
        } else {
            spine.points[i].tangent = {-dx / len, -dy / len};
        }
        spine.points[i].normal = {-spine.points[i].tangent.y, spine.points[i].tangent.x};

        if (i > 0) {
            float ddx = spine.points[i].pos.x - spine.points[i - 1].pos.x;
            float ddy = spine.points[i].pos.y - spine.points[i - 1].pos.y;
            totalArc += sqrtf(ddx * ddx + ddy * ddy);
        }
        spine.points[i].arcDist = totalArc;
    }
}

static void ApplySlitherAndThickness(SnakeSpine& spine, const SnakeEntity& snake, const GameState& state) {
    float maxSeg = (float)(snake.length - 1);
    float phaseOffset = (float)snake.id * 1.9f;

    for (int i = 0; i < spine.count; i++) {
        SpinePoint& pt = spine.points[i];
        float seg = pt.segIndex;

        // Gentle side-to-side wave damped near head and tail tip
        float headDamp = SmoothStep(0.05f, 1.85f, seg);
        float tailDamp = SmoothStep(maxSeg, maxSeg - 1.4f, seg);
        float slither = sinf(pt.arcDist * 0.048f - state.slitherPhase * 2.f * PI_F + phaseOffset)
                      * 3.1f * headDamp * tailDamp;
        pt.pos.x += pt.normal.x * slither;
        pt.pos.y += pt.normal.y * slither;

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
            if (!snake.bulges[b].active) continue;
            float dist = seg - snake.bulges[b].progress;
            float swell = expf(-(dist * dist) / 0.72f) * 4.8f * snake.bulges[b].strength;
            r += swell;
        }

        pt.radius = r;
    }

    // Recompute tangent/normal after applying slither offsets
    for (int i = 0; i < spine.count; i++) {
        int prevIdx = 0;
        if (i > 0) prevIdx = i - 1;

        int nextIdx = spine.count - 1;
        if (i + 1 < spine.count) nextIdx = i + 1;

        Vector2 prev = spine.points[prevIdx].pos;
        Vector2 next = spine.points[nextIdx].pos;
        float dx = prev.x - next.x;
        float dy = prev.y - next.y;
        float len = sqrtf(dx * dx + dy * dy);
        if (len > 0.0001f) {
            spine.points[i].tangent = {dx / len, dy / len};
            spine.points[i].normal = {-spine.points[i].tangent.y, spine.points[i].tangent.x};
        }
    }
}

static void BuildSnakeSpine(const SnakeEntity& snake, const GameState& state, SnakeSpine& spine) {
    static Vector2 ctrl[MAX_SNAKE_LEN];
    FillControlPoints(snake, state, ctrl);
    SampleSmoothSpine(ctrl, snake.length, spine);
    ComputeSpineDirectionsAndLength(spine, snake.dir);
    ApplySlitherAndThickness(spine, snake, state);
}

// ============================================================================
// 4. Snake Head Drawing Helpers
// ============================================================================

static void DrawHeadBaseShape(Vector2 pos, float angle, float expand, Color col) {
    Vector2 snout = TransformPoint(pos, {13.f, 0.f}, angle);
    Vector2 cheekL = TransformPoint(pos, {-2.5f, -8.5f}, angle);
    Vector2 cheekR = TransformPoint(pos, {-2.5f, 8.5f}, angle);
    Vector2 mid = TransformPoint(pos, {3.f, 0.f}, angle);
    Vector2 back = TransformPoint(pos, {-8.f, 0.f}, angle);

    DrawCircleV(cheekL, 9.2f + expand, col);
    DrawCircleV(cheekR, 9.2f + expand, col);
    DrawCircleV(snout, 7.6f + expand, col);
    DrawCircleV(mid, 11.2f + expand, col);
    DrawCircleV(back, 9.8f + expand, col);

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

static void DrawSnakeTongue(const SnakeEntity& snake, const GameState& state,
                            Vector2 pos, float angle, const SnakePalette& pal) {
    if (snake.tongueExtend <= 0.02f) return;

    float ext = snake.tongueExtend * 22.f;
    float wiggle = sinf(state.totalTime * 44.f + snake.id * 1.3f) * 2.2f * snake.tongueExtend;
    Vector2 base = TransformPoint(pos, {15.5f, 0.f}, angle);
    Vector2 mid = TransformPoint(pos, {15.5f + ext * 0.58f, wiggle * 0.55f}, angle);
    Vector2 forkBase = TransformPoint(pos, {15.5f + ext * 0.78f, wiggle}, angle);
    Vector2 tipL = TransformPoint(pos, {15.5f + ext * 1.18f, wiggle - 4.2f}, angle);
    Vector2 tipR = TransformPoint(pos, {15.5f + ext * 1.18f, wiggle + 4.2f}, angle);

    Color tongueDark = BlendColor(pal.tongueColor, BLACK, 0.45f);
    DrawLineEx(base, mid, 3.0f, tongueDark);
    DrawLineEx(mid, forkBase, 2.5f, tongueDark);
    DrawLineEx(base, mid, 1.8f, pal.tongueColor);
    DrawLineEx(mid, forkBase, 1.5f, pal.tongueColor);
    DrawLineEx(forkBase, tipL, 1.3f, pal.tongueColor);
    DrawLineEx(forkBase, tipR, 1.3f, pal.tongueColor);
}

static void DrawSnakeMouth(const SnakeEntity& snake, Vector2 pos, float angle) {
    if (snake.mouthOpen <= 0.05f) return;

    float gape = snake.mouthOpen * 7.5f;
    Vector2 mBack = TransformPoint(pos, {4.f, 0.f}, angle);
    Vector2 mTop = TransformPoint(pos, {17.5f, -gape * 0.85f}, angle);
    Vector2 mBot = TransformPoint(pos, {17.5f, gape * 0.85f}, angle);
    DrawTriangle(mBack, mBot, mTop, Color{112, 22, 34, 255});
    DrawTriangle(mBack,
                 TransformPoint(pos, {15.f, gape * 0.45f}, angle),
                 TransformPoint(pos, {15.f, -gape * 0.45f}, angle),
                 Color{185, 52, 68, 255});

    if (snake.mouthOpen > 0.28f) {
        Vector2 fL1 = TransformPoint(pos, {12.5f, -gape * 0.55f}, angle);
        Vector2 fL2 = TransformPoint(pos, {15.8f, -gape * 0.72f}, angle);
        Vector2 fL3 = TransformPoint(pos, {14.8f, -gape * 0.12f}, angle);
        DrawTriangle(fL1, fL3, fL2, RAYWHITE);

        Vector2 fR1 = TransformPoint(pos, {12.5f, gape * 0.55f}, angle);
        Vector2 fR2 = TransformPoint(pos, {15.8f, gape * 0.72f}, angle);
        Vector2 fR3 = TransformPoint(pos, {14.8f, gape * 0.12f}, angle);
        DrawTriangle(fR1, fR2, fR3, RAYWHITE);
    }
}

static void DrawSnakeHeadDetails(const GameAssets& assets, Vector2 pos,
                                 float angle, float angleDeg, const SnakePalette& pal) {
    // Soft light and shadow across the skull
    DrawCircleV(TransformPoint(pos, {4.5f, -3.5f}, angle), 8.2f, WithAlpha(pal.bodyLight, 95));
    DrawCircleV(TransformPoint(pos, {-1.5f, 4.5f}, angle), 7.8f, WithAlpha(pal.bodyDark, 80));

    // Layered head scales
    DrawScaleSprite(assets, TransformPoint(pos, {-4.5f, -5.2f}, angle), 9.5f, 8.2f, angleDeg, pal.bodyBase);
    DrawScaleSprite(assets, TransformPoint(pos, {-4.5f, 5.2f}, angle), 9.5f, 8.2f, angleDeg, pal.bodyBase);
    DrawScaleSprite(assets, TransformPoint(pos, {1.5f, -6.5f}, angle), 8.8f, 7.2f, angleDeg, pal.bodyLight);
    DrawScaleSprite(assets, TransformPoint(pos, {1.5f, 6.5f}, angle), 8.8f, 7.2f, angleDeg, pal.bodyBase);
    DrawScaleSprite(assets, TransformPoint(pos, {2.f, 0.f}, angle), 11.f, 9.2f, angleDeg, pal.headBase);
    DrawScaleSprite(assets, TransformPoint(pos, {9.2f, 0.f}, angle), 8.8f, 7.8f, angleDeg, pal.bodyLight);

    // Crown diamond marking
    Vector2 markTip = TransformPoint(pos, {7.8f, 0.f}, angle);
    Vector2 markL = TransformPoint(pos, {-6.2f, -6.2f}, angle);
    Vector2 markR = TransformPoint(pos, {-6.2f, 6.2f}, angle);
    DrawTriangle(markTip, markL, markR, WithAlpha(pal.headMark, 195));
    DrawTriangle(
        TransformPoint(pos, {3.8f, 0.f}, angle),
        TransformPoint(pos, {-4.5f, -3.2f}, angle),
        TransformPoint(pos, {-4.5f, 3.2f}, angle),
        WithAlpha(pal.patternAccent, 130)
    );

    // Specular snout highlights and nostrils
    DrawCircleV(TransformPoint(pos, {10.5f, -2.5f}, angle), 3.4f, Color{255, 255, 240, 88});
    DrawCircleV(TransformPoint(pos, {6.5f, -4.5f}, angle), 2.2f, Color{255, 255, 245, 72});
    DrawCircleV(TransformPoint(pos, {15.5f, -3.2f}, angle), 1.35f, Color{14, 18, 14, 225});
    DrawCircleV(TransformPoint(pos, {15.5f, 3.2f}, angle), 1.35f, Color{14, 18, 14, 225});
}

static void DrawSnakeEyes(const SnakeEntity& snake, Vector2 pos, float angle,
                          const SnakePalette& pal, Color contour) {
    const float eyeOffsets[2] = {-7.6f, 7.6f};
    for (int e = 0; e < 2; e++) {
        Vector2 eyePos = TransformPoint(pos, {6.6f, eyeOffsets[e]}, angle);
        DrawCircleV(eyePos, 5.1f, contour);
        DrawCircleV(TransformPoint(pos, {6.8f, eyeOffsets[e] * 0.88f}, angle), 4.8f, pal.bodyDark);

        if (!snake.alive) {
            // X-shaped knocked-out eyes
            DrawCircleV(eyePos, 4.0f, BlendColor(pal.irisColor, GRAY, 0.35f));
            DrawLineEx(TransformPoint(eyePos, {-2.2f, -2.2f}, angle),
                       TransformPoint(eyePos, {2.2f, 2.2f}, angle), 1.8f, pal.pupilColor);
            DrawLineEx(TransformPoint(eyePos, {-2.2f, 2.2f}, angle),
                       TransformPoint(eyePos, {2.2f, -2.2f}, angle), 1.8f, pal.pupilColor);
        } else if (snake.blinkAmount > 0.65f) {
            // Closed blinking eyelid
            DrawCircleV(eyePos, 4.1f, pal.headBase);
            DrawLineEx(TransformPoint(eyePos, {-3.4f, 0.f}, angle),
                       TransformPoint(eyePos, {3.4f, 0.f}, angle), 1.5f, contour);
        } else {
            // Open eye with vertical slit pupil and shine dots
            DrawCircleV(eyePos, 4.1f, pal.irisColor);
            DrawCircleV(eyePos, 2.7f, Color{255, 240, 145, 110});
            DrawLineEx(TransformPoint(eyePos, {0.f, -3.1f}, angle),
                       TransformPoint(eyePos, {0.f, 3.1f}, angle), 1.95f, pal.pupilColor);
            DrawCircleV(eyePos, 1.45f, pal.pupilColor);
            DrawCircleV(TransformPoint(eyePos, {1.4f, -1.5f}, angle), 1.25f, WHITE);
            DrawCircleV(TransformPoint(eyePos, {-1.1f, 1.3f}, angle), 0.7f, Color{255, 255, 255, 190});

            if (snake.blinkAmount > 0.05f) {
                float lidR = 4.2f * snake.blinkAmount;
                float lidOffset = 4.f - lidR;
                if (e == 0) lidOffset = -4.f + lidR;
                DrawCircleV(TransformPoint(eyePos, {0.f, lidOffset}, angle), lidR, pal.headBase);
            }
        }
    }
}

static void DrawVersusPlayerTag(const SnakeEntity& snake, const GameState& state,
                                Vector2 pos, const SnakePalette& pal) {
    if (state.mode != MODE_VERSUS || state.screen != SCREEN_PLAYING || state.roundElapsed >= 4.0f) {
        return;
    }

    float alphaF = 1.f - SmoothStep(2.6f, 4.0f, state.roundElapsed);
    unsigned char a = (unsigned char)(alphaF * 235.f);
    const char* tag = "P2";
    if (snake.id == 0) tag = "P1";

    int tw = MeasureText(tag, 12);
    Rectangle pill = {pos.x - tw * 0.5f - 6.f, pos.y - 34.f, (float)tw + 12.f, 17.f};
    DrawRectangleRounded(pill, 0.7f, 6, Color{16, 22, 16, (unsigned char)(alphaF * 190.f)});
    DrawRectangleRoundedLinesEx(pill, 0.7f, 6, 1.2f, WithAlpha(pal.swatchColor, a));
    DrawText(tag, (int)(pill.x + 6.f), (int)(pill.y + 3.f), 12, WithAlpha(WHITE, a));
}

static void DrawSnakeHead(const SnakeEntity& snake,
                          const GameState& state,
                          const GameAssets& assets,
                          const SpinePoint& headPt,
                          const SnakePalette& pal) {
    Vector2 pos = headPt.pos;
    float angle = atan2f(headPt.tangent.y, headPt.tangent.x);
    float angleDeg = angle * RAD2DEG_F;
    Color contour = BlendColor(pal.bodyDark, BLACK, 0.42f);

    DrawShadowSprite(assets, {pos.x + 5.f, pos.y + 7.f}, 44.f, 36.f, 0.50f);
    DrawSnakeTongue(snake, state, pos, angle, pal);
    DrawSnakeMouth(snake, pos, angle);
    DrawHeadBaseShape(pos, angle, 2.0f, contour);
    DrawHeadBaseShape(pos, angle, 0.0f, pal.headBase);
    DrawSnakeHeadDetails(assets, pos, angle, angleDeg, pal);
    DrawSnakeEyes(snake, pos, angle, pal, contour);
    DrawVersusPlayerTag(snake, state, pos, pal);
}

// ============================================================================
// 5. Snake Body Drawing Helpers
// ============================================================================

static void DrawSnakeShadow(const GameAssets& assets, const SnakeSpine& spine) {
    for (int i = spine.count - 1; i >= 0; i -= 2) {
        const SpinePoint& sp = spine.points[i];
        float sSize = sp.radius * 2.6f;
        DrawShadowSprite(assets, {sp.pos.x + 4.5f, sp.pos.y + 6.5f}, sSize, sSize * 0.92f, 0.36f);
    }
}

static void DrawSnakeOutlineAndBase(const SnakeSpine& spine, const SnakePalette& pal, Color contour) {
    for (int i = spine.count - 1; i >= 0; i--) {
        DrawCircleV(spine.points[i].pos, spine.points[i].radius + 1.85f, contour);
    }

    for (int i = spine.count - 1; i >= 0; i--) {
        const SpinePoint& sp = spine.points[i];
        DrawCircleV({sp.pos.x + 1.4f, sp.pos.y + 1.8f}, sp.radius * 0.98f, pal.belly);
        DrawCircleV(sp.pos, sp.radius * 0.96f, pal.bodyDark);
        DrawCircleV({sp.pos.x - 0.8f, sp.pos.y - 0.8f}, sp.radius * 0.88f, pal.bodyBase);
    }
}

static void DrawSnakeScales(const GameAssets& assets, const SnakeSpine& spine, const SnakePalette& pal) {
    const float scaleStepPx = 5.4f;
    float nextArc = spine.points[spine.count - 1].arcDist;
    int rowIdx = 0;

    for (int i = spine.count - 1; i >= 0; i--) {
        const SpinePoint& sp = spine.points[i];
        if (sp.arcDist > nextArc + 0.5f && i != 0) continue;
        nextArc = sp.arcDist - scaleStepPx;

        float angleDeg = atan2f(sp.tangent.y, sp.tangent.x) * RAD2DEG_F;
        float r = sp.radius;
        bool isStagger = (rowIdx % 2 == 1);

        float bandWave = sinf(sp.arcDist * 0.088f);
        bool isDarkBand = (bandWave > 0.36f);
        bool isAccentRim = (bandWave > 0.14f && bandWave <= 0.36f);

        Color dorsalCol = pal.bodyBase;
        if (isDarkBand) dorsalCol = pal.patternDark;
        else if (isAccentRim) dorsalCol = pal.patternAccent;

        Color flankColTop = pal.bodyLight;
        Color flankColBot = pal.bodyDark;
        if (isDarkBand) {
            flankColTop = BlendColor(pal.patternDark, pal.bodyLight, 0.32f);
            flankColBot = BlendColor(pal.patternDark, pal.bodyDark, 0.4f);
        }

        float sLen = MaxFloat(5.5f, r * 0.95f);
        float sWid = MaxFloat(4.5f, r * 0.72f);

        if (r > 6.2f) {
            if (isStagger) {
                DrawScaleSprite(assets,
                    {sp.pos.x + sp.normal.x * (r * 0.46f), sp.pos.y + sp.normal.y * (r * 0.46f)},
                    sLen * 0.92f, sWid * 0.85f, angleDeg, flankColTop);
                DrawScaleSprite(assets,
                    {sp.pos.x - sp.normal.x * (r * 0.46f), sp.pos.y - sp.normal.y * (r * 0.46f)},
                    sLen * 0.92f, sWid * 0.85f, angleDeg, flankColBot);
                DrawScaleSprite(assets, sp.pos, sLen * 0.96f, sWid * 0.95f, angleDeg, dorsalCol);
            } else {
                DrawScaleSprite(assets,
                    {sp.pos.x + sp.normal.x * (r * 0.56f), sp.pos.y + sp.normal.y * (r * 0.56f)},
                    sLen * 0.84f, sWid * 0.76f, angleDeg, BlendColor(pal.bodyLight, pal.belly, 0.25f));
                DrawScaleSprite(assets,
                    {sp.pos.x - sp.normal.x * (r * 0.56f), sp.pos.y - sp.normal.y * (r * 0.56f)},
                    sLen * 0.84f, sWid * 0.76f, angleDeg, pal.bodyDark);
                DrawScaleSprite(assets, sp.pos, sLen * 1.05f, sWid * 1.02f, angleDeg, dorsalCol);
            }
        } else {
            DrawScaleSprite(assets, sp.pos, sLen * 1.15f, sWid * 1.08f, angleDeg, dorsalCol);
        }

        rowIdx++;
    }
}

static void DrawSnakeHighlightAndBulges(const GameAssets& assets, const SnakeSpine& spine,
                                        const SnakeEntity& snake) {
    // Glossy sunlit stripe along the snake's back
    for (int i = spine.count - 1; i > 0; i--) {
        const SpinePoint& a = spine.points[i];
        const SpinePoint& b = spine.points[i - 1];
        Vector2 ha = {a.pos.x - a.radius * 0.34f, a.pos.y - a.radius * 0.38f};
        Vector2 hb = {b.pos.x - b.radius * 0.34f, b.pos.y - b.radius * 0.38f};
        float thick = MaxFloat(1.2f, a.radius * 0.26f);
        DrawLineEx(ha, hb, thick, Color{255, 255, 238, 62});
        DrawLineEx({ha.x - 0.5f, ha.y - 0.5f}, {hb.x - 0.5f, hb.y - 0.5f},
                   thick * 0.42f, Color{255, 255, 255, 75});
    }

    // Soft highlight glow on moving food bulges
    for (int b = 0; b < MAX_BULGES; b++) {
        if (!snake.bulges[b].active) continue;
        float target = snake.bulges[b].progress;
        for (int i = 0; i < spine.count; i++) {
            if (fabsf(spine.points[i].segIndex - target) < 0.16f) {
                DrawGlowSprite(assets, {spine.points[i].pos.x - 3.f, spine.points[i].pos.y - 4.f},
                               spine.points[i].radius * 1.7f, Color{255, 255, 225, 75});
                break;
            }
        }
    }
}

static void DrawRealisticSnake(const SnakeEntity& snake, const GameState& state, const GameAssets& assets) {
    if (!snake.active || snake.length < 2) return;

    static SnakeSpine spine;
    BuildSnakeSpine(snake, state, spine);
    if (spine.count < 2) return;

    const SnakePalette& pal = GetSnakePalette(snake.skinId);
    Color contour = BlendColor(pal.bodyDark, BLACK, 0.42f);

    DrawSnakeShadow(assets, spine);
    DrawSnakeOutlineAndBase(spine, pal, contour);
    DrawSnakeScales(assets, spine, pal);
    DrawSnakeHighlightAndBulges(assets, spine, snake);
    DrawSnakeHead(snake, state, assets, spine.points[0], pal);
}

// ============================================================================
// 6. Rocks, Food, Sunlight, Fireflies, and Particle Effects
// ============================================================================

static void DrawObstacles(const GameState& state, const GameAssets& assets) {
    for (int i = 0; i < state.activeObsCount; i++) {
        Vector2 c = GridToWorldCenter(state.obstacles[i].x, state.obstacles[i].y);
        bool bumped = (state.gameOver && state.deathTimer < 0.4f &&
                       (state.snakes[0].crashedObsIndex == i || state.snakes[1].crashedObsIndex == i));
        if (bumped) {
            c.x += sinf(state.deathTimer * 52.f) * expf(-state.deathTimer * 8.f) * 4.5f;
        }

        DrawShadowSprite(assets, {c.x + 4.f, c.y + 6.f}, 44.f, 36.f, 0.55f);
        Rectangle src = {0.f, 0.f, (float)assets.rockTex.width, (float)assets.rockTex.height};
        float size = CELL_SIZE + 6.f;
        Rectangle dst = {c.x, c.y, size, size};
        DrawTexturePro(assets.rockTex, src, dst, {size * 0.5f, size * 0.5f}, 0.f, WHITE);
    }
}

static void DrawBonusFruitAura(const FoodItem& food, Vector2 drawPos, float popIn,
                               float totalTime, const GameAssets& assets) {
    float aura = 64.f + sinf(totalTime * 6.5f) * 10.f;
    DrawGlowSprite(assets, drawPos, aura * popIn, Color{255, 215, 72, 130});

    float totalSteps = MaxFloat(1.f, (float)food.bonusStepsTotal);
    float ratio = Clamp01((float)food.bonusStepsLeft / totalSteps);
    Color ringCol = Color{255, 224, 96, 225};
    if (ratio < 0.25f) {
        ringCol = Color{255, 86, 66, 235};
    }

    DrawRing(drawPos, 19.f, 22.f, -90.f, -90.f + ratio * 360.f, 36, ringCol);
    DrawRing(drawPos, 19.f, 22.f, -90.f + ratio * 360.f, 270.f, 36, Color{0, 0, 0, 75});

    for (int k = 0; k < 3; k++) {
        float a = totalTime * 3.1f + k * (2.f * PI_F / 3.f);
        Vector2 sp = {drawPos.x + cosf(a) * 20.f, drawPos.y + sinf(a) * 14.f};
        DrawGlowSprite(assets, sp, 11.f, Color{255, 250, 190, 210});
    }
}

static void DrawFoodItems(const GameState& state, const GameAssets& assets) {
    for (int f = 0; f < MAX_FOODS; f++) {
        const FoodItem& food = state.foods[f];
        if (!food.active) continue;

        Vector2 c = GridToWorldCenter(food.pos.x, food.pos.y);
        bool isBonus = (food.type == FOOD_BONUS);

        float s = food.spawnAnim;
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

        float bob = sinf(state.totalTime * bobRate + f * 1.7f) * bobAmp;
        float pulse = 1.f + sinf(state.totalTime * pulseRate + f * 1.7f) * pulseAmp;

        float shadowScale = 1.f - (bob * 0.04f);
        DrawShadowSprite(assets, {c.x + 2.f, c.y + 10.f},
                         30.f * shadowScale * popIn, 16.f * shadowScale * popIn, 0.52f);

        Vector2 drawPos = {c.x, c.y + bob};
        if (isBonus) {
            DrawBonusFruitAura(food, drawPos, popIn, state.totalTime, assets);
        } else {
            DrawGlowSprite(assets, drawPos, 42.f * popIn, Color{255, 110, 82, 55});
        }

        const Texture2D& tex = isBonus ? assets.bonusTex : assets.appleTex;
        float extraSize = 4.f;
        float swayAmp = 3.5f;
        if (isBonus) {
            extraSize = 6.f;
            swayAmp = 6.f;
        }
        float drawSize = (CELL_SIZE + extraSize) * popIn * pulse;
        float swayDeg = sinf(state.totalTime * 2.8f + f * 1.4f) * swayAmp;

        Rectangle src = {0.f, 0.f, (float)tex.width, (float)tex.height};
        Rectangle dst = {drawPos.x, drawPos.y, drawSize, drawSize};
        DrawTexturePro(tex, src, dst, {drawSize * 0.5f, drawSize * 0.5f}, swayDeg, WHITE);
    }
}

static void DrawDappledSunlight(const GameState& state, const GameAssets& assets) {
    float drift = sinf(state.totalTime * 0.25f) * 22.f;
    for (int i = 0; i < 3; i++) {
        float x = 140.f + i * 270.f + drift * (0.7f + i * 0.2f);
        DrawTriangle({x, (float)HUD_HEIGHT}, {x - 160.f, (float)WINDOW_HEIGHT},
                     {x + 95.f, (float)HUD_HEIGHT}, Color{255, 248, 200, 10});
        DrawTriangle({x + 95.f, (float)HUD_HEIGHT}, {x - 160.f, (float)WINDOW_HEIGHT},
                     {x - 50.f, (float)WINDOW_HEIGHT}, Color{255, 248, 200, 10});
    }

    for (int i = 0; i < MAX_FIREFLIES; i++) {
        const Firefly& f = state.fireflies[i];
        float pulse = 0.35f + 0.65f * (0.5f + 0.5f * sinf(f.phase * 2.4f));
        unsigned char aGlow = (unsigned char)(pulse * 125.f);
        unsigned char aCore = (unsigned char)(pulse * 220.f);
        DrawGlowSprite(assets, f.pos, f.size * 8.5f, Color{255, 242, 160, aGlow});
        DrawCircleV(f.pos, f.size * 0.62f, Color{255, 252, 210, aCore});
    }
}

static void DrawFX(const GameState& state, const GameAssets& assets) {
    for (int i = 0; i < MAX_SHOCKWAVES; i++) {
        const Shockwave& sw = state.shockwaves[i];
        if (!sw.active) continue;
        float t = sw.life / sw.maxLife;
        Color c = WithAlpha(sw.color, (unsigned char)(t * 210.f));
        DrawRing(sw.pos, MaxFloat(0.f, sw.radius - 4.f * t - 1.f), sw.radius, 0.f, 360.f, 36, c);
    }

    for (int i = 0; i < MAX_PARTICLES; i++) {
        const Particle& p = state.particles[i];
        if (!p.active) continue;
        float t = Clamp01(p.life / p.maxLife);
        Color c = WithAlpha(p.color, (unsigned char)(t * 255.f));
        float sz = p.size * (0.4f + 0.6f * t);

        if (p.shape == 0) {
            DrawCircleV(p.pos, sz, c);
        } else if (p.shape == 1) {
            DrawPoly(p.pos, 4, sz * 1.25f, p.rotation, c);
        } else {
            DrawGlowSprite(assets, p.pos, sz * 3.8f, WithAlpha(p.color, (unsigned char)(t * 170.f)));
            DrawCircleV(p.pos, sz * 0.65f, c);
        }
    }

    for (int i = 0; i < MAX_POPUPS; i++) {
        const FloatingPopup& fp = state.popups[i];
        if (!fp.active) continue;
        float t = Clamp01(fp.life / fp.maxLife);
        unsigned char alpha = (unsigned char)(SmoothStep(0.f, 0.35f, t) * 255.f);
        int w = MeasureText(fp.text.c_str(), fp.fontSize);
        int tx = (int)(fp.pos.x - w * 0.5f);
        int ty = (int)fp.pos.y;
        DrawText(fp.text.c_str(), tx + 1, ty + 2, fp.fontSize,
                 Color{0, 0, 0, (unsigned char)(alpha * 0.72f)});
        DrawText(fp.text.c_str(), tx, ty, fp.fontSize, WithAlpha(fp.color, alpha));
    }
}

// ============================================================================
// 7. Top HUD Bar Drawing
// ============================================================================

static void DrawBonusBar(int centerX, const FoodItem& bf, float barW,
                         const char* title, int titleFontSize, float barHeight) {
    float totalSteps = MaxFloat(1.f, (float)bf.bonusStepsTotal);
    float ratio = Clamp01((float)bf.bonusStepsLeft / totalSteps);
    DrawText(title, centerX - MeasureText(title, titleFontSize) / 2, 16,
             titleFontSize, Color{255, 226, 102, 255});

    Rectangle bg = {centerX - barW * 0.5f, 38.f, barW, barHeight};
    DrawRectangleRounded(bg, 0.6f, 8, Color{42, 38, 24, 255});

    Color fillCol = Color{255, 206, 62, 255};
    if (ratio < 0.25f) fillCol = Color{255, 92, 68, 255};

    DrawRectangleRounded({bg.x + 2.f, bg.y + 2.f, (barW - 4.f) * ratio, bg.height - 4.f},
                         0.6f, 8, fillCol);
}

static void DrawVersusHUD(const GameState& state, int centerX, int bonusIdx) {
    const SnakeEntity& p1 = state.snakes[0];
    const SnakeEntity& p2 = state.snakes[1];
    const SnakePalette& pal1 = GetSnakePalette(p1.skinId);
    const SnakePalette& pal2 = GetSnakePalette(p2.skinId);

    // Left: Player 1
    DrawCircle(28, 36, 14, Color{34, 46, 34, 255});
    DrawCircleLines(28, 36, 14, WithAlpha(pal1.swatchColor, 225));
    DrawCircle(28, 36, 6.5f, pal1.swatchColor);
    std::string p1Title = p1.name + "  [WASD]";
    DrawText(p1Title.c_str(), 50, 12, 16, Color{226, 238, 222, 255});

    int f1 = (int)(26.f + p1.scorePulse * 7.f);
    Color s1Col = WHITE;
    if (p1.scorePulse > 0.1f) s1Col = Color{255, 232, 112, 255};
    DrawText(std::to_string(p1.score).c_str(), 50, 34 - (int)(p1.scorePulse * 3.f), f1, s1Col);

    std::string w1 = "WINS: " + std::to_string(state.winCounts[0]);
    DrawText(w1.c_str(), 126, 42, 14, WithAlpha(pal1.swatchColor, 235));
    if (p1.comboCount >= 2 && p1.comboTimer > 0.f) {
        std::string c1 = "x" + std::to_string(p1.comboCount);
        DrawText(c1.c_str(), 202, 40, 16, Color{255, 214, 86, 255});
    }

    // Center: bonus bar or VS badge
    if (bonusIdx >= 0) {
        DrawBonusBar(centerX, state.foods[bonusIdx], 148.f, "GOLDEN +30", 13, 10.f);
    } else {
        DrawRectangleRounded({centerX - 30.f, 16.f, 60.f, 38.f}, 0.35f, 8, Color{34, 46, 36, 240});
        DrawRectangleRoundedLinesEx({centerX - 30.f, 16.f, 60.f, 38.f}, 0.35f, 8, 1.5f,
                                    Color{255, 218, 96, 160});
        DrawText("VS", centerX - MeasureText("VS", 22) / 2, 24, 22, Color{255, 222, 104, 255});
    }

    // Right: Player 2
    float rightEdge = WINDOW_WIDTH - 68.f;
    DrawCircle((int)rightEdge - 14, 36, 14, Color{34, 46, 34, 255});
    DrawCircleLines((int)rightEdge - 14, 36, 14, WithAlpha(pal2.swatchColor, 225));
    DrawCircle((int)rightEdge - 14, 36, 6.5f, pal2.swatchColor);

    std::string p2Title = "[Arrows]  " + p2.name;
    DrawText(p2Title.c_str(), (int)rightEdge - 36 - MeasureText(p2Title.c_str(), 16),
             12, 16, Color{226, 238, 222, 255});

    int f2 = (int)(26.f + p2.scorePulse * 7.f);
    std::string s2 = std::to_string(p2.score);
    Color s2Col = WHITE;
    if (p2.scorePulse > 0.1f) s2Col = Color{255, 232, 112, 255};
    DrawText(s2.c_str(), (int)rightEdge - 36 - MeasureText(s2.c_str(), f2),
             34 - (int)(p2.scorePulse * 3.f), f2, s2Col);

    std::string w2 = "WINS: " + std::to_string(state.winCounts[1]);
    DrawText(w2.c_str(), (int)rightEdge - 114 - MeasureText(w2.c_str(), 14),
             42, 14, WithAlpha(pal2.swatchColor, 235));
    if (p2.comboCount >= 2 && p2.comboTimer > 0.f) {
        std::string c2 = "x" + std::to_string(p2.comboCount);
        DrawText(c2.c_str(), (int)rightEdge - 190 - MeasureText(c2.c_str(), 16),
                 40, 16, Color{255, 214, 86, 255});
    }
}

static void DrawSoloHUD(const GameState& state, const GameAssets& assets, int centerX, int bonusIdx) {
    const SnakeEntity& p1 = state.snakes[0];
    const SnakePalette& pal = GetSnakePalette(p1.skinId);

    DrawCircle(28, 36, 15, Color{38, 52, 38, 255});
    DrawCircleLines(28, 36, 15, WithAlpha(pal.swatchColor, 220));
    DrawCircle(28, 36, 7, pal.swatchColor);
    DrawCircle(26, 33, 2, Color{255, 255, 255, 160});

    DrawText(p1.name.c_str(), 52, 14, 18, Color{216, 232, 212, 255});
    int scoreFont = (int)(26.f + p1.scorePulse * 8.f);
    Color scoreCol = WHITE;
    if (p1.scorePulse > 0.1f) scoreCol = Color{255, 232, 112, 255};
    DrawText("SCORE", 52, 42, 12, Color{148, 174, 144, 255});
    DrawText(std::to_string(p1.score).c_str(), 100, 35 - (int)(p1.scorePulse * 4.f), scoreFont, scoreCol);

    if (bonusIdx >= 0) {
        DrawBonusBar(centerX, state.foods[bonusIdx], 190.f, "GOLDEN FRUIT +30", 14, 11.f);
    } else if (p1.comboCount >= 2 && p1.comboTimer > 0.f) {
        float ratio = Clamp01(p1.comboTimer / state.comboMaxTime);
        std::string cTxt = "COMBO x" + std::to_string(p1.comboCount);
        DrawText(cTxt.c_str(), centerX - MeasureText(cTxt.c_str(), 18) / 2, 15, 18, Color{255, 212, 86, 255});
        float barW = 150.f;
        Rectangle bg = {centerX - barW * 0.5f, 40.f, barW, 8.f};
        DrawRectangleRounded(bg, 0.6f, 6, Color{42, 52, 40, 255});
        DrawRectangleRounded({bg.x + 1.f, bg.y + 1.f, (barW - 2.f) * ratio, bg.height - 2.f},
                             0.6f, 6, Color{255, 196, 54, 255});
    } else {
        const char* hint = "WASD / Arrows: Move   |   P / Space: Pause   |   X: End";
        DrawText(hint, centerX - MeasureText(hint, 13) / 2, 30, 13, Color{150, 174, 146, 195});
    }

    Rectangle appleSrc = {0.f, 0.f, (float)assets.appleTex.width, (float)assets.appleTex.height};
    DrawTexturePro(assets.appleTex, appleSrc, {WINDOW_WIDTH - 280.f, 20.f, 30.f, 30.f}, {0, 0}, 0.f, WHITE);
    std::string appleTxt = std::to_string(p1.applesEaten + p1.bonusEaten);
    DrawText(appleTxt.c_str(), WINDOW_WIDTH - 246, 25, 20, Color{236, 240, 232, 255});

    std::string hsTxt = "BEST " + std::to_string(state.highScore);
    DrawText(hsTxt.c_str(), WINDOW_WIDTH - 196, 25, 20, Color{255, 214, 88, 255});
}

static void DrawHUD(const GameState& state, const GameAssets& assets, UIActions& actions) {
    DrawRectangleGradientV(0, 0, WINDOW_WIDTH, HUD_HEIGHT,
                           Color{24, 34, 24, 255}, Color{16, 24, 18, 255});
    DrawRectangle(0, HUD_HEIGHT - 3, WINDOW_WIDTH, 3, Color{68, 92, 62, 255});
    DrawRectangle(0, HUD_HEIGHT - 1, WINDOW_WIDTH, 1, Color{12, 18, 12, 255});

    if (state.hudFlash > 0.01f) {
        DrawRectangle(0, 0, WINDOW_WIDTH, HUD_HEIGHT - 3,
                      Color{255, 224, 112, (unsigned char)(state.hudFlash * 36.f)});
    }

    int centerX = WINDOW_WIDTH / 2;
    int bonusIdx = FindActiveBonusFood(state);

    if (state.mode == MODE_VERSUS) {
        DrawVersusHUD(state, centerX, bonusIdx);
    } else {
        DrawSoloHUD(state, assets, centerX, bonusIdx);
    }

    if (state.screen == SCREEN_PLAYING || state.screen == SCREEN_PAUSED) {
        const char* pauseIcon = "||";
        if (state.screen == SCREEN_PAUSED) pauseIcon = ">";
        if (DrawGlassButton({WINDOW_WIDTH - 56.f, 18.f, 38.f, 36.f},
                            pauseIcon, Color{42, 62, 44, 220}, 16, false)) {
            actions.togglePause = true;
            actions.clickedUI = true;
        }
    }
}

// ============================================================================
// 8. Menu Screen Drawing Helpers
// ============================================================================

static void HandleMenuTextInput(GameState& state) {
    char* buf = state.nameBuffers[state.activeNameField];
    int key = GetCharPressed();
    int len = (int)strlen(buf);
    while (key > 0) {
        if (key >= 32 && key <= 125 && len < 16) {
            buf[len] = (char)key;
            buf[len + 1] = '\0';
            len++;
        }
        key = GetCharPressed();
    }
    if (IsKeyPressed(KEY_BACKSPACE) && len > 0) {
        buf[len - 1] = '\0';
    }
}

static void DrawNameInputBox(Rectangle rect, const char* text, bool focused,
                             Color accentColor, float totalTime) {
    Color bg = Color{28, 40, 30, 235};
    Color border = Color{110, 136, 108, 120};
    float thickness = 1.4f;
    if (focused) {
        bg = Color{38, 54, 40, 248};
        border = accentColor;
        thickness = 2.2f;
    }

    DrawRectangleRounded(rect, 0.22f, 8, bg);
    DrawRectangleRoundedLinesEx(rect, 0.22f, 8, thickness, border);
    DrawText(text, (int)rect.x + 12, (int)rect.y + 10, 19, WHITE);

    if (focused && fmodf(totalTime, 1.0f) < 0.55f) {
        int tw = MeasureText(text, 19);
        DrawRectangle((int)rect.x + 14 + tw, (int)rect.y + 9, 2, 22, accentColor);
    }
}

static void DrawModeSelector(GameState& state, float colX, float& y,
                             float halfW, float gap, UIActions& actions) {
    Color soloCol = Color{40, 52, 42, 230};
    if (state.mode == MODE_SOLO) soloCol = Color{44, 134, 72, 250};
    if (DrawGlassButton({colX, y, halfW, 40.f}, "1P SOLO", soloCol, 18, state.mode == MODE_SOLO)) {
        if (state.mode != MODE_SOLO) {
            state.mode = MODE_SOLO;
            state.activeNameField = 0;
            actions.modeChanged = true;
        }
        actions.clickedUI = true;
    }

    Color vsCol = Color{40, 52, 42, 230};
    if (state.mode == MODE_VERSUS) vsCol = Color{186, 78, 44, 250};
    if (DrawGlassButton({colX + halfW + gap, y, halfW, 40.f}, "2P VERSUS", vsCol, 18, state.mode == MODE_VERSUS)) {
        if (state.mode != MODE_VERSUS) {
            state.mode = MODE_VERSUS;
            actions.modeChanged = true;
        }
        actions.clickedUI = true;
    }

    y += 56.f;
}

static void DrawSoloMenuSection(GameState& state, float colX, float& y,
                                float colW, float gap, UIActions& actions) {
    Vector2 mouse = GetMousePosition();
    std::string sub = "High Score: " + std::to_string(state.highScore) + "   |   " + GetSkinName(state.selectedSkins[0]);
    DrawText(sub.c_str(), WINDOW_WIDTH / 2 - MeasureText(sub.c_str(), 15) / 2, (int)y - 4, 15,
             Color{245, 214, 106, 240});
    y += 22.f;

    DrawText("PLAYER NAME", (int)colX, (int)y, 13, Color{168, 196, 162, 255});
    Rectangle nameBox = {colX, y + 18.f, colW, 40.f};
    if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON) && CheckCollisionPointRec(mouse, nameBox)) {
        state.activeNameField = 0;
    }
    DrawNameInputBox(nameBox, state.nameBuffers[0], true,
                     GetSnakePalette(state.selectedSkins[0]).swatchColor, state.totalTime);
    y += 72.f;

    DrawText("SNAKE SPECIES", (int)colX, (int)y, 13, Color{168, 196, 162, 255});
    float bw3 = (colW - gap * 2.f) / 3.f;
    for (int s = 0; s < SKIN_COUNT; s++) {
        const SnakePalette& sp = GetSnakePalette((SnakeSkinId)s);
        bool selected = (state.selectedSkins[0] == (SnakeSkinId)s);
        Rectangle sr = {colX + (bw3 + gap) * s, y + 18.f, bw3, 38.f};

        const char* label = "Coral";
        if (s == 0) label = "Viper";
        else if (s == 1) label = "Python";

        Color btnCol = Color{44, 56, 46, 235};
        if (selected) btnCol = BlendColor(sp.bodyBase, Color{24, 34, 26, 255}, 0.25f);

        if (DrawGlassButton(sr, label, btnCol, 16, selected)) {
            state.selectedSkins[0] = (SnakeSkinId)s;
            state.snakes[0].skinId = (SnakeSkinId)s;
            actions.clickedUI = true;
        }
        DrawCircle((int)sr.x + 16, (int)(sr.y + sr.height * 0.5f), 6.f, sp.swatchColor);
    }
    y += 72.f;
}

static void DrawVersusMenuSection(GameState& state, float colX, float& y,
                                  float halfW, float gap, UIActions& actions) {
    Vector2 mouse = GetMousePosition();
    const Color p1Accent = GetSnakePalette(state.selectedSkins[0]).swatchColor;
    const Color p2Accent = GetSnakePalette(state.selectedSkins[1]).swatchColor;

    DrawText("P1 NAME  (WASD)", (int)colX, (int)y, 13, p1Accent);
    DrawText("P2 NAME  (ARROWS)", (int)(colX + halfW + gap), (int)y, 13, p2Accent);

    Rectangle n1 = {colX, y + 18.f, halfW, 40.f};
    Rectangle n2 = {colX + halfW + gap, y + 18.f, halfW, 40.f};
    if (IsMouseButtonPressed(MOUSE_LEFT_BUTTON)) {
        if (CheckCollisionPointRec(mouse, n1)) state.activeNameField = 0;
        else if (CheckCollisionPointRec(mouse, n2)) state.activeNameField = 1;
    }
    DrawNameInputBox(n1, state.nameBuffers[0], state.activeNameField == 0, p1Accent, state.totalTime);
    DrawNameInputBox(n2, state.nameBuffers[1], state.activeNameField == 1, p2Accent, state.totalTime);
    y += 72.f;

    DrawText("P1 SNAKE", (int)colX, (int)y, 13, Color{168, 196, 162, 255});
    DrawText("P2 SNAKE", (int)(colX + halfW + gap), (int)y, 13, Color{168, 196, 162, 255});
    float swGap = 8.f;
    float swW = (halfW - swGap * 2.f) / 3.f;
    for (int p = 0; p < 2; p++) {
        float baseX = colX;
        if (p == 1) baseX = colX + halfW + gap;

        for (int s = 0; s < SKIN_COUNT; s++) {
            const SnakePalette& sp = GetSnakePalette((SnakeSkinId)s);
            bool selected = (state.selectedSkins[p] == (SnakeSkinId)s);
            Rectangle sr = {baseX + (swW + swGap) * s, y + 18.f, swW, 38.f};

            const char* shortLabel = "C";
            if (s == 0) shortLabel = "V";
            else if (s == 1) shortLabel = "P";

            Color btnCol = Color{44, 56, 46, 235};
            if (selected) btnCol = BlendColor(sp.bodyBase, Color{24, 34, 26, 255}, 0.25f);

            if (DrawGlassButton(sr, shortLabel, btnCol, 14, selected)) {
                state.selectedSkins[p] = (SnakeSkinId)s;
                state.snakes[p].skinId = (SnakeSkinId)s;
                actions.clickedUI = true;
            }
            DrawCircle((int)sr.x + 15, (int)(sr.y + sr.height * 0.5f), 5.f, sp.swatchColor);
        }
    }
    y += 72.f;

    std::string series = "Series Score: " + std::to_string(state.winCounts[0]) +
                         "  -  " + std::to_string(state.winCounts[1]);
    DrawText(series.c_str(), WINDOW_WIDTH / 2 - MeasureText(series.c_str(), 14) / 2, (int)y - 4, 14,
             Color{245, 214, 106, 230});
    y += 22.f;
}

static void DrawDifficultyRow(GameState& state, float colX, float& y,
                              float colW, float gap, UIActions& actions) {
    DrawText("DIFFICULTY", (int)colX, (int)y, 13, Color{168, 196, 162, 255});
    float bw = (colW - gap * 2.f) / 3.f;

    Color easyCol = Color{44, 56, 46, 235};
    if (state.selectedDiff == 1) easyCol = Color{56, 138, 72, 245};
    if (DrawGlassButton({colX, y + 18.f, bw, 38.f}, "Easy", easyCol, 17, state.selectedDiff == 1)) {
        state.selectedDiff = 1;
        actions.clickedUI = true;
    }

    Color normCol = Color{44, 56, 46, 235};
    if (state.selectedDiff == 2) normCol = Color{196, 128, 34, 245};
    if (DrawGlassButton({colX + bw + gap, y + 18.f, bw, 38.f}, "Normal", normCol, 17, state.selectedDiff == 2)) {
        state.selectedDiff = 2;
        actions.clickedUI = true;
    }

    Color hardCol = Color{44, 56, 46, 235};
    if (state.selectedDiff == 3) hardCol = Color{186, 54, 48, 245};
    if (DrawGlassButton({colX + (bw + gap) * 2.f, y + 18.f, bw, 38.f}, "Hard", hardCol, 17, state.selectedDiff == 3)) {
        state.selectedDiff = 3;
        actions.clickedUI = true;
    }

    y += 72.f;
}

static void DrawMenuToggles(GameState& state, float colX, float& y,
                            float halfW, float gap, UIActions& actions) {
    std::string obsLabel = "Rocks: " + std::to_string(state.obsCount);
    if (DrawGlassButton({colX, y, halfW, 38.f}, obsLabel.c_str(), Color{64, 72, 66, 240}, 17, false)) {
        if (state.obsCount == 0) state.obsCount = 1;
        else if (state.obsCount == 1) state.obsCount = 6;
        else if (state.obsCount == 6) state.obsCount = 12;
        else state.obsCount = 0;
        actions.clickedUI = true;
    }

    const char* soundLabel = "Sound: OFF";
    Color soundCol = Color{54, 58, 56, 235};
    if (state.soundEnabled) {
        soundLabel = "Sound: ON";
        soundCol = Color{42, 108, 122, 240};
    }
    if (DrawGlassButton({colX + halfW + gap, y, halfW, 38.f}, soundLabel, soundCol, 17, false)) {
        state.soundEnabled = !state.soundEnabled;
        actions.clickedUI = true;
    }

    y += 54.f;
}

static void DrawMenuOverlay(GameState& state, UIActions& actions) {
    DrawRectangle(0, 0, WINDOW_WIDTH, WINDOW_HEIGHT, Color{10, 18, 12, 122});

    float panelW = 592.f;
    float panelH = 562.f;
    if (state.mode == MODE_VERSUS) panelH = 590.f;

    float px = (WINDOW_WIDTH - panelW) * 0.5f;
    float py = (WINDOW_HEIGHT - panelH) * 0.5f + 4.f;
    Rectangle panel = {px, py, panelW, panelH};

    DrawRectangleRounded({px + 6.f, py + 10.f, panelW, panelH}, 0.06f, 12, Color{0, 0, 0, 125});
    DrawRectangleRounded(panel, 0.06f, 12, Color{20, 30, 22, 232});
    DrawRectangleRoundedLinesEx(panel, 0.06f, 12, 2.f, Color{92, 146, 86, 175});
    DrawRectangleRounded({px + 28.f, py + 12.f, panelW - 56.f, 4.f}, 0.8f, 6, Color{88, 194, 102, 180});

    const char* title = "SERPENT MEADOW";
    int tw = MeasureText(title, 42);
    DrawText(title, WINDOW_WIDTH / 2 - tw / 2 + 2, (int)py + 26, 42, Color{0, 0, 0, 165});
    DrawText(title, WINDOW_WIDTH / 2 - tw / 2, (int)py + 24, 42, Color{166, 240, 138, 255});

    float colX = px + 44.f;
    float colW = panelW - 88.f;
    float gap = 12.f;
    float halfW = (colW - gap) * 0.5f;
    float y = py + 78.f;

    DrawModeSelector(state, colX, y, halfW, gap, actions);
    HandleMenuTextInput(state);

    if (state.mode == MODE_SOLO) {
        DrawSoloMenuSection(state, colX, y, colW, gap, actions);
    } else {
        DrawVersusMenuSection(state, colX, y, halfW, gap, actions);
    }

    DrawDifficultyRow(state, colX, y, colW, gap, actions);
    DrawMenuToggles(state, colX, y, halfW, gap, actions);

    const char* legend = "Orchard Apple: +10   |   Golden Fruit: +30 (timed)   |   Combos multiply!";
    const char* startTxt = "START GAME";
    Color startCol = Color{44, 152, 74, 255};
    if (state.mode == MODE_VERSUS) {
        legend = "P1: WASD   |   P2: Arrows   |   2 Fruits at once   |   Last Snake Standing Wins!";
        startTxt = "START VERSUS";
        startCol = Color{198, 86, 42, 255};
    }

    DrawText(legend, WINDOW_WIDTH / 2 - MeasureText(legend, 13) / 2, (int)y, 13, Color{186, 206, 182, 210});
    y += 28.f;

    bool clickedStart = DrawGlassButton({WINDOW_WIDTH * 0.5f - 145.f, y, 290.f, 54.f},
                                        startTxt, startCol, 23, true);
    if (clickedStart || IsKeyPressed(KEY_ENTER)) {
        actions.startGame = true;
    }
}

// ============================================================================
// 9. Pause and Game Over Overlays
// ============================================================================

static void DrawPauseOverlay(UIActions& actions) {
    DrawRectangle(0, HUD_HEIGHT, WINDOW_WIDTH, WINDOW_HEIGHT - HUD_HEIGHT, Color{8, 14, 10, 148});

    float pw = 340.f;
    float ph = 220.f;
    float px = (WINDOW_WIDTH - pw) * 0.5f;
    float py = (WINDOW_HEIGHT - ph) * 0.5f + 24.f;
    DrawRectangleRounded({px, py, pw, ph}, 0.09f, 12, Color{22, 34, 24, 240});
    DrawRectangleRoundedLinesEx({px, py, pw, ph}, 0.09f, 12, 2.f, Color{112, 178, 104, 180});

    const char* t = "PAUSED";
    DrawText(t, WINDOW_WIDTH / 2 - MeasureText(t, 36) / 2, (int)py + 28, 36, Color{176, 240, 148, 255});

    if (DrawGlassButton({px + 50.f, py + 92.f, pw - 100.f, 46.f}, "Resume", Color{46, 142, 74, 255}, 20, true)) {
        actions.togglePause = true;
        actions.clickedUI = true;
    }
    if (DrawGlassButton({px + 50.f, py + 150.f, pw - 100.f, 46.f}, "Main Menu", Color{68, 78, 86, 240}, 20, false)) {
        actions.backToMenu = true;
        actions.clickedUI = true;
    }
}

static void DrawVersusGameOver(const GameState& state, float fade, UIActions& actions) {
    float pw = 540.f;
    float ph = 406.f;
    float px = (WINDOW_WIDTH - pw) * 0.5f;
    float py = (WINDOW_HEIGHT - ph) * 0.5f + 22.f - (1.f - fade) * 18.f;
    Rectangle panel = {px, py, pw, ph};

    bool hasWinner = (state.winnerIndex == 0 || state.winnerIndex == 1);
    Color accent = Color{255, 214, 92, 255};
    std::string title = "IT'S A DRAW!";
    if (hasWinner) {
        accent = GetSnakePalette(state.snakes[state.winnerIndex].skinId).swatchColor;
        title = state.snakes[state.winnerIndex].name + " WINS!";
    }

    DrawRectangleRounded({px + 5.f, py + 8.f, pw, ph}, 0.07f, 12, Color{0, 0, 0, (unsigned char)(fade * 130.f)});
    DrawRectangleRounded(panel, 0.07f, 12, Color{22, 28, 24, (unsigned char)(fade * 242.f)});
    DrawRectangleRoundedLinesEx(panel, 0.07f, 12, 2.2f, WithAlpha(accent, 225));

    DrawText(title.c_str(), WINDOW_WIDTH / 2 - MeasureText(title.c_str(), 40) / 2, (int)py + 26, 40, accent);
    DrawText(state.winReason.c_str(), WINDOW_WIDTH / 2 - MeasureText(state.winReason.c_str(), 18) / 2,
             (int)py + 76, 18, Color{216, 224, 216, 240});

    // Side-by-side player summary cards
    float cardGap = 16.f;
    float cw = (pw - 64.f - cardGap) * 0.5f;
    float cy = py + 114.f;
    for (int p = 0; p < 2; p++) {
        const SnakeEntity& s = state.snakes[p];
        const SnakePalette& pal = GetSnakePalette(s.skinId);
        bool won = (state.winnerIndex == p);
        Rectangle cr = {px + 32.f + (cw + cardGap) * p, cy, cw, 134.f};

        Color cardBg = Color{30, 34, 32, 235};
        Color cardBorder = Color{255, 255, 255, 42};
        float cardThick = 1.2f;
        if (won) {
            cardBg = Color{36, 48, 38, 245};
            cardBorder = pal.swatchColor;
            cardThick = 2.2f;
        }
        DrawRectangleRounded(cr, 0.14f, 8, cardBg);
        DrawRectangleRoundedLinesEx(cr, 0.14f, 8, cardThick, cardBorder);

        std::string header = s.name;
        if (won) header += "  [WINNER]";
        DrawText(header.c_str(), (int)cr.x + 16, (int)cr.y + 14, 17, pal.swatchColor);

        std::string sc = "Score:  " + std::to_string(s.score);
        std::string ln = "Length: " + std::to_string(s.length);
        std::string ap = "Fruits: " + std::to_string(s.applesEaten + s.bonusEaten);
        std::string ws = "Series Wins: " + std::to_string(state.winCounts[p]);
        DrawText(sc.c_str(), (int)cr.x + 16, (int)cr.y + 42, 19, WHITE);
        DrawText(ln.c_str(), (int)cr.x + 16, (int)cr.y + 68, 16, Color{205, 218, 204, 240});
        DrawText(ap.c_str(), (int)cr.x + 16, (int)cr.y + 88, 16, Color{205, 218, 204, 240});
        DrawText(ws.c_str(), (int)cr.x + 16, (int)cr.y + 109, 15, Color{255, 218, 96, 240});
    }

    bool replay = DrawGlassButton({px + 95.f, py + 272.f, pw - 190.f, 50.f},
                                  "REMATCH", Color{44, 148, 72, 255}, 21, true);
    if (replay || IsKeyPressed(KEY_ENTER)) {
        actions.playAgain = true;
    }
    if (DrawGlassButton({px + 95.f, py + 334.f, pw - 190.f, 46.f},
                        "BACK TO MENU", Color{64, 76, 86, 240}, 19, false)) {
        actions.backToMenu = true;
        actions.clickedUI = true;
    }
}

static void DrawSoloGameOver(const GameState& state, float fade, UIActions& actions) {
    const SnakeEntity& p1 = state.snakes[0];
    float pw = 460.f;
    float ph = 356.f;
    float px = (WINDOW_WIDTH - pw) * 0.5f;
    float py = (WINDOW_HEIGHT - ph) * 0.5f + 20.f - (1.f - fade) * 18.f;
    Rectangle panel = {px, py, pw, ph};

    Color borderCol = Color{210, 82, 72, 200};
    const char* title = "GAME OVER";
    Color titleCol = Color{242, 92, 82, 255};
    if (state.newHighScore) {
        borderCol = Color{255, 214, 86, 220};
        title = "NEW RECORD!";
        titleCol = Color{255, 224, 96, 255};
    }

    DrawRectangleRounded({px + 5.f, py + 8.f, pw, ph}, 0.07f, 12, Color{0, 0, 0, (unsigned char)(fade * 130.f)});
    DrawRectangleRounded(panel, 0.07f, 12, Color{24, 28, 24, (unsigned char)(fade * 240.f)});
    DrawRectangleRoundedLinesEx(panel, 0.07f, 12, 2.f, borderCol);

    DrawText(title, WINDOW_WIDTH / 2 - MeasureText(title, 42) / 2, (int)py + 28, 42, titleCol);

    std::string finalLine = p1.name + "   |   Score: " + std::to_string(p1.score);
    DrawText(finalLine.c_str(), WINDOW_WIDTH / 2 - MeasureText(finalLine.c_str(), 22) / 2,
             (int)py + 86, 22, RAYWHITE);

    float cardGap = 12.f;
    float cw = (pw - 64.f - cardGap * 2.f) / 3.f;
    float cy = py + 132.f;

    int bestCombo = 1;
    if (p1.maxCombo > 1) bestCombo = p1.maxCombo;

    const char* labels[3] = {"BEST", "LENGTH", "MAX COMBO"};
    std::string vals[3] = {
        std::to_string(state.highScore),
        std::to_string(p1.length),
        "x" + std::to_string(bestCombo)
    };
    Color valCols[3] = {Color{255, 218, 92, 255}, Color{154, 232, 134, 255}, Color{132, 216, 250, 255}};

    for (int i = 0; i < 3; i++) {
        Rectangle cr = {px + 32.f + (cw + cardGap) * i, cy, cw, 64.f};
        DrawRectangleRounded(cr, 0.2f, 8, Color{36, 44, 38, 235});
        DrawRectangleRoundedLinesEx(cr, 0.2f, 8, 1.f, Color{255, 255, 255, 36});
        DrawText(labels[i], (int)(cr.x + (cr.width - MeasureText(labels[i], 11)) * 0.5f),
                 (int)cr.y + 11, 11, Color{168, 184, 168, 255});
        DrawText(vals[i].c_str(), (int)(cr.x + (cr.width - MeasureText(vals[i].c_str(), 24)) * 0.5f),
                 (int)cr.y + 28, 24, valCols[i]);
    }

    bool replay = DrawGlassButton({px + 68.f, py + 220.f, pw - 136.f, 48.f},
                                  "PLAY AGAIN", Color{44, 148, 72, 255}, 21, true);
    if (replay || IsKeyPressed(KEY_ENTER)) {
        actions.playAgain = true;
    }
    if (DrawGlassButton({px + 68.f, py + 280.f, pw - 136.f, 46.f},
                        "BACK TO MENU", Color{64, 76, 86, 240}, 19, false)) {
        actions.backToMenu = true;
        actions.clickedUI = true;
    }
}

static void DrawGameOverOverlay(const GameState& state, UIActions& actions) {
    float fade = SmoothStep(0.f, 0.45f, state.deathTimer);
    DrawRectangle(0, 0, WINDOW_WIDTH, WINDOW_HEIGHT, Color{10, 10, 12, (unsigned char)(fade * 172.f)});

    if (state.mode == MODE_VERSUS) {
        DrawVersusGameOver(state, fade, actions);
    } else {
        DrawSoloGameOver(state, fade, actions);
    }
}

// ============================================================================
// 10. Public Entry Point: Render One Complete Frame
// ============================================================================

UIActions RenderGameFrame(GameState& state, const GameAssets& assets) {
    UIActions actions = {};

    BeginDrawing();
    ClearBackground(Color{16, 24, 16, 255});

    Camera2D cam = {};
    cam.offset = {state.shakeOffset.x, state.shakeOffset.y};
    cam.target = {0.f, 0.f};
    cam.rotation = 0.f;
    cam.zoom = 1.f;

    BeginMode2D(cam);

    DrawTexture(assets.boardTex, 0, HUD_HEIGHT, WHITE);
    DrawObstacles(state, assets);
    DrawFoodItems(state, assets);

    // Draw snakes (in Versus, draw the surviving winner on top)
    if (state.mode == MODE_VERSUS) {
        if (!state.snakes[0].alive && state.snakes[1].alive) {
            DrawRealisticSnake(state.snakes[0], state, assets);
            DrawRealisticSnake(state.snakes[1], state, assets);
        } else {
            DrawRealisticSnake(state.snakes[1], state, assets);
            DrawRealisticSnake(state.snakes[0], state, assets);
        }
    } else {
        DrawRealisticSnake(state.snakes[0], state, assets);
    }

    DrawDappledSunlight(state, assets);
    DrawFX(state, assets);

    EndMode2D();

    if (state.screen != SCREEN_MENU) {
        DrawHUD(state, assets, actions);
    } else {
        DrawMenuOverlay(state, actions);
    }

    if (state.screen == SCREEN_PAUSED) {
        DrawPauseOverlay(actions);
    } else if (state.screen == SCREEN_GAMEOVER) {
        DrawGameOverOverlay(state, actions);
    }

    EndDrawing();
    return actions;
}
