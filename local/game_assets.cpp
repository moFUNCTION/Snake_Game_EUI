#include "game_assets.h"

#include <cmath>
#include <cstdlib>
#include <cstring>
#include <algorithm>

namespace {

constexpr double PI_D = 3.14159265358979323846;

const SnakePalette kPalettes[SKIN_COUNT] = {
    // SKIN_EMERALD_VIPER (Lush emerald-jade rainforest viper)
    {
        "Emerald Viper",
        Color{42, 138, 68, 255},    // bodyBase
        Color{18, 64, 34, 255},     // bodyDark
        Color{104, 206, 112, 255},  // bodyLight
        Color{216, 228, 168, 255},  // belly
        Color{20, 58, 30, 255},     // patternDark
        Color{174, 226, 108, 255},  // patternAccent
        Color{38, 128, 62, 255},    // headBase
        Color{18, 52, 28, 255},     // headMark
        Color{245, 200, 42, 255},   // irisColor
        Color{12, 16, 12, 255},     // pupilColor
        Color{225, 42, 58, 255},    // tongueColor
        Color{58, 185, 88, 255}     // swatchColor
    },
    // SKIN_GOLDEN_PYTHON (Warm amber-bronze Burmese python)
    {
        "Golden Python",
        Color{186, 134, 52, 255},   // bodyBase
        Color{86, 54, 20, 255},     // bodyDark
        Color{240, 204, 112, 255},  // bodyLight
        Color{246, 232, 192, 255},  // belly
        Color{74, 42, 16, 255},     // patternDark
        Color{242, 210, 124, 255},  // patternAccent
        Color{172, 122, 46, 255},   // headBase
        Color{66, 36, 14, 255},     // headMark
        Color{255, 148, 34, 255},   // irisColor
        Color{18, 10, 6, 255},      // pupilColor
        Color{210, 38, 56, 255},    // tongueColor
        Color{224, 168, 62, 255}    // swatchColor
    },
    // SKIN_CRIMSON_CORAL (Glossy scarlet & obsidian king snake)
    {
        "Crimson Coral",
        Color{194, 52, 48, 255},    // bodyBase
        Color{88, 18, 22, 255},     // bodyDark
        Color{242, 116, 94, 255},   // bodyLight
        Color{244, 220, 196, 255},  // belly
        Color{28, 24, 28, 255},     // patternDark
        Color{245, 206, 96, 255},   // patternAccent
        Color{168, 38, 36, 255},    // headBase
        Color{26, 20, 24, 255},     // headMark
        Color{255, 218, 66, 255},   // irisColor
        Color{10, 8, 10, 255},      // pupilColor
        Color{255, 78, 92, 255},    // tongueColor
        Color{216, 68, 62, 255}     // swatchColor
    }
};

float Hash2D(int x, int y) {
    unsigned int n = (unsigned int)(x * 374761393 + y * 668265263);
    n = (n ^ (n >> 13)) * 1274126177u;
    n = n ^ (n >> 16);
    return (float)(n & 0xFFFFu) / 65535.f;
}

float SmoothNoise(float x, float y) {
    int ix = (int)floorf(x);
    int iy = (int)floorf(y);
    float fx = x - ix;
    float fy = y - iy;
    float ux = fx * fx * (3.f - 2.f * fx);
    float uy = fy * fy * (3.f - 2.f * fy);

    float a = Hash2D(ix, iy);
    float b = Hash2D(ix + 1, iy);
    float c = Hash2D(ix, iy + 1);
    float d = Hash2D(ix + 1, iy + 1);

    float top = a + (b - a) * ux;
    float bot = c + (d - c) * ux;
    return top + (bot - top) * uy;
}

float Fbm(float x, float y) {
    float val = 0.f;
    float amp = 0.5f;
    float freq = 1.f;
    for (int i = 0; i < 4; i++) {
        val += SmoothNoise(x * freq, y * freq) * amp;
        freq *= 2.05f;
        amp *= 0.5f;
    }
    return val;
}

unsigned char ClampByte(float v) {
    if (v < 0.f) return 0;
    if (v > 255.f) return 255;
    return (unsigned char)(v + 0.5f);
}

Color LerpCol(Color a, Color b, float t) {
    t = std::clamp(t, 0.f, 1.f);
    return Color{
        ClampByte(a.r + (b.r - a.r) * t),
        ClampByte(a.g + (b.g - a.g) * t),
        ClampByte(a.b + (b.b - a.b) * t),
        ClampByte(a.a + (b.a - a.a) * t)
    };
}

Texture2D UploadTexture(Image& img, bool bilinear = true) {
    Texture2D tex = LoadTextureFromImage(img);
    SetTextureFilter(tex, bilinear ? TEXTURE_FILTER_BILINEAR : TEXTURE_FILTER_POINT);
    UnloadImage(img);
    return tex;
}

Texture2D CreateBoardTexture() {
    int w = WINDOW_WIDTH;
    int h = BOARD_HEIGHT * CELL_SIZE + ARENA_PAD * 2;
    Image img = GenImageColor(w, h, Color{38, 62, 34, 255});
    Color* pixels = (Color*)img.data;

    // 1. Lush organic meadow base + subtle stone border walls
    for (int py = 0; py < h; py++) {
        for (int px = 0; px < w; px++) {
            bool inField = (px >= ARENA_PAD && px < w - ARENA_PAD &&
                            py >= ARENA_PAD && py < h - ARENA_PAD);

            if (inField) {
                int lx = px - ARENA_PAD;
                int ly = py - ARENA_PAD;
                int gx = lx / CELL_SIZE;
                int gy = ly / CELL_SIZE;

                float nBig = Fbm((float)lx * 0.015f, (float)ly * 0.015f);
                float nFine = SmoothNoise((float)lx * 0.14f, (float)ly * 0.14f);
                float nGrain = Hash2D(lx + 11, ly + 29);

                // Subtle alternating lawn tiles (organic, never harsh)
                bool altTile = ((gx + gy) % 2 == 0);
                float tileShift = altTile ? 6.f : -5.f;

                // Sunlight warm diagonal dappling from top-left
                float sun = 1.f - ((float)lx / (float)(w - ARENA_PAD * 2)) * 0.55f
                                - ((float)ly / (float)(h - ARENA_PAD * 2)) * 0.45f;
                float sunDapple = (nBig - 0.45f) * 26.f + sun * 18.f;

                float r = 56.f + tileShift * 0.8f + sunDapple * 0.72f + (nFine - 0.5f) * 18.f + (nGrain - 0.5f) * 7.f;
                float g = 96.f + tileShift * 1.15f + sunDapple * 1.05f + (nFine - 0.5f) * 22.f + (nGrain - 0.5f) * 9.f;
                float b = 46.f + tileShift * 0.55f + sunDapple * 0.40f + (nFine - 0.5f) * 12.f + (nGrain - 0.5f) * 5.f;

                // Soft ambient occlusion shadow along inner stone walls
                int dLeft = lx;
                int dRight = (w - ARENA_PAD * 2 - 1) - lx;
                int dTop = ly;
                int dBot = (h - ARENA_PAD * 2 - 1) - ly;
                int minEdge = std::min(std::min(dLeft, dRight), std::min(dTop, dBot));
                if (minEdge < 18) {
                    float ao = 0.62f + 0.38f * ((float)minEdge / 18.f);
                    // Deeper shadow from top/left walls
                    if (dTop < 18 || dLeft < 18) ao *= 0.90f + 0.10f * ((float)std::min(dTop, dLeft) / 18.f);
                    r *= ao;
                    g *= ao;
                    b *= ao;
                }

                // Subtle vignette toward far corners
                float nx = ((float)lx / (float)(w - ARENA_PAD * 2)) - 0.5f;
                float ny = ((float)ly / (float)(h - ARENA_PAD * 2)) - 0.5f;
                float distSq = nx * nx + ny * ny;
                float vig = 1.f - std::clamp(distSq * 0.48f, 0.f, 0.24f);
                r *= vig;
                g *= vig;
                b *= vig;

                pixels[py * w + px] = Color{ClampByte(r), ClampByte(g), ClampByte(b), 255};
            } else {
                // Carved mossy stone border masonry
                float nStone = Fbm((float)px * 0.06f, (float)py * 0.06f);
                float nMicro = Hash2D(px * 3, py * 3);
                float moss = SmoothNoise((float)px * 0.045f + 13.f, (float)py * 0.045f + 7.f);

                bool topOrBot = (py < ARENA_PAD || py >= h - ARENA_PAD);
                int brickCoord = topOrBot ? px : py;
                int brickSeam = (brickCoord % 48);
                bool isSeam = (brickSeam == 0 || brickSeam == 1);

                // Bevel lighting (outer edge light, inner rim dark)
                float edgeLight = 0.f;
                if (py < 4 || px < 4) edgeLight = 22.f;
                else if (py >= ARENA_PAD - 3 && py < ARENA_PAD) edgeLight = -24.f;
                else if (px >= ARENA_PAD - 3 && px < ARENA_PAD) edgeLight = -20.f;
                else if (py >= h - ARENA_PAD && py < h - ARENA_PAD + 3) edgeLight = 16.f;
                else if (px >= w - ARENA_PAD && px < w - ARENA_PAD + 3) edgeLight = 12.f;
                else if (py >= h - 4 || px >= w - 4) edgeLight = -26.f;

                float r = 68.f + (nStone - 0.5f) * 34.f + edgeLight + (nMicro - 0.5f) * 10.f;
                float g = 74.f + (nStone - 0.5f) * 32.f + edgeLight + (nMicro - 0.5f) * 10.f;
                float b = 66.f + (nStone - 0.5f) * 28.f + edgeLight + (nMicro - 0.5f) * 8.f;

                if (isSeam) {
                    r *= 0.62f;
                    g *= 0.64f;
                    b *= 0.62f;
                }

                // Moss patches clinging to stone wall
                if (moss > 0.57f) {
                    float m = std::clamp((moss - 0.57f) * 3.0f, 0.f, 0.72f);
                    Color stoneCol = {ClampByte(r), ClampByte(g), ClampByte(b), 255};
                    Color mossCol = {52, 98, 42, 255};
                    pixels[py * w + px] = LerpCol(stoneCol, mossCol, m);
                } else {
                    pixels[py * w + px] = Color{ClampByte(r), ClampByte(g), ClampByte(b), 255};
                }
            }
        }
    }

    // 2. Scatter tactile grass blades, tiny pebbles, and wildflowers across meadow
    unsigned int rngState = 4242u; // local deterministic RNG so global rand() stays untouched
    auto nextRand = [&rngState]() -> unsigned int {
        rngState = rngState * 1664525u + 1013904223u;
        return rngState >> 8;
    };
    for (int i = 0; i < 650; i++) {
        int gx = ARENA_PAD + 4 + (int)(nextRand() % (unsigned int)(w - ARENA_PAD * 2 - 8));
        int gy = ARENA_PAD + 6 + (int)(nextRand() % (unsigned int)(h - ARENA_PAD * 2 - 12));
        float lean = ((int)(nextRand() % 100) / 100.f - 0.5f) * 5.f;
        int bladeH = 4 + (int)(nextRand() % 5);
        Color bladeCol = (i % 3 == 0) ? Color{88, 138, 62, 115}
                       : (i % 3 == 1) ? Color{40, 76, 36, 120}
                                      : Color{106, 152, 74, 90};
        ImageDrawLine(&img, gx, gy, gx + (int)lean, gy - bladeH, bladeCol);
        if (i % 2 == 0) {
            ImageDrawLine(&img, gx + 1, gy, gx + 2 - (int)(lean * 0.5f), gy - bladeH + 1, bladeCol);
        }
    }

    // Tiny clover / wildflower flecks
    for (int i = 0; i < 42; i++) {
        int fx = ARENA_PAD + 14 + (int)(nextRand() % (unsigned int)(w - ARENA_PAD * 2 - 28));
        int fy = ARENA_PAD + 14 + (int)(nextRand() % (unsigned int)(h - ARENA_PAD * 2 - 28));
        Color flower = (i % 4 == 0) ? Color{248, 240, 195, 165}
                     : (i % 4 == 1) ? Color{255, 224, 122, 145}
                     : (i % 4 == 2) ? Color{226, 236, 250, 140}
                                    : Color{246, 198, 210, 130};
        ImageDrawCircle(&img, fx, fy, 1, flower);
        ImageDrawCircle(&img, fx + 2, fy + 1, 1, Color{flower.r, flower.g, flower.b, 95});
    }

    // Corner carved capstones
    const int corners[4][2] = {
        {0, 0},
        {w - ARENA_PAD, 0},
        {0, h - ARENA_PAD},
        {w - ARENA_PAD, h - ARENA_PAD}
    };
    for (int c = 0; c < 4; c++) {
        int cx = corners[c][0];
        int cy = corners[c][1];
        ImageDrawRectangle(&img, cx + 1, cy + 1, ARENA_PAD - 2, ARENA_PAD - 2, Color{84, 88, 78, 255});
        ImageDrawRectangleLines(&img, cx + 1, cy + 1, ARENA_PAD - 2, ARENA_PAD - 2, Color{42, 46, 40, 255});
        ImageDrawCircle(&img, cx + ARENA_PAD / 2, cy + ARENA_PAD / 2, 3, Color{114, 120, 106, 255});
    }

    // Crisp dark inner border seam
    ImageDrawRectangleLines(&img, ARENA_PAD, ARENA_PAD, w - ARENA_PAD * 2, h - ARENA_PAD * 2, Color{24, 38, 22, 210});
    ImageDrawRectangleLines(&img, ARENA_PAD - 1, ARENA_PAD - 1, w - ARENA_PAD * 2 + 2, h - ARENA_PAD * 2 + 2, Color{24, 38, 22, 165});

    return UploadTexture(img, true);
}

Texture2D CreateRockTexture() {
    const int S = 64;
    Image img = GenImageColor(S, S, BLANK);
    Color* px = (Color*)img.data;

    float cx = S * 0.5f;
    float cy = S * 0.52f;
    for (int y = 0; y < S; y++) {
        for (int x = 0; x < S; x++) {
            float dx = (x - cx) / 26.f;
            float dy = (y - cy) / 23.5f;
            float angle = atan2f(dy, dx);
            float warp = 0.08f * sinf(angle * 3.f + 0.6f) + 0.05f * cosf(angle * 5.f - 0.9f);
            float dist = sqrtf(dx * dx + dy * dy) - warp;

            if (dist > 1.0f) continue;

            float alpha = std::clamp((1.0f - dist) * 14.f, 0.f, 1.f);
            float nz = sqrtf(std::max(0.f, 1.f - dist * dist));
            float nx = dx * 0.85f;
            float ny = dy * 0.85f;
            float nlen = sqrtf(nx * nx + ny * ny + nz * nz);
            nx /= nlen; ny /= nlen; nz /= nlen;

            // Directional light from top-left
            float light = std::clamp(nx * -0.52f + ny * -0.58f + nz * 0.68f, 0.f, 1.f);
            float rockNoise = Fbm((float)x * 0.14f, (float)y * 0.14f);
            float grain = Hash2D(x * 7, y * 13);

            // Chiseled facets
            float facet = floorf((light + (rockNoise - 0.5f) * 0.28f) * 6.f) / 6.f;
            float shade = 0.42f + 0.58f * (light * 0.68f + facet * 0.32f);

            float r = (118.f + (rockNoise - 0.5f) * 38.f) * shade + (grain - 0.5f) * 12.f;
            float g = (120.f + (rockNoise - 0.5f) * 34.f) * shade + (grain - 0.5f) * 11.f;
            float b = (116.f + (rockNoise - 0.5f) * 30.f) * shade + (grain - 0.5f) * 10.f;

            // Lush moss cap along upper-left shoulder
            float mossN = SmoothNoise((float)x * 0.18f + 5.f, (float)y * 0.18f + 2.f);
            float mossMask = (-ny - 0.12f) + (mossN - 0.5f) * 0.62f;
            if (mossMask > 0.22f && dist < 0.96f) {
                float m = std::clamp((mossMask - 0.22f) * 2.8f, 0.f, 0.88f);
                Color moss = {
                    ClampByte(64.f + light * 48.f),
                    ClampByte(116.f + light * 62.f),
                    ClampByte(46.f + light * 22.f),
                    255
                };
                Color rock = {ClampByte(r), ClampByte(g), ClampByte(b), 255};
                Color blended = LerpCol(rock, moss, m);
                r = blended.r; g = blended.g; b = blended.b;
            }

            // Crisp dark rim occlusion
            if (dist > 0.86f) {
                float rim = 1.f - ((dist - 0.86f) / 0.14f) * 0.58f;
                r *= rim; g *= rim; b *= rim;
            }

            px[y * S + x] = Color{ClampByte(r), ClampByte(g), ClampByte(b), ClampByte(alpha * 255.f)};
        }
    }

    // Subtle fissure cracks
    ImageDrawLine(&img, 18, 28, 30, 34, Color{42, 44, 42, 130});
    ImageDrawLine(&img, 30, 34, 38, 44, Color{42, 44, 42, 120});
    ImageDrawLine(&img, 30, 34, 44, 30, Color{42, 44, 42, 95});

    return UploadTexture(img, true);
}

Texture2D CreateAppleTexture() {
    const int S = 64;
    Image img = GenImageColor(S, S, BLANK);
    Color* px = (Color*)img.data;

    for (int y = 0; y < S; y++) {
        for (int x = 0; x < S; x++) {
            float dx = (x - 32.f) / 21.f;
            float dy = (y - 35.5f) / 20.f;

            // Apple silhouette: wider upper cheeks, slight dimple top & bottom, tapered lower half
            float lobe = 0.22f * expf(-dx * dx * 8.5f);
            float topDip = (dy < 0.f) ? lobe * std::clamp(-dy * 1.4f, 0.f, 1.f) : 0.f;
            float botDip = (dy > 0.f) ? 0.10f * expf(-dx * dx * 10.f) * std::clamp(dy, 0.f, 1.f) : 0.f;
            float taper = 1.f + (dy > 0.f ? dy * 0.16f : dy * 0.06f);
            float dist = sqrtf((dx * taper) * (dx * taper) + (dy + topDip - botDip) * (dy + topDip - botDip));

            if (dist > 1.0f) continue;

            float alpha = std::clamp((1.f - dist) * 18.f, 0.f, 1.f);
            float nz = sqrtf(std::max(0.f, 1.f - dist * dist));
            float light = std::clamp(dx * -0.48f + dy * -0.52f + nz * 0.72f, 0.f, 1.f);
            float spec = powf(std::clamp(dx * -0.48f + dy * -0.55f + nz * 0.68f, 0.f, 1.f), 18.f);

            // Rich orchard red with warm golden cheek & dark burgundy shadow side
            float speckle = Hash2D(x * 5 + 3, y * 5 + 9);
            float r = 108.f + light * 145.f;
            float g = 14.f + light * 56.f + (light > 0.72f ? (light - 0.72f) * 140.f : 0.f);
            float b = 18.f + light * 22.f;

            // Stem cavity shadow
            float cavity = expf(-((dx) * (dx) * 9.f + (dy + 0.72f) * (dy + 0.72f) * 16.f));
            r *= (1.f - cavity * 0.65f);
            g *= (1.f - cavity * 0.72f);
            b *= (1.f - cavity * 0.65f);

            // Tiny natural skin speckles
            if (speckle > 0.965f && nz > 0.4f) {
                r += 35.f; g += 30.f; b += 15.f;
            }

            // Crisp rim bounce light on bottom-right
            if (dist > 0.80f && dx > 0.1f && dy > 0.05f) {
                float bounce = (dist - 0.80f) / 0.20f;
                r += bounce * 42.f;
                g += bounce * 18.f;
                b += bounce * 16.f;
            }

            // Glossy specular sheen
            r += spec * 220.f;
            g += spec * 215.f;
            b += spec * 210.f;

            px[y * S + x] = Color{ClampByte(r), ClampByte(g), ClampByte(b), ClampByte(alpha * 255.f)};
        }
    }

    // Woody curved stem
    ImageDrawLineEx(&img, {32.f, 20.f}, {33.f, 13.f}, 3, Color{92, 58, 30, 255});
    ImageDrawLineEx(&img, {33.f, 13.f}, {36.f, 8.f}, 2, Color{118, 76, 38, 255});

    // Glossy veined leaf
    for (int y = 6; y < 22; y++) {
        for (int x = 33; x < 54; x++) {
            float lx = (x - 42.f) / 9.5f;
            float ly = (y - 13.5f) / 4.8f;
            // Rotate leaf slightly upward
            float rx = lx * 0.86f - ly * 0.50f;
            float ry = lx * 0.50f + ly * 0.86f;
            float leafDist = (rx * rx) + (ry * ry) * 1.45f;
            if (leafDist < 1.0f) {
                float shade = 0.7f + 0.35f * (1.f - ry);
                Color leafCol = {
                    ClampByte(58.f * shade),
                    ClampByte(162.f * shade),
                    ClampByte(48.f * shade),
                    ClampByte(std::clamp((1.f - leafDist) * 8.f, 0.f, 1.f) * 255.f)
                };
                if (fabsf(ry) < 0.14f) {
                    leafCol = LerpCol(leafCol, Color{138, 218, 96, 255}, 0.55f);
                }
                px[y * S + x] = leafCol;
            }
        }
    }

    // Crisp secondary highlight crescent
    ImageDrawCircle(&img, 24, 28, 3, Color{255, 232, 224, 170});
    ImageDrawCircle(&img, 20, 34, 2, Color{255, 235, 230, 125});

    return UploadTexture(img, true);
}

Texture2D CreateBonusTexture() {
    const int S = 64;
    Image img = GenImageColor(S, S, BLANK);
    Color* px = (Color*)img.data;

    for (int y = 0; y < S; y++) {
        for (int x = 0; x < S; x++) {
            float dx = (x - 32.f) / 21.f;
            float dy = (y - 35.f) / 20.f;
            float lobe = 0.18f * expf(-dx * dx * 8.f);
            float topDip = (dy < 0.f) ? lobe * std::clamp(-dy * 1.2f, 0.f, 1.f) : 0.f;
            float dist = sqrtf(dx * dx + (dy + topDip) * (dy + topDip));
            if (dist > 1.0f) continue;

            float alpha = std::clamp((1.f - dist) * 18.f, 0.f, 1.f);
            float nz = sqrtf(std::max(0.f, 1.f - dist * dist));
            float light = std::clamp(dx * -0.46f + dy * -0.52f + nz * 0.72f, 0.f, 1.f);
            float spec = powf(std::clamp(dx * -0.46f + dy * -0.54f + nz * 0.70f, 0.f, 1.f), 14.f);

            // Radiant metallic golden fruit
            float facet = 0.5f + 0.5f * sinf(atan2f(dy, dx) * 6.f + dist * 3.f);
            float r = 158.f + light * 98.f + facet * 16.f;
            float g = 104.f + light * 128.f + facet * 12.f;
            float b = 12.f + light * 48.f + (spec * 180.f);

            r += spec * 240.f;
            g += spec * 230.f;

            // Dark golden edge contour
            if (dist > 0.85f) {
                float rim = 1.f - ((dist - 0.85f) / 0.15f) * 0.48f;
                r *= rim; g *= rim; b *= rim;
            }

            px[y * S + x] = Color{ClampByte(r), ClampByte(g), ClampByte(b), ClampByte(alpha * 255.f)};
        }
    }

    // Golden crown stem & radiant leaves
    ImageDrawLineEx(&img, {32.f, 19.f}, {32.f, 9.f}, 3, Color{150, 96, 18, 255});
    ImageDrawTriangle(&img, {32.f, 19.f}, {20.f, 11.f}, {26.f, 17.f}, Color{255, 226, 98, 255});
    ImageDrawTriangle(&img, {32.f, 19.f}, {38.f, 17.f}, {44.f, 11.f}, Color{255, 226, 98, 255});
    ImageDrawCircle(&img, 24, 28, 3, Color{255, 255, 220, 220});
    ImageDrawCircle(&img, 32, 36, 4, Color{255, 245, 170, 90});

    return UploadTexture(img, true);
}

Texture2D CreateScaleTexture() {
    const int S = 32;
    Image img = GenImageColor(S, S, BLANK);
    Color* px = (Color*)img.data;

    // White/grayscale reptile diamond scale (tinted at draw time per snake palette!)
    for (int y = 0; y < S; y++) {
        for (int x = 0; x < S; x++) {
            float u = (x - 15.5f) / 13.f; // width axis
            float v = (y - 15.5f) / 13.f; // length axis (+v is front tip)
            // Shield/teardrop diamond scale shape
            float d = fabsf(u) * 1.12f + fabsf(v) * 0.92f;
            float roundBlend = sqrtf(u * u + v * v);
            float shape = d * 0.58f + roundBlend * 0.42f;
            if (shape > 1.0f) continue;

            float alpha = std::clamp((1.f - shape) * 9.f, 0.f, 1.f);
            // Raised ridge/keel down center + soft darker border
            float keel = expf(-u * u * 14.f) * 0.16f;
            float edge = (shape > 0.72f) ? (1.f - (shape - 0.72f) / 0.28f) * 0.36f + 0.64f : 1.f;
            float sheen = std::clamp(0.76f + (-v * 0.18f) + (-u * 0.12f) + keel, 0.4f, 1.0f) * edge;

            unsigned char lum = ClampByte(sheen * 255.f);
            px[y * S + x] = Color{lum, lum, lum, ClampByte(alpha * 255.f)};
        }
    }

    return UploadTexture(img, true);
}

Texture2D CreateGlowTexture() {
    const int S = 64;
    Image img = GenImageColor(S, S, BLANK);
    Color* px = (Color*)img.data;
    for (int y = 0; y < S; y++) {
        for (int x = 0; x < S; x++) {
            float dx = (x - 31.5f) / 31.5f;
            float dy = (y - 31.5f) / 31.5f;
            float d = sqrtf(dx * dx + dy * dy);
            if (d >= 1.f) continue;
            float a = powf(1.f - d, 2.2f);
            px[y * S + x] = Color{255, 255, 255, ClampByte(a * 255.f)};
        }
    }
    return UploadTexture(img, true);
}

Texture2D CreateShadowTexture() {
    const int S = 64;
    Image img = GenImageColor(S, S, BLANK);
    Color* px = (Color*)img.data;
    for (int y = 0; y < S; y++) {
        for (int x = 0; x < S; x++) {
            float dx = (x - 31.5f) / 31.5f;
            float dy = (y - 31.5f) / 31.5f;
            float d = sqrtf(dx * dx + dy * dy);
            if (d >= 1.f) continue;
            float a = powf(1.f - d, 1.7f) * 0.85f;
            px[y * S + x] = Color{8, 16, 8, ClampByte(a * 255.f)};
        }
    }
    return UploadTexture(img, true);
}

Sound BuildSynthWave(int sampleRate, int frameCount, float (*sampleFn)(int, float, float)) {
    Wave w = {0};
    w.sampleRate = (unsigned int)sampleRate;
    w.sampleSize = 16;
    w.channels = 1;
    w.frameCount = (unsigned int)frameCount;
    short* data = (short*)MemAlloc((unsigned int)(frameCount * sizeof(short)));
    for (int i = 0; i < frameCount; i++) {
        float t = (float)i / (float)sampleRate;
        float progress = (float)i / (float)frameCount;
        float s = std::clamp(sampleFn(i, t, progress), -1.f, 1.f);
        data[i] = (short)(s * 24000.f);
    }
    w.data = data;
    Sound sfx = LoadSoundFromWave(w);
    UnloadWave(w);
    return sfx;
}

float SampleEat(int, float t, float p) {
    float env = (1.f - p) * (1.f - p);
    float freq = 380.f + 420.f * p;
    float pop = sinf((float)(2.0 * PI_D * freq * t));
    float crisp = sinf((float)(2.0 * PI_D * (freq * 1.5f) * t)) * 0.25f;
    float crunch = (((float)rand() / RAND_MAX) * 2.f - 1.f) * expf(-t * 55.f) * 0.35f;
    return (pop * 0.55f + crisp + crunch) * env;
}

float SampleBonus(int, float t, float p) {
    float freq = (p < 0.33f) ? 523.25f : (p < 0.66f ? 659.25f : 783.99f);
    float localP = fmodf(p, 0.333f) / 0.333f;
    float env = (1.f - p * 0.65f) * (1.f - localP * 0.35f);
    float tone = sinf((float)(2.0 * PI_D * freq * t)) * 0.55f
               + sinf((float)(2.0 * PI_D * freq * 2.0f * t)) * 0.22f;
    return tone * env;
}

float SampleCrash(int, float t, float p) {
    float env = powf(1.f - p, 1.4f);
    float freq = 140.f - 90.f * p;
    float thud = sinf((float)(2.0 * PI_D * freq * t)) * expf(-t * 8.f) * 0.72f;
    float hiss = (((float)rand() / RAND_MAX) * 2.f - 1.f) * expf(-t * 5.f) * 0.36f;
    return (thud + hiss) * env;
}

float SampleClick(int, float t, float p) {
    float env = (1.f - p) * (1.f - p);
    return sinf((float)(2.0 * PI_D * 720.f * t)) * env * 0.28f;
}

float SampleStart(int, float t, float p) {
    float freq = (p < 0.45f) ? 440.f : 659.25f;
    float env = (1.f - p * 0.75f);
    return (sinf((float)(2.0 * PI_D * freq * t)) * 0.45f
          + sinf((float)(2.0 * PI_D * freq * 1.5f * t)) * 0.15f) * env;
}

float SampleBonusSpawn(int, float t, float p) {
    float env = sinf(p * (float)PI_D);
    float freq = 880.f + 320.f * sinf(p * 12.f);
    return sinf((float)(2.0 * PI_D * freq * t)) * env * 0.26f;
}

} // namespace

