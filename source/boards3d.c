// Board and sign writing for the 3D town, painted on the CPU. See boards3d.h.
#include "boards3d.h"
#include "font_data.h"
#include <string.h>
#include <stdio.h>
#include <math.h>

static uint32_t pix[BOARDS_TEX_W * BOARDS_TEX_H];

typedef struct { int x, y, w, h; } Area;
static const Area AREA[NUM_BOARD_AREAS] = {
    {   0,   0, 384, 184 },     // BOARD_STATS: the chalkboard (art 92 x 44 px)
    {   0, 184, 384, 188 },     // BOARD_QUEST: the cork planks (art 90 x 44 px)
    {   0, 376, 384,  64 },     // SIGN_SHOP: over the Shop counter
    {   0, 444, 256,  64 },     // SIGN_PETS: over Willow's crate
    { 384,   0, 128,  40 },     // SIGN_WARD: on the Wardrobe cabinet
    { 384,  40, 128,  40 },     // SIGN_PETARROW: signpost at the alley to the Pet Corner
    { 384,  80, 128,  32 },     // SIGN_UPGRADES: shelf label in the Shop
    { 384, 112, 128,  32 },     // SIGN_PICKAXES: pickaxe rack label in the Shop
    { 384, 144, 128,  32 },     // SIGN_EXIT: over the Shop door (inside)
    { 384, 176, 128,  64 },     // SIGN_CAVE: over the cave mouth ("HAVEN CAVE"), see boardsSetCaveSign
    { 384, 240, 128,  64 },     // SIGN_SHOPFRONT: the rebirth worlds' board over the Shop door, see boardsSetShopWorld
    { 384, 306, 128, 206 },     // BOARD_BIGJOB: the parchment on the Big Job's post
};

void boardsArea(int a, int* x, int* y, int* w, int* h) {
    if (a < 0 || a >= NUM_BOARD_AREAS) { *x = *y = *w = *h = 0; return; }
    *x = AREA[a].x; *y = AREA[a].y; *w = AREA[a].w; *h = AREA[a].h;
}
void boardsUV(int a, float* u0, float* v0, float* u1, float* v1) {
    int x, y, w, h;
    boardsArea(a, &x, &y, &w, &h);
    *u0 = (x + 0.5f) / BOARDS_TEX_W;     *u1 = (x + w - 0.5f) / BOARDS_TEX_W;
    *v0 = 1.0f - (y + 0.5f) / BOARDS_TEX_H; *v1 = 1.0f - (y + h - 0.5f) / BOARDS_TEX_H;
}
const uint32_t* boardsPixels(void) { return pix; }

// ===================================================================
//  Painting (clipped to the area being painted)
// ===================================================================
static Area clip;
static unsigned hsh(unsigned n) { n = (n << 13) ^ n; return (n * (n * n * 15731u + 789221u) + 1376312589u) & 0x7fffffffu; }
static int cl8(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }

static void put(int x, int y, int r, int g, int b, int a) {
    if (x < clip.x || y < clip.y || x >= clip.x + clip.w || y >= clip.y + clip.h || a <= 0) return;
    uint32_t* p = &pix[y * BOARDS_TEX_W + x];
    if (a < 255) {
        int dr = (int)(*p >> 24), dg = (int)((*p >> 16) & 255), db = (int)((*p >> 8) & 255);
        r = dr + (r - dr) * a / 255; g = dg + (g - dg) * a / 255; b = db + (b - db) * a / 255;
    }
    *p = ((uint32_t)cl8(r) << 24) | ((uint32_t)cl8(g) << 16) | ((uint32_t)cl8(b) << 8) | 255u;
}
static void fillA(int x, int y, int w, int h, int r, int g, int b, int a) {
    for (int yy = y; yy < y + h; yy++)
        for (int xx = x; xx < x + w; xx++) put(xx, yy, r, g, b, a);
}
static void fill(int x, int y, int w, int h, int r, int g, int b) { fillA(x, y, w, h, r, g, b, 255); }
static void disc(int cx, int cy, int rad, int r, int g, int b, int a) {
    for (int dy = -rad; dy <= rad; dy++)
        for (int dx = -rad; dx <= rad; dx++)
            if (dx * dx + dy * dy <= rad * rad) put(cx + dx, cy + dy, r, g, b, a);
}

// ---- text from the game font's atlas (LA8: luminance = white fill / dark outline, alpha) ----
enum { SZ9, SZ10, SZ11, SZ12, SZ13, SZ14, SZ15, SZ16, SZ18, SZ22 };   // = FONT_PX order

static const FontGlyph* glyph(int sz, char ch) {
    int c = (unsigned char)ch - FONT_FIRST_CHAR;
    if (c < 0 || c >= FONT_NUM_GLYPHS) c = '?' - FONT_FIRST_CHAR;
    return &FONT_GLYPHS[sz][c];
}
static int textW(int sz, const char* s) {
    int w = 0;
    for (; *s; s++) w += glyph(sz, *s)->adv;
    return w;
}
// chalk > 0: letters get a powdery, uneven look
static int text(int x, int y, int sz, int r, int g, int b, int chalk, const char* s) {
    int start = x;
    for (; *s; s++) {
        const FontGlyph* gl = glyph(sz, *s);
        for (int gy = 0; gy < gl->h; gy++)
            for (int gx = 0; gx < gl->w; gx++) {
                const unsigned char* p = &FONT_ATLAS[((gl->y + gy) * FONT_ATLAS_W + gl->x + gx) * 2];
                int L = p[0], a = p[1];
                if (!a) continue;
                int px = x + gl->xoff + gx, py = y + gl->yoff + gy;
                if (chalk) {
                    unsigned h = hsh((unsigned)(px * 7919 + py * 104729));
                    a = a * (150 + (int)(h % 106)) / 255;
                    if (L < 120) a = a * 2 / 5;             // chalk has no dark outline, just a faint edge
                }
                put(px, py, r * L / 255, g * L / 255, b * L / 255, a);
            }
        x += gl->adv;
    }
    return x - start;
}
static int textC(int cx, int y, int sz, int r, int g, int b, int chalk, const char* s) {
    return text(cx - textW(sz, s) / 2, y, sz, r, g, b, chalk, s);
}
static void copyStr(char* d, size_t n, const char* s) {     // strcpy that cuts to fit (no gcc truncation warnings)
    size_t l = strlen(s);
    if (l >= n) l = n - 1;
    memcpy(d, s, l); d[l] = 0;
}
// Word wrap into up to maxLines lines of at most maxW pixels; returns the line count
static int wrap(const char* s, int sz, int maxW, char out[][64], int maxLines) {
    int n = 0;
    char line[64] = "";
    while (*s && n < maxLines) {
        while (*s == ' ') s++;
        char word[48]; int k = 0;
        while (*s && *s != ' ' && k < 47) word[k++] = *s++;
        word[k] = 0;
        if (!k) break;
        char test[112];
        snprintf(test, sizeof test, "%s%s%s", line, line[0] ? " " : "", word);
        if (textW(sz, test) <= maxW || !line[0]) {
            copyStr(line, sizeof line, test);
        } else {
            snprintf(out[n++], 64, "%s", line);
            snprintf(line, sizeof line, "%s", word);
        }
    }
    if (line[0] && n < maxLines) snprintf(out[n++], 64, "%s", line);
    return n;
}

