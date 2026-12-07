// Miner's Haven - title screen with an animated intro (see title.h).
//
// Intro timeline (frames at 60 fps, about 4.3 s, any button skips):
//   0-24     fade in on a rock wall lit by a lantern
//   30/62/94 three pickaxe strikes: sparks, shake, cracks that leak light
//   122      the wall shatters: chunks fly off and rain into the cave below,
//            revealing your world's sky
//   142-190  the letters of MINER'S drop in one by one (a clink each)
//   196-206  HAVEN slams down (boom + shimmer chord), dust bursts out
//   214      the "3DS EDITION" plank drops in on two ropes
//   228      a shine sweeps across the gold
//   236      the title song starts; at 256 the prompt appears
#include "title.h"
#include "sound.h"
#include <math.h>
#include <string.h>
#include <stdio.h>
#ifdef SCENERY_PREVIEW
float fontDraw(const char* s, float x, float y, float scale, u32 color);
float fontWidth(const char* s, float scale);
#else
#include "font.h"
#endif

#define T_FADEIN     24
#define T_HIT1       30
#define T_HIT2       62
#define T_HIT3       94
#define T_SHATTER   122
#define T_LETTERS   142
#define LETTER_GAP    8
#define LETTER_FALL  16
#define T_HAVEN     196
#define HAVEN_FALL   10
#define T_PLANK     214
#define PLANK_FALL   10
#define T_SHINE     228
#define SHINE_LEN    34
#define T_MUSIC     236
#define T_DONE      256
#define LEAVE_LEN    40       // A pressed: flash, then fade to black
#define FADEIN_LEN   24       // the game fades in from black

#define IMPACT_X    200
#define IMPACT_Y    112

// ---- palette (same as assets/tools/logo_art.py) ----
#define GOLD_HI   255, 236, 140
#define GOLD      240, 200,  60
#define GOLD_MID  222, 166,  40
#define GOLD_DK   176, 112,  30
#define OUTLINE    46,  26,  18
#define SHADOW     24,  14,  12

static void R(float x, float y, float w, float h, int r, int g, int b, int a) {
    if (a <= 0 || w <= 0 || h <= 0) return;
    C2D_DrawRectSolid(x, y, 0.0f, w, h, C2D_Color32(r, g, b, a > 255 ? 255 : a));
}

static unsigned hash2(int x, int y, int s) {
    unsigned n = (unsigned)x * 374761393u + (unsigned)y * 668265263u + (unsigned)s * 2246822519u;
    n = (n ^ (n >> 13)) * 1274126177u;
    return (n ^ (n >> 16)) & 0xFFFF;
}
static float frand(unsigned* s) {                 // 0..1
    *s = *s * 1664525u + 1013904223u;
    return (*s >> 8) / 16777216.0f;
}

// The five worlds' ore colors (base, highlight, dark), like the logo
static const unsigned char WORLD_ORE[5][3][3] = {
    { { 240, 200,  60 }, { 255, 244, 170 }, { 170, 110,  20 } },   // Haven gold
    { { 214,  44,  60 }, { 255, 130, 130 }, { 120,  16,  32 } },   // Crimson
    { { 110, 200, 245 }, { 220, 248, 255 }, {  40, 110, 170 } },   // Frost
    { { 120, 210,  90 }, { 210, 255, 170 }, {  50, 120,  50 } },   // Fungal
    { { 170, 120, 255 }, { 236, 210, 255 }, {  90,  50, 170 } },   // Celestial
};

// ===================================================================
//  Logo letters: the 5x7 pixel font from the logo, drawn as merged
//  runs of cells (about 45 rectangles per letter).
// ===================================================================
static const char* glyphRows(char c) {
    switch (c) {   // 7 rows of 5 (apostrophe: 1 column)
    case 'M': return "10001" "11011" "11111" "10101" "10001" "10001" "10001";
    case 'I': return "11111" "00100" "00100" "00100" "00100" "00100" "11111";
    case 'N': return "10001" "11001" "10101" "10011" "10001" "10001" "10001";
    case 'E': return "11111" "10000" "10000" "11110" "10000" "10000" "11111";
    case 'R': return "11110" "10001" "10001" "11110" "10100" "10010" "10001";
    case 'S': return "01111" "10000" "10000" "01110" "00001" "00001" "11110";
    case 'H': return "10001" "10001" "10001" "11111" "10001" "10001" "10001";
    case 'A': return "01110" "10001" "10001" "11111" "10001" "10001" "10001";
    case 'V': return "10001" "10001" "10001" "10001" "10001" "01010" "00100";
    case '\'': return "1" "1" "0" "0" "0" "0" "0";
    default:  return "00000" "00000" "00000" "00000" "00000" "00000" "00000";
    }
}

typedef struct {
    char c;
    int  cols, scale;
    float x, y;           // final top-left
    int  line;            // 0 = MINER'S, 1 = HAVEN
} Letter;

#define LOGO_SCALE    6
#define LINE1_Y      20
#define LINE2_Y      72
#define PLANK_W     128
#define PLANK_H      20
#define PLANK_Y     124
static Letter letters[12];
static int    numLetters, numLine1;

