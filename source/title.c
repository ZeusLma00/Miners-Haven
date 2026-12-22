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
#include <math.h>
#include <string.h>
#include <stdio.h>
#ifdef SCENERY_PREVIEW
float fontDraw(const char* s, float x, float y, float scale, u32 color);
float fontWidth(const char* s, float scale);
float fontWidthC(const char* s, float scale, u32 color);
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
#ifdef SCENERY_PREVIEW
void previewViewShift(float dx);      // tools/title_preview.c
static void viewShift(float dx) { previewViewShift(dx); }
#else
static void viewShift(float dx) { C2D_ViewReset(); if (dx != 0.0f) C2D_ViewTranslate(dx, 0.0f); }
#endif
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

bool titleActive(void) { return phase != PH_DONE; }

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
            if (t == 1 && play) play(SFX_GAME_START);          // the game just opened (its tune is timed to the strikes)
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
    scenerySetLook(look[0], look[1], look[2], look[3]);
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

// ===================================================================
//  Save slot picker (bottom screen)
// ===================================================================
#define CARD_X   14
#define CARD_W  292
#define CARD_H   50
#define CARD_Y0  30
#define CARD_GAP 58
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
int titleChosenCoop(void) { int c = chosenCoop; chosenCoop = -1; return c; }

static void setMsg(const char* m) {
    strncpy(msg, m, sizeof msg - 1);
    msg[sizeof msg - 1] = '\0';
    msgT = 120;
}

static void chooseSlot(void (*play)(int)) {
    const TitleSlot* S = rowSlot(slotSel);
    int id = S ? S->id : 0;
    float cy = CARD_Y0 + (slotSel - scrollTop) * CARD_GAP + CARD_H / 2;
    for (int k = 0; k < 24; k++) {
        float a = frand(&rng) * 6.2832f, sp = 1.0f + frand(&rng) * 2.5f;
        spawn(160 + cosf(a) * 120, cy + sinf(a) * 18, cosf(a) * sp, sinf(a) * sp, 0.05f, 30, 255, 236, 140, 2, true);
    }
    if (pickerCoop) {                             // co-op: main.c loads it and opens the lobby
        chosenCoop = id;
        phase = PH_COOP;
        menuT = 0;
        if (play) play(SFX_TAB);
        return;
    }
    chosenSlot = id;
    if (S && S->used && !S->damaged) {
        info.world = S->world;
        for (int i = 0; i < 4; i++) info.look[i] = S->look[i];
    } else {
        memset(info.look, 0, sizeof info.look);       // a new miner
    }
    phase = PH_LEAVE;
    leaveT = 0;
    if (play) play(SFX_TITLE_START);
}

// Dialog buttons drawn by drawAsk(): left = confirm, right = cancel
#define ASK_Y   86
#define BTN_Y  (ASK_Y + 46)
static bool inBox(int tx, int ty, float x, float y, float w, float h) {
    return tx >= x && tx < x + w && ty >= y && ty < y + h;
}
// scroll arrows at the right edge of the header / footer
#define ARROW_X 268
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
            if (tapped < 0 && canDown() && inBox(tx, ty, ARROW_X - 6, 202, 52, 18)) {    // page down
                scrollTop += CARD_ROWS; slotSel = scrollTop; keepVisible();
                if (play) play(SFX_CURSOR);
                return;
            }
        }
        if (keys & TK_UP)   { slotSel = (slotSel + nRows() - 1) % nRows(); keepVisible(); if (play) play(SFX_CURSOR); }
        else if (keys & TK_DOWN) { slotSel = (slotSel + 1) % nRows(); keepVisible(); if (play) play(SFX_CURSOR); }
        else if (tapped >= 0 && tapped != slotSel) { slotSel = tapped; keepVisible(); if (play) play(SFX_CURSOR); }
        else if ((keys & TK_A) || tapped == slotSel) chooseSlot(play);
        else if (keys & TK_B) { phase = menuOn ? PH_MENU : PH_IDLE; menuT = 0; if (play) play(SFX_CURSOR); }
        else if (keys & TK_X) {
            if (S && S->used) { slotMode = SS_DELETE_ASK; if (play) play(SFX_TAB); }
            else if (play) play(SFX_DENY);
        } else if (keys & TK_Y) {
            if (S && S->used && !S->damaged) { slotMode = SS_COPY_ASK; if (play) play(SFX_TAB); }
            else if (play) play(SFX_DENY);
        }
    } else if (slotMode == SS_DELETE_ASK || slotMode == SS_COPY_ASK) {
        bool yes = (keys & TK_Y) || (tap && inBox(tx, ty, 40, BTN_Y, 112, 26));
        bool no  = (keys & (TK_B | TK_A)) || (tap && inBox(tx, ty, 168, BTN_Y, 112, 26));
        if (yes && S) {
            if (slotMode == SS_DELETE_ASK) {
                pendAct = TSA_DELETE; pendA = S->id; pendB = -1;
                setMsg("Save deleted");
                if (play) play(SFX_BREAK);
            } else {
                pendAct = TSA_COPY; pendA = S->id; pendB = -1;
                setMsg("Save copied");
                if (play) play(SFX_BUY);
            }
            slotMode = SS_PICK;
        } else if (yes || no) {
            slotMode = SS_PICK;
            if (play) play(SFX_CURSOR);
        }
    }
}

