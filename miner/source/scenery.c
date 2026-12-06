// Scenery for Miner's Haven: sky, day/night cycle, buildings, player sprite,
// mine backgrounds. See scenery.h. Only uses C2D_DrawRectSolid, so it is
// all chunky "pixel art" made of rectangles.
#include "scenery.h"
#include <math.h>

#ifndef M_PI
#define M_PI 3.14159265358979f
#endif

// ===================================================================
//  Clock and lighting
// ===================================================================
static double clockSecs;        // 0 .. DAY_CYCLE_SECS; 0 = sunrise
static int    clockOffset;      // debug fast-forward
static float  gLight = 1.0f;    // 1 = day, 0 = night
static float  gWarm;            // 0..1, strongest right at sunset / sunrise
static int    ambR = 256, ambG = 256, ambB = 256;   // light that hits the world (256 = full)

static float clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
static float smooth(float v)  { v = clamp01(v); return v * v * (3 - 2 * v); }
static int   lerpi(int a, int b, float t) { return a + (int)((b - a) * t); }

static u32 hash32(u32 n) {
    n = (n << 13) ^ n;
    return (n * (n * n * 15731u + 789221u) + 1376312589u) & 0x7fffffffu;
}

void sceneryAddTime(int secs) { clockOffset = (clockOffset + secs) % DAY_CYCLE_SECS; }

void sceneryUpdate(void) {
    u64 ms = osGetTime();
    const int half = DAY_CYCLE_SECS / 2;
    const float F = DAY_FADE_SECS;
    clockSecs = fmod((double)(ms % ((u64)DAY_CYCLE_SECS * 1000)) / 1000.0 + clockOffset, DAY_CYCLE_SECS);

    float t = (float)clockSecs;
    float dusk = t - half;                                  // 0 at sunset
    float dawn = t < half ? t : t - DAY_CYCLE_SECS;          // 0 at sunrise

    if (fabsf(dawn) < F)       gLight = smooth((dawn + F) / (2 * F));
    else if (fabsf(dusk) < F)  gLight = 1.0f - smooth((dusk + F) / (2 * F));
    else                       gLight = t < half ? 1.0f : 0.0f;

    float wd = 1.0f - fabsf(dusk) / F, wa = 1.0f - fabsf(dawn) / F;
    gWarm = smooth(wd > wa ? wd : wa);

    // ambient light: day white, night moonlit blue, sunset orange
    ambR = lerpi(95, 256, gLight);  ambG = lerpi(105, 256, gLight);  ambB = lerpi(165, 256, gLight);
    ambR = lerpi(ambR, 256, gWarm * 0.6f);
    ambG = lerpi(ambG, 175, gWarm * 0.6f);
    ambB = lerpi(ambB, 135, gWarm * 0.6f);
}

float sceneryDaylight(void) { return gLight; }
bool  sceneryIsNight(void)  { return clockSecs >= DAY_CYCLE_SECS / 2; }
int   scenerySecsToSwitch(void) {
    int half = DAY_CYCLE_SECS / 2, t = (int)clockSecs;
    return t < half ? half - t : DAY_CYCLE_SECS - t;
}

// ===================================================================
//  Drawing helpers
// ===================================================================
#define RGBA(r, g, b, a) C2D_Color32((r), (g), (b), (a))

// lit by the sun/moon (outside objects)
static void R(float x, float y, float w, float h, int r, int g, int b) {
    C2D_DrawRectSolid(x, y, 0.0f, w, h, RGBA(r * ambR >> 8, g * ambG >> 8, b * ambB >> 8, 255));
}
// glows on its own (lamps, stars, crystals, lava) and ignores lighting
static void E(float x, float y, float w, float h, int r, int g, int b, int a) {
    if (a <= 0) return;
    if (a > 255) a = 255;
    C2D_DrawRectSolid(x, y, 0.0f, w, h, RGBA(r, g, b, a));
}
// a pixel-art disc (circle made of 2px rows)
static void discE(float cx, float cy, int rad, int r, int g, int b, int a) {
    for (int dy = -rad; dy < rad; dy += 2) {
        float yy = dy + 1.0f;
        int hw = (int)sqrtf((float)(rad * rad) - yy * yy);
        hw &= ~1;
        if (hw > 0) E(cx - hw, cy + dy, hw * 2, 2, r, g, b, a);
    }
}
// soft glow: a few stacked translucent squares
static void glow(float cx, float cy, int rad, int r, int g, int b, int a) {
    for (int i = 3; i >= 1; i--) {
        int s = rad * i / 3;
        discE(cx, cy, s, r, g, b, a / 3);
    }
}

// Sprites are strings; each char picks a palette color, '.' is clear.
typedef struct { char c; u8 r, g, b; bool emissive; } PalEntry;

static void drawSprite(const char* const* rows, int nRows, int w, const PalEntry* pal, int nPal,
                       float x, float y, int scale, bool flip) {
    for (int ry = 0; ry < nRows; ry++) {
        const char* row = rows[ry];
        int cx = 0;
        while (cx < w) {
            char c = row[flip ? w - 1 - cx : cx];
            int run = 1;
            while (cx + run < w && row[flip ? w - 1 - (cx + run) : cx + run] == c) run++;
            if (c != '.') {
                for (int p = 0; p < nPal; p++) if (pal[p].c == c) {
                    if (pal[p].emissive) E(x + cx * scale, y + ry * scale, run * scale, scale, pal[p].r, pal[p].g, pal[p].b, 255);
                    else                 R(x + cx * scale, y + ry * scale, run * scale, scale, pal[p].r, pal[p].g, pal[p].b);
                    break;
                }
            }
            cx += run;
        }
    }
}

static float night(void) { return 1.0f - gLight; }

// ===================================================================
//  Sky
// ===================================================================
#define SKY_H 176

static void skyColor(float v, int* r, int* g, int* b) {   // v: 0 = top of sky, 1 = horizon
    int dr = lerpi(70, 170, v),  dg = lerpi(135, 220, v), db = lerpi(225, 250, v);   // day
    int nr = lerpi(6, 34, v),    ng = lerpi(8, 38, v),    nb = lerpi(30, 86, v);     // night
    int sr = lerpi(70, 255, v),  sg = lerpi(60, 145, v),  sb = lerpi(140, 85, v);    // sunset
    *r = lerpi(nr, dr, gLight); *g = lerpi(ng, dg, gLight); *b = lerpi(nb, db, gLight);
    float w = gWarm * (0.35f + 0.65f * v);
    *r = lerpi(*r, sr, w); *g = lerpi(*g, sg, w); *b = lerpi(*b, sb, w);
}