const SnakePalette& GetSnakePalette(SnakeSkinId skinId) {
    int idx = (int)skinId;
    if (idx < 0 || idx >= SKIN_COUNT) idx = 0;
    return kPalettes[idx];
}

GameAssets LoadGameAssets() {
    GameAssets assets;

    assets.boardTex = CreateBoardTexture();
    assets.rockTex = CreateRockTexture();
    assets.appleTex = CreateAppleTexture();
    assets.bonusTex = CreateBonusTexture();
    assets.scaleTex = CreateScaleTexture();
    assets.glowTex = CreateGlowTexture();
    assets.shadowTex = CreateShadowTexture();
    assets.texturesLoaded = true;

    InitAudioDevice();
    if (IsAudioDeviceReady()) {
        assets.sfxEat = BuildSynthWave(22050, 3200, SampleEat);
        assets.sfxBonus = BuildSynthWave(22050, 7200, SampleBonus);
        assets.sfxCrash = BuildSynthWave(22050, 9200, SampleCrash);
        assets.sfxClick = BuildSynthWave(22050, 900, SampleClick);
        assets.sfxStart = BuildSynthWave(22050, 6000, SampleStart);
        assets.sfxBonusSpawn = BuildSynthWave(22050, 4200, SampleBonusSpawn);
        SetSoundVolume(assets.sfxEat, 0.55f);
        SetSoundVolume(assets.sfxBonus, 0.6f);
        SetSoundVolume(assets.sfxCrash, 0.65f);
        SetSoundVolume(assets.sfxClick, 0.45f);
        SetSoundVolume(assets.sfxStart, 0.55f);
        SetSoundVolume(assets.sfxBonusSpawn, 0.42f);
        assets.audioReady = true;
    }

    return assets;
}