// A wooden plank with brass corners (same look as the Press A button)
static void plank(float x, float y, float w, float h, int lit) {
    R(x - 1, y + 3, w + 2, h, SHADOW, 160);
    R(x - 2, y - 2, w + 4, h + 4, OUTLINE, 255);
    R(x, y, w, h, 150 * lit / 256, 95 * lit / 256, 55 * lit / 256, 255);
    R(x, y, w, 3, 186 * lit / 256, 128 * lit / 256, 76 * lit / 256, 255);
    R(x, y + h - 3, w, 3, 110 * lit / 256, 70 * lit / 256, 40 * lit / 256, 255);
    for (int k = 0; k < 6; k++) {                                  // wood grain
        unsigned hh = hash2((int)x + k, (int)y, 31);
        R(x + 8 + hh % (int)(w - 30), y + 7 + (hh >> 5) % (int)(h - 14), 10 + hh % 18, 1,
          120 * lit / 256, 76 * lit / 256, 44 * lit / 256, 255);
    }
    R(x + 2, y + 2, 4, 4, GOLD_DK, 255);
    R(x + w - 6, y + 2, 4, 4, GOLD_DK, 255);
    R(x + 2, y + h - 6, 4, 4, GOLD_DK, 255);
    R(x + w - 6, y + h - 6, 4, 4, GOLD_DK, 255);
}

static void goldFrame(float x, float y, float w, float h, int a) {
    R(x - 4, y - 4, w + 8, 2, GOLD_HI, a);
    R(x - 4, y + h + 2, w + 8, 2, GOLD_HI, a);
    R(x - 4, y - 4, 2, h + 8, GOLD_HI, a);
    R(x + w + 2, y - 4, 2, h + 8, GOLD_HI, a);
}

static void textC(const char* s, float cx, float y, float sc, u32 col) {
    fontDraw(s, cx - fontWidthC(s, sc, col) / 2, y, sc, col);
}

