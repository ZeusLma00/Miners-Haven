// Miner's Haven 3D - title screen with an animated intro (see title.h).
//
// Intro timeline (frames at 60 fps, about 4.3 s, any button skips):
//   0-24     fade in on a rock wall lit by a lantern
//   30/62/94 three pickaxe strikes: sparks, shake, cracks that leak light
//   122      the wall shatters: the middle bursts out toward you (the chunks
//            grow as they come closer and fly past), the rest rains into the
//            cave below, revealing your world's sky
//   142-190  the letters of MINER'S drop in one by one (a clink each), flat
//            like the 2D game's logo
//   196-206  HAVEN slams down (boom + shimmer chord), dust bursts out
//   212-226  a crystal "3D" flies out of the screen next to HAVEN; when it
//            lands every letter pops out into a solid extruded block
//   238      a shine sweeps across the gold
//   236      the title song starts; at 256 the prompt appears
//
// With the 3D slider up the top screen is drawn once per eye
// (titleDrawTopEye): the world sits on the screen, the gold logo floats a
// little in front of it and the crystal 3D further out.
#include "title.h"
#include "sound.h"
#include "ui.h"
#include <math.h>
#include <string.h>
#include <stdio.h>
#include "font.h"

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
#define T_3D        212      // the crystal 3D starts flying out of the screen
#define FLY_3D       14
#define T_EXTRUDE   (T_3D + FLY_3D)   // it lands: the letters pop out into solid blocks
#define EXTRUDE_LEN   8
#define T_SHINE     238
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

// ---- stereo 3D (titleDrawTopEye): each layer is shifted sideways per eye ----
static float curEye;                  // -slider (left eye) .. +slider (right eye), 0 = flat
static void viewShift(float dx) { C2D_ViewReset(); if (dx != 0.0f) C2D_ViewTranslate(dx, 0.0f); }
// depth = pixels of shift at full slider: < 0 floats out of the screen, 0 = on it
static void layer(float depth) { viewShift(floorf(curEye * depth + 0.5f)); }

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
//  runs of cells. For Miner's Haven 3D they are extruded: every run is
//  pushed back a few pixels (down and to the right) into a solid block.
// ===================================================================
static const char* glyphRows(char c) {
    switch (c) {   // 7 rows of 5 (apostrophe: 1 column, D: 6 so the big "3D" can't read as "30")
    case 'M': return "10001" "11011" "11111" "10101" "10001" "10001" "10001";
    case 'I': return "11111" "00100" "00100" "00100" "00100" "00100" "11111";
    case 'N': return "10001" "11001" "10101" "10011" "10001" "10001" "10001";
    case 'E': return "11111" "10000" "10000" "11110" "10000" "10000" "11111";
    case 'R': return "11110" "10001" "10001" "11110" "10100" "10010" "10001";
    case 'S': return "01111" "10000" "10000" "01110" "00001" "00001" "11110";
    case 'H': return "10001" "10001" "10001" "11111" "10001" "10001" "10001";
    case 'A': return "01110" "10001" "10001" "11111" "10001" "10001" "10001";
    case 'V': return "10001" "10001" "10001" "10001" "10001" "01010" "00100";
    case '3': return "11110" "00001" "00001" "01110" "00001" "00001" "11110";
    case 'D': return "111100" "100010" "100001" "100001" "100001" "100010" "111100";
    case '\'': return "1" "1" "0" "0" "0" "0" "0";
    default:  return "00000" "00000" "00000" "00000" "00000" "00000" "00000";
    }
}
static int glyphCols(char c) { return c == '\'' ? 1 : c == 'D' ? 6 : 5; }

typedef struct {
    char c;
    int  cols, scale;
    float x, y;           // final top-left
    int  line;            // 0 = MINER'S, 1 = HAVEN, 2 = the crystal 3D
} Letter;

#define LOGO_SCALE      6
#define BIG3D_SCALE     7
#define LINE1_Y        14
#define LINE2_Y        68
#define LINE2_GAP      16     // HAVEN .. 3D
#define GOLD_DEPTH      4     // how far the gold letters are extruded (pixels)
#define CRYSTAL_DEPTH   6
static Letter letters[16];
static int    numLetters, numLine1, numLine2;

// gold (same as logo_art.py) and crystal ramps: face top..bottom, then the extruded sides near..far
static const unsigned char GOLD_RAMP[5][3]    = { { GOLD_HI }, { GOLD }, { GOLD }, { GOLD_MID }, { GOLD_DK } };
static const unsigned char GOLD_SIDE[3][3]    = { { 196, 124, 30 }, { 160, 96, 26 }, { 126, 72, 22 } };
static const unsigned char CRYSTAL_RAMP[5][3] = { { 236, 252, 255 }, { 150, 230, 255 }, { 96, 200, 250 }, { 64, 160, 236 }, { 44, 116, 206 } };
static const unsigned char CRYSTAL_SIDE[3][3] = { { 30, 84, 168 }, { 24, 64, 140 }, { 18, 48, 112 } };