// ===================================================================
//  Backgrounds
// ===================================================================
static void chalkboard(const Area* A) {
    for (int y = A->y; y < A->y + A->h; y++)
        for (int x = A->x; x < A->x + A->w; x++) {
            unsigned h = hsh((unsigned)(x * 31 + y * 7717));
            int n = (int)(h % 9) - 4;
            put(x, y, 34 + n, 66 + n, 48 + n, 255);
        }
    fill(A->x, A->y, A->w, 3, 44, 80, 58);                         // the top edge catches the light (as the 2D art)
    for (int i = 0; i < 14; i++) {                                  // old wiped-off chalk smudges
        unsigned h = hsh((unsigned)(i * 977 + 5));
        int sx = A->x + (int)(h % (unsigned)A->w), sy = A->y + 8 + (int)((h >> 9) % (unsigned)(A->h - 16));
        int len = 18 + (int)((h >> 3) % 50), th = 2 + (int)((h >> 15) % 4);
        for (int k = 0; k < len; k++)
            for (int t = 0; t < th; t++) {
                unsigned q = hsh((unsigned)(sx + k + (sy + t) * 389));
                put(sx + k, sy + t + (k * (int)((h >> 20) % 3) / 40), 120, 150, 130, (int)(q % 18) + 6);
            }
    }
    for (int x = A->x; x < A->x + A->w; x++) { put(x, A->y + A->h - 1, 26, 52, 38, 255); put(x, A->y + A->h - 2, 30, 58, 42, 255); }
}
static void chalkLine(int x, int y, int len) {
    for (int k = 0; k < len; k++) {
        unsigned q = hsh((unsigned)(x + k + y * 131));
        int a = 120 + (int)(q % 120);
        put(x + k, y, 235, 240, 228, a);
        if (q % 3) put(x + k, y + 1, 235, 240, 228, a / 2);
    }
}
static void corkPlanks(const Area* A) {
    for (int y = A->y; y < A->y + A->h; y++)
        for (int x = A->x; x < A->x + A->w; x++) {
            unsigned h = hsh((unsigned)(x * 13 + y * 5153));
            int n = (int)(h % 11) - 5;
            int grain = ((x + (y - A->y) / 47 * 61) / 9 + (int)(hsh((unsigned)((y - A->y) / 47 * 17 + (y % 47) / 3)) % 3)) % 7 == 0 ? -8 : 0;
            put(x, y, 168 + n + grain, 128 + n + grain, 82 + n / 2 + grain, 255);
        }
    for (int i = 1; i < 4; i++) {                                    // plank seams like the 2D board
        int y = A->y + i * A->h / 4;
        fill(A->x, y, A->w, 2, 148, 110, 68);
        fill(A->x, y + 2, A->w, 1, 182, 142, 94);
    }
}
static void woodSign(const Area* A, int tone) {
    int br = 120 + tone, bg = 86 + tone, bb = 52 + tone / 2;
    for (int y = A->y; y < A->y + A->h; y++)
        for (int x = A->x; x < A->x + A->w; x++) {
            unsigned h = hsh((unsigned)(x * 3 + y * 9029));
            int n = (int)(h % 9) - 4;
            int grain = ((x / 6 + (int)(hsh((unsigned)(y / 2 + A->x)) % 4)) % 9 == 0) ? -10 : 0;
            put(x, y, br + n + grain, bg + n + grain, bb + n + grain, 255);
        }
    for (int k = 1; k < 3; k++) fill(A->x, A->y + k * A->h / 3, A->w, 1, br - 30, bg - 26, bb - 18);   // plank seams
    for (int t = 0; t < 3; t++) {                                    // dark frame
        fill(A->x + t, A->y + t, A->w - 2 * t, 1, 72 - t * 6, 50 - t * 4, 30 - t * 3);
        fill(A->x + t, A->y + A->h - 1 - t, A->w - 2 * t, 1, 60, 42, 26);
        fill(A->x + t, A->y + t, 1, A->h - 2 * t, 72, 50, 30);
        fill(A->x + A->w - 1 - t, A->y + t, 1, A->h - 2 * t, 60, 42, 26);
    }
    int nx[2] = { A->x + 6, A->x + A->w - 8 }, ny[2] = { A->y + 6, A->y + A->h - 8 };
    for (int i = 0; i < 2; i++)
        for (int j = 0; j < 2; j++) { fill(nx[i], ny[j], 3, 3, 200, 200, 210); put(nx[i], ny[j], 250, 250, 255, 255); }
}
static void paw(int x, int y, int r, int g, int b) {
    disc(x, y + 3, 4, r, g, b, 255);
    disc(x - 5, y - 3, 2, r, g, b, 255); disc(x - 2, y - 6, 2, r, g, b, 255);
    disc(x + 2, y - 6, 2, r, g, b, 255); disc(x + 5, y - 3, 2, r, g, b, 255);
}