static void drawSky(void) {
    const int bands = 22;
    for (int i = 0; i < bands; i++) {
        int r, g, b;
        skyColor((float)i / (bands - 1), &r, &g, &b);
        float y0 = (float)SKY_H * i / bands, y1 = (float)SKY_H * (i + 1) / bands;
        E(0, y0, 400, y1 - y0 + 1, r, g, b, 255);
    }
}

static void drawStars(int frame) {
    int a0 = (int)(255 * smooth((night() - 0.25f) / 0.6f));
    if (a0 <= 0) return;
    for (int i = 0; i < 60; i++) {
        u32 h = hash32(i * 7 + 3);
        float x = h % 400, y = (h >> 9) % 150;
        int tw = 150 + (int)(105 * sinf(frame * 0.05f + i * 1.7f));
        int a = a0 * tw / 255;
        if (i % 9 == 0) {        // a few bigger twinkly ones
            E(x - 1, y, 3, 1, 255, 255, 230, a);
            E(x, y - 1, 1, 3, 255, 255, 230, a);
        } else {
            E(x, y, (i % 4 == 0) ? 2 : 1, (i % 4 == 0) ? 2 : 1, 230, 235, 255, a);
        }
    }
    // shooting star every ~9 seconds
    int p = frame % 540;
    if (p < 36) {
        int k = frame / 540;
        float sx = 60 + hash32(k) % 280 + p * 5.0f, sy = 15 + hash32(k + 99) % 40 + p * 2.0f;
        for (int j = 0; j < 8; j++)
            E(sx - j * 5, sy - j * 2, 3, 2, 255, 255, 255, a0 * (8 - j) / 8 * (36 - p) / 36);
    }
}

static void drawSunMoon(void) {
    const int half = DAY_CYCLE_SECS / 2;
    const float span = half + 180.0f;         // the sun is up a bit longer than "day"
    float t = (float)clockSecs;

    // Sun: rises at t = -90s, sets at half + 90s
    float st = t > DAY_CYCLE_SECS - 90 ? t - DAY_CYCLE_SECS : t;
    float p = (st + 90.0f) / span;
    if (p > 0.0f && p < 1.0f) {
        float x = -20 + p * 440, y = 172 - sinf((float)M_PI * p) * 108;
        int g = lerpi(235, 150, gWarm), b = lerpi(120, 60, gWarm);
        glow(x, y, 34, 255, g, b, 110);
        discE(x, y, 15, 255, lerpi(245, 190, gWarm), lerpi(170, 90, gWarm), 255);
        discE(x - 3, y - 3, 9, 255, 255, lerpi(225, 170, gWarm), 255);
    }

    // Moon: same path during the night
    float mt = t - half;
    if (mt < -90) mt += DAY_CYCLE_SECS;
    p = (mt + 90.0f) / span;
    if (p > 0.0f && p < 1.0f) {
        float x = -20 + p * 440, y = 172 - sinf((float)M_PI * p) * 100;
        glow(x, y, 26, 190, 210, 255, 70);
        discE(x, y, 11, 235, 238, 225, 255);
        E(x - 5, y - 4, 4, 4, 200, 202, 195, 255);    // craters
        E(x + 2, y + 1, 5, 4, 205, 207, 198, 255);
        E(x - 2, y + 5, 3, 2, 200, 202, 195, 255);
    }
}

static void drawCloud(float x, float y, int s) {
    int r = 250, g = 250, b = 255;
    R(x + 6 * s, y, 10 * s, 3 * s, r, g, b);
    R(x + 2 * s, y + 3 * s, 20 * s, 3 * s, r, g, b);
    R(x, y + 6 * s, 26 * s, 3 * s, r, g, b);
    R(x + 2 * s, y + 9 * s, 22 * s, 2 * s, 205, 210, 228);   // shaded underside
}

static void drawClouds(int frame) {
    static const float base[5] = { 10, 120, 230, 330, 430 };
    static const float cy[5]   = { 30, 62, 20, 50, 76 };
    for (int i = 0; i < 5; i++) {
        float x = fmodf(base[i] + frame * (0.08f + i * 0.025f), 520.0f) - 60.0f;
        drawCloud(x, cy[i], (i % 2) ? 1 : 2);
    }
}

static void drawBirds(int frame) {
    if (gLight < 0.5f) return;
    for (int i = 0; i < 3; i++) {
        float x = fmodf(frame * 0.55f + i * 37.0f, 560.0f) - 80.0f;
        float y = 52 + i * 9 + 4.0f * sinf(frame * 0.03f + i);
        bool up = ((frame / 10) + i) % 2;
        R(x, y, 2, 1, 40, 40, 50);  R(x + 4, y, 2, 1, 40, 40, 50);
        R(x + 2, y + 1, 2, 1, 40, 40, 50);
        if (up) { R(x - 2, y - 1, 2, 1, 40, 40, 50); R(x + 6, y - 1, 2, 1, 40, 40, 50); }
        else    { R(x - 2, y + 1, 2, 1, 40, 40, 50); R(x + 6, y + 1, 2, 1, 40, 40, 50); }
    }
}

// ===================================================================
//  Land
// ===================================================================
static float mountainH(float x) {
    return 40 + 18 * sinf(x * 0.013f + 1.0f) + 11 * sinf(x * 0.031f + 0.5f) + 5 * sinf(x * 0.071f);
}

static void drawMountains(void) {
    for (int x = 0; x < 400; x += 4) {
        float h = mountainH(x);
        float top = 156 - h;
        R(x, top, 4, SKY_H - top + 4, 98, 108, 150);
        R(x, top + 6, 2, SKY_H - top, 88, 98, 140);            // shading streaks
        if (h > 56) R(x, top, 4, 3 + (int)(h - 56) / 3, 235, 240, 250);   // snowcaps
    }
    // nearer green hills
    for (int x = 0; x < 400; x += 4) {
        float top = 160 - (14 + 8 * sinf(x * 0.021f + 2.0f) + 5 * sinf(x * 0.052f));
        R(x, top, 4, SKY_H - top + 20, 70, 130, 72);
        if ((x / 4) % 3 == 0) R(x, top, 4, 2, 92, 160, 86);
    }
}

static void drawPine(float x, float baseY, int h) {
    R(x - 1, baseY - 5, 3, 5, 90, 60, 36);
    int tiers = 3, th = (h - 4) / tiers;
    for (int t = 0; t < tiers; t++) {
        float ty = baseY - 4 - (t + 1) * th;
        int w = 14 - t * 4;
        for (int row = 0; row < th + 2; row += 2) {
            int rw = w * (row + 2) / (th + 2);
            if (rw < 2) rw = 2;
            R(x - rw / 2, ty + row, rw, 2, 36, 96, 52);
            R(x - rw / 2, ty + row, rw / 3 + 1, 2, 52, 120, 64);   // lit side
        }
    }
}