static void layoutLine(const char* s, int line, float y) {
    int gap = LOGO_SCALE / 2 + 1, w = 0;
    for (const char* p = s; *p; p++) w += (*p == '\'' ? 1 : 5) * LOGO_SCALE + (p[1] ? gap : 0);
    float x = 200 - w / 2;
    for (const char* p = s; *p; p++) {
        Letter* L = &letters[numLetters++];
        L->c = *p;
        L->cols = *p == '\'' ? 1 : 5;
        L->scale = LOGO_SCALE;
        L->x = x; L->y = y; L->line = line;
        x += L->cols * LOGO_SCALE + gap;
    }
}

static bool cellOn(const Letter* L, int i, int j) {
    if (i < 0 || j < 0 || i >= L->cols || j >= 7) return false;
    return glyphRows(L->c)[j * L->cols + i] == '1';
}

// Shine: a diagonal band moving left to right (sx = its x at y = 0)
static void shineOver(float x0, float x1, float y, float h, float sx) {
    float yc = y + h * 0.5f;
    float b0 = sx + yc * 0.55f, b1 = b0 + 8;
    float a = x0 > b0 ? x0 : b0, b = x1 < b1 ? x1 : b1;
    if (b > a) R(a, y, b - a, h, 255, 252, 225, 150);
    b0 = b1 + 4; b1 = b0 + 3;
    a = x0 > b0 ? x0 : b0; b = x1 < b1 ? x1 : b1;
    if (b > a) R(a, y, b - a, h, 255, 252, 225, 100);
}

static void drawLetter(const Letter* L, float ox, float oy, float shineX) {
    static const unsigned char ramp[5][3] = { { GOLD_HI }, { GOLD }, { GOLD }, { GOLD_MID }, { GOLD_DK } };
    int S = L->scale, H = 7 * S;
    float X = floorf(ox + 0.5f), Y = floorf(oy + 0.5f);
    for (int pass = 0; pass < 3; pass++) {
        for (int j = 0; j < 7; j++) {
            for (int i = 0; i < L->cols; ) {
                if (!cellOn(L, i, j)) { i++; continue; }
                int a = i;
                while (i < L->cols && cellOn(L, i, j)) i++;
                float x = X + a * S, y = Y + j * S, w = (i - a) * S;
                if (pass == 0) R(x - 1, y + 1, w + 2, S + 2, SHADOW, 255);        // drop shadow
                else if (pass == 1) R(x - 1, y - 1, w + 2, S + 2, OUTLINE, 255);   // outline
                else {
                    // gold gradient top to bottom over the whole letter height
                    for (int yy = 0; yy < S; ) {
                        int k = (j * S + yy) * 5 / H; if (k > 4) k = 4;
                        int e = yy;
                        while (e < S && ((j * S + e) * 5 / H) == k) e++;
                        R(x, y + yy, w, e - yy, ramp[k][0], ramp[k][1], ramp[k][2], 255);
                        yy = e;
                    }
                    if (shineX > -500) shineOver(x, x + w, y, S, shineX);
                }
            }
        }
    }
    // stroke edges: top catches the light, bottom is darker
    for (int j = 0; j < 7; j++)
        for (int i = 0; i < L->cols; i++) {
            if (!cellOn(L, i, j)) continue;
            if (!cellOn(L, i, j - 1)) R(X + i * S, Y + j * S, S, 1, GOLD_HI, 255);
            if (!cellOn(L, i, j + 1)) R(X + i * S, Y + j * S + S - 1, S, 1, GOLD_DK, 255);
        }
}

// ===================================================================
//  State
// ===================================================================
enum { PH_INTRO, PH_IDLE, PH_LEAVE, PH_DONE };
static TitleInfo info;
static int  phase, t, idleT, leaveT, fadeIn;
static int  shakeT;
static float shakeAmp;

// sparks, dust, glitter (top or bottom screen)
typedef struct { float x, y, vx, vy, g; int life, max; unsigned char r, gg, b, size, bottom; } Part;
#define MAX_PARTS 200
static Part parts[MAX_PARTS];

// rock wall chunks after the shatter (top-screen coordinates; they fall on into the cave below)
typedef struct { float x, y, vx, vy; unsigned char w, h, shade; bool on; } Chunk;
#define WALL_TW   24
#define WALL_TH   16
#define WALL_COLS (400 / WALL_TW + 2)
#define WALL_ROWS (240 / WALL_TH)
static Chunk chunks[WALL_COLS * WALL_ROWS];

// cracks from the pickaxe strikes
#define CRACK_BRANCHES 9
#define CRACK_STEPS   36
static float crackX[CRACK_BRANCHES][CRACK_STEPS], crackY[CRACK_BRANCHES][CRACK_STEPS];

static unsigned rng = 0x51C0FFEEu;

static void spawn(float x, float y, float vx, float vy, float g, int life,
                  int r, int gg, int b, int size, bool bottom) {
    for (int i = 0; i < MAX_PARTS; i++) {
        if (parts[i].life > 0) continue;
        Part* p = &parts[i];
        p->x = x; p->y = y; p->vx = vx; p->vy = vy; p->g = g;
        p->life = p->max = life;
        p->r = r; p->gg = gg; p->b = b; p->size = size; p->bottom = bottom;
        return;
    }
}