// ===================================================================
//  Stats Board: chalk on the green board
// ===================================================================
// The board without its writing is painted once and kept (V1.5.3): the play-time clocks tick
// every second, and repainting the whole chalkboard (noise, smudges) each time made the CPU
// time jump up and down while you stood at the board. Now only the lines that changed are
// wiped back to the clean board and written again.
#define STAT_DY 37                       // from one row of stats to the next
static uint32_t statsBg[384 * 184], questBg[384 * 188];   // = AREA[BOARD_STATS] / AREA[BOARD_QUEST] sizes
static int statsBgPerCol = -1;
static bool questBgReady;
static void saveBg(const Area* A, uint32_t* bg) {
    for (int y = 0; y < A->h; y++) memcpy(&bg[y * A->w], &pix[(A->y + y) * BOARDS_TEX_W + A->x], sizeof(uint32_t) * (size_t)A->w);
}
static void restoreBg(const Area* A, const uint32_t* bg, int x, int y, int w, int h) {   // (x, y) in the texture
    if (x < A->x) { w -= A->x - x; x = A->x; }
    if (y < A->y) { h -= A->y - y; y = A->y; }
    if (x + w > A->x + A->w) w = A->x + A->w - x;
    if (y + h > A->y + A->h) h = A->y + A->h - y;
    for (int r = 0; r < h; r++)
        memcpy(&pix[(y + r) * BOARDS_TEX_W + x], &bg[(y + r - A->y) * A->w + (x - A->x)], sizeof(uint32_t) * (size_t)(w > 0 ? w : 0));
}
static int statsPerCol(const BoardsInput* in) {
    int n = in->nStats > BOARD_MAX_STATS ? BOARD_MAX_STATS : in->nStats;
    int perCol = (n + 1) / 2;
    return perCol < 1 ? 1 : perCol;
}
static void statsBase(int perCol) {                  // the clean board: chalk, title, underline, divider
    const Area* A = &AREA[BOARD_STATS];
    clip = *A;
    chalkboard(A);
    textC(A->x + A->w / 2, A->y + 5, SZ18, 244, 244, 236, 1, "STATS BOARD");
    chalkLine(A->x + 110, A->y + 30, 164);
    for (int y = A->y + 38; y < A->y + 34 + perCol * STAT_DY - 4; y += 2) {   // dotted divider between the columns
        unsigned q = hsh((unsigned)y * 7u);
        put(A->x + 192, y, 220, 230, 220, 60 + (int)(q % 70));
    }
    saveBg(A, statsBg);
    statsBgPerCol = perCol;
}
// Where stat i sits: its name with the number, bigger, under it. The board in town is small and
// you read it from a few steps away. The writing stays inside [x - 2, x + 176) x [y - 1, y + STAT_DY - 1)
static void statPos(int perCol, int i, int* x0, int* y) {
    const Area* A = &AREA[BOARD_STATS];
    *x0 = A->x + 12 + (i / perCol) * 186; *y = A->y + 34 + (i % perCol) * STAT_DY;
}
static void statLine(int perCol, int i, const BoardStat* s) {
    int x0, y;
    statPos(perCol, i, &x0, &y);
    textC(x0 + 87, y, SZ14, 196, 226, 206, 1, s->label);
    int vs = SZ22;                                            // a long number writes smaller
    while (vs > SZ10 && textW(vs, s->value) > 170) vs--;
    if (s->gold) textC(x0 + 87, y + 14, vs, 252, 232, 140, 1, s->value);
    else         textC(x0 + 87, y + 14, vs, 252, 252, 244, 1, s->value);
}
static void statsFoot(const BoardsInput* in) {
    const Area* A = &AREA[BOARD_STATS];
    if (in->statsFoot[0]) textC(A->x + A->w / 2, A->y + A->h - 17, SZ10, 168, 200, 182, 1, in->statsFoot);
}
static void paintStats(const BoardsInput* in) {
    const Area* A = &AREA[BOARD_STATS];
    int perCol = statsPerCol(in);
    if (perCol != statsBgPerCol) statsBase(perCol);
    else restoreBg(A, statsBg, A->x, A->y, A->w, A->h);
    clip = *A;
    int n = in->nStats > BOARD_MAX_STATS ? BOARD_MAX_STATS : in->nStats;
    for (int i = 0; i < n; i++) statLine(perCol, i, &in->stats[i]);
    statsFoot(in);
}
// Only the lines that differ from what's on the board; *y0..*y1 = the rows touched
static void paintStatsDiff(const BoardsInput* in, const BoardsInput* was, int* y0, int* y1) {
    const Area* A = &AREA[BOARD_STATS];
    int perCol = statsPerCol(in);
    if (perCol != statsBgPerCol || in->nStats != was->nStats) {
        paintStats(in);
        if (A->y < *y0) *y0 = A->y;
        if (A->y + A->h > *y1) *y1 = A->y + A->h;
        return;
    }
    clip = *A;
    int n = in->nStats > BOARD_MAX_STATS ? BOARD_MAX_STATS : in->nStats;
    for (int i = 0; i < n; i++) {
        const BoardStat *a = &in->stats[i], *b = &was->stats[i];
        if (!strcmp(a->label, b->label) && !strcmp(a->value, b->value) && a->gold == b->gold) continue;
        int x0, y;
        statPos(perCol, i, &x0, &y);
        restoreBg(A, statsBg, x0 - 2, y - 1, 178, STAT_DY);
        statLine(perCol, i, a);
        if (y - 1 < *y0) *y0 = y - 1;
        if (y - 1 + STAT_DY > *y1) *y1 = y - 1 + STAT_DY;
    }
    if (strcmp(in->statsFoot, was->statsFoot)) {
        int y = A->y + A->h - 17;
        restoreBg(A, statsBg, A->x, y, A->w, 15);
        statsFoot(in);
        if (y < *y0) *y0 = y;
        if (y + 15 > *y1) *y1 = y + 15;
    }
}

// ===================================================================
//  Quest Board: three notes pinned to the cork planks
// ===================================================================
static void note(int x, int y, int w, int h, const BoardQuest* q, int idx) {
    fillA(x + 3, y + 3, w, h, 70, 48, 28, 150);                     // shadow
    for (int yy = y; yy < y + h; yy++)                               // paper, a bit uneven
        for (int xx = x; xx < x + w; xx++) {
            unsigned hh = hsh((unsigned)(xx * 17 + yy * 3301));
            int n = (int)(hh % 7) - 3;
            int edge = (yy > y + h - 6) ? -14 : 0;
            put(xx, yy, 236 + n + edge, 224 + n + edge, 190 + n + edge, 255);
        }
    // heading strip: red = open, green = ready, grey = done
    int hr = 170, hg = 62, hb = 50;
    const char* head = "QUEST";
    if (q->state == 1) { hr = 64; hg = 150; hb = 72; head = "READY!"; }
    if (q->state == 2) { hr = 130; hg = 128; hb = 120; head = "DONE"; }
    fill(x + 6, y + 9, w - 12, 15, hr, hg, hb);
    char hd[24];
    snprintf(hd, sizeof hd, "%s %d", head, idx + 1);
    if (q->state != 0) snprintf(hd, sizeof hd, "%s", head);
    textC(x + w / 2, y + 9, SZ12, 255, 250, 235, 0, hd);
    if (q->hasOre) {                                                 // the ore you need, as a swatch
        fill(x + w - 20, y + 11, 11, 11, 40, 30, 20);
        fill(x + w - 19, y + 12, 9, 9, q->ore[0], q->ore[1], q->ore[2]);
        put(x + w - 18, y + 13, 255, 255, 255, 160);
    }
    disc(x + w / 2, y + 3, 4, 200, 36, 36, 255);                     // red pin
    put(x + w / 2 - 1, y + 1, 255, 160, 150, 255);

    char lines[3][64];
    int nl = wrap(q->text, SZ13, w - 14, lines, 3);
    for (int i = 0; i < nl; i++) textC(x + w / 2, y + 30 + i * 16, SZ13, q->state == 2 ? 130 : 62, q->state == 2 ? 120 : 46, q->state == 2 ? 108 : 34, 0, lines[i]);

    // progress bar
    int bx = x + 8, by = y + 84, bw = w - 16;
    fill(bx - 1, by - 1, bw + 2, 11, 96, 72, 50);
    fill(bx, by, bw, 9, 150, 128, 100);
    float f = q->frac < 0 ? 0 : q->frac > 1 ? 1 : q->frac;
    int fw = (int)(bw * f + 0.5f);
    if (q->state >= 1) fill(bx, by, fw, 9, 110, 200, 100);
    else               fill(bx, by, fw, 9, 90, 160, 220);
    if (fw > 0) fillA(bx, by, fw, 2, 255, 255, 255, 70);
    textC(x + w / 2, y + 96, SZ11, 88, 68, 50, 0, q->count);

    // reward
    textC(x + w / 2, y + 112, SZ10, 120, 96, 70, 0, "Reward");
    nl = wrap(q->reward, SZ12, w - 12, lines, 2);
    for (int i = 0; i < nl; i++) textC(x + w / 2, y + 124 + i * 14, SZ12, 40, 110, 50, 0, lines[i]);

    if (q->state == 1) {                                              // gold "claim me" tab
        fill(x + 12, y + h - 22, w - 24, 16, 120, 80, 20);
        fill(x + 13, y + h - 21, w - 26, 14, 240, 196, 70);
        textC(x + w / 2, y + h - 22, SZ12, 90, 50, 10, 0, "Claim me!");
    } else if (q->state == 2) {                                       // stamped
        int sx = x + 14, sy = y + h - 24, sw = w - 28;
        for (int t = 0; t < 2; t++) {
            fillA(sx + t, sy + t, sw - 2 * t, 1, 180, 50, 40, 200);
            fillA(sx + t, sy + 17 - t, sw - 2 * t, 1, 180, 50, 40, 200);
            fillA(sx + t, sy + t, 1, 18 - 2 * t, 180, 50, 40, 200);
            fillA(sx + sw - 1 - t, sy + t, 1, 18 - 2 * t, 180, 50, 40, 200);
        }
        textC(x + w / 2, sy + 1, SZ12, 180, 50, 40, 0, "CLAIMED");
    }
}
// The board is painted a piece at a time: all of it at once takes longer than two frames. Pieces 0..2 = a note and
// the cork around it, QP_FOOT = the line under them
enum { QP_FOOT = 3, QP_NUM };
static Area questPart(int k) {
    const Area* A = &AREA[BOARD_QUEST];
    if (k == QP_FOOT) return (Area){ A->x, A->y + A->h - 16, A->w, 16 };
    return (Area){ A->x + (k ? 5 + k * 125 : 0), A->y, k == 0 ? 130 : k == 1 ? 125 : A->w - 255, A->h - 16 };
}
static void paintQuestPart(const BoardsInput* in, int k) {
    const Area* A = &AREA[BOARD_QUEST];
    if (!questBgReady) { clip = *A; corkPlanks(A); saveBg(A, questBg); questBgReady = true; }   // painted once, then copied
    clip = questPart(k);
    restoreBg(A, questBg, clip.x, clip.y, clip.w, clip.h);
    int n = in->nQuests > 3 ? 3 : in->nQuests;
    if (k < n) note(A->x + 8 + k * 125, A->y + 7 + (k == 1 ? 4 : 0), 118, 160, &in->quests[k], k);
    if (k == QP_FOOT && n > 1) fillA(A->x + 8 + 125 + 3, A->y + 7 + 4 + 3, 118, 160, 70, 48, 28, 150);     // (the end of the middle note's shadow)
    if (n == 0) textC(A->x + A->w / 2, A->y + A->h / 2 - 8, SZ16, 80, 56, 34, 0, "No quests today");
    if (in->questFoot[0]) {
        int w = textW(SZ10, in->questFoot) + 12;
        fillA(A->x + A->w / 2 - w / 2, A->y + A->h - 15, w, 13, 70, 48, 28, 170);
        textC(A->x + A->w / 2, A->y + A->h - 16, SZ10, 250, 236, 200, 0, in->questFoot);
    }
}