static void drawBush(float x, float y, int w) {
    R(x + 2, y, w - 4, 2, 64, 140, 60);
    R(x, y + 2, w, 6, 52, 124, 52);
    R(x + 3, y + 3, 2, 2, 90, 170, 80);
    R(x + w - 6, y + 4, 2, 2, 90, 170, 80);
}

static void drawGround(void) {
    // treeline in the distance
    for (int i = 0; i < 26; i++) {
        u32 h = hash32(i + 40);
        float x = i * 16 + h % 10;
        drawPine(x, 184 - h % 6, 20 + h % 14);
    }
    for (int i = 0; i < 18; i++) drawBush(i * 24 - 6 + hash32(i) % 8, 181, 18 + hash32(i + 7) % 8);

    // grass
    R(0, 188, 400, 8, 84, 158, 66);
    R(0, 188, 400, 2, 112, 190, 84);
    for (int i = 0; i < 70; i++) {
        u32 h = hash32(i * 3 + 11);
        float x = h % 400;
        R(x, 186, 1, 2, 70, 140, 58);
        R(x + 2, 185, 1, 3, 96, 176, 76);
    }
    // soil layers
    R(0, 196, 400, 44, 104, 74, 48);
    R(0, 196, 400, 2, 70, 112, 50);
    R(0, 214, 400, 26, 92, 64, 42);
    R(0, 230, 400, 10, 80, 56, 36);
    for (int i = 0; i < 40; i++) {
        u32 h = hash32(i * 5 + 77);
        R(h % 400, 200 + (h >> 10) % 38, 3 + h % 3, 2, 124, 96, 70);
    }
}

static void drawFlowers(int frame) {
    static const u8 cols[4][3] = { { 240, 90, 110 }, { 250, 220, 90 }, { 180, 120, 240 }, { 255, 255, 255 } };
    for (int i = 0; i < 30; i++) {
        u32 h = hash32(i * 13 + 5);
        float x = h % 400;
        int sway = ((frame / 30 + i) % 4 == 0) ? 1 : 0;
        const u8* c = cols[i % 4];
        R(x, 186, 1, 3, 60, 130, 50);
        R(x - 1 + sway, 184, 3, 2, c[0], c[1], c[2]);
    }
}

void drawOutsideBack(int frame) {
    drawSky();
    drawStars(frame);
    drawSunMoon();
    drawClouds(frame);
    drawBirds(frame);
    drawMountains();
    drawGround();
    drawFlowers(frame);
}

// lamp posts and fireflies, drawn in front of the buildings
static void drawLamp(float x) {
    R(x, 160, 2, 30, 50, 46, 54);
    R(x - 2, 188, 6, 2, 50, 46, 54);
    R(x - 3, 152, 8, 2, 50, 46, 54);
    R(x - 2, 154, 6, 6, 60, 56, 64);
    float n = night();
    if (n > 0.05f) {
        glow(x + 1, 157, 16, 255, 210, 120, (int)(100 * n));
        E(x - 1, 155, 4, 4, 255, 236, 160, 80 + (int)(175 * n));
    } else {
        E(x - 1, 155, 4, 4, 200, 210, 220, 255);
    }
}

void drawOutsideFront(int frame) {
    static const float lamps[4] = { 92, 178, 264, 339 };
    for (int i = 0; i < 4; i++) drawLamp(lamps[i]);

    float n = night();
    if (n > 0.3f) {
        int a0 = (int)(255 * (n - 0.3f) / 0.7f);
        for (int i = 0; i < 14; i++) {
            u32 h = hash32(i + 500);
            float x = fmodf(h % 400 + 20.0f * sinf(frame * 0.011f + i), 400.0f);
            float y = 150 + (h >> 8) % 34 + 6.0f * sinf(frame * 0.023f + i * 2.1f);
            int a = a0 * (128 + (int)(127 * sinf(frame * 0.09f + i * 3.3f))) / 255;
            E(x - 1, y - 1, 4, 4, 200, 255, 120, a / 4);
            E(x, y, 2, 2, 230, 255, 150, a);
        }
    }
}

// ===================================================================
//  Buildings (ground is at y = 190)
// ===================================================================
static void window(float x, float y, int w, int h, int lr, int lg, int lb) {
    R(x - 1, y - 1, w + 2, h + 2, 70, 50, 34);
    float n = night();
    int r = lerpi(150, lr, n), g = lerpi(190, lg, n), b = lerpi(215, lb, n);
    if (n > 0.2f) E(x, y, w, h, r, g, b, 255);
    else R(x, y, w, h, r, g, b);
    R(x + w / 2, y, 1, h, 70, 50, 34);
    R(x, y + h / 2, w, 1, 70, 50, 34);
    if (n > 0.2f) E(x - 3, y + h + 1, w + 6, 3, lr, lg, lb, (int)(60 * n));   // light spilling out
}

void drawSellerStall(float x0) {
    // crates beside the stall
    R(x0 - 12, 176, 12, 14, 150, 104, 60);
    R(x0 - 12, 176, 12, 2, 176, 128, 76);
    R(x0 - 7, 176, 2, 14, 120, 80, 46);
    // posts
    R(x0 + 2, 128, 4, 62, 104, 70, 42);
    R(x0 + 64, 128, 4, 62, 104, 70, 42);
    // back wall
    R(x0 + 6, 132, 58, 28, 128, 88, 54);
    for (int i = 0; i < 4; i++) R(x0 + 6, 138 + i * 6, 58, 1, 108, 72, 44);
    // counter
    R(x0, 160, 70, 30, 156, 106, 62);
    R(x0 - 2, 158, 74, 4, 188, 136, 82);
    for (int i = 0; i < 5; i++) R(x0 + 4 + i * 14, 164, 1, 26, 126, 84, 48);
    // ore on the counter
    static const u8 ore[5][3] = { { 215, 120, 50 }, { 235, 195, 40 }, { 90, 225, 235 }, { 120, 120, 120 }, { 210, 20, 20 } };
    for (int i = 0; i < 5; i++) {
        R(x0 + 8 + i * 12, 152, 7, 6, ore[i][0], ore[i][1], ore[i][2]);
        R(x0 + 9 + i * 12, 153, 2, 2, 255, 255, 255);
    }
    // striped awning
    for (int i = 0; i < 8; i++) {
        bool red = i % 2 == 0;
        R(x0 - 5 + i * 10, 118, 10, 12, red ? 200 : 240, red ? 56 : 230, red ? 50 : 210);
        R(x0 - 5 + i * 10 + 2, 130, 6, 3, red ? 200 : 240, red ? 56 : 230, red ? 50 : 210);
    }
    R(x0 - 5, 118, 80, 2, 150, 40, 36);
    // coin sign
    R(x0 + 28, 136, 14, 14, 90, 60, 36);
    R(x0 + 30, 138, 10, 10, 240, 200, 70);
    R(x0 + 34, 140, 2, 6, 180, 140, 40);
}