static void sparks(float x, float y, int n, float speed) {
    for (int k = 0; k < n; k++) {
        float a = frand(&rng) * 6.2832f, s = speed * (0.35f + frand(&rng));
        int c = k % 3;
        spawn(x, y, cosf(a) * s, sinf(a) * s - 1.0f, 0.18f, 16 + (int)(frand(&rng) * 20),
              c == 0 ? 255 : 255, c == 0 ? 255 : c == 1 ? 220 : 160, c == 0 ? 220 : c == 1 ? 90 : 40,
              k % 4 == 0 ? 3 : 2, false);
    }
}

static void shake(float amp, int frames) { shakeAmp = amp; shakeT = frames; }
static float shakeX(void) { return shakeT > 0 ? shakeAmp * shakeT / 12.0f * ((int)(hash2(t, 1, 7) % 3) - 1) : 0; }
static float shakeY(void) { return shakeT > 0 ? shakeAmp * shakeT / 12.0f * ((int)(hash2(t, 2, 7) % 3) - 1) : 0; }

static void buildCracks(void) {
    unsigned s = 0xC4AC4u;
    for (int b = 0; b < CRACK_BRANCHES; b++) {
        float a = b * 6.2832f / CRACK_BRANCHES + (frand(&s) - 0.5f) * 0.6f;
        float x = IMPACT_X, y = IMPACT_Y;
        for (int k = 0; k < CRACK_STEPS; k++) {
            a += (frand(&s) - 0.5f) * 0.8f;
            float len = 3.0f + frand(&s) * 2.5f;
            x += cosf(a) * len; y += sinf(a) * len * 0.8f;
            crackX[b][k] = x; crackY[b][k] = y;
        }
    }
}

void titleStart(const TitleInfo* in) {
    info = *in;
    if (info.world < 0 || info.world > 4) info.world = 0;
    numLetters = 0;
    layoutLine("MINER'S", 0, LINE1_Y);
    numLine1 = numLetters;
    layoutLine("HAVEN", 1, LINE2_Y);
    buildCracks();
    memset(parts, 0, sizeof parts);
    memset(chunks, 0, sizeof chunks);
    phase = PH_INTRO;
    t = idleT = leaveT = fadeIn = shakeT = 0;
}

bool titleActive(void) { return phase != PH_DONE; }

int titleMusic(void) {
    if (phase == PH_IDLE) return MUS_TITLE;
    if (phase == PH_INTRO && t >= T_MUSIC) return MUS_TITLE;
    return MUS_NONE;
}

// When each letter lands (frame of the intro)
static int letterLand(int i) {
    if (i < numLine1) return T_LETTERS + i * LETTER_GAP + LETTER_FALL;
    return T_HAVEN + HAVEN_FALL;
}

static void shatterWall(void) {
    int n = 0;
    for (int row = 0; row < WALL_ROWS; row++)
        for (int col = 0; col < WALL_COLS; col++) {
            Chunk* c = &chunks[n++];
            float x0 = col * WALL_TW - (row % 2 ? WALL_TW / 2 : 0) - WALL_TW / 2;
            float cx = x0 + WALL_TW / 2, cy = row * WALL_TH + WALL_TH / 2;
            float dx = cx - IMPACT_X, dy = cy - IMPACT_Y;
            float d = sqrtf(dx * dx + dy * dy) + 1;
            float push = 9.0f * expf(-d / 160.0f) + 1.0f;
            c->on = true;
            c->w = WALL_TW - 2 - (int)(frand(&rng) * 8);
            c->h = WALL_TH - 2 - (int)(frand(&rng) * 6);
            c->x = cx - c->w / 2; c->y = cy - c->h / 2;
            c->vx = dx / d * push + (frand(&rng) - 0.5f) * 2;
            c->vy = dy / d * push - 2.5f - frand(&rng) * 2;
            c->shade = hash2(col, row, 3) % 3;
        }
}

static void endIntro(void) {        // skip or intro finished: jump to the finished logo
    phase = PH_IDLE;
    t = T_DONE;
    idleT = 0;
    for (unsigned i = 0; i < sizeof chunks / sizeof chunks[0]; i++) chunks[i].on = false;
    for (int i = 0; i < MAX_PARTS; i++) parts[i].life = 0;
    shakeT = 0;
}