// The Big Job: a royal contract - parchment with a gold border, a purple title band and a wax seal
// A Star Shard, the same cut as the 3D one (shard3d.c): R up, R * 1.28 down, a heart of gold.
// wax: pressed into the seal instead, all in r, g, b
static void starShape(int cx, int cy, int R_, int r, int g, int b, bool wax) {
    float R = R_ + 0.4f, W = R * 0.78f;
    for (int dy = -R_; dy <= R_ * 13 / 10; dy++)
        for (int dx = -R_; dx <= R_; dx++) {
            float ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy, H = dy > 0 ? R * 1.28f : R, nx = R * 0.24f, ny = R * 0.27f;
            // under the edge from the tip of this arm to the notch beside it
            if (ax * ny < ay * nx ? ax * (H - ny) > nx * (H - ay) : ay * (W - nx) > ny * (W - ax)) continue;
            int l = wax ? (dx < 0) == (dy < 0) ? 24 : -18 : (dx > 0) + (dy > 0);       // which way the facet looks
            static const unsigned char CUT[3][3] = { { 206, 160, 255 }, { 158, 98, 236 }, { 102, 52, 184 } };
            if (wax) put(cx + dx, cy + dy, r + l, g + l, b + l, 255);
            else if (ax + ay <= R_ * 0.22f) put(cx + dx, cy + dy, 255, 222, 110, 255);
            else if (ax + ay <= R_ * 0.40f) put(cx + dx, cy + dy, 255, 160, 206, 255);
            else if (dy < 0 && ay > R * 0.75f) put(cx + dx, cy + dy, r, g, b, 255);        // the bright top
            else put(cx + dx, cy + dy, CUT[l][0], CUT[l][1], CUT[l][2], 255);
        }
}
static void paintBigJob(const BoardsInput* in) {
    const Area* A = &AREA[BOARD_BIGJOB];
    const BoardQuest* q = &in->big;
    int x0 = A->x, y0 = A->y, w = A->w, h = A->h, cx = x0 + w / 2;
    clip = *A;
    for (int y = y0; y < y0 + h; y++)
        for (int x = x0; x < x0 + w; x++) {
            unsigned hh = hsh((unsigned)(x * 23 + y * 4409));
            int dx = x - cx, dy = y - (y0 + h / 2), n = (int)(hh % 7) - 3 - (dx * dx * 26 / (w * w / 4) + dy * dy * 22 / (h * h / 4));
            put(x, y, 246 + n, 232 + n, 196 + n, 255);
        }
    for (int t = 0; t < 2; t++) {                                        // double gold border
        int in_ = t ? 6 : 2, th = t ? 1 : 3;
        fill(x0 + in_, y0 + in_, w - 2 * in_, th, 206, 158, 62);
        fill(x0 + in_, y0 + h - in_ - th, w - 2 * in_, th, 168, 122, 44);
        fill(x0 + in_, y0 + in_, th, h - 2 * in_, 206, 158, 62);
        fill(x0 + w - in_ - th, y0 + in_, th, h - 2 * in_, 168, 122, 44);
    }
    fill(x0 + 8, y0 + 8, w - 16, 20, 96, 48, 142);                       // title band
    fill(x0 + 8, y0 + 8, w - 16, 2, 136, 80, 186);
    fill(x0 + 8, y0 + 26, w - 16, 2, 66, 30, 102);
    textC(cx, y0 + 9, SZ14, 255, 226, 130, 0, "BIG JOB");
    starShape(x0 + 19, y0 + 17, 7, 246, 234, 255, false);
    starShape(x0 + w - 20, y0 + 17, 7, 246, 234, 255, false);
    if (!in->bigTitle[0]) return;                                        // (not rolled yet)
    textC(cx, y0 + 31, SZ13, 120, 56, 160, 0, in->bigTitle);
    fill(x0 + 22, y0 + 49, w - 44, 1, 190, 150, 90);
    char lines[3][64];
    bool done = q->state == 2;
    int nl = wrap(q->text, SZ13, w - 22, lines, 3), ty = y0 + 53 + (3 - nl) * 8;
    for (int i = 0; i < nl; i++) textC(cx, ty + i * 16, SZ13, done ? 140 : 62, done ? 126 : 44, done ? 110 : 34, 0, lines[i]);
    int bx = x0 + 13, by = y0 + 107, bw = w - 26;
    fill(bx - 1, by - 1, bw + 2, 12, 96, 66, 40);
    fill(bx, by, bw, 10, 156, 132, 100);
    float f = q->frac < 0 ? 0 : q->frac > 1 ? 1 : q->frac;
    int fw = (int)(bw * f + 0.5f);
    if (q->state) fill(bx, by, fw, 10, 110, 200, 100); else fill(bx, by, fw, 10, 170, 104, 232);
    if (fw > 0) fillA(bx, by, fw, 3, 255, 255, 255, 80);
    textC(cx, y0 + 119, SZ11, 96, 72, 50, 0, q->count);
    textC(cx, y0 + 135, SZ14, 40, 116, 52, 0, q->reward);
    int shardW = textW(SZ12, in->bigShards);
    textC(cx + 7, y0 + 152, SZ12, 116, 58, 166, 0, in->bigShards);
    if (shardW > 0) starShape(cx - shardW / 2 - 3, y0 + 159, 6, 176, 122, 240, false);
    if (q->state == 1) {                                                 // gold ribbon
        fill(x0 + 12, y0 + h - 34, w - 24, 20, 122, 80, 18);
        fill(x0 + 13, y0 + h - 33, w - 26, 18, 244, 200, 76);
        fill(x0 + 13, y0 + h - 33, w - 26, 2, 255, 236, 160);
        textC(cx, y0 + h - 33, SZ14, 96, 54, 12, 0, "Claim it!");
    } else if (q->state == 2) {
        int sx = x0 + 20, sy = y0 + h - 34, sw = w - 40;
        for (int t = 0; t < 2; t++) {
            fillA(sx + t, sy + t, sw - 2 * t, 1, 180, 50, 40, 210); fillA(sx + t, sy + 19 - t, sw - 2 * t, 1, 180, 50, 40, 210);
            fillA(sx + t, sy + t, 1, 20 - 2 * t, 180, 50, 40, 210); fillA(sx + sw - 1 - t, sy + t, 1, 20 - 2 * t, 180, 50, 40, 210);
        }
        textC(cx, sy + 2, SZ13, 180, 50, 40, 0, "CLAIMED");
    } else {                                                             // wax seal + days left
        text(x0 + 13, y0 + h - 30, SZ12, 140, 96, 56, 0, in->bigFoot);
        int sx = x0 + w - 24, sy = y0 + h - 24;
        disc(sx + 1, sy + 1, 12, 90, 40, 30, 120);
        disc(sx, sy, 11, 150, 34, 44, 255);
        disc(sx, sy, 8, 186, 48, 58, 255);
        starShape(sx, sy - 1, 6, 236, 150, 150, true);
    }
}

