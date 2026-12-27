// Scenery for Miner's Haven: sky, day/night cycle, buildings, player sprite,
// mine backgrounds. See scenery.h. Only uses C2D_DrawRectSolid, so it is
// all chunky "pixel art" made of rectangles.
#include "scenery.h"
#include "shroomcaps.h"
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
float sceneryWarmth(void) { return gWarm; }
bool  sceneryIsNight(void)  { return clockSecs >= DAY_CYCLE_SECS / 2; }
void  sceneryAmbient(int* r, int* g, int* b) { *r = ambR; *g = ambG; *b = ambB; }
int   sceneryDayNumber(void) {
    return (int)((osGetTime() / 1000 + (u64)clockOffset) / DAY_CYCLE_SECS);
}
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
static bool  skyOn;             // drawing the 3D sky: what's off the screen is left out,
static float skyLow;            // and what's below this line: the ground is in front of it
static void E(float x, float y, float w, float h, int r, int g, int b, int a) {
    if (a <= 0) return;
    if (a > 255) a = 255;
    if (skyOn) {
        if (y >= skyLow || y + h <= 0 || x >= 400 || x + w <= 0) return;
        if (y + h > skyLow) h = skyLow - y;
    }
    C2D_DrawRectSolid(x, y, 0.0f, w, h, RGBA(r, g, b, a));
}
// a pixel-art disc (circle made of 2px rows)
static void discE(float cx, float cy, int rad, int r, int g, int b, int a) {
    for (int dy = -rad, hw, end; dy < rad; dy = end) {
        float yy = dy + 1.0f;
        hw = (int)sqrtf((float)(rad * rad) - yy * yy) & ~1;
        for (end = dy + 2; end < rad; end += 2) {        // rows of the same width are one rectangle (the sky draws a lot of these)
            float y2 = end + 1.0f;
            if (((int)sqrtf((float)(rad * rad) - y2 * y2) & ~1) != hw) break;
        }
        if (hw > 0) E(cx - hw, cy + dy, hw * 2, end - dy, r, g, b, a);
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
static bool sprUnlit;           // true: draw every pixel unlit (indoors, cave, menus)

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
                    if (pal[p].emissive || sprUnlit) E(x + cx * scale, y + ry * scale, run * scale, scale, pal[p].r, pal[p].g, pal[p].b, 255);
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
//  World looks: the outside (town + Hall of Fame) takes on the theme of
//  the world you're in. Row 0 is Haven and matches the original colors.
// ===================================================================
enum { TREE_PINE, TREE_DEAD, TREE_SHROOM, TREE_CRYSTAL };
enum { WX_NONE, WX_EMBERS, WX_SNOW, WX_SPORES, WX_STARDUST };

typedef struct {
    u8 dayTop[3], dayBot[3], nightTop[3], nightBot[3], setTop[3], setBot[3];
    u8 cloud[3], cloudShade[3];
    u8 mtn[3], mtnShade[3], cap[3], hill[3], hillLit[3];
    u8 leaf[3], leafLit[3], trunk[3];
    u8 bushTop[3], bush[3], bushLit[3];
    u8 grass[3], grassTop[3], tuft1[3], tuft2[3];
    u8 soil1[3], soil2[3], soil3[3], soilEdge[3], pebble[3];
    u8 flower[4][3];
    u8 fly[3];              // fireflies / glowing motes at night
    u8 tree, weather;
    bool birds, glowFlowers;
} WorldLook;

#define NUM_WORLD_LOOKS 5
static const WorldLook WORLDS[NUM_WORLD_LOOKS] = {
    {   // Haven: green hills, pines, blue sky
        { 70, 135, 225 }, { 170, 220, 250 }, { 6, 8, 30 }, { 34, 38, 86 }, { 70, 60, 140 }, { 255, 145, 85 },
        { 250, 250, 255 }, { 205, 210, 228 },
        { 98, 108, 150 }, { 88, 98, 140 }, { 235, 240, 250 }, { 70, 130, 72 }, { 92, 160, 86 },
        { 36, 96, 52 }, { 52, 120, 64 }, { 90, 60, 36 },
        { 64, 140, 60 }, { 52, 124, 52 }, { 90, 170, 80 },
        { 84, 158, 66 }, { 112, 190, 84 }, { 70, 140, 58 }, { 96, 176, 76 },
        { 104, 74, 48 }, { 92, 64, 42 }, { 80, 56, 36 }, { 70, 112, 50 }, { 124, 96, 70 },
        { { 240, 90, 110 }, { 250, 220, 90 }, { 180, 120, 240 }, { 255, 255, 255 } },
        { 200, 255, 120 }, TREE_PINE, WX_NONE, true, false },
    {   // Crimson: blood-red sky, dead trees, ember-glowing peaks
        { 120, 36, 48 }, { 236, 128, 96 }, { 18, 3, 8 }, { 62, 12, 20 }, { 90, 18, 40 }, { 255, 90, 50 },
        { 200, 116, 116 }, { 150, 70, 80 },
        { 92, 40, 50 }, { 76, 30, 42 }, { 230, 90, 60 }, { 112, 30, 38 }, { 142, 44, 50 },
        { 170, 32, 44 }, { 210, 60, 64 }, { 58, 28, 30 },
        { 120, 28, 34 }, { 100, 20, 28 }, { 170, 50, 50 },
        { 136, 30, 40 }, { 176, 50, 56 }, { 116, 24, 32 }, { 168, 44, 50 },
        { 82, 40, 40 }, { 68, 32, 32 }, { 54, 26, 26 }, { 92, 26, 30 }, { 104, 56, 52 },
        { { 255, 80, 60 }, { 255, 150, 60 }, { 220, 40, 70 }, { 255, 200, 120 } },
        { 255, 120, 60 }, TREE_DEAD, WX_EMBERS, false, true },
    {   // Frost: pale sky, snowy pines, snow on the ground, aurora at night
        { 110, 160, 222 }, { 212, 236, 250 }, { 6, 14, 40 }, { 28, 50, 92 }, { 100, 90, 170 }, { 255, 182, 172 },
        { 245, 250, 255 }, { 200, 215, 235 },
        { 150, 170, 202 }, { 130, 150, 186 }, { 250, 252, 255 }, { 214, 228, 244 }, { 244, 250, 255 },
        { 40, 90, 84 }, { 236, 246, 255 }, { 84, 60, 44 },
        { 228, 238, 250 }, { 196, 212, 230 }, { 255, 255, 255 },
        { 232, 240, 250 }, { 255, 255, 255 }, { 196, 212, 234 }, { 218, 230, 248 },
        { 112, 122, 142 }, { 96, 104, 126 }, { 82, 90, 112 }, { 170, 186, 212 }, { 160, 200, 236 },
        { { 150, 220, 255 }, { 200, 240, 255 }, { 120, 180, 255 }, { 255, 255, 255 } },
        { 180, 230, 255 }, TREE_PINE, WX_SNOW, true, true },
    {   // Fungal: misty green sky, giant mushrooms, glowing spores
        { 64, 108, 92 }, { 190, 216, 140 }, { 8, 20, 18 }, { 28, 50, 38 }, { 90, 60, 110 }, { 240, 170, 90 },
        { 210, 230, 190 }, { 160, 190, 150 },
        { 82, 70, 102 }, { 70, 58, 90 }, { 170, 230, 90 }, { 72, 62, 94 }, { 98, 82, 122 },
        { 196, 66, 150 }, { 236, 112, 192 }, { 226, 214, 186 },
        { 84, 130, 64 }, { 70, 108, 54 }, { 130, 196, 84 },
        { 70, 140, 102 }, { 104, 192, 124 }, { 60, 120, 88 }, { 112, 202, 132 },
        { 82, 60, 82 }, { 68, 50, 68 }, { 56, 40, 56 }, { 56, 100, 72 }, { 112, 92, 112 },
        { { 120, 255, 140 }, { 255, 120, 200 }, { 120, 200, 255 }, { 255, 230, 120 } },
        { 150, 255, 120 }, TREE_SHROOM, WX_SPORES, false, true },
    {   // Celestial: deep purple space (celsky.c), gold-capped peaks, crystal spires, a ringed planet
        { 54, 28, 120 }, { 142, 84, 206 }, { 8, 3, 26 }, { 58, 22, 98 }, { 80, 30, 140 }, { 244, 112, 190 },
        { 255, 240, 255 }, { 220, 190, 240 },
        { 140, 120, 202 }, { 120, 100, 182 }, { 255, 230, 140 }, { 180, 160, 230 }, { 210, 196, 250 },
        { 140, 210, 255 }, { 240, 250, 255 }, { 120, 100, 160 },
        { 200, 170, 240 }, { 180, 150, 222 }, { 255, 230, 255 },
        { 226, 212, 250 }, { 255, 246, 255 }, { 200, 180, 240 }, { 255, 230, 160 },
        { 170, 150, 202 }, { 150, 130, 186 }, { 130, 110, 166 }, { 200, 180, 230 }, { 255, 230, 150 },
        { { 255, 230, 120 }, { 200, 240, 255 }, { 255, 180, 240 }, { 255, 255, 255 } },
        { 255, 240, 160 }, TREE_CRYSTAL, WX_STARDUST, false, true },
};
static const WorldLook* WL = &WORLDS[0];
static int worldIdx;            // 0 Haven, 1 Crimson, 2 Frost, 3 Fungal, 4 Celestial
enum { W_HAVEN, W_CRIMSON, W_FROST, W_FUNGAL, W_CELESTIAL };

void scenerySetWorld(int world) {
    if (world < 0) world = 0;
    if (world >= NUM_WORLD_LOOKS) world = NUM_WORLD_LOOKS - 1;
    WL = &WORLDS[world];
    worldIdx = world;
}

#define C3(c) (c)[0], (c)[1], (c)[2]

// ===================================================================
//  Sky
// ===================================================================
#define SKY_H 176

static void skyColor(float v, int* r, int* g, int* b) {   // v: 0 = top of sky, 1 = horizon
    int dr = lerpi(WL->dayTop[0], WL->dayBot[0], v),     dg = lerpi(WL->dayTop[1], WL->dayBot[1], v),     db = lerpi(WL->dayTop[2], WL->dayBot[2], v);
    int nr = lerpi(WL->nightTop[0], WL->nightBot[0], v), ng = lerpi(WL->nightTop[1], WL->nightBot[1], v), nb = lerpi(WL->nightTop[2], WL->nightBot[2], v);
    int sr = lerpi(WL->setTop[0], WL->setBot[0], v),     sg = lerpi(WL->setTop[1], WL->setBot[1], v),     sb = lerpi(WL->setTop[2], WL->setBot[2], v);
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
    if (worldIdx == W_CELESTIAL && a0 < 110) a0 = 110;      // the Celestial sky always shows stars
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
        if (worldIdx == W_FROST) {                   // icy halo ring around the sun
            for (int k = 0; k < 24; k++) {
                float a = k * 0.2618f;
                E(x + cosf(a) * 30 - 1, y + sinf(a) * 30 - 1, 3, 3, 230, 240, 255, 70);
            }
        }
        discE(x, y, 15, 255, lerpi(245, 190, gWarm), lerpi(170, 90, gWarm), 255);
        discE(x - 3, y - 3, 9, 255, 255, lerpi(225, 170, gWarm), 255);
    }

    // Moon: same path during the night
    float mt = t - half;
    if (mt < -90) mt += DAY_CYCLE_SECS;
    p = (mt + 90.0f) / span;
    if (p > 0.0f && p < 1.0f) {
        float x = -20 + p * 440, y = 172 - sinf((float)M_PI * p) * 100;
        static const u8 moonC[5][3] = { { 235, 238, 225 }, { 236, 96, 80 }, { 220, 236, 255 }, { 200, 250, 190 }, { 250, 230, 255 } };
        static const u8 glowC[5][3] = { { 190, 210, 255 }, { 255, 80, 60 }, { 170, 220, 255 }, { 140, 255, 140 }, { 230, 170, 255 } };
        const u8* mc = moonC[worldIdx];
        glow(x, y, worldIdx == W_CRIMSON ? 32 : 26, C3(glowC[worldIdx]), worldIdx == W_CRIMSON ? 110 : 70);
        discE(x, y, 11, C3(mc), 255);
        E(x - 5, y - 4, 4, 4, mc[0] * 85 / 100, mc[1] * 85 / 100, mc[2] * 85 / 100, 255);    // craters
        E(x + 2, y + 1, 5, 4, mc[0] * 87 / 100, mc[1] * 87 / 100, mc[2] * 87 / 100, 255);
        E(x - 2, y + 5, 3, 2, mc[0] * 85 / 100, mc[1] * 85 / 100, mc[2] * 85 / 100, 255);
    }
}

static void drawCloud(float x, float y, int s) {
    R(x + 6 * s, y, 10 * s, 3 * s, C3(WL->cloud));
    R(x + 2 * s, y + 3 * s, 20 * s, 3 * s, C3(WL->cloud));
    R(x, y + 6 * s, 26 * s, 3 * s, C3(WL->cloud));
    R(x + 2 * s, y + 9 * s, 22 * s, 2 * s, C3(WL->cloudShade));   // shaded underside
}

// Crimson: long smoky ash streaks, lit orange from below
static void drawAshCloud(float x, float y, int s) {
    static const int rows[4][2] = { { 10, 22 }, { 2, 40 }, { 0, 48 }, { 6, 34 } };
    for (int r = 0; r < 4; r++)
        R(x + rows[r][0] * s, y + r * 3 * s, rows[r][1] * s, 3 * s, r == 0 ? 96 : 72, r == 0 ? 60 : 42, r == 0 ? 62 : 46);
    E(x + 8 * s, y + 12 * s, 28 * s, 2, 255, 110, 50, 70);           // ember glow underneath
    E(x + 14 * s, y + 3 * s, 3 * s, 1, 255, 140, 60, 120);
}

// Frost: heavy, flat-bottomed snow clouds
static void drawSnowCloud(float x, float y, int s) {
    static const int rows[5][2] = { { 12, 14 }, { 6, 26 }, { 2, 38 }, { 0, 44 }, { 0, 44 } };
    for (int r = 0; r < 5; r++)
        R(x + rows[r][0] * s, y + r * 3 * s, rows[r][1] * s, 3 * s, r < 3 ? 232 : 206, r < 3 ? 238 : 214, r < 3 ? 248 : 230);
    R(x + 18 * s, y, 8 * s, 3 * s, 246, 250, 255);
    for (int i = 0; i < 6; i++) R(x + (4 + i * 7) * s, y + 15 * s + (i % 2) * 2, 1, 2, 240, 246, 255);   // flurries below
}

// Fungal: round puffs of spores with glowing specks inside
static void drawSporeCloud(float x, float y, int s, int frame, int seed) {
    static const int puffs[3][3] = { { 6, 6, 6 }, { 16, 4, 8 }, { 27, 7, 6 } };
    for (int k = 0; k < 3; k++) {
        float cx = x + puffs[k][0] * s, cy = y + puffs[k][1] * s;
        int rad = puffs[k][2] * s;
        for (int dy = -rad; dy < rad; dy += 2) {
            int hw = (int)sqrtf((float)(rad * rad) - (dy + 1.0f) * (dy + 1.0f)) & ~1;
            if (hw > 0) R(cx - hw, cy + dy, hw * 2, 2, dy < 0 ? 196 : 160, dy < 0 ? 210 : 176, dy < 0 ? 176 : 150);
        }
    }
    for (int i = 0; i < 6; i++) {
        u32 h = hash32(seed * 13 + i);
        int a = (int)((90 + 160 * night()) * (0.6f + 0.4f * sinf(frame * 0.08f + i)));
        E(x + 2 * s + h % (30 * s), y + 2 * s + (h >> 8) % (10 * s), 2, 2, i % 2 ? 150 : 255, 255, i % 2 ? 120 : 200, a);
    }
}

// Celestial: soft nebula wisps across the whole sky instead of clouds
static void drawNebula(int frame) {
    static const u8 cols[3][3] = { { 255, 120, 220 }, { 120, 170, 255 }, { 190, 130, 255 } };
    float boost = 0.5f + 0.5f * night();
    for (int band = 0; band < 3; band++) {
        float baseY = 22 + band * 30;
        for (int x = 0; x < 400; x += 4) {
            float y = baseY + 10 * sinf(x * 0.012f + band * 2.0f + frame * 0.002f) + 5 * sinf(x * 0.037f + band);
            float th = 8 + 6 * sinf(x * 0.02f + band * 1.3f);
            int a = (int)((22 + 10 * sinf(x * 0.05f + band)) * boost);
            E(x, y, 4, th, C3(cols[band]), a);
            E(x, y + th * 0.3f, 4, th * 0.4f, C3(cols[band]), a);
        }
    }
}

static void drawClouds(int frame) {
    static const float base[5] = { 10, 120, 230, 330, 430 };
    static const float cy[5]   = { 30, 62, 20, 50, 76 };
    if (worldIdx == W_CELESTIAL) { drawNebula(frame); return; }
    for (int i = 0; i < 5; i++) {
        float x = fmodf(base[i] + frame * (0.08f + i * 0.025f), 520.0f) - 60.0f;
        int sc = (i % 2) ? 1 : 2;
        switch (worldIdx) {
        case W_CRIMSON: drawAshCloud(x, cy[i], sc); break;
        case W_FROST:   drawSnowCloud(x, cy[i] + 4, sc); break;
        case W_FUNGAL:  drawSporeCloud(x, cy[i], sc, frame, i); break;
        default:        drawCloud(x, cy[i], sc); break;
        }
    }
}

// Crimson: bats, fluttering in loops (day and night)
static void drawBat(float x, float y, int frame, int i) {
        bool up = ((frame / 5) + i) % 2;
        R(x + 2, y, 3, 3, 30, 14, 20);                     // body
        R(x + 2, y - 1, 1, 1, 30, 14, 20);  R(x + 4, y - 1, 1, 1, 30, 14, 20);   // ears
        if (up) { R(x - 3, y - 2, 5, 2, 40, 18, 26); R(x + 5, y - 2, 5, 2, 40, 18, 26); }
        else    { R(x - 3, y + 1, 5, 2, 40, 18, 26); R(x + 5, y + 1, 5, 2, 40, 18, 26); R(x - 4, y + 3, 2, 1, 40, 18, 26); R(x + 9, y + 3, 2, 1, 40, 18, 26); }
        if (night() > 0.4f) { E(x + 2, y + 1, 1, 1, 255, 60, 40, 255); E(x + 4, y + 1, 1, 1, 255, 60, 40, 255); }   // red eyes
}
static void drawBats(int frame) {
    for (int i = 0; i < 5; i++) {
        float x = fmodf(frame * (0.7f + i * 0.08f) + i * 90.0f, 520.0f) - 60.0f;
        float y = 50 + i * 12 + 10.0f * sinf(frame * 0.07f + i * 1.7f);
        drawBat(x, y, frame, i);
    }
}

// Frost: a V of snow geese (day)
static void drawGeeseAt(float lx, float ly, int frame) {
    for (int i = 0; i < 7; i++) {
        int k = (i + 1) / 2, side = i % 2 ? 1 : -1;
        float x = lx - k * 10, y = ly + side * k * 5;
        bool up = ((frame / 9) + i) % 2;
        R(x, y, 5, 2, 245, 248, 255);
        R(x + 5, y, 2, 1, 240, 160, 60);                  // beak
        if (up) { R(x + 1, y - 2, 3, 2, 235, 240, 250); R(x + 1, y - 3, 1, 1, 60, 60, 70); }
        else    { R(x + 1, y + 2, 3, 2, 235, 240, 250); R(x + 1, y + 4, 1, 1, 60, 60, 70); }
    }
}
static void drawGeese(int frame) {
    if (gLight < 0.5f) return;
    drawGeeseAt(fmodf(frame * 0.45f, 600.0f) - 100.0f, 46 + 3.0f * sinf(frame * 0.02f), frame);
}

// Fungal: floating spore jellies drifting slowly, glowing at night
static void drawJelly(float x, float y, int frame, int i) {
    static const u8 jc[3][3] = { { 220, 120, 230 }, { 120, 230, 200 }, { 250, 200, 110 } };
    {
        const u8* c = jc[i % 3];
        float n = night();
        glow(x + 6, y + 3, 12, C3(c), (int)(40 + 80 * n));
        E(x + 3, y - 3, 6, 2, C3(c), 230);
        E(x, y - 1, 12, 3, C3(c), 230);
        E(x, y + 2, 12, 2, c[0] * 3 / 4, c[1] * 3 / 4, c[2] * 3 / 4, 230);
        E(x + 3, y - 1, 2, 1, 255, 255, 255, 200);
        for (int t = 0; t < 4; t++) {                    // wavy tendrils
            float tx = x + 1 + t * 3;
            for (int k = 0; k < 4; k++)
                E(tx + sinf(frame * 0.08f + t + k * 0.8f), y + 4 + k * 2, 1, 2, C3(c), 200 - k * 40);
        }
    }
}
static void drawSporeJellies(int frame) {
    for (int i = 0; i < 3; i++)
        drawJelly(fmodf(frame * (0.12f + i * 0.04f) + i * 150.0f, 480.0f) - 40.0f,
                  46 + i * 22 + 6.0f * sinf(frame * 0.025f + i * 2.0f), frame, i);
}

static void drawComet(float x, float y, int fade);
// Celestial: comets streaking across, day and night
static void drawComets(int frame) {
    for (int c = 0; c < 2; c++) {
        int period = 700 + c * 260, p = (frame + c * 333) % period;
        if (p > 300) continue;
        int k = (frame + c * 333) / period;
        float x = 430 - p * 1.6f, y = 18 + hash32(k * 7 + c) % 50 + p * 0.25f;
        int fade = p < 30 ? p * 8 : p > 270 ? (300 - p) * 8 : 255;
        if (fade > 255) fade = 255;
        drawComet(x, y, fade);
    }
}
static void drawComet(float x, float y, int fade) {
    {
        for (int j = 0; j < 22; j++)
            E(x + j * 3, y - j * 0.5f, 3, j < 6 ? 3 : 2, 255, lerpi(250, 140, j / 22.0f), lerpi(220, 255, j / 22.0f), fade * (22 - j) / 22);
        glow(x + 1, y + 1, 7, 220, 240, 255, fade / 2);
        E(x - 1, y - 1, 4, 4, 255, 255, 255, fade);
    }
}

static void drawBird(float x, float y, int frame, int i);
static void drawBirds(int frame) {
    switch (worldIdx) {
    case W_CRIMSON:   drawBats(frame); return;
    case W_FROST:     drawGeese(frame); return;
    case W_FUNGAL:    drawSporeJellies(frame); return;
    case W_CELESTIAL: drawComets(frame); return;
    default: break;
    }
    if (gLight < 0.5f || !WL->birds) return;
    for (int i = 0; i < 3; i++)
        drawBird(fmodf(frame * 0.55f + i * 37.0f, 560.0f) - 80.0f, 52 + i * 9 + 4.0f * sinf(frame * 0.03f + i), frame, i);
}
static void drawBird(float x, float y, int frame, int i) {
    {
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
        R(x, top, 4, SKY_H - top + 4, C3(WL->mtn));
        R(x, top + 6, 2, SKY_H - top, C3(WL->mtnShade));            // shading streaks
        if (h > 56) {                                               // snowcaps (or glowing peaks)
            int ch = 3 + (int)(h - 56) / 3;
            if (WL->weather == WX_EMBERS || WL->weather == WX_STARDUST) E(x, top, 4, ch, C3(WL->cap), 255);
            else R(x, top, 4, ch, C3(WL->cap));
        }
    }
    // nearer green hills
    for (int x = 0; x < 400; x += 4) {
        float top = 160 - (14 + 8 * sinf(x * 0.021f + 2.0f) + 5 * sinf(x * 0.052f));
        R(x, top, 4, SKY_H - top + 20, C3(WL->hill));
        if ((x / 4) % 3 == 0) R(x, top, 4, 2, C3(WL->hillLit));
    }
}

static void drawPine(float x, float baseY, int h) {
    R(x - 1, baseY - 5, 3, 5, C3(WL->trunk));
    int tiers = 3, th = (h - 4) / tiers;
    for (int t = 0; t < tiers; t++) {
        float ty = baseY - 4 - (t + 1) * th;
        int w = (h > 40 ? h * 2 / 5 : 14) - t * (h > 40 ? h / 9 : 4);   // big pines are wider
        for (int row = 0; row < th + 2; row += 2) {
            int rw = w * (row + 2) / (th + 2);
            if (rw < 2) rw = 2;
            R(x - rw / 2, ty + row, rw, 2, C3(WL->leaf));
            R(x - rw / 2, ty + row, rw / 3 + 1, 2, C3(WL->leafLit));   // lit side (snowy in Frost)
        }
    }
}

// Crimson: a bare twisted tree with a few red leaf clumps
static void drawDeadTree(float x, float baseY, int h, int seed) {
    R(x - 1, baseY - h, 3, h, C3(WL->trunk));
    int dir = (seed & 1) ? 1 : -1;
    for (int b = 0; b < 3; b++) {
        float by = baseY - h + 4 + b * (h / 4);
        int len = 6 - b;
        for (int k = 0; k < len; k++) R(x + dir * (2 + k), by - k, 2, 2, C3(WL->trunk));
        R(x + dir * (len + 1) - 2, by - len - 2, 5, 3, C3(WL->leaf));
        R(x + dir * (len + 1) - 1, by - len - 2, 2, 1, C3(WL->leafLit));
        dir = -dir;
    }
    R(x - 3, baseY - h - 2, 7, 3, C3(WL->leaf));
}

// Fungal: a giant mushroom with a spotted cap that glows a little at night
static void drawShroom(float x, float baseY, int h, int seed) {
    const ShroomCap* sc = &SHROOM_CAP[(seed / 2) % SHROOM_CAPS];     // (only even seeds are drawn)
    R(x - 1, baseY - h + 6, 4, h - 6, C3(WL->trunk));
    R(x + 2, baseY - h + 6, 1, h - 6, 190, 178, 150);
    static const int widths[5] = { 8, 14, 18, 20, 20 };
    for (int r = 0; r < 5; r++) R(x + 1 - widths[r] / 2, baseY - h - 4 + r * 2, widths[r], 2, C3(sc->cap));
    R(x + 1 - 9, baseY - h + 6, 18, 1, C3(sc->gill));                 // shadow under the cap
    R(x - 4, baseY - h - 2, 3, 2, C3(sc->lit));
    R(x + 3, baseY - h, 2, 2, 250, 240, 230);                        // spots
    R(x - 6, baseY - h + 2, 2, 2, 250, 240, 230);
    R(x + 6, baseY - h + 3, 2, 1, 250, 240, 230);
    float n = night();
    if (n > 0.3f) glow(x + 1, baseY - h + 1, 12, C3(sc->lit), (int)(70 * n + (seed % 3) * 10));
}

// Celestial: a tall crystal spire
static void drawSpire(float x, float baseY, int h, int seed) {
    for (int r = 0; r < h; r += 2) {
        int w = 2 + 6 * r / h;
        R(x - w / 2, baseY - h + r, w, 2, C3(WL->leaf));
        R(x - w / 2, baseY - h + r, 1 + w / 3, 2, C3(WL->leafLit));
    }
    int tw = 110 + (int)(100 * sinf(0.7f * seed + clockSecs * 2.0f));
    E(x - 1, baseY - h - 2, 2, 2, 255, 255, 255, tw);
}

// Big props that tower over the buildings, so each world is easy to tell apart
static void drawBigDeadTree(float x, float baseY, int h, int seed) {
    R(x - 2, baseY - h, 5, h, C3(WL->trunk));
    R(x - 4, baseY - 4, 9, 4, C3(WL->trunk));                     // roots
    int dir = (seed & 1) ? 1 : -1;
    for (int b = 0; b < 4; b++) {
        float by = baseY - h + 6 + b * (h / 6);
        int len = 12 - b * 2;
        for (int k = 0; k < len; k++) R(x + dir * (2 + k), by - k * 0.7f, 3, 3, C3(WL->trunk));
        float lx = x + dir * (len + 2), ly = by - len * 0.7f - 3;
        R(lx - 5, ly, 10, 4, C3(WL->leaf));
        R(lx - 3, ly - 2, 6, 2, C3(WL->leaf));
        R(lx - 3, ly, 3, 1, C3(WL->leafLit));
        dir = -dir;
    }
    R(x - 6, baseY - h - 4, 12, 5, C3(WL->leaf));
    R(x - 4, baseY - h - 4, 4, 1, C3(WL->leafLit));
}

static void drawBigShroom(float x, float baseY, int h, int seed) {
    const ShroomCap* sc = &SHROOM_CAP[seed % SHROOM_CAPS];
    R(x - 3, baseY - h + 10, 7, h - 10, C3(WL->trunk));
    R(x + 2, baseY - h + 10, 2, h - 10, 190, 178, 150);
    R(x - 5, baseY - 3, 11, 3, C3(WL->trunk));
    static const int widths[7] = { 12, 22, 28, 32, 34, 34, 30 };
    for (int r = 0; r < 7; r++) R(x - widths[r] / 2, baseY - h - 4 + r * 2, widths[r], 2, C3(sc->cap));
    R(x - 15, baseY - h + 10, 30, 2, C3(sc->gill));              // gills under the cap
    R(x - 8, baseY - h - 2, 5, 2, C3(sc->lit));
    static const int spots[5][2] = { { -10, 2 }, { -2, -2 }, { 6, 1 }, { 11, 5 }, { -5, 6 } };
    for (int i = 0; i < 5; i++) R(x + spots[i][0], baseY - h + spots[i][1], 3, 2, 250, 240, 230);
    float n = night();
    if (n > 0.2f) glow(x, baseY - h + 3, 24, C3(sc->lit), (int)(80 * n) + (seed % 3) * 8);
}

static void drawBigSpire(float x, float baseY, int h, int seed) {
    for (int r = 0; r < h; r += 2) {
        int w = 2 + 12 * r / h;
        R(x - w / 2, baseY - h + r, w, 2, C3(WL->leaf));
        R(x - w / 2, baseY - h + r, 1 + w / 3, 2, C3(WL->leafLit));
    }
    // a smaller shard leaning on it
    for (int r = 0; r < h / 2; r += 2) {
        int w = 1 + 6 * r / (h / 2);
        R(x + 6 - w / 2 + r / 6, baseY - h / 2 + r, w, 2, C3(WL->leaf));
    }
    int tw = 120 + (int)(110 * sinf(seed + clockSecs * 1.5f));
    glow(x, baseY - h, 8, 255, 255, 255, tw / 3);
    E(x - 1, baseY - h - 3, 2, 4, 255, 255, 255, tw);
    E(x - 2, baseY - h - 2, 4, 2, 255, 255, 255, tw);
}

static void drawWorldProps(float baseY) {
    if (WL->tree == TREE_PINE && WL->weather == WX_NONE) return;     // Haven keeps its look
    static const float px[5] = { 6, 90, 176, 262, 338 };
    for (int i = 0; i < 5; i++) {
        int h = 70 + (int)(hash32(i + 1234) % 18);
        switch (WL->tree) {
        case TREE_DEAD:    drawBigDeadTree(px[i], baseY, h, i); break;
        case TREE_SHROOM:  drawBigShroom(px[i], baseY, h - 6, i); break;
        case TREE_CRYSTAL: drawBigSpire(px[i], baseY, h, i); break;
        default:           drawPine(px[i], baseY, h); break;     // Frost: tall snowy pines
        }
    }
}

static void drawTree(float x, float baseY, int h, int seed) {
    switch (WL->tree) {
    case TREE_DEAD:    drawDeadTree(x, baseY, h, seed); break;
    case TREE_SHROOM:  if (seed % 2 == 0) drawShroom(x, baseY, h, seed); break;   // fewer, bigger
    case TREE_CRYSTAL: drawSpire(x, baseY, h, seed); break;
    default:           drawPine(x, baseY, h); break;
    }
}

static void drawBush(float x, float y, int w) {
    R(x + 2, y, w - 4, 2, C3(WL->bushTop));
    R(x, y + 2, w, 6, C3(WL->bush));
    R(x + 3, y + 3, 2, 2, C3(WL->bushLit));
    R(x + w - 6, y + 4, 2, 2, C3(WL->bushLit));
}

static void drawGround(void) {
    // treeline in the distance
    for (int i = 0; i < 26; i++) {
        u32 h = hash32(i + 40);
        float x = i * 16 + h % 10;
        drawTree(x, 184 - h % 6, 20 + h % 14, i);
    }
    for (int i = 0; i < 18; i++) drawBush(i * 24 - 6 + hash32(i) % 8, 181, 18 + hash32(i + 7) % 8);

    // grass
    R(0, 188, 400, 8, C3(WL->grass));
    R(0, 188, 400, 2, C3(WL->grassTop));
    for (int i = 0; i < 70; i++) {
        u32 h = hash32(i * 3 + 11);
        float x = h % 400;
        R(x, 186, 1, 2, C3(WL->tuft1));
        R(x + 2, 185, 1, 3, C3(WL->tuft2));
    }
    // soil layers
    R(0, 196, 400, 44, C3(WL->soil1));
    R(0, 196, 400, 2, C3(WL->soilEdge));
    R(0, 214, 400, 26, C3(WL->soil2));
    R(0, 230, 400, 10, C3(WL->soil3));
    for (int i = 0; i < 40; i++) {
        u32 h = hash32(i * 5 + 77);
        R(h % 400, 200 + (h >> 10) % 38, 3 + h % 3, 2, C3(WL->pebble));
    }
}

static void drawFlowers(int frame) {
    bool glowing = WL->glowFlowers && night() > 0.3f;
    for (int i = 0; i < 30; i++) {
        u32 h = hash32(i * 13 + 5);
        float x = h % 400;
        int sway = ((frame / 30 + i) % 4 == 0) ? 1 : 0;
        const u8* c = WL->flower[i % 4];
        R(x, 186, 1, 3, C3(WL->tuft1));
        if (glowing) {
            E(x - 2 + sway, 183, 5, 4, c[0], c[1], c[2], (int)(70 * night()));
            E(x - 1 + sway, 184, 3, 2, c[0], c[1], c[2], 255);
        } else {
            R(x - 1 + sway, 184, 3, 2, c[0], c[1], c[2]);
        }
    }
}

// Things in the sky that only some worlds have
// Crimson: a volcano smoking in the distance
static void drawVolcanoAt(float cx, float top, int frame) {
    for (int r = 0; r < 50; r += 2) {
        int hw = 6 + r * 11 / 10;
        R(cx - hw, top + r, hw * 2, 2, 70, 30, 34);
        R(cx - hw, top + r, hw / 2, 2, 90, 40, 42);
    }
    int pulse = 180 + (int)(70 * sinf(frame * 0.06f));
    E(cx - 6, top - 2, 12, 4, 255, 120, 40, pulse);
    glow(cx, top, 18, 255, 100, 40, 90);
    for (int i = 0; i < 3; i++) {                        // lava streams down the side
        float lx = cx - 6 + i * 6;
        int len = 10 + i * 6 + (int)(3 * sinf(frame * 0.05f + i));
        for (int k = 0; k < len; k += 2) E(lx + (i - 1) * k * 0.4f, top + 2 + k, 2, 2, 255, 90 + k * 3, 30, pulse);
    }
    for (int i = 0; i < 6; i++) {                        // smoke plume drifting right
        float t = fmodf(frame * 0.25f + i * 18.0f, 108.0f);
        float sx = cx - 6 + t * 0.6f + 4 * sinf(t * 0.08f + i), sy = top - 6 - t * 0.5f;
        int sz = 6 + (int)(t / 10);
        R(sx, sy, sz, sz * 2 / 3, 64, 46, 50);
    }
}
static void drawVolcano(int frame) { drawVolcanoAt(64, 64, frame); }
static void drawPlanetAt(float px, float py) {     // Celestial: the ringed planet
    glow(px, py, 26, 255, 210, 240, 50);
    discE(px, py, 13, 236, 180, 220, 255);
    E(px - 13, py - 4, 26, 3, 210, 150, 200, 255);   // bands
    E(px - 11, py + 4, 22, 2, 250, 210, 236, 255);
    E(px - 24, py, 48, 2, 255, 236, 180, 220);       // ring
    E(px - 20, py - 2, 8, 2, 255, 236, 180, 200);
    E(px + 12, py + 2, 8, 2, 255, 236, 180, 200);
}

// Celestial: floating islands with light pouring off them
static void drawFloatIsland(float x, float y, int w, int frame, int seed) {
    float bob = 2.0f * sinf(frame * 0.03f + seed);
    y += bob;
    R(x, y, w, 3, 226, 212, 250);                         // grass top
    R(x, y, w, 1, 255, 246, 255);
    for (int r = 0; r < w / 3; r += 2) {                  // rocky underside
        int rw = w - r * 3;
        if (rw < 2) break;
        R(x + r * 1.5f, y + 3 + r, rw, 2, 116, 92, 168);
        R(x + r * 1.5f, y + 3 + r, rw / 3, 2, 170, 150, 210);
    }
    for (int k = 0; k < 2; k++) {                         // crystals on top
        float cx = x + 6 + k * (w - 14);
        R(cx, y - 6, 3, 6, 150, 220, 255);
        R(cx, y - 6, 1, 6, 240, 250, 255);
    }
    int a = 70 + (int)(40 * sinf(frame * 0.07f + seed));
    E(x + w / 2, y + 3 + w / 6, 2, 30, 255, 240, 200, a);    // light falling off it
    E(x + w / 2 - 1, y + 3 + w / 6 + 30, 4, 2, 255, 240, 200, a / 2);
}

static void drawSkyExtras(int frame) {
    float n = night();
    if (worldIdx == W_CRIMSON) drawVolcano(frame);
    if (worldIdx == W_CELESTIAL) {
        drawFloatIsland(60, 62, 48, frame, 1);
        drawFloatIsland(246, 40, 32, frame, 2);
    }
    if (WL->weather == WX_SNOW && n > 0.3f) {            // Frost: aurora ribbons at night
        int a0 = (int)(90 * (n - 0.3f) / 0.7f);
        for (int x = 0; x < 400; x += 4) {
            float y = 34 + 14 * sinf(x * 0.018f + frame * 0.012f) + 6 * sinf(x * 0.05f - frame * 0.02f);
            int a = a0 * (150 + (int)(100 * sinf(x * 0.03f + frame * 0.03f))) / 255;
            E(x, y, 4, 22, 80, 255, 170, a);
            E(x, y + 22, 4, 14, 120, 140, 255, a / 2);
        }
    }
    if (WL->weather == WX_STARDUST) drawPlanetAt(340, 74);   // Celestial: a ringed planet, always up
    if (WL->weather == WX_EMBERS) {                      // Crimson: a red haze along the horizon
        E(0, 120, 400, 56, 255, 60, 40, 30 + (int)(12 * sinf(frame * 0.03f)));
    }
}

// Falling / floating particles in front of everything
static void drawWeather(int frame) {
    switch (WL->weather) {
    case WX_SNOW:
        for (int i = 0; i < 40; i++) {
            u32 h = hash32(i * 19 + 3);
            float sp = 0.25f + (h % 5) * 0.08f;
            float y = fmodf((h >> 8) % 240 + frame * sp, 250.0f) - 6;
            float x = fmodf(h % 400 + 10.0f * sinf(frame * 0.02f + i) + frame * 0.1f, 400.0f);
            int sz = (i % 3 == 0) ? 2 : 1;
            E(x, y, sz, sz, 255, 255, 255, 230);
        }
        break;
    case WX_EMBERS:
        for (int i = 0; i < 22; i++) {
            u32 h = hash32(i * 23 + 9);
            float p = fmodf((h >> 6) % 200 + frame * (0.3f + (h % 4) * 0.1f), 200.0f);
            float x = fmodf(h % 400 + 8.0f * sinf(frame * 0.03f + i), 400.0f);
            int a = (int)(255 * (1 - p / 200));
            E(x, 196 - p, 2, 2, 255, 120 + (h % 80), 40, a);
        }
        for (int i = 0; i < 14; i++) {      // drifting ash
            u32 h = hash32(i * 41 + 2);
            float y = fmodf((h >> 8) % 240 + frame * 0.2f, 240.0f);
            float x = fmodf(h % 400 - frame * 0.15f + 400.0f * 4, 400.0f);
            E(x, y, 2, 1, 70, 60, 64, 160);
        }
        break;
    case WX_SPORES:
        for (int i = 0; i < 24; i++) {
            u32 h = hash32(i * 29 + 5);
            float p = fmodf((h >> 6) % 220 + frame * 0.18f, 220.0f);
            float x = fmodf(h % 400 + 14.0f * sinf(frame * 0.015f + i * 1.3f), 400.0f);
            int tw = 140 + (int)(100 * sinf(frame * 0.07f + i));
            int a = tw * (40 + (int)(215 * night())) / 255;
            E(x - 1, 196 - p - 1, 4, 4, C3(WL->fly), a / 4);
            E(x, 196 - p, 2, 2, C3(WL->fly), a);
        }
        break;
    case WX_STARDUST:
        for (int i = 0; i < 20; i++) {
            u32 h = hash32(i * 37 + 1);
            float y = fmodf((h >> 8) % 240 + frame * 0.15f, 240.0f);
            float x = fmodf(h % 400 + 6.0f * sinf(frame * 0.02f + i), 400.0f);
            int p = (frame + i * 17) % 90;
            int a = p < 45 ? p * 5 : (90 - p) * 5;
            E(x, y, 1, 1, 255, 245, 200, a);
            if (i % 4 == 0) { E(x - 1, y, 3, 1, 255, 245, 200, a / 2); E(x, y - 1, 1, 3, 255, 245, 200, a / 2); }
        }
        break;
    }
}

void drawOutsideBack(int frame) {
    drawSky();
    drawStars(frame);
    drawSkyExtras(frame);
    drawSunMoon();
    drawClouds(frame);
    drawBirds(frame);
    drawMountains();
    drawGround();
    drawWorldProps(189);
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
    drawOutsideParticles(frame);
}

void drawOutsideParticles(int frame) {
    drawWeather(frame);

    float n = night();
    if (n > 0.3f) {
        int a0 = (int)(255 * (n - 0.3f) / 0.7f);
        for (int i = 0; i < 14; i++) {
            u32 h = hash32(i + 500);
            float x = fmodf(h % 400 + 20.0f * sinf(frame * 0.011f + i), 400.0f);
            float y = 150 + (h >> 8) % 34 + 6.0f * sinf(frame * 0.023f + i * 2.1f);
            int a = a0 * (128 + (int)(127 * sinf(frame * 0.09f + i * 3.3f))) / 255;
            E(x - 1, y - 1, 4, 4, C3(WL->fly), a / 4);
            E(x, y, 2, 2, C3(WL->fly), a);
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

// The Shop: a two-storey timber-framed outfitter with a big display
// window full of pickaxes, a blue awning and a hanging gold pick sign.
// Each world's Shop wears its own colors (chase, Dec 12): Haven's timber shop, the Ember Forge's
// soot and iron, Frostbite Outfitters under snow, Spore & Sprout's mushroom-cap roof, the
// Starfall Emporium's midnight slate and gold.
typedef struct {
    u8 found[3], foundLine[3], foundTop[3];
    u8 plank[3], plankLine[3], plaster[3], timber[3], brace[3];
    u8 roofA[3], roofB[3], roofDot[3], eave[3], ridge[3];
    u8 awnA[3], awnB[3], door[3], doorFrame[3], winLit[3];
} ShopPal;
static const ShopPal SHOP_PAL[5] = {
    { {128,122,116},{100,96,92},{156,150,142}, {150,102,62},{126,84,50}, {226,214,190},{96,64,40},{110,74,46},
      {52,60,98},{62,70,110},{38,44,72},{40,46,76},{180,150,80}, {60,96,180},{236,232,220}, {120,76,44},{96,64,40},{255,214,120} },
    { {66,58,60},{46,40,42},{92,82,84}, {92,58,44},{70,44,34}, {150,120,112},{44,38,42},{56,48,52},
      {124,40,34},{146,52,40},{80,24,22},{70,26,24},{255,150,60}, {40,34,38},{196,60,40}, {84,52,40},{44,38,42},{255,150,70} },
    { {150,160,176},{120,130,148},{232,240,250}, {138,112,92},{112,90,74}, {232,236,244},{110,86,70},{124,98,80},
      {236,242,252},{214,226,244},{170,190,220},{190,206,232},{200,230,255}, {80,140,200},{240,246,255}, {120,92,72},{110,86,70},{255,220,150} },
    { {96,86,74},{72,64,56},{124,140,80}, {120,92,70},{96,72,54}, {214,206,170},{88,66,52},{100,76,58},
      {184,56,62},{206,70,74},{140,38,46},{120,36,44},{240,230,200}, {96,150,70},{236,224,184}, {110,80,56},{88,66,52},{170,255,190} },
    { {200,196,216},{160,156,184},{236,234,246}, {70,62,112},{54,48,92}, {222,218,240},{44,46,96},{58,60,112},
      {40,38,92},{52,48,112},{28,26,64},{30,28,70},{240,200,96}, {40,44,110},{236,198,96}, {60,56,110},{44,46,96},{210,220,255} },
};
void drawShopHouse(float x0) {
    float n = night();
    const ShopPal* P = &SHOP_PAL[worldIdx < 0 || worldIdx > 4 ? 0 : worldIdx];
    // stone foundation
    R(x0, 182, 70, 8, C3(P->found));
    for (int c = 0; c < 6; c++) R(x0 + c * 12 + 11, 182, 1, 8, C3(P->foundLine));
    R(x0, 182, 70, 1, C3(P->foundTop));
    // ground floor: planks
    R(x0 + 1, 148, 68, 34, C3(P->plank));
    for (int i = 0; i < 6; i++) R(x0 + 1, 153 + i * 5, 68, 1, C3(P->plankLine));
    // upper floor: plaster with timber frame
    R(x0 + 3, 126, 64, 22, C3(P->plaster));
    R(x0 + 3, 126, 64, 2, C3(P->timber));
    R(x0 + 3, 146, 64, 3, C3(P->timber));
    static const int posts[4] = { 3, 24, 44, 64 };
    for (int i = 0; i < 4; i++) R(x0 + posts[i], 126, 3, 22, C3(P->timber));
    for (int k = 0; k < 9; k++) {            // cross braces in the two outer bays
        R(x0 + 6 + k * 2, 128 + k * 2, 2, 2, C3(P->brace));
        R(x0 + 47 + k * 2, 144 - k * 2, 2, 2, C3(P->brace));
    }
    window(x0 + 30, 131, 10, 10, C3(P->winLit));
    R(x0 + 28, 142, 14, 3, C3(P->timber));                   // flower box
    if (worldIdx == W_HAVEN) { R(x0 + 29, 140, 2, 2, 240, 90, 110);  R(x0 + 33, 140, 2, 2, 250, 220, 90);  R(x0 + 37, 140, 2, 2, 240, 90, 110); }
    // roof: stepped, with a ridge cap
    for (int i = 0; i < 4; i++) {
        int w = 80 - i * 16;
        R(x0 + 35 - w / 2, 122 - i * 3, w, 4, C3(i % 2 ? P->roofB : P->roofA));
        for (int t = 0; t < w; t += 6) R(x0 + 35 - w / 2 + t, 125 - i * 3, 1, 1, C3(P->roofDot));
    }
    R(x0 - 5, 124, 80, 3, C3(P->eave));
    R(x0 + 23, 113, 24, 2, C3(P->ridge));
    // display window with the goods inside
    R(x0 + 4, 155, 30, 22, C3(P->timber));
    if (n > 0.2f) E(x0 + 6, 157, 26, 18, lerpi(150, P->winLit[0], n), lerpi(190, P->winLit[1], n), lerpi(215, P->winLit[2], n), 255);
    else          R(x0 + 6, 157, 26, 18, 150, 190, 215);
    R(x0 + 6, 172, 26, 3, C3(P->doorFrame));                 // shelf
    static const u8 heads[5][3][3] = {
        { { 190, 196, 210 }, { 240, 200, 70 }, { 110, 220, 235 } },
        { { 200, 80, 60 }, { 120, 110, 130 }, { 255, 160, 60 } },
        { { 150, 220, 255 }, { 200, 230, 255 }, { 110, 170, 230 } },
        { { 120, 200, 90 }, { 200, 120, 220 }, { 240, 210, 80 } },
        { { 120, 230, 255 }, { 200, 160, 255 }, { 250, 220, 120 } },
    };
    for (int i = 0; i < 3; i++) {
        float px = x0 + 9 + i * 8;
        const u8* hc = heads[worldIdx < 0 || worldIdx > 4 ? 0 : worldIdx][i];
        R(px, 160, 6, 2, C3(hc));
        R(px, 162, 1, 1, C3(hc));
        R(px + 5, 162, 1, 1, C3(hc));
        R(px + 2, 162, 2, 10, 140, 94, 54);
    }
    R(x0 + 19, 157, 1, 18, C3(P->timber));                   // window frame bar
    if (n > 0.2f) E(x0 + 2, 177, 34, 4, C3(P->winLit), (int)(60 * n));
    // striped awning over the window
    for (int i = 0; i < 6; i++) {
        bool a = i % 2 == 0;
        R(x0 + 2 + i * 6, 149, 6, 6, C3(a ? P->awnA : P->awnB));
        R(x0 + 3 + i * 6, 155, 4, 2, C3(a ? P->awnA : P->awnB));
    }
    // door with a little lamp
    R(x0 + 42, 155, 20, 27, C3(P->doorFrame));
    R(x0 + 44, 157, 16, 25, C3(P->door));
    R(x0 + 44, 166, 16, 1, C3(P->doorFrame));
    R(x0 + 51, 157, 1, 25, C3(P->doorFrame));
    R(x0 + 56, 170, 2, 2, 240, 200, 80);
    R(x0 + 47, 159, 10, 5, 236, 226, 200);                   // OPEN sign
    R(x0 + 48, 161, 8, 1, 60, 140, 70);
    if (n > 0.2f) { glow(x0 + 64, 153, 9, C3(P->winLit), (int)(90 * n)); E(x0 + 63, 152, 3, 3, 255, 236, 160, 255); }
    else R(x0 + 63, 152, 3, 3, 200, 210, 220);
    // hanging sign: a gold pickaxe (an anvil at the forge, a snowflake, a mushroom, a star)
    R(x0 + 68, 134, 9, 1, 60, 44, 30);
    R(x0 + 70, 135, 1, 3, 60, 44, 30);  R(x0 + 76, 135, 1, 3, 60, 44, 30);
    R(x0 + 68, 138, 11, 11, C3(P->doorFrame));
    R(x0 + 69, 139, 9, 9, C3(P->door));
    switch (worldIdx) {
    case W_CRIMSON:   R(x0 + 70, 141, 7, 2, 200, 200, 210); R(x0 + 72, 143, 3, 2, 170, 170, 180); R(x0 + 71, 145, 5, 1, 170, 170, 180); break;
    case W_FROST:     R(x0 + 73, 140, 1, 7, 230, 245, 255); R(x0 + 70, 143, 7, 1, 230, 245, 255); R(x0 + 71, 141, 1, 1, 230, 245, 255); R(x0 + 75, 141, 1, 1, 230, 245, 255); R(x0 + 71, 145, 1, 1, 230, 245, 255); R(x0 + 75, 145, 1, 1, 230, 245, 255); break;
    case W_FUNGAL:    R(x0 + 70, 140, 7, 3, 200, 60, 70); R(x0 + 71, 140, 1, 1, 250, 240, 230); R(x0 + 74, 141, 1, 1, 250, 240, 230); R(x0 + 72, 143, 3, 4, 236, 226, 206); break;
    case W_CELESTIAL: R(x0 + 73, 140, 1, 7, 250, 214, 100); R(x0 + 70, 143, 7, 1, 250, 214, 100); R(x0 + 72, 142, 3, 3, 250, 214, 100); break;
    default:          R(x0 + 70, 140, 7, 2, 250, 210, 80); R(x0 + 73, 142, 1, 5, 200, 150, 70); break;
    }
    // a barrel of goods out front
    R(x0 - 10, 178, 9, 12, 130, 88, 50);
    R(x0 - 10, 181, 9, 1, 80, 80, 86);  R(x0 - 10, 186, 9, 1, 80, 80, 86);
    R(x0 - 8, 172, 1, 6, 140, 94, 54);  R(x0 - 9, 171, 4, 1, 190, 196, 210);
    R(x0 - 4, 170, 1, 8, 140, 94, 54);  R(x0 - 6, 169, 5, 1, 190, 196, 210);

    // ---- what makes each world's front its own ----
    if (worldIdx == W_CRIMSON) {
        for (int i = 0; i < 7; i++) {                         // soot streaks up the plaster, glowing cracks in the foundation
            int sx = 6 + (i * 37) % 58;
            for (int k = 0; k < 6 + (i % 3) * 3; k++) R(x0 + sx + (k % 2), 146 - k * 2, 1, 2, 70, 56, 56);
        }
        R(x0 + 8, 185, 6, 1, 255, 120, 40); R(x0 + 13, 186, 1, 2, 255, 120, 40);
        R(x0 + 40, 184, 7, 1, 255, 140, 50); R(x0 + 46, 185, 1, 2, 255, 120, 40);
        R(x0 + 60, 186, 5, 1, 255, 120, 40);
        for (int t = 0; t < 80; t += 9) R(x0 - 5 + t, 127, 2, 1, 255, 140, 60);   // embers glow along the eave
    } else if (worldIdx == W_FROST) {
        R(x0 - 5, 121, 80, 3, 244, 248, 255);                 // snow on the eave, the sill, the awning
        R(x0 + 27, 141, 16, 1, 244, 248, 255);
        R(x0 + 2, 148, 36, 1, 244, 248, 255);
        R(x0 + 42, 154, 20, 1, 244, 248, 255);
        for (int t = 0; t < 78; t += 4) {                     // icicles off the eave
            int len = 2 + (t * 7) % 5;
            R(x0 - 4 + t, 127, 1, len, 200, 228, 250);
        }
        for (int t = 0; t < 36; t += 5) R(x0 + 3 + t, 157, 1, 1 + t % 3, 200, 228, 250);
        R(x0 + 4, 155, 3, 3, 230, 240, 255); R(x0 + 31, 155, 3, 3, 230, 240, 255);   // frost in the window corners
        R(x0 - 2, 186, 74, 4, 236, 242, 252);                 // a drift along the foundation
        R(x0 + 2, 184, 20, 2, 236, 242, 252);
    } else if (worldIdx == W_FUNGAL) {
        for (int i = 0; i < 4; i++) {                         // the roof is a mushroom cap: white spots
            int w = 80 - i * 16;
            for (int t = 3; t < w - 3; t += 11) R(x0 + 35 - w / 2 + t + (i * 4) % 7, 123 - i * 3, 2, 2, 250, 240, 226);
        }
        for (int t = 0; t < 78; t += 3) {                     // moss dripping off the eave and the sill
            int len = 1 + (t * 5) % 4;
            R(x0 - 4 + t, 127, 1, len, 86, 140, 60);
        }
        R(x0 + 28, 145, 14, 1, 96, 150, 66);
        for (int k = 0; k < 7; k++) R(x0 + 4, 128 + k * 3, 1, 2, 80, 136, 56);    // a vine down the corner post
        for (int k = 0; k < 5; k++) R(x0 + 65, 130 + k * 3, 1, 2, 80, 136, 56);
        static const int SH[4] = { 2, 16, 36, 66 };            // little mushrooms on the foundation
        for (int i = 0; i < 4; i++) {
            R(x0 + SH[i] + 1, 179, 1, 3, 236, 226, 206);
            R(x0 + SH[i], 178, 3, 1, i & 1 ? 120 : 200, i & 1 ? 220 : 70, i & 1 ? 200 : 80);
        }
        R(x0 - 2, 188, 74, 2, 92, 140, 62);                   // moss along the bottom
    } else if (worldIdx == W_CELESTIAL) {
        static const int ST[9][2] = { { 3, 121 }, { 14, 123 }, { 27, 118 }, { 40, 120 }, { 52, 117 }, { 62, 122 }, { 70, 124 }, { 33, 114 }, { 20, 120 } };
        for (int i = 0; i < 9; i++) R(x0 + ST[i][0], ST[i][1], 1, 1, 255, 236, 160);   // stars in the slate
        R(x0 - 5, 127, 80, 1, 240, 200, 96);                  // gold trim
        R(x0 + 3, 148, 64, 1, 240, 200, 96);
        R(x0 + 41, 154, 22, 1, 240, 200, 96);
        R(x0 + 35, 109, 1, 4, 250, 220, 120); R(x0 + 34, 110, 3, 2, 250, 220, 120);   // a star on the ridge
        for (int k = 0; k < 3; k++) R(x0 + 8 + k * 6, 135 + (k & 1) * 4, 1, 1, 255, 240, 190);   // constellation dots on the plaster
        R(x0 + 52, 136, 1, 1, 255, 240, 190); R(x0 + 57, 140, 1, 1, 255, 240, 190);
    }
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

// A ring of rune stones around a swirling vortex, on stepped stone,
// with two crystals floating beside it and runes orbiting the ring.
static void ringStone(float cx, float cy, int ro, int ri, int r, int g, int b) {
    for (int dy = -ro; dy < ro; dy += 2) {
        float yy = dy + 1.0f;
        int ho = (int)sqrtf((float)(ro * ro) - yy * yy) & ~1;
        int hi = (fabsf(yy) < ri) ? ((int)sqrtf((float)(ri * ri) - yy * yy) & ~1) : 0;
        if (ho <= 0) continue;
        if (hi > 0) {
            R(cx - ho, cy + dy, ho - hi, 2, r, g, b);
            R(cx + hi, cy + dy, ho - hi, 2, r, g, b);
        } else {
            R(cx - ho, cy + dy, ho * 2, 2, r, g, b);
        }
    }
}

void drawRebirthTemple(float x0, int frame) {
    float cx = x0 + 24, cy = 150;
    float pulse = 0.5f + 0.5f * sinf(frame * 0.08f);

    // stepped base
    R(x0, 186, 48, 4, 96, 80, 120);
    R(x0 + 4, 182, 40, 4, 112, 94, 138);
    R(x0 + 10, 177, 28, 5, 126, 106, 152);
    R(x0, 186, 48, 1, 124, 108, 150);
    R(x0 + 4, 182, 40, 1, 140, 122, 166);
    R(x0 + 10, 177, 28, 1, 156, 136, 182);

    // pedestal holding the ring up
    R(cx - 7, 168, 14, 9, 120, 100, 150);
    R(cx - 7, 168, 3, 9, 150, 130, 180);

    // glow behind the ring
    glow(cx, cy, 34, 170, 80, 255, 50 + (int)(40 * pulse));

    // the vortex: dark core with spinning spiral arms
    discE(cx, cy, 17, 26, 6, 46, 255);
    for (int arm = 0; arm < 3; arm++)
        for (int k = 0; k < 14; k++) {
            float t = k / 14.0f;
            float a = frame * 0.09f + arm * 2.094f + t * 4.2f;
            float rad = 2 + t * 14;
            int r = lerpi(255, 120, t), g = lerpi(220, 50, t);
            E(cx + cosf(a) * rad - 1, cy + sinf(a) * rad - 1, 2, 2, r, g, 255, 255);
        }
    discE(cx, cy, 4 + (int)(2 * pulse), 255, 230, 255, 200);

    // stone ring with glowing runes
    ringStone(cx, cy, 22, 17, 120, 100, 150);
    ringStone(cx, cy, 22, 20, 150, 130, 180);       // lighter outer rim
    for (int i = 0; i < 8; i++) {
        float a = i * 0.785f;
        int ra = 140 + (int)(115 * sinf(frame * 0.07f + i * 0.9f));
        E(cx + cosf(a) * 19.5f - 1, cy + sinf(a) * 19.5f - 1, 3, 3, 220, 150, 255, ra);
    }
    // keystone gem on top
    R(cx - 4, cy - 26, 8, 6, 120, 100, 150);
    E(cx - 2, cy - 25, 4, 4, 255, 140, 255, 255);
    E(cx - 1, cy - 25, 1, 2, 255, 255, 255, 255);

    // floating crystals either side
    for (int s = 0; s < 2; s++) {
        float fx = s ? x0 + 44 : x0 + 1, fy = 120 + 4.0f * sinf(frame * 0.05f + s * 3.0f);
        glow(fx + 2, fy + 5, 9, 220, 150, 255, 50);
        for (int r = 0; r < 10; r += 2) {
            int w = r < 4 ? 1 + r / 2 * 2 : 5 - (r - 4) / 2 * 2;
            if (w < 1) w = 1;
            E(fx + 2 - w / 2, fy + r, w, 2, 230, 160, 255, 255);
        }
        E(fx + 1, fy + 2, 1, 3, 255, 255, 255, 220);
    }

    // runes orbiting the ring (behind it on the top half, in front on the bottom)
    for (int i = 0; i < 3; i++) {
        float a = frame * 0.03f + i * 2.094f;
        float ox = cx + cosf(a) * 26, oy = cy + sinf(a) * 8 + 10;
        int a2 = sinf(a) > 0 ? 255 : 120;
        E(ox - 2, oy - 2, 4, 4, 255, 200, 255, a2);
    }

    // sparks rising out of the portal
    for (int i = 0; i < 5; i++) {
        float p = fmodf(frame * 0.5f + i * 13.0f, 60.0f);
        float sx = cx - 10 + (hash32(i + 77) % 20) + 3.0f * sinf(frame * 0.05f + i);
        E(sx, cy - p, 2, 2, 230, 170, 255, (int)(230 * (1 - p / 60)));
    }
}

// ===================================================================
//  The miner (12 x 21, faces the way you last walked). What it looks
//  like comes from the Wardrobe (see scenerySetLook): a character body,
//  a hat drawn on top, and an outfit (recolors shirt, overalls and boots).
//  Characters use their own palette letters; the outfit owns B b O o K, so no character may use those.
// ===================================================================
typedef struct {
    const char* rows[14];          // rows 0-3: hair/head top (a hat covers it), 4-7 face, 8-13 body
    PalEntry pal[8];
    int nPal;
} CharArt;

#define TORSO \
    "...BBBBBB...", \
    "..BBOBBOBB..", \
    "..BbOBBObBS.", \
    "..SbOOOOObS.", \
    "..S.OOOOO...", \
    "....OOOOO..."

static const CharArt CHARS[NUM_CHARACTERS] = {
    {   // Max: the original miner, brown hair
        { "............", "....HHHH....", "...HHHHHHH..", "..hHHHHHHH..",
          "...SSSSSS...", "...SSSSeS...", "...SSSSSS...", "....SSSS....", TORSO },
        { { 'H', 120, 72, 36, false }, { 'h', 90, 52, 26, false }, { 'S', 240, 190, 150, false }, { 'e', 40, 30, 30, false } }, 4 },
    {   // Ruby the prospector: red ponytail, freckles
        { "............", "....HHHH....", "...HHHHHHH..", ".hHHHHHHHH..",
          "hhHSSSSSS...", "hh.SSSfeS...", ".h.SSfSSS...", "....SSSS....", TORSO },
        { { 'H', 215, 80, 40, false }, { 'h', 170, 55, 30, false }, { 'S', 245, 200, 165, false }, { 'e', 40, 30, 30, false },
          { 'f', 205, 130, 95, false } }, 5 },
    {   // Brokk the dwarf: big braided beard
        { "............", "....HHHH....", "...HHHHHHH..", "..HHHHHHHH..",
          "..HSSSSSSH..", "..HShhSeh...", "..dSSSSSSS..", "..dDDDDDDD..",
          "..DDDDDDDD..", "..BDdDDdDB..", "..BbDDDDbBS.", "..SbODDOObS.", "..S.OOOOO...", "....OOOOO..." },
        { { 'H', 190, 100, 40, false }, { 'h', 150, 75, 30, false }, { 'S', 235, 180, 140, false }, { 'e', 40, 30, 30, false },
          { 'D', 215, 120, 45, false }, { 'd', 170, 90, 35, false } }, 6 },
    {   // Yuki the yeti: white fur, icy blue face
        { "............", "...WWWWWW...", "..WWWWWWWW..", ".wWWWWWWWWW.",
          ".wWSSSSSSWW.", ".wWSSSSeSWW.", "..WSSSSSSW..", "..WWSmmSWW..",
          "..WBBBBBBW..", ".wBBOBBOBBW.", ".wBbOBBObBW.", ".wWbOOOOObW.", "..W.OOOOO...", "....OOOOO..." },
        { { 'W', 240, 245, 250, false }, { 'w', 200, 210, 225, false }, { 'S', 150, 190, 230, false }, { 'e', 30, 40, 70, false },
          { 'm', 60, 70, 110, false } }, 5 },
    {   // Spore: mushroom folk with a spotted cap
        { "...RRRRRR...", ".RRWRRRRWRR.", "RRRRRRWRRRRR", "rWRRRRRRRRWr",
          "...SSSSSS...", "...SSSSeS...", "...SSSSSS...", "....SSSS....", TORSO },
        { { 'R', 210, 55, 55, false }, { 'r', 160, 40, 45, false }, { 'W', 250, 245, 235, false }, { 'S', 240, 225, 190, false },
          { 'e', 50, 35, 30, false } }, 5 },
    {   // Bolt the robot: steel head, glowing visor
        { ".....A......", ".....m......", "...MMMMMM...", "...MmmmmM...",
          "...MMMMMM...", "...MMVVVV...", "...MMMMMM...", "....mmmm....",
          "...BBBBBB...", "..BBOBBOBB..", "..BbOBBObBm.", "..mbOOOOObm.", "..m.OOOOO...", "....OOOOO..." },
        { { 'M', 175, 180, 195, false }, { 'm', 120, 125, 140, false }, { 'V', 90, 235, 255, true }, { 'A', 255, 70, 60, true } }, 4 },
    {   // Nova the star knight: night-sky skin, starry hair, star eyes
        { "............", "...HGHHH....", "..HHHHHHGH..", "..HHHHHHHH..",
          ".GHSSSSSS...", "..HSSSSeS...", "..HSSSSSS...", "....SSSS....", TORSO },
        { { 'H', 46, 36, 100, false }, { 'G', 255, 240, 170, true }, { 'S', 110, 90, 190, false }, { 'e', 255, 230, 120, true } }, 4 },
};

static const char* const PLAYER_LEGS[2][7] = {
    { "....OooOO...", "....OO.OO...", "....OO.OO...", "....OO.OO...", "....OO.OO...", "...KKK.KKK..", "...KKK.KKKK." },
    { "....OooOO...", "...OO...OO..", "...OO...OO..", "..OO.....OO.", "..OO.....OO.", ".KKK.....KKK", ".KKK.....KKK" },
};

// Outfits: shirt B/b, overalls O/o, boots K
static const u8 OUTFITS[NUM_OUTFITS][5][3] = {
    { { 62, 126, 224 }, { 40, 88, 176 }, { 158, 96, 50 }, { 114, 66, 34 }, { 82, 54, 38 } },    // Classic Overalls
    { { 64, 152, 62 }, { 40, 108, 46 }, { 152, 128, 82 }, { 112, 92, 58 }, { 104, 66, 38 } },    // Forest Ranger
    { { 255, 214, 30 }, { 212, 158, 14 }, { 255, 238, 120 }, { 212, 158, 14 }, { 30, 92, 74 } },    // Fisher's Raincoat
    { { 150, 230, 250 }, { 70, 170, 226 }, { 226, 246, 254 }, { 170, 214, 236 }, { 92, 190, 232 } },    // Diamond Suit
    { { 72, 70, 92 }, { 226, 28, 48 }, { 44, 42, 58 }, { 226, 28, 48 }, { 196, 26, 44 } },    // Shadow Ninja
    { { 224, 40, 34 }, { 150, 18, 30 }, { 255, 176, 84 }, { 188, 126, 34 }, { 246, 186, 60 } },    // Dragon Scale
    { { 255, 122, 20 }, { 206, 78, 10 }, { 238, 240, 248 }, { 186, 190, 206 }, { 90, 240, 255 } },    // Speedrunner
    { { 255, 204, 60 }, { 206, 150, 30 }, { 246, 188, 50 }, { 112, 16, 44 }, { 44, 32, 28 } },    // Golden Suit
    { { 138, 48, 206 }, { 253, 251, 247 }, { 250, 196, 60 }, { 94, 30, 146 }, { 122, 44, 178 } },    // Royal Robes
    { { 58, 58, 170 }, { 84, 60, 200 }, { 44, 38, 130 }, { 255, 226, 116 }, { 150, 176, 255 } },    // Starweave
    { { 46, 40, 58 }, { 255, 200, 44 }, { 46, 40, 58 }, { 26, 22, 34 }, { 252, 252, 255 } },    // Drip Tracksuit
    { { 186, 196, 216 }, { 122, 132, 158 }, { 252, 198, 66 }, { 96, 104, 126 }, { 156, 166, 188 } },    // Keybearer Armor
    { { 246, 238, 218 }, { 22, 166, 154 }, { 172, 78, 38 }, { 116, 82, 58 }, { 86, 54, 34 } },    // Trader's Vest
    { { 88, 82, 98 },   { 228, 78, 30 },  { 56, 46, 52 },   { 255, 150, 44 },  { 40, 34, 40 } },    // Emberforge Plate
    { { 74, 144, 206 }, { 246, 250, 255 }, { 62, 120, 184 }, { 246, 146, 52 }, { 118, 88, 66 } },   // Glacier Parka
    { { 92, 126, 74 },  { 62, 92, 54 },   { 98, 74, 60 },   { 190, 255, 130 }, { 96, 68, 46 } },    // Mycelium Mantle
    { { 234, 238, 248 }, { 116, 86, 208 }, { 222, 228, 240 }, { 248, 202, 82 }, { 72, 62, 124 } },  // Star Voyager Suit
};

// Hats: 14 wide x 6 tall, drawn 1 px left of and 2 px above the body,
// so rows 2-5 sit on body rows 0-3.
typedef struct {
    const char* rows[6];
    PalEntry pal[8];
    int nPal;
} HatArt;

static const HatArt HATS[NUM_HATS] = {
    {   // Miner Helmet: hazard stripes, a big lamp (lights up at night)
        { "..............", "......YY......", "....yYYYYYy...", "...yYYYYYYsLL.", "...kYkYkYksLL.", "..yyyyyyyyyyyy" },
        { { 'Y', 255, 206, 40, false }, { 'y', 206, 150, 22, false }, { 'k', 40, 36, 40, false }, { 's', 150, 158, 176, false }, { 'L', 255, 250, 200, true } }, 5 },
    {   // No Hat
        { "..............", "..............", "..............", "..............", "..............", ".............." },
        { { '.', 0, 0, 0, false } }, 0 },
    {   // Cowboy Hat: rolled brim, a turquoise band, a sheriff's star and a feather
        { "..w...........", "..wcCCcCCc....", "...rCCCCCC....", "...CCCCCCCC...", ".C.ntnnStnn.C.", ".ccCCCCCCCCcc." },
        { { 'C', 178, 112, 56, false }, { 'c', 128, 78, 36, false }, { 'n', 74, 44, 30, false }, { 't', 60, 206, 196, false }, { 'S', 255, 212, 80, true }, { 'w', 245, 240, 230, false }, { 'r', 214, 60, 48, false } }, 7 },
    {   // Wool Beanie: a snowflake band and a big pom-pom
        { ".....wrw......", ".....www......", "....RRRRRR....", "...GwGGwGGw...", "...GGwGGwGG...", "..wwrrwwrrww.." },
        { { 'R', 206, 40, 56, false }, { 'G', 20, 104, 92, false }, { 'r', 206, 40, 56, false }, { 'w', 248, 246, 240, false } }, 4 },
    {   // Viking Helm: ringed horns, gold straps, a ruby
        { "n............n", "ww...gg....www", "gwwMMggMMMwwg.", "..gMMggMMMMg..", "..ggggggrrgg..", "..MgMggggMgM.." },
        { { 'w', 240, 226, 192, false }, { 'n', 96, 70, 52, false }, { 'M', 140, 148, 170, false }, { 'g', 232, 178, 54, false }, { 'r', 255, 50, 70, true } }, 5 },
    {   // Wizard Hat: bent tip, moon and stars
        { "..pPPP........", "..S.PPPP...s..", "....PPPPPP....", "...PPPSSPPP...", "...ggggYggg...", ".pppppppppppp." },
        { { 'P', 84, 58, 206, false }, { 'p', 54, 34, 148, false }, { 'S', 255, 230, 110, true }, { 's', 120, 230, 255, true }, { 'g', 116, 66, 34, false }, { 'Y', 250, 200, 70, false } }, 6 },
    {   // Fox Ears, and a little fox mask
        { "..n.......n...", "..FF.....FF...", "..FiF...FiiF..", "..FiiF.wwFiF..", ".......wrwrw..", "........ww...." },
        { { 'F', 240, 120, 36, false }, { 'i', 255, 186, 180, false }, { 'n', 70, 36, 28, false }, { 'w', 252, 248, 240, false }, { 'r', 224, 44, 50, false } }, 5 },
    {   // Top Hat: silk, a diamond buckle, a banknote
        { "..gggggggggg..", "..TTTTTTTTTG..", "...TTTTTTTGG..", "...rrrrrddrG..", "...ggggggggg..", ".tTTTTTTTTTTt." },
        { { 'T', 46, 42, 60, false }, { 't', 28, 26, 38, false }, { 'r', 200, 30, 50, false }, { 'g', 240, 188, 60, false }, { 'G', 96, 190, 104, false }, { 'd', 176, 240, 255, true } }, 6 },
    {   // Crown: velvet, jewels, ermine
        { "......bb......", "..k..kkkk..k..", "..kkRkRRkRkk..", "..krkkgkkbkk..", "..kkkkkkkkkk..", ".wnwwnwwnwwnw." },
        { { 'k', 250, 198, 60, false }, { 'R', 160, 20, 48, false }, { 'g', 60, 230, 120, true }, { 'r', 255, 60, 80, true }, { 'b', 80, 160, 255, true }, { 'w', 252, 250, 246, false }, { 'n', 40, 34, 44, false } }, 7 },
    {   // Halo: a sun halo over a winged circlet
        { "..aAaAaAaAaA..", ".a..........a.", "..aAaAaAaAaA..", "w............w", "wwggggbbggggww", ".............." },
        { { 'a', 255, 240, 150, true }, { 'A', 255, 206, 70, true }, { 'w', 250, 250, 255, false }, { 'g', 240, 188, 60, false }, { 'b', 110, 220, 255, true } }, 5 },
    {   // Drip Cap: gold poured over a black snapback, a diamond on it
        { "..............", ".....gggg.....", "...gggggggg...", "...gKgKKddgK..", "...KKKKKddKKK.", "...KKKKggggggg" },
        { { 'K', 38, 32, 50, false }, { 'g', 255, 200, 44, false }, { 'd', 170, 240, 255, true } }, 3 },
    {   // Bucket Hat: a fish badge, lures in the band
        { "..............", "....OOOOOO....", "...OOffOOfO...", "...OfffffOO...", "..brwbgbyrwb..", ".oooooooooooo." },
        { { 'O', 120, 146, 74, false }, { 'o', 84, 108, 48, false }, { 'b', 88, 58, 36, false }, { 'f', 255, 140, 40, false }, { 'r', 230, 44, 50, false }, { 'w', 248, 246, 240, false }, { 'g', 90, 230, 110, false }, { 'y', 250, 206, 60, false } }, 8 },
    {   // Pith Helmet: a compass, a green scarf, a quill
        { ".b....kk......", ".bb.HHHHHH....", "..bHHhHHccc...", "..HHHhHHcrc...", "..ggggggcccg..", ".hhhhhhhhhhhhh" },
        { { 'H', 226, 206, 156, false }, { 'h', 178, 146, 92, false }, { 'g', 40, 120, 64, false }, { 'k', 214, 158, 64, false }, { 'b', 90, 170, 240, false }, { 'c', 250, 236, 196, false }, { 'r', 236, 54, 48, false } }, 7 },
    {   // Team Bandana: a gold star, white dots, a radio headset
        { "....kkkkk.....", "..kRRRRRRRk...", ".kRwRRwRgRRk..", ".kRRRRRgggRk..", "rrwwwwwwgwwkk.", "r.........kG.." },
        { { 'R', 224, 30, 44, false }, { 'r', 160, 18, 34, false }, { 'w', 250, 246, 238, false }, { 'g', 255, 206, 64, false }, { 'k', 44, 42, 54, false }, { 'G', 90, 255, 150, true } }, 6 },
    // V1.7.0: one hat per rebirth world (3D models: wardrobe3d.c)
    {   // Ember Visor: a forged iron helm, burning crest, the visor's slit full of fire
        { ".....fFfFf....", "...fFHHHHHF...", "...HHHHHHHH...", "..bHhHHHHHHH..", "...HhhhhFFFFf.", "...hHHHHhhhhh." },
        { { 'H', 110, 106, 122, false }, { 'h', 64, 60, 74, false }, { 'f', 255, 110, 30, true }, { 'F', 255, 190, 70, true }, { 'b', 216, 152, 72, false } }, 5 },
    {   // Frost Crown: shards of ice in a silver band, fur underneath
        { ".........W....", "...W..W..K....", "...k..k..K.W..", "...kK.kKkKkk..", "...ssssssKKs..", "..WWWWWWWWWW.." },
        { { 'W', 250, 253, 255, false }, { 'k', 110, 180, 236, false }, { 'K', 170, 240, 255, true }, { 's', 188, 202, 224, false } }, 4 },
    {   // Spore Cap: a wide spotted mushroom, its spots glow
        { "....PPPPPP....", "..PPPGGPPPPP..", ".PGPPPPPPPGPP.", ".PGGPPPGGPPPP.", ".pppppppppppp.", "...gggggggg..." },
        { { 'P', 228, 78, 116, false }, { 'p', 160, 46, 84, false }, { 'g', 236, 214, 192, false }, { 'G', 206, 255, 150, true } }, 4 },
    {   // Star Diadem: a gold circlet with a big star, little ones round it
        { ".s......S.....", ".......SSS..s.", "......SSSSS...", "..k....SSS..k.", "..kkBkkkSkBkk.", ".............." },
        { { 'k', 250, 200, 66, false }, { 'B', 90, 170, 255, true }, { 'S', 255, 244, 170, true }, { 's', 150, 220, 255, true } }, 4 },
};

// Pickaxes: 10 x 10, held with the grip at the bottom-left (row 9, col 0).
// H/h handle, M/m head, G glint.
static const char* const PICK_UP[10] = {
    "..GMmMMm..",
    ".MM.hH.mM.",
    "M...hH...m",
    "...hH.....",
    "...hH.....",
    "..hH......",
    "..hH......",
    ".hH.......",
    ".hH.......",
    "hH........",
};
static char pickDownBuf[10][11];            // PICK_UP turned 90 degrees clockwise: grip top-left, head on the right
static const char* PICK_DOWN[10];

static int lookChar, lookHat, lookOutfit;

static int clampi(int v, int n) { return v < 0 || v >= n ? 0 : v; }
void scenerySetLook(int character, int hat, int outfit) {
    lookChar = clampi(character, NUM_CHARACTERS);
    lookHat = clampi(hat, NUM_HATS);
    lookOutfit = clampi(outfit, NUM_OUTFITS);
}

// pose: 0 resting (up), 1 striking (turned clockwise); flip mirrors it
static void drawPick(float x, float y, int scale, int pose, bool flip) {
    if (!PICK_DOWN[0]) {
        for (int r = 0; r < 10; r++) {
            for (int c = 0; c < 10; c++) pickDownBuf[r][c] = PICK_UP[9 - c][r];
            pickDownBuf[r][10] = 0;
            PICK_DOWN[r] = pickDownBuf[r];
        }
    }
    static const PalEntry pal[5] = {
        { 'H', 150, 100, 56, false }, { 'h', 110, 70, 40, false },
        { 'M', 190, 196, 210, false }, { 'm', 130, 135, 150, false }, { 'G', 240, 245, 255, true },
    };
    drawSprite(pose ? PICK_DOWN : (const char* const*)PICK_UP, 10, 10, pal, 5, x, y, scale, flip);
}

// Draws the miner with its top-left at (left, top); 21 rows tall * scale.
// pickPose: -1 none, 0 on the back, 1 raised, 2 striking (raised/striking face right)
static void drawMinerLook(float left, float top, int scale, int legs, bool faceLeft, int pickPose,
                          int ch, int hat, int outfit) {
    ch = clampi(ch, NUM_CHARACTERS); hat = clampi(hat, NUM_HATS);
    outfit = clampi(outfit, NUM_OUTFITS);
    const CharArt* c = &CHARS[ch];
    PalEntry pal[16];
    int n = 0;
    static const char OUT_KEYS[5] = { 'B', 'b', 'O', 'o', 'K' };
    for (int i = 0; i < 5; i++) {
        PalEntry e = { OUT_KEYS[i], OUTFITS[outfit][i][0], OUTFITS[outfit][i][1], OUTFITS[outfit][i][2], false };
        pal[n++] = e;
    }
    for (int i = 0; i < c->nPal; i++) pal[n++] = c->pal[i];

    int s = scale;
    if (pickPose == 0)                       // slung across the back, behind the body
        drawPick(faceLeft ? left + 6 * s : left - 4 * s, top + 3 * s, s, 0, !faceLeft);
    drawSprite(c->rows, 14, 12, pal, n, left, top, s, faceLeft);
    drawSprite(PLAYER_LEGS[legs & 1], 7, 12, pal, n, left, top + 14 * s, s, faceLeft);
    const HatArt* h = &HATS[hat];
    if (h->nPal > 0) drawSprite(h->rows, 6, 14, h->pal, h->nPal, left - 1 * s, top - 2 * s, s, faceLeft);
    if (pickPose == 1) drawPick(left + 8 * s, top - 1 * s, s, 0, false);
    if (pickPose == 2) drawPick(left + 10 * s, top + 8 * s, s, 1, false);
}

void drawPlayerSprite(float x, float feetY, int frame) {
    static float lastX = -1;
    static bool faceLeft;
    static int walkT;
    bool walking = lastX >= 0 && fabsf(x - lastX) > 0.1f;
    if (walking) { faceLeft = x < lastX; walkT++; }
    lastX = x;

    int legs = walking ? (walkT / 6) % 2 : 0;
    float left = x - 6, top = feetY - 21;
    R(left + 1, 189, 10, 2, 50, 100, 40);   // shadow on the grass
    drawMinerLook(left, top, 1, legs, faceLeft, 0, lookChar, lookHat, lookOutfit);

    // helmet lamp beam at night (only the Miner Helmet has a lamp)
    float n = night();
    if (n > 0.2f && lookHat == 0) {
        float bx = faceLeft ? left - 18 : left + 12;
        for (int i = 0; i < 4; i++) {
            float w = 6 + i * 4;
            E(faceLeft ? bx + 18 - w - i * 4 + 6 : bx + i * 4, top + 2 - i, w, 2 + i * 2, 255, 245, 190, (int)(50 * n));
        }
    }
}

// Wardrobe preview: any look, unlit, facing right, swinging now and then
void drawMinerPreview(float x, float feetY, int scale, int frame, int character, int hat, int outfit) {
    float left = x - 6 * scale, top = feetY - 21 * scale;
    int t = frame % 240;
    int pose = t < 180 ? 1 : ((t / 10) % 2 ? 2 : 1);   // holds it up, then a few swings
    bool was = sprUnlit;
    sprUnlit = true;
    E(left + scale, feetY - scale, 10 * scale, 2 * scale, 0, 0, 0, 70);
    drawMinerLook(left, top, scale, 0, false, pose, character, hat, outfit);
    sprUnlit = was;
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
    { { 70, 96, 124 }, { 48, 70, 96 }, { 120, 160, 190 }, { 60, 86, 114 }, { 18, 30, 44 }, { 170, 235, 255 } }, // frost
    { { 34, 44, 30 }, { 22, 30, 20 },  { 56, 70, 44 }, { 40, 52, 32 },   { 12, 18, 10 }, { 150, 255, 90 } },    // fungal
    { { 18, 20, 46 }, { 10, 12, 30 },  { 40, 40, 80 }, { 70, 60, 30 },   { 6, 6, 18 },   { 255, 225, 130 } },   // celestial
};

int mineTheme(int cave, int floor) {
    if (cave == 2) return THEME_FROST;
    if (cave == 3) return THEME_FUNGAL;
    if (cave >= 4) return THEME_CELESTIAL;
    if (cave == 1) return floor <= 75 ? THEME_CRIMSON : THEME_VOID;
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
    case THEME_FROST:
        // icy ledges with icicles
        for (int y = 40; y < 220; y += 60) {
            E(x0, y, w, 4, 200, 230, 250, 255);
            E(x0, y, w, 1, 255, 255, 255, 255);
            for (int i = 0; i < (int)w - 3; i += 6) {
                int len = 3 + hash32(i * 7 + y + side * 31) % 7;
                for (int j = 0; j < len; j += 2) E(x0 + i + j / 4, y + 4 + j, 3 - j * 2 / len, 2, 180, 220, 245, 255);
            }
        }
        // glowing ice crystals
        for (int i = 0; i < 3; i++) {
            u32 h = hash32(i * 13 + side * 77);
            crystal(x0 + 4 + h % (int)(w - 12), 52 + i * 60, 8 + h % 6, frame, t->acc, i);
        }
        // snow drift and falling snow
        E(x0, 226, w, 14, 225, 240, 250, 255);
        for (int i = 0; i < (int)w; i += 8) E(x0 + i, 222 + hash32(i + side) % 3, 8, 6, 235, 245, 255, 255);
        for (int i = 0; i < 8; i++) {
            u32 h = hash32(i * 19 + side * 5);
            float fy = fmodf(frame * (0.4f + (h % 5) * 0.1f) + h % 240, 240.0f);
            E(x0 + h % (int)w + 3 * sinf(frame * 0.03f + i), fy, 2, 2, 255, 255, 255, 220);
        }
        break;
    case THEME_FUNGAL:
        // hanging vines
        for (int i = 0; i < 3; i++) {
            u32 h = hash32(i * 41 + side * 3);
            float vx = x0 + 3 + h % (int)(w - 6);
            int len = 30 + h % 50;
            for (int j = 0; j < len; j += 3) E(vx + (int)(2 * sinf(j * 0.3f + frame * 0.02f)), j, 2, 3, 60, 110, 40, 255);
        }
        // glowing mushrooms on little ledges
        for (int i = 0; i < 4; i++) {
            u32 h = hash32(i * 23 + side * 61);
            float mx = x0 + 4 + h % (int)(w - 16), my = 60 + i * 48 + h % 10;
            const u8 cap[2][3] = { { 150, 255, 90 }, { 255, 110, 220 } };
            const u8* c = cap[(i + side) % 2];
            int pulse = 50 + (int)(40 * sinf(frame * 0.05f + i * 1.7f));
            E(mx - 3, my + 8, 16, 3, 50, 60, 36, 255);                 // ledge
            glow(mx + 5, my + 2, 14, c[0], c[1], c[2], pulse);
            E(mx + 4, my + 3, 3, 6, 220, 215, 190, 255);               // stem
            E(mx, my, 11, 3, c[0], c[1], c[2], 255);                   // cap
            E(mx + 2, my - 2, 7, 2, c[0], c[1], c[2], 255);
            E(mx + 3, my, 1, 1, 255, 255, 255, 255);                   // spots
            E(mx + 7, my - 1, 1, 1, 255, 255, 255, 255);
        }
        // spores drifting up
        for (int i = 0; i < 7; i++) {
            u32 h = hash32(i * 37 + side * 9);
            float p = fmodf(frame * 0.5f + h % 240, 240.0f);
            E(x0 + h % (int)w + 4 * sinf(frame * 0.04f + i), 240 - p, 2, 2, 190, 255, 120, (int)(220 * (1 - p / 240)));
        }
        // mossy floor
        E(x0, 230, w, 10, 50, 90, 36, 255);
        for (int i = 0; i < (int)w; i += 4) E(x0 + i, 227 + hash32(i * 3 + side) % 3, 3, 4, 70, 120, 46, 255);
        break;
    case THEME_CELESTIAL:
        // golden pillar along the mining field
        E(inner, 0, 6, 240, 200, 160, 70, 255);
        E(inner + 1, 0, 1, 240, 255, 230, 150, 255);
        for (int y = 20; y < 240; y += 50) E(inner - 1, y, 8, 3, 255, 215, 110, 255);
        // twinkling stars
        for (int i = 0; i < 24; i++) {
            u32 h = hash32(i * 53 + side * 211);
            int a = 110 + (int)(140 * sinf(frame * 0.05f + i * 0.9f));
            if (a < 0) a = 0;
            E(x0 + h % (int)(w - 6), (h >> 8) % 230, 1 + (i % 5 == 0), 1 + (i % 5 == 0), 255, 245, 210, a);
        }
        // a small moon on one side, a ringed planet on the other
        if (side == 0) {
            float py = 60 + 4 * sinf(frame * 0.02f);
            glow(x0 + w / 2, py, 18, 255, 230, 160, 60);
            E(x0 + w / 2 - 6, py - 6, 12, 12, 240, 235, 210, 255);
            E(x0 + w / 2 - 2, py - 3, 3, 3, 200, 195, 175, 255);
        } else {
            float py = 150 + 4 * sinf(frame * 0.02f + 1.0f);
            glow(x0 + w / 2, py, 18, 200, 150, 255, 60);
            E(x0 + w / 2 - 6, py - 6, 12, 12, 190, 140, 255, 255);
            E(x0 + w / 2 - 12, py - 1, 24, 2, 255, 215, 120, 255);
        }
        // shooting star now and then
        {
            int p = (frame + side * 150) % 300;
            if (p < 30) {
                float sx = x0 + w - p * 1.5f, sy = 20 + p * 1.2f + side * 80;
                for (int k = 0; k < 5; k++) E(sx + k * 2, sy - k, 2, 1, 255, 240, 200, 255 - k * 45);
            }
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
        drawTree(i * 26 + h % 12, 178 - h % 5, 18 + h % 12, i);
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
    R(0, 202, 400, 38, C3(WL->soil1));
    R(0, 214, 400, 26, C3(WL->soil2));
    R(0, 230, 400, 10, C3(WL->soil3));
    for (int i = 0; i < 30; i++) {
        u32 h = hash32(i * 5 + 177);
        R(h % 400, 204 + (h >> 10) % 34, 3 + h % 3, 2, C3(WL->pebble));
    }
    // snow piled on the garden wall in Frost World
    if (WL->weather == WX_SNOW) {
        R(0, 168, 400, 3, 250, 252, 255);
        for (int i = 0; i < 5; i++) R(3 + i * 96, 155, 12, 3, 250, 252, 255);
    }
    // the path back to town fades into grass on the right edge
    R(384, 188, 16, 4, C3(WL->grass));
    R(392, 188, 8, 14, C3(WL->grass));
}

void drawHallBack(int frame) {
    drawSky();
    drawStars(frame);
    drawSkyExtras(frame);
    drawSunMoon();
    drawClouds(frame);
    drawBirds(frame);
    drawMountains();
    drawWorldProps(176);
    drawPlaza();
}

void drawHallFront(int frame) {
    static const float lamps[3] = { 132, 248, 382 };
    for (int i = 0; i < 3; i++) drawLamp(lamps[i]);
    drawWeather(frame);

    float n = night();
    if (n > 0.3f) {                     // a few fireflies over the hedges
        int a0 = (int)(255 * (n - 0.3f) / 0.7f);
        for (int i = 0; i < 8; i++) {
            u32 h = hash32(i + 700);
            float x = fmodf(h % 400 + 18.0f * sinf(frame * 0.012f + i), 400.0f);
            float y = 150 + (h >> 8) % 24 + 5.0f * sinf(frame * 0.021f + i * 1.9f);
            int a = a0 * (128 + (int)(127 * sinf(frame * 0.08f + i * 2.7f))) / 255;
            E(x - 1, y - 1, 4, 4, C3(WL->fly), a / 4);
            E(x, y, 2, 2, C3(WL->fly), a);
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
    bool full = n > 45;                                   // lots of achievements: more shelves, smaller cups
    int shelves = full ? 5 : 3, sh = full ? 9 : 16, top = full ? 8 : 15;
    int perShelf = n > 0 ? (n + shelves - 1) / shelves : 1;
    float slotW = (gw - 4) / perShelf;
    for (int s = 0; s < shelves; s++) R(gx, gy + top + s * sh, gw, full ? 1 : 2, 140, 104, 62);
    int sparkle = n > 0 ? (frame / 10) % n : 0;
#define TR(x, y, w, h, r, g, b) do { if (nt > 0.2f) E(x, y, w, h, r, g, b, 255); else R(x, y, w, h, r, g, b); } while (0)
    for (int i = 0; i < n; i++) {
        float x = gx + 2 + (i % perShelf) * slotW + slotW / 2;
        float y = gy + top + (i / perShelf) * sh;      // top of the shelf
        if (full && done[i]) {
            TR(x - 2, y - 6, 4, 3, 240, 196, 60);        // cup
            TR(x - 1, y - 3, 2, 2, 210, 160, 40);        // stem
            TR(x - 2, y - 1, 4, 1, 150, 104, 44);        // base
            TR(x - 1, y - 6, 1, 2, 255, 248, 200);       // shine
            if (i == sparkle) E(x + 1, y - 7, 1, 1, 255, 255, 255, 230);
        } else if (full) {
            TR(x - 1, y - 1, 3, 1, 96, 108, 132);        // empty stand
        } else if (done[i]) {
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

// ===================================================================
//  Pets: 16 x 14 sprites facing right, 2 animation frames each
//  (wing flap for flyers, steps for walkers). Order matches PETS[] in
//  main.c: Mole, Bat, Rock Golem, Baby Dragon, Crystal Fox.
// ===================================================================
static const char* const PET_MOLE[2][14] = {
    {
        "................",
        "................",
        "....kkkkkk......",
        "...kYYYYYYk.....",
        "..kYYyYYYYYkL...",
        ".kkkkkkkkkkkkk..",
        ".kdBBBBBBBeBBk..",
        "kdBBBBBBBBBBBPk.",
        "kdBBBbbbBBBBBk..",
        "kdBBbbbbbBBBkCk.",
        "kdBBbbbbbBBkCCCk",
        ".kdBBbbbBBBkkkk.",
        "..kFFkkkkFFk....",
        "..kkk....kkk....",
    },
    {
        "................",
        "................",
        "....kkkkkk......",
        "...kYYYYYYk.....",
        "..kYYyYYYYYkL...",
        ".kkkkkkkkkkkkk..",
        ".kdBBBBBBBeBBk..",
        "kdBBBBBBBBBBBPk.",
        "kdBBBbbbBBBBBkk.",
        "kdBBbbbbbBBBkCCk",
        "kdBBbbbbbBBkCCk.",
        ".kdBBbbbBBBkkk..",
        "...kFFkkFFk.....",
        "...kkk..kkk.....",
    },
};
static const PalEntry PET_MOLE_PAL[] = { { 'k', 28, 20, 24, false }, { 'Y', 240, 196, 60, false }, { 'y', 196, 150, 40, false }, { 'L', 255, 250, 200, true }, { 'B', 132, 92, 70, false }, { 'b', 176, 134, 104, false }, { 'd', 96, 64, 50, false }, { 'e', 20, 14, 16, false }, { 'P', 240, 140, 160, false }, { 'C', 236, 200, 180, false }, { 'F', 96, 64, 50, false } };
static const char* const PET_BAT[2][14] = {
    {
        "................",
        "k.............k.",
        "kk....k.k....kk.",
        "kwk...kpk...kwk.",
        "kWwk.kBBBk.kwWk.",
        "kWWwkBeBeBkwWWk.",
        "kWWWWBBBBBWWWWk.",
        ".kWWWBfBfBWWWk..",
        ".kWkWkBBBkWkWk..",
        "..k.k.kbk.k.k...",
        "......kbk.......",
        ".......k........",
        "................",
        "................",
    },
    {
        "................",
        "................",
        "................",
        "......k.k.......",
        ".....kBpBk......",
        "....kBeBeBk.....",
        "..kkkBBBBBkkk...",
        ".kwWWBfBfBWWwk..",
        "kwWWWWBBBWWWWwk.",
        "kWWkWWkbkWWkWWk.",
        "kWk.kWkbkWk.kWk.",
        "kk...k.k.k...kk.",
        "................",
        "................",
    },
};
static const PalEntry PET_BAT_PAL[] = { { 'k', 20, 14, 28, false }, { 'B', 92, 70, 124, false }, { 'b', 130, 104, 164, false }, { 'W', 64, 46, 92, false }, { 'w', 110, 80, 140, false }, { 'e', 255, 220, 90, true }, { 'f', 250, 250, 250, false }, { 'p', 220, 130, 170, false } };
static const char* const PET_GOLEM[2][14] = {
    {
        "................",
        ".....kkkkkk.....",
        "....khhhhhGk....",
        "....khGGGGgk....",
        "....kGEGGEGk....",
        "..kkkGgkkgGkkk..",
        ".khhGkkkkkkhGGk.",
        ".khGGhhGMMGGGgk.",
        ".kGGkGGGGMGkGgk.",
        ".kMGkGgGGgGkGgk.",
        ".kmmkGGGGGgkmmk.",
        "..kk.kGgkGgk.kk.",
        "....kGGk.kGGk...",
        "....kkkk.kkkk...",
    },
    {
        "................",
        "................",
        ".....kkkkkk.....",
        "....khhhhhGk....",
        "....khGGGGgk....",
        "..kkkGEGGEGkkk..",
        ".khhGkgkkgkhGGk.",
        ".khGGhhGMMGGGgk.",
        ".kGGkGGGGMGkGgk.",
        ".kMGkGgGGgGkGgk.",
        ".kmmkGGGGGgkmmk.",
        "..kk.kGgkGgk.kk.",
        "....kGGk.kGGk...",
        "....kkkk.kkkk...",
    },
};
static const PalEntry PET_GOLEM_PAL[] = { { 'k', 26, 24, 28, false }, { 'G', 146, 144, 136, false }, { 'g', 108, 106, 100, false }, { 'h', 186, 184, 174, false }, { 'E', 110, 240, 255, true }, { 'M', 90, 150, 70, false }, { 'm', 60, 110, 50, false } };
static const char* const PET_DRAGON[2][14] = {
    {
        "................",
        "..k.......kk....",
        ".kwk.....kHk....",
        ".kwWk...kRRk....",
        ".kwWWk.kRRRRk...",
        ".kwWWWkRRReRRk..",
        ".kwWWWkRRRRRRRk.",
        "..kWWkRRRRRkkk..",
        "...kkRRYYRRk....",
        "..kRRRYYYYRk....",
        ".kRkkRRYYRRk....",
        "kRk.kRRkkRRk....",
        "kk..kRk..kRk....",
        ".....kk...kk....",
    },
    {
        "................",
        "..........kk....",
        ".........kHk....",
        "........kRRk....",
        ".......kRRRRk...",
        "..kkkkkRRReRRk..",
        ".kwwwWkRRRRRRRk.",
        ".kwWWWWRRRRRkkk.",
        "..kWWWkRYYRRk...",
        "...kkkRYYYYRk...",
        "..kRkRRYYYRRk...",
        ".kRk.kRRkkRRk...",
        ".kk..kRk..kRk...",
        ".....kk...kk....",
    },
};
static const PalEntry PET_DRAGON_PAL[] = { { 'k', 36, 16, 16, false }, { 'R', 226, 84, 52, false }, { 'r', 170, 52, 36, false }, { 'Y', 250, 206, 96, false }, { 'W', 150, 60, 120, false }, { 'w', 200, 100, 150, false }, { 'H', 240, 236, 210, false }, { 'e', 255, 255, 140, true }, { 'f', 255, 160, 40, true } };
static const char* const PET_FOX[2][14] = {
    {
        "................",
        "..........k.k...",
        "...k.....kWkWk..",
        "..kXk...kWWWWk..",
        ".kXxXk.kWWeWWWk.",
        "kXXxkkkWWWWWWnk.",
        ".kxkBBBBwWWWWk..",
        "kXkBBXBBBwwkk...",
        "kXkBXxXBBBBk....",
        ".kkBBBBBBBBk....",
        "...kBbkkkBbk....",
        "...kBk...kBk....",
        "...kk....kk.....",
        "................",
    },
    {
        "................",
        "..........k.k...",
        "...k.....kWkWk..",
        "..kXk...kWWWWk..",
        ".kXxXk.kWWeWWWk.",
        "kXXxkkkWWWWWWnk.",
        ".kxkBBBBwWWWWk..",
        "kXkBBXBBBwwkk...",
        "kXkBXxXBBBBk....",
        ".kkBBBBBBBBk....",
        "..kBbk..kBbk....",
        "..kBk....kBk....",
        "..kk.....kk.....",
        "................",
    },
};
static const PalEntry PET_FOX_PAL[] = { { 'k', 20, 24, 40, false }, { 'W', 220, 240, 255, false }, { 'w', 168, 200, 236, false }, { 'B', 120, 170, 230, false }, { 'b', 84, 128, 200, false }, { 'X', 150, 240, 255, true }, { 'x', 80, 200, 240, true }, { 'e', 30, 30, 60, false }, { 'n', 40, 40, 70, false } };
static const char* const PET_CRAB[2][14] = {
    {
        "................",
        "....w.....w.....",
        "...wew...wew....",
        "....k.....k.....",
        ".RR.k.....k.RR..",
        "RrRkkkkkkkkkRrR.",
        "RR.kDDLDDDDk.RR.",
        ".RkDDDDDLDDDkR..",
        "..kDLDDDDDLDk...",
        "..kOOOOOOOOOk...",
        ".k.kOOmmmOOk.k..",
        "k.k.kkkkkkk.k.k.",
        "..k.k.....k.k...",
        "................",
    },
    {
        "....w.....w.....",
        "...wew...wew....",
        "RR..k.....k..RR.",
        "RrR.k.....k.RrR.",
        ".RRkkkkkkkkkRR..",
        "..RkDDLDDDDkR...",
        "...kDDDDDLDDk...",
        "..kDDDDDDDDDk...",
        "..kDLDDDDDLDk...",
        "..kOOOOOOOOOk...",
        "..kkOOmmmOOkk...",
        ".k.kkkkkkkkk.k..",
        "k.k.k.....k.k.k.",
        "................",
    },
};
static const PalEntry PET_CRAB_PAL[] = { { 'k', 40, 22, 22, false }, { 'D', 70, 48, 48, false }, { 'L', 255, 128, 40, true }, { 'O', 214, 92, 52, false }, { 'R', 204, 66, 40, false }, { 'r', 128, 40, 28, false }, { 'w', 255, 255, 255, false }, { 'e', 20, 12, 12, false }, { 'm', 92, 30, 30, false } };
static const char* const PET_IMP[2][14] = {
    {
        "......F..F......",
        ".....FfFFfF.....",
        "....kHfffffHk...",
        "....kRRRRRRRk...",
        "....kReRRReRk...",
        "....kRRRRRRRk...",
        "WW..kRggggRRk.WW",
        "WWw.kRRRRRRRkwWW",
        ".Wwk.kRbbbRk.wW.",
        "..w.kRRbbbRRkw..",
        ".....kRRRRRk..t.",
        ".....kRk.kRkttT.",
        ".....kk...kk....",
        "................",
    },
    {
        ".....F...F......",
        "....FfF.FfF.....",
        "....kHfffffHk...",
        "W...kRRRRRRRk..W",
        "WW..kReRRReRk.WW",
        "WWw.kRRRRRRRkwWW",
        ".Ww.kRggggRRkwW.",
        "..wwkRRRRRRRkw..",
        ".....kRbbbRk....",
        "....kRRbbbRRk...",
        ".....kRRRRRk..T.",
        ".....kRk.kRkttt.",
        ".....kk...kk....",
        "................",
    },
};
static const PalEntry PET_IMP_PAL[] = { { 'k', 40, 12, 12, false }, { 'F', 255, 214, 80, true }, { 'f', 255, 118, 30, true }, { 'H', 62, 40, 40, false }, { 'R', 192, 52, 40, false }, { 'e', 255, 240, 120, true }, { 'g', 52, 10, 10, false }, { 'b', 244, 152, 92, false }, { 'W', 110, 30, 40, false }, { 'w', 150, 40, 40, false }, { 't', 160, 44, 36, false }, { 'T', 255, 118, 30, true } };
static const char* const PET_YETI[2][14] = {
    {
        "................",
        "....h......h....",
        "...kWkkkkkkWk...",
        "..kWWWWWWWWWWk..",
        "..kWbbbbbbbbWk..",
        "..kWbebbbbebWk..",
        "..kWpbbnnbbpWk..",
        ".kWWWbbmmbbWWWk.",
        "kWWWWWWWWWWWWWWk",
        "kbkWWwwwwwwWWkbk",
        ".kkWWwwwwwwWWkk.",
        "...kWWWWWWWWk...",
        "..kbbbk..kbbbk..",
        "..kkkkk..kkkkk..",
    },
    {
        "................",
        "................",
        "....h......h....",
        "...kWkkkkkkWk...",
        "..kWWWWWWWWWWk..",
        "..kWbbbbbbbbWk..",
        "..kWbebbbbebWk..",
        ".kWWpbbnnbbpWWk.",
        "kWWWWbbmmbbWWWWk",
        "kbkWWWWWWWWWWkbk",
        ".kkWWwwwwwwWWkk.",
        "...kWWwwwwWWk...",
        "..kbbbkkkkbbbk..",
        "..kkkkk..kkkkk..",
    },
};
static const PalEntry PET_YETI_PAL[] = { { 'k', 84, 104, 150, false }, { 'W', 240, 245, 252, false }, { 'w', 210, 220, 236, false }, { 'b', 150, 188, 228, false }, { 'e', 30, 34, 60, false }, { 'n', 60, 70, 110, false }, { 'm', 90, 110, 160, false }, { 'h', 240, 230, 200, false }, { 'p', 238, 150, 170, false } };
static const char* const PET_OWL[2][14] = {
    {
        "................",
        "..kk.......kk...",
        "..kgk.....kgk...",
        "..kWWkkkkkWWk...",
        ".kWWWWWWWWWWWk..",
        ".kWYYYWWWYYYWk..",
        ".kWYeYWbWYeYWk..",
        ".kWWWWWbWWWWWk..",
        "kgWWsWWWWWsWWgk.",
        "kggWWWsWWWWWggk.",
        "kgWWsWWWWsWWWgk.",
        ".kgWWWWWWWWWgk..",
        "..kkkTkkkTkkk...",
        "....T.....T.....",
    },
    {
        "..kk.......kk...",
        "..kgk.....kgk...",
        "..kWWkkkkkWWk...",
        ".kWWWWWWWWWWWk..",
        ".kWYYYWWWYYYWk..",
        ".kWYeYWbWYeYWk..",
        "kkWWWWWbWWWWWkk.",
        "gggWsWWWWWsWggg.",
        "kggWWWsWWWWWggk.",
        ".kgWsWWWWsWWWk..",
        "..kWWWWWWWWWk...",
        "..kkkTkkkTkkk...",
        "....T.....T.....",
        "................",
    },
};
static const PalEntry PET_OWL_PAL[] = { { 'k', 70, 76, 92, false }, { 'W', 240, 242, 250, false }, { 'g', 186, 192, 206, false }, { 's', 120, 126, 140, false }, { 'Y', 255, 204, 60, true }, { 'e', 20, 20, 26, false }, { 'b', 232, 160, 60, false }, { 'T', 60, 54, 50, false } };
static const char* const PET_SHROOM[2][14] = {
    {
        "................",
        ".....kkkkkk.....",
        "...kkPPPgPPkk...",
        "..kPPgPPgGgPPk..",
        ".kPgGgPPPgPPPPk.",
        ".kPPgPPPPPPPgPk.",
        "kddddddddddddddk",
        ".kkkCCCCCCCCkkk.",
        "....kCeCCeCk....",
        "...kCCpmmpCCk...",
        "...kCCCCCCCCk...",
        "....kCCCCCCk....",
        "....kbbkkbbk....",
        "....kkk..kkk....",
    },
    {
        "................",
        "................",
        ".....kkkkkk.....",
        "...kkPPPgPPkk...",
        "..kPPgPPgGgPPk..",
        ".kPgGgPPPgPPPPk.",
        "kddddddddddddddk",
        ".kkkCCCCCCCCkkk.",
        "....kCeCCeCk....",
        "..kkCCpmmpCCkk..",
        "..kCCCCCCCCCCk..",
        "....kCCCCCCk....",
        "...kbbk..kbbk...",
        "...kkk....kkk...",
    },
};
static const PalEntry PET_SHROOM_PAL[] = { { 'k', 52, 26, 64, false }, { 'P', 152, 72, 176, false }, { 'g', 120, 255, 196, true }, { 'G', 220, 255, 232, true }, { 'd', 214, 184, 204, false }, { 'C', 238, 226, 202, false }, { 'e', 26, 18, 34, false }, { 'p', 244, 156, 176, false }, { 'm', 98, 42, 66, false }, { 'b', 150, 112, 84, false } };
static const char* const PET_TOAD[2][14] = {
    {
        "................",
        "................",
        "................",
        "......kk..kk....",
        ".....kYYk.kYYk..",
        "....kkYek.kYekk.",
        "...kGGGGGGGGGGk.",
        "..kGGsGGGGsGGGGk",
        "..kGlGGGGGGGGGk.",
        ".kGGGGmmmmmmmmk.",
        "kGGGGBBBBBBBBk..",
        "kGGkkBBBBBBBk...",
        "kffk.kfk.kfk....",
        "kkk..kk..kk.....",
    },
    {
        "................",
        "................",
        "......kk..kk....",
        ".....kYYk.kYYk..",
        "....kkYek.kYekk.",
        "...kGGGGGGGGGGk.",
        "..kGGsGGGGsGGGGk",
        "..kGlGGGGGGGGGk.",
        ".kGGGGmmmmmmmmk.",
        "kGGGGBBBBBBBBk..",
        "kGGGGBBBBBBBBk..",
        "kGGkkBBBBBBBk...",
        "kffk.kfk.kfk....",
        "kkk..kk..kk.....",
    },
};
static const PalEntry PET_TOAD_PAL[] = { { 'k', 30, 52, 36, false }, { 'G', 96, 146, 98, false }, { 's', 196, 255, 120, true }, { 'l', 132, 84, 156, false }, { 'Y', 250, 206, 80, false }, { 'e', 18, 18, 22, false }, { 'm', 48, 30, 40, false }, { 'B', 220, 216, 164, false }, { 'f', 204, 182, 132, false } };
static const char* const PET_MOTH[2][14] = {
    {
        "................",
        "...a........a...",
        "....a......a....",
        ".....a.kk.a.....",
        "MMM...kffk...MMM",
        "MmmM.kfeefk.MmmM",
        "MmOmMkffffkMmOmM",
        "MmmmMMkffkMMmmmM",
        ".MmmmMkbbkMmmmM.",
        "..MMMMkbbkMMMM..",
        "...MmMkbbkMmM...",
        "...MMM.kLk.MMM..",
        "..MM....k....MM.",
        "................",
    },
    {
        "................",
        "...a........a...",
        "MM..a......a..MM",
        "MmM..a.kk.a..MmM",
        "MmOM..kffk..MOmM",
        "MmmmMkfeefkMmmmM",
        ".MmmmMffffMmmmM.",
        "..MMMMkffkMMMM..",
        "....MMkbbkMM....",
        "...MmMkbbkMmM...",
        "...MMMkbbkMMM...",
        "...M...kLk...M..",
        "........k.......",
        "................",
    },
};
static const PalEntry PET_MOTH_PAL[] = { { 'k', 90, 80, 70, false }, { 'a', 206, 172, 118, false }, { 'f', 234, 224, 204, false }, { 'e', 30, 30, 52, false }, { 'b', 140, 196, 166, false }, { 'L', 180, 255, 210, true }, { 'M', 70, 120, 140, false }, { 'm', 150, 220, 200, false }, { 'O', 255, 214, 100, true } };
static const char* const PET_RABBIT[2][14] = {
    {
        "......kk.kk.....",
        ".....kWkkWk.....",
        ".....kpkkpk.....",
        ".....kpkkWkk....",
        ".....kWkkkWWk...",
        "....kWWYYWWWk...",
        "...kWWeWWWeWk...",
        "...kWWWWnWWWk...",
        "....kWWcWcWk....",
        "...knnnnnnnk....",
        "..kWWWmWWWWWk.T.",
        "..kWWWWWWWWWWkT.",
        "..kffWWWkWWffk..",
        "..kkkkkk.kkkkk..",
    },
    {
        "................",
        "......kk.kk.....",
        ".....kWkkWk.....",
        ".....kpkkpk.....",
        ".....kpkkWkk....",
        "....kWWYYWWWk...",
        "...kWWeWWWeWk...",
        "...kWWWWnWWWk...",
        "....kWWcWcWk....",
        "...knnnnnnnk....",
        "..kWWWmWWWWWk.T.",
        "..kWWWWWWWWWWkT.",
        ".kffWWWWkWWWffk.",
        ".kkkkkkk.kkkkkk.",
    },
};
static const PalEntry PET_RABBIT_PAL[] = { { 'k', 90, 84, 130, false }, { 'W', 234, 230, 248, false }, { 'p', 242, 172, 204, false }, { 'Y', 255, 236, 140, true }, { 'e', 64, 78, 168, false }, { 'n', 50, 58, 124, false }, { 'c', 238, 128, 168, false }, { 'm', 255, 236, 140, true }, { 'f', 232, 184, 206, false }, { 'T', 255, 255, 255, false } };
static const char* const PET_WHALE[2][14] = {
    {
        "................",
        "................",
        "................",
        "kk.....kkkkk....",
        "kBk..kkBBsBBkk..",
        ".kBkkBBBBBBBsBk.",
        "..kBBBsBBBBBBBk.",
        ".kBkBBBBBBBBeBBk",
        "kBk.kBBBBBBBBBBk",
        "kk..kWWWWWWWWWBk",
        ".....kWWWWWWWWk.",
        "......kkfkkkkk..",
        ".........fk.....",
        "................",
    },
    {
        "................",
        "................",
        "................",
        ".......kkkkk....",
        ".....kkBBsBBkk..",
        "kk..kBBBBBBBsBk.",
        "kBkkBBBsBBBBBBk.",
        ".kBkBBBBBBBBeBBk",
        "..kBBBBBBBBBBBBk",
        ".kBkkWWWWWWWWWBk",
        "kBk..kWWWWWWWWk.",
        "kk....kkkfkkkk..",
        "........fk......",
        "................",
    },
};
static const PalEntry PET_WHALE_PAL[] = { { 'k', 20, 24, 60, false }, { 'B', 52, 66, 146, false }, { 's', 255, 248, 196, true }, { 'W', 194, 206, 238, false }, { 'e', 255, 255, 255, false }, { 'f', 84, 104, 194, false } };
static const char* const PET_PHOENIX[2][14] = {
    {
        ".........Y.y....",
        "........kYyk....",
        ".......kPPPk....",
        "......kPPePOb...",
        "......kPPPPkbb..",
        "..y...kPPPk.....",
        ".yOy.kPPPPPk....",
        "yOrPPPPpPPPPk...",
        ".yrPPPPppPPPk...",
        "..yOPPPPpPPk....",
        "...yyPPPPPk.....",
        "..cOrr.kgkg.....",
        ".cCOy...g.g.....",
        "..c.............",
    },
    {
        "........Y.y.....",
        "........kYyk....",
        "..yy...kPPPk....",
        ".yOrr.kPPePOb...",
        "yOrrPPkPPPPkbb..",
        ".yOrPPPPPPk.....",
        "..yPPPPPPPPk....",
        "...PPPPpPPPPk...",
        "....PPPppPPPk...",
        ".....OPPPpPPk...",
        "...yyPPPPPk.....",
        "..cOrr.kgkg.....",
        ".cCOy...g.g.....",
        "..c.............",
    },
};
static const PalEntry PET_PHOENIX_PAL[] = { { 'k', 50, 26, 80, false }, { 'Y', 255, 250, 226, true }, { 'y', 255, 204, 84, true }, { 'P', 132, 72, 204, false }, { 'p', 232, 112, 204, false }, { 'e', 255, 255, 255, false }, { 'O', 255, 132, 64, true }, { 'b', 244, 194, 84, false }, { 'r', 232, 112, 204, false }, { 'c', 120, 232, 255, true }, { 'C', 255, 250, 226, true }, { 'g', 244, 194, 84, false } };
static const char* const GUIDE_SPR[1][24] = {
    {
        "......kkkk......",
        "....kkPPPPkk....",
        "...kPPPPPPPPk...",
        "..kPPPkkkkPPPk..",
        "..kPPkkkkkkPPk..",
        "..kPPkYkkYkPPk..",
        "..kPPkkkkkkPPk..",
        "..kpPPkkkkPPpk..",
        ".kpPPPPGGPPPPpk.",
        ".kpPPPPGGPPPPpk.",
        "kpPPPPPGGPPPPPpk",
        "kpPPpPPGGPPpPPpk",
        "kpPPpPPGGPPpPPpk",
        "kpGGGpPGGPpGGGpk",
        ".kpSSpPGGPpSSpk.",
        ".kpPPPPGGPPPPpk.",
        ".kpPPPPGGPPPPpk.",
        ".kppPPPGGPPPppk.",
        "kppPPPPGGPPPPppk",
        "kdpPPPPGGPPPPpdk",
        "kddpPPPGGPPPpddk",
        "kGGGGGGGGGGGGGGk",
        "kdkdkdkdkdkdkdkk",
        ".k.k.k.k.k.k.k..",
    },
};
static const PalEntry GUIDE_SPR_PAL[] = { { 'k', 16, 8, 26, false }, { 'P', 112, 52, 164, false }, { 'p', 78, 34, 120, false }, { 'd', 54, 22, 86, false }, { 'G', 226, 186, 90, false }, { 'Y', 255, 236, 140, true }, { 'S', 206, 184, 226, false } };

typedef struct { const char* const (*frames)[PET_SPRITE_H]; const PalEntry* pal; int nPal; } PetSprite;
#define PETSPR(n) { n, n##_PAL, (int)(sizeof(n##_PAL) / sizeof(n##_PAL[0])) }
static const PetSprite PET_SPRITES[NUM_PET_SPRITES] = {
    PETSPR(PET_MOLE), PETSPR(PET_BAT), PETSPR(PET_GOLEM),              // Haven       (order = main.c PETS[])
    PETSPR(PET_DRAGON), PETSPR(PET_CRAB), PETSPR(PET_IMP),             // Crimson
    PETSPR(PET_FOX), PETSPR(PET_YETI), PETSPR(PET_OWL),                // Frost
    PETSPR(PET_SHROOM), PETSPR(PET_TOAD), PETSPR(PET_MOTH),            // Fungal
    PETSPR(PET_RABBIT), PETSPR(PET_WHALE), PETSPR(PET_PHOENIX),        // Celestial
};

void drawPetSprite(int pet, float cx, float cy, int anim, bool faceLeft, bool lit) {
    if (pet < 0 || pet >= NUM_PET_SPRITES) return;
    const PetSprite* s = &PET_SPRITES[pet];
    float x = (float)(int)(cx - PET_SPRITE_W / 2), y = (float)(int)(cy - PET_SPRITE_H / 2);
    E(x + 3, y + PET_SPRITE_H - 1, PET_SPRITE_W - 6, 2, 0, 0, 0, 60);      // little shadow
    sprUnlit = !lit;
    drawSprite(s->frames[anim & 1], PET_SPRITE_H, PET_SPRITE_W, s->pal, s->nPal, x, y, 1, faceLeft);
    sprUnlit = false;
}

// ===================================================================
//  Rebirth Room, full art. Dark violet stone, glowing magenta runes,
//  fluted pillars with star braziers on top. Nothing here is lit by
//  the day/night cycle (it's indoors).
// ===================================================================
static void ellipseE(float cx, float cy, float rx, float ry, int r, int g, int b, int a) {
    for (float dy = -ry; dy < ry; dy += 2) {
        float t = (dy + 1.0f) / ry;
        float k = 1.0f - t * t;
        if (k <= 0) continue;
        int hw = (int)(rx * sqrtf(k));
        if (hw > 0) E(cx - hw, cy + dy, hw * 2, 2, r, g, b, a);
    }
}

// 4-point pixel star (size 1 = plus, 2 = long arms)
static void pixStar(float x, float y, int size, int r, int g, int b, int a) {
    x = (float)(int)x; y = (float)(int)y;
    E(x, y, 1, 1, 255, 255, 255, a);
    E(x - size, y, size, 1, r, g, b, a);
    E(x + 1, y, size, 1, r, g, b, a);
    E(x, y - size, 1, size, r, g, b, a);
    E(x, y + 1, 1, size, r, g, b, a);
}

static void roomWall(void) {
    E(0, 0, 400, 150, 14, 8, 24, 255);                       // mortar
    for (int row = 0; row < 9; row++) {
        float y = 4 + row * 16;
        for (int col = -1; col < 14; col++) {
            float x = col * 32 + (row % 2) * 16;
            u32 h = hash32((u32)(row * 131 + col * 17 + 5));
            int v = (int)(h & 15) - 7;
            int r = 42 + v, g = 28 + v / 2, b = 62 + v;
            E(x, y, 31, 15, r, g, b, 255);
            E(x, y, 31, 1, r + 16, g + 12, b + 18, 255);       // top edge catches light
            E(x, y + 14, 31, 1, r - 14, g - 10, b - 16, 255);  // bottom shadow
            {                                                  // grit
                u32 q = hash32(h + 977);
                E(x + 2 + (q % 27), y + 2 + ((q >> 8) % 11), 1 + (q >> 20) % 2, 1, r - 12, g - 9, b - 14, 255);
            }
            if ((h >> 6) % 5 == 0) {                           // hairline crack
                float cx0 = x + 6 + (h >> 10) % 18;
                for (int k = 0; k < 6; k++) E(cx0 + (k % 3 == 2 ? 1 : 0) + k / 3, y + 2 + k * 2, 1, 2, r - 22, g - 16, b - 24, 255);
            }
            if ((h >> 13) % 7 == 0) {                          // violet lichen at the bottom edge
                E(x + 4 + (h >> 16) % 14, y + 12, 6, 2, 84, 52, 110, 255);
                E(x + 6 + (h >> 16) % 14, y + 11, 3, 1, 104, 66, 136, 255);
            }
        }
    }
    for (int i = 0; i < 6; i++) E(0, i * 8, 400, 8, 6, 2, 12, 110 - i * 18);   // darker up in the rafters
    // baseboard trim
    E(0, 138, 400, 4, 78, 58, 104, 255);
    E(0, 138, 400, 1, 110, 88, 140, 255);
    E(0, 142, 400, 8, 30, 20, 46, 255);
    for (int i = 0; i < 20; i++) E(i * 20 + 9, 144, 2, 2, 120, 70, 170, 255);
}

static void roomFloor(void) {
    static const int rowH[4] = { 14, 18, 24, 34 }, tileW[4] = { 38, 46, 56, 70 };
    float y = 150;
    for (int row = 0; row < 4; row++) {
        int h = rowH[row], w = tileW[row];
        float off = (row % 2) ? w / 2 : 0;
        for (int col = -1; col * w < 400 + w; col++) {
            float x = col * w - off + (200 % w);
            u32 q = hash32((u32)(row * 71 + col * 13 + 900));
            int v = (int)(q & 11) - 5;
            int r = 40 + v + row * 3, g = 28 + v / 2 + row * 2, b = 60 + v + row * 3;
            E(x, y, w - 1, h - 1, r, g, b, 255);
            E(x, y, w - 1, 1, r + 18, g + 14, b + 22, 255);
            E(x, y + h - 2, w - 1, 1, r - 12, g - 9, b - 14, 255);
            if ((q >> 5) % 4 == 0) {                         // chipped corner
                E(x + w - 5, y + 1, 3, 2, r - 18, g - 14, b - 20, 255);
            }
            if ((q >> 9) % 3 == 0) {                         // crack
                float cx0 = x + 4 + (q >> 12) % (w - 10);
                for (int k = 0; k < h / 3; k++) E(cx0 + ((k + (q >> 20)) % 3) - 1, y + 2 + k * 2, 2, 1, r - 20, g - 15, b - 22, 255);
            }
            {
                u32 p = hash32(q + 31);
                E(x + 2 + p % (w - 4), y + 2 + (p >> 8) % (h - 4), 1, 1, r - 10, g - 8, b - 12, 255);
            }
        }
        E(0, y + h - 1, 400, 1, 16, 10, 28, 255);           // grout line
        y += h;
    }
    E(0, 150, 400, 4, 0, 0, 0, 70);                          // contact shadow under the trim
}

static void roomPillar(float x, int frame, int idx) {
    // plinth (two steps)
    E(x - 7, 182, 38, 8, 70, 54, 98, 255);
    E(x - 7, 182, 38, 1, 112, 92, 146, 255);
    E(x - 7, 189, 38, 1, 30, 20, 46, 255);
    E(x - 4, 175, 32, 7, 84, 66, 116, 255);
    E(x - 4, 175, 32, 1, 124, 104, 160, 255);
    E(x - 4, 181, 32, 1, 46, 32, 66, 255);
    E(x - 7, 190, 38, 3, 0, 0, 0, 80);                       // shadow on the floor

    // fluted shaft: rounded shading, a groove every 6 px
    static const u8 shade[24] = { 70, 92, 104, 110, 112, 106, 98, 104, 108, 108, 104, 96,
                                  100, 102, 100, 94, 86, 90, 88, 82, 74, 76, 66, 54 };
    for (int c = 0; c < 24; c++) {
        int s = shade[c];
        bool groove = (c % 6 == 5);
        if (groove) s -= 26;
        E(x + c, 64, 1, 111, s * 3 / 4, s * 3 / 5, s, 255);
        if (groove && c < 23) E(x + c + 1, 64, 1, 111, s * 3 / 4 + 22, s * 3 / 5 + 18, s + 30, 120);
    }
    // weathering: chips on the edges, a crack, grime at the foot
    u32 h = hash32((u32)(idx * 7919 + 3));
    for (int k = 0; k < 4; k++) {
        u32 q = hash32(h + k * 101);
        float cy = 70 + q % 100;
        if (k % 2) E(x + 22, cy, 2, 3 + (q >> 8) % 3, 14, 8, 24, 255);
        else       E(x, cy, 2, 2 + (q >> 8) % 4, 14, 8, 24, 255);
    }
    float crx = x + 6 + (h >> 4) % 10, cry = 84 + (h >> 9) % 30;
    for (int k = 0; k < 9; k++) E(crx + (k % 4 == 1 ? 1 : k % 4 == 3 ? -1 : 0), cry + k * 2, 1, 2, 34, 22, 52, 255);
    E(x, 166, 24, 9, 20, 10, 30, 70);
    // glowing rune band
    int p = 140 + (int)(90 * sinf(frame * 0.05f + idx * 1.7f));
    E(x, 106, 24, 2, 44, 30, 64, 255);
    E(x, 114, 24, 2, 44, 30, 64, 255);
    for (int k = 0; k < 4; k++) {
        float gx = x + 2 + k * 6;
        E(gx, 108, 2, 6, p, 70, 230, 255);
        E(gx + 2, 110 + (k % 2) * 2, 2, 2, p, 70, 230, 255);
    }
    E(x - 3, 104, 30, 14, p, 60, 220, 22);

    // capital: necking ring, echinus, abacus
    E(x - 2, 60, 28, 4, 92, 74, 126, 255);
    E(x - 2, 60, 28, 1, 130, 110, 166, 255);
    E(x - 5, 53, 34, 7, 100, 82, 138, 255);
    E(x - 5, 53, 34, 1, 140, 120, 178, 255);
    E(x - 5, 59, 34, 1, 54, 40, 76, 255);
    E(x - 8, 46, 40, 7, 88, 70, 122, 255);
    E(x - 8, 46, 40, 1, 132, 112, 170, 255);
    E(x - 8, 52, 40, 1, 40, 28, 58, 255);
    E(x - 5, 55, 3, 3, 64, 48, 90, 255);                     // volute curls
    E(x + 26, 55, 3, 3, 64, 48, 90, 255);

    // iron brazier bowl on top with a dim ember glow
    float bx = x + 2;
    E(bx, 40, 20, 2, 70, 66, 80, 255);
    E(bx + 1, 42, 18, 3, 46, 42, 54, 255);
    E(bx + 4, 45, 12, 1, 34, 30, 40, 255);
    int ember = 120 + (int)(60 * sinf(frame * 0.09f + idx));
    E(bx + 3, 39, 14, 2, ember, 70, 200, 255);
    glow(x + 12, 36, 14, 180, 90, 255, 70);

    // star motes rising from the bowl: slow, twinkly, a bit dusty
    for (int k = 0; k < 6; k++) {
        u32 q = hash32((u32)(idx * 53 + k * 7));
        int life = 110 + q % 50;
        int t = (frame + (int)(q >> 8) % life) % life;
        float f = (float)t / life;
        float sx = x + 12 + ((int)(q >> 4) % 13 - 6) * (0.3f + f) + 3.0f * sinf(frame * 0.04f + k * 1.9f);
        float sy = 38 - t * 0.42f;
        int a = (int)(255 * (f < 0.15f ? f / 0.15f : 1.0f - (f - 0.15f) / 0.85f));
        bool twinkle = ((frame / 7 + k + idx) % 5) == 0;
        if (q & 1) pixStar(sx, sy, twinkle ? 1 : 2, 230, 190, 255, a);
        else if (q & 2) pixStar(sx, sy, 1, 255, 220, 160, a * 3 / 4);
        else E((float)(int)sx, (float)(int)sy, 1, 1, 170, 150, 190, a / 2);   // dust speck
    }
}

static void roomTorch(float x, int frame, int idx) {
    E(x - 3, 106, 12, 16, 36, 30, 44, 255);                 // iron wall plate
    E(x - 3, 106, 12, 1, 70, 62, 84, 255);
    E(x - 2, 108, 1, 1, 120, 110, 130, 255);
    E(x + 7, 108, 1, 1, 120, 110, 130, 255);
    E(x - 2, 119, 1, 1, 120, 110, 130, 255);
    E(x + 7, 119, 1, 1, 120, 110, 130, 255);
    E(x + 1, 96, 4, 14, 96, 64, 40, 255);                    // handle
    E(x + 1, 96, 1, 14, 130, 92, 60, 255);
    E(x - 2, 92, 10, 5, 60, 54, 70, 255);                    // cup
    E(x - 2, 92, 10, 1, 100, 92, 112, 255);
    int f = (frame / 5 + idx) % 3;
    glow(x + 3, 84, 20, 255, 140, 60, 80);
    E(x - 1, 84 - f, 8, 8 + f, 230, 90, 30, 255);
    E(x, 80 - f * 2, 6, 6, 255, 150, 40, 255);
    E(x + 1, 76 - f * 2, 4, 6, 255, 200, 80, 255);
    E(x + 2, 72 - f * 2 - (f == 1), 2, 4, 255, 240, 170, 255);
    E(x + 2, 86, 2, 4, 255, 250, 220, 255);
}

static void roomRuneCircle(int frame) {
    float cx = 200, cy = 175;
    int p = 150 + (int)(90 * sinf(frame * 0.06f));
    ellipseE(cx, cy, 84, 28, p, 60, 220, 26);               // aura on the floor
    ellipseE(cx, cy, 72, 23, 54, 22, 86, 255);              // outer stone lip
    ellipseE(cx, cy, 69, 22, p, 50, 210, 255);              // outer ring
    ellipseE(cx, cy, 65, 20, 30, 14, 48, 255);
    ellipseE(cx, cy, 48, 15, p * 3 / 4, 40, 180, 255);      // inner ring
    ellipseE(cx, cy, 45, 14, 38, 18, 60, 255);
    // runes around the ring
    for (int k = 0; k < 10; k++) {
        float ang = k * 0.6283f + frame * 0.004f;
        float rx = cx + 56 * cosf(ang), ry = cy + 17.5f * sinf(ang);
        int a = 140 + (int)(115 * sinf(frame * 0.08f + k));
        E((float)(int)rx - 1, (float)(int)ry - 2, 2, 4, 255, 170, 255, a);
        E((float)(int)rx + (k % 2 ? 1 : -2), (float)(int)ry - 2 + (k % 3), 2, 1, 255, 170, 255, a);
    }
    // center sigil: a big 4-point star
    int s = 190 + (int)(60 * sinf(frame * 0.1f));
    E(cx - 14, cy - 1, 28, 2, s, 110, 255, 255);
    E(cx - 1, cy - 9, 2, 18, s, 110, 255, 255);
    E(cx - 6, cy - 3, 12, 6, s, 110, 255, 255);
    E(cx - 3, cy - 5, 6, 10, s, 110, 255, 255);
    E(cx - 2, cy - 2, 4, 4, 255, 240, 255, 255);
}

static void roomGem(float x, float y, int frame, int k) {
    // a faceted floating crystal, 10 x 16
    static const u8 widths[8] = { 2, 4, 6, 8, 10, 8, 6, 4 };
    glow(x + 5, y + 8, 14, 220, 120, 255, 60);
    for (int i = 0; i < 8; i++) {
        int w = widths[i];
        float rx = x + 5 - w / 2;
        E(rx, y + i * 2, w, 2, 200, 120, 250, 255);
        E(rx, y + i * 2, w / 2, 2, 236, 170, 255, 255);     // lit facet
        E(rx + w - 1, y + i * 2, 1, 2, 130, 60, 190, 255);  // dark edge
    }
    E(x + 4, y + 10, 2, 6, 150, 70, 210, 255);              // lower point
    if ((frame / 9 + k * 3) % 8 == 0) pixStar(x + 3, y + 4, 2, 255, 255, 255, 255);
    else E(x + 3, y + 4, 2, 2, 255, 255, 255, 230);
    int sh = (int)(40 - (y - 112) * 2);
    E(x + 1, 150 + 2, 8, 2, 0, 0, 0, sh < 10 ? 10 : sh);   // shadow far below (on the wall line)
}

void drawRebirthRoomTop(int frame) {
    roomWall();
    roomFloor();
    drawRebirthRoomBackdrop(frame);                          // light shafts, banners, carpet, mist
    roomRuneCircle(frame);
    static const float px[4] = { 30, 110, 270, 350 };
    for (int i = 0; i < 4; i++) roomPillar(px[i], frame, i);
    roomTorch(70, frame, 0);
    roomTorch(330, frame, 1);
    for (int i = 0; i < 3; i++)
        roomGem(155 + i * 40, 114 + 8.0f * sinf(frame * 0.05f + i * 2.0f), frame, i);
    // faint star dust drifting through the whole room
    for (int k = 0; k < 18; k++) {
        u32 q = hash32((u32)(k * 389 + 11));
        float x = fmodf((float)(q % 400) + frame * (0.05f + (q >> 9) % 5 * 0.02f), 400.0f);
        float y = fmodf((float)((q >> 12) % 200) - frame * 0.08f, 200.0f) + 4;
        if (y < 4) y += 200;
        int a = 60 + (int)(60 * sinf(frame * 0.05f + k * 2.3f));
        if (k % 4 == 0) pixStar(x, y, 1, 200, 170, 240, a);
        else E((float)(int)x, (float)(int)y, 1, 1, 200, 180, 230, a);
    }
}

// ---- bottom screen (top-down view of the room) ----
static void roomBottomTorch(float x, float y, int frame, int idx) {
    int f = (frame / 5 + idx) % 3;
    glow(x + 5, y, 16, 255, 140, 60, 70);
    E(x + 2, y + 6, 6, 12, 36, 30, 44, 255);
    E(x + 3, y + 8, 4, 10, 96, 64, 40, 255);
    E(x, y + 2, 10, 4, 60, 54, 70, 255);
    E(x + 1, y - 4 - f, 8, 6 + f, 230, 90, 30, 255);
    E(x + 2, y - 7 - f, 6, 5, 255, 160, 50, 255);
    E(x + 4, y - 9 - f, 2, 4, 255, 240, 170, 255);
}

void drawRebirthRoomBottom(int frame) {
    // flagstone floor, 20 x 20 tiles
    E(0, 0, 320, 240, 14, 8, 24, 255);
    for (int ty = 0; ty < 12; ty++)
        for (int tx = 0; tx < 16; tx++) {
            u32 q = hash32((u32)(ty * 37 + tx * 101 + 4242));
            int v = (int)(q & 11) - 5;
            int r = 38 + v, g = 26 + v / 2, b = 56 + v;
            float x = tx * 20, y = ty * 20;
            E(x, y, 19, 19, r, g, b, 255);
            E(x, y, 19, 1, r + 14, g + 10, b + 18, 255);
            E(x, y + 18, 19, 1, r - 12, g - 9, b - 14, 255);
            if ((q >> 6) % 5 == 0) for (int k = 0; k < 5; k++) E(x + 5 + (q >> 12) % 8 + (k % 2), y + 3 + k * 3, 1, 3, r - 18, g - 13, b - 20, 255);
            if ((q >> 10) % 4 == 0) E(x + 2 + (q >> 14) % 13, y + 2 + (q >> 18) % 13, 3, 2, r - 9, g - 7, b - 11, 255);
        }
    // stone walls on both sides
    for (int s = 0; s < 2; s++) {
        float x0 = s ? 302 : 0;
        E(x0, 0, 18, 240, 52, 36, 74, 255);
        for (int row = 0; row < 16; row++) {
            u32 q = hash32((u32)(row * 19 + s * 7 + 77));
            int v = (int)(q & 7) - 3;
            float y = row * 15 + (s ? 7 : 0);
            E(x0 + 1, y + 1, 16, 13, 62 + v, 44 + v, 88 + v, 255);
            E(x0 + 1, y + 1, 16, 1, 90, 70, 120, 255);
        }
        E(s ? 302 : 17, 0, 1, 240, 24, 14, 38, 255);
        E(s ? 296 : 18, 0, 6, 240, 0, 0, 0, 60);              // shadow cast onto the floor
    }
    static const float ty[2] = { 90, 160 };
    for (int i = 0; i < 2; i++) {
        roomBottomTorch(4, ty[i], frame, i);
        roomBottomTorch(306, ty[i], frame, i + 1);
    }

    // stepped stone dais
    E(96, 24, 128, 50, 40, 28, 60, 255);
    E(100, 26, 120, 44, 72, 56, 102, 255);
    E(100, 26, 120, 1, 112, 92, 146, 255);
    E(104, 30, 112, 34, 84, 66, 118, 255);
    E(104, 30, 112, 1, 124, 104, 160, 255);
    E(104, 63, 112, 1, 50, 36, 72, 255);
    int p = 140 + (int)(90 * sinf(frame * 0.06f));
    for (int k = 0; k < 9; k++) E(108 + k * 12, 66, 6, 2, p, 70, 230, 255);   // rune line on the front step
    E(96, 74, 128, 3, 0, 0, 0, 70);

    // red carpet with a gold diamond pattern
    E(130, 74, 60, 166, 230, 190, 60, 255);
    E(132, 74, 56, 166, 150, 20, 30, 255);
    E(134, 74, 1, 166, 120, 14, 24, 255);
    E(185, 74, 1, 166, 120, 14, 24, 255);
    for (int i = 0; i < 8; i++) {
        float cy = 90 + i * 20;
        E(158, cy - 4, 4, 2, 200, 150, 50, 255);
        E(156, cy - 2, 8, 2, 200, 150, 50, 255);
        E(158, cy, 4, 2, 200, 150, 50, 255);
        E(159, cy - 2, 2, 2, 120, 14, 24, 255);
        E(138, cy + 8, 44, 1, 120, 14, 24, 255);
    }

    // the guide: hooded robe, glowing eyes, a star orb hovering above
    float bob = 2.0f * sinf(frame * 0.07f);
    E(146, 64, 28, 4, 0, 0, 0, 80);
    sprUnlit = true;
    drawSprite(GUIDE_SPR[0], 24, 16, GUIDE_SPR_PAL, (int)(sizeof(GUIDE_SPR_PAL) / sizeof(GUIDE_SPR_PAL[0])), 144, 18, 2, false);
    sprUnlit = false;
    glow(160, 10 + bob, 10, 220, 140, 255, 90);
    E(157, 7 + bob, 6, 6, 220, 140, 255, 255);
    E(158, 8 + bob, 2, 2, 255, 255, 255, 255);
    pixStar(160, 10 + bob, (frame / 10) % 2 ? 4 : 3, 255, 220, 255, 200);

    // dust motes
    for (int k = 0; k < 10; k++) {
        u32 q = hash32((u32)(k * 613 + 5));
        float x = 20 + (q % 280) + 4.0f * sinf(frame * 0.02f + k);
        float y = fmodf((float)((q >> 10) % 240) - frame * 0.1f, 240.0f);
        if (y < 0) y += 240;
        E((float)(int)x, (float)(int)y, 1, 1, 200, 170, 240, 50 + (int)(40 * sinf(frame * 0.07f + k)));
    }
}

// The miner as seen on the room's bottom screen (unlit, faces where you walk)
void drawRoomPlayer(float x, float y, int frame) {
    static float lastX = -1, lastY = -1;
    static bool faceLeft;
    static int walkT;
    bool walking = lastX >= 0 && (fabsf(x - lastX) > 0.1f || fabsf(y - lastY) > 0.1f);
    if (walking) { if (fabsf(x - lastX) > 0.1f) faceLeft = x < lastX; walkT++; }
    lastX = x; lastY = y;
    int legs = walking ? (walkT / 6) % 2 : 0;
    float left = (float)(int)(x - 6), top = (float)(int)(y - 13);
    E(left + 1, top + 20, 10, 2, 0, 0, 0, 80);
    sprUnlit = true;
    drawMinerLook(left, top, 1, legs, faceLeft, 0, lookChar, lookHat, lookOutfit);
    sprUnlit = false;
}

// The 3D Rebirth Room seen from above (chase: the bottom screen must match the
// 3D room, not the old 2D one). Same layout as room3d.c, one unit = RMAP_S px:
// the door and its portal at the bottom, the hall with its four pairs of fluted
// pillars, wall torches and banners, the rune circle under the ceiling opening
// (light shafts, three floating crystals), the red carpet, and the two-step dais
// with the guide at the top. Keep the numbers in step with room3d.c.
#define RM_X(lx) (RMAP_CX + (lx) * RMAP_S)
#define RM_Y(lz) (RMAP_DOOR_Y + (lz) * RMAP_S)
static void rmRing(float cx, float cy, float rad, int r, int g, int b, int a, int dots) {
    for (int i = 0; i < dots; i++) {
        float t = i * 6.2831853f / dots;
        E((float)(int)(cx + cosf(t) * rad) - 1, (float)(int)(cy + sinf(t) * rad) - 1, 2, 2, r, g, b, a);
    }
}
void drawRebirthRoomMap3d(int frame) {
    const float W = 6.0f, LEN = 26.0f;
    const float x0 = RM_X(-W), x1 = RM_X(W), yTop = RM_Y(-LEN), yDoor = RM_Y(0);
    // outside the room: the dark rock with a few faint stars of the night sky
    E(0, 0, 320, 240, 8, 4, 16, 255);
    for (int k = 0; k < 26; k++) {
        u32 q = hash32((u32)(k * 977 + 31));
        float sx = (q % 320), sy = ((q >> 9) % 240);
        if (sx > x0 - 10 && sx < x1 + 10) continue;
        E(sx, sy, 1, 1, 170, 140, 220, 40 + (int)(30 * sinf(frame * 0.05f + k)));
    }
    // flagstone floor, one stone per unit, staggered every other row
    E(x0, yTop, x1 - x0, yDoor - yTop, 18, 10, 30, 255);
    for (int row = 0; row < (int)LEN; row++) {
        float y = RM_Y(-LEN + row);
        for (int col = -1; col < (int)(2 * W) + 1; col++) {
            float x = x0 + col * RMAP_S + ((row & 1) ? RMAP_S * 0.5f : 0);
            float xa = x < x0 ? x0 : x, xb = x + RMAP_S - 1 > x1 ? x1 : x + RMAP_S - 1;
            if (xb <= xa) continue;
            u32 q = hash32((u32)(row * 53 + col * 101 + 909));
            int v = (int)(q & 7) - 3;
            E(xa, y, xb - xa, RMAP_S - 1, 40 + v, 28 + v / 2, 60 + v, 255);
            E(xa, y, xb - xa, 1, 52 + v, 38 + v, 76 + v, 255);
        }
    }
    // walls: purple brick, 6 px thick, door wall with the portal opening
    const float T = 6;
    for (int s2 = 0; s2 < 2; s2++) {
        float wx = s2 ? x1 : x0 - T;
        E(wx, yTop - T, T, yDoor - yTop + 2 * T, 52, 36, 74, 255);
        for (int b = 0; b < 30; b++) E(wx + 1, yTop - T + 1 + b * 8 + (s2 ? 4 : 0), T - 2, 7, 64, 46, 90, 255);
        E(s2 ? x1 : x0, yTop, 3, yDoor - yTop, 0, 0, 0, 70);   // shadow cast onto the floor
        if (s2) E(x1 - 3, yTop, 3, yDoor - yTop, 0, 0, 0, 70);
    }
    E(x0 - T, yTop - T, x1 - x0 + 2 * T, T, 52, 36, 74, 255);
    for (int b = 0; b < 15; b++) E(x0 - T + 1 + b * 8, yTop - T + 1, 7, T - 2, 64, 46, 90, 255);
    E(x0, yTop, x1 - x0, 3, 0, 0, 0, 80);
    E(x0 - T, yDoor, x1 - x0 + 2 * T, T, 52, 36, 74, 255);
    for (int b = 0; b < 15; b++) E(x0 - T + 1 + b * 8, yDoor + 1, 7, T - 2, 64, 46, 90, 255);

    // the ceiling opening over the rune circle: moonlight falling on the floor
    const float CZ = -16.0f, CR = 3.0f, HOLE = 2.0f;
    float ccx = RM_X(0), ccy = RM_Y(CZ);
    int sh = 26 + (int)(10 * sinf(frame * 0.03f));
    E(RM_X(-HOLE), RM_Y(CZ - HOLE), HOLE * 2 * RMAP_S, HOLE * 2 * RMAP_S, 120, 90, 200, sh);
    for (int k = 0; k < 4; k++)                               // the shafts' streaks
        E(RM_X(-HOLE + 0.5f + k), RM_Y(CZ - HOLE), 2, HOLE * 2 * RMAP_S, 200, 170, 255, sh / 2);

    // red carpet with gold edges and diamonds, door -> dais
    const float CHW = 1.4f, D1 = -20.6f, D2 = -21.4f;
    float cy0 = RM_Y(D1), cy1 = yDoor;
    E(RM_X(-CHW), cy0, CHW * 2 * RMAP_S, cy1 - cy0, 230, 190, 60, 255);
    E(RM_X(-CHW) + 2, cy0, CHW * 2 * RMAP_S - 4, cy1 - cy0, 150, 20, 30, 255);
    for (float z = -1.5f; z > D1 + 0.5f; z -= 2.0f) {
        float dy = RM_Y(z);
        if (fabsf(z - CZ) < CR + 0.3f) continue;              // the circle covers it there
        E(ccx - 1, dy - 3, 2, 2, 210, 160, 60, 255);
        E(ccx - 3, dy - 1, 6, 2, 210, 160, 60, 255);
        E(ccx - 1, dy + 1, 2, 2, 210, 160, 60, 255);
    }

    // the rune circle: stone disc, two glowing rings, runes, three crystals orbiting
    discE(ccx, ccy, (int)(CR * RMAP_S), 34, 22, 52, 255);
    int pr = 150 + (int)(80 * sinf(frame * 0.06f));
    rmRing(ccx, ccy, CR * RMAP_S - 2, pr, 80, 240, 255, 64);
    rmRing(ccx, ccy, CR * RMAP_S * 0.62f, pr, 90, 245, 200, 40);
    for (int k = 0; k < 10; k++) {                            // runes between the rings: the same 10 runes, angle,
        float t = k * 0.6283f + frame * 0.004f;               // radius, turning direction and pulse as room3d.c buildCircleFx
        float rr = CR * RMAP_S * 0.745f;
        int ra = 140 + (int)(115 * sinf(frame * 0.08f + k));
        E((float)(int)(ccx + sinf(t) * rr) - 1, (float)(int)(ccy + cosf(t) * rr) - 2, 3, 4, 220, 150, 255, ra);
    }
    glow(ccx, ccy, 12, 200, 140, 255, 70 + pr / 4);
    for (int k = 0; k < 3; k++) {                             // the three floating crystals: in a row across the circle,
        float qx = ccx + (-1.4f + k * 1.4f) * RMAP_S, qy = ccy;   // each spinning in place (room3d.c buildCircleFx)
        float spin = frame * 0.02f + k * 1.3f;
        int wid = fabsf(cosf(spin)) > 0.5f ? 4 : 2;           // seen from above, the turning gem narrows and widens
        int bob = 70 + (int)(40 * sinf(frame * 0.05f + k * 2.0f));
        glow(qx, qy, 6, 220, 140, 255, bob);
        E((float)(int)qx - wid / 2, (float)(int)qy - 3, wid, 6, 236, 190, 255, 255);
        E((float)(int)qx, (float)(int)qy - 2, 1, 2, 255, 255, 255, 255);
    }


    // the dais: two stone steps, rune line on the upper step's front
    const float D1HW = 4.6f, D2HW = 3.8f;
    E(RM_X(-D1HW), yTop, D1HW * 2 * RMAP_S, cy0 - yTop, 72, 56, 102, 255);
    E(RM_X(-D1HW), cy0 - 1, D1HW * 2 * RMAP_S, 1, 112, 92, 146, 255);
    E(RM_X(-D2HW), yTop, D2HW * 2 * RMAP_S, RM_Y(D2) - yTop, 88, 70, 124, 255);
    E(RM_X(-D2HW), RM_Y(D2) - 1, D2HW * 2 * RMAP_S, 1, 130, 110, 166, 255);
    E(RM_X(-D1HW), cy0, D1HW * 2 * RMAP_S, 2, 0, 0, 0, 80);
    for (int k = 0; k < 9; k++) E(RM_X(-D2HW) + 4 + k * 7.5f, RM_Y(D2) + 1, 4, 1, pr, 70, 230, 255);
    E(RM_X(-CHW), yTop, CHW * 2 * RMAP_S, cy0 - yTop, 230, 190, 60, 255);       // carpet up the steps
    E(RM_X(-CHW) + 2, yTop, CHW * 2 * RMAP_S - 4, cy0 - yTop, 150, 20, 30, 255);

    // banners (side walls and back wall) and wall torches
    static const float BAN[4][2] = { { -6.0f, -10.25f }, { 6.0f, -10.25f }, { -3.1f, -26.0f }, { 3.1f, -26.0f } };
    for (int i = 0; i < 4; i++) {
        float bx = RM_X(BAN[i][0]), by = RM_Y(BAN[i][1]);
        if (i < 2) { E(bx - 2, by - 6, 4, 12, 120, 40, 140, 255); E(bx - 2, by - 6, 4, 1, 230, 190, 80, 255); E(bx - 1, by + 4, 2, 2, 230, 150, 255, 255); }
        else       { E(bx - 6, by - 2, 12, 4, 120, 40, 140, 255); E(bx - 6, by - 2, 12, 1, 230, 190, 80, 255); E(bx - 1, by - 1, 2, 2, 230, 150, 255, 255); }
    }
    static const float TOR[8][2] = { { -6, -5.75f }, { -6, -15 }, { 6, -5.75f }, { 6, -15 }, { -5, -26 }, { 5, -26 }, { -2.75f, 0 }, { 2.75f, 0 } };
    for (int i = 0; i < 8; i++) {
        float tx = RM_X(TOR[i][0]), ty = RM_Y(TOR[i][1]);
        int f = (frame / 6 + i) % 3;
        glow(tx, ty, 10, 255, 140, 60, 60);
        E(tx - 2, ty - 2, 4, 4, 60, 54, 70, 255);
        E(tx - 1 - (f == 1), ty - 1, 2 + (f == 1), 2, 255, 160 + f * 30, 50, 255);
        E(tx, ty, 1, 1, 255, 240, 170, 255);
    }

    // the fluted pillars: square plinth, round shaft, rune band, star brazier on top
    static const float PZ[4] = { -3.5f, -8.0f, -12.5f, -17.5f };
    for (int i = 0; i < 4; i++)
        for (int s2 = 0; s2 < 2; s2++) {
            float px = RM_X(s2 ? 4.1f : -4.1f), py = RM_Y(PZ[i]);
            float ph = 0.62f * RMAP_S;
            E(px - ph + 2, py - ph + 2, ph * 2, ph * 2, 0, 0, 0, 90);                  // shadow
            E(px - ph, py - ph, ph * 2, ph * 2, 74, 58, 104, 255);
            E(px - ph, py - ph, ph * 2, 1, 120, 100, 156, 255);
            discE(px, py, 4, 110, 92, 146, 255);
            rmRing(px, py, 4.5f, 60 + pr / 3, 90, 230, 255, 12);
            int fl = (frame / 5 + i * 3 + s2) % 3;
            glow(px, py, 7, 200, 120, 255, 60);
            E(px - 1, py - 1 - (fl == 2), 2, 2 + (fl == 2), 240, 170, 255, 255);
        }

    // the guide on the dais, star orb hovering above
    float bob = 1.0f * sinf(frame * 0.07f);
    float gx = RM_X(0), gy = RM_Y(-23.3f);
    E(gx - 7, gy + 8, 14, 3, 0, 0, 0, 90);
    sprUnlit = true;
    drawSprite(GUIDE_SPR[0], 24, 16, GUIDE_SPR_PAL, (int)(sizeof(GUIDE_SPR_PAL) / sizeof(GUIDE_SPR_PAL[0])), gx - 8, gy - 14, 1, false);
    sprUnlit = false;
    glow(gx, gy - 18 + bob, 6, 220, 140, 255, 90);
    E(gx - 2, gy - 20 + bob, 4, 4, 220, 140, 255, 255);
    E(gx - 1, gy - 19 + bob, 1, 1, 255, 255, 255, 255);

    // the exit portal in the door wall
    float pxc = RM_X(0), pyc = yDoor + 1;
    glow(pxc, pyc, 16, 160, 90, 255, 90);
    ellipseE(pxc, pyc, 1.3f * RMAP_S, 4, 70, 30, 140, 255);
    ellipseE(pxc, pyc, 1.3f * RMAP_S - 3, 2, 190, 130, 255, 255);
    for (int k = 0; k < 4; k++) {
        float t = frame * 0.08f + k * 1.5708f;
        E((float)(int)(pxc + cosf(t) * 9), (float)(int)(pyc + sinf(t) * 2), 1, 1, 255, 230, 255, 255);
    }
    // the Star Altar against the left wall, drawn last so the banner never hides it
    // (room3d.c ALTAR_X/ALTAR_Z: keep in step): stone steps, gold-rimmed bowl, star crystal, a soft glow
    {
        const float AX = -5.2f, AZ = -10.25f;
        E(RM_X(AX - 0.8f), RM_Y(AZ - 0.95f) + 2, 1.65f * RMAP_S + 1, 1.9f * RMAP_S, 0, 0, 0, 90);      // shadow
        E(RM_X(AX - 0.8f), RM_Y(AZ - 0.95f), 1.65f * RMAP_S, 1.9f * RMAP_S, 70, 54, 96, 255);          // lower step
        E(RM_X(AX - 0.8f), RM_Y(AZ - 0.95f), 1.65f * RMAP_S, 1, 104, 84, 136, 255);
        E(RM_X(AX - 0.7f), RM_Y(AZ - 0.78f), 1.38f * RMAP_S, 1.56f * RMAP_S, 88, 70, 118, 255);        // upper step
        E(RM_X(AX - 0.7f), RM_Y(AZ - 0.78f), 1.38f * RMAP_S, 1, 120, 100, 150, 255);
        discE(RM_X(AX), RM_Y(AZ), (int)(0.78f * RMAP_S), 220, 180, 90, 255);   // gold rim
        discE(RM_X(AX), RM_Y(AZ), (int)(0.62f * RMAP_S), 70, 52, 96, 255);
        int ap = 150 + (int)(90 * sinf(frame * 0.09f));
        glow(RM_X(AX), RM_Y(AZ), 9, 200, 150, 255, ap / 3);
        E(RM_X(AX), RM_Y(AZ) - 4, 1, 4, 240, 222, 255, 255);                    // the Star Shard: long point down, a heart of gold
        E(RM_X(AX) - 3, RM_Y(AZ), 3, 1, 214, 176, 255, 255);
        E(RM_X(AX) + 1, RM_Y(AZ), 3, 1, 150, 92, 232, 255);
        E(RM_X(AX) - 1, RM_Y(AZ) - 1, 3, 3, 184, 126, 255, 255);
        E(RM_X(AX), RM_Y(AZ) + 2, 1, 4, 140, 84, 224, 255);
        E(RM_X(AX), RM_Y(AZ), 1, 1, 255, 226, 120, 255);
    }

}

// A co-op teammate on the room map: their own Wardrobe look (character, hat,
// outfit), facing where they look,
// legs walking while they move. slot 0..3.
void drawRoomMate(int slot, float x, float y, float yaw, int frame, const int look[4]) {
    static float lastX[4] = { -1, -1, -1, -1 }, lastY[4];
    static int walkT[4];
    slot &= 3;
    bool walking = lastX[slot] >= 0 && (fabsf(x - lastX[slot]) > 0.1f || fabsf(y - lastY[slot]) > 0.1f);
    if (walking) walkT[slot]++;
    lastX[slot] = x; lastY[slot] = y;
    bool faceLeft = sinf(yaw) > 0.0f;                         // forward = (-sin yaw, -cos yaw): -x is left on the map
    int legs = walking ? (walkT[slot] / 6) % 2 : 0;
    float left = (float)(int)(x - 6), top = (float)(int)(y - 13);
    E(left + 1, top + 20, 10, 2, 0, 0, 0, 80);
    bool was = sprUnlit;
    sprUnlit = true;
    drawMinerLook(left, top, 1, legs, faceLeft, 0, look[0], look[1], look[2]);
    sprUnlit = was;
}

// Quest Board (110 px wide, stands on the Hall of Fame plot): a roofed
// wooden notice board with three quest notes pinned to it. ready = a
// quest is finished and waiting to be claimed (a gold "!" bobs above it).
void drawQuestBoard(float x0, int frame, bool ready) {
    R(x0, 186, 110, 5, 118, 84, 54);                  // packed dirt
    R(x0 + 4, 186, 102, 1, 132, 96, 62);
    // posts
    R(x0 + 12, 120, 7, 70, 98, 64, 38);
    R(x0 + 91, 120, 7, 70, 98, 64, 38);
    R(x0 + 12, 120, 2, 70, 120, 82, 50);
    R(x0 + 91, 120, 2, 70, 120, 82, 50);
    // roof
    R(x0 - 2, 108, 114, 5, 122, 52, 40);
    R(x0 + 2, 104, 106, 4, 142, 64, 48);
    R(x0 + 8, 100, 94, 4, 160, 76, 56);
    R(x0 - 2, 112, 114, 2, 86, 36, 28);
    // board
    R(x0 + 6, 116, 98, 52, 120, 82, 48);              // frame
    R(x0 + 10, 120, 90, 44, 168, 128, 82);            // cork-ish planks
    for (int i = 0; i < 4; i++) R(x0 + 10, 130 + i * 11, 90, 1, 148, 110, 68);
    // three notes, each slightly crooked, with a red pin
    for (int i = 0; i < 3; i++) {
        float nx = x0 + 16 + i * 28, ny = 124 + (i == 1 ? 3 : 0);
        R(nx + 1, ny + 1, 22, 30, 110, 80, 50);       // shadow
        R(nx, ny, 22, 30, 236, 224, 190);
        R(nx, ny + 28, 22, 2, 214, 200, 160);
        for (int l = 0; l < 4; l++) R(nx + 3, ny + 8 + l * 5, (l == 3) ? 10 : 16, 1, 120, 104, 90);
        R(nx + 3, ny + 3, 8, 2, 170, 60, 50);         // little heading
        R(nx + 10, ny - 1, 3, 3, 210, 40, 40);        // pin
    }
    // tiny crate and a shovel leaning on the right post
    R(x0 + 100, 176, 12, 12, 140, 98, 56);
    R(x0 + 100, 176, 12, 2, 166, 120, 72);
    R(x0 + 105, 176, 2, 12, 112, 76, 44);
    R(x0 + 2, 150, 2, 38, 120, 84, 50);
    R(x0 - 1, 184, 8, 5, 150, 150, 160);
    // lantern for reading at night
    R(x0 + 52, 168, 6, 3, 60, 56, 64);
    float n = night();
    if (n > 0.05f) {
        glow(x0 + 55, 175, 12, 255, 210, 120, (int)(80 * n));
        E(x0 + 53, 171, 4, 4, 255, 236, 160, 80 + (int)(175 * n));
    } else R(x0 + 53, 171, 4, 4, 120, 110, 90);
    if (ready) {                                      // gold "!" bobbing over the roof
        float by = 62 + 2.0f * sinf(frame * 0.12f);
        glow(x0 + 55, by + 7, 10, 255, 210, 80, 90);
        E(x0 + 53, by, 4, 10, 255, 214, 70, 255);
        E(x0 + 53, by + 12, 4, 3, 255, 214, 70, 255);
        E(x0 + 53, by, 1, 10, 255, 250, 200, 255);
    }
}

// ===================================================================
//  Depth view (top screen while you mine): a cross-section of the world
//  that follows you down, floor by floor. Near the top you see the sky
//  and the mine's headframe; deeper, the rock layers change with the
//  theme of each floor, and unexplored rock below you fades to black.
// ===================================================================
#define DV_FLOOR_PX   DEPTH_FLOOR_PX
#define DV_FEET_Y     158          // screen y of the floor you stand on
#define DV_SHAFT_X0   184
#define DV_SHAFT_X1   216
#define DV_ROOM_X0    132
#define DV_ROOM_X1    268
#define DV_ROOM_H     30

static float dvCamY(const DepthView* v) { return v->scroll * DV_FLOOR_PX - DV_FEET_Y; }
float depthFloorScreenY(const DepthView* v, int floor) { return floor * DV_FLOOR_PX - dvCamY(v); }

static void dvMiner(float x, float feetY, int frame, bool mining) {
    float left = x - 6, top = feetY - 21;
    bool was = sprUnlit;
    sprUnlit = true;                                   // underground: no sun or moon light
    // pickaxe: raised, then striking the rock face to the right
    bool up = !mining || (frame / 7) % 2 == 0;
    drawMinerLook(left, top, 1, 0, false, up ? 1 : 2, lookChar, lookHat, lookOutfit);
    sprUnlit = was;
    if (mining && !up && (frame % 7) < 3) {           // chips fly off the rock
        E(left + 22, top + 10, 2, 2, 255, 230, 160, 255);
        E(left + 24, top + 15, 2, 2, 255, 230, 160, 200);
    }
}

static void dvCart(float x, float y, bool loaded, const DepthView* v, int frame) {
    E(x, y, 14, 9, 70, 52, 36, 255);                      // wooden box
    E(x + 1, y + 1, 12, 7, 118, 84, 52, 255);
    E(x, y + 3, 14, 1, 160, 160, 170, 255);               // iron band
    E(x, y, 14, 1, 180, 180, 190, 255);
    if (loaded) {
        for (int i = 0; i < 4; i++) {
            u8 rgb[3] = { 200, 200, 200 };
            if (v->oreColorAt) v->oreColorAt(v->floor, hash32(i * 13 + frame / 600), rgb);
            E(x + 1 + i * 3, y - 3 + (i % 2), 4, 4, rgb[0], rgb[1], rgb[2], 255);
        }
    }
    E(x + 1, y + 9, 4, 4, 40, 40, 46, 255);               // wheels
    E(x + 9, y + 9, 4, 4, 40, 40, 46, 255);
    E(x + 2, y + 10, 2, 2, 120, 120, 130, 255);
    E(x + 10, y + 10, 2, 2, 120, 120, 130, 255);
}

// one cavern pocket: a rounded blob of back wall with themed decoration
static void dvCavern(int theme, float x, float y, int w, int h, u32 seed, int frame) {
    const Theme* t = &THEMES[theme];
    C(x + 4, y, w - 8, h, t->empty);
    C(x, y + 3, w, h - 6, t->empty);
    C(x + 4, y, w - 8, 1, t->dark);
    C(x + 4, y + h - 1, w - 8, 1, t->light);
    const u8* a = t->acc;
    switch (theme) {
    case THEME_TOPSOIL:          // dangling roots
        for (int i = 0; i < 3; i++) C(x + 6 + (seed >> (i * 3)) % (w - 12), y, 1, 4 + (seed >> (i * 2)) % 6, t->light);
        break;
    case THEME_STONE:            // a torch on the back wall
        torch(x + w / 2 - 3, y + 2, frame, a);
        break;
    case THEME_CRYSTAL: case THEME_CELESTIAL:
        crystal(x + 5 + seed % (w - 14), y + h - 9, 8, frame, a, (int)(seed % 7));
        if (theme == THEME_CELESTIAL)
            for (int i = 0; i < 3; i++) {
                u32 s = hash32(seed + i);
                int tw = (int)(120 + 120 * sinf(frame * 0.07f + i * 2.1f));
                E(x + 4 + s % (w - 8), y + 2 + (s >> 8) % (h - 4), 1, 1, 255, 250, 220, tw);
            }
        break;
    case THEME_MAGMA: {          // lava pool on the floor of the pocket
        int pulse = 150 + (int)(60 * sinf(frame * 0.06f + seed));
        glow(x + w / 2, y + h - 3, w / 3, 255, 110, 20, 50);
        E(x + 3, y + h - 4, w - 6, 4, 255, 90, 20, 255);
        E(x + 5, y + h - 4, w - 10, 1, 255, 200, 80, pulse);
        break; }
    case THEME_CRIMSON: case THEME_VOID:
        for (int i = 0; i < 4; i++) {
            u32 s = hash32(seed * 3 + i);
            int tw = (int)(110 + 100 * sinf(frame * 0.05f + i));
            E(x + 4 + s % (w - 8), y + 2 + (s >> 8) % (h - 4), 2, 2, a[0], a[1], a[2], tw);
        }
        break;
    case THEME_FROST:            // icicles
        for (int i = 0; i < 4; i++) {
            float ix = x + 5 + i * (w - 10) / 4;
            int ih = 3 + (seed >> (i * 2)) % 5;
            E(ix, y, 2, ih, 200, 240, 255, 230);
            E(ix, y, 1, ih - 1, 255, 255, 255, 230);
        }
        break;
    case THEME_FUNGAL: {         // glowing mushroom
        float mx = x + 6 + seed % (w - 16);
        glow(mx + 3, y + h - 6, 10, a[0], a[1], a[2], 40);
        E(mx + 2, y + h - 5, 2, 5, 220, 210, 180, 255);
        E(mx, y + h - 8, 6, 3, a[0], a[1], a[2], 255);
        break; }
    }
}

void drawDepthView(const DepthView* v, int frame) {
    float camY = dvCamY(v);
    int fTop = (int)floorf(camY / DV_FLOOR_PX);               // floor row at the top edge (0 or less = sky)
    int fBot = fTop + 240 / DV_FLOOR_PX + 1;
    float feet = depthFloorScreenY(v, v->floor);

    // ---- sky and surface (only near the top of the world) ----
    if (camY < 0) {
        float groundY = -camY;                                // screen y of the surface
        const int bands = 14;
        for (int i = 0; i < bands; i++) {
            int r, g, b;
            float y0 = groundY * i / bands, y1 = groundY * (i + 1) / bands;
            skyColor(0.3f + 0.7f * i / bands, &r, &g, &b);
            E(0, y0, 400, y1 - y0 + 1, r, g, b, 255);
        }
        for (int i = 0; i < 16; i++) {                        // treeline
            u32 h = hash32(i + 400);
            float x = i * 26 + h % 12;
            if (x > DV_SHAFT_X0 - 34 && x < DV_SHAFT_X1 + 22) continue;
            drawTree(x, groundY - 2, 16 + h % 12, i);
        }
        R(0, groundY - 6, 400, 6, C3(WL->grass));
        R(0, groundY - 6, 400, 2, C3(WL->grassTop));
        // wooden headframe over the shaft
        float hx = DV_SHAFT_X0 - 6, top = groundY - 48;
        R(hx, top, 3, 48, 120, 84, 50);
        R(hx + 41, top, 3, 48, 120, 84, 50);
        R(hx, top + 14, 44, 3, 100, 70, 42);
        R(hx, top + 30, 44, 3, 100, 70, 42);
        for (int i = 0; i < 6; i++) R(hx + 4 + i * 6, top + 17 + (i % 2) * 6, 3, 3, 100, 70, 42);   // cross brace
        R(hx - 2, top - 4, 48, 4, 90, 62, 38);
        float wx = hx + 22;                                   // winding wheel
        int spin = (frame / 8) % 2;
        R(wx - 7, top - 13, 14, 14, 70, 70, 78);
        R(wx - 5, top - 11, 10, 10, 120, 84, 50);
        R(spin ? wx - 6 : wx - 1, spin ? top - 7 : top - 12, spin ? 12 : 2, spin ? 2 : 12, 70, 70, 78);
    }

    // ---- rock, floor by floor ----
    for (int f = fTop; f <= fBot; f++) {
        if (f < 1) continue;
        int th = mineTheme(v->cave, f);
        float y = (f - 1) * DV_FLOOR_PX - camY;
        C(0, y, 400, DV_FLOOR_PX, THEMES[th].wall);
        int prev = f > 1 ? mineTheme(v->cave, f - 1) : th;
        if (prev != th)                                       // jagged edge where a new layer starts
            for (int i = 0; i < 25; i++) {
                int d = 1 + hash32(f * 77 + i) % 5;
                C(i * 16, y, 16, d, THEMES[prev].wall);
                C(i * 16, y + d, 16, 1, THEMES[th].dark);
            }
    }
    // texture specks and ore veins, one chance per 16 x 16 cell
    for (int f = fTop; f <= fBot; f++) {
        if (f < 1) continue;
        const Theme* t = &THEMES[mineTheme(v->cave, f)];
        float y = (f - 1) * DV_FLOOR_PX - camY;
        for (int cx = 0; cx < 25; cx++) {
            float x = cx * 16;
            if (x + 16 > DV_SHAFT_X0 - 2 && x < DV_SHAFT_X1 + 2) continue;
            u32 h = hash32((u32)(f * 131 + cx * 7919 + v->cave * 100003));
            float sx = x + h % 11, sy = y + (h >> 5) % 11;
            switch (h % 9) {
            case 0: case 1: C(sx, sy, 4 + h % 4, 3, t->dark); C(sx, sy, 4 + h % 4, 1, t->light); break;
            case 2: C(sx, sy, 3, 2, t->light); break;
            case 3: {
                u8 rgb[3];
                if (v->oreColorAt && v->oreColorAt(f, h >> 9, rgb)) {
                    E(sx, sy, 5, 4, rgb[0], rgb[1], rgb[2], 255);
                    E(sx + 1, sy + 1, 2, 1, 255, 255, 255, 140);
                    E(sx + 3, sy + 4, 3, 2, rgb[0] * 3 / 4, rgb[1] * 3 / 4, rgb[2] * 3 / 4, 255);
                }
                break; }
            default: break;
            }
        }
    }
    // cavern pockets (back wall), roughly one every other floor
    for (int f = fTop - 1; f <= fBot; f++) {
        if (f < 2) continue;
        u32 h = hash32((u32)(f * 7121 + v->cave * 977 + 31));
        if ((h >> 4) % 5 >= 2) continue;
        int w = 34 + h % 50, ch = 12 + (h >> 7) % 14;
        bool left = (h >> 3) % 2;
        float x = left ? 6 + (h >> 11) % (DV_ROOM_X0 - 12 - w > 1 ? DV_ROOM_X0 - 12 - w : 1)
                       : DV_ROOM_X1 + 6 + (h >> 11) % (400 - DV_ROOM_X1 - 26 - w > 1 ? 400 - DV_ROOM_X1 - 26 - w : 1);
        float y = (f - 1) * DV_FLOOR_PX - camY + (h >> 15) % 6;
        dvCavern(mineTheme(v->cave, f), x, y, w, ch, h, frame);
    }

    // ---- the shaft: dug from the surface down to your floor ----
    for (int f = fTop > 1 ? fTop : 1; f <= v->floor && f <= fBot; f++) {
        const Theme* t = &THEMES[mineTheme(v->cave, f)];
        float y = (f - 1) * DV_FLOOR_PX - camY;
        C(DV_SHAFT_X0, y, DV_SHAFT_X1 - DV_SHAFT_X0, DV_FLOOR_PX, t->empty);
        C(DV_SHAFT_X0 - 2, y, 2, DV_FLOOR_PX, t->dark);
        C(DV_SHAFT_X1, y, 2, DV_FLOOR_PX, t->light);
        C(DV_SHAFT_X0 - 4, y + DV_FLOOR_PX - 1, 3, 1, t->light);      // floor notch
        if (f % 5 == 0 && f < v->floor) {                             // support beam + lamp every 5 floors
            E(DV_SHAFT_X0, y + DV_FLOOR_PX - 3, DV_SHAFT_X1 - DV_SHAFT_X0, 3, 110, 76, 46, 255);
            E(DV_SHAFT_X0 - 5, y + 2, 5, DV_FLOOR_PX - 2, 92, 64, 40, 255);
            glow(DV_SHAFT_X0 + 2, y + 5, 10, t->acc[0], t->acc[1], t->acc[2], 40);
            E(DV_SHAFT_X0 + 1, y + 3, 3, 4, t->acc[0], t->acc[1], t->acc[2], 255);
        }
    }
    float shaftTop = camY < 0 ? -camY : 0;
    if (feet - DV_ROOM_H > shaftTop) {
        // ladder down the left side
        E(DV_SHAFT_X0 + 2, shaftTop, 2, feet - DV_ROOM_H - shaftTop, 130, 92, 56, 255);
        E(DV_SHAFT_X0 + 10, shaftTop, 2, feet - DV_ROOM_H - shaftTop, 130, 92, 56, 255);
        float off = fmodf(camY, 6.0f); if (off < 0) off += 6;
        for (float y = shaftTop - off; y < feet - DV_ROOM_H; y += 6)
            if (y >= shaftTop) E(DV_SHAFT_X0 + 2, y, 10, 2, 110, 78, 48, 255);
        if (v->hasCart) {                                     // cart rails down the right side
            E(DV_SHAFT_X1 - 13, shaftTop, 1, feet - shaftTop, 175, 175, 185, 255);
            E(DV_SHAFT_X1 - 3, shaftTop, 1, feet - shaftTop, 175, 175, 185, 255);
            off = fmodf(camY, 8.0f); if (off < 0) off += 8;
            for (float y = shaftTop - off; y < feet; y += 8)
                if (y >= shaftTop) E(DV_SHAFT_X1 - 15, y, 14, 2, 96, 68, 42, 255);
        }
    }

    // ---- your chamber ----
    {
        const Theme* t = &THEMES[mineTheme(v->cave, v->floor)];
        float y0 = feet - DV_ROOM_H;
        C(DV_ROOM_X0 + 6, y0, DV_ROOM_X1 - DV_ROOM_X0 - 12, DV_ROOM_H, t->empty);
        C(DV_ROOM_X0, y0 + 6, DV_ROOM_X1 - DV_ROOM_X0, DV_ROOM_H - 6, t->empty);
        C(DV_ROOM_X0 + 6, y0, DV_ROOM_X1 - DV_ROOM_X0 - 12, 1, t->dark);
        E(DV_ROOM_X0, feet, DV_ROOM_X1 - DV_ROOM_X0, 3, 96, 68, 42, 255);          // plank floor
        E(DV_ROOM_X0, feet, DV_ROOM_X1 - DV_ROOM_X0, 1, 140, 100, 62, 255);
        torch(DV_ROOM_X0 + 8, y0 + 8, frame, t->acc);
        torch(DV_ROOM_X1 - 15, y0 + 8, frame, t->acc);

        if (v->golden) {                                       // golden floor: the walls are solid ore
            const u8* g = v->goldRgb;
            glow((DV_ROOM_X0 + DV_ROOM_X1) / 2, feet - 14, 60, 255, 215, 80, 40);
            for (int i = 0; i < 12; i++) {
                u32 h = hash32(i * 19 + 5);
                float gx = i < 6 ? DV_ROOM_X0 - 10 + (h % 14) : DV_ROOM_X1 - 4 + (h % 14);
                float gy = y0 - 8 + (i % 6) * 8 + (h >> 6) % 3;
                E(gx, gy, 7, 6, g[0], g[1], g[2], 255);
                E(gx + 1, gy + 1, 3, 1, 255, 255, 230, 200);
            }
            for (int i = 0; i < 6; i++) {                      // twinkles
                u32 h = hash32(i * 31 + frame / 12);
                float sx = DV_ROOM_X0 + 4 + h % (DV_ROOM_X1 - DV_ROOM_X0 - 8), sy = y0 + 2 + (h >> 8) % (DV_ROOM_H - 4);
                E(sx - 1, sy, 3, 1, 255, 250, 200, 230);
                E(sx, sy - 1, 1, 3, 255, 250, 200, 230);
            }
        }
        if (v->boss) {                                         // boss floor: a giant ore glows ahead
            const u8* b = v->bossRgb;
            int pulse = 50 + (int)(40 * sinf(frame * 0.08f));
            float bx = DV_ROOM_X1 - 44, by = feet - 26;
            glow(bx + 12, by + 12, 30, 255, 60, 40, pulse);
            for (int r = 0; r < 12; r++) {
                int w = r < 6 ? 8 + r * 3 : 8 + (11 - r) * 3;
                E(bx + 12 - w / 2, by + r * 2, w, 2, b[0], b[1], b[2], 255);
            }
            E(bx + 8, by + 6, 3, 6, 255, 255, 255, 120);
        }

        dvMiner(DV_SHAFT_X0 - 18, feet, frame, v->mining);
    }

    // ---- the mine cart ----
    if (v->hasCart) {
        float parkY = feet - 13;
        float cy = parkY;
        bool loaded = false;
        int ct = v->cartTimer;
        if (ct > 0 && ct < DEPTH_CART_TRIP) {
            float up = DEPTH_CART_TRIP * 0.4f, wait = DEPTH_CART_TRIP * 0.2f;
            float topY = -20.0f;
            if (ct < up)             { cy = parkY + (topY - parkY) * smooth(ct / up); loaded = true; }
            else if (ct < up + wait)   cy = topY;
            else                       cy = topY + (parkY - topY) * smooth((ct - up - wait) / (DEPTH_CART_TRIP - up - wait));
        }
        if (cy > -16) dvCart(DV_SHAFT_X1 - 15, cy, loaded, v, frame);
        if (!v->cartOn && ct == 0) {                           // switched off: a little stop sign
            E(DV_SHAFT_X1 - 10, parkY - 9, 5, 5, 200, 40, 40, 255);
            E(DV_SHAFT_X1 - 9, parkY - 7, 3, 1, 255, 255, 255, 255);
        }
    }

    // ---- darkness below: rock you haven't dug yet ----
    for (int i = 0; i < 12; i++) {
        float y = feet + 3 + i * 8;
        if (y >= 240) break;
        int a = 40 + i * 16;
        E(0, y, 400, 8, 0, 0, 0, a > 230 ? 230 : a);
    }

    // ---- depth gauge on the right edge ----
    {
        float gx = 388, gy0 = 60, gh = 150;
        E(gx - 1, gy0 - 1, 6, gh + 2, 0, 0, 0, 170);
        int span = v->maxFloor - v->minFloor;
        if (span < 1) span = 1;
        for (int f = ((v->minFloor + DEPTH_BOSS_EVERY - 1) / DEPTH_BOSS_EVERY) * DEPTH_BOSS_EVERY; f <= v->maxFloor; f += DEPTH_BOSS_EVERY)
            E(gx - 3, gy0 + gh * (f - v->minFloor) / span, 3, 1, 255, 110, 90, 255);
        float fy = gh * (v->floor - v->minFloor) / span;
        for (int i = 0; i < 6; i++) {                          // the layers you've passed
            int th = mineTheme(v->cave, v->minFloor + span * i / 6);
            float a = gh * i / 6, b = gh * (i + 1) / 6;
            if (a > fy) break;
            if (b > fy) b = fy;
            C(gx, gy0 + a, 4, b - a + 1, THEMES[th].light);
        }
        E(gx - 4, gy0 + fy - 1, 12, 3, 255, v->golden ? 215 : 255, v->golden ? 60 : 255, 255);
    }
}

const char* depthLayerName(int cave, int floor) {
    static const char* const NAMES[NUM_THEMES] = {
        "Topsoil", "Stone Layer", "Crystal Caverns", "Magma Depths", "Crimson Depths",
        "The Void", "Frozen Deep", "Fungal Hollows", "Celestial Rift",
    };
    return NAMES[mineTheme(cave, floor)];
}

// ===================================================================
//  For the 3D view (gfx3d.c / cave3d.c): sky colors, sun/moon and the
//  world's palette, so the 3D town uses exactly the 2D game's colors.
// ===================================================================
void scenerySkyColor(float v, int* r, int* g, int* b) { skyColor(v, r, g, b); }

void sceneryCelestial(float* sunP, float* moonP, int* worldOut) {
    const int half = DAY_CYCLE_SECS / 2;
    const float span = half + 180.0f;
    float t = (float)clockSecs;
    float st = t > DAY_CYCLE_SECS - 90 ? t - DAY_CYCLE_SECS : t;
    *sunP = (st + 90.0f) / span;                      // 0..1 while the sun is up
    float mt = t - half;
    if (mt < -90) mt += DAY_CYCLE_SECS;
    *moonP = (mt + 90.0f) / span;
    *worldOut = worldIdx;
}

void sceneryWorldColors(SceneryColors* c) {
#define CP(dst, src) do { (dst)[0] = (src)[0]; (dst)[1] = (src)[1]; (dst)[2] = (src)[2]; } while (0)
    CP(c->grass, WL->grass);   CP(c->grassTop, WL->grassTop); CP(c->tuft, WL->tuft2);
    CP(c->soil1, WL->soil1);   CP(c->soil2, WL->soil2);       CP(c->soil3, WL->soil3); CP(c->pebble, WL->pebble);
    CP(c->mtn, WL->mtn);       CP(c->mtnShade, WL->mtnShade); CP(c->cap, WL->cap);
    CP(c->hill, WL->hill);     CP(c->hillLit, WL->hillLit);
    CP(c->leaf, WL->leaf);     CP(c->trunk, WL->trunk);       CP(c->cloud, WL->cloud);
    CP(c->fly, WL->fly);
    for (int i = 0; i < 4; i++) CP(c->flower[i], WL->flower[i]);
    c->weather = WL->weather;
    c->stars = worldIdx == W_CELESTIAL;
#undef CP
}

// ===================================================================
//  3D skybox (3D beta). The same animated sky as the 2D town, wrapped
//  all the way around you: each world's clouds drift around the horizon,
//  its birds / bats / geese / spore jellies / comets fly past, stars,
//  shooting stars, the sun and moon, the Crimson volcano, Frost's aurora,
//  Celestial's nebula, floating islands and ringed planet. Pieces are
//  placed by direction (azimuth / elevation) and projected with the 3D
//  camera, so they turn with you. Not in the facade-baking copy.
// ===================================================================
#ifndef FAC_BAKE_COPY
static float s3Yaw, s3Pitch, s3Dx, s3F, s3Fx;

// direction -> top-screen pixel (false if behind you or far off screen)
static float s3Cy, s3Sy, s3Cp, s3Sp;                   // the camera's turn (drawSky3D)
static bool skyDir(const float d[3], float* sx, float* sy) {
    const float cy = s3Cy, syw = s3Sy, cp = s3Cp, sp = s3Sp;
    float x1 = cy * d[0] + syw * d[2], z1 = -syw * d[0] + cy * d[2];
    float y2 = cp * d[1] - sp * z1, z2 = sp * d[1] + cp * z1;
    if (z2 > -0.08f) return false;
    *sx = (x1 * s3Fx / -z2 * 0.5f + 0.5f) * 400.0f + s3Dx;
    *sy = (1.0f - (y2 * s3F / -z2 * 0.5f + 0.5f)) * 240.0f;
    return *sx > -140 && *sx < 540 && *sy > -100 && *sy < 340;
}
// The sky asks for hundreds of directions a frame: sines from a table, a point per degree, and a
// straight line in between (at most 0.01 pixel off)
static float DEGS[452];                             // (one spare: turn360 can round up to exactly 360)
static float degSin(float d) {                       // d = 0 .. 449
    int i = (int)d;
    return DEGS[i] + (DEGS[i + 1] - DEGS[i]) * (d - i);
}
static float turn360(float d) { d -= (float)(int)(d * (1.0f / 360.0f)) * 360.0f; return d < 0 ? d + 360.0f : d; }
static bool skyAt(float azDeg, float elDeg, float* sx, float* sy) {
    float az = turn360(azDeg), el = turn360(elDeg), ce = degSin(el + 90.0f);
    float d[3] = { degSin(az) * ce, degSin(el), -degSin(az + 90.0f) * ce };
    return skyDir(d, sx, sy);
}

// a wavy ribbon all the way round (aurora / nebula): samples every 2 degrees across the view
static void skyRibbon(float baseEl, float amp, float phase, float speed, int frame, int thick,
                      int r, int g, int b, int a0, int band) {
    float yawDeg = -s3Yaw * 180.0f / (float)M_PI;      // azimuth you face (skyAt: az = -yaw)
    for (int k = -30; k <= 30; k++) {
        float az = floorf(yawDeg / 2.0f) * 2.0f + k * 2.0f;
        float wave = sinf(az * 0.05f + phase + frame * speed) * amp + sinf(az * 0.13f - frame * speed * 1.7f + band) * amp * 0.4f;
        float sx, sy;
        if (!skyAt(az, baseEl + wave, &sx, &sy)) continue;
        int a = a0 * (150 + (int)(100 * sinf(az * 0.09f + frame * 0.03f + band))) / 255;
        float th = thick * (0.7f + 0.3f * sinf(az * 0.07f + band));
        E(sx, sy - th * 0.5f, 10, th, r, g, b, a);
    }
}

// ---- sky pieces added in V1.1.1 (richer skyboxes) ----
// a faint soft blob: five stacked translucent rects (cheaper than glow() for wide haze)
static void haze(float cx, float cy, float w, float h, int r, int g, int b, int a) {
    static const float K[5][2] = { { 1.0f, 0.3f }, { 0.86f, 0.6f }, { 0.66f, 0.82f }, { 0.44f, 0.95f }, { 0.22f, 1.0f } };
    for (int i = 0; i < 5; i++)
        E(cx - w * K[i][0] * 0.5f, cy - h * K[i][1] * 0.5f, w * K[i][0], h * K[i][1], r, g, b, a * 3 / 5);
}

// the Milky Way: a dusty band of light with crowded tiny stars, tilted across the night sky
static void skyGalaxyBand(int a0, int r, int g, int b) {
    if (a0 <= 4) return;
    float sx, sy;
    float yawDeg = -s3Yaw * 180.0f / (float)M_PI;      // azimuth you face (skyAt: az = -yaw)
    for (int k = -11; k <= 11; k++) {
        float az = floorf(yawDeg / 5.0f) * 5.0f + k * 5.0f;
        float el = 48.0f + 30.0f * sinf(az * (float)M_PI / 180.0f + 0.6f);
        if (!skyAt(az, el, &sx, &sy)) continue;
        u32 h = hash32((u32)((int)az + 720) * 977u);
        float w = 50 + (h % 16), hh = 24 + ((h >> 5) % 10);
        int a = a0 * 17 / 255;
        E(sx - w * 0.5f, sy - hh * 0.3f, w, hh * 0.6f, r, g, b, a);                 // dust
        E(sx - w * 0.3f, sy - hh * 0.5f, w * 0.6f, hh, r, g, b, a);
        E(sx - w * 0.2f, sy - 2, w * 0.4f, 4, 255, 250, 255, a0 * 14 / 255);         // brighter core streak
        for (int j = 0; j < 3; j++) {                                               // crowded little stars
            u32 q = hash32(h + j * 31u);
            E(sx - w * 0.5f + (q % (u32)w), sy - hh * 0.5f + ((q >> 8) % (u32)hh), 1, 1, 255, 250, 240, a0 * (120 + (q >> 20) % 120) / 255);
        }
    }
}

// a shooting star with a glowing head and a fading tail; slot = which of the 2 lanes
static void skyShootingStar(int frame, int period, int slot, int a0) {
    int life = 44;
    int p = (frame + slot * 271) % period;
    if (p >= life || a0 <= 0) return;
    int k = (frame + slot * 271) / period;
    u32 h = hash32(k * 13 + slot * 7 + 1);
    float az = (float)(h % 360), el = 30 + (h >> 9) % 30;
    float dir = (h & 0x100) ? 1.0f : -1.0f;
    float sx, sy;
    if (!skyAt(az + dir * p * 1.1f, el - p * 0.55f, &sx, &sy)) return;
    float fade = p < 6 ? p / 6.0f : (life - p) / (float)(life - 6);
    int a = (int)(a0 * fade);
    for (int j = 0; j < 14; j++) {                                    // tail: thinner and dimmer behind the head
        int ta = a * (14 - j) / 14;
        E(sx - dir * j * 3.0f - (dir > 0 ? 3 : 0), sy - j * 1.5f, 3, j < 5 ? 2 : 1, 255, 240 - j * 4, 220 + j * 2, ta);
    }
    discE(sx, sy, 3, 255, 255, 255, a);
    E(sx - 5, sy, 10, 1, 200, 220, 255, a / 2);
}

// thin high cirrus streaks (tinted by the sunset)
static void skyCirrus(int frame, int r, int g, int b, int a) {
    float sx, sy;
    for (int i = 0; i < 9; i++) {
        u32 h = hash32(i * 53 + 11);
        float az = i * 40.0f + (h % 25) + frame * 0.0025f;
        float el = 38 + (h >> 7) % 22;
        if (!skyAt(az, el, &sx, &sy)) continue;
        int len = 40 + (h >> 12) % 50;
        for (int s = 0; s < 3; s++)
            E(sx - len * 0.5f + s * 9 - 9, sy + s * 3, len - s * 12, 2, r, g, b, a - s * a / 4);
    }
}

// Haven: a little hot-air balloon drifting far away by day
static void drawBalloonAt(float x, float y, int frame) {
    y += 2.0f * sinf(frame * 0.02f);
    static const u8 st[4][3] = { { 230, 80, 70 }, { 250, 220, 120 }, { 230, 80, 70 }, { 250, 220, 120 } };
    for (int dy = -9; dy < 9; dy += 2) {                              // envelope: stripes
        int hw = (int)sqrtf(81.0f - (dy + 1.0f) * (dy + 1.0f));
        if (dy > 2) hw = hw * (9 - dy + 4) / 11;
        for (int s = 0; s < 4; s++) {
            float x0 = x - hw + s * hw * 0.5f;
            R(x0, y + dy, hw * 0.5f + 1, 2, C3(st[s]));
        }
    }
    R(x - 5, y - 9, 4, 8, 255, 255, 255);                            // sheen
    R(x - 3, y + 9, 1, 4, 90, 70, 50); R(x + 2, y + 9, 1, 4, 90, 70, 50);   // ropes
    R(x - 3, y + 13, 6, 4, 140, 96, 56);                              // basket
}

// Fungal: a giant mushroom far away on the horizon (glowing spots at night)
static void drawGiantShroomAt(float x, float y, int sc, int frame, int seed) {
    const u8* c = SHROOM_CAP[seed % SHROOM_CAPS].cap;
    float n = night();
    R(x - 3 * sc, y, 6 * sc, 40 * sc, 200, 186, 170);                 // stem
    R(x - 3 * sc, y, 2 * sc, 40 * sc, 226, 214, 200);
    R(x - 6 * sc, y + 8 * sc, 12 * sc, 2 * sc, 180, 166, 150);        // ring
    for (int dy = -12 * sc; dy < 2 * sc; dy += 2) {                   // dome cap
        float t = (dy + 12.0f * sc) / (14.0f * sc);
        int hw = (int)(18 * sc * sqrtf(t > 1 ? 1 : t));
        R(x - hw, y + dy, hw * 2, 2, c[0] - (int)(t * 40), c[1] - (int)(t * 30), c[2] - (int)(t * 30));
    }
    R(x - 18 * sc, y + 2 * sc - 2, 36 * sc, 2, 120, 90, 110);          // gills
    for (int i = 0; i < 5; i++) {
        u32 h = hash32(seed * 17 + i);
        float px = x - 12 * sc + (h % (24 * sc)), py = y - 9 * sc + (h >> 8) % (8 * sc);
        int a = (int)(120 + 135 * n * (0.6f + 0.4f * sinf(frame * 0.05f + i)));
        E(px, py, 2 * sc, 2 * sc, 255, 250, 210, a);
        if (n > 0.3f) E(px - sc, py - sc, 4 * sc, 4 * sc, 200, 255, 220, (int)(50 * n));
    }
}

// Celestial: a slowly turning spiral galaxy
static void drawSpiralAt(float x, float y, int frame) {
    float rot = frame * 0.0008f;
    glow(x, y, 16, 255, 220, 250, 60);
    discE(x, y, 3, 255, 250, 240, 255);
    for (int arm = 0; arm < 2; arm++)
        for (int i = 0; i < 18; i++) {
            float t = i / 18.0f, an = rot + arm * (float)M_PI + t * 4.2f, r = 3 + t * 22;
            float px = x + cosf(an) * r, py = y + sinf(an) * r * 0.45f;
            int a = (int)(220 * (1 - t));
            E(px, py, 2, 2, arm ? 180 : 255, arm ? 200 : 190, 255, a);
            if (i % 3 == 0) E(px - 3, py - 1, 6, 3, 220, 170, 255, a / 6);
        }
}

// ---- town weather events in the 3D sky (V1.1.2): Meteor Shower / Gold Rush ----
// (the 3D world part, falling coins and landing meteorites, is in amb3d.c)
static int s3Ev;            // riverside.h TOWNWX_* (0 none)
static float s3EvStr;
int sceneryTownEvent(float* strength) { *strength = s3EvStr; return s3EvStr > 0.01f ? s3Ev : 0; }
void scenerySetTownEvent(int kind, float strength) {
    s3Ev = kind; s3EvStr = strength < 0 ? 0 : strength > 1 ? 1 : strength;
}

// one meteor: starts at (az, el) and streaks down-sideways (dir = +1 / -1), p = 0..1 along its path
static bool metAt(float az, float el, float dir, float slope, float d, float* sx, float* sy) {
    float e = el - d * slope;
    if (e < 1.5f) return false;
    return skyAt(az + dir * d / cosf(e * (float)M_PI / 180.0f), e, sx, sy);
}
static void skyMeteorShower(int frame, float s, float n) {
    float sx, sy;
    E(0, 0, 400, 240, 120, 70, 200, (int)(30 * s));                     // violet sky tint
    float yawDeg = -s3Yaw * 180.0f / (float)M_PI;
    for (int k = -2; k <= 2; k++) {                                      // violet glow high up all round
        float az = floorf(yawDeg / 45.0f) * 45.0f + k * 45.0f;
        if (skyAt(az, 34, &sx, &sy)) haze(sx, sy, 170, 70, 170, 110, 255, (int)(26 * s));
    }
    int a0 = (int)((190 + 65 * n) * s);
    for (int k = 0; k < 26; k++) {                                       // all round the sky, many at once
        int period = 70 + (k % 9) * 17, life = k % 6 == 0 ? 56 : 38;
        int tt = frame + k * 113, p = tt % period;
        if (p >= life) continue;
        u32 h = hash32((u32)(tt / period) * 31u + (u32)k * 977u);
        float az = (float)(h % 360), el = 22 + (h >> 9) % 40;
        float dir = (h & 0x10000) ? 1.0f : -1.0f, slope = 0.45f + ((h >> 18) % 60) / 100.0f;
        bool ball = k % 6 == 0;                                          // a fireball: bigger, green-white
        float len = ball ? 30 : 22;
        float d = len * p / life;
        float fade = p < 4 ? p / 4.0f : p > life - 10 ? (life - p) / 10.0f : 1.0f;
        int a = (int)(a0 * fade);
        if (a <= 4) continue;
        int tail = ball ? 14 : 10;
        for (int j = tail; j >= 1; j--) {                                // tail: back along the path, fading
            float dj = d - j * (ball ? 0.8f : 0.65f);
            if (dj < 0 || !metAt(az, el, dir, slope, dj, &sx, &sy)) continue;
            int ta = a * (tail + 1 - j) / (tail + 2);
            int sz = j < 3 ? (ball ? 4 : 3) : j < 7 ? 2 : 1;
            if (ball) E(sx - sz * 0.5f, sy - sz * 0.5f, sz, sz, 150 + j * 6, 255, 170 + j * 4, ta);
            else      E(sx - sz * 0.5f, sy - sz * 0.5f, sz, sz, 255, 200 - j * 8, 120 + j * 9, ta);
        }
        if (!metAt(az, el, dir, slope, d, &sx, &sy)) continue;
        if (ball) {
            glow(sx, sy, 5, 170, 255, 190, a / 4);
            discE(sx, sy, 3, 230, 255, 230, a);
            if (p > life - 12) {                                         // breaks up into sparks at the end
                float o = (p - (life - 12)) * 0.9f;
                for (int q = 0; q < 4; q++)
                    E(sx + (q - 1.5f) * o, sy + o * 0.6f + (q & 1) * 2, 2, 2, 255, 240, 160, a);
            }
        } else {
            E(sx - 2, sy - 2, 5, 5, 255, 200, 140, a / 3);
            E(sx - 1, sy - 1, 3, 3, 255, 245, 220, a);
        }
    }
}
static void skyGoldRush(int frame, float s, float horizon) {
    float sx, sy;
    E(0, 0, 400, horizon > 240 ? 240 : horizon, 255, 205, 80, (int)(46 * s));          // warm golden haze
    float yawDeg = -s3Yaw * 180.0f / (float)M_PI;
    for (int k = -4; k <= 4; k++) {                                                       // gold band on the horizon
        float az = floorf(yawDeg / 30.0f) * 30.0f + k * 30.0f;
        if (skyAt(az, 5, &sx, &sy)) haze(sx, sy, 130, 44, 255, 200, 70, (int)(62 * s));
    }
    // sunbeams of gold fanning down from three bright spots round the sky, swaying and pulsing
    for (int src = 0; src < 3; src++) {
        float SRC_AZ = -20.0f + src * 120.0f, SRC_EL = 42.0f;
        if (skyAt(SRC_AZ, SRC_EL, &sx, &sy)) {
            haze(sx, sy, 100, 64, 255, 225, 130, (int)(70 * s));
            glow(sx, sy, 12, 255, 240, 170, (int)(150 * s));
            discE(sx, sy, 4, 255, 250, 210, (int)(200 * s));
        }
        for (int r = 0; r < 7; r++) {
            float spread = -54.0f + r * 18.0f + 5.0f * sinf(frame * 0.004f + r * 1.3f + src);
            float pulse = 0.55f + 0.45f * sinf(frame * 0.02f + r * 2.1f + src * 1.7f);
            int a = (int)(28 * s * pulse);
            if (a <= 0) continue;
            for (int j = 1; j <= 12; j++) {
                float f = j / 12.0f;
                if (!skyAt(SRC_AZ + spread * f, SRC_EL - (SRC_EL - 3.0f) * f, &sx, &sy)) continue;
                float w = 4 + j * 3.4f;
                E(sx - w * 0.5f, sy - 7, w, 14, 255, 220, 110, a);
            }
        }
    }
    // gold glitter twinkling all over the sky
    for (int i = 0; i < 40; i++) {
        u32 h = hash32((u32)i * 53u + 11u);
        int per = 60 + (h >> 20) % 50, tt = frame + (int)(h % 97), p = tt % per;
        if (p > 22) continue;
        u32 q = hash32(h + (u32)(tt / per) * 7u);
        if (!skyAt((q % 3600) / 10.0f, 8 + ((q >> 12) % 60), &sx, &sy)) continue;
        int a = (int)((p < 11 ? p * 23 : (22 - p) * 23) * s);
        E(sx - 2, sy, 5, 1, 255, 225, 120, a); E(sx, sy - 2, 1, 5, 255, 225, 120, a);
        E(sx, sy, 1, 1, 255, 255, 230, a);
    }
}
// ---- the worlds' signature events (V1.7) ----
// Ember Storm (Crimson): the horizon burns, black smoke rolls over it lit from below, embers stream up
static void skyEmberStorm(int frame, float s) {
    float sx, sy, yawDeg = -s3Yaw * 180.0f / (float)M_PI;
    E(0, 0, 400, 240, 90, 20, 10, (int)(70 * s));                                          // the sky goes dark red
    float az0 = floorf(yawDeg / 20.0f) * 20.0f;
    for (int k = -4; k <= 4; k++) {                                                        // firelight flickering along the horizon
        float az = az0 + k * 20.0f, fl = 0.7f + 0.3f * sinf(frame * 0.09f + az * 0.7f) * sinf(frame * 0.041f + az);
        if (!skyAt(az, 3, &sx, &sy)) continue;
        haze(sx, sy, 120, 74, 255, 92, 26, (int)(88 * s * fl));
        haze(sx, sy + 8, 84, 34, 255, 190, 70, (int)(76 * s * fl));
    }
    for (int i = 0; i < 14; i++) {                                                         // smoke banks, their bellies glowing
        u32 h = hash32((u32)i * 61u + 17u);
        float az = i * 25.7f + (h % 12) + frame * 0.035f;
        if (!skyAt(az, 16 + (h >> 7) % 26, &sx, &sy)) continue;
        float w = 78 + (h >> 12) % 60, hh = 16 + (h >> 18) % 12;
        int a = (int)(96 * s);
        haze(sx, sy, w, hh * 1.5f, 34, 14, 16, a);
        haze(sx + w * 0.22f, sy - hh * 0.35f, w * 0.6f, hh, 52, 24, 24, a);
        E(sx - w * 0.3f, sy + hh * 0.42f, w * 0.6f, 2, 255, 110, 40, (int)(80 * s));
    }
    for (int i = 0; i < 46; i++) {                                                         // embers streaming up and across
        u32 h = hash32((u32)i * 37u + 5u);
        float t = fmodf(frame * (0.10f + (h % 9) * 0.012f) + (h >> 5) % 55, 55.0f);
        if (!skyAt(yawDeg - 60 + fmodf((h % 1200) / 10.0f + t * 1.3f - yawDeg + 7200.0f, 120.0f), 3 + t * 0.9f + 2.0f * sinf(t * 0.4f + i), &sx, &sy)) continue;
        float f = 1 - t / 55.0f;
        int a = (int)(255 * s * (f > 0.25f ? 1 : f * 4)), z = i % 5 == 0 ? 3 : 2;
        E(sx - 4, sy + 2, 4, 1, 255, 90, 20, a / 2);
        E(sx, sy, z, z, 255, 120 + (int)(110 * f), 40, a);
    }
}
// Aurora Night (Frost): whatever the hour, polar night falls and tall curtains of light hang all round
static void skyAuroraNight(int frame, float s, float n) {
    float sx, sy, yawDeg = -s3Yaw * 180.0f / (float)M_PI;
    E(0, 0, 400, 240, 10, 16, 48, (int)(178 * s * (1.0f - 0.75f * n)));                    // the day dims away
    for (int i = 0; i < 70; i++) {                                                         // stars come out
        u32 h = hash32((u32)i * 23u + 71u);
        if (!skyAt((h % 3600) / 10.0f, 8 + ((h >> 13) % 700) / 10.0f, &sx, &sy)) continue;
        int a = (int)((130 + 90 * sinf(frame * 0.05f + i * 1.7f)) * s);
        E(sx, sy, i % 6 == 0 ? 2 : 1, i % 6 == 0 ? 2 : 1, 225, 240, 255, a);
    }
    static const u8 LO[3][3] = { { 90, 255, 160 }, { 70, 230, 235 }, { 150, 120, 255 } };  // bottom edge of each curtain...
    static const u8 HI[3][3] = { { 60, 150, 255 }, { 170, 90, 255 }, { 255, 90, 190 } };   // ...fading up into this
    static const float H[5] = { 3.0f, 6.0f, 8.0f, 9.0f, 10.0f };                           // strip heights (degrees): dense low, thin high
    float az0 = floorf(yawDeg / 3.0f) * 3.0f;
    for (int c = 0; c < 3; c++) {
        float base = 15.0f + c * 11.0f, sp = 0.010f - c * 0.002f;
        for (int k = -17; k <= 17; k++) {
            float az = az0 + k * 3.0f;
            float fold = sinf(az * 0.045f + frame * sp + c * 2.1f) * 6.0f + sinf(az * 0.12f - frame * sp * 1.6f + c) * 2.6f;
            float ray = 0.45f + 0.35f * sinf(az * 0.31f + frame * 0.035f + c * 1.3f) + 0.2f * sinf(az * 0.83f - frame * 0.05f);
            if (ray < 0.12f) continue;
            float el = base + fold, top = 0;
            for (int q = 0; q < 5; q++) {
                float x2, y2;
                if (!skyAt(az, el + top, &sx, &sy)) break;
                top += H[q] * (0.7f + 0.5f * ray);
                if (!skyAt(az, el + top, &x2, &y2)) y2 = sy - 20;
                if (sy <= y2) break;
                float f = q / 4.0f;
                int a = (int)((q == 0 ? 120 : 92 * (1.0f - f * 0.82f)) * ray * s) * (c == 0 ? 10 : 8) / 10;
                E(sx - 7, y2, 14, sy - y2 + 0.5f, lerpi(LO[c][0], HI[c][0], f), lerpi(LO[c][1], HI[c][1], f), lerpi(LO[c][2], HI[c][2], f), a);
            }
            if (skyAt(az, el, &sx, &sy)) E(sx - 7, sy - 1, 14, 2, 225, 255, 235, (int)(70 * ray * s));   // the bright hem
        }
    }
}
// Spore Bloom (Fungal): a green-pink fog on the horizon, glowing spore clouds and strings of spores rising
static void skySporeBloom(int frame, float s, float n) {
    static const u8 SC[4][3] = { { 140, 255, 180 }, { 255, 150, 230 }, { 240, 250, 140 }, { 120, 230, 255 } };
    float sx, sy, yawDeg = -s3Yaw * 180.0f / (float)M_PI;
    E(0, 0, 400, 240, 60, 160, 110, (int)(34 * s));
    float az0 = floorf(yawDeg / 24.0f) * 24.0f;
    for (int k = -4; k <= 4; k++) {
        float az = az0 + k * 24.0f;
        const u8* c = SC[((int)((az + 7200) / 24)) & 1];
        if (skyAt(az, 5 + 2 * sinf(frame * 0.01f + az), &sx, &sy)) haze(sx, sy, 130, 60, c[0], c[1], c[2], (int)(62 * s));
    }
    for (int i = 0; i < 10; i++) {                                                         // drifting blooms: soft round clouds of light
        u32 h = hash32((u32)i * 71u + 9u);
        const u8* c = SC[i & 3];
        if (!skyAt(i * 36.0f + (h % 20) + frame * 0.012f, 20 + (h >> 8) % 30 + 2 * sinf(frame * 0.013f + i), &sx, &sy)) continue;
        float pulse = 0.75f + 0.25f * sinf(frame * 0.035f + i * 1.9f), r = 26 + (h >> 15) % 22;
        haze(sx, sy, r * 2.2f, r * 1.7f, c[0], c[1], c[2], (int)((58 + 34 * n) * s * pulse));
        discE(sx, sy, (int)(r * 0.16f), 255, 255, 240, (int)(120 * s * pulse));
        for (int q = 0; q < 6; q++) {
            float a = q * 1.047f + frame * 0.012f + i, rr = r * (0.55f + 0.2f * sinf(frame * 0.03f + q));
            E(sx + cosf(a) * rr, sy + sinf(a) * rr * 0.8f, 2, 2, c[0], c[1], c[2], (int)(210 * s));
        }
    }
    for (int i = 0; i < 40; i++) {                                                         // spores rising
        u32 h = hash32((u32)i * 43u + 3u);
        const u8* c = SC[(h >> 4) & 3];
        float t = fmodf(frame * (0.035f + (h % 8) * 0.005f) + (h >> 6) % 60, 60.0f);
        if (!skyAt((h % 3600) / 10.0f + 5 * sinf(t * 0.15f + i), 3 + t, &sx, &sy)) continue;
        int a = (int)(240 * s * (1 - t / 60.0f));
        E(sx - 1, sy - 1, 4, 4, c[0], c[1], c[2], a / 3);
        E(sx, sy, 2, 2, 255, 255, 235, a);
    }
}
// Starfall (Celestial): hundreds of stars let go of the sky and sink slowly, straight down, with soft tails
static void skyStarfall(int frame, float s) {
    static const u8 SC[3][3] = { { 255, 236, 150 }, { 170, 210, 255 }, { 245, 180, 255 } };
    float sx, sy, yawDeg = -s3Yaw * 180.0f / (float)M_PI;
    E(0, 0, 400, 240, 40, 30, 110, (int)(44 * s));
    for (int k = -2; k <= 2; k++) {                                                        // pale light pooling on the horizon
        float az = floorf(yawDeg / 45.0f) * 45.0f + k * 45.0f;
        if (skyAt(az, 4, &sx, &sy)) haze(sx, sy, 190, 56, 150, 170, 255, (int)(56 * s));
    }
    for (int i = 0; i < 64; i++) {
        u32 h = hash32((u32)i * 59u + 13u);
        int per = 260 + (int)(h % 200u), tt = frame + (int)((h >> 9) % 997u), k = tt / per;
        float t = (float)(tt % per) / per;
        u32 q = hash32(h + (u32)k * 131u);
        float az = yawDeg - 52 + fmodf((q % 1040) / 10.0f - yawDeg + 7200.0f, 104.0f);     // always some where you look
        float el = 62 - t * (58 + (q >> 12) % 6) + 0.0f;
        float fade = t < 0.1f ? t * 10 : t > 0.8f ? (1 - t) * 5 : 1;
        const u8* c = SC[(q >> 5) % 3];
        bool big = i % 6 == 0;
        int a = (int)(250 * fade * s * (0.8f + 0.2f * sinf(frame * 0.2f + i)));
        if (a < 6) continue;
        int tail = big ? 6 : 4;
        for (int j = tail; j >= 1; j--)
            if (skyAt(az + 0.5f * sinf((t - j * 0.012f) * 14 + i), el + j * (big ? 1.6f : 1.1f), &sx, &sy))
                E(sx, sy, j < 3 ? 2 : 1, 3, c[0], c[1], c[2], a * (tail + 1 - j) / (tail * 2));
        if (!skyAt(az + 0.5f * sinf(t * 14 + i), el, &sx, &sy)) continue;
        if (big) {                                                                         // a proper star: four points and a halo
            glow(sx, sy, 6, c[0], c[1], c[2], a / 4);
            E(sx - 5, sy, 11, 1, c[0], c[1], c[2], a); E(sx, sy - 5, 1, 11, c[0], c[1], c[2], a);
            E(sx - 2, sy - 1, 5, 3, c[0], c[1], c[2], a); E(sx - 1, sy - 2, 3, 5, c[0], c[1], c[2], a);
            E(sx - 1, sy - 1, 3, 3, 255, 255, 255, a);
        } else {
            E(sx - 1, sy, 3, 1, c[0], c[1], c[2], a); E(sx, sy - 1, 1, 3, c[0], c[1], c[2], a);
            E(sx, sy, 1, 1, 255, 255, 255, a);
        }
    }
}
// Market Day (Haven): striped hot-air balloons drift over the market, fireworks pop above them
static void skyMarketDay(int frame, float s, float n) {
    static const u8 BC[6][2][3] = { { { 226, 74, 74 }, { 250, 236, 214 } }, { { 246, 196, 70 }, { 236, 110, 60 } }, { { 72, 150, 214 }, { 240, 244, 250 } },
                                    { { 92, 176, 104 }, { 248, 226, 130 } }, { { 236, 128, 180 }, { 252, 236, 240 } }, { { 140, 104, 204 }, { 246, 200, 90 } } };
    float sx, sy, yawDeg = -s3Yaw * 180.0f / (float)M_PI;
    for (int k = -2; k <= 2; k++)                                                          // a warm glow over the rooftops
        if (skyAt(floorf(yawDeg / 45.0f) * 45.0f + k * 45.0f, 4, &sx, &sy)) haze(sx, sy, 190, 60, 255, 190, 120, (int)(50 * s));
    for (int i = 0; i < 8; i++) {
        u32 h = hash32((u32)i * 47u + 21u);
        float el = 15 + (h >> 6) % 24 - (1 - s) * 30;                                      // they lift off as the market opens
        if (el < 2 || !skyAt(i * 45.0f + (h % 18) + frame * 0.012f, el + 1.2f * sinf(frame * 0.012f + i), &sx, &sy)) continue;
        int r = 9 + (int)((h >> 14) % 7);
        const u8 (*c)[3] = BC[i % 6];
        for (int dy = -r; dy < r * 3 / 2; dy++) {                                          // the envelope: round on top, tapering to the mouth
            float hw = dy <= 0 ? sqrtf((float)(r * r - dy * dy)) : r * (1.0f - 0.75f * (float)dy / (r * 1.5f)) ;
            if (dy > 0) { float o = r * cosf(dy * 0.75f / r); if (o < hw) hw = o; }
            if (hw < 1) continue;
            for (int g = 0; g < 6; g++) {                                                  // gores, narrower toward the rim
                float a0 = sinf((g - 3) * 0.5236f), a1 = sinf((g - 2) * 0.5236f);
                const u8* k = c[g & 1];
                int sh = g < 2 ? 112 : g < 4 ? 100 : 82;
                float l = (0.55f + 0.45f * (1 - n)) * sh / 100.0f;
                int cr = (int)(k[0] * l), cg = (int)(k[1] * l), cb = (int)(k[2] * l);
                E(sx + a0 * hw, sy + dy, (a1 - a0) * hw + 0.6f, 1, cr > 255 ? 255 : cr, cg > 255 ? 255 : cg, cb > 255 ? 255 : cb, 255);
            }
        }
        int by = (int)(r * 1.5f);
        E(sx - 2, sy + by, 1, 4, 90, 70, 50, 255); E(sx + 2, sy + by, 1, 4, 90, 70, 50, 255);
        E(sx - 3, sy + by + 4, 7, 4, 150, 104, 60, 255); E(sx - 3, sy + by + 4, 7, 1, 196, 146, 90, 255);
        int fl = (frame + i * 37) % 160;                                                   // the burner lights it up now and then
        if (fl < 26 || n > 0.5f) glow(sx, sy + 2, r, 255, 200, 110, (int)((fl < 26 ? 90 : 40) * s));
    }
    for (int i = 0; i < 7; i++) {                                                          // fireworks: a rocket, then a burst that droops
        int per = 190 + i * 23, tt = frame + i * 101, p = tt % per;
        u32 q = hash32((u32)(tt / per) * 31u + (u32)i * 7u);
        float az = i * 51.4f + (q % 30), el = 26 + (q >> 8) % 20;
        const u8* c = BC[(q >> 4) % 6][(q >> 9) & 1];
        if (p < 34) {
            if (skyAt(az, 4 + (el - 4) * p / 34.0f, &sx, &sy)) { E(sx, sy, 2, 3, 255, 240, 190, (int)(230 * s)); E(sx, sy + 3, 1, 5, 255, 180, 90, (int)(130 * s)); }
        } else if (p < 96 && skyAt(az, el, &sx, &sy)) {
            float f = (p - 34) / 62.0f, r = 30.0f * sqrtf(f);
            int a = (int)(255 * (1 - f) * s);
            if (p < 40) glow(sx, sy, 10, 255, 250, 220, (int)(150 * s));
            for (int k = 0; k < 14; k++) {
                float an = k * 0.4488f, rr = r * ((k & 1) ? 1.0f : 0.62f);
                float x = sx + cosf(an) * rr, y = sy + sinf(an) * rr + 14 * f * f;
                E(x - 1, y - 1, 2, 2, (k & 1) ? c[0] : 255, (k & 1) ? c[1] : 244, (k & 1) ? c[2] : 200, a);
                E(x - cosf(an) * 4, y - sinf(an) * 4 - 1, 1, 1, c[0], c[1], c[2], a / 2);
            }
        }
    }
}
static void skyTownEvent(int frame, float n, float horizon) {
    if (s3EvStr <= 0.01f) return;
    switch (s3Ev) {
    case 1: skyGoldRush(frame, s3EvStr, horizon);   break;
    case 2: skyMeteorShower(frame, s3EvStr, n);     break;
    case 3: skyEmberStorm(frame, s3EvStr); break;
    case 4: skyAuroraNight(frame, s3EvStr, n);      break;
    case 5: skySporeBloom(frame, s3EvStr, n);       break;
    case 6: skyStarfall(frame, s3EvStr);            break;
    case 7: skyMarketDay(frame, s3EvStr, n);        break;
    default: break;
    }
}

bool celSkyOn;
// Below the horizon the sky is one flat color, and most of it is behind the ground. A screen cleared to that color
// instead of black doesn't need it drawn at all: say so with this, right before drawSky3D
static bool skyCleared;
u32 skyClearColor(void) {
    int r, g, b;
    skyColor(1, &r, &g, &b);
    skyCleared = true;
    return RGBA(r, g, b, 255);
}
#define SKY_UNDER 14.0f          // pixels under the horizon where the edge of the ground may still show sky
static void sky3DPieces(float horizon, int frame);
void drawSky3D(float yaw, float pitch, float eyeDX, int frame) {
    if (celSkyOn && worldIdx == W_CELESTIAL) { skyCleared = false; return; }                   // (celsky.c's galaxy is there already)
    s3Yaw = yaw; s3Pitch = pitch; s3Dx = eyeDX;
    s3F = 1.0f / tanf(62.0f * (float)M_PI / 360.0f);           // C3_FOVY_DEG
    s3Fx = s3F / (400.0f / 240.0f);
    s3Cy = cosf(-yaw); s3Sy = sinf(-yaw); s3Cp = cosf(-pitch); s3Sp = sinf(-pitch);
    if (DEGS[90] == 0.0f) for (int i = 0; i <= 450; i++) DEGS[i] = sinf(i * (float)M_PI / 180.0f);

    // gradient (the 2D sky's colours) in fine 5-pixel bands, horizon where a level gaze meets the sky
    float horizon = 120.0f + tanf(pitch) * s3F * 120.0f;
    for (int i = 0; i < 48; i++) {
        float y0 = 5.0f * i, v = (y0 + 2.5f - (horizon - 170.0f)) / 170.0f;
        int r, g, b;
        skyColor(v < 0 ? 0 : v > 1 ? 1 : v, &r, &g, &b);
        if (v >= 1) { if (!skyCleared) E(0, y0, 400, 240 - y0, r, g, b, 255); break; }
        E(0, y0, 400, 5, r, g, b, 255);
    }
    skyCleared = false;
    skyLow = horizon + SKY_UNDER; skyOn = true;
    sky3DPieces(horizon, frame);
    skyOn = false;
}
// The rest of it: what glows, shines, drifts and flies over the gradient
static void sky3DPieces(float horizon, int frame) {
    float n = night();
    float sx, sy;

    // sun / moon position (used by the glows below and drawn later)
    float sunP, moonP; int w;
    sceneryCelestial(&sunP, &moonP, &w);
    float sunAz = -90.0f + 180.0f * sunP;                    // roughly east -> west

    // warm horizon glow at sunrise / sunset, strongest toward the sun
    if (gWarm > 0.05f) {
        static const u8 warm[5][3] = { { 255, 150, 90 }, { 255, 90, 60 }, { 255, 170, 200 }, { 255, 140, 200 }, { 255, 150, 230 } };
        const u8* wc = warm[worldIdx];
        for (int k = -3; k <= 3; k++)
            if (skyAt(sunAz + k * 30.0f, 6, &sx, &sy)) {
                int a = (int)(gWarm * (70 - (k < 0 ? -k : k) * 16));
                if (a > 0) haze(sx, sy, 110, 46, C3(wc), a);
            }
    }
    // Crimson: red haze on the horizon all round, pulsing gently
    if (worldIdx == W_CRIMSON) {
        E(0, horizon - 70, 400, 70, 255, 60, 40, 22 + (int)(10 * sinf(frame * 0.03f)));
        E(0, horizon - 34, 400, 34, 255, 90, 40, 26 + (int)(10 * sinf(frame * 0.03f + 1)));
    }

    // stars: more of them, tinted, some big ones with a cross flare
    int a0 = (int)(255 * smooth((n - 0.25f) / 0.6f));
    if (worldIdx == W_CELESTIAL && a0 < 130) a0 = 130;
    if (a0 > 0) {
        static const u8 galC[5][3] = { { 200, 190, 255 }, { 255, 140, 130 }, { 170, 220, 255 }, { 170, 255, 210 }, { 255, 170, 240 } };
        skyGalaxyBand(worldIdx == W_CRIMSON ? a0 / 2 : a0, C3(galC[worldIdx]));
        static const u8 starC[4][3] = { { 230, 235, 255 }, { 255, 240, 210 }, { 200, 215, 255 }, { 255, 215, 200 } };
        for (int i = 0; i < 160; i++) {
            u32 h = hash32(i * 7 + 3);
            if (!skyAt((h % 3600) / 10.0f, 6 + ((h >> 13) % 780) / 10.0f, &sx, &sy)) continue;
            int tw = 150 + (int)(105 * sinf(frame * (0.03f + (i % 5) * 0.012f) + i * 1.7f));
            int a = a0 * tw / 255;
            const u8* c = starC[(h >> 22) & 3];
            if (i % 11 == 0) {                               // bright star with a flare
                E(sx - 2, sy, 5, 1, C3(c), a); E(sx, sy - 2, 1, 5, C3(c), a);
                E(sx - 1, sy - 1, 3, 3, 255, 255, 255, a);
            } else if (i % 4 == 0) E(sx, sy, 2, 2, C3(c), a);
            else E(sx, sy, 1, 1, C3(c), a);
        }
        // shooting stars: two lanes (Celestial: a meteor shower, four lanes)
        int lanes = worldIdx == W_CELESTIAL ? 4 : 2;
        for (int l = 0; l < lanes; l++) skyShootingStar(frame, (worldIdx == W_CELESTIAL ? 260 : 480) + l * 97, l, a0);
    }

    // world extras far away
    if (worldIdx == W_CELESTIAL) {
        // nebula clouds: big soft blobs in pink, blue and violet
        static const u8 neb[4][3] = { { 255, 110, 210 }, { 110, 160, 255 }, { 180, 110, 255 }, { 110, 230, 255 } };
        for (int i = 0; i < 6; i++) {
            u32 h = hash32(i * 101 + 5);
            if (skyAt(i * 60.0f + (h % 20) + frame * 0.001f, 30 + (h >> 8) % 30, &sx, &sy)) {
                const u8* c = neb[i % 4];
                int a = (int)((26 + 10 * sinf(frame * 0.01f + i)) * (0.6f + 0.5f * n));
                haze(sx, sy, 150 + (h >> 4) % 60, 70 + (h >> 12) % 30, C3(c), a);
                haze(sx + 20, sy + 6, 80, 40, C3(neb[(i + 1) % 4]), a);
            }
        }
        static const u8 cols[3][3] = { { 255, 120, 220 }, { 120, 170, 255 }, { 190, 130, 255 } };
        for (int band = 0; band < 3; band++)
            skyRibbon(22 + band * 9, 4, band * 2.0f, 0.002f, frame, 26, C3(cols[band]), (int)(30 * (0.5f + 0.5f * n)), band);
        if (skyAt(-95, 52, &sx, &sy)) drawSpiralAt(sx, sy, frame);
        if (skyAt(140, 20, &sx, &sy)) drawPlanetAt(sx, sy);
        if (skyAt(20, 44, &sx, &sy)) {                         // a small second moon
            glow(sx, sy, 9, 200, 230, 255, 60);
            discE(sx, sy, 4, 200, 225, 255, 255);
            E(sx - 2, sy - 2, 2, 2, 240, 250, 255, 255);
        }
        if (skyAt(55, 24, &sx, &sy)) drawFloatIsland(sx - 24, sy, 48, frame, 1);
        if (skyAt(-150, 30, &sx, &sy)) drawFloatIsland(sx - 16, sy, 32, frame, 2);
        if (skyAt(-40, 34, &sx, &sy)) drawFloatIsland(sx - 20, sy, 40, frame, 3);
        if (skyAt(-110, 18, &sx, &sy)) drawFloatIsland(sx - 12, sy, 24, frame, 4);
    }
    if (worldIdx == W_CRIMSON) {
        if (skyAt(105, 17, &sx, &sy)) drawVolcanoAt(sx, sy, frame);
        if (skyAt(-62, 12, &sx, &sy)) drawVolcanoAt(sx, sy, frame + 140);
        // embers drifting high across the sky
        for (int i = 0; i < 18; i++) {
            u32 h = hash32(i * 29 + 3);
            float t = fmodf(frame * (0.03f + (h % 10) * 0.004f) + (h >> 6) % 40, 40.0f);
            if (!skyAt((h % 360) + t * 0.6f, 8 + t, &sx, &sy)) continue;
            int a = (int)(220 * (1 - t / 40.0f));
            E(sx, sy, 2, 2, 255, 150 + (h >> 16) % 80, 50, a);
        }
    }
    if (worldIdx == W_FUNGAL) {
        static const float SAZ[5] = { -130, -55, 25, 95, 160 };
        for (int i = 0; i < 5; i++)
            if (skyAt(SAZ[i], 12 + (i % 2) * 3, &sx, &sy)) drawGiantShroomAt(sx, sy, (i % 2) ? 1 : 2, frame, i);
        // floating spore lights rising into the sky
        for (int i = 0; i < 16; i++) {
            u32 h = hash32(i * 41 + 9);
            float t = fmodf(frame * (0.02f + (h % 8) * 0.003f) + (h >> 6) % 50, 50.0f);
            if (!skyAt((h % 360) + 4 * sinf(t * 0.2f + i), 6 + t, &sx, &sy)) continue;
            int a = (int)((110 + 140 * n) * (1 - t / 50.0f));
            E(sx, sy, 2, 2, i % 2 ? 150 : 255, 255, i % 2 ? 140 : 220, a);
            if (n > 0.4f) E(sx - 1, sy - 1, 4, 4, 150, 255, 200, a / 5);
        }
    }
    if (worldIdx == W_FROST) {
        // aurora: brighter, with hanging curtain rays; a faint one already at dusk
        float an = smooth((n - 0.2f) / 0.6f);
        if (an > 0.02f) {
            int a = (int)(100 * an);
            skyRibbon(30, 5, 0, 0.012f, frame, 30, 80, 255, 170, a, 0);
            skyRibbon(24, 5, 0.5f, 0.012f, frame, 16, 120, 140, 255, a / 2, 1);
            skyRibbon(38, 4, 1.7f, 0.009f, frame, 14, 200, 120, 255, a / 3, 2);
            float yawDeg = -s3Yaw * 180.0f / (float)M_PI;      // azimuth you face (skyAt: az = -yaw)
            for (int k = -15; k <= 15; k++) {
                float az = floorf(yawDeg / 4.0f) * 4.0f + k * 4.0f;
                float wave = sinf(az * 0.05f + frame * 0.012f) * 5 + sinf(az * 0.13f - frame * 0.012f * 1.7f) * 2;
                if (!skyAt(az, 30 + wave, &sx, &sy)) continue;
                int ra = (int)(a * 0.5f * (0.5f + 0.5f * sinf(az * 0.4f + frame * 0.05f)));
                for (int s = 0; s < 3; s++) E(sx, sy + 8 + s * 9, 2, 9, 90, 255, 180, ra * (3 - s) / 3);
            }
        }
    }

    // high cirrus by day and at sunset (not in Crimson's ash or Celestial's space)
    if (worldIdx != W_CRIMSON && worldIdx != W_CELESTIAL && n < 0.85f) {
        int cr = lerpi(WL->cloud[0], 255, gWarm), cg = lerpi(WL->cloud[1], 160, gWarm), cb = lerpi(WL->cloud[2], 170, gWarm);
        cr = cr * ambR >> 8; cg = cg * ambG >> 8; cb = cb * ambB >> 8;
        skyCirrus(frame, cr > 255 ? 255 : cr, cg > 255 ? 255 : cg, cb > 255 ? 255 : cb, (int)(70 * (1 - n)));
    }

    // sun and moon on the same east-to-west path as before
    for (int k = 0; k < 2; k++) {
        float pp = k == 0 ? sunP : moonP;
        if (pp <= 0.0f || pp >= 1.0f) continue;
        float a = (float)M_PI * pp;
        float d[3] = { -cosf(a), sinf(a) * 0.85f + 0.06f, -0.55f };
        float l = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
        d[0] /= l; d[1] /= l; d[2] /= l;
        if (!skyDir(d, &sx, &sy)) continue;
        if (k == 0) {
            haze(sx, sy, 150, 130, 255, lerpi(240, 160, gWarm), lerpi(170, 80, gWarm), 40);   // wide soft halo
            glow(sx, sy, 34, 255, lerpi(235, 150, gWarm), lerpi(120, 60, gWarm), 110);
            for (int q = 0; q < 8; q++) {                                                    // faint rays
                float an = q * 0.7854f + frame * 0.002f;
                int len = (q % 2) ? 40 : 58;
                for (int s = 1; s < 4; s++)
                    E(sx + cosf(an) * (14 + s * len / 4) - 1, sy + sinf(an) * (14 + s * len / 4) - 1, 3, 3,
                      255, lerpi(245, 190, gWarm), lerpi(190, 110, gWarm), 44 - s * 10);
            }
            if (worldIdx == W_FROST) {
                for (int q = 0; q < 24; q++) { float an = q * 0.2618f; E(sx + cosf(an) * 30 - 1, sy + sinf(an) * 30 - 1, 3, 3, 230, 240, 255, 70); }
                for (int sd = -1; sd <= 1; sd += 2) {                                       // sun dogs
                    discE(sx + sd * 30, sy, 3, 255, 250, 230, 150);
                    E(sx + sd * 30 - 1, sy - 6, 2, 12, 255, 220, 200, 70);
                }
                E(sx - 2, sy - 50, 4, 100, 255, 245, 220, 40);                               // sun pillar
            }
            discE(sx, sy, 15, 255, lerpi(245, 190, gWarm), lerpi(170, 90, gWarm), 255);
            discE(sx - 3, sy - 3, 9, 255, 255, lerpi(225, 170, gWarm), 255);
        } else {
            static const u8 moonC[5][3] = { { 235, 238, 225 }, { 236, 96, 80 }, { 220, 236, 255 }, { 200, 250, 190 }, { 250, 230, 255 } };
            static const u8 glowC[5][3] = { { 190, 210, 255 }, { 255, 80, 60 }, { 170, 220, 255 }, { 140, 255, 140 }, { 230, 170, 255 } };
            const u8* mc = moonC[worldIdx];
            haze(sx, sy, 120, 110, C3(glowC[worldIdx]), worldIdx == W_CRIMSON ? 50 : 30);    // wide moonlit halo
            glow(sx, sy, worldIdx == W_CRIMSON ? 32 : 26, C3(glowC[worldIdx]), worldIdx == W_CRIMSON ? 110 : 70);
            if (worldIdx == W_CRIMSON || worldIdx == W_FROST)                              // a halo ring
                for (int q = 0; q < 28; q++) { float an = q * 0.2244f; E(sx + cosf(an) * 22 - 1, sy + sinf(an) * 22 - 1, 2, 2, C3(glowC[worldIdx]), 80); }
            discE(sx, sy, 11, C3(mc), 255);
            E(sx - 5, sy - 4, 4, 4, mc[0] * 85 / 100, mc[1] * 85 / 100, mc[2] * 85 / 100, 255);
            E(sx + 2, sy + 1, 5, 4, mc[0] * 87 / 100, mc[1] * 87 / 100, mc[2] * 87 / 100, 255);
            E(sx - 2, sy + 5, 3, 2, mc[0] * 85 / 100, mc[1] * 85 / 100, mc[2] * 85 / 100, 255);
            E(sx + 4, sy - 6, 2, 2, mc[0] * 80 / 100, mc[1] * 80 / 100, mc[2] * 80 / 100, 255);
            E(sx - 7, sy + 1, 2, 3, 255, 255, 255, 90);                                     // lit rim
        }
    }

    // clouds drifting round the whole horizon (the world's own kind), tinted by the sunset
    if (worldIdx != W_CELESTIAL)
        for (int i = 0; i < 16; i++) {
            u32 h = hash32(i * 31 + 7);
            float az = i * (360.0f / 16) + (h % 20) + frame * (0.004f + (i % 3) * 0.0015f);
            float el = 12 + (h >> 8) % 22;
            if (!skyAt(az, el, &sx, &sy)) continue;
            int sc = (i % 3 == 0) ? 3 : (i % 2) ? 1 : 2;
            switch (worldIdx) {
            case W_CRIMSON: {
                drawAshCloud(sx - 24 * sc, sy, sc);
                // lightning flickering inside the ash now and then
                int p = (frame + i * 173) % 900;
                if (p < 10 && (p % 4) < 2) {
                    glow(sx, sy + 6 * sc, 22 * sc, 255, 200, 180, 120);
                    for (int z = 0; z < 5; z++) E(sx + ((hash32(i + z) % 7) - 3) * 2, sy + 12 * sc + z * 5, 2, 6, 255, 240, 230, 220);
                }
                break;
            }
            case W_FROST:   drawSnowCloud(sx - 22 * sc, sy, sc); break;
            case W_FUNGAL:  drawSporeCloud(sx - 17 * sc, sy, sc, frame, i); break;
            default:
                drawCloud(sx - 13 * sc, sy, sc);
                E(sx - 7 * sc, sy, 10 * sc, sc, 255, 255, 255, (int)(110 * gLight));         // sunlit top edge
                break;
            }
            if (gWarm > 0.1f && worldIdx != W_CRIMSON)                                       // pink/orange underside at sunset
                E(sx - 12 * sc, sy + 8 * sc, 24 * sc, 3 * sc, 255, 140, 120, (int)(90 * gWarm));
        }

    // flyers
    switch (worldIdx) {
    case W_CRIMSON:
        for (int i = 0; i < 8; i++)
            if (skyAt(i * 45.0f + frame * (0.12f + (i % 3) * 0.03f), 14 + (i % 4) * 4 + 3.0f * sinf(frame * 0.07f + i * 1.7f), &sx, &sy))
                drawBat(sx, sy, frame, i);
        break;
    case W_FROST:
        if (gLight >= 0.5f)
            for (int f = 0; f < 2; f++)
                if (skyAt(f * 180.0f + frame * 0.06f, 22 + f * 5 + sinf(frame * 0.02f + f), &sx, &sy)) drawGeeseAt(sx, sy, frame);
        break;
    case W_FUNGAL:
        for (int i = 0; i < 6; i++)
            if (skyAt(i * 60.0f + frame * (0.02f + (i % 3) * 0.008f), 14 + (i % 3) * 6 + 2.0f * sinf(frame * 0.025f + i * 2.0f), &sx, &sy))
                drawJelly(sx, sy, frame, i);
        break;
    case W_CELESTIAL:
        for (int c = 0; c < 3; c++) {
            int period = 700 + c * 260, p = (frame + c * 333) % period;
            if (p > 300) continue;
            int k = (frame + c * 333) / period;
            float az0 = (float)(hash32(k * 7 + c) % 360);
            int fade = p < 30 ? p * 8 : p > 270 ? (300 - p) * 8 : 255;
            if (fade > 255) fade = 255;
            if (skyAt(az0 - p * 0.35f, 34 - p * 0.05f, &sx, &sy)) drawComet(sx, sy, fade);
        }
        break;
    default:
        if (gLight >= 0.5f && WL->birds)
            for (int i = 0; i < 9; i++)
                if (skyAt((i / 3) * 120.0f + (i % 3) * 2.5f + frame * 0.08f, 18 + (i % 3) * 2 + sinf(frame * 0.03f + i), &sx, &sy))
                    drawBird(sx, sy, frame, i);
        if (gLight >= 0.4f && skyAt(-35.0f + frame * 0.003f, 26 + 2 * sinf(frame * 0.004f), &sx, &sy))
            drawBalloonAt(sx, sy, frame);
        break;
    }
    skyTownEvent(frame, n, horizon);           // the town's weather event on top of everything
}
#endif