void titleUpdate(bool skip, bool confirm, void (*play)(int sfx)) {
    if (phase == PH_DONE) return;

    if (phase == PH_INTRO) {
        if (skip && t > 4) { endIntro(); if (play) play(SFX_INTRO_LOGO); }
        else {
            t++;
            if (t == T_HIT1 || t == T_HIT2 || t == T_HIT3) {
                if (play) play(SFX_INTRO_STRIKE);
                float k = t == T_HIT3 ? 1.5f : 1.0f;
                sparks(IMPACT_X, IMPACT_Y, (int)(20 * k), 3.2f * k);
                shake(3.0f * k, 10);
                for (int d = 0; d < 6; d++)          // dust falls from the ceiling below
                    spawn(40 + frand(&rng) * 240, -2, 0, 0.5f + frand(&rng), 0.06f, 70, 120, 100, 90, 2, true);
            }
            if (t == T_SHATTER) {
                if (play) play(SFX_INTRO_SHATTER);
                shatterWall();
                sparks(IMPACT_X, IMPACT_Y, 40, 5.5f);
                shake(5.0f, 14);
            }
            for (int i = 0; i < numLetters; i++) {
                if (t != letterLand(i)) continue;
                const Letter* L = &letters[i];
                if (L->line == 0) {
                    if (play) play(SFX_INTRO_LETTER);
                    for (int k = 0; k < 6; k++)
                        spawn(L->x + frand(&rng) * L->cols * L->scale, L->y + 42, (frand(&rng) - 0.5f) * 2, -frand(&rng) * 1.5f,
                              0.08f, 18, 255, 236, 140, 2, false);
                } else if (i == numLine1) {               // HAVEN lands as one piece
                    if (play) play(SFX_INTRO_LOGO);
                    shake(4.0f, 14);
                    for (int k = 0; k < 36; k++) {
                        float x = 110 + frand(&rng) * 180;
                        float dir = x < 200 ? -1.0f : 1.0f;
                        spawn(x, LINE2_Y + 44, dir * (0.8f + frand(&rng) * 2.4f), -frand(&rng) * 1.2f, 0.02f,
                              26 + (int)(frand(&rng) * 20), k % 3 ? 210 : 255, k % 3 ? 190 : 236, k % 3 ? 160 : 140, 3, false);
                    }
                }
            }
            if (t == T_SHINE && play) play(SFX_INTRO_SHINE);
            if (t >= T_DONE) endIntro();
        }
    } else if (phase == PH_IDLE) {
        idleT++;
        if (confirm) {
            phase = PH_LEAVE;
            leaveT = 0;
            if (play) play(SFX_TITLE_START);
            for (int k = 0; k < 24; k++) {
                float a = frand(&rng) * 6.2832f, s = 1.0f + frand(&rng) * 2.5f;
                spawn(160 + cosf(a) * 60, 74 + sinf(a) * 10, cosf(a) * s, sinf(a) * s, 0.05f, 30,
                      255, 236, 140, 2, true);
            }
        }
    } else if (phase == PH_LEAVE) {
        idleT++;
        if (++leaveT >= LEAVE_LEN) { phase = PH_DONE; fadeIn = FADEIN_LEN; }
    }

    // physics
    if (shakeT > 0) shakeT--;
    for (int i = 0; i < MAX_PARTS; i++) {
        Part* p = &parts[i];
        if (p->life <= 0) continue;
        p->life--;
        p->vy += p->g;
        p->x += p->vx; p->y += p->vy;
    }
    for (unsigned i = 0; i < sizeof chunks / sizeof chunks[0]; i++) {
        Chunk* c = &chunks[i];
        if (!c->on) continue;
        c->vy += 0.42f;
        c->x += c->vx; c->y += c->vy;
        if (c->y > 520 || c->x < -60 || c->x > 460) c->on = false;
    }
}

// ===================================================================
//  Drawing helpers
// ===================================================================
static const unsigned char STONE_SH[3][3] = { { 74, 66, 76 }, { 86, 76, 86 }, { 64, 56, 66 } };

// One brick of mine rock: fill, lit top, dark bottom/right edge
static void rockTile(float x, float y, float w, float h, int shade, int light) {
    const unsigned char* c = STONE_SH[shade];
    R(x, y, w, h, c[0] * light / 256, c[1] * light / 256, c[2] * light / 256, 255);
    R(x, y, w, 1, (c[0] + 34) * light / 256, (c[1] + 32) * light / 256, (c[2] + 34) * light / 256, 255);
    R(x, y + h - 1, w, 1, c[0] / 2 * light / 256, c[1] / 2 * light / 256, c[2] / 2 * light / 256, 255);
    R(x + w - 1, y, 1, h, c[0] / 2 * light / 256, c[1] / 2 * light / 256, c[2] / 2 * light / 256, 255);
}

// Dithered round glow made of horizontal spans
static void glow(float cx, float cy, float rad, int r, int g, int b, int a) {
    for (int ring = 0; ring < 3; ring++) {
        float rr = rad * (1.0f - ring * 0.3f);
        for (float dy = -rr; dy < rr; dy += 4) {
            float hw = sqrtf(rr * rr - (dy + 2) * (dy + 2));
            if (hw < 1) continue;
            hw = floorf(hw / 2) * 2;
            R(cx - hw, cy + dy, hw * 2, 4, r, g, b, a);
        }
    }
}

static void sparkle(float x, float y, int a, int size) {
    R(x, y, 1, 1, 255, 255, 230, a);
    R(x - size, y, size, 1, 255, 255, 230, a * 2 / 3);
    R(x + 1, y, size, 1, 255, 255, 230, a * 2 / 3);
    R(x, y - size, 1, size, 255, 255, 230, a * 2 / 3);
    R(x, y + 1, 1, size, 255, 255, 230, a * 2 / 3);
}