// ===================================================================
//  Signs
// ===================================================================
static void paintSigns(void) {
    const Area* A;
    A = &AREA[SIGN_SHOP]; clip = *A;
    woodSign(A, 0);
    textC(A->x + A->w / 2, A->y + 7, SZ22, 252, 214, 96, 0, "THE SHOP");
    textC(A->x + A->w / 2, A->y + 38, SZ12, 236, 220, 190, 0, "Upgrades  -  Pickaxes  -  Est. Floor 1");

    A = &AREA[SIGN_WARD]; clip = *A;
    woodSign(A, -10);
    textC(A->x + A->w / 2, A->y + 10, SZ15, 252, 214, 96, 0, "WARDROBE");

    A = &AREA[SIGN_UPGRADES]; clip = *A;
    woodSign(A, -4);
    textC(A->x + A->w / 2, A->y + 7, SZ14, 252, 214, 96, 0, "UPGRADES");
    A = &AREA[SIGN_PICKAXES]; clip = *A;
    woodSign(A, -4);
    textC(A->x + A->w / 2, A->y + 7, SZ14, 252, 214, 96, 0, "PICKAXES");
    A = &AREA[SIGN_EXIT]; clip = *A;
    woodSign(A, -20);
    textC(A->x + A->w / 2, A->y + 6, SZ15, 140, 236, 140, 0, "EXIT");
}

// ===================================================================
//  The Shop's signs, per world (boardsSetShopWorld)
// ===================================================================
static bool painted;                               // (defined again below, with the updates)
static int shopSignWorld = 0;
static char shopSignName[32] = "THE SHOP", shopSignMotto[64] = "Upgrades  -  Pickaxes  -  Est. Floor 1";

