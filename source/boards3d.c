// Board and sign writing for the 3D town, painted on the CPU. See boards3d.h.
#include "boards3d.h"
#include "font_data.h"
#include <string.h>
#include <stdio.h>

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
static int textR(int rx, int y, int sz, int r, int g, int b, int chalk, const char* s) {
    return text(rx - textW(sz, s), y, sz, r, g, b, chalk, s);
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
static void paintStats(const BoardsInput* in) {
    const Area* A = &AREA[BOARD_STATS];
    clip = *A;
    chalkboard(A);
    textC(A->x + A->w / 2, A->y + 5, SZ18, 244, 244, 236, 1, "STATS BOARD");
    chalkLine(A->x + 110, A->y + 30, 164);
    int n = in->nStats > BOARD_MAX_STATS ? BOARD_MAX_STATS : in->nStats;
    int perCol = (n + 1) / 2;
    if (perCol < 1) perCol = 1;
    for (int i = 0; i < n; i++) {
        int col = i / perCol, row = i % perCol;
        int x0 = A->x + 12 + col * 186, y = A->y + 36 + row * 19;
        const BoardStat* s = &in->stats[i];
        text(x0, y, SZ13, 192, 220, 202, 1, s->label);
        int vs = SZ13, room = 172 - textW(SZ13, s->label) - 6;   // a long value (e.g. Rebirths + boost) writes smaller
        while (vs > SZ10 && textW(vs, s->value) > room) vs--;
        int vy = y + (SZ13 - vs);                                 // keep it on the label's baseline, roughly
        if (s->gold) textR(x0 + 172, vy, vs, 252, 232, 140, 1, s->value);
        else         textR(x0 + 172, vy, vs, 252, 252, 244, 1, s->value);
    }
    for (int y = A->y + 38; y < A->y + 36 + perCol * 19 - 4; y += 2) {   // dotted divider between the columns
        unsigned q = hsh((unsigned)y * 7u);
        put(A->x + 192, y, 220, 230, 220, 60 + (int)(q % 70));
    }
    if (in->statsFoot[0]) textC(A->x + A->w / 2, A->y + A->h - 17, SZ10, 168, 200, 182, 1, in->statsFoot);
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
        textC(x + w / 2, y + h - 22, SZ12, 90, 50, 10, 0, "A: Claim!");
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
static void paintQuests(const BoardsInput* in) {
    const Area* A = &AREA[BOARD_QUEST];
    clip = *A;
    corkPlanks(A);
    int n = in->nQuests > 3 ? 3 : in->nQuests;
    for (int i = 0; i < n; i++) note(A->x + 8 + i * 125, A->y + 7 + (i == 1 ? 4 : 0), 118, 160, &in->quests[i], i);
    if (n == 0) textC(A->x + A->w / 2, A->y + A->h / 2 - 8, SZ16, 80, 56, 34, 0, "No quests today");
    if (in->questFoot[0]) {
        int w = textW(SZ10, in->questFoot) + 12;
        fillA(A->x + A->w / 2 - w / 2, A->y + A->h - 15, w, 13, 70, 48, 28, 170);
        textC(A->x + A->w / 2, A->y + A->h - 16, SZ10, 250, 236, 200, 0, in->questFoot);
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

    A = &AREA[SIGN_PETS]; clip = *A;
    woodSign(A, 14);
    textC(A->x + A->w / 2, A->y + 10, SZ22, 255, 236, 200, 0, "PET CORNER");
    textC(A->x + A->w / 2, A->y + 40, SZ11, 250, 220, 170, 0, "Adopt a digging buddy!");
    paw(A->x + 22, A->y + 30, 250, 220, 170);
    paw(A->x + A->w - 22, A->y + 30, 250, 220, 170);

    A = &AREA[SIGN_WARD]; clip = *A;
    woodSign(A, -10);
    textC(A->x + A->w / 2, A->y + 10, SZ15, 252, 214, 96, 0, "WARDROBE");

    A = &AREA[SIGN_PETARROW]; clip = *A;
    woodSign(A, 6);
    text(A->x + 62, A->y + 10, SZ16, 255, 240, 210, 0, "PETS");
    {   // arrow on the left, pointing left: west, down the alley behind the Shop
        int ax = A->x + 24, ay = A->y + 20;
        fill(ax, ay - 3, 26, 6, 250, 220, 170);
        for (int k = 0; k < 10; k++) fill(ax - 1 - k, ay - 10 + k, 1, 21 - 2 * k, 250, 220, 170);
    }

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

// The plank over the cave mouth: "<WORLD>" over "CAVE", repainted when the world changes
static char caveSignName[24] = "HAVEN";
static void paintCaveSign(void) {
    const Area* A = &AREA[SIGN_CAVE]; clip = *A;
    woodSign(A, 0);
    int sz = SZ18;                                    // shrink long names (CELESTIAL) to fit the plank
    while (sz > SZ12 && textW(sz, caveSignName) > A->w - 20) sz--;
    textC(A->x + A->w / 2, A->y + 6, sz, 252, 214, 96, 0, caveSignName);
    textC(A->x + A->w / 2, A->y + 34, SZ16, 236, 220, 190, 0, "CAVE");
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
static bool sameQuests(const BoardsInput* a, const BoardsInput* b) {
    if (a->nQuests != b->nQuests || strcmp(a->questFoot, b->questFoot)) return false;
    for (int i = 0; i < a->nQuests && i < 3; i++) {
        const BoardQuest *p = &a->quests[i], *q = &b->quests[i];
        if (strcmp(p->text, q->text) || strcmp(p->reward, q->reward) || strcmp(p->count, q->count) || p->state != q->state ||
            (int)(p->frac * 200) != (int)(q->frac * 200) || p->hasOre != q->hasOre || memcmp(p->ore, q->ore, 3)) return false;
    }
    return true;
}

void boardsInit(void) {
    memset(pix, 0, sizeof pix);
    BoardsInput empty;
    memset(&empty, 0, sizeof empty);
    paintStats(&empty);
    paintQuests(&empty);
    paintSigns();
    paintCaveSign();
    last = empty;
    painted = true;
}

bool boardsUpdate(const BoardsInput* in, int* y0, int* y1) {
    if (!painted) boardsInit();
    bool s = !sameStats(in, &last), q = !sameQuests(in, &last);
    if (!s && !q) return false;
    int a = BOARDS_TEX_H, b = 0;
    if (s) { paintStats(in);  if (AREA[BOARD_STATS].y < a) a = AREA[BOARD_STATS].y; if (AREA[BOARD_STATS].y + AREA[BOARD_STATS].h > b) b = AREA[BOARD_STATS].y + AREA[BOARD_STATS].h; }
    if (q) { paintQuests(in); if (AREA[BOARD_QUEST].y < a) a = AREA[BOARD_QUEST].y; if (AREA[BOARD_QUEST].y + AREA[BOARD_QUEST].h > b) b = AREA[BOARD_QUEST].y + AREA[BOARD_QUEST].h; }
    last = *in;
    if (y0) *y0 = a;
    if (y1) *y1 = b;
    return true;
}

bool boardsSetCaveSign(const char* world, int* y0, int* y1) {
    if (!painted) boardsInit();
    if (!strcmp(world, caveSignName)) return false;
    copyStr(caveSignName, sizeof caveSignName, world);
    paintCaveSign();
    if (y0) *y0 = AREA[SIGN_CAVE].y;
    if (y1) *y1 = AREA[SIGN_CAVE].y + AREA[SIGN_CAVE].h;
    return true;
}