static void drawParts(bool bottom, float ox, float oy) {
    for (int i = 0; i < MAX_PARTS; i++) {
        const Part* p = &parts[i];
        if (p->life <= 0) continue;
        float x = p->x, y = p->y;
        if (bottom != (bool)p->bottom) {
            if (bottom && !p->bottom && y > 240) { x -= 40; y -= 240; }   // a top-screen spark falling into the cave
            else continue;
        }
        int a = 255 * p->life / (p->max > 0 ? p->max : 1);
        R(x + ox, y + oy, p->size, p->size, p->r, p->gg, p->b, a);
    }
}

// The rock wall over the whole top screen (before it shatters)
static void drawWall(float ox, float oy) {
    int light = 150 + (t > T_HIT2 ? 30 : 0);
    for (int row = 0; row < WALL_ROWS; row++)
        for (int col = 0; col < WALL_COLS; col++) {
            float x = col * WALL_TW - (row % 2 ? WALL_TW / 2 : 0) - WALL_TW / 2 + ox;
            float y = row * WALL_TH + oy;
            rockTile(x, y, WALL_TW, WALL_TH, hash2(col, row, 3) % 3, light);
            unsigned h = hash2(col, row, 11);
            if (h % 7 == 0) {                     // a fleck of ore from one of the worlds
                const unsigned char* c = WORLD_ORE[h % 5][0];
                float fx = x + 4 + h % 12, fy = y + 4 + (h >> 4) % 6;
                R(fx, fy, 3, 2, c[0] * light / 256, c[1] * light / 256, c[2] * light / 256, 255);
                R(fx, fy, 1, 1, 255, 255, 230, 120);
            }
        }
    // lantern light from the cave below
    for (int k = 0; k < 6; k++) R(0, 240 - (k + 1) * 14, 400, 14, 255, 190, 110, 6);
    glow(200, 260, 150, 255, 170, 80, 12);

    // cracks: grow for a few frames after each strike
    int vis = 0;
    if (t >= T_HIT3)      vis = 22 + (t - T_HIT3) * 3;
    else if (t >= T_HIT2) vis = 11 + (t - T_HIT2) * 2;
    else if (t >= T_HIT1) vis = (t - T_HIT1) * 2;
    int cap = t >= T_HIT3 ? CRACK_STEPS : t >= T_HIT2 ? 22 : t >= T_HIT1 ? 11 : 0;
    if (vis > cap) vis = cap;
    if (vis > 0) {
        R(IMPACT_X - 6 + ox, IMPACT_Y - 5 + oy, 12, 10, 20, 14, 16, 255);    // the dent
        R(IMPACT_X - 4 + ox, IMPACT_Y - 7 + oy, 8, 14, 20, 14, 16, 255);
    }
    int leak = t >= T_HIT2 ? (t >= T_HIT3 ? 255 : 150) : 0;
    float pulse = 0.75f + 0.25f * sinf(t * 0.35f);
    for (int b = 0; b < CRACK_BRANCHES; b++) {
        int n = vis - (b % 3) * 2;               // some branches lag behind
        float px = IMPACT_X, py = IMPACT_Y;
        for (int k = 0; k < n && k < CRACK_STEPS; k++) {
            float x = crackX[b][k], y = crackY[b][k];
            int w = k < 12 ? 3 : 2;                  // thinner toward the tips
            for (int q = 0; q < 3; q++) {            // fill the gap from the last point: one unbroken crack
                float u = (q + 1) / 3.0f;
                R(floorf(px + (x - px) * u) - 1 + ox, floorf(py + (y - py) * u) - 1 + oy, w, w, 22, 14, 18, 255);
            }
            if (leak && k % 2 == 0) R(floorf(x) + ox, floorf(y) + oy, 1, 1, 255, 226, 150, (int)(leak * pulse));
            px = x; py = y;
        }
    }
    if (leak) {
        glow(IMPACT_X + ox, IMPACT_Y + oy, t >= T_HIT3 ? 26 + (t - T_HIT3) * 0.5f : 16, 255, 220, 140, (int)(30 * pulse));
        R(IMPACT_X - 2 + ox, IMPACT_Y - 2 + oy, 4, 4, 255, 240, 190, (int)(leak * pulse));
    }
}

static void drawChunks(bool bottom) {
    for (unsigned i = 0; i < sizeof chunks / sizeof chunks[0]; i++) {
        const Chunk* c = &chunks[i];
        if (!c->on) continue;
        float x = c->x, y = c->y;
        if (bottom) { x -= 40; y -= 250; if (y < -20 || y > 240) continue; }
        else if (y > 240) continue;
        rockTile(x, y, c->w, c->h, c->shade, 190);
    }
}

// A stone block with ore chunks in a world's color (like logo_art.py's ore_block)
static void oreBlock(float x, float y, int world, int size, int seed) {
    rockTile(x, y, size, size, seed % 3, 230);
    const unsigned char (*o)[3] = WORLD_ORE[world];
    static const float ch[4][4] = { { 3, 3, 4, 3 }, { 8, 2, 3, 3 }, { 7, 7, 4, 4 }, { 2, 8, 3, 3 } };
    float s = size / 14.0f;
    for (int k = 0; k < 4; k++) {
        float X = x + floorf(ch[k][0] * s), Y = y + floorf(ch[k][1] * s);
        float W = floorf(ch[k][2] * s), H = floorf(ch[k][3] * s);
        if (W < 2) W = 2;
        if (H < 2) H = 2;
        R(X, Y, W, H, o[0][0], o[0][1], o[0][2], 255);
        R(X, Y + H - 1, W, 1, o[2][0], o[2][1], o[2][2], 255);
        R(X + W - 1, Y, 1, H, o[2][0], o[2][1], o[2][2], 255);
        R(X, Y, 2, 1, o[1][0], o[1][1], o[1][2], 255);
    }
}