static void ironPlate(const Area* A) {             // Crimson: hammered iron, a hot glowing lower edge, rivets
    for (int y = A->y; y < A->y + A->h; y++)
        for (int x = A->x; x < A->x + A->w; x++) {
            unsigned h = hsh((unsigned)(x * 5 + y * 7349));
            int n = (int)(h % 11) - 5;
            int dent = (hsh((unsigned)((x / 5) * 131 + (y / 5) * 977)) % 7 == 0) ? 8 : 0;   // hammer marks
            float t = (float)(y - A->y) / (float)A->h;
            int heat = t > 0.6f ? (int)((t - 0.6f) * 2.5f * 70) : 0;                       // the forge heats the bottom
            put(x, y, 58 + n + dent + heat, 52 + n + dent + heat / 3, 56 + n + dent - heat / 3, 255);
        }
    for (int x = A->x; x < A->x + A->w; x++) {
        unsigned q = hsh((unsigned)x * 17u);
        put(x, A->y + A->h - 4, 255, 120 + (int)(q % 60), 30, 200);                      // glowing seam
        put(x, A->y + A->h - 5, 255, 90, 20, 90);
    }
    for (int t = 0; t < 3; t++) {
        fill(A->x + t, A->y + t, A->w - 2 * t, 1, 96 - t * 14, 90 - t * 14, 94 - t * 14);
        fill(A->x + t, A->y + A->h - 1 - t, A->w - 2 * t, 1, 26, 22, 24);
        fill(A->x + t, A->y + t, 1, A->h - 2 * t, 80, 74, 78);
        fill(A->x + A->w - 1 - t, A->y + t, 1, A->h - 2 * t, 30, 26, 28);
    }
    for (int i = 0; i < 2; i++)
        for (int j = 0; j < 2; j++) {
            int cx = i ? A->x + A->w - 8 : A->x + 7, cy = j ? A->y + A->h - 8 : A->y + 7;
            disc(cx, cy, 3, 34, 30, 32, 255); disc(cx, cy, 2, 120, 112, 116, 255); put(cx - 1, cy - 1, 220, 214, 220, 255);
        }
}
static void frostWood(const Area* A) {             // Frost: grey frosted planks, a snow cap, icicles
    for (int y = A->y; y < A->y + A->h; y++)
        for (int x = A->x; x < A->x + A->w; x++) {
            unsigned h = hsh((unsigned)(x * 3 + y * 9029));
            int n = (int)(h % 9) - 4;
            int grain = ((x / 6 + (int)(hsh((unsigned)(y / 2 + A->x)) % 4)) % 9 == 0) ? -10 : 0;
            int edge = x - A->x < y - A->y ? x - A->x : y - A->y;
            int e2 = A->x + A->w - 1 - x; if (e2 < edge) edge = e2;
            int e3 = A->y + A->h - 1 - y; if (e3 < edge) edge = e3;
            int frost = edge < 10 ? (10 - edge) * 9 : 0;                                  // frost creeps in from the edges
            if (h % 23 == 0) frost += 60;
            put(x, y, 102 + n + grain + frost, 92 + n + grain + frost, 88 + n + grain + frost * 6 / 5, 255);
        }
    for (int k = 1; k < 3; k++) fill(A->x, A->y + k * A->h / 3, A->w, 1, 72, 66, 70);
    for (int t = 0; t < 2; t++) {
        fill(A->x + t, A->y + A->h - 1 - t, A->w - 2 * t, 1, 56, 52, 60);
        fill(A->x + t, A->y + t, 1, A->h - 2 * t, 70, 66, 74);
        fill(A->x + A->w - 1 - t, A->y + t, 1, A->h - 2 * t, 56, 52, 60);
    }
    for (int x = A->x; x < A->x + A->w; x++) {                                           // the snow cap
        int d = 3 + (int)(hsh((unsigned)(x / 4) * 7u) % 3) + ((x / 9) % 2);
        for (int y = 0; y < d; y++) put(x, A->y + y, 244 - y * 4, 248 - y * 3, 255, 255);
        put(x, A->y + d, 196, 210, 228, 255);
    }
    for (int i = 0; i < A->w / 14; i++) {                                                // icicles off the bottom edge
        unsigned h = hsh((unsigned)(i * 313 + A->x));
        int ix = A->x + 6 + i * 14 + (int)(h % 6), len = 3 + (int)((h >> 5) % 6);
        for (int k = 0; k < len; k++) {
            int w = (len - k) * 3 / len + 1;
            fill(ix - w / 2, A->y + A->h - 3 + k, w, 1, 200 + k * 4, 228, 255);
        }
    }
}
static void mossyPlank(const Area* A) {             // Fungal: dark damp wood, moss along the edges, tiny caps, spores
    for (int y = A->y; y < A->y + A->h; y++)
        for (int x = A->x; x < A->x + A->w; x++) {
            unsigned h = hsh((unsigned)(x * 3 + y * 6151));
            int n = (int)(h % 9) - 4;
            int grain = ((x / 5 + (int)(hsh((unsigned)(y / 2 + A->x)) % 4)) % 8 == 0) ? -10 : 0;
            put(x, y, 80 + n + grain, 60 + n + grain, 46 + n + grain, 255);
        }
    for (int k = 1; k < 3; k++) fill(A->x, A->y + k * A->h / 3, A->w, 1, 52, 38, 30);
    for (int t = 0; t < 2; t++) {
        fill(A->x + t, A->y + t, 1, A->h - 2 * t, 48, 36, 28);
        fill(A->x + A->w - 1 - t, A->y + t, 1, A->h - 2 * t, 44, 32, 26);
    }
    for (int x = A->x; x < A->x + A->w; x++) {                                           // moss top and bottom
        int d = 2 + (int)(hsh((unsigned)(x / 3) * 11u) % 4) + ((x / 11) % 3 == 0 ? 2 : 0);
        for (int y = 0; y < d; y++) {
            unsigned q = hsh((unsigned)(x * 41 + y));
            put(x, A->y + y, 60 + (int)(q % 30), 110 + (int)(q % 40), 44, 255);
        }
        int d2 = 1 + (int)(hsh((unsigned)(x / 4) * 29u) % 3);
        for (int y = 0; y < d2; y++) put(x, A->y + A->h - 1 - y, 64, 112, 46, 255);
    }
    for (int i = 0; i < 2; i++) {                                                        // two little mushroom clusters
        int bx = i ? A->x + A->w - 12 : A->x + 10, by = A->y + A->h - 4;
        for (int m = 0; m < 2; m++) {
            int mx = bx + (m ? 5 : 0) * (i ? -1 : 1), mh = m ? 4 : 6;
            fill(mx, by - mh, 2, mh, 230, 220, 196);
            disc(mx + 1, by - mh, m ? 2 : 3, 196, 70, 60, 255);
            put(mx, by - mh - 1, 250, 230, 220, 255);
        }
    }
    for (int i = 0; i < A->w / 9; i++) {                                                 // glowing spores
        unsigned h = hsh((unsigned)(i * 733 + A->y));
        int sx = A->x + 4 + (int)(h % (unsigned)(A->w - 8)), sy = A->y + 4 + (int)((h >> 8) % (unsigned)(A->h - 8));
        put(sx, sy, 170, 255, 200, 150); put(sx + 1, sy, 120, 220, 170, 70); put(sx, sy + 1, 120, 220, 170, 70);
    }
}
static void star4(int x, int y, int r, int R, int G, int B) {
    put(x, y, R, G, B, 255);
    for (int k = 1; k <= r; k++) {
        int a = 255 - k * 200 / (r + 1);
        put(x + k, y, R, G, B, a); put(x - k, y, R, G, B, a); put(x, y + k, R, G, B, a); put(x, y - k, R, G, B, a);
    }
}
static void starMarble(const Area* A) {            // Celestial: midnight marble, gold frame, a scatter of stars
    for (int y = A->y; y < A->y + A->h; y++)
        for (int x = A->x; x < A->x + A->w; x++) {
            unsigned h = hsh((unsigned)(x * 7 + y * 4099));
            int n = (int)(h % 7) - 3;
            float v = sinf((x - A->x) * 0.06f + (y - A->y) * 0.15f + sinf((x - A->x) * 0.021f) * 3.0f);   // marble veins
            int vein = v > 0.93f ? (int)((v - 0.93f) * 500) : 0;
            put(x, y, 26 + n + vein / 2, 30 + n + vein / 2, 70 + n + vein, 255);
        }
    for (int i = 0; i < A->w / 6; i++) {
        unsigned h = hsh((unsigned)(i * 571 + A->x * 3));
        int sx = A->x + 5 + (int)(h % (unsigned)(A->w - 10)), sy = A->y + 5 + (int)((h >> 9) % (unsigned)(A->h - 10));
        if (h % 9 == 0) star4(sx, sy, 2, 255, 250, 220);
        else put(sx, sy, 220, 226, 255, 120 + (int)(h % 120));
    }
    for (int t = 0; t < 3; t++) {
        int r = t == 1 ? 236 : 168, g = t == 1 ? 196 : 124, b = t == 1 ? 96 : 44;
        fill(A->x + t, A->y + t, A->w - 2 * t, 1, r, g, b);
        fill(A->x + t, A->y + A->h - 1 - t, A->w - 2 * t, 1, r, g, b);
        fill(A->x + t, A->y + t, 1, A->h - 2 * t, r, g, b);
        fill(A->x + A->w - 1 - t, A->y + t, 1, A->h - 2 * t, r, g, b);
    }
    for (int i = 0; i < 2; i++)
        for (int j = 0; j < 2; j++)
            star4(i ? A->x + A->w - 7 : A->x + 6, j ? A->y + A->h - 7 : A->y + 6, 3, 255, 226, 130);
}
static void shopBg(const Area* A, int world, int tone) {
    switch (world) {
    case 1: ironPlate(A); break;
    case 2: frostWood(A); break;
    case 3: mossyPlank(A); break;
    case 4: starMarble(A); break;
    default: woodSign(A, tone); break;
    }
}
// title / small-text / exit colors per world
static const unsigned char SHOP_INK[5][3][3] = {
    { { 252, 214,  96 }, { 236, 220, 190 }, { 140, 236, 140 } },
    { { 255, 172,  64 }, { 236, 206, 180 }, { 255, 210, 120 } },
    { { 226, 244, 255 }, { 190, 222, 246 }, { 170, 236, 255 } },
    { { 184, 255, 150 }, { 232, 220, 176 }, { 160, 255, 210 } },
    { { 255, 222, 120 }, { 210, 220, 255 }, { 200, 230, 255 } },
};
static int fitSz(int sz, int minSz, int maxW, const char* s) {
    while (sz > minSz && textW(sz, s) > maxW) sz--;
    return sz;
}
static void paintShopSigns(void) {
    int w = shopSignWorld;
    const unsigned char (*ink)[3] = SHOP_INK[w];
    const Area* A;
    A = &AREA[SIGN_SHOP]; clip = *A;
    shopBg(A, w, 0);
    int sz = fitSz(SZ22, SZ14, A->w - 28, shopSignName);
    textC(A->x + A->w / 2, A->y + 7 + (SZ22 - sz), sz, ink[0][0], ink[0][1], ink[0][2], 0, shopSignName);
    sz = fitSz(SZ12, SZ9, A->w - 24, shopSignMotto);
    textC(A->x + A->w / 2, A->y + 38, sz, ink[1][0], ink[1][1], ink[1][2], 0, shopSignMotto);

    A = &AREA[SIGN_UPGRADES]; clip = *A;
    shopBg(A, w, -4);
    textC(A->x + A->w / 2, A->y + 7, SZ14, ink[0][0], ink[0][1], ink[0][2], 0, "UPGRADES");
    A = &AREA[SIGN_PICKAXES]; clip = *A;
    shopBg(A, w, -4);
    textC(A->x + A->w / 2, A->y + 7, SZ14, ink[0][0], ink[0][1], ink[0][2], 0, w >= 3 ? "DRILLS" : "PICKAXES");
    A = &AREA[SIGN_EXIT]; clip = *A;
    shopBg(A, w, -20);
    textC(A->x + A->w / 2, A->y + 6, SZ15, ink[2][0], ink[2][1], ink[2][2], 0, "EXIT");

    // Willow's Pet Corner: over the arch (with the pen's own name, as in her menu), and the signpost on the plaza
    static const char* const PEN[5] = { "The Meadow Pen", "The Ember Den", "The Frost Kennel", "The Mushroom Burrow", "The Star Nursery" };
    A = &AREA[SIGN_PETS]; clip = *A;
    shopBg(A, w, 6);
    textC(A->x + A->w / 2, A->y + 9, SZ22, ink[0][0], ink[0][1], ink[0][2], 0, "PET CORNER");
    textC(A->x + A->w / 2, A->y + 38, SZ14, ink[1][0], ink[1][1], ink[1][2], 0, PEN[w]);
    paw(A->x + 24, A->y + 31, ink[2][0], ink[2][1], ink[2][2]);
    paw(A->x + A->w - 24, A->y + 31, ink[2][0], ink[2][1], ink[2][2]);
    A = &AREA[SIGN_PETARROW]; clip = *A;
    shopBg(A, w, 0);
    text(A->x + 62, A->y + 10, SZ16, ink[0][0], ink[0][1], ink[0][2], 0, "PETS");
    {   // arrow on the left, pointing left: west, down the alley behind the Shop
        int ax = A->x + 26, ay = A->y + 20;
        fill(ax, ay - 3, 24, 6, ink[1][0], ink[1][1], ink[1][2]);
        for (int k = 0; k < 10; k++) fill(ax - 1 - k, ay - 10 + k, 1, 21 - 2 * k, ink[1][0], ink[1][1], ink[1][2]);
    }

    // the board over the door in town: the name on two lines
    A = &AREA[SIGN_SHOPFRONT]; clip = *A;
    shopBg(A, w, 0);
    char lines[2][64];
    sz = SZ16;
    int nl;
    for (;;) {
        nl = wrap(shopSignName, sz, A->w - 16, lines, 2);
        bool ok = nl <= 2 && textW(sz, lines[0]) <= A->w - 16 && (nl < 2 || textW(sz, lines[1]) <= A->w - 16);
        if (ok || sz == SZ11) break;
        sz--;
    }
    int lh = sz == SZ16 ? 21 : 18, y = A->y + (A->h - nl * lh) / 2 - 1;
    for (int i = 0; i < nl; i++) textC(A->x + A->w / 2, y + i * lh, sz, ink[0][0], ink[0][1], ink[0][2], 0, lines[i]);
}