static void drawCard(int row, float x, float y) {
    const TitleSlot* S = rowSlot(row);
    bool sel = row == slotSel;
    bool chosen = phase == PH_LEAVE && sel;
    int pulse = (int)(127 + 127 * sinf(idleT * 0.12f));

    plank(x, y, CARD_W, CARD_H, sel ? 256 : 200);
    if (sel) goldFrame(x, y, CARD_W, CARD_H, 150 + pulse / 3);
    if (chosen && (leaveT / 3) % 2 == 0 && leaveT < 14) R(x, y, CARD_W, CARD_H, 255, 255, 240, 120);

    // save number tab ("+" on the New Game card)
    char num[8];
    if (S) snprintf(num, sizeof num, "%d", S->id);
    else snprintf(num, sizeof num, "+");
    R(x + 6, y + 6, 22, CARD_H - 12, 46, 26, 18, 200);
    R(x + 7, y + 7, 20, 2, GOLD_DK, 255);
    float ns = strlen(num) >= 3 ? 0.40f : strlen(num) == 2 ? 0.52f : 0.62f;
    textC(num, x + 17, y + 13 + (0.62f - ns) * 14, ns, C2D_Color32(255, 220, 110, 255));

    // portrait niche: that save's miner, or an empty dark hollow
    float px = x + 34, py = y + 3, pw = 34, ph = CARD_H - 6;
    R(px, py, pw, ph, 30, 22, 20, 255);
    R(px, py, pw, 2, 18, 12, 10, 255);
    if (S && S->used && !S->damaged) {
        const unsigned char* oc = WORLD_ORE[S->world < 0 || S->world > 4 ? 0 : S->world][0];
        R(px, py + ph - 6, pw, 6, oc[0] / 3, oc[1] / 3, oc[2] / 3, 255);   // world-tinted floor
        int pose = sel && phase == PH_SLOTS ? idleT : 0;
        drawMinerPreview(px + pw / 2, py + ph - 2, 2, pose, S->look[0], S->look[1], S->look[2], S->look[3]);
    } else {
        R(px + 11, py + 19, 12, 3, 160, 130, 90, 220);                   // a chalk "+"
        R(px + 15, py + 15, 4, 11, 160, 130, 90, 220);
    }

    float tx = x + 76;
    u32 white = C2D_Color32(255, 244, 220, 255), dim = C2D_Color32(230, 205, 170, 255);
    if (!S) {
        fontDraw(pickerCoop ? "New Co-op Game" : "New Game", tx, y + 8, 0.58f, white);
        fontDraw(pickerCoop ? "A fresh co-op miner, its own save" : "Start a fresh miner in a new save", tx, y + 28, 0.38f, dim);
    } else if (S->damaged) {
        fontDraw("Damaged save", tx, y + 8, 0.58f, C2D_Color32(255, 150, 130, 255));
        fontDraw("Can't be read. Playing starts fresh.", tx, y + 28, 0.38f, dim);
    } else {
        fontDraw(S->name, tx, y + 4, 0.56f, white);
        fontDraw(S->line1, tx, y + 21, 0.38f, dim);
        fontDraw(S->line2, tx, y + 34, 0.38f, dim);
        oreBlock(x + CARD_W - 32, y + 15, S->world, 18, row * 7 + 3);    // the world's ore
        int ph2 = (idleT + row * 41) % 140;
        if (ph2 < 20 && sel) sparkle(x + CARD_W - 26 + (row * 5) % 7, y + 19, (20 - ph2) * 12, 2);
    }

    if (sel && phase == PH_SLOTS) {               // nudging arrow on the left
        float nudge = 2.0f * sinf(idleT * 0.15f);
        for (int k = 0; k < 4; k++) R(x - 10 + nudge + k, y + CARD_H / 2 - 4 + k, 1, 8 - 2 * k, GOLD_HI, 255);
    }
}

static void drawAsk(const char* title, const char* line, const char* yes) {
    R(0, 0, 320, 240, 0, 0, 0, 140);
    plank(28, ASK_Y, 264, 76, 256);
    textC(title, 160, ASK_Y + 7, 0.56f, C2D_Color32(255, 230, 150, 255));
    textC(line, 160, ASK_Y + 26, 0.38f, C2D_Color32(240, 220, 190, 255));
    R(40, BTN_Y, 112, 26, 120, 40, 34, 255);
    R(40, BTN_Y, 112, 2, 190, 80, 64, 255);
    textC(yes, 96, BTN_Y + 5, 0.44f, C2D_Color32(255, 240, 220, 255));
    R(168, BTN_Y, 112, 26, 70, 52, 40, 255);
    R(168, BTN_Y, 112, 2, 120, 92, 70, 255);
    textC("B  Keep", 224, BTN_Y + 5, 0.44f, C2D_Color32(255, 240, 220, 255));
}

// little gold triangle pointing up (dir -1) or down (dir 1)
static void arrowTri(float cx, float cy, int dir, int a) {
    for (int k = 0; k < 6; k++) {
        float w = 2 + k * 2;
        R(cx - w / 2, cy + (dir < 0 ? k : 5 - k), w, 1, GOLD_HI, a);
    }
}