static float shineNow(void) {
    int s = -1;
    if (t >= T_SHINE && t < T_SHINE + SHINE_LEN && phase == PH_INTRO) s = t - T_SHINE;
    else if (phase != PH_INTRO && idleT % 300 >= 150 && idleT % 300 < 150 + SHINE_LEN) s = idleT % 300 - 150;
    if (s < 0) return -1000;
    return -120 + s * (480.0f / SHINE_LEN);
}

static void drawPlank(float x, float y) {
    R(x - 1, y + 2, PLANK_W + 2, PLANK_H + 1, SHADOW, 200);
    R(x - 1, y - 1, PLANK_W + 2, PLANK_H + 2, OUTLINE, 255);
    R(x, y, PLANK_W, PLANK_H, 150, 95, 55, 255);
    R(x, y, PLANK_W, 2, 186, 128, 76, 255);
    R(x, y + PLANK_H - 2, PLANK_W, 2, 110, 70, 40, 255);
    R(x + 10, y + 6, 30, 1, 128, 80, 46, 255);           // grain
    R(x + 70, y + 13, 40, 1, 128, 80, 46, 255);
    R(x + 3, y + 3, 2, 2, 60, 50, 50, 255);              // nails
    R(x + PLANK_W - 5, y + 3, 2, 2, 60, 50, 50, 255);
    const char* s = "3DS EDITION";
    float w = fontWidth(s, 0.5f);
    fontDraw(s, x + (PLANK_W - w) / 2, y + 2, 0.5f, C2D_Color32(255, 240, 200, 255));
}

static void drawLogo(float ox, float oy) {
    float sh = shineNow();
    for (int i = 0; i < numLetters; i++) {
        const Letter* L = &letters[i];
        float y = L->y;
        if (phase == PH_INTRO) {
            int land = letterLand(i);
            int fall = L->line == 0 ? LETTER_FALL : HAVEN_FALL;
            int start = land - fall;
            if (t < start) continue;
            if (t < land) {
                float u = (float)(t - start) / fall;
                y = -60 + (L->y + 60) * u * u;
            } else {
                int d = t - land;
                y = L->y - (L->line == 0 ? 7.0f : 4.0f) * expf(-d * 0.18f) * fabsf(sinf(d * 0.42f));
            }
        } else {
            // idle: the letters ripple gently
            y += 1.6f * sinf(idleT * 0.05f - i * 0.55f);
        }
        drawLetter(L, L->x + ox, y + oy, sh);
    }
    // the edition plank hangs under HAVEN on two ropes
    float py = PLANK_Y;
    if (phase == PH_INTRO) {
        if (t < T_PLANK) return;
        if (t < T_PLANK + PLANK_FALL) { float u = (float)(t - T_PLANK) / PLANK_FALL; py = -30 + (PLANK_Y + 30) * u * u; }
        else { int d = t - T_PLANK - PLANK_FALL; py = PLANK_Y - 5.0f * expf(-d * 0.2f) * fabsf(sinf(d * 0.5f)); }
    } else py += 1.6f * sinf(idleT * 0.05f - 6 * 0.55f);
    float px = 200 - PLANK_W / 2 + ox;
    py += oy;
    float ropeTop = LINE2_Y + 7 * LOGO_SCALE + oy;
    if (py > ropeTop) {
        R(px + 16, ropeTop, 2, py - ropeTop, 120, 90, 60, 255);
        R(px + PLANK_W - 18, ropeTop, 2, py - ropeTop, 120, 90, 60, 255);
    }
    drawPlank(px, py);
}

// Glitter that twinkles on the gold now and then
static void drawLogoSparkles(void) {
    if (phase == PH_INTRO && t < T_SHINE) return;
    int f = phase == PH_INTRO ? t : idleT + 1000;
    for (int k = 0; k < 4; k++) {
        int cyc = (f + k * 23) / 46;
        int ph = (f + k * 23) % 46;
        unsigned h = hash2(cyc, k, 5);
        const Letter* L = &letters[h % numLetters];
        int cell = (h >> 4) % (L->cols * 7);
        if (!cellOn(L, cell % L->cols, cell / L->cols)) continue;
        float x = L->x + (cell % L->cols) * L->scale + L->scale / 2;
        float y = L->y + (cell / L->cols) * L->scale + 1;
        int a = ph < 23 ? ph * 11 : (46 - ph) * 11;
        sparkle(x, y, a, ph > 10 && ph < 36 ? 3 : 2);
    }
}