void drawShopHouse(float x0) {
    // walls (stone)
    R(x0, 136, 70, 54, 176, 164, 146);
    for (int row = 0; row < 9; row++)
        for (int c = 0; c < 6; c++) {
            float bx = x0 + c * 12 + (row % 2) * 6;
            if (bx + 11 > x0 + 70) continue;
            R(bx, 136 + row * 6, 11, 1, 150, 138, 122);
            R(bx + 11, 136 + row * 6, 1, 6, 150, 138, 122);
        }
    // roof (stepped)
    for (int i = 0; i < 5; i++) {
        int w = 84 - i * 14;
        R(x0 + 35 - w / 2, 132 - i * 4, w, 4, i % 2 ? 66 : 58, i % 2 ? 90 : 80, i % 2 ? 160 : 148);
    }
    R(x0 - 7, 134, 84, 3, 40, 52, 100);
    // door
    R(x0 + 27, 160, 16, 30, 96, 62, 38);
    R(x0 + 27, 160, 16, 2, 70, 44, 26);
    R(x0 + 39, 174, 2, 2, 230, 200, 80);
    // windows
    window(x0 + 7, 146, 14, 12, 255, 214, 120);
    window(x0 + 49, 146, 14, 12, 255, 214, 120);
    // hanging pickaxe sign
    R(x0 + 70, 142, 8, 1, 60, 44, 30);
    R(x0 + 71, 143, 10, 10, 120, 86, 52);
    R(x0 + 73, 145, 6, 2, 180, 186, 196);
    R(x0 + 75, 147, 2, 5, 150, 100, 56);
}

void drawAlchemistHut(float x0, int frame) {
    // timber walls
    R(x0 + 4, 140, 62, 50, 110, 86, 64);
    for (int i = 0; i < 4; i++) R(x0 + 4 + i * 20, 140, 3, 50, 74, 52, 36);
    R(x0 + 4, 162, 62, 3, 74, 52, 36);
    // purple roof
    for (int i = 0; i < 6; i++) {
        int w = 80 - i * 13;
        R(x0 + 35 - w / 2, 136 - i * 4, w, 4, i % 2 ? 120 : 104, i % 2 ? 66 : 56, i % 2 ? 150 : 136);
    }
    R(x0 - 5, 138, 80, 3, 76, 40, 100);
    // chimney with colorful bubbles
    R(x0 + 52, 118, 8, 16, 120, 110, 116);
    R(x0 + 51, 116, 10, 3, 100, 92, 98);
    for (int i = 0; i < 4; i++) {
        float t = fmodf(frame * 0.6f + i * 14.0f, 56.0f);
        float bx = x0 + 55 + 4.0f * sinf((frame + i * 30) * 0.06f);
        int a = (int)(220 * (1 - t / 56));
        int c = i % 3;
        E(bx, 114 - t, 4, 4, c == 0 ? 220 : 120, c == 1 ? 255 : 140, c == 2 ? 140 : 255, a);
    }
    // door and round window
    R(x0 + 14, 166, 14, 24, 70, 44, 80);
    R(x0 + 14, 166, 14, 2, 50, 30, 60);
    window(x0 + 40, 146, 14, 12, 220, 150, 255);
    // potion shelf by the door
    R(x0 + 36, 178, 26, 2, 74, 52, 36);
    static const u8 pc[3][3] = { { 230, 80, 120 }, { 100, 220, 120 }, { 120, 140, 255 } };
    for (int i = 0; i < 3; i++) {
        int pulse = (int)(40 * sinf(frame * 0.08f + i * 2));
        R(x0 + 39 + i * 8, 172, 5, 6, pc[i][0], pc[i][1], pc[i][2]);
        R(x0 + 40 + i * 8, 170, 3, 2, 180, 180, 190);
        if (night() > 0.3f) E(x0 + 38 + i * 8, 171, 7, 8, pc[i][0], pc[i][1], pc[i][2], 60 + pulse);
    }
}

void drawCavePortal(float x0, int frame) {
    // swirling inside
    R(x0 + 14, 137, 32, 53, 30, 6, 6);
    for (int i = 0; i < 9; i++) {
        float y = 139 + i * 6;
        float off = 6.0f * sinf(frame * 0.09f + i * 0.8f);
        E(x0 + 18 + off, y, 24 - fabsf(off), 3, 220, 50 + i * 12, 30, 200);
    }
    E(x0 + 14, 137, 32, 53, 255, 60, 30, 40 + (int)(30 * sinf(frame * 0.05f)));
    // stone arch
    for (int s = 0; s < 2; s++) {
        float px = s ? x0 + 46 : x0 + 2;
        R(px, 135, 12, 55, 118, 112, 118);
        for (int j = 0; j < 6; j++) R(px, 140 + j * 9, 12, 1, 90, 84, 92);
        R(px, 135, 2, 55, 140, 134, 140);
    }
    R(x0, 125, 60, 12, 128, 120, 128);
    R(x0 + 6, 121, 48, 5, 108, 100, 108);
    R(x0 + 26, 123, 8, 10, 200, 60, 50);                    // keystone gem
    E(x0 + 28, 125, 4, 4, 255, 140, 120, 200);
    // mine cart beside it
    R(x0 - 14, 180, 14, 8, 90, 92, 100);
    R(x0 - 13, 177, 12, 3, 160, 110, 60);
    R(x0 - 12, 188, 3, 2, 40, 40, 44);
    R(x0 - 5, 188, 3, 2, 40, 40, 44);
}