static void drawSlotPicker(void) {
    R(0, 0, 320, 240, 0, 0, 0, 110);              // dim the chamber behind the cards
    // header
    plank(80, 4, 160, 20, 256);
    textC(pickerCoop ? "Co-op Saves" : "Choose a Save", 160, 6, 0.46f,
          pickerCoop ? C2D_Color32(150, 220, 255, 255) : C2D_Color32(255, 230, 140, 255));
    {   // how many saves this list has, small on the left
        char cnt[24];
        snprintf(cnt, sizeof cnt, nSlots == 1 ? "1 save" : "%d saves", nSlots);
        fontDraw(cnt, 8, 9, 0.36f, C2D_Color32(230, 210, 180, 255));
    }
    int bob = (idleT / 12) % 2;
    if (canUp())   arrowTri(ARROW_X + 20, 9 - bob, -1, 255);
    for (int i = 0; i < CARD_ROWS && scrollTop + i < nRows(); i++) {
        // cards slide in from the right, one after another, when the picker opens
        int d = phase == PH_SLOTS ? slotT - i * 4 : 99;
        float slide = d >= 12 ? 0 : d <= 0 ? 330 : 330 * (1.0f - d / 12.0f) * (1.0f - d / 12.0f);
        drawCard(scrollTop + i, CARD_X + slide, CARD_Y0 + i * CARD_GAP);
    }
    if (canDown()) arrowTri(ARROW_X + 20, 206 + bob, 1, 255);
    if (nRows() > CARD_ROWS) {                    // scroll bar on the far right
        float h = 168.0f * CARD_ROWS / nRows(), y = CARD_Y0 + 168.0f * scrollTop / nRows();
        R(312, CARD_Y0, 3, 168, 0, 0, 0, 120);
        R(312, y, 3, h, GOLD_HI, 220);
    }
    // footer hints / note
    const char* hint = pickerCoop ? "A  Pick    X  Delete    Y  Copy    B  Back"
                                  : "A  Play    X  Delete    Y  Copy    B  Back";
    if (msgT > 0) {
        float w = fontWidth(msg, 0.42f);
        R(160 - w / 2 - 8, 201, w + 16, 16, 30, 60, 30, 220);
        textC(msg, 160, 202, 0.42f, C2D_Color32(190, 255, 170, 255));
    }
    R(0, 220, 320, 20, 0, 0, 0, 150);
    textC(hint, 160, 222, 0.40f, C2D_Color32(255, 236, 190, 255));

    const TitleSlot* S = rowSlot(slotSel);
    if (slotMode == SS_DELETE_ASK && S) {
        char t1[40];
        snprintf(t1, sizeof t1, "Delete Save %d?", S->id);
        drawAsk(t1, "This miner is gone for good.", "Y  Delete");
    } else if (slotMode == SS_COPY_ASK && S) {
        char t1[40];
        snprintf(t1, sizeof t1, "Copy Save %d?", S->id);
        drawAsk(t1, "The copy becomes a new save.", "Y  Copy");
    }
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

    if (phase == PH_MENU) { titleDrawMenu(); return; }

    if (phase == PH_SLOTS || (phase == PH_LEAVE && chosenSlot >= 0)) {
        drawSlotPicker();
        if (phase == PH_LEAVE && leaveT > 12)
            R(0, 0, 320, 240, 0, 0, 0, 255 * (leaveT - 12) / (LEAVE_LEN - 12));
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


// ===================================================================
//  Title menu (co-op thread): Play / Co-op / Settings / Quit.
//  Sits between "Press A" and the save slot picker. The title/logo
//  thread may restyle titleDrawMenu(); keep the logic and the names.
// ===================================================================
static const char* const MENU_LABELS[TM_COUNT] = { "Play", "Co-op", "Settings", "Quit" };
#define MENU_X   70
#define MENU_W   180
#define MENU_H   30
#define MENU_Y0  56
#define MENU_GAP 38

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
            if (inBox(tx, ty, MENU_X, MENU_Y0 + i * MENU_GAP, MENU_W, MENU_H)) tapped = i;
    int pick = -1;
    if (keys & TK_UP)        { menuSel = (menuSel + TM_COUNT - 1) % TM_COUNT; if (play) play(SFX_CURSOR); }
    else if (keys & TK_DOWN) { menuSel = (menuSel + 1) % TM_COUNT; if (play) play(SFX_CURSOR); }
    else if (keys & TK_B)    { phase = PH_IDLE; if (play) play(SFX_CURSOR); }
    else if (tapped >= 0)    { menuSel = tapped; pick = tapped; }
    else if (keys & TK_A)    pick = menuSel;
    if (pick < 0) return;
    inputEaten = true;
    if (pick == TM_PLAY) {
        if (slotsOn) { pickerCoop = false; phase = PH_SLOTS; slotMode = SS_PICK; slotT = 0; if (play) play(SFX_TAB); }
        else titleLeave(play);
    } else if (pick == TM_COOP) {        // the co-op saves first (main.c fills the list), then the lobby
        pickerCoop = true; chosenCoop = -1;
        phase = PH_SLOTS; slotMode = SS_PICK; slotT = 0;
        if (play) play(SFX_TAB);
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
void titleBackToCoopPicker(void) {    // co-op lobby closed without starting: pick another co-op save
    if (phase != PH_COOP) return;
    pickerCoop = true; chosenCoop = -1;
    phase = PH_SLOTS; slotMode = SS_PICK; slotT = 0;
}

void titleLeave(void (*play)(int sfx)) {   // into the game (main.c already loaded the save)
    if (phase == PH_LEAVE || phase == PH_DONE) return;
    phase = PH_LEAVE;
    leaveT = 0;
    if (play) play(SFX_TITLE_START);
}

void titleDrawMenu(void) {
    for (int i = 0; i < TM_COUNT; i++) {
        float y = MENU_Y0 + i * MENU_GAP;
        int d = menuT - i * 4;                     // buttons slide in one after another
        float slide = d >= 12 ? 0 : (d <= 0 ? 320 : (12 - d) * (12 - d) * 2.2f);
        float x = MENU_X + slide;
        bool sel = i == menuSel;
        float bob = sel ? 1.2f * sinf(idleT * 0.12f) : 0;
        // wood plank with brass trim, like the Shop panels, extruded into a block like the 3D logo
        int dep = sel ? 5 : 3;
        R(x - 1 + dep + 1, y + 1 + dep + 1 + bob, MENU_W + 2, MENU_H + 2, SHADOW, 160);
        for (int k = dep; k >= 1; k--) {
            R(x - 2 + k, y - 2 + k + bob, MENU_W + 4, MENU_H + 4, 46, 29, 18, 255);
            int sh = k * 3 / (dep + 1);
            R(x + k, y + k + bob, MENU_W, MENU_H, sel ? 120 - sh * 18 : 84 - sh * 12, sel ? 76 - sh * 12 : 54 - sh * 8, sel ? 40 - sh * 6 : 30 - sh * 4, 255);
        }
        R(x - 2, y - 2 + bob, MENU_W + 4, MENU_H + 4, 46, 29, 18, 255);
        if (sel) R(x - 2, y - 2 + bob, MENU_W + 4, MENU_H + 4, 217, 164, 65, 255);
        R(x, y + bob, MENU_W, MENU_H, sel ? 150 : 110, sel ? 100 : 72, sel ? 52 : 40, 255);
        R(x, y + bob, MENU_W, 3, sel ? 240 : 140, sel ? 200 : 98, sel ? 110 : 60, 255);
        R(x + 4, y + 4 + bob, 3, 3, 217, 164, 65, 255);
        R(x + MENU_W - 7, y + 4 + bob, 3, 3, 217, 164, 65, 255);
        float w = fontWidth(MENU_LABELS[i], 0.55f);
        fontDraw(MENU_LABELS[i], x + MENU_W / 2 - w / 2, y + 7 + bob, 0.55f,
                 sel ? C2D_Color32(255, 245, 220, 255) : C2D_Color32(244, 227, 193, 255));
        if (sel) {                                 // little pickaxe pointer
            float px = x - 18 + 2 * sinf(idleT * 0.2f), py = y + 9 + bob;
            R(px, py + 4, 12, 3, 130, 90, 50, 255);
            R(px + 10, py, 3, 11, 200, 200, 210, 255);
        }
    }
    if (info.version) {
        float w = fontWidth(info.version, 0.36f);
        fontDraw(info.version, 314 - w, 226, 0.36f, C2D_Color32(220, 210, 190, 255));
    }
}
