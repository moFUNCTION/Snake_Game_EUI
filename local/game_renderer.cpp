#include "game_renderer.h"

#include <cmath>
#include <cstring>
#include <vector>
#include <algorithm>
#include <string>

namespace {

constexpr float RAD2DEG_F = 57.2957795f;
constexpr float PI_F = 3.14159265f;

struct SpinePoint {
    Vector2 pos;
    Vector2 tangent;
    Vector2 normal;
    float radius;
    float segIndex; // 0.0 at head -> len-1 at tail tip
    float arcDist;  // cumulative pixel distance from head
};

float Clamp01(float v) {
    return std::clamp(v, 0.f, 1.f);
}

float SmoothStep(float edge0, float edge1, float x) {
    float t = Clamp01((x - edge0) / (edge1 - edge0));
    return t * t * (3.f - 2.f * t);
}

Color WithAlpha(Color c, unsigned char a) {
    return Color{c.r, c.g, c.b, a};
}

Color BlendColor(Color a, Color b, float t) {
    t = Clamp01(t);
    return Color{
        (unsigned char)(a.r + (b.r - a.r) * t),
        (unsigned char)(a.g + (b.g - a.g) * t),
        (unsigned char)(a.b + (b.b - a.b) * t),
        (unsigned char)(a.a + (b.a - a.a) * t)
    };
}

Vector2 CatmullRom(Vector2 p0, Vector2 p1, Vector2 p2, Vector2 p3, float t) {
    float t2 = t * t;
    float t3 = t2 * t;
    return {
        0.5f * ((2.f * p1.x) +
                (-p0.x + p2.x) * t +
                (2.f * p0.x - 5.f * p1.x + 4.f * p2.x - p3.x) * t2 +
                (-p0.x + 3.f * p1.x - 3.f * p2.x + p3.x) * t3),
        0.5f * ((2.f * p1.y) +
                (-p0.y + p2.y) * t +
                (2.f * p0.y - 5.f * p1.y + 4.f * p2.y - p3.y) * t2 +
                (-p0.y + 3.f * p1.y - 3.f * p2.y + p3.y) * t3)
    };
}

Vector2 RotateLocal(Vector2 local, float angleRad) {
    float c = cosf(angleRad);
    float s = sinf(angleRad);
    return {local.x * c - local.y * s, local.x * s + local.y * c};
}

Vector2 TransformPoint(Vector2 origin, Vector2 local, float angleRad) {
    Vector2 r = RotateLocal(local, angleRad);
    return {origin.x + r.x, origin.y + r.y};
}

void DrawShadowSprite(const GameAssets& assets, Vector2 center, float w, float h, float alpha) {
    Rectangle src = {0.f, 0.f, (float)assets.shadowTex.width, (float)assets.shadowTex.height};
    Rectangle dst = {center.x, center.y, w, h};
    DrawTexturePro(assets.shadowTex, src, dst, {w * 0.5f, h * 0.5f}, 0.f,
                   Color{255, 255, 255, (unsigned char)(Clamp01(alpha) * 255.f)});
}

void DrawGlowSprite(const GameAssets& assets, Vector2 center, float size, Color tint) {
    Rectangle src = {0.f, 0.f, (float)assets.glowTex.width, (float)assets.glowTex.height};
    Rectangle dst = {center.x, center.y, size, size};
    DrawTexturePro(assets.glowTex, src, dst, {size * 0.5f, size * 0.5f}, 0.f, tint);
}

void DrawScaleSprite(const GameAssets& assets, Vector2 center, float length, float width, float angleDeg, Color tint) {
    Rectangle src = {0.f, 0.f, (float)assets.scaleTex.width, (float)assets.scaleTex.height};
    Rectangle dst = {center.x, center.y, width, length};
    DrawTexturePro(assets.scaleTex, src, dst, {width * 0.5f, length * 0.5f}, angleDeg + 90.f, tint);
}

bool DrawGlassButton(Rectangle rect, const char* text, Color baseColor, int fontSize, bool highlighted = false) {
    Vector2 mouse = GetMousePosition();
    bool hovered = CheckCollisionPointRec(mouse, rect);
    bool pressed = hovered && IsMouseButtonDown(MOUSE_LEFT_BUTTON);

    float lift = hovered && !pressed ? -2.f : (pressed ? 1.f : 0.f);
    Rectangle r = {rect.x, rect.y + lift, rect.width, rect.height};

    // Subtle drop shadow
    DrawRectangleRounded({r.x, r.y + 4.f, r.width, r.height}, 0.28f, 10, Color{0, 0, 0, hovered ? (unsigned char)115 : (unsigned char)80});

    Color fill = hovered ? ColorBrightness(baseColor, 0.14f) : baseColor;
    if (pressed) fill = ColorBrightness(baseColor, -0.10f);
    DrawRectangleRounded(r, 0.28f, 10, fill);

    // Top glass highlight bar
    DrawRectangleRounded({r.x + 3.f, r.y + 2.f, r.width - 6.f, r.height * 0.42f}, 0.35f, 8,
                         Color{255, 255, 255, hovered ? (unsigned char)42 : (unsigned char)24});

    Color border = highlighted ? Color{255, 224, 112, 235}
                 : hovered ? Color{240, 248, 235, 210}
                           : Color{255, 255, 255, 72};
    DrawRectangleRoundedLinesEx(r, 0.28f, 10, highlighted ? 2.5f : 1.6f, border);

    int textW = MeasureText(text, fontSize);
    int tx = (int)(r.x + (r.width - textW) * 0.5f);
    int ty = (int)(r.y + (r.height - fontSize) * 0.5f);
    DrawText(text, tx + 1, ty + 2, fontSize, Color{0, 0, 0, 120});
    DrawText(text, tx, ty, fontSize, WHITE);

    return hovered && IsMouseButtonPressed(MOUSE_LEFT_BUTTON);
}

// Builds smooth Catmull-Rom spine points with slithering undulation & digestion bulges
std::vector<SpinePoint> BuildSnakeSpine(const GameState& state) {
    int count = state.length;
    std::vector<Vector2> ctrl;
    ctrl.reserve(count + 2);

    float p = state.gameOver ? state.moveProgress : state.moveProgress;
    // Slight ease for smoother momentum feel
    for (int i = 0; i < count; i++) {
        Vector2 a = GridToWorldCenter(state.prevSegments[i].x, state.prevSegments[i].y);
        Vector2 b = GridToWorldCenter(state.segments[i].x, state.segments[i].y);
        ctrl.push_back({a.x + (b.x - a.x) * p, a.y + (b.y - a.y) * p});
    }

    // Add recoil on game over impact
    if (state.gameOver && state.deathTimer < 0.45f) {
        float recoil = sinf(state.deathTimer * 28.f) * expf(-state.deathTimer * 6.5f) * 4.5f;
        Vector2 rv = {-cosf(state.deathCauseAngle) * recoil, -sinf(state.deathCauseAngle) * recoil};
        ctrl[0].x += rv.x;
        ctrl[0].y += rv.y;
    }

    // Extrapolate phantom endpoints for smooth Catmull-Rom tangents
    Vector2 startExt = {ctrl[0].x + (ctrl[0].x - ctrl[1].x), ctrl[0].y + (ctrl[0].y - ctrl[1].y)};
    Vector2 endExt = {ctrl[count - 1].x + (ctrl[count - 1].x - ctrl[count - 2].x),
                      ctrl[count - 1].y + (ctrl[count - 1].y - ctrl[count - 2].y)};

    const int SUBDIV = 7;
    std::vector<SpinePoint> raw;
    raw.reserve((count - 1) * SUBDIV + 1);

    for (int i = 0; i < count - 1; i++) {
        Vector2 p0 = (i == 0) ? startExt : ctrl[i - 1];
        Vector2 p1 = ctrl[i];
        Vector2 p2 = ctrl[i + 1];
        Vector2 p3 = (i + 2 >= count) ? endExt : ctrl[i + 2];

        int steps = (i == count - 2) ? SUBDIV + 1 : SUBDIV;
        for (int s = 0; s < steps; s++) {
            float t = (float)s / (float)SUBDIV;
            SpinePoint sp{};
            sp.pos = CatmullRom(p0, p1, p2, p3, t);
            sp.segIndex = (float)i + t;
            raw.push_back(sp);
        }
    }

    // First pass: tangents & normals
    float totalArc = 0.f;
    for (size_t i = 0; i < raw.size(); i++) {
        Vector2 a = raw[(i == 0) ? 0 : i - 1].pos;
        Vector2 b = raw[(i + 1 >= raw.size()) ? raw.size() - 1 : i + 1].pos;
        float dx = b.x - a.x;
        float dy = b.y - a.y;
        float len = sqrtf(dx * dx + dy * dy);
        if (len < 0.0001f) {
            Vector2 dv = DirToVec(state.dir);
            raw[i].tangent = dv;
        } else {
            // Note: raw goes head->tail, so head-facing forward tangent is (a - b)
            raw[i].tangent = {-dx / len, -dy / len};
        }
        raw[i].normal = {-raw[i].tangent.y, raw[i].tangent.x};

        if (i > 0) {
            float ddx = raw[i].pos.x - raw[i - 1].pos.x;
            float ddy = raw[i].pos.y - raw[i - 1].pos.y;
            totalArc += sqrtf(ddx * ddx + ddy * ddy);
        }
        raw[i].arcDist = totalArc;
    }

    // Second pass: apply subtle realistic sinusoidal slither undulation + organic radius profile
    float maxSeg = (float)(count - 1);
    for (size_t i = 0; i < raw.size(); i++) {
        float seg = raw[i].segIndex;

        // Lateral serpentine slither wave (damped at head and tail tip)
        float headDamp = SmoothStep(0.05f, 1.85f, seg);
        float tailDamp = SmoothStep(maxSeg, maxSeg - 1.4f, seg);
        float slither = sinf(raw[i].arcDist * 0.048f - state.slitherPhase * 2.f * PI_F) * 3.1f * headDamp * tailDamp;
        raw[i].pos.x += raw[i].normal.x * slither;
        raw[i].pos.y += raw[i].normal.y * slither;

        // Organic snake silhouette: cinched neck -> muscular mid-body -> fine tapering tail
        float r = 13.6f;
        if (seg < 1.15f) {
            float t = seg / 1.15f;
            r = 10.6f + 3.0f * SmoothStep(0.f, 1.f, t);
        } else {
            float bodyT = (seg - 1.15f) / std::max(0.5f, maxSeg - 1.15f);
            if (bodyT < 0.42f) {
                r = 13.6f + sinf((bodyT / 0.42f) * PI_F) * 0.8f;
            } else {
                float tailT = (bodyT - 0.42f) / 0.58f;
                r = 13.6f * (1.f - powf(tailT, 1.45f)) + 2.2f * powf(tailT, 1.45f);
            }
        }

        // Traveling digestion bulge(s) after eating food!
        for (int b = 0; b < MAX_BULGES; b++) {
            if (!state.bulges[b].active) continue;
            float dist = seg - state.bulges[b].progress;
            float swell = expf(-(dist * dist) / 0.72f) * 4.8f * state.bulges[b].strength;
            r += swell;
        }

        raw[i].radius = r;
    }

    // Recompute clean tangents after lateral slither displacement
    for (size_t i = 0; i < raw.size(); i++) {
        Vector2 prev = raw[(i == 0) ? 0 : i - 1].pos;
        Vector2 next = raw[(i + 1 >= raw.size()) ? raw.size() - 1 : i + 1].pos;
        float dx = prev.x - next.x; // points tail -> head
        float dy = prev.y - next.y;
        float len = sqrtf(dx * dx + dy * dy);
        if (len > 0.0001f) {
            raw[i].tangent = {dx / len, dy / len};
            raw[i].normal = {-raw[i].tangent.y, raw[i].tangent.x};
        }
    }

    return raw;
}

void DrawSnakeHead(const GameState& state,
                   const GameAssets& assets,
                   const SpinePoint& headPt,
                   const SnakePalette& pal) {
    Vector2 pos = headPt.pos;
    float angle = atan2f(headPt.tangent.y, headPt.tangent.x);
    float angleDeg = angle * RAD2DEG_F;

    // 1. Ground contact shadow
    DrawShadowSprite(assets, {pos.x + 5.f, pos.y + 7.f}, 44.f, 36.f, 0.50f);

    // 2. Animated forked crimson tongue (extends in front of snout)
    if (state.tongueExtend > 0.02f) {
        float ext = state.tongueExtend * 22.f;
        float wiggle = sinf(state.totalTime * 44.f) * 2.2f * state.tongueExtend;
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

    // 3. Optional jaw-opening lunge when right next to food
    if (state.mouthOpen > 0.05f) {
        float gape = state.mouthOpen * 7.5f;
        Vector2 mBack = TransformPoint(pos, {4.f, 0.f}, angle);
        Vector2 mTop = TransformPoint(pos, {17.5f, -gape * 0.85f}, angle);
        Vector2 mBot = TransformPoint(pos, {17.5f, gape * 0.85f}, angle);
        DrawTriangle(mBack, mBot, mTop, Color{112, 22, 34, 255});
        DrawTriangle(mBack,
                     TransformPoint(pos, {15.f, gape * 0.45f}, angle),
                     TransformPoint(pos, {15.f, -gape * 0.45f}, angle),
                     Color{185, 52, 68, 255});
        // Tiny sharp ivory fangs
        if (state.mouthOpen > 0.28f) {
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

    // 4. Sculpted realistic viper/python head shape (wider temporal cheeks + rounded snout)
    auto drawHeadBlob = [&](float expand, Color col) {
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

        // Fill triangular jaw sides cleanly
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
    };

    // Dark outer contour
    Color contour = BlendColor(pal.bodyDark, BLACK, 0.42f);
    drawHeadBlob(2.0f, contour);

    // Shaded base head volume
    drawHeadBlob(0.0f, pal.headBase);

    // Sunlit brow/cheek shading
    DrawCircleV(TransformPoint(pos, {4.5f, -3.5f}, angle), 8.2f, WithAlpha(pal.bodyLight, 95));
    DrawCircleV(TransformPoint(pos, {-1.5f, 4.5f}, angle), 7.8f, WithAlpha(pal.bodyDark, 80));

    // Overlapping crown head scales for tactile realism
    DrawScaleSprite(assets, TransformPoint(pos, {-4.5f, -5.2f}, angle), 9.5f, 8.2f, angleDeg, pal.bodyBase);
    DrawScaleSprite(assets, TransformPoint(pos, {-4.5f, 5.2f}, angle), 9.5f, 8.2f, angleDeg, pal.bodyBase);
    DrawScaleSprite(assets, TransformPoint(pos, {1.5f, -6.5f}, angle), 8.8f, 7.2f, angleDeg, pal.bodyLight);
    DrawScaleSprite(assets, TransformPoint(pos, {1.5f, 6.5f}, angle), 8.8f, 7.2f, angleDeg, pal.bodyBase);
    DrawScaleSprite(assets, TransformPoint(pos, {2.f, 0.f}, angle), 11.f, 9.2f, angleDeg, pal.headBase);
    DrawScaleSprite(assets, TransformPoint(pos, {9.2f, 0.f}, angle), 8.8f, 7.8f, angleDeg, pal.bodyLight);

    // Signature viper diamond/arrowhead crown marking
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

    // Snout glossy specular highlight
    DrawCircleV(TransformPoint(pos, {10.5f, -2.5f}, angle), 3.4f, Color{255, 255, 240, 88});
    DrawCircleV(TransformPoint(pos, {6.5f, -4.5f}, angle), 2.2f, Color{255, 255, 245, 72});

    // Twin nostrils near snout tip
    DrawCircleV(TransformPoint(pos, {15.5f, -3.2f}, angle), 1.35f, Color{14, 18, 14, 225});
    DrawCircleV(TransformPoint(pos, {15.5f, 3.2f}, angle), 1.35f, Color{14, 18, 14, 225});

    // 5. Realistic layered eyes (amber iris, vertical slit pupil, catchlight, blinking eyelid)
    const float eyeOffsets[2] = {-7.6f, 7.6f};
    for (int e = 0; e < 2; e++) {
        Vector2 eyePos = TransformPoint(pos, {6.6f, eyeOffsets[e]}, angle);

        // Dark recessed eye socket / brow ridge
        DrawCircleV(eyePos, 5.1f, contour);
        DrawCircleV(TransformPoint(pos, {6.8f, eyeOffsets[e] * 0.88f}, angle), 4.8f, pal.bodyDark);

        if (state.gameOver) {
            // Dizzy X-slit reptile eyes on crash
            DrawCircleV(eyePos, 4.0f, BlendColor(pal.irisColor, GRAY, 0.35f));
            Vector2 x1 = TransformPoint(eyePos, {-2.2f, -2.2f}, angle);
            Vector2 x2 = TransformPoint(eyePos, {2.2f, 2.2f}, angle);
            Vector2 x3 = TransformPoint(eyePos, {-2.2f, 2.2f}, angle);
            Vector2 x4 = TransformPoint(eyePos, {2.2f, -2.2f}, angle);
            DrawLineEx(x1, x2, 1.8f, pal.pupilColor);
            DrawLineEx(x3, x4, 1.8f, pal.pupilColor);
        } else if (state.blinkAmount > 0.65f) {
            // Closed blinking eyelid
            DrawCircleV(eyePos, 4.1f, pal.headBase);
            DrawLineEx(
                TransformPoint(eyePos, {-3.4f, 0.f}, angle),
                TransformPoint(eyePos, {3.4f, 0.f}, angle),
                1.5f, contour
            );
        } else {
            // Glowing reptile iris
            DrawCircleV(eyePos, 4.1f, pal.irisColor);
            DrawCircleV(eyePos, 2.7f, Color{255, 240, 145, 110});

            // Razor vertical slit pupil (oriented along eye's vertical axis)
            Vector2 pTop = TransformPoint(eyePos, {0.f, -3.1f}, angle);
            Vector2 pBot = TransformPoint(eyePos, {0.f, 3.1f}, angle);
            DrawLineEx(pTop, pBot, 1.95f, pal.pupilColor);
            DrawCircleV(eyePos, 1.45f, pal.pupilColor);

            // Crisp glossy wet catchlights
            DrawCircleV(TransformPoint(eyePos, {1.4f, -1.5f}, angle), 1.25f, WHITE);
            DrawCircleV(TransformPoint(eyePos, {-1.1f, 1.3f}, angle), 0.7f, Color{255, 255, 255, 190});

            // Subtle eyelid closing partial overlay
            if (state.blinkAmount > 0.05f) {
                float lidR = 4.2f * state.blinkAmount;
                DrawCircleV(TransformPoint(eyePos, {0.f, (e == 0 ? -4.f + lidR : 4.f - lidR)}, angle), lidR, pal.headBase);
            }
        }
    }
}

void DrawRealisticSnake(const GameState& state, const GameAssets& assets) {
    if (state.length < 2) return;

    const SnakePalette& pal = GetSnakePalette(state.skinId);
    std::vector<SpinePoint> spine = BuildSnakeSpine(state);
    if (spine.size() < 2) return;

    Color contour = BlendColor(pal.bodyDark, BLACK, 0.42f);

    // Layer 1: Ground contact shadow (under entire continuous snake body)
    for (int i = (int)spine.size() - 1; i >= 0; i -= 2) {
        const SpinePoint& sp = spine[i];
        float sSize = sp.radius * 2.6f;
        DrawShadowSprite(assets, {sp.pos.x + 4.5f, sp.pos.y + 6.5f}, sSize, sSize * 0.92f, 0.36f);
    }

    // Layer 2: Smooth dark outer contour
    for (int i = (int)spine.size() - 1; i >= 0; i--) {
        const SpinePoint& sp = spine[i];
        DrawCircleV(sp.pos, sp.radius + 1.85f, contour);
    }

    // Layer 3: Continuous cylindrical shaded core (belly edge -> dark flank -> base tone)
    for (int i = (int)spine.size() - 1; i >= 0; i--) {
        const SpinePoint& sp = spine[i];
        // Underbelly warm cream hint on bottom-right side
        Vector2 bellyPos = {sp.pos.x + 1.4f, sp.pos.y + 1.8f};
        DrawCircleV(bellyPos, sp.radius * 0.98f, pal.belly);
        DrawCircleV(sp.pos, sp.radius * 0.96f, pal.bodyDark);
        Vector2 corePos = {sp.pos.x - 0.8f, sp.pos.y - 0.8f};
        DrawCircleV(corePos, sp.radius * 0.88f, pal.bodyBase);
    }

    // Layer 4: Overlapping staggered individual diamond reptile scales! (tail -> head)
    const float scaleStepPx = 5.4f;
    float nextArc = spine.back().arcDist;
    int rowIdx = 0;
    for (int i = (int)spine.size() - 1; i >= 0; i--) {
        const SpinePoint& sp = spine[i];
        if (sp.arcDist > nextArc + 0.5f && i != 0) continue;
        nextArc = sp.arcDist - scaleStepPx;

        float angleDeg = atan2f(sp.tangent.y, sp.tangent.x) * RAD2DEG_F;
        float r = sp.radius;
        bool isStagger = (rowIdx % 2 == 1);

        // Authentic repeating dorsal diamond/saddle band pattern
        float bandWave = sinf(sp.arcDist * 0.088f);
        bool isDarkBand = (bandWave > 0.36f);
        bool isAccentRim = (bandWave > 0.14f && bandWave <= 0.36f);

        Color dorsalCol = isDarkBand ? pal.patternDark
                        : isAccentRim ? pal.patternAccent
                                      : pal.bodyBase;
        Color flankColTop = isDarkBand ? BlendColor(pal.patternDark, pal.bodyLight, 0.32f) : pal.bodyLight;
        Color flankColBot = isDarkBand ? BlendColor(pal.patternDark, pal.bodyDark, 0.4f) : pal.bodyDark;

        float sLen = std::max(5.5f, r * 0.95f);
        float sWid = std::max(4.5f, r * 0.72f);

        if (r > 6.2f) {
            if (isStagger) {
                // Two flank scales + subtle belly trim
                DrawScaleSprite(assets,
                    {sp.pos.x + sp.normal.x * (r * 0.46f), sp.pos.y + sp.normal.y * (r * 0.46f)},
                    sLen * 0.92f, sWid * 0.85f, angleDeg, flankColTop);
                DrawScaleSprite(assets,
                    {sp.pos.x - sp.normal.x * (r * 0.46f), sp.pos.y - sp.normal.y * (r * 0.46f)},
                    sLen * 0.92f, sWid * 0.85f, angleDeg, flankColBot);
                DrawScaleSprite(assets, sp.pos, sLen * 0.96f, sWid * 0.95f, angleDeg, dorsalCol);
            } else {
                // Central dorsal crest scale flanked by glossy side scales
                DrawScaleSprite(assets,
                    {sp.pos.x + sp.normal.x * (r * 0.56f), sp.pos.y + sp.normal.y * (r * 0.56f)},
                    sLen * 0.84f, sWid * 0.76f, angleDeg, BlendColor(pal.bodyLight, pal.belly, 0.25f));
                DrawScaleSprite(assets,
                    {sp.pos.x - sp.normal.x * (r * 0.56f), sp.pos.y - sp.normal.y * (r * 0.56f)},
                    sLen * 0.84f, sWid * 0.76f, angleDeg, pal.bodyDark);
                DrawScaleSprite(assets, sp.pos, sLen * 1.05f, sWid * 1.02f, angleDeg, dorsalCol);
            }
        } else {
            // Sleek fine tail scales
            DrawScaleSprite(assets, sp.pos, sLen * 1.15f, sWid * 1.08f, angleDeg, dorsalCol);
        }

        rowIdx++;
    }

    // Layer 5: Continuous glossy specular wet-skin sheen along sunlit upper ridge
    for (int i = (int)spine.size() - 1; i > 0; i--) {
        const SpinePoint& a = spine[i];
        const SpinePoint& b = spine[i - 1];
        // Light comes from top-left (-0.65, -0.76)
        Vector2 ha = {a.pos.x - a.radius * 0.34f, a.pos.y - a.radius * 0.38f};
        Vector2 hb = {b.pos.x - b.radius * 0.34f, b.pos.y - b.radius * 0.38f};
        float thick = std::max(1.2f, a.radius * 0.26f);
        DrawLineEx(ha, hb, thick, Color{255, 255, 238, 62});
        DrawLineEx({ha.x - 0.5f, ha.y - 0.5f}, {hb.x - 0.5f, hb.y - 0.5f}, thick * 0.42f, Color{255, 255, 255, 75});
    }

    // Subtle sheen highlight right over any active digestion bulge
    for (int b = 0; b < MAX_BULGES; b++) {
        if (!state.bulges[b].active) continue;
        float target = state.bulges[b].progress;
        for (size_t i = 0; i < spine.size(); i++) {
            if (fabsf(spine[i].segIndex - target) < 0.16f) {
                DrawGlowSprite(assets, {spine[i].pos.x - 3.f, spine[i].pos.y - 4.f},
                               spine[i].radius * 1.7f, Color{255, 255, 225, 75});
                break;
            }
        }
    }

    // Layer 6: Sculpted realistic head
    DrawSnakeHead(state, assets, spine[0], pal);
}

void DrawObstacles(const GameState& state, const GameAssets& assets) {
    for (int i = 0; i < state.activeObsCount; i++) {
        Vector2 c = GridToWorldCenter(state.obstacles[i].x, state.obstacles[i].y);
        // Bump shake on the rock the snake crashed into
        if (state.gameOver && state.crashedObsIndex == i && state.deathTimer < 0.4f) {
            float j = sinf(state.deathTimer * 52.f) * expf(-state.deathTimer * 8.f) * 4.5f;
            c.x += j;
        }

        DrawShadowSprite(assets, {c.x + 4.f, c.y + 6.f}, 44.f, 36.f, 0.55f);
        Rectangle src = {0.f, 0.f, (float)assets.rockTex.width, (float)assets.rockTex.height};
        float size = CELL_SIZE + 6.f;
        Rectangle dst = {c.x, c.y, size, size};
        DrawTexturePro(assets.rockTex, src, dst, {size * 0.5f, size * 0.5f}, 0.f, WHITE);
    }
}

void DrawFoodItem(const GameState& state, const GameAssets& assets) {
    Vector2 c = GridToWorldCenter(state.foodPos.x, state.foodPos.y);
    bool isBonus = (state.foodType == FOOD_BONUS);

    // Bounce-in spawn animation
    float s = state.foodSpawnAnim;
    float bounceScale = (s < 1.f)
        ? 1.f + sinf(s * PI_F * 1.45f) * (1.f - s) * 0.45f
        : 1.f;
    float popIn = std::min(1.f, s * 1.35f) * bounceScale;

    float bob = sinf(state.totalTime * (isBonus ? 5.2f : 3.4f)) * (isBonus ? 2.6f : 1.5f);
    float pulse = 1.f + sinf(state.totalTime * (isBonus ? 6.0f : 3.4f)) * (isBonus ? 0.08f : 0.04f);

    // Ground contact shadow (shrinks subtly as food bobs higher)
    float shadowScale = 1.f - (bob * 0.04f);
    DrawShadowSprite(assets, {c.x + 2.f, c.y + 10.f}, 30.f * shadowScale * popIn, 16.f * shadowScale * popIn, 0.52f);

    Vector2 drawPos = {c.x, c.y + bob};

    if (isBonus) {
        // Radiant pulsing golden aura
        float aura = 64.f + sinf(state.totalTime * 6.5f) * 10.f;
        DrawGlowSprite(assets, drawPos, aura * popIn, Color{255, 215, 72, 130});

        // Smooth circular countdown ring around bonus fruit
        float ratio = Clamp01((float)state.bonusStepsLeft / (float)std::max(1, state.bonusStepsTotal));
        Color ringCol = (ratio < 0.25f) ? Color{255, 86, 66, 235} : Color{255, 224, 96, 225};
        DrawRing(drawPos, 19.f, 22.f, -90.f, -90.f + ratio * 360.f, 36, ringCol);
        DrawRing(drawPos, 19.f, 22.f, -90.f + ratio * 360.f, 270.f, 36, Color{0, 0, 0, 75});

        // Orbiting sparkle motes
        for (int k = 0; k < 3; k++) {
            float a = state.totalTime * 3.1f + k * (2.f * PI_F / 3.f);
            Vector2 sp = {drawPos.x + cosf(a) * 20.f, drawPos.y + sinf(a) * 14.f};
            DrawGlowSprite(assets, sp, 11.f, Color{255, 250, 190, 210});
        }
    } else {
        // Subtle warm highlight behind orchard apple
        DrawGlowSprite(assets, drawPos, 42.f * popIn, Color{255, 110, 82, 55});
    }

    const Texture2D& tex = isBonus ? assets.bonusTex : assets.appleTex;
    float drawSize = (CELL_SIZE + (isBonus ? 6.f : 4.f)) * popIn * pulse;
    float swayDeg = sinf(state.totalTime * 2.8f) * (isBonus ? 6.f : 3.5f);
    Rectangle src = {0.f, 0.f, (float)tex.width, (float)tex.height};
    Rectangle dst = {drawPos.x, drawPos.y, drawSize, drawSize};
    DrawTexturePro(tex, src, dst, {drawSize * 0.5f, drawSize * 0.5f}, swayDeg, WHITE);
}

void DrawDappledSunlight(const GameState& state, const GameAssets& assets) {
    // Gentle diagonal sunlight shafts drifting softly across the meadow
    float drift = sinf(state.totalTime * 0.25f) * 22.f;
    for (int i = 0; i < 3; i++) {
        float x = 140.f + i * 270.f + drift * (0.7f + i * 0.2f);
        DrawTriangle(
            {x, (float)HUD_HEIGHT},
            {x - 160.f, (float)WINDOW_HEIGHT},
            {x + 95.f, (float)HUD_HEIGHT},
            Color{255, 248, 200, 10}
        );
        DrawTriangle(
            {x + 95.f, (float)HUD_HEIGHT},
            {x - 160.f, (float)WINDOW_HEIGHT},
            {x - 50.f, (float)WINDOW_HEIGHT},
            Color{255, 248, 200, 10}
        );
    }

    // Floating warm fireflies / sunlit pollen motes
    for (int i = 0; i < MAX_FIREFLIES; i++) {
        const Firefly& f = state.fireflies[i];
        float pulse = 0.35f + 0.65f * (0.5f + 0.5f * sinf(f.phase * 2.4f));
        unsigned char aGlow = (unsigned char)(pulse * 125.f);
        unsigned char aCore = (unsigned char)(pulse * 220.f);
        DrawGlowSprite(assets, f.pos, f.size * 8.5f, Color{255, 242, 160, aGlow});
        DrawCircleV(f.pos, f.size * 0.62f, Color{255, 252, 210, aCore});
    }
}

void DrawFX(const GameState& state, const GameAssets& assets) {
    // Expanding shockwaves
    for (int i = 0; i < MAX_SHOCKWAVES; i++) {
        const Shockwave& sw = state.shockwaves[i];
        if (!sw.active) continue;
        float t = sw.life / sw.maxLife;
        Color c = WithAlpha(sw.color, (unsigned char)(t * 210.f));
        DrawRing(sw.pos, std::max(0.f, sw.radius - 4.f * t - 1.f), sw.radius, 0.f, 360.f, 36, c);
    }

    // Particles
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

    // Floating score popups
    for (int i = 0; i < MAX_POPUPS; i++) {
        const FloatingPopup& fp = state.popups[i];
        if (!fp.active) continue;
        float t = Clamp01(fp.life / fp.maxLife);
        unsigned char alpha = (unsigned char)(SmoothStep(0.f, 0.35f, t) * 255.f);
        int w = MeasureText(fp.text.c_str(), fp.fontSize);
        int tx = (int)(fp.pos.x - w * 0.5f);
        int ty = (int)fp.pos.y;
        DrawText(fp.text.c_str(), tx + 1, ty + 2, fp.fontSize, Color{0, 0, 0, (unsigned char)(alpha * 0.72f)});
        DrawText(fp.text.c_str(), tx, ty, fp.fontSize, WithAlpha(fp.color, alpha));
    }
}

void DrawHUD(const GameState& state, const GameAssets& assets, UIActions& actions) {
    // Rich dark botanical wood/glass top bar
    DrawRectangleGradientV(0, 0, WINDOW_WIDTH, HUD_HEIGHT,
                           Color{24, 34, 24, 255}, Color{16, 24, 18, 255});
    DrawRectangle(0, HUD_HEIGHT - 3, WINDOW_WIDTH, 3, Color{68, 92, 62, 255});
    DrawRectangle(0, HUD_HEIGHT - 1, WINDOW_WIDTH, 1, Color{12, 18, 12, 255});

    // Subtle flash tint on bonus eat
    if (state.hudFlash > 0.01f) {
        DrawRectangle(0, 0, WINDOW_WIDTH, HUD_HEIGHT - 3,
                      Color{255, 224, 112, (unsigned char)(state.hudFlash * 36.f)});
    }

    // Left: Player badge + live score with pop animation
    const SnakePalette& pal = GetSnakePalette(state.skinId);
    DrawCircle(28, 36, 15, Color{38, 52, 38, 255});
    DrawCircleLines(28, 36, 15, WithAlpha(pal.swatchColor, 220));
    DrawCircle(28, 36, 7, pal.swatchColor);
    DrawCircle(26, 33, 2, Color{255, 255, 255, 160});

    DrawText(state.playerName.c_str(), 52, 14, 18, Color{216, 232, 212, 255});

    int scoreFont = (int)(26.f + state.scorePulse * 8.f);
    std::string scoreTxt = std::to_string(state.score);
    DrawText("SCORE", 52, 42, 12, Color{148, 174, 144, 255});
    DrawText(scoreTxt.c_str(), 100, 35 - (int)(state.scorePulse * 4.f), scoreFont,
             state.scorePulse > 0.1f ? Color{255, 232, 112, 255} : WHITE);

    // Center: Combo badge OR Bonus bar OR crisp hints
    int centerX = WINDOW_WIDTH / 2;
    if (state.foodType == FOOD_BONUS && state.bonusStepsLeft > 0) {
        float barW = 190.f;
        float ratio = Clamp01((float)state.bonusStepsLeft / (float)std::max(1, state.bonusStepsTotal));
        DrawText("GOLDEN FRUIT +30", centerX - MeasureText("GOLDEN FRUIT +30", 14) / 2, 16, 14, Color{255, 226, 102, 255});
        Rectangle bg = {centerX - barW * 0.5f, 38.f, barW, 11.f};
        DrawRectangleRounded(bg, 0.6f, 8, Color{42, 38, 24, 255});
        DrawRectangleRounded({bg.x + 2.f, bg.y + 2.f, (barW - 4.f) * ratio, bg.height - 4.f}, 0.6f, 8,
                             ratio < 0.25f ? Color{255, 92, 68, 255} : Color{255, 206, 62, 255});
    } else if (state.comboCount >= 2 && state.comboTimer > 0.f) {
        float ratio = Clamp01(state.comboTimer / state.comboMaxTime);
        std::string cTxt = "COMBO x" + std::to_string(state.comboCount);
        DrawText(cTxt.c_str(), centerX - MeasureText(cTxt.c_str(), 18) / 2, 15, 18, Color{255, 212, 86, 255});
        float barW = 150.f;
        Rectangle bg = {centerX - barW * 0.5f, 40.f, barW, 8.f};
        DrawRectangleRounded(bg, 0.6f, 6, Color{42, 52, 40, 255});
        DrawRectangleRounded({bg.x + 1.f, bg.y + 1.f, (barW - 2.f) * ratio, bg.height - 2.f}, 0.6f, 6,
                             Color{255, 196, 54, 255});
    } else {
        const char* hint = "WASD / Arrows: Move   |   P / Space: Pause   |   X: End";
        DrawText(hint, centerX - MeasureText(hint, 13) / 2, 30, 13, Color{150, 174, 146, 195});
    }

    // Apple icon + eaten count
    Rectangle appleSrc = {0.f, 0.f, (float)assets.appleTex.width, (float)assets.appleTex.height};
    DrawTexturePro(assets.appleTex, appleSrc, {WINDOW_WIDTH - 280.f, 20.f, 30.f, 30.f}, {0, 0}, 0.f, WHITE);
    std::string appleTxt = std::to_string(state.applesEaten + state.bonusEaten);
    DrawText(appleTxt.c_str(), WINDOW_WIDTH - 246, 25, 20, Color{236, 240, 232, 255});

    // High score crown badge
    std::string hsTxt = "BEST " + std::to_string(state.highScore);
    DrawText(hsTxt.c_str(), WINDOW_WIDTH - 196, 25, 20, Color{255, 214, 88, 255});

    // Pause icon button
    if (state.screen == SCREEN_PLAYING || state.screen == SCREEN_PAUSED) {
        if (DrawGlassButton({WINDOW_WIDTH - 56.f, 18.f, 38.f, 36.f}, state.screen == SCREEN_PAUSED ? ">" : "||",
                            Color{42, 62, 44, 220}, 16)) {
            actions.togglePause = true;
            actions.clickedUI = true;
        }
    }
}

void DrawMenuOverlay(GameState& state, UIActions& actions) {
    // Subtle dark atmospheric veil so the live demo snake & meadow still shine behind!
    DrawRectangle(0, 0, WINDOW_WIDTH, WINDOW_HEIGHT, Color{10, 18, 12, 122});

    float panelW = 540.f;
    float panelH = 516.f;
    float px = (WINDOW_WIDTH - panelW) * 0.5f;
    float py = (WINDOW_HEIGHT - panelH) * 0.5f + 12.f;
    Rectangle panel = {px, py, panelW, panelH};

    // Panel shadow + frosted dark botanical card
    DrawRectangleRounded({px + 6.f, py + 10.f, panelW, panelH}, 0.06f, 12, Color{0, 0, 0, 125});
    DrawRectangleRounded(panel, 0.06f, 12, Color{20, 30, 22, 228});
    DrawRectangleRoundedLinesEx(panel, 0.06f, 12, 2.f, Color{92, 146, 86, 175});

    // Top decorative emerald accent bar
    DrawRectangleRounded({px + 28.f, py + 14.f, panelW - 56.f, 4.f}, 0.8f, 6, Color{88, 194, 102, 180});

    // Title
    const char* title = "SERPENT MEADOW";
    int titleSize = 44;
    int tw = MeasureText(title, titleSize);
    DrawText(title, WINDOW_WIDTH / 2 - tw / 2 + 2, (int)py + 32, titleSize, Color{0, 0, 0, 165});
    DrawText(title, WINDOW_WIDTH / 2 - tw / 2, (int)py + 30, titleSize, Color{166, 240, 138, 255});

    std::string sub = "High Score: " + std::to_string(state.highScore) + "   |   " + GetSkinName(state.skinId);
    DrawText(sub.c_str(), WINDOW_WIDTH / 2 - MeasureText(sub.c_str(), 16) / 2, (int)py + 80, 16, Color{245, 214, 106, 240});

    float colX = px + 56.f;
    float colW = panelW - 112.f;

    // Player Name Input
    DrawText("PLAYER NAME", (int)colX, (int)py + 114, 14, Color{168, 196, 162, 255});
    Rectangle nameBox = {colX, py + 134.f, colW, 42.f};
    DrawRectangleRounded(nameBox, 0.22f, 8, Color{34, 48, 36, 245});
    DrawRectangleRoundedLinesEx(nameBox, 0.22f, 8, 1.8f, Color{112, 182, 118, 200});

    int key = GetCharPressed();
    int len = (int)strlen(state.nameBuffer);
    while (key > 0) {
        if (key >= 32 && key <= 125 && len < 24) {
            state.nameBuffer[len] = (char)key;
            state.nameBuffer[len + 1] = '\0';
            len++;
        }
        key = GetCharPressed();
    }
    if (IsKeyPressed(KEY_BACKSPACE) && len > 0) {
        state.nameBuffer[len - 1] = '\0';
    }
    DrawText(state.nameBuffer, (int)nameBox.x + 14, (int)nameBox.y + 11, 20, WHITE);
    // Blinking text caret
    if (fmodf(state.totalTime, 1.0f) < 0.55f) {
        int textW = MeasureText(state.nameBuffer, 20);
        DrawRectangle((int)nameBox.x + 16 + textW, (int)nameBox.y + 10, 2, 22, Color{156, 238, 140, 235});
    }

    // Difficulty selector
    DrawText("DIFFICULTY", (int)colX, (int)py + 190, 14, Color{168, 196, 162, 255});
    float gap = 12.f;
    float bw = (colW - gap * 2.f) / 3.f;
    if (DrawGlassButton({colX, py + 210.f, bw, 40.f}, "Easy",
                        state.selectedDiff == 1 ? Color{56, 138, 72, 245} : Color{44, 56, 46, 235},
                        18, state.selectedDiff == 1)) {
        state.selectedDiff = 1;
        actions.clickedUI = true;
    }
    if (DrawGlassButton({colX + bw + gap, py + 210.f, bw, 40.f}, "Normal",
                        state.selectedDiff == 2 ? Color{196, 128, 34, 245} : Color{44, 56, 46, 235},
                        18, state.selectedDiff == 2)) {
        state.selectedDiff = 2;
        actions.clickedUI = true;
    }
    if (DrawGlassButton({colX + (bw + gap) * 2.f, py + 210.f, bw, 40.f}, "Hard",
                        state.selectedDiff == 3 ? Color{186, 54, 48, 245} : Color{44, 56, 46, 235},
                        18, state.selectedDiff == 3)) {
        state.selectedDiff = 3;
        actions.clickedUI = true;
    }

    // Snake Skin swatch picker
    DrawText("SNAKE SPECIES", (int)colX, (int)py + 266, 14, Color{168, 196, 162, 255});
    for (int s = 0; s < SKIN_COUNT; s++) {
        const SnakePalette& sp = GetSnakePalette((SnakeSkinId)s);
        bool selected = (state.skinId == (SnakeSkinId)s);
        Rectangle sr = {colX + (bw + gap) * s, py + 286.f, bw, 40.f};
        if (DrawGlassButton(sr, s == 0 ? "Viper" : (s == 1 ? "Python" : "Coral"),
                            selected ? BlendColor(sp.bodyBase, Color{24, 34, 26, 255}, 0.25f) : Color{44, 56, 46, 235},
                            16, selected)) {
            state.skinId = (SnakeSkinId)s;
            actions.clickedUI = true;
        }
        DrawCircle((int)sr.x + 16, (int)(sr.y + sr.height * 0.5f), 6.f, sp.swatchColor);
    }

    // Obstacles & Sound toggles
    float halfW = (colW - gap) * 0.5f;
    std::string obsLabel = "Rocks: " + std::to_string(state.obsCount);
    if (DrawGlassButton({colX, py + 344.f, halfW, 40.f}, obsLabel.c_str(), Color{64, 72, 66, 240}, 17)) {
        if (state.obsCount == 0) state.obsCount = 1;
        else if (state.obsCount == 1) state.obsCount = 6;
        else if (state.obsCount == 6) state.obsCount = 12;
        else state.obsCount = 0;
        actions.clickedUI = true;
    }
    std::string soundLabel = state.soundEnabled ? "Sound: ON" : "Sound: OFF";
    if (DrawGlassButton({colX + halfW + gap, py + 344.f, halfW, 40.f}, soundLabel.c_str(),
                        state.soundEnabled ? Color{42, 108, 122, 240} : Color{54, 58, 56, 235}, 17)) {
        state.soundEnabled = !state.soundEnabled;
        actions.clickedUI = true;
    }

    // Legend
    const char* legend = "Orchard Apple: +10   |   Golden Fruit: +30 (timed)   |   Combos multiply!";
    DrawText(legend, WINDOW_WIDTH / 2 - MeasureText(legend, 13) / 2, (int)py + 402, 13, Color{186, 206, 182, 210});

    // Primary Start Button
    bool clickedStart = DrawGlassButton({WINDOW_WIDTH * 0.5f - 140.f, py + 430.f, 280.f, 56.f},
                                        "START GAME", Color{44, 152, 74, 255}, 24, true);
    if (clickedStart || IsKeyPressed(KEY_ENTER)) {
        state.playerName = (strlen(state.nameBuffer) > 0) ? std::string(state.nameBuffer) : "Player";
        actions.startGame = true;
    }
}

void DrawPauseOverlay(UIActions& actions) {
    DrawRectangle(0, HUD_HEIGHT, WINDOW_WIDTH, WINDOW_HEIGHT - HUD_HEIGHT, Color{8, 14, 10, 148});

    float pw = 340.f, ph = 220.f;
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
    if (DrawGlassButton({px + 50.f, py + 150.f, pw - 100.f, 46.f}, "Main Menu", Color{68, 78, 86, 240}, 20)) {
        actions.backToMenu = true;
        actions.clickedUI = true;
    }
}

void DrawGameOverOverlay(const GameState& state, UIActions& actions) {
    float fade = SmoothStep(0.f, 0.45f, state.deathTimer);
    DrawRectangle(0, 0, WINDOW_WIDTH, WINDOW_HEIGHT, Color{10, 10, 12, (unsigned char)(fade * 172.f)});

    float pw = 460.f, ph = 356.f;
    float px = (WINDOW_WIDTH - pw) * 0.5f;
    float py = (WINDOW_HEIGHT - ph) * 0.5f + 20.f - (1.f - fade) * 18.f;
    Rectangle panel = {px, py, pw, ph};

    DrawRectangleRounded({px + 5.f, py + 8.f, pw, ph}, 0.07f, 12, Color{0, 0, 0, (unsigned char)(fade * 130.f)});
    DrawRectangleRounded(panel, 0.07f, 12, Color{24, 28, 24, (unsigned char)(fade * 240.f)});
    DrawRectangleRoundedLinesEx(panel, 0.07f, 12, 2.f,
                                state.newHighScore ? Color{255, 214, 86, 220} : Color{210, 82, 72, 200});

    const char* title = state.newHighScore ? "NEW RECORD!" : "GAME OVER";
    Color titleCol = state.newHighScore ? Color{255, 224, 96, 255} : Color{242, 92, 82, 255};
    DrawText(title, WINDOW_WIDTH / 2 - MeasureText(title, 42) / 2, (int)py + 28, 42, titleCol);

    std::string finalLine = state.playerName + "   |   Score: " + std::to_string(state.score);
    DrawText(finalLine.c_str(), WINDOW_WIDTH / 2 - MeasureText(finalLine.c_str(), 22) / 2, (int)py + 86, 22, RAYWHITE);

    // Compact stat cards
    float cardGap = 12.f;
    float cw = (pw - 64.f - cardGap * 2.f) / 3.f;
    float cy = py + 132.f;
    const char* labels[3] = {"BEST", "LENGTH", "MAX COMBO"};
    std::string vals[3] = {
        std::to_string(state.highScore),
        std::to_string(state.length),
        "x" + std::to_string(std::max(1, state.maxCombo))
    };
    Color valCols[3] = {Color{255, 218, 92, 255}, Color{154, 232, 134, 255}, Color{132, 216, 250, 255}};

    for (int i = 0; i < 3; i++) {
        Rectangle cr = {px + 32.f + (cw + cardGap) * i, cy, cw, 64.f};
        DrawRectangleRounded(cr, 0.2f, 8, Color{36, 44, 38, 235});
        DrawRectangleRoundedLinesEx(cr, 0.2f, 8, 1.f, Color{255, 255, 255, 36});
        DrawText(labels[i], (int)(cr.x + (cr.width - MeasureText(labels[i], 11)) * 0.5f), (int)cr.y + 11, 11, Color{168, 184, 168, 255});
        DrawText(vals[i].c_str(), (int)(cr.x + (cr.width - MeasureText(vals[i].c_str(), 24)) * 0.5f), (int)cr.y + 28, 24, valCols[i]);
    }

    bool replay = DrawGlassButton({px + 68.f, py + 220.f, pw - 136.f, 48.f},
                                  "PLAY AGAIN", Color{44, 148, 72, 255}, 21, true);
    if (replay || IsKeyPressed(KEY_ENTER)) {
        actions.playAgain = true;
    }
    if (DrawGlassButton({px + 68.f, py + 280.f, pw - 136.f, 46.f},
                        "BACK TO MENU", Color{64, 76, 86, 240}, 19)) {
        actions.backToMenu = true;
        actions.clickedUI = true;
    }
}

} // namespace

UIActions RenderGameFrame(GameState& state, const GameAssets& assets) {
    UIActions actions{};

    BeginDrawing();
    ClearBackground(Color{16, 24, 16, 255});

    // Apply subtle camera shake to the entire world arena together
    Camera2D cam{};
    cam.offset = {state.shakeOffset.x, state.shakeOffset.y};
    cam.target = {0.f, 0.f};
    cam.rotation = 0.f;
    cam.zoom = 1.f;

    BeginMode2D(cam);

    // 1. Lush forest meadow + mossy stone arena
    DrawTexture(assets.boardTex, 0, HUD_HEIGHT, WHITE);

    // 2. Ground obstacles (weathered mossy boulders)
    DrawObstacles(state, assets);

    // 3. Animated food items (glossy apple / radiant golden bonus fruit)
    DrawFoodItem(state, assets);

    // 4. Ultra-realistic articulated snake
    DrawRealisticSnake(state, assets);

    // 5. Dappled sunlight shafts & floating fireflies
    DrawDappledSunlight(state, assets);

    // 6. Combat/eat particles, shockwaves & floating score popups
    DrawFX(state, assets);

    EndMode2D();

    // 7. Sleek dark botanical glass HUD (hidden on menu for clean cinematic view)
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