void drawRebirthTemple(float x0, int frame) {
    int glowA = 150 + (int)(90.0f * sinf(frame * 0.08f));
    R(x0, 186, 48, 4, 96, 80, 120);
    R(x0 + 2, 182, 44, 4, 110, 92, 136);
    // body
    R(x0 + 4, 132, 40, 50, 76, 50, 116);
    // columns
    R(x0 + 2, 132, 6, 50, 150, 130, 180);
    R(x0 + 40, 132, 6, 50, 150, 130, 180);
    R(x0 + 3, 132, 2, 50, 176, 160, 200);
    R(x0 + 41, 132, 2, 50, 176, 160, 200);
    // pediment
    for (int i = 0; i < 4; i++) {
        int w = 52 - i * 12;
        R(x0 + 24 - w / 2, 128 - i * 3, w, 4, 120, 96, 156);
    }
    // glowing doorway
    R(x0 + 12, 142, 24, 40, 30, 10, 50);
    E(x0 + 14, 144, 20, 38, glowA, 60, 255, 255);
    E(x0 + 18, 148, 12, 34, 255, 200, 255, glowA / 2);
    glow(x0 + 24, 160, 26, glowA, 80, 255, 50);
    // floating crystal
    float cy = 112 + 3.0f * sinf(frame * 0.05f);
    E(x0 + 21, cy, 6, 8, 230, 150, 255, 255);
    E(x0 + 22, cy + 1, 2, 3, 255, 255, 255, 255);
}

// ===================================================================
//  Player sprite (12 x 21, faces the way you last walked)
// ===================================================================
static const char* const PLAYER_BODY[14] = {
    "...yYYYYy...",
    "..yYYYYYYY..",
    "..YYYYYYYYL.",
    ".yyyyyyyyyy.",
    "...SSSSSS...",
    "...SSSSeS...",
    "...SSSSSS...",
    "....SSSS....",
    "...BBBBBB...",
    "..BBOBBOBB..",
    "..BbOBBObBS.",
    "..SbOOOOObS.",
    "..S.OOOOO...",
    "....OOOOO...",
};
static const char* const PLAYER_LEGS[2][7] = {
    { "....OooOO...", "....OO.OO...", "....OO.OO...", "....OO.OO...", "....OO.OO...", "...KKK.KKK..", "...KKK.KKKK." },
    { "....OooOO...", "...OO...OO..", "...OO...OO..", "..OO.....OO.", "..OO.....OO.", ".KKK.....KKK", ".KKK.....KKK" },
};
static const PalEntry PLAYER_PAL[] = {
    { 'Y', 240, 200, 60, false }, { 'y', 190, 150, 40, false }, { 'L', 255, 250, 200, true },
    { 'S', 240, 190, 150, false }, { 'e', 40, 30, 30, false },
    { 'B', 70, 120, 200, false }, { 'b', 50, 90, 160, false },
    { 'O', 150, 95, 55, false }, { 'o', 110, 70, 40, false }, { 'K', 60, 45, 40, false },
};

void drawPlayerSprite(float x, float feetY, int frame) {
    static float lastX = -1;
    static bool faceLeft;
    static int walkT;
    bool walking = lastX >= 0 && fabsf(x - lastX) > 0.1f;
    if (walking) { faceLeft = x < lastX; walkT++; }
    lastX = x;

    int legs = walking ? (walkT / 6) % 2 : 0;
    float left = x - 6, top = feetY - 21;
    int npal = sizeof(PLAYER_PAL) / sizeof(PLAYER_PAL[0]);
    R(left + 1, 189, 10, 2, 50, 100, 40);   // shadow on the grass
    drawSprite(PLAYER_BODY, 14, 12, PLAYER_PAL, npal, left, top, 1, faceLeft);
    drawSprite(PLAYER_LEGS[legs], 7, 12, PLAYER_PAL, npal, left, top + 14, 1, faceLeft);

    // helmet lamp beam at night
    float n = night();
    if (n > 0.2f) {
        float bx = faceLeft ? left - 18 : left + 12;
        for (int i = 0; i < 4; i++) {
            float w = 6 + i * 4;
            E(faceLeft ? bx + 18 - w - i * 4 + 6 : bx + i * 4, top + 2 - i, w, 2 + i * 2, 255, 245, 190, (int)(50 * n));
        }
    }
    (void)frame;
}

// ===================================================================
//  Mine backgrounds (bottom screen side panels)
// ===================================================================
typedef struct {
    u8 wall[3], dark[3], light[3], frame[3], empty[3];
    u8 acc[3];          // glowing accent
} Theme;

static const Theme THEMES[NUM_THEMES] = {
    // wall            dark            light           frame (grid)      empty            accent
    { { 82, 58, 40 }, { 60, 42, 28 }, { 112, 82, 54 }, { 92, 66, 40 },  { 40, 28, 18 }, { 255, 160, 60 } },   // topsoil
    { { 82, 82, 92 }, { 60, 60, 70 }, { 108, 108, 118 }, { 70, 70, 80 }, { 32, 32, 38 }, { 255, 200, 110 } },  // stone
    { { 42, 38, 76 }, { 28, 24, 54 }, { 64, 58, 108 }, { 46, 40, 84 },  { 18, 14, 36 }, { 120, 230, 255 } },   // crystal
    { { 62, 32, 26 }, { 40, 20, 16 }, { 90, 46, 32 }, { 70, 34, 24 },   { 30, 12, 8 },  { 255, 120, 30 } },    // magma
    { { 64, 16, 20 }, { 42, 8, 12 },  { 92, 26, 30 }, { 76, 20, 24 },   { 28, 4, 6 },   { 255, 60, 70 } },     // crimson
    { { 20, 12, 36 }, { 10, 6, 22 },  { 36, 24, 60 }, { 30, 18, 52 },   { 6, 3, 14 },   { 200, 120, 255 } },   // void
};

int mineTheme(int cave, int floor) {
    if (cave >= 1) return floor <= 75 ? THEME_CRIMSON : THEME_VOID;
    if (floor <= 25) return THEME_TOPSOIL;
    if (floor <= 50) return THEME_STONE;
    if (floor <= 75) return THEME_CRYSTAL;
    return THEME_MAGMA;
}

u32 mineEmptyColor(int theme) {
    const u8* c = THEMES[theme].empty;
    return RGBA(c[0], c[1], c[2], 255);
}

void drawMineFrame(int theme, int fieldX, int fieldW) {
    const u8* c = THEMES[theme].frame;
    E(fieldX - 3, 0, fieldW + 6, 240, c[0], c[1], c[2], 255);
}

static void C(float x, float y, float w, float h, const u8* c) { E(x, y, w, h, c[0], c[1], c[2], 255); }

static void torch(float x, float y, int frame, const u8* acc) {
    int fl = (frame / 5 + (int)x) % 2 ? 2 : 0;
    E(x + 2, y + 6, 3, 10, 100, 70, 44, 255);
    glow(x + 3, y + 3, 16, acc[0], acc[1], acc[2], 60);
    E(x, y - fl, 7, 7 + fl, acc[0], acc[1] * 3 / 4, acc[2] / 2, 255);
    E(x + 2, y + 2 - fl, 3, 4 + fl, 255, 240, 160, 255);
}