bool boardsSetShopWorld(int world, const char* name, const char* motto, int* y0, int* y1) {
    if (!painted) boardsInit();
    if (world < 0 || world > 4) world = 0;
    if (world == shopSignWorld && !strcmp(name, shopSignName) && !strcmp(motto, shopSignMotto)) return false;
    shopSignWorld = world;
    copyStr(shopSignName, sizeof shopSignName, name);
    copyStr(shopSignMotto, sizeof shopSignMotto, motto);
    paintShopSigns();
    if (y0) *y0 = AREA[SIGN_PETARROW].y;                              // rows 40..508 hold all of them
    if (y1) *y1 = AREA[SIGN_PETS].y + AREA[SIGN_PETS].h;
    return true;
}

// The sign over the cave mouth: "<WORLD>" over "CAVE", repainted when the world changes
static char caveSignName[24] = "HAVEN";
static int  caveSignWorld;
static void paintCaveSign(void) {
    // each world's own: planks / charred stone with ember letters / an ice slab / bark with a glowing edge / midnight and gold
    static const struct { unsigned char lo[3], hi[3], rimA[3], rimB[3], name[3], sub[3]; } W[5] = {
        { { 120, 86, 52 }, { 130, 94, 58 }, { 72, 50, 30 }, { 60, 42, 26 }, { 252, 214, 96 }, { 236, 220, 190 } },
        { { 30, 20, 26 }, { 58, 40, 46 }, { 186, 150, 118 }, { 120, 88, 70 }, { 255, 156, 48 }, { 255, 214, 170 } },
        { { 46, 104, 172 }, { 86, 156, 214 }, { 236, 248, 255 }, { 158, 206, 240 }, { 255, 255, 255 }, { 206, 238, 255 } },
        { { 62, 44, 52 }, { 96, 72, 72 }, { 150, 240, 150 }, { 84, 170, 108 }, { 206, 255, 176 }, { 255, 196, 232 } },
        { { 30, 22, 74 }, { 60, 46, 126 }, { 250, 206, 96 }, { 176, 112, 36 }, { 255, 236, 170 }, { 214, 210, 255 } },
    };
    const Area* A = &AREA[SIGN_CAVE]; clip = *A;
    int w = caveSignWorld < 0 || caveSignWorld > 4 ? 0 : caveSignWorld;
    if (w == 0) woodSign(A, 0);
    else {
        for (int y = 0; y < A->h; y++) for (int x = 0; x < A->w; x++) {
            int n = (int)(hsh((unsigned)((x / 3) * 71 + (y / 3) * 9029 + w)) % 100), slant = w == 2 ? (x + y * 2) / 22 % 3 * 26 : w == 3 ? (int)(hsh((unsigned)(y / 3 * 131 + x / 14)) % 60) : 0;
            int k = (n * (w == 4 ? 30 : 55)) / 100 + slant;
            if (k > 100) k = 100;
            int c[3];
            for (int i = 0; i < 3; i++) c[i] = W[w].lo[i] + (W[w].hi[i] - W[w].lo[i]) * k / 100;
            int e = x < y ? x : y, f = A->w - 1 - x < A->h - 1 - y ? A->w - 1 - x : A->h - 1 - y;
            if (f < e) e = f;
            if (e < 4) for (int i = 0; i < 3; i++) c[i] = e == 0 || e == 3 ? W[w].rimB[i] : W[w].rimA[i];
            put(A->x + x, A->y + y, c[0], c[1], c[2], 255);
        }
        if (w == 4) for (int i = 0; i < 14; i++) { unsigned h = hsh((unsigned)i * 977 + 5); put(A->x + 7 + (int)(h % 114), A->y + 7 + (int)((h >> 8) % 50), 226, 230, 255, 255); }
        for (int i = 0; i < 4; i++) {                              // studs in the corners
            int x = A->x + (i & 1 ? A->w - 11 : 7), y = A->y + (i & 2 ? A->h - 11 : 7);
            fill(x, y, 4, 4, W[w].rimB[0], W[w].rimB[1], W[w].rimB[2]); fill(x, y, 3, 3, W[w].rimA[0], W[w].rimA[1], W[w].rimA[2]);
        }
    }
    int sz = SZ18;                                    // shrink long names (CELESTIAL) to fit the plank
    while (sz > SZ12 && textW(sz, caveSignName) > A->w - 20) sz--;
    textC(A->x + A->w / 2, A->y + 6, sz, W[w].name[0], W[w].name[1], W[w].name[2], 0, caveSignName);
    textC(A->x + A->w / 2, A->y + 34, SZ16, W[w].sub[0], W[w].sub[1], W[w].sub[2], 0, "CAVE");
}