static int lineWidth(const char* s, int scale) {
    int gap = scale / 2 + 1, w = 0;
    for (const char* p = s; *p; p++) w += glyphCols(*p) * scale + (p[1] ? gap : 0);
    return w;
}
static void placeLine(const char* s, int line, float x, float y, int scale) {
    int gap = scale / 2 + 1;
    for (const char* p = s; *p; p++) {
        Letter* L = &letters[numLetters++];
        L->c = *p;
        L->cols = glyphCols(*p);
        L->scale = scale;
        L->x = x; L->y = y; L->line = line;
        x += L->cols * scale + gap;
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

// One letter with its top-left at (ox, oy), cells s pixels wide (s = scale, or
// bigger/smaller while the 3D zooms in), pushed back depth pixels.
static void drawLetter(const Letter* L, float ox, float oy, float s, int depth, float shineX) {
    bool cr = L->line == 2;
    const unsigned char (*ramp)[3] = cr ? CRYSTAL_RAMP : GOLD_RAMP;
    const unsigned char (*side)[3] = cr ? CRYSTAL_SIDE : GOLD_SIDE;
    float X = floorf(ox + 0.5f), Y = floorf(oy + 0.5f), H = floorf(7 * s + 0.5f);
    if (depth < 0) depth = 0;
#define LCX(i) (X + floorf((i) * s + 0.5f))
#define LCY(j) (Y + floorf((j) * s + 0.5f))
    for (int pass = 0; pass < 4; pass++) {
        for (int j = 0; j < 7; j++) {
            float y0 = LCY(j), y1 = LCY(j + 1), h = y1 - y0;
            if (h <= 0) continue;
            for (int i = 0; i < L->cols; ) {
                if (!cellOn(L, i, j)) { i++; continue; }
                int a = i;
                while (i < L->cols && cellOn(L, i, j)) i++;
                float x0 = LCX(a), w = LCX(i) - x0;
                if (w <= 0) continue;
                if (pass == 0) R(x0 - 1 + depth + 1, y0 + 1 + depth + 1, w + 2, h + 2, SHADOW, 255);   // drop shadow
                else if (pass == 1) {                                                              // outline round the whole block
                    for (int k = 0; k <= depth; k++) R(x0 - 1 + k, y0 - 1 + k, w + 2, h + 2, OUTLINE, 255);
                } else if (pass == 2) {                                                            // the sides, darker further back
                    for (int k = depth; k >= 1; k--) {
                        const unsigned char* c = side[(k - 1) * 3 / depth];
                        R(x0 + k, y0 + k, w, h, c[0], c[1], c[2], 255);
                    }
                } else {
                    // face: gradient top to bottom over the whole letter height
                    for (float yy = y0; yy < y1; ) {
                        int k = (int)((yy - Y) * 5 / H); if (k > 4) k = 4; if (k < 0) k = 0;
                        float e = yy + 1;
                        while (e < y1 && (int)((e - Y) * 5 / H) == k) e++;
                        R(x0, yy, w, e - yy, ramp[k][0], ramp[k][1], ramp[k][2], 255);
                        yy = e;
                    }
                    if (shineX > -500) shineOver(x0, x0 + w, y0, h, shineX);
                }
            }
        }
    }
    // stroke edges: top catches the light, bottom is darker
    for (int j = 0; j < 7; j++)
        for (int i = 0; i < L->cols; i++) {
            if (!cellOn(L, i, j)) continue;
            float x0 = LCX(i), w = LCX(i + 1) - x0;
            if (!cellOn(L, i, j - 1)) R(x0, LCY(j), w, 1, ramp[0][0], ramp[0][1], ramp[0][2], 255);
            if (!cellOn(L, i, j + 1)) R(x0, LCY(j + 1) - 1, w, 1, ramp[4][0], ramp[4][1], ramp[4][2], 255);
        }
#undef LCX
#undef LCY
}

// ===================================================================
//  State
// ===================================================================
enum { PH_INTRO, PH_IDLE, PH_LEAVE, PH_DONE, PH_SLOTS, PH_MENU, PH_COOP };
static bool menuOn;                 // title menu block (end of file): set by titleEnableMenu()
static int  menuSel, menuT, menuPick = TM_NONE;
static int  menuCol = TM_COOP;      // Co-op or Settings: where Down from Play goes back to
static bool inputEaten;             // the menu used this frame's buttons: the slot picker skips them
static TitleInfo info;

// save slot picker (see title.h)
// Rows: 0 = "New Game", then one per save (slots[row - 1]), most recent first.
enum { SS_PICK, SS_DELETE_ASK, SS_COPY_ASK };
static TitleSlot slots[TITLE_MAX_SLOTS];
static int  nSlots, slotSel, slotMode, chosenSlot = -1, chosenCoop = -1, scrollTop;
static bool slotsOn;          // titleSetSlots() was called: Play opens the picker
static bool pickerCoop;       // the picker shows the co-op list
static int  pendAct, pendA, pendB;
static int  slotT;            // frames since the picker opened (cards slide in)
static int  skyWorld = -1, skyFade;   // top screen: world being shown, and a quick dip to black on change
static int  msgT;             // "Deleted!" / "Copied!" note under the cards
static char msg[40];
static bool msgBad;          // it didn't work: a red cross instead of a green check
static int  phase, t, idleT, leaveT, fadeIn;
static int  shakeT;
static float shakeAmp;

// sparks, dust, glitter (top or bottom screen)
typedef struct { float x, y, vx, vy, g; int life, max; unsigned char r, gg, b, size, bottom; } Part;
#define MAX_PARTS 200
static Part parts[MAX_PARTS];

// rock wall chunks after the shatter (top-screen coordinates; they fall on into the cave below)
typedef struct { float x, y, vx, vy, s, ds; unsigned char w, h, shade; bool on, fly; } Chunk;   // fly: comes at you, s = size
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
    placeLine("MINER'S", 0, 200 - lineWidth("MINER'S", LOGO_SCALE) / 2 - GOLD_DEPTH / 2, LINE1_Y, LOGO_SCALE);
    numLine1 = numLetters;
    int wh = lineWidth("HAVEN", LOGO_SCALE), w3 = lineWidth("3D", BIG3D_SCALE);
    float x2 = 200 - (wh + LINE2_GAP + w3) / 2 - CRYSTAL_DEPTH / 2;
    placeLine("HAVEN", 1, x2, LINE2_Y, LOGO_SCALE);
    numLine2 = numLetters;
    placeLine("3D", 2, x2 + wh + LINE2_GAP, LINE2_Y + 7 * LOGO_SCALE - 7 * BIG3D_SCALE, BIG3D_SCALE);
    buildCracks();
    memset(parts, 0, sizeof parts);
    memset(chunks, 0, sizeof chunks);
    phase = PH_INTRO;
    t = idleT = leaveT = fadeIn = shakeT = 0;
    nSlots = 0;
    slotsOn = false;
    pickerCoop = false;
    chosenSlot = chosenCoop = -1;
    slotSel = scrollTop = 0;
    pendAct = TSA_NONE;
    slotMode = SS_PICK;
    skyWorld = info.world;
    skyFade = msgT = 0;
}

int  titleWorld(void) { return skyWorld >= 0 && skyWorld <= 4 ? skyWorld : info.world; }
bool titleActive(void) { return phase != PH_DONE; }
bool titleIntroDone(void) { return phase != PH_INTRO; }

int titleMusic(void) {
    if (phase == PH_IDLE || phase == PH_SLOTS || phase == PH_MENU || phase == PH_COOP) return MUS_TITLE;
    if (phase == PH_INTRO && t >= T_MUSIC) return MUS_TITLE;
    return MUS_NONE;
}

// When each letter lands (frame of the intro)
static int letterLand(int i) {
    if (i < numLine1) return T_LETTERS + i * LETTER_GAP + LETTER_FALL;
    if (i < numLine2) return T_HAVEN + HAVEN_FALL;
    return T_EXTRUDE;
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
            // the middle of the wall bursts out toward you (growing as it comes closer),
            // the rest tumbles down into the cave
            c->s = 1.0f;
            c->fly = d < 170 && hash2(col, row, 5) % 4 != 0;
            c->ds = c->fly ? 0.02f + frand(&rng) * 0.04f + 0.03f * expf(-d / 80.0f) : 0.0f;
            if (c->fly) { c->vx *= 0.3f; c->vy *= 0.15f; }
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
            if (t == T_3D && play) play(SFX_INTRO_3D);
            if (t == T_EXTRUDE && numLetters > numLine2) {   // the 3D lands: crystal shards, a big shake
                shake(5.0f, 16);
                const Letter* L = &letters[numLine2];
                float cx = L->x + lineWidth("3D", BIG3D_SCALE) * 0.5f, cy = L->y + 3.5f * BIG3D_SCALE;
                for (int k = 0; k < 40; k++) {
                    float a = frand(&rng) * 6.2832f, sp = 1.5f + frand(&rng) * 4.0f;
                    int c = k % 3;
                    spawn(cx + cosf(a) * 22, cy + sinf(a) * 16, cosf(a) * sp, sinf(a) * sp - 1.2f, 0.12f, 22 + (int)(frand(&rng) * 22),
                          c == 0 ? 236 : c == 1 ? 150 : 96, c == 0 ? 252 : c == 1 ? 230 : 200, 255, k % 4 == 0 ? 3 : 2, false);
                }
            }
            for (int i = 0; i < numLetters; i++) {
                if (t != letterLand(i)) continue;
                const Letter* L = &letters[i];
                if (L->line == 2) continue;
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
        if (confirm && menuOn) {              // Play / Co-op / Settings / Quit (title menu block)
            phase = PH_MENU;
            menuSel = 0;
            menuT = 0;
            if (play) play(SFX_TAB);
        } else if (confirm && slotsOn) {      // pick a save first (titleSlotInput)
            phase = PH_SLOTS;
            slotMode = SS_PICK;
            slotT = 0;
            if (play) play(SFX_TAB);
        } else if (confirm) {
            phase = PH_LEAVE;
            leaveT = 0;
            if (play) play(SFX_TITLE_START);
            for (int k = 0; k < 24; k++) {
                float a = frand(&rng) * 6.2832f, s = 1.0f + frand(&rng) * 2.5f;
                spawn(160 + cosf(a) * 60, 74 + sinf(a) * 10, cosf(a) * s, sinf(a) * s, 0.05f, 30,
                      255, 236, 140, 2, true);
            }
        }
    } else if (phase == PH_MENU || phase == PH_COOP) {
        idleT++;
        menuT++;
    } else if (phase == PH_SLOTS) {
        idleT++;
        slotT++;
        if (msgT > 0) msgT--;
    } else if (phase == PH_LEAVE) {
        idleT++;
        if (msgT > 0) msgT--;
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
    if (skyFade > 0) skyFade--;
    for (unsigned i = 0; i < sizeof chunks / sizeof chunks[0]; i++) {
        Chunk* c = &chunks[i];
        if (!c->on) continue;
        if (c->fly) {                               // coming at you: grows faster and faster, then it's past
            c->s += c->ds; c->ds *= 1.07f;
            c->x += c->vx; c->y += c->vy; c->vy += 0.05f;
            float sx = IMPACT_X + (c->x + c->w * 0.5f - IMPACT_X) * c->s, sy = IMPACT_Y + (c->y + c->h * 0.5f - IMPACT_Y) * c->s;
            float hw = c->w * c->s * 0.5f, hh = c->h * c->s * 0.5f;
            if (c->s > 7 || sx - hw > 420 || sx + hw < -20 || sy - hh > 260 || sy + hh < -20) c->on = false;
            continue;
        }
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
    // pass 0: chunks falling into the cave; passes 1-4: the ones flying at you, farthest first
    for (int pass = 0; pass < 5; pass++) {
        if (pass > 0 && bottom) break;
        for (unsigned i = 0; i < sizeof chunks / sizeof chunks[0]; i++) {
            const Chunk* c = &chunks[i];
            if (!c->on) continue;
            if (pass == 0) {
                if (c->fly) continue;
                float x = c->x, y = c->y;
                if (bottom) { x -= 40; y -= 250; if (y < -20 || y > 240) continue; }
                else if (y > 240) continue;
                rockTile(x, y, c->w, c->h, c->shade, 190);
                continue;
            }
            if (!c->fly) continue;
            int bin = c->s < 1.6f ? 1 : c->s < 2.4f ? 2 : c->s < 3.6f ? 3 : 4;
            if (bin != pass) continue;
            float w = c->w * c->s, h = c->h * c->s;
            float cx = IMPACT_X + (c->x + c->w * 0.5f - IMPACT_X) * c->s;
            float cy = IMPACT_Y + (c->y + c->h * 0.5f - IMPACT_Y) * c->s;
            int light = 190 + (int)((c->s - 1.0f) * 16);
            if (light > 250) light = 250;
            layer(-(c->s - 1.0f) * 2.5f);           // stereo: it really comes out of the screen
            rockTile(floorf(cx - w / 2), floorf(cy - h / 2), floorf(w), floorf(h), c->shade, light);
        }
    }
    if (!bottom) layer(0);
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

// 0 = flat letters (the 2D logo) .. 1 = solid 3D blocks. Pops out a bit past full when the 3D lands.
static float extrudeK(void) {
    if (phase != PH_INTRO) return 1.0f;
    if (t < T_EXTRUDE) return 0.0f;
    float u = (t - T_EXTRUDE) / (float)EXTRUDE_LEN;
    if (u >= 1.0f) return 1.0f;
    return u + 0.4f * sinf(u * 3.14159f);
}

static void drawLogo(float ox, float oy) {
    float sh = shineNow(), ek = extrudeK();
    // the crystal 3D: its two letters zoom about their shared middle
    float pcx = 0, pcy = 0;
    if (numLetters > numLine2) {
        pcx = letters[numLine2].x + lineWidth("3D", BIG3D_SCALE) * 0.5f;
        pcy = letters[numLine2].y + 3.5f * BIG3D_SCALE;
        if (phase != PH_INTRO || t >= T_EXTRUDE) {                 // cyan glow behind it once it's landed
            int a = 12 + (int)(4 * sinf(idleT * 0.06f));
            if (phase == PH_INTRO) a += (int)(46 * expf(-(t - T_EXTRUDE) * 0.12f));
            layer(-2.0f);
            glow(pcx + ox, pcy + oy, 64, 120, 210, 255, a);
        }
    }
    for (int i = 0; i < numLetters; i++) {
        const Letter* L = &letters[i];
        float x = L->x, y = L->y, sc = (float)L->scale;
        int depth = (int)((L->line == 2 ? CRYSTAL_DEPTH : GOLD_DEPTH) * ek + 0.5f);
        float pop = L->line == 2 ? -7.0f : -3.0f;                  // stereo: how far it floats out of the screen
        if (L->line == 2) {
            float z = 1.0f, by = 0.0f;
            if (phase == PH_INTRO) {
                if (t < T_3D) continue;
                if (t < T_EXTRUDE) { float u = (float)(t - T_3D) / FLY_3D; z = 0.08f + 1.27f * u * u; }   // out of the screen at you
                else { int d = t - T_EXTRUDE; z = 1.0f + 0.35f * expf(-d * 0.22f) * cosf(d * 0.55f); }   // overshoots, settles
                depth = (int)(CRYSTAL_DEPTH * (z < 1.5f ? z : 1.5f) + 0.5f);                            // solid all the way in
                pop *= z;
            } else {
                by = 1.4f * sinf(idleT * 0.04f + 1.0f);                   // floats gently...
                pop += 1.5f * sinf(idleT * 0.03f);                          // ...and breathes in and out of the screen
            }
            x = pcx + (L->x - pcx) * z; y = pcy + (L->y - pcy) * z + by; sc = L->scale * z;
        } else if (phase == PH_INTRO) {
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
        layer(pop);
        drawLetter(L, x + ox, y + oy, sc, depth, sh);
    }
    layer(0);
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
        layer(L->line == 2 ? -7.0f : -3.0f);
        sparkle(x, y, a, ph > 10 && ph < 36 ? 3 : 2);
    }
    layer(0);
}

// ===================================================================
//  Top screen
// ===================================================================
void titleDrawTop(void) { titleDrawTopEye(0.0f); }

void titleDrawTopEye(float eye) {
    int frame = phase == PH_INTRO ? t : T_DONE + idleT;
    float ox = shakeX(), oy = shakeY();
    curEye = eye;
    layer(0);

    if (phase == PH_INTRO && t < T_SHATTER) {
        R(0, 0, 400, 240, 0, 0, 0, 255);
        drawWall(ox, oy);
        layer(-2.0f);                               // sparks jump out of the rock at you
        drawParts(false, ox, oy);
        layer(0);
        if (t < T_FADEIN) R(0, 0, 400, 240, 0, 0, 0, 255 * (T_FADEIN - t) / T_FADEIN);
        return;
    }

    int world = info.world;
    const int* look = info.look;
    if (slotsOn && slotSel > 0 && slotSel <= nSlots && (phase == PH_SLOTS || phase == PH_LEAVE)) {
        const TitleSlot* k = &slots[slotSel - 1];
        if (k->used && !k->damaged) { world = k->world; look = k->look; }
    }
    if (world != skyWorld) { skyWorld = world; skyFade = 10; }
    scenerySetLook(look[0], look[1], look[2]);
    scenerySetWorld(world);
    drawOutsideBack(frame + 4000);
    // the miner strolls along the ground under the logo
    float mx = fmodf(frame * 0.35f, 460.0f) - 30;
    drawPlayerSprite(mx, 190, frame);
    drawOutsideParticles(frame + 4000);
    R(0, 0, 400, 16, 0, 0, 0, 40);                 // a touch darker at the very top
    drawChunks(false);
    drawLogo(ox, oy);
    drawLogoSparkles();
    layer(-3.0f);
    drawParts(false, 0, 0);
    layer(0);

    if (phase == PH_INTRO && t < T_SHATTER + 14)    // white flash as the wall bursts
        R(0, 0, 400, 240, 255, 250, 230, 255 * (T_SHATTER + 14 - t) / 14);
    if (skyFade > 0) R(0, 0, 400, 240, 0, 0, 0, 22 * skyFade);   // quick dip as the world changes (counts down in titleUpdate)
    if (phase == PH_LEAVE && leaveT > 12)
        R(0, 0, 400, 240, 0, 0, 0, 255 * (leaveT - 12) / (LEAVE_LEN - 12));
    if (phase == PH_DONE) R(0, 0, 400, 240, 0, 0, 0, 255);
}

// ===================================================================
//  Bottom screen: the miner's cave chamber
// ===================================================================
#define GROUND 204                // where the rails run
static void minecart(float x, float y, int world) {       // on the rails, heaped with that world's ore
    const unsigned char (*o)[3] = WORLD_ORE[world];
    for (int k = 0; k < 9; k++) {
        unsigned h = hash2(k, world, 77);
        float bx = x + 4 + k * 4, by = y - 5 - (k > 1 && k < 7 ? 4 : 0) - h % 3;
        R(bx - 1, by - 1, 9, 9, OUTLINE, 255);
        R(bx, by, 7, 7, o[0][0], o[0][1], o[0][2], 255);
        R(bx, by, 7, 2, o[1][0], o[1][1], o[1][2], 255);
        R(bx + 4, by + 3, 3, 4, o[2][0], o[2][1], o[2][2], 255);
    }
    R(x - 1, y - 1, 48, 5, OUTLINE, 255);
    R(x, y, 46, 3, 150, 156, 172, 255); R(x, y, 46, 1, 214, 220, 232, 255);
    for (int k = 0; k < 16; k++) {                         // the tub narrows toward the wheels
        float in = 1 + k / 4;
        R(x + in, y + 3 + k, 46 - in * 2, 1, OUTLINE, 255);
        R(x + in + 1, y + 3 + k, 44 - in * 2, 1, k == 15 ? 62 : 104 - k * 2, k == 15 ? 40 : 68 - k, k == 15 ? 26 : 42 - k, 255);
    }
    for (int k = 0; k < 3; k++) { R(x + 9 + k * 13, y + 3, 3, 15, 84, 88, 104, 255); R(x + 9 + k * 13, y + 3, 1, 15, 140, 146, 162, 255); }
    for (int k = 0; k < 2; k++) {
        float wx = x + 8 + k * 22;
        R(wx, y + 17, 9, 9, OUTLINE, 255); R(wx + 1, y + 18, 7, 7, 92, 96, 112, 255); R(wx + 1, y + 18, 7, 2, 150, 156, 172, 255); R(wx + 3, y + 20, 3, 3, 40, 40, 50, 255);
    }
}

// The whole bottom screen: the shown world's rock in its frame, rails along the floor, a lantern
static void drawChamber(int light, int frame, bool busy, bool rails) {
    int world = titleWorld();
    uiSetTheme(world);
    uiScreen(320);
    if (rails) {                                           // the floor, and the mine cart rails
        R(10, GROUND - 2, 300, 32, 0, 0, 0, 90);
        R(10, GROUND - 2, 300, 1, 255, 236, 200, 40);
        for (int x = 14; x < 304; x += 18) { R(x, GROUND + 12, 11, 4, 40, 26, 18, 255); R(x, GROUND + 12, 11, 1, 124, 84, 50, 255); }
        R(10, GROUND + 10, 300, 2, 132, 138, 152, 255); R(10, GROUND + 10, 300, 1, 196, 202, 216, 255);
        minecart(252, GROUND - 14, world);
    }
    if (!busy) {                                           // the five worlds' ores, set into the wall
        static const int ox[5] = { 30, 268, 44, 250, 274 }, oy[5] = { 104, 92, 148, 134, 164 };
        for (int w = 0; w < 5; w++) {
            oreBlock(ox[w], oy[w], w, 18, w);
            int ph = (frame + w * 37) % 120;
            if (ph < 24 && light > 120) sparkle(ox[w] + 4 + (w * 5) % 9, oy[w] + 3 + (w * 3) % 7, (24 - ph) * 10, 2);
        }
    }
    if (light < 230) R(0, 0, 320, 240, 0, 0, 0, (230 - light) * 170 / 110);
    if (!busy) {                                           // the lantern on its chain
        float sw = 1.5f * sinf(frame * 0.04f);
        for (int k = 0; k < 4; k++) R(50 + sw * k / 4, 11 + k * 4, 2, 3, 120, 100, 70, 255);
        float lx = floorf(43 + sw), fl = 0.85f + 0.09f * sinf(frame * 0.3f) + 0.06f * sinf(frame * 0.71f);
        uiGlow(lx + 8, 38, 78, C2D_Color32(255, 180, 90, 255), 0.55f * fl);
        R(lx + 3, 26, 10, 3, OUTLINE, 255); R(lx + 4, 26, 8, 2, GOLD, 255);
        R(lx, 29, 16, 19, OUTLINE, 255);
        R(lx + 1, 30, 14, 2, GOLD_MID, 255); R(lx + 1, 45, 14, 2, GOLD_DK, 255);
        R(lx + 2, 32, 12, 13, 255, 206, 110, 255); R(lx + 4, 35, 8, 9, 255, 238, 170, 255); R(lx + 6, 38, 4, 5, 255, 255, 236, 255);
        R(lx + 5, 32, 1, 13, 130, 84, 30, 255); R(lx + 10, 32, 1, 13, 130, 84, 30, 255);
        uiGlow(lx + 8, 40, 22, C2D_Color32(255, 220, 150, 255), 0.5f * fl);
    }
}

static void drawButton(float cx, float cy, bool flash) {
    uiButton(cx - 104, cy - 22, 208, 44, "", UI_IC_NONE, flash ? UIB_DOWN : UIB_ON);
    float y = floorf(cy - 11 + (flash ? 3 : 0));
    u32 c = C2D_Color32(255, 255, 255, 255);
    float w1 = fontWidth("Press", 0.62f), w2 = fontWidth("or", 0.5f), w = w1 + 8 + 15 + 8 + w2 + 8 + 40, x = floorf(cx - w / 2);
    fontDraw("Press", x, y, 0.62f, c);
    uiIcon(UI_KEY_A, x + w1 + 8, y + 1, 1.0f, 1.0f);
    fontDraw("or", x + w1 + 31, y + 1, 0.5f, c);
    uiIcon(UI_KEY_START, x + w1 + 39 + w2, y + 1, 1.0f, 1.0f);
}

// ===================================================================
//  Save slot picker (bottom screen)
// ===================================================================
#define CARD_X   14
#define CARD_W  292           // 10 less with a scroll bar
#define CARD_H   53
#define CARD_Y0  35
#define CARD_GAP 55
#define CARD_ROWS 3           // cards on screen at once; the list scrolls

static int nRows(void) { return nSlots + 1; }                        // + the "New Game" row
static const TitleSlot* rowSlot(int r) { return r >= 1 && r <= nSlots ? &slots[r - 1] : NULL; }
static void keepVisible(void) {
    if (slotSel < scrollTop) scrollTop = slotSel;
    if (slotSel >= scrollTop + CARD_ROWS) scrollTop = slotSel - CARD_ROWS + 1;
    int maxTop = nRows() - CARD_ROWS;
    if (scrollTop > maxTop) scrollTop = maxTop;
    if (scrollTop < 0) scrollTop = 0;
}

void titleSetSlots(const TitleSlot* in, int n, int selId) {
    if (n > TITLE_MAX_SLOTS) n = TITLE_MAX_SLOTS;
    if (n < 0) n = 0;
    slotsOn = true;
    nSlots = n;
    for (int i = 0; i < n; i++) slots[i] = in[i];
    if (selId > 0) {
        for (int i = 0; i < n; i++) if (slots[i].id == selId) slotSel = i + 1;
    } else if (selId == 0) slotSel = 0;
    if (slotSel >= nRows()) slotSel = nRows() - 1;
    if (slotSel < 0) slotSel = 0;
    keepVisible();
}
bool titlePickerCoop(void) { return pickerCoop; }

int titleSlotAction(int* a, int* b) {
    int act = pendAct;
    if (a) *a = pendA;
    if (b) *b = pendB;
    pendAct = TSA_NONE;
    return act;
}

int titleChosenSlot(void) { return chosenSlot; }
int titleChosenCoop(void) { int c = chosenCoop; chosenCoop = TITLE_COOP_NONE; return c; }

static void setMsg(const char* m) {
    strncpy(msg, m, sizeof msg - 1);
    msg[sizeof msg - 1] = '\0';
    msgT = 120;
}
void titleNote(const char* s, bool ok) { setMsg(s); msgBad = !ok; }

static void chooseSlot(void (*play)(int)) {
    const TitleSlot* S = rowSlot(slotSel);
    int id = S ? S->id : 0;
    float cy = CARD_Y0 + (slotSel - scrollTop) * CARD_GAP + CARD_H / 2;
    for (int k = 0; k < 24; k++) {
        float a = frand(&rng) * 6.2832f, sp = 1.0f + frand(&rng) * 2.5f;
        spawn(160 + cosf(a) * 120, cy + sinf(a) * 18, cosf(a) * sp, sinf(a) * sp, 0.05f, 30, 255, 236, 140, 2, true);
    }
    if (pickerCoop) {                             // co-op: main.c loads it and hosts the game
        chosenCoop = id;
        phase = PH_COOP;
        menuT = 0;
        if (play) play(SFX_TAB);
        return;
    }
    chosenSlot = id;
    if (S && S->used && !S->damaged) {
        info.world = S->world;
        for (int i = 0; i < 3; i++) info.look[i] = S->look[i];
    } else {
        memset(info.look, 0, sizeof info.look);       // a new miner
    }
    phase = PH_LEAVE;
    leaveT = 0;
    if (play) play(SFX_TITLE_START);
}

// Dialog buttons drawn by drawAsk(): left = confirm, right = cancel
#define ASK_Y   64
#define BTN_Y  (ASK_Y + 72)
#define BTN_AH  34
static bool inBox(int tx, int ty, float x, float y, float w, float h) {
    return tx >= x && tx < x + w && ty >= y && ty < y + h;
}
// scroll arrows beside the sign and the hints
#define ARROW_X 266
static bool canUp(void)   { return scrollTop > 0; }
static bool canDown(void) { return scrollTop + CARD_ROWS < nRows(); }

void titleSlotInput(unsigned keys, int tx, int ty, void (*play)(int sfx)) {
    if (inputEaten) { inputEaten = false; return; }
    if (phase != PH_SLOTS || !slotsOn || keys == 0) return;
    bool tap = (keys & TK_TOUCH) != 0;
    const TitleSlot* S = rowSlot(slotSel);

    if (slotMode == SS_PICK) {
        int tapped = -1;
        if (tap) {
            for (int i = 0; i < CARD_ROWS && scrollTop + i < nRows(); i++)
                if (inBox(tx, ty, CARD_X, CARD_Y0 + i * CARD_GAP, CARD_W, CARD_H)) tapped = scrollTop + i;
            if (tapped < 0 && canUp() && inBox(tx, ty, ARROW_X - 6, 0, 52, 28)) {        // page up
                slotSel = scrollTop - CARD_ROWS < 0 ? 0 : scrollTop - CARD_ROWS; scrollTop = slotSel; keepVisible();
                if (play) play(SFX_CURSOR);
                return;
            }
            if (tapped < 0 && canDown() && inBox(tx, ty, ARROW_X - 6, 200, 52, 28)) {    // page down
                scrollTop += CARD_ROWS; slotSel = scrollTop; keepVisible();
                if (play) play(SFX_CURSOR);
                return;
            }
        }
        if (keys & TK_UP)   { slotSel = (slotSel + nRows() - 1) % nRows(); keepVisible(); if (play) play(SFX_CURSOR); }
        else if (keys & TK_DOWN) { slotSel = (slotSel + 1) % nRows(); keepVisible(); if (play) play(SFX_CURSOR); }
        else if (tapped >= 0 && tapped != slotSel) { slotSel = tapped; keepVisible(); if (play) play(SFX_CURSOR); }
        else if ((keys & TK_A) || tapped == slotSel) chooseSlot(play);
        else if (keys & TK_B) {
            if (pickerCoop) { chosenCoop = TITLE_COOP_BACK; phase = PH_COOP; }      // back to Host / Join
            else phase = menuOn ? PH_MENU : PH_IDLE;
            menuT = 0;
            if (play) play(SFX_CURSOR);
        }
        else if (keys & TK_X) {
            if (S && S->used) { slotMode = SS_DELETE_ASK; if (play) play(SFX_TAB); }
            else if (play) play(SFX_DENY);
        } else if (keys & TK_Y) {
            if (S && S->used && !S->damaged) { slotMode = SS_COPY_ASK; if (play) play(SFX_TAB); }
            else if (play) play(SFX_DENY);
        }
    } else if (slotMode == SS_DELETE_ASK || slotMode == SS_COPY_ASK) {
        bool yes = (keys & TK_Y) || (tap && inBox(tx, ty, 38, BTN_Y, 118, BTN_AH));
        bool no  = (keys & (TK_B | TK_A)) || (tap && inBox(tx, ty, 164, BTN_Y, 118, BTN_AH));
        if (yes && S) {
            if (slotMode == SS_DELETE_ASK) {
                pendAct = TSA_DELETE; pendA = S->id; pendB = -1;
                if (play) play(SFX_BREAK);
            } else {
                pendAct = TSA_COPY; pendA = S->id; pendB = -1;
                if (play) play(SFX_BUY);
            }
            slotMode = SS_PICK;
        } else if (yes || no) {
            slotMode = SS_PICK;
            if (play) play(SFX_CURSOR);
        }
    }
}

static void drawCard(int row, float x, float y, float w) {
    const TitleSlot* S = rowSlot(row);
    bool sel = row == slotSel, ok = S && S->used && !S->damaged;
    bool chosen = phase == PH_LEAVE && sel;
    int was = uiTheme(), world = ok && S->world >= 0 && S->world <= 4 ? S->world : was;
    uiSetTheme(world);                                             // each card wears its own world
    if (sel) uiGlow(x + w / 2, y + CARD_H / 2, w * 0.55f, uiCol(UIC_GLOW), 0.22f);
    uiRow(x, y, w, CARD_H, sel);
    if (chosen && (leaveT / 3) % 2 == 0 && leaveT < 14) R(x + 2, y + 2, w - 4, CARD_H - 4, 255, 255, 240, 120);

    // that save's miner in a niche lit by the world's light (or a plus)
    uiWell(x + 6, y + 4, 42, 45);
    if (ok) {
        uiGlow(x + 27, y + 34, 24, uiCol(UIC_GLOW), 0.5f);
        drawMinerPreview(x + 27, y + 47, 2, sel && phase == PH_SLOTS ? idleT : 0, S->look[0], S->look[1], S->look[2]);
    } else uiIcon(S ? UI_IC_CROSS : UI_IC_PLUS, x + 11, y + 10 + (sel ? floorf(sinf(idleT * 0.12f) * 1.5f) : 0), 2.0f, 1.0f);

    float tx = x + 56, tw = w - 56 - 46;
    u32 text = sel ? C2D_Color32(255, 255, 255, 255) : uiCol(UIC_TEXT), dim = uiCol(UIC_DIM);
    if (!S) {
        uiTitle(UI_LEFT, tx, y + 3, 0, pickerCoop ? "New Co-op Game" : "New Game");
        uiTextFit(UI_LEFT, tx, y + 30, 0.42f, w - 64, dim, pickerCoop ? "Saved here, for everyone who joins" : "Start a fresh miner in a new save");
    } else if (S->damaged) {
        uiTitleCol(UI_LEFT, tx, y + 3, 0, uiCol(UIC_BAD), "Damaged save");
        uiTextFit(UI_LEFT, tx, y + 30, 0.42f, w - 64, dim, "Can't be read. Playing starts fresh.");
    } else {
        uiTitle(UI_LEFT, tx, y - 2, 0, S->name);
        uiTextFit(UI_LEFT, tx, y + 24, 0.42f, tw, text, "%s", S->line1);
        uiTextFit(UI_LEFT, tx, y + 36, 0.38f, tw, dim, "%s", S->line2);
        uiEmblem(S->world, x + w - 41, y + 6, 1.0f);
        uiText(UI_CENTER, x + w - 25, y + 37, 0.36f, dim, "Save %d", S->id);
    }
    if (sel && phase == PH_SLOTS) uiPointer(x - 1, y + CARD_H / 2);
    uiSetTheme(was);
}

static void drawAsk(const char* title, const char* line, const char* yes, int icon) {
    uiShade(320, 240, 1.0f);
    uiPanel(20, ASK_Y - 8, 280, 128);
    uiTitle(UI_CENTER, 160, ASK_Y + 6, 0, title);
    uiText(UI_CENTER, 160, ASK_Y + 40, 0.46f, uiCol(UIC_TEXT), "%s", line);
    uiButton(38, BTN_Y, 118, BTN_AH, yes, icon, UIB_IDLE);
    uiButton(164, BTN_Y, 118, BTN_AH, "Keep it", UI_KEY_B, UIB_ON);
}

// little gold triangle pointing up (dir -1) or down (dir 1)
static void arrowTri(float cx, float cy, int dir, int a) {
    for (int k = 0; k < 6; k++) {
        float w = 2 + k * 2;
        C2D_DrawRectSolid(cx - w / 2, cy + (dir < 0 ? k : 5 - k), 0, w, 1, uiFade(uiCol(UIC_GLOW), a / 255.0f));
    }
}

static void drawSlotPicker(void) {
    bool bar = nRows() > CARD_ROWS;
    int bob = (idleT / 12) % 2;
    uiSign(160, 0, pickerCoop ? "Host which save?" : "Choose a Save", pickerCoop ? UI_IC_COOP : UI_IC_NONE);
    if (canUp()) arrowTri(ARROW_X + 20, 21 - bob, -1, 255);
    for (int i = 0; i < CARD_ROWS && scrollTop + i < nRows(); i++) {
        // cards slide in from the right, one after another, when the picker opens
        float slide = phase == PH_SLOTS ? uiSlideIn(slotT - i * 4, 14, 330) : 0;
        drawCard(scrollTop + i, CARD_X + slide, CARD_Y0 + i * CARD_GAP, CARD_W - (bar ? 10 : 0));
    }
    if (canDown()) arrowTri(ARROW_X + 20, 210 + bob, 1, 255);
    if (bar) uiScroll(300, CARD_Y0, 3 * CARD_GAP - 2, scrollTop, CARD_ROWS, nRows());
    // footer: the buttons, or what just happened
    if (msgT > 0) {
        float w = floorf(fontWidth(msg, 0.46f)) + 44;
        uiRow(160 - w / 2, 201, w, 26, true);
        uiIcon(msgBad ? UI_IC_CROSS : UI_IC_CHECK, 160 - w / 2 + 8, 206, 1.0f, 1.0f);
        uiText(UI_LEFT, 160 - w / 2 + 28, 206, 0.46f, uiCol(msgBad ? UIC_BAD : UIC_GOOD), "%s", msg);
    } else {
        uiHint(bar ? 146 : 160, 208, UI_CENTER, pickerCoop ? "{A} Host   {X} Delete   {Y} Copy   {B} Back" : "{A} Play   {X} Delete   {Y} Copy   {B} Back");
    }

    const TitleSlot* S = rowSlot(slotSel);
    if (slotMode == SS_DELETE_ASK && S) {
        char t1[40];
        snprintf(t1, sizeof t1, "Delete Save %d?", S->id);
        drawAsk(t1, "This miner is gone for good.", "Delete", UI_KEY_Y);
    } else if (slotMode == SS_COPY_ASK && S) {
        char t1[40];
        snprintf(t1, sizeof t1, "Copy Save %d?", S->id);
        drawAsk(t1, "The copy becomes a new save.", "Copy", UI_KEY_Y);
    }
}

static void drawVersion(void) {
    if (info.version) uiText(UI_RIGHT, 304, 10, 0.36f, uiCol(UIC_DIM), "%s", info.version);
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
    bool busy = phase == PH_MENU || phase == PH_SLOTS || phase == PH_COOP || (phase == PH_LEAVE && chosenSlot >= 0);   // a menu covers the wall
    drawChamber(light, frame, busy, phase != PH_SLOTS && !(phase == PH_LEAVE && chosenSlot >= 0));   // the save cards need the floor's room

    // daylight shaft from the broken ceiling
    if (!busy && (phase != PH_INTRO || t >= T_SHATTER)) {
        float a = phase == PH_INTRO ? (t - T_SHATTER) / 30.0f : 1.0f;
        if (a > 1) a = 1;
        float day = sceneryDaylight();
        int sr = 255, sg = (int)(220 + 25 * day), sb = (int)(150 + 90 * day);
        for (int k = 0; k < 10; k++) {
            float y = k * 20, w = 90 + k * 9;
            R(160 - w / 2, y, w, 20, sr, sg, sb, (int)((16 - k) * a));
        }
    }

    // the miner: pickaxe raised, swings at each strike
    bool swing = phase == PH_INTRO && ((t >= T_HIT1 - 4 && t < T_HIT1 + 6) || (t >= T_HIT2 - 4 && t < T_HIT2 + 6) ||
                                       (t >= T_HIT3 - 4 && t < T_HIT3 + 6));
    if (phase == PH_LEAVE) swing = (leaveT / 6) % 2 == 0;
    int pose = swing ? 190 : (phase == PH_INTRO ? 0 : frame);    // drawMinerPreview: 0 = raised, 190 = swung
    if (phase == PH_MENU || phase == PH_COOP) drawMinerPreview(46, GROUND + 14, 2, pose, info.look[0], info.look[1], info.look[2]);   // makes room for the buttons
    else if (!busy) drawMinerPreview(160 + ox, GROUND + 14 + oy, 3, pose, info.look[0], info.look[1], info.look[2]);

    drawChunks(true);
    drawParts(true, ox, oy);

    if (phase == PH_INTRO) {
        if (t < T_FADEIN) R(0, 0, 320, 240, 0, 0, 0, 255 * (T_FADEIN - t) / T_FADEIN);
        if (t >= T_SHATTER && t < T_SHATTER + 10) R(0, 0, 320, 240, 255, 250, 230, 160 * (T_SHATTER + 10 - t) / 10);
        return;
    }

    if (phase == PH_MENU) { titleDrawMenu(); return; }

    if (phase == PH_SLOTS || (phase == PH_LEAVE && chosenSlot >= 0)) {
        drawSlotPicker();
        if (phase == PH_LEAVE && leaveT > 12)
            R(0, 0, 320, 240, 0, 0, 0, 255 * (leaveT - 12) / (LEAVE_LEN - 12));
        return;
    }

    // title UI
    bool flash = phase == PH_LEAVE && (leaveT / 3) % 2 == 0 && leaveT < 14;
    float drop = phase == PH_IDLE ? uiSlideIn(idleT, 16, -90) : 0;
    drawButton(160, 74 + drop, flash);
    if (info.line[0]) {
        float w = floorf(fontWidth(info.line, 0.42f)) + 28;
        if (w > 288) w = 288;
        uiRow(160 - w / 2, 106 + drop, w, 24, false);
        uiTextFit(UI_CENTER, 160, 110 + drop, 0.42f, w - 20, uiCol(UIC_TEXT), "%s", info.line);
    }
    drawVersion();

    if (phase == PH_LEAVE && leaveT > 12)
        R(0, 0, 320, 240, 0, 0, 0, 255 * (leaveT - 12) / (LEAVE_LEN - 12));
}

void titleDrawFadeIn(int w) {
    if (phase != PH_DONE || fadeIn <= 0) return;
    R(0, 0, w, 240, 0, 0, 0, 255 * fadeIn / FADEIN_LEN);
    if (w == 400) fadeIn--;        // the top screen is drawn first each frame: count once
}


// ===================================================================
//  Title menu (co-op thread): Play / Co-op / Settings / Quit.
//  Sits between "Press A" and the save slot picker. The title/logo
//  thread may restyle titleDrawMenu(); keep the logic and the names.
// ===================================================================
static const char* const MENU_LABELS[TM_COUNT] = { "Play", "Co-op", "Settings", "Quit" };
static const struct { short x, y, w, h; } MENU_AT[TM_COUNT] = { { 22, 24, 276, 58 }, { 22, 86, 136, 50 }, { 162, 86, 136, 50 }, { 100, 140, 120, 36 } };

void titleEnableMenu(bool on) { menuOn = on; }

int titleMenuChoice(void) {             // TM_* once, then TM_NONE
    int c = menuPick;
    menuPick = TM_NONE;
    return c;
}

void titleMenuInput(unsigned keys, int tx, int ty, void (*play)(int sfx)) {
    if (phase != PH_MENU || keys == 0) return;
    int tapped = -1;
    if (keys & TK_TOUCH)
        for (int i = 0; i < TM_COUNT; i++)
            if (inBox(tx, ty, MENU_AT[i].x, MENU_AT[i].y, MENU_AT[i].w, MENU_AT[i].h)) tapped = i;
    int pick = -1;
    // Play on top, Co-op and Settings side by side, Quit under them
    if (keys & TK_UP)        { menuSel = menuSel == TM_PLAY ? TM_QUIT : menuSel == TM_QUIT ? menuCol : TM_PLAY; if (play) play(SFX_CURSOR); }
    else if (keys & TK_DOWN) { menuSel = menuSel == TM_PLAY ? menuCol : menuSel == TM_QUIT ? TM_PLAY : TM_QUIT; if (play) play(SFX_CURSOR); }
    else if (keys & (TK_LEFT | TK_RIGHT)) {
        if (menuSel == TM_COOP || menuSel == TM_SETTINGS) { menuSel = menuCol = menuSel == TM_COOP ? TM_SETTINGS : TM_COOP; if (play) play(SFX_CURSOR); }
    }
    else if (keys & TK_B)    { phase = PH_IDLE; if (play) play(SFX_CURSOR); }
    else if (tapped >= 0)    { menuSel = tapped; pick = tapped; }
    else if (keys & TK_A)    pick = menuSel;
    if (pick < 0) return;
    inputEaten = true;
    if (pick == TM_PLAY) {
        if (slotsOn) { pickerCoop = false; phase = PH_SLOTS; slotMode = SS_PICK; slotT = 0; if (play) play(SFX_TAB); }
        else titleLeave(play);
    } else if (pick == TM_COOP) {        // Host / Join first (main.c opens the lobby); only a host picks a save
        phase = PH_COOP;
    } else {
        if (play) play(pick == TM_QUIT ? SFX_CURSOR : SFX_TAB);
    }
    menuPick = pick;
}

int  titleSpot(void) { return phase == PH_MENU ? 2 : phase == PH_IDLE ? 1 : 0; }   // UPT_MENU, UPT_FRONT, UPT_ELSEWHERE
bool titleInCoop(void) { return phase == PH_COOP; }
void titleEnterCoop(void) {           // back from a co-op game: straight to the co-op lobby
    endIntro();
    phase = PH_COOP;
    menuSel = TM_COOP;
    menuT = 0;
}
void titleBackToMenu(void) { if (phase == PH_COOP) { phase = PH_MENU; menuT = 0; } }
void titleToCoopPicker(void) {        // "Host a game": which co-op save?
    if (phase != PH_COOP) return;
    pickerCoop = true; chosenCoop = TITLE_COOP_NONE;
    phase = PH_SLOTS; slotMode = SS_PICK; slotT = 0;
}

void titleLeave(void (*play)(int sfx)) {   // into the game (main.c already loaded the save)
    if (phase == PH_LEAVE || phase == PH_DONE) return;
    phase = PH_LEAVE;
    leaveT = 0;
    if (play) play(SFX_TITLE_START);
}

void titleDrawMenu(void) {
    static const int ICON[TM_COUNT] = { UI_IC_PICK, UI_IC_COOP, UI_IC_GEAR, UI_IC_DOOR };
    static const char* const NOTE[TM_COUNT] = { NULL, "2-4 miners", "Your way" };
    for (int i = 0; i < TM_COUNT; i++) {
        float x = MENU_AT[i].x + uiSlideIn(menuT - i * 3, 14, i == TM_SETTINGS ? 300 : i == TM_QUIT ? 0 : -300);
        float y = MENU_AT[i].y + (i == TM_QUIT ? uiSlideIn(menuT - 9, 14, 120) : 0);
        int st = i == menuSel ? UIB_ON : UIB_IDLE;
        if (i == TM_QUIT) uiButton(x, y, MENU_AT[i].w, MENU_AT[i].h, MENU_LABELS[i], ICON[i], st);
        else uiButton2(x, y, MENU_AT[i].w, MENU_AT[i].h, MENU_LABELS[i], i == TM_PLAY ? info.line : NOTE[i], ICON[i], st);
    }
    drawVersion();
}