// ===================================================================
//  Top screen
// ===================================================================
void titleDrawTop(void) {
    int frame = phase == PH_INTRO ? t : T_DONE + idleT;
    float ox = shakeX(), oy = shakeY();

    if (phase == PH_INTRO && t < T_SHATTER) {
        R(0, 0, 400, 240, 0, 0, 0, 255);
        drawWall(ox, oy);
        drawParts(false, ox, oy);
        if (t < T_FADEIN) R(0, 0, 400, 240, 0, 0, 0, 255 * (T_FADEIN - t) / T_FADEIN);
        return;
    }

    scenerySetWorld(info.world);
    drawOutsideBack(frame + 4000);
    // the miner strolls along the ground under the logo
    float mx = fmodf(frame * 0.35f, 460.0f) - 30;
    drawPlayerSprite(mx, 190, frame);
    drawOutsideParticles(frame + 4000);
    R(0, 0, 400, 16, 0, 0, 0, 40);                 // a touch darker at the very top
    drawChunks(false);
    drawLogo(ox, oy);
    drawLogoSparkles();
    drawParts(false, 0, 0);

    if (phase == PH_INTRO && t < T_SHATTER + 14)    // white flash as the wall bursts
        R(0, 0, 400, 240, 255, 250, 230, 255 * (T_SHATTER + 14 - t) / 14);
    if (phase == PH_LEAVE && leaveT > 12)
        R(0, 0, 400, 240, 0, 0, 0, 255 * (leaveT - 12) / (LEAVE_LEN - 12));
    if (phase == PH_DONE) R(0, 0, 400, 240, 0, 0, 0, 255);
}

// ===================================================================
//  Bottom screen: the miner's cave chamber
// ===================================================================
static void drawChamber(int light, int frame) {
    // rock wall, banded darker toward the floor
    for (int row = 0; row < 12; row++)
        for (int col = 0; col < 11; col++) {
            float x = col * 32 - (row % 2 ? 16 : 0), y = row * 20;
            int l = light * (256 - row * 9) / 256;
            rockTile(x, y, 32, 20, hash2(col, row, 21) % 3, l);
        }
    // five world ores set into the walls
    static const int ox[5] = { 44, 262, 86, 214, 248 }, oy[5] = { 118, 122, 166, 150, 176 };
    for (int w = 0; w < 5; w++) {
        oreBlock(ox[w], oy[w], w, 18, w);
        int ph = (frame + w * 37) % 120;
        if (ph < 24 && light > 120) sparkle(ox[w] + 4 + (w * 5) % 9, oy[w] + 3 + (w * 3) % 7, (24 - ph) * 10, 2);
    }
    // wooden supports: two posts and a beam
    int lw = light;
    R(14, 30, 14, 172, 110 * lw / 256, 70 * lw / 256, 40 * lw / 256, 255);
    R(16, 30, 4, 172, 150 * lw / 256, 95 * lw / 256, 55 * lw / 256, 255);
    R(292, 30, 14, 172, 110 * lw / 256, 70 * lw / 256, 40 * lw / 256, 255);
    R(294, 30, 4, 172, 150 * lw / 256, 95 * lw / 256, 55 * lw / 256, 255);
    R(0, 22, 320, 12, 110 * lw / 256, 70 * lw / 256, 40 * lw / 256, 255);
    R(0, 22, 320, 3, 186 * lw / 256, 128 * lw / 256, 76 * lw / 256, 255);
    R(0, 33, 320, 2, 50, 32, 20, 255);
    // lantern hanging from the beam
    float sw = 1.5f * sinf(frame * 0.04f);
    R(60 + sw * 0.5f, 35, 1, 12, 60, 60, 66, 255);
    R(55 + sw, 47, 11, 13, 70, 70, 80, 255);
    R(57 + sw, 49, 7, 9, 255, 220, 130, 255);
    R(59 + sw, 51, 3, 4, 255, 250, 210, 255);
    int flick = 14 + (int)(3 * sinf(frame * 0.3f) + 3 * sinf(frame * 0.71f));
    glow(60 + sw, 54, 64, 255, 180, 90, flick);
    // ground
    R(0, 198, 320, 42, 66 * light / 256, 50 * light / 256, 44 * light / 256, 255);
    R(0, 198, 320, 2, 98 * light / 256, 76 * light / 256, 60 * light / 256, 255);
    for (int k = 0; k < 14; k++) {
        unsigned h = hash2(k, 4, 9);
        R(h % 320, 204 + (h >> 4) % 30, 3 + h % 4, 2, 50 * light / 256, 38 * light / 256, 34 * light / 256, 255);
    }
    // mine cart rails along the floor
    R(0, 214, 320, 2, 120 * light / 256, 124 * light / 256, 136 * light / 256, 255);
    for (int x = 4; x < 320; x += 18) R(x, 216, 10, 3, 90 * light / 256, 60 * light / 256, 36 * light / 256, 255);
}