static void crystal(float x, float y, int h, int frame, const u8* acc, int seed) {
    int pulse = 60 + (int)(60 * sinf(frame * 0.05f + seed));
    glow(x + 3, y + h / 2, h, acc[0], acc[1], acc[2], pulse);
    for (int r = 0; r < h; r += 2) {
        int w = 2 + r * 4 / h;
        E(x + 3 - w / 2, y + r, w, 2, acc[0], acc[1], acc[2], 255);
    }
    E(x + 2, y + 2, 1, h / 2, 255, 255, 255, 200);
}

static void drawPanel(int theme, float x0, float w, int frame, int side) {
    const Theme* t = &THEMES[theme];
    C(x0, 0, w, 240, t->wall);
    // rocky texture
    for (int i = 0; i < 26; i++) {
        u32 h = hash32(i * 31 + side * 977 + theme * 13);
        float rx = x0 + h % (int)w, ry = (h >> 8) % 240;
        int rw = 4 + h % 8, rh = 3 + (h >> 4) % 5;
        if (rx + rw > x0 + w) rw = (int)(x0 + w - rx);
        C(rx, ry, rw, rh, (i % 3) ? t->dark : t->light);
        if (i % 3) C(rx, ry, rw, 1, t->light);
    }

    float inner = side ? x0 : x0 + w - 6;     // edge next to the mining field
    switch (theme) {
    case THEME_TOPSOIL:
        // wooden mine supports
        E(inner, 0, 6, 240, 120, 84, 48, 255);
        E(inner + 1, 0, 1, 240, 150, 108, 64, 255);
        for (int y = 30; y < 240; y += 70) {
            E(x0, y, w, 5, 120, 84, 48, 255);
            E(x0, y, w, 1, 150, 108, 64, 255);
        }
        // roots
        for (int i = 0; i < 5; i++) {
            u32 h = hash32(i + side * 50);
            float rx = x0 + 4 + h % (int)(w - 14);
            for (int j = 0; j < 4; j++) E(rx + (j % 2), 40 + i * 44 + j * 3, 2, 3, 130, 96, 60, 255);
        }
        torch(x0 + w / 2 - 4, 92, frame, t->acc);
        torch(x0 + w / 2 - 4, 192, frame, t->acc);
        break;
    case THEME_STONE:
        E(inner, 0, 6, 240, 70, 70, 76, 255);
        for (int y = 0; y < 240; y += 12) E(inner, y, 6, 1, 50, 50, 56, 255);
        // lanterns on chains
        for (int i = 0; i < 2; i++) {
            float lx = x0 + w / 2 - 4, ly = 50 + i * 110;
            float sway = 2.0f * sinf(frame * 0.04f + i + side);
            E(lx + 3 + sway / 2, ly - 50 + (i ? 0 : 40), 1, i ? 50 : 10, 40, 40, 44, 255);
            glow(lx + 4 + sway, ly + 6, 18, t->acc[0], t->acc[1], t->acc[2], 70);
            E(lx + sway, ly, 9, 12, 40, 40, 48, 255);
            E(lx + 2 + sway, ly + 2, 5, 8, t->acc[0], t->acc[1], t->acc[2], 255);
        }
        // little rail and cart at the bottom
        E(x0, 228, w, 2, 110, 100, 90, 255);
        E(x0 + 6, 216, 26, 10, 96, 98, 108, 255);
        E(x0 + 8, 212, 22, 4, 120, 120, 120, 255);
        E(x0 + 10, 226, 4, 3, 30, 30, 30, 255);
        E(x0 + 24, 226, 4, 3, 30, 30, 30, 255);
        break;
    case THEME_CRYSTAL:
        for (int i = 0; i < 6; i++) {
            u32 h = hash32(i * 17 + side * 7);
            float cx = x0 + 4 + h % (int)(w - 12);
            crystal(cx, 10 + i * 38 + h % 14, 10 + h % 10, frame, i % 2 ? t->acc : (const u8[]){ 220, 140, 255 }, i);
        }
        for (int i = 0; i < 6; i++) {    // sparkles
            int p = (frame + i * 40) % 120;
            if (p < 20) {
                u32 h = hash32(i * 91 + frame / 120 + side);
                E(x0 + h % (int)w, (h >> 8) % 240, 2, 2, 255, 255, 255, 255 * (20 - p) / 20);
            }
        }
        break;
    case THEME_MAGMA:
        // glowing cracks
        for (int i = 0; i < 4; i++) {
            u32 h = hash32(i * 23 + side * 3);
            float cx = x0 + 6 + h % (int)(w - 16);
            int pulse = 170 + (int)(80 * sinf(frame * 0.06f + i));
            for (int j = 0; j < 8; j++)
                E(cx + ((j * 7 + i) % 5) - 2, 20 + i * 50 + j * 4, 2, 4, 255, 90 + j * 10, 20, pulse);
        }
        // lava pool
        E(x0, 214, w, 26, 230, 80, 20, 255);
        for (int i = 0; i < (int)w; i += 6) {
            int hh = (int)(3 + 2 * sinf(frame * 0.08f + i * 0.5f + side));
            E(x0 + i, 214 - hh, 6, hh, 255, 140, 30, 255);
        }
        glow(x0 + w / 2, 214, 30, 255, 100, 20, 60);
        // embers rising
        for (int i = 0; i < 5; i++) {
            float p = fmodf(frame * 0.7f + i * 41.0f, 200.0f);
            u32 h = hash32(i + side * 9);
            E(x0 + h % (int)w + 4 * sinf(frame * 0.05f + i), 212 - p, 2, 2, 255, 180, 60, (int)(255 * (1 - p / 200)));
        }
        break;
    case THEME_CRIMSON:
        for (int i = 0; i < 5; i++) {
            u32 h = hash32(i * 29 + side * 5);
            crystal(x0 + 4 + h % (int)(w - 12), 14 + i * 46, 12 + h % 8, frame, t->acc, i);
        }
        // dripping
        for (int i = 0; i < 3; i++) {
            u32 h = hash32(i * 3 + side * 101);
            float dx = x0 + 6 + h % (int)(w - 12);
            float p = fmodf(frame * 1.2f + i * 70.0f, 240.0f);
            E(dx, 0, 2, 6, 150, 20, 26, 255);
            E(dx, p, 2, 3, 200, 30, 40, 255);
        }
        torch(x0 + w / 2 - 4, 200, frame, t->acc);
        break;
    case THEME_VOID:
        for (int i = 0; i < 30; i++) {
            u32 h = hash32(i * 11 + side * 333);
            int a = 120 + (int)(120 * sinf(frame * 0.06f + i));
            E(x0 + h % (int)w, (h >> 8) % 240, 1 + i % 2, 1 + i % 2, 220, 200, 255, a);
        }
        for (int i = 0; i < 3; i++) {     // floating rune stones
            float ry = 40 + i * 70 + 5.0f * sinf(frame * 0.04f + i + side);
            float rx = x0 + w / 2 - 5;
            glow(rx + 5, ry + 5, 16, t->acc[0], t->acc[1], t->acc[2], 60);
            E(rx, ry, 10, 10, 60, 40, 90, 255);
            E(rx + 2, ry + 4, 6, 2, t->acc[0], t->acc[1], t->acc[2], 255);
            E(rx + 4, ry + 2, 2, 6, t->acc[0], t->acc[1], t->acc[2], 255);
        }
        break;
    }
}