void UnloadGameAssets(GameAssets& assets) {
    if (assets.texturesLoaded) {
        UnloadTexture(assets.boardTex);
        UnloadTexture(assets.rockTex);
        UnloadTexture(assets.appleTex);
        UnloadTexture(assets.bonusTex);
        UnloadTexture(assets.scaleTex);
        UnloadTexture(assets.glowTex);
        UnloadTexture(assets.shadowTex);
        assets.texturesLoaded = false;
    }
    if (assets.audioReady) {
        UnloadSound(assets.sfxEat);
        UnloadSound(assets.sfxBonus);
        UnloadSound(assets.sfxCrash);
        UnloadSound(assets.sfxClick);
        UnloadSound(assets.sfxStart);
        UnloadSound(assets.sfxBonusSpawn);
        CloseAudioDevice();
        assets.audioReady = false;
    }
}

void PlayEatSound(const GameAssets& assets, bool enabled, bool isBonus, int comboCount) {
    if (!enabled || !assets.audioReady) return;
    float pitchBoost = 1.f + std::clamp((comboCount - 1) * 0.06f, 0.f, 0.48f);
    if (isBonus) {
        SetSoundPitch(assets.sfxBonus, std::min(1.35f, 1.f + (pitchBoost - 1.f) * 0.5f));
        PlaySound(assets.sfxBonus);
    } else {
        SetSoundPitch(assets.sfxEat, pitchBoost);
        PlaySound(assets.sfxEat);
    }
}

void PlayCrashSound(const GameAssets& assets, bool enabled) {
    if (!enabled || !assets.audioReady) return;
    PlaySound(assets.sfxCrash);
}

void PlayClickSound(const GameAssets& assets, bool enabled) {
    if (!enabled || !assets.audioReady) return;
    PlaySound(assets.sfxClick);
}

void PlayStartSound(const GameAssets& assets, bool enabled) {
    if (!enabled || !assets.audioReady) return;
    PlaySound(assets.sfxStart);
}

void PlayBonusSpawnSound(const GameAssets& assets, bool enabled) {
    if (!enabled || !assets.audioReady) return;
    PlaySound(assets.sfxBonusSpawn);
}