static void drawButton(float cx, float cy, int pulse, bool flash) {
    const char* s = "Press A / START";
    float w = 200, h = 30, x = cx - w / 2, y = cy - h / 2;
    R(x - 1, y + 3, w + 2, h, SHADOW, 180);
    R(x - 2, y - 2, w + 4, h + 4, OUTLINE, 255);
    R(x, y, w, h, 150, 95, 55, 255);
    R(x, y, w, 3, 186, 128, 76, 255);
    R(x, y + h - 3, w, 3, 110, 70, 40, 255);
    R(x + 2, y + 2, 4, 4, GOLD_DK, 255);                          // brass corners
    R(x + w - 6, y + 2, 4, 4, GOLD_DK, 255);
    R(x + 2, y + h - 6, 4, 4, GOLD_DK, 255);
    R(x + w - 6, y + h - 6, 4, 4, GOLD_DK, 255);
    int g = 200 + pulse / 5;
    u32 col = flash ? C2D_Color32(255, 255, 255, 255) : C2D_Color32(255, g, 120 + pulse / 3, 255);
    float tw = fontWidth(s, 0.62f);
    fontDraw(s, cx - tw / 2, y + 5, 0.62f, col);
    // little arrows that nudge toward the text
    float nudge = 2.0f * sinf(idleT * 0.12f);
    for (int k = 0; k < 4; k++) {
        R(x - 14 + nudge + k, cy - 4 + k, 1, 8 - 2 * k, GOLD_HI, 255);
        R(x + w + 13 - nudge - k, cy - 4 + k, 1, 8 - 2 * k, GOLD_HI, 255);
    }
    if (flash) R(x, y, w, h, 255, 255, 240, 110);
}

void titleDrawBottom(void) {
    int frame = phase == PH_INTRO ? t : T_DONE + idleT;
    // light: dim lantern light during the intro, daylight floods in when the wall breaks
    int light = 120;
    if (phase != PH_INTRO) light = 230;
    else if (t >= T_SHATTER) light = 120 + (t - T_SHATTER) * 3 > 230 ? 230 : 120 + (t - T_SHATTER) * 3;
    float ox = 0, oy = 0;
    if (shakeT > 0) { ox = shakeX() * 0.6f; oy = shakeY() * 0.6f; }

    R(0, 0, 320, 240, 0, 0, 0, 255);
    drawChamber(light, frame);

    // daylight shaft from the broken ceiling
    if (phase != PH_INTRO || t >= T_SHATTER) {
        float a = phase == PH_INTRO ? (t - T_SHATTER) / 30.0f : 1.0f;
        if (a > 1) a = 1;
        float day = sceneryDaylight();
        int sr = 255, sg = (int)(220 + 25 * day), sb = (int)(150 + 90 * day);
        for (int k = 0; k < 10; k++) {
            float y = k * 20, w = 90 + k * 9;
            R(160 - w / 2, y, w, 20, sr, sg, sb, (int)((22 - k) * a));
        }
    }

    // the miner: pickaxe raised, swings at each strike
    bool swing = phase == PH_INTRO && ((t >= T_HIT1 - 4 && t < T_HIT1 + 6) || (t >= T_HIT2 - 4 && t < T_HIT2 + 6) ||
                                       (t >= T_HIT3 - 4 && t < T_HIT3 + 6));
    if (phase == PH_LEAVE) swing = (leaveT / 6) % 2 == 0;
    int pose = swing ? 190 : (phase == PH_INTRO ? 0 : frame);    // drawMinerPreview: 0 = raised, 190 = swung
    drawMinerPreview(160 + ox, 198 + oy, 3, pose, info.look[0], info.look[1], info.look[2], info.look[3]);

    drawChunks(true);
    drawParts(true, ox, oy);

    if (phase == PH_INTRO) {
        if (t < T_FADEIN) R(0, 0, 320, 240, 0, 0, 0, 255 * (T_FADEIN - t) / T_FADEIN);
        if (t >= T_SHATTER && t < T_SHATTER + 10) R(0, 0, 320, 240, 255, 250, 230, 160 * (T_SHATTER + 10 - t) / 10);
        return;
    }

    // title UI
    int pulse = (int)(127 + 127 * sinf(idleT * 0.09f));
    bool flash = phase == PH_LEAVE && (leaveT / 3) % 2 == 0 && leaveT < 14;
    float bob = phase == PH_IDLE ? 1.5f * sinf(idleT * 0.09f) : 0;
    if (phase != PH_IDLE || idleT > 6 || (idleT / 3) % 2) drawButton(160, 66 + bob, pulse, flash);
    if (info.line[0]) {
        float w = fontWidth(info.line, 0.42f);
        R(160 - w / 2 - 6, 92, w + 12, 16, 0, 0, 0, 120);
        fontDraw(info.line, 160 - w / 2, 93, 0.42f, C2D_Color32(255, 240, 200, 255));
    }
    if (info.version) {
        float w = fontWidth(info.version, 0.36f);
        fontDraw(info.version, 314 - w, 226, 0.36f, C2D_Color32(220, 210, 190, 255));
    }

    if (phase == PH_LEAVE && leaveT > 12)
        R(0, 0, 320, 240, 0, 0, 0, 255 * (leaveT - 12) / (LEAVE_LEN - 12));
}

void titleDrawFadeIn(int w) {
    if (phase != PH_DONE || fadeIn <= 0) return;
    R(0, 0, w, 240, 0, 0, 0, 255 * fadeIn / FADEIN_LEN);
    if (w == 400) fadeIn--;        // the top screen is drawn first each frame: count once
}