void drawMineSides(int theme, int fieldX, int fieldW, int frame) {
    float lw = fieldX - 3, rx = fieldX + fieldW + 3;
    drawPanel(theme, 0, lw, frame, 0);
    drawPanel(theme, rx, 320 - rx, frame, 1);
}

// ===================================================================
//  Rebirth Room extras (drawn over the brick wall, under the pillars)
// ===================================================================
void drawRebirthRoomBackdrop(int frame) {
    // light shafts from above
    for (int i = 0; i < 4; i++) {
        float x = 140 + i * 32 + 6.0f * sinf(frame * 0.02f + i);
        int a = 22 + (int)(14 * sinf(frame * 0.03f + i * 1.3f));
        E(x, 0, 18, 150, 200, 150, 255, a);
    }
    // hanging banners
    float bx[2] = { 62, 314 };
    for (int i = 0; i < 2; i++) {
        float x = bx[i];
        E(x - 2, 4, 28, 3, 200, 170, 80, 255);
        E(x, 7, 24, 58, 110, 30, 140, 255);
        E(x, 7, 2, 58, 200, 170, 80, 255);
        E(x + 22, 7, 2, 58, 200, 170, 80, 255);
        for (int j = 0; j < 3; j++) {           // pointed bottom
            E(x + j * 2, 65 + j * 2, 24 - j * 4, 2, 110, 30, 140, 255);
        }
        int p = 170 + (int)(70 * sinf(frame * 0.06f + i));
        for (int k = 0; k < 6; k++) {             // diamond rune
            int hw = k < 3 ? k + 1 : 6 - k;
            E(x + 12 - hw * 2, 20 + k * 4, hw * 4, 4, p, 120, 255, 255);
        }
        E(x + 10, 30, 4, 4, 255, 230, 255, 255);
    }
    // carpet runner in front of the rune circle
    E(176, 197, 48, 43, 150, 20, 30, 255);
    E(174, 197, 2, 43, 230, 190, 60, 255);
    E(224, 197, 2, 43, 230, 190, 60, 255);
    // drifting floor mist
    for (int i = 0; i < 3; i++) {
        float x = fmodf(frame * (0.3f + i * 0.1f) + i * 140, 560.0f) - 160.0f;
        E(x, 214 + i * 8, 160, 6, 180, 120, 255, 26);
    }
}

// ===================================================================
//  Hall of Fame: the area you reach by walking off the left edge of
//  town. Same sky, mountains and day/night lighting as town, but the
//  ground is a cobblestone plaza behind a garden wall. Layout (ground
//  at y = 190, see HALL_* in scenery.h):
//    x  14..124  open plot, fenced and empty, saved for a future building
//    x 140..240  Stats Board
//    x 256..376  Trophy Hall
//    right edge  path back to town
// ===================================================================
static void drawPlaza(void) {
    // distant treeline (sparser than town's)
    for (int i = 0; i < 16; i++) {
        u32 h = hash32(i + 900);
        drawPine(i * 26 + h % 12, 178 - h % 5, 18 + h % 12);
    }
    // hedges peeking over the garden wall
    for (int i = 0; i < 20; i++) drawBush(i * 22 - 4 + hash32(i + 300) % 6, 168, 20 + hash32(i + 310) % 6);

    // low stone garden wall
    R(0, 172, 400, 16, 150, 144, 134);
    R(0, 170, 400, 3, 178, 172, 160);                 // cap stones
    for (int row = 0; row < 3; row++)
        for (int c = 0; c < 34; c++) {
            float bx = c * 12 + (row % 2) * 6;
            R(bx, 173 + row * 5, 1, 5, 124, 118, 110);
            R(bx, 173 + row * 5 + 4, 12, 1, 124, 118, 110);
        }
    // wall pillars with stone balls on top
    for (int i = 0; i < 5; i++) {
        float x = 4 + i * 96;
        R(x, 164, 10, 24, 166, 160, 148);
        R(x - 1, 162, 12, 3, 186, 180, 168);
        R(x + 2, 157, 6, 5, 176, 170, 158);
    }

    // cobblestone plaza
    R(0, 188, 400, 14, 132, 126, 120);
    R(0, 188, 400, 2, 170, 162, 150);
    for (int row = 0; row < 3; row++)
        for (int c = 0; c < 50; c++) {
            u32 h = hash32(row * 97 + c * 13 + 7);
            float bx = c * 8 + (row % 2) * 4 + h % 2;
            int shade = (int)(h % 20);
            R(bx, 190 + row * 4, 7, 3, 140 + shade, 134 + shade, 126 + shade);
        }
    // soil below (matches town so the two areas line up)
    R(0, 202, 400, 38, 104, 74, 48);
    R(0, 214, 400, 26, 92, 64, 42);
    R(0, 230, 400, 10, 80, 56, 36);
    for (int i = 0; i < 30; i++) {
        u32 h = hash32(i * 5 + 177);
        R(h % 400, 204 + (h >> 10) % 34, 3 + h % 3, 2, 124, 96, 70);
    }
    // the path back to town fades into grass on the right edge
    R(384, 188, 16, 4, 84, 158, 66);
    R(392, 188, 8, 14, 84, 158, 66);
}

void drawHallBack(int frame) {
    drawSky();
    drawStars(frame);
    drawSunMoon();
    drawClouds(frame);
    drawBirds(frame);
    drawMountains();
    drawPlaza();
}

void drawHallFront(int frame) {
    static const float lamps[3] = { 132, 248, 382 };
    for (int i = 0; i < 3; i++) drawLamp(lamps[i]);

    float n = night();
    if (n > 0.3f) {                     // a few fireflies over the hedges
        int a0 = (int)(255 * (n - 0.3f) / 0.7f);
        for (int i = 0; i < 8; i++) {
            u32 h = hash32(i + 700);
            float x = fmodf(h % 400 + 18.0f * sinf(frame * 0.012f + i), 400.0f);
            float y = 150 + (h >> 8) % 24 + 5.0f * sinf(frame * 0.021f + i * 1.9f);
            int a = a0 * (128 + (int)(127 * sinf(frame * 0.08f + i * 2.7f))) / 255;
            E(x - 1, y - 1, 4, 4, 200, 255, 120, a / 4);
            E(x, y, 2, 2, 230, 255, 150, a);
        }
    }
}