// ===================================================================
//  Updates
// ===================================================================
static BoardsInput last;
static bool painted;

static bool sameStats(const BoardsInput* a, const BoardsInput* b) {
    if (a->nStats != b->nStats || strcmp(a->statsFoot, b->statsFoot)) return false;
    for (int i = 0; i < a->nStats && i < BOARD_MAX_STATS; i++)
        if (strcmp(a->stats[i].label, b->stats[i].label) || strcmp(a->stats[i].value, b->stats[i].value) || a->stats[i].gold != b->stats[i].gold) return false;
    return true;
}
static bool sameNote(const BoardQuest* p, const BoardQuest* q) {
    return !strcmp(p->text, q->text) && !strcmp(p->reward, q->reward) && !strcmp(p->count, q->count) && p->state == q->state &&
           (int)(p->frac * 200) == (int)(q->frac * 200) && p->hasOre == q->hasOre && !memcmp(p->ore, q->ore, 3);
}
static bool sameBig(const BoardsInput* a, const BoardsInput* b) {
    return sameNote(&a->big, &b->big) && !strcmp(a->bigTitle, b->bigTitle) && !strcmp(a->bigShards, b->bigShards) && !strcmp(a->bigFoot, b->bigFoot);
}
static bool sameQuestPart(const BoardsInput* a, const BoardsInput* b, int k) {
    if (a->nQuests != b->nQuests) return false;
    return k == QP_FOOT ? !strcmp(a->questFoot, b->questFoot) : k >= a->nQuests || sameNote(&a->quests[k], &b->quests[k]);
}

void boardsInit(void) {
    memset(pix, 0, sizeof pix);
    BoardsInput empty;
    memset(&empty, 0, sizeof empty);
    paintStats(&empty);
    for (int k = 0; k < QP_NUM; k++) paintQuestPart(&empty, k);
    paintBigJob(&empty);
    paintSigns();
    paintShopSigns();
    paintCaveSign();
    last = empty;
    painted = true;
}

static bool fed;                         // the first writing goes up all at once, then a piece per call
static int  colA, colB;                  // the columns the last change touched
void boardsColumns(int* x0, int* x1) { *x0 = colA; *x1 = colB; }
static void touched(Area p, int* y0, int* y1) {
    if (p.y < *y0) *y0 = p.y;
    if (p.y + p.h > *y1) *y1 = p.y + p.h;
    if (p.x < colA) colA = p.x;
    if (p.x + p.w > colB) colB = p.x + p.w;
}
bool boardsUpdate(const BoardsInput* in, int* y0, int* y1) {
    if (!painted) boardsInit();
    int a = BOARDS_TEX_H, b = 0;
    colA = BOARDS_TEX_W; colB = 0;
    if (!sameStats(in, &last)) paintStatsDiff(in, &last, &a, &b);
    if (b) { colA = AREA[BOARD_STATS].x; colB = colA + AREA[BOARD_STATS].w; }
    bool all = !fed || in->nQuests != last.nQuests;
    fed = true;
    if (all || b == 0) {
        bool asked[QP_NUM];
        for (int k = 0; k < QP_NUM; k++) asked[k] = !sameQuestPart(in, &last, k);
        for (int k = 0; k < QP_NUM && (all || b == 0); k++) {
            if (!asked[k]) continue;
            paintQuestPart(in, k);
            touched(questPart(k), &a, &b);
            if (k == QP_FOOT) copyStr(last.questFoot, sizeof last.questFoot, in->questFoot);
            else last.quests[k] = in->quests[k];
        }
    }
    if ((all || b == 0) && !sameBig(in, &last)) {
        paintBigJob(in);
        touched(AREA[BOARD_BIGJOB], &a, &b);
        last.big = in->big;
        memcpy(last.bigTitle, in->bigTitle, sizeof last.bigTitle);
        memcpy(last.bigShards, in->bigShards, sizeof last.bigShards);
        memcpy(last.bigFoot, in->bigFoot, sizeof last.bigFoot);
    }
    if (b == 0) return false;
    last.nQuests = in->nQuests;
    memcpy(last.stats, in->stats, sizeof last.stats);
    memcpy(last.statsFoot, in->statsFoot, sizeof last.statsFoot);
    last.nStats = in->nStats;
    if (y0) *y0 = a;
    if (y1) *y1 = b;
    return true;
}

bool boardsSetCaveSign(int world, const char* name, int* y0, int* y1) {
    if (!painted) boardsInit();
    if (world == caveSignWorld && !strcmp(name, caveSignName)) return false;
    caveSignWorld = world;
    copyStr(caveSignName, sizeof caveSignName, name);
    paintCaveSign();
    if (y0) *y0 = AREA[SIGN_CAVE].y;
    if (y1) *y1 = AREA[SIGN_CAVE].y + AREA[SIGN_CAVE].h;
    return true;
}