// An empty fenced plot of dirt, ready for whatever gets built here next
void drawEmptyPlot(float x0) {
    R(x0, 186, 110, 5, 118, 84, 54);                  // dug-over dirt
    for (int i = 0; i < 10; i++) {
        u32 h = hash32(i + 1234);
        R(x0 + 4 + h % 100, 187 + (h >> 8) % 3, 3, 1, 96, 66, 42);
    }
    for (int i = 0; i < 6; i++) {                     // little picket fence along the back
        float x = x0 + 2 + i * 21;
        R(x, 172, 3, 16, 176, 140, 96);
        R(x, 171, 3, 1, 200, 166, 120);
    }
    R(x0 + 2, 176, 108, 2, 160, 124, 82);
    R(x0 + 2, 182, 108, 2, 160, 124, 82);
    // surveyor's stakes with ribbons on the front corners
    R(x0 + 4, 178, 2, 12, 150, 110, 70);
    R(x0 + 6, 178, 4, 2, 230, 80, 60);
    R(x0 + 104, 178, 2, 12, 150, 110, 70);
    R(x0 + 106, 178, 4, 2, 230, 80, 60);
}

// Chalkboard on two posts (100 px wide). main.c writes the numbers on it.
void drawStatsBoard(float x0, int frame) {
    (void)frame;
    R(x0 + 10, 160, 6, 30, 104, 70, 42);              // posts
    R(x0 + 84, 160, 6, 30, 104, 70, 42);
    R(x0 + 2, 110, 96, 4, 84, 56, 34);                // little roof
    R(x0 - 2, 106, 104, 4, 104, 70, 42);
    R(x0, 114, 100, 52, 132, 90, 52);                 // frame
    R(x0 + 4, 118, 92, 44, 34, 66, 48);               // chalkboard
    R(x0 + 4, 118, 92, 2, 44, 80, 58);
    R(x0 + 6, 150, 20, 1, 70, 104, 84);               // old smudges
    R(x0 + 60, 124, 26, 1, 62, 96, 76);
    R(x0 + 2, 164, 96, 3, 150, 104, 62);              // chalk tray
    R(x0 + 70, 162, 8, 2, 240, 240, 236);             // chalk
    R(x0 + 80, 162, 5, 2, 240, 200, 200);
    // lantern on the frame for reading at night
    R(x0 + 48, 100, 4, 6, 60, 56, 64);
    float n = night();
    if (n > 0.05f) {
        glow(x0 + 50, 104, 14, 255, 210, 120, (int)(90 * n));
        E(x0 + 48, 102, 4, 4, 255, 236, 160, 80 + (int)(175 * n));
    }
}

// Marble hall (120 px wide) with a big glass case in front: one trophy
// slot per achievement, gold once it's unlocked.
void drawTrophyHall(float x0, int frame, const bool* done, int n) {
    // steps
    R(x0 - 4, 186, 128, 4, 196, 190, 180);
    R(x0, 182, 120, 4, 210, 204, 194);
    // walls
    R(x0 + 4, 128, 112, 54, 222, 216, 204);
    for (int i = 0; i < 9; i++) R(x0 + 4, 132 + i * 6, 112, 1, 206, 200, 188);
    // columns
    for (int c = 0; c < 2; c++) {
        float cx = c ? x0 + 104 : x0 + 4;
        R(cx, 126, 12, 56, 236, 232, 222);
        R(cx + 3, 128, 2, 54, 214, 208, 196);
        R(cx + 8, 128, 2, 54, 214, 208, 196);
        R(cx - 1, 124, 14, 3, 246, 242, 232);
        R(cx - 1, 180, 14, 2, 246, 242, 232);
    }
    // stepped pediment roof
    for (int i = 0; i < 5; i++) {
        int w = 128 - i * 24;
        R(x0 + 60 - w / 2, 120 - i * 4, w, 4, i % 2 ? 236 : 226, i % 2 ? 230 : 220, i % 2 ? 218 : 208);
    }
    R(x0 - 4, 122, 128, 2, 190, 160, 80);             // gold trim
    // gold star on top
    R(x0 + 57, 96, 6, 6, 250, 210, 70);
    R(x0 + 59, 94, 2, 10, 250, 210, 70);

    // glass case
    float gx = x0 + 18, gy = 132, gw = 84, gh = 48;
    R(gx - 2, gy - 2, gw + 4, gh + 4, 120, 90, 52);
    float nt = night();
    if (nt > 0.2f) E(gx, gy, gw, gh, 60, 64, 90, 255);    // lit from inside at night
    else           R(gx, gy, gw, gh, 70, 84, 110);
    int shelves = 3;
    int perShelf = n > 0 ? (n + shelves - 1) / shelves : 1;
    float slotW = (gw - 4) / perShelf;
    for (int s = 0; s < shelves; s++) R(gx, gy + 15 + s * 16, gw, 2, 140, 104, 62);
    int sparkle = n > 0 ? (frame / 10) % n : 0;
#define TR(x, y, w, h, r, g, b) do { if (nt > 0.2f) E(x, y, w, h, r, g, b, 255); else R(x, y, w, h, r, g, b); } while (0)
    for (int i = 0; i < n; i++) {
        float x = gx + 2 + (i % perShelf) * slotW + slotW / 2;
        float y = gy + 15 + (i / perShelf) * 16;       // top of the shelf
        if (done[i]) {
            TR(x - 3, y - 11, 6, 5, 240, 196, 60);       // cup
            TR(x - 4, y - 11, 1, 3, 240, 196, 60);       // handles
            TR(x + 3, y - 11, 1, 3, 240, 196, 60);
            TR(x - 1, y - 6, 2, 3, 210, 160, 40);        // stem
            TR(x - 3, y - 3, 6, 3, 150, 104, 44);        // base
            TR(x - 2, y - 10, 1, 2, 255, 248, 200);      // shine
            if (i == sparkle) E(x + 1, y - 13, 2, 2, 255, 255, 255, 230);
        } else {
            TR(x - 2, y - 3, 4, 3, 96, 108, 132);        // empty stand
        }
    }
#undef TR
    E(gx + 4, gy + 2, 3, gh - 4, 255, 255, 255, 40);  // glass shine
    E(gx + 10, gy + 2, 1, gh - 4, 255, 255, 255, 30);
}
