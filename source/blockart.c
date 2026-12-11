// Pixel-art ore blocks and mine back walls. See blockart.h / blockart_layout.h.
// The text maps (blockart_data.c, blockart_hd.c) are painted into one RGBA8 atlas:
//   left half:  16x16 slots for the bottom screen (ores 0-40, cracks 41-43), then the
//               current world's back walls (64x64, 4 per row, from y = 64)
//   right half: 32x32 HD ores + cracks for the 3D view
// The bottom-screen ores are shrunk from the HD ones, so both match.
#include "blockart.h"
#include <string.h>
#include <math.h>

#define ATLAS_W    BLOCKART_W
#define ATLAS_H    BLOCKART_H
#define SLOT_CRACK (ORE_ART_COUNT)
#define NUM_SLOTS  (ORE_ART_COUNT + 3)
#define WALL_Y0    BLOCKART_WALL_Y0
#define HD         BLOCKART_HD

static unsigned int pix[ATLAS_W * ATLAS_H];    // 0xRRGGBBAA, row 0 = top

static unsigned rgba(int r, int g, int b, int a) { return ((unsigned)r << 24) | ((unsigned)g << 16) | ((unsigned)b << 8) | (unsigned)a; }
static void put(int slot, int x, int y, int r, int g, int b, int a) {
    int px = (slot % 16) * 16 + x, py = (slot / 16) * 16 + y;
    pix[py * ATLAS_W + px] = rgba(r, g, b, a);
}
static void putHD(int slot, int x, int y, unsigned c) {
    pix[((slot / 8) * HD + y) * ATLAS_W + BLOCKART_HD_X0 + (slot % 8) * HD + x] = c;
}
static unsigned getHD(int slot, int x, int y) {
    return pix[((slot / 8) * HD + y) * ATLAS_W + BLOCKART_HD_X0 + (slot % 8) * HD + x];
}
static int clamp255(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }
static void mixc(const int* c, int pctToWhite, int mul, int* out) {   // lighten toward white, then scale (%)
    for (int i = 0; i < 3; i++) out[i] = clamp255((c[i] + (255 - c[i]) * pctToWhite / 100) * mul / 100);
}
static void blend(int* c, int r, int g, int b, int a) {
    c[0] = (c[0] * (255 - a) + r * a) / 255; c[1] = (c[1] * (255 - a) + g * a) / 255; c[2] = (c[2] * (255 - a) + b * a) / 255;
}

// ---------------------------------------------------------------------------
//  Mine sections: world -> its cave types
// ---------------------------------------------------------------------------
static const int WORLD_FIRST[5] = { SEC_TOPSOIL, SEC_ASHEN, SEC_FROST, SEC_FUNGAL, SEC_RIFT };
static const int WORLD_SECS[5]  = { 4, 6, 8, 10, 12 };
static int worldOfSection(int s) {
    int w = 4;
    while (w > 0 && s < WORLD_FIRST[w]) w--;
    return w;
}
int mineSection(int cave, int floor) {
    if (cave < 0) cave = 0;
    if (cave > 4) cave = 4;
    int band = (floor - 1) / SEC_FLOORS;
    if (band < 0) band = 0;
    if (band >= WORLD_SECS[cave]) band = WORLD_SECS[cave] - 1;
    return WORLD_FIRST[cave] + band;
}
int blockArtWallSlot(int section) {
    if (section < 0 || section >= NUM_SECTIONS) return 0;
    return section - WORLD_FIRST[worldOfSection(section)];
}
const char* mineSectionName(int section) {
    return (section >= 0 && section < NUM_SECTIONS) ? BACKWALL_ART[section].name : "";
}

// ---------------------------------------------------------------------------
//  Ores
// ---------------------------------------------------------------------------
// HD letters: 0-5 host rock, a-g ore, u v w accent, k crevice, z glint (tools/orehd_gen.py)
static int hdIndex(char ch) {
    if (ch >= '0' && ch <= '5') return ch - '0';            // 0..5
    if (ch >= 'a' && ch <= 'g') return 6 + ch - 'a';        // 6..12
    switch (ch) { case 'u': return 13; case 'v': return 14; case 'w': return 15; case 'k': return 16; default: return 17; }
}
#define HD_PAL 18

static void tintPal(int (*pal)[3], int n, int tintPct, int tr, int tg, int tb) {
    if (tintPct <= 0) return;
    for (int k = 0; k < n; k++) {                           // same as caveTint() in main.c
        int* c = pal[k];
        c[0] = (c[0] * (100 - tintPct) + tr * tintPct) / 100 * 85 / 100;
        c[1] = (c[1] * (100 - tintPct) + tg * tintPct) / 100 * 85 / 100;
        c[2] = (c[2] * (100 - tintPct) + tb * tintPct) / 100 * 85 / 100;
    }
}

static void bakeOreHD(int i, const unsigned char rgb[3], int tintPct, int tr, int tg, int tb) {
    const OreArt* art = &ORE_ART[i];
    int base[3] = { rgb[0], rgb[1], rgb[2] }, host[3] = { art->host[0], art->host[1], art->host[2] },
        acc[3] = { art->accent[0], art->accent[1], art->accent[2] };
    int pal[HD_PAL][3];
    static const int HM[6] = { 30, 48, 66, 84, 100, 100 };
    for (int k = 0; k < 6; k++) mixc(host, k == 5 ? 20 : 0, HM[k], pal[k]);
    static const int OW[7] = { 0, 0, 0, 0, 22, 45, 72 }, OM[7] = { 28, 48, 72, 100, 100, 100, 100 };
    for (int k = 0; k < 7; k++) mixc(base, OW[k], OM[k], pal[6 + k]);
    mixc(acc, 0, 60, pal[13]); mixc(acc, 0, 100, pal[14]); mixc(acc, 55, 100, pal[15]);
    mixc(host, 0, 16, pal[16]);
    pal[17][0] = 250; pal[17][1] = 250; pal[17][2] = 245;
    tintPal(pal, HD_PAL, tintPct, tr, tg, tb);
    for (int y = 0; y < HD; y++)
        for (int x = 0; x < HD; x++) {
            int c[3];
            memcpy(c, pal[hdIndex(ORE_HD[i][y][x])], sizeof c);
            if (y == 0)            blend(c, 255, 255, 255, 52);     // bevel: lit top/left, dark bottom/right
            else if (x == 0)       blend(c, 255, 255, 255, 34);
            else if (y == 1 || x == 1) blend(c, 255, 255, 255, 14);
            if (y == HD - 1)       blend(c, 0, 0, 0, 90);
            else if (x == HD - 1)  blend(c, 0, 0, 0, 70);
            putHD(i, x, y, rgba(c[0], c[1], c[2], 255));
        }
}
// The bottom screen's 15x15 version: each pixel averages its patch of the HD ore
static void shrinkOre(int i) {
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < 16; x++) {
            if (x == 15 || y == 15) { put(i, x, y, 0, 0, 0, 0); continue; }   // the 1px gap between blocks
            int x0 = x * HD / 15, x1 = (x + 1) * HD / 15, y0 = y * HD / 15, y1 = (y + 1) * HD / 15;
            int r = 0, g = 0, b = 0, n = 0;
            for (int yy = y0; yy < y1; yy++)
                for (int xx = x0; xx < x1; xx++) {
                    unsigned p = getHD(i, xx, yy);
                    r += p >> 24; g += (p >> 16) & 255; b += (p >> 8) & 255; n++;
                }
            put(i, x, y, r / n, g / n, b / n, 255);
        }
}

static void bakeCracks(void) {
    for (int s = 0; s < 3; s++) {
        for (int y = 0; y < 16; y++)
            for (int x = 0; x < 16; x++)
                put(SLOT_CRACK + s, x, y, 0, 0, 0, (x < 15 && y < 15 && CRACK_ART[s][y][x] == 'x') ? 150 : 0);
        for (int y = 0; y < HD; y++)
            for (int x = 0; x < HD; x++) {
                char ch = CRACK_HD[s][y][x];
                putHD(SLOT_CRACK + s, x, y, ch == 'x' ? rgba(10, 6, 4, 170) : ch == 'y' ? rgba(255, 255, 255, 50) : 0u);
            }
    }
}

// ---------------------------------------------------------------------------
//  Back walls of the baked world + their animation
// ---------------------------------------------------------------------------
static int bakedWorld = -1;

static void wallOrigin(int section, int* ax, int* ay) {
    int slot = blockArtWallSlot(section);
    *ax = (slot % 4) * 64;
    *ay = WALL_Y0 + (slot / 4) * 64;
}
static unsigned wallColor(const BackWallArt* w, char ch) {
    const unsigned char* pal[7] = { w->pal[0], w->pal[1], w->pal[2], w->pal[3], w->pal[4], w->glow, w->glowHi };
    int k = (ch >= '0' && ch <= '4') ? ch - '0' : ch == 'a' ? 5 : ch == 'A' ? 6 : 1;
    return rgba(pal[k][0], pal[k][1], pal[k][2], 255);
}
static void bakeWalls(int cave) {
    for (int k = 0; k < WORLD_SECS[cave]; k++) {
        int s = WORLD_FIRST[cave] + k, ax, ay;
        const BackWallArt* w = &BACKWALL_ART[s];
        wallOrigin(s, &ax, &ay);
        for (int y = 0; y < 64; y++)
            for (int x = 0; x < 64; x++) pix[(ay + y) * ATLAS_W + ax + x] = wallColor(w, w->rows[y][x]);
    }
}

// Worms (BWA_WORMS: Topsoil, Fungal Hollows): the glow squiggles ('a') in that wall
// are worms that crawl. Each squiggle is turned into a path of pixels once; the
// worm's body (half of it) then inches back and forth along its path, head first,
// and the pixels it leaves show the soil around them.
#define WORM_MAXPIX  640
#define WORM_MAX     64
typedef struct { short start, n; } WormPath;
static unsigned char wormX[WORM_MAXPIX], wormY[WORM_MAXPIX];
static unsigned int  wormBg[WORM_MAXPIX];
static WormPath      worms[WORM_MAX];
static int           nWorms, nWormPix, wormSec = -1;

static void wormsFind(int sec) {
    const BackWallArt* w = &BACKWALL_ART[sec];
    static bool used[64][64];
    memset(used, 0, sizeof used);
    nWorms = nWormPix = 0;
    wormSec = sec;
    for (int pass = 0; pass < 2; pass++)            // pass 0 starts at the ends of squiggles, pass 1 takes what's left
        for (int y0 = 0; y0 < 64; y0++)
            for (int x0 = 0; x0 < 64; x0++) {
                if (w->rows[y0][x0] != 'a' || used[y0][x0] || nWorms >= WORM_MAX) continue;
                int nb = 0;
                for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++)
                    if ((dx || dy) && w->rows[(y0 + dy) & 63][(x0 + dx) & 63] == 'a' && !used[(y0 + dy) & 63][(x0 + dx) & 63]) nb++;
                if (pass == 0 && nb > 1) continue;  // not an end
                WormPath* wp = &worms[nWorms];
                wp->start = (short)nWormPix; wp->n = 0;
                int x = x0, y = y0;
                while (nWormPix < WORM_MAXPIX) {    // walk the squiggle: straight neighbours first, then diagonals
                    used[y][x] = true;
                    wormX[nWormPix] = (unsigned char)x; wormY[nWormPix] = (unsigned char)y;
                    int cnt[8] = { 0 }; char best = '1';    // the soil under it: the commonest non-worm neighbour
                    for (int dy = -1; dy <= 1; dy++) for (int dx = -1; dx <= 1; dx++) {
                        char c = w->rows[(y + dy) & 63][(x + dx) & 63];
                        if (c >= '0' && c <= '4' && ++cnt[c - '0'] > cnt[best - '0']) best = c;
                    }
                    wormBg[nWormPix] = wallColor(w, best);
                    nWormPix++; wp->n++;
                    static const int DX[8] = { 1, -1, 0, 0, 1, -1, 1, -1 }, DY[8] = { 0, 0, 1, -1, 1, 1, -1, -1 };
                    int k;
                    for (k = 0; k < 8; k++) {
                        int nx = (x + DX[k]) & 63, ny = (y + DY[k]) & 63;
                        if (w->rows[ny][nx] == 'a' && !used[ny][nx]) { x = nx; y = ny; break; }
                    }
                    if (k == 8) break;
                }
                nWorms++;
            }
}

// Glow pixels of one wall, found once per wall (positions + whether it's the bright 'A')
#define GLOW_MAX 1400
typedef struct { unsigned char x, y, hi, ph; } GlowPix;
static GlowPix glowPix[2][GLOW_MAX];
static int     glowN[2], glowSec[2] = { -1, -1 };

static unsigned hsh(unsigned n) { n ^= n >> 16; n *= 0x7feb352du; n ^= n >> 15; n *= 0x846ca68bu; n ^= n >> 16; return n; }
static void glowFind(int k, int sec) {
    const BackWallArt* w = &BACKWALL_ART[sec];
    glowN[k] = 0;
    glowSec[k] = sec;
    for (int y = 0; y < 64; y++)
        for (int x = 0; x < 64; x++) {
            char ch = w->rows[y][x];
            if ((ch == 'a' || ch == 'A') && glowN[k] < GLOW_MAX) {
                GlowPix* g = &glowPix[k][glowN[k]++];
                g->x = (unsigned char)x; g->y = (unsigned char)y; g->hi = ch == 'A';
                g->ph = (unsigned char)(hsh((unsigned)(x * 977 + y * 131 + sec * 7)) & 255);
            }
        }
}

// cheap sine of a phase in turns
static float sinT(float turns) {
    static float tab[257];
    static bool ready;
    if (!ready) { for (int i = 0; i <= 256; i++) tab[i] = sinf(i * (6.28318531f / 256.0f)); ready = true; }
    float f = turns - floorf(turns), p = f * 256.0f;
    int i = (int)p;
    if (i > 255) i = 255;
    return tab[i] + (tab[i + 1] - tab[i]) * (p - (float)i);
}
static unsigned lerpCol(const int* a, const int* b, float t) {
    if (t < 0) t = 0;
    if (t > 1) t = 1;
    return rgba(a[0] + (int)((b[0] - a[0]) * t), a[1] + (int)((b[1] - a[1]) * t), a[2] + (int)((b[2] - a[2]) * t), 255);
}
static float heartbeat(float p) {                  // lub-dub, p in turns
    p -= floorf(p);
    float a = 1.0f - fabsf(p) * 9.0f, b = 1.0f - fabsf(p - 0.18f) * 9.0f, c = 1.0f - fabsf(p - 1.0f) * 9.0f;
    float v = (a > 0 ? a * a : 0) + 0.6f * (b > 0 ? b * b : 0) + (c > 0 ? c * c : 0);
    return v > 1 ? 1 : v;
}

// Paint one wall's glow for this frame (into pix). True if anything changed.
static bool glowPaint(int k, int frame) {
    int sec = glowSec[k];
    const BackWallArt* w = &BACKWALL_ART[sec];
    int ax, ay;
    wallOrigin(sec, &ax, &ay);
    int G[3] = { w->glow[0], w->glow[1], w->glow[2] }, H[3] = { w->glowHi[0], w->glowHi[1], w->glowHi[2] };
    int Gd[3], Hd[3], Wt[3];                       // dim glow, dim bright glow, white-hot
    for (int i = 0; i < 3; i++) {
        Gd[i] = (G[i] * 2 + w->pal[2][i] * 3) / 5;
        Hd[i] = (H[i] + G[i]) / 2;
        Wt[i] = H[i] + (255 - H[i]) / 2;
    }
    float t = frame * (1.0f / 60.0f);
    bool changed = false;
    for (int i = 0; i < glowN[k]; i++) {
        const GlowPix* g = &glowPix[k][i];
        float ph = g->ph * (1.0f / 256.0f), v;
        switch (w->anim) {
        case BWA_FLOW:                              // a glowing wave runs through the veins
            v = 0.5f + 0.5f * sinT((g->x * 0.8f + g->y * 0.5f) / 22.0f - t / 2.6f);
            v *= v;
            break;
        case BWA_TWINKLE: {                         // each glint flashes on its own
            float s = sinT(t / (2.2f + ph * 2.0f) + ph);
            v = s > 0 ? s * s * s * s : 0;
            if (!g->hi) v = 0.25f + 0.75f * v * 0.7f;
            break;
        }
        case BWA_PULSE:                             // a heartbeat, rippling down the wall
            v = heartbeat(t / 1.6f - g->y / 128.0f);
            v = 0.2f + 0.8f * v;
            break;
        case BWA_DRIP: {                            // drops run down the streaks
            float p = (g->y - t * 9.0f + (float)(hsh(g->x * 31u + 5u) & 63)) / 18.0f;
            p -= floorf(p);
            v = 1.0f - p;
            v = v * v * v;
            if (g->hi) v = 0.4f + 0.6f * v;
            break;
        }
        case BWA_SHIFT:                             // the color drifts between the two glows
            v = 0.5f + 0.5f * sinT(g->x / 64.0f + g->y / 128.0f - t / 6.0f);
            break;
        case BWA_RIPPLE: {                          // rings spread out from the middle of the wall
            float dx = g->x - 32.0f, dy = g->y - 32.0f;
            float d = sqrtf(dx * dx + dy * dy);
            v = 0.5f + 0.5f * sinT(d / 11.0f - t / 2.2f);
            v = v * v * v;
            break;
        }
        default:
            continue;
        }
        unsigned c;
        if (w->anim == BWA_SHIFT) c = g->hi ? lerpCol(G, Wt, v * 0.6f + 0.2f) : lerpCol(G, H, v);
        else c = g->hi ? lerpCol(Hd, Wt, v) : lerpCol(Gd, H, v);
        unsigned* dst = &pix[(ay + g->y) * ATLAS_W + ax + g->x];
        if (*dst != c) { *dst = c; changed = true; }
    }
    return changed;
}

static bool wormsPaint(int frame) {
    const BackWallArt* w = &BACKWALL_ART[wormSec];
    int ax, ay;
    wallOrigin(wormSec, &ax, &ay);
    unsigned body = wallColor(w, 'a'), head = wallColor(w, 'A');
    bool changed = false;
    for (int i = 0; i < nWorms; i++) {
        const WormPath* wp = &worms[i];
        int n = wp->n, len = n / 2;
        if (len < 2) len = n;
        if (len > 9) len = 9;                        // long roots: a worm crawls along them
        int room = n - len;
        int pos = 0;
        bool forward = true;
        if (room > 0) {                              // inch along: 2 steps, a rest; then turn round at the end
            int tt = frame / 7 + i * 37;
            int steps = (tt / 3) * 2 + (tt % 3 < 2 ? tt % 3 : 2);
            int cyc = steps % (room * 2);
            forward = cyc < room;
            pos = forward ? cyc : room * 2 - cyc;
        }
        for (int k = 0; k < n; k++) {
            int p = wp->start + k;
            unsigned c = wormBg[p];
            if (k >= pos && k < pos + len) {
                c = body;
                if (room > 0 && k == (forward ? pos + len - 1 : pos)) c = head;
            }
            unsigned* dst = &pix[(ay + wormY[p]) * ATLAS_W + ax + wormX[p]];
            if (*dst != c) { *dst = c; changed = true; }
        }
    }
    return changed;
}

// Which walls animate now (the floor's cave type, and the one before it you see down the tunnel).
// Calls send(section) for every wall that changed.
static void animateWalls(int cave, int floor, int frame, void (*send)(int)) {
    if (cave != bakedWorld || frame % 3) return;
    int secs[2] = { mineSection(cave, floor), mineSection(cave, floor > SEC_FLOORS ? floor - SEC_FLOORS : floor) };
    for (int k = 0; k < 2; k++) {
        int sec = secs[k];
        if (k == 1 && sec == secs[0]) break;
        const BackWallArt* w = &BACKWALL_ART[sec];
        bool changed = false;
        if (w->anim == BWA_WORMS) {
            if (wormSec != sec) wormsFind(sec);
            changed = wormsPaint(frame);
        } else if (w->anim != BWA_NONE) {
            if (glowSec[k] != sec) glowFind(k, sec);
            changed = glowPaint(k, frame);
        }
        if (changed && send) send(sec);
    }
}

static void bakeStatic(void) {
    bakeCracks();
}

// Which 16x16 piece (0-15) of the 64x64 wall a cell shows
static int wallPiece(int cx, int cy, unsigned seed) {
    unsigned h = seed * 2654435761u;
    h ^= h >> 15;
    int ox = (int)(h & 3), oy = (int)((h >> 2) & 3);
    return ((cy + oy) & 3) * 4 + ((cx + ox) & 3);
}
static void wallPieceXY(int slot, int piece, int* px, int* py) {
    *px = (slot % 4) * 64 + (piece & 3) * 16;
    *py = WALL_Y0 + (slot / 4) * 64 + (piece >> 2) * 16;
}

const unsigned int* blockArtPixels(void) { return pix; }

static void bakeAll(int cave, const unsigned char rgb[][3], int tintPct, int tr, int tg, int tb) {
    for (int i = 0; i < ORE_ART_COUNT; i++) { bakeOreHD(i, rgb[i], tintPct, tr, tg, tb); shrinkOre(i); }
    if (cave < 0) cave = 0;
    if (cave > 4) cave = 4;
    bakeWalls(cave);
    bakedWorld = cave;
    glowSec[0] = glowSec[1] = -1;
    wormSec = -1;
}

#ifdef SCENERY_PREVIEW
// ---- PC preview: draw the atlas pixels as rectangles ----
static void blitAt(int ax, int ay, float x, float y, int w, int h, int shadePct) {
    for (int yy = 0; yy < h; yy++)
        for (int xx = 0; xx < w; xx++) {
            unsigned p = pix[(ay + yy) * ATLAS_W + ax + xx];
            int a = p & 255;
            if (!a) continue;
            C2D_DrawRectSolid(x + xx, y + yy, 0, 1, 1, C2D_Color32((p >> 24) * shadePct / 100, ((p >> 16) & 255) * shadePct / 100,
                                                                     ((p >> 8) & 255) * shadePct / 100, a));
        }
}
void blockArtInit(void) { bakeStatic(); }
void blockArtAnimate(int cave, int floor, int frame) { animateWalls(cave, floor, frame, NULL); }
void blockArtExit(void) {}
void blockArtBake(int cave, const unsigned char rgb[][3], int tintPct, int tr, int tg, int tb) {
    bakeStatic();
    bakeAll(cave, rgb, tintPct, tr, tg, tb);
}
void drawOreBlock(int ore, float x, float y, int shadePct, int crackStage) {
    if (ore < 0 || ore >= ORE_ART_COUNT) return;
    blitAt((ore % 16) * 16, (ore / 16) * 16, x, y, 15, 15, shadePct);
    int c = SLOT_CRACK + (crackStage > 3 ? 2 : crackStage - 1);
    if (crackStage > 0) blitAt((c % 16) * 16, (c / 16) * 16, x, y, 15, 15, 100);
}
void drawBackWall(int section, float x, float y, int cx, int cy, unsigned seed) {
    if (section < 0 || section >= NUM_SECTIONS) section = 0;
    int px, py;
    wallPieceXY(blockArtWallSlot(section), wallPiece(cx, cy, seed), &px, &py);
    blitAt(px, py, x, y, 16, 16, 100);
}
#else
// ---- 3DS: one texture, one quad per cell ----
static C3D_Tex atlas;
static bool ready;
static Tex3DS_SubTexture subs[NUM_SLOTS + WALL_SLOTS_MAX * 16];
static void setSub(Tex3DS_SubTexture* t, int px, int py, int w) {
    t->width  = (u16)w;
    t->height = (u16)w;
    t->left   = (float)px / ATLAS_W;
    t->right  = (float)(px + w) / ATLAS_W;
    t->top    = 1.0f - (float)py / ATLAS_H;                   // row 0 of the atlas is v = 1
    t->bottom = 1.0f - (float)(py + w) / ATLAS_H;
}
// The GPU wants textures in 8x8 tiles with Morton (Z) order inside each tile (same as font.c)
static inline u32 swz(int x, int y) {
    u32 tile = ((y >> 3) * (ATLAS_W >> 3) + (x >> 3)) << 6;
    return tile + ((x & 1) | ((y & 1) << 1) | ((x & 2) << 1) | ((y & 2) << 2) | ((x & 4) << 2) | ((y & 4) << 3));
}
static void upload(void) {
    u32* dst = (u32*)atlas.data;
    for (int y = 0; y < ATLAS_H; y++)
        for (int x = 0; x < ATLAS_W; x++) dst[swz(x, y)] = pix[y * ATLAS_W + x];
    C3D_TexFlush(&atlas);
}
void blockArtInit(void) {
    if (!C3D_TexInit(&atlas, ATLAS_W, ATLAS_H, GPU_RGBA8)) return;
    C3D_TexSetFilter(&atlas, GPU_NEAREST, GPU_NEAREST);          // crisp pixels
    C3D_TexSetWrap(&atlas, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);
    memset(pix, 0, sizeof pix);
    bakeStatic();
    for (int s = 0; s < NUM_SLOTS; s++) setSub(&subs[s], (s % 16) * 16, (s / 16) * 16, 15);
    for (int s = 0; s < WALL_SLOTS_MAX; s++)
        for (int p = 0; p < 16; p++) {
            int px, py;
            wallPieceXY(s, p, &px, &py);
            setSub(&subs[NUM_SLOTS + s * 16 + p], px, py, 16);
        }
    upload();
    ready = true;
}
C3D_Tex* blockArtTexture(void) { return ready ? &atlas : NULL; }
// Re-send an animated wall's moving pixels to the GPU (only those: the glow / worm pixels),
// then flush its 64 rows (one block of whole 8x8 tile rows)
static void sendWall(int section) {
    u32* dst = (u32*)atlas.data;
    int ax, ay;
    wallOrigin(section, &ax, &ay);
    if (section == wormSec) {
        for (int i = 0; i < nWormPix; i++) {
            int x = ax + wormX[i], y = ay + wormY[i];
            dst[swz(x, y)] = pix[y * ATLAS_W + x];
        }
    } else {
        for (int k = 0; k < 2; k++) {
            if (glowSec[k] != section) continue;
            for (int i = 0; i < glowN[k]; i++) {
                int x = ax + glowPix[k][i].x, y = ay + glowPix[k][i].y;
                dst[swz(x, y)] = pix[y * ATLAS_W + x];
            }
        }
    }
    GSPGPU_FlushDataCache(dst + ((ay >> 3) * (ATLAS_W >> 3) << 6), 64 * ATLAS_W * sizeof(u32));
}
void blockArtAnimate(int cave, int floor, int frame) {
    if (!ready) return;
    animateWalls(cave, floor, frame, sendWall);
}
void blockArtExit(void) {
    if (ready) C3D_TexDelete(&atlas);
    ready = false;
}
void blockArtBake(int cave, const unsigned char rgb[][3], int tintPct, int tr, int tg, int tb) {
    if (!ready) return;
    bakeAll(cave, rgb, tintPct, tr, tg, tb);
    upload();
}
static void drawSlot(int slot, float x, float y, u32 tintColor) {
    C2D_ImageTint tint;
    C2D_PlainImageTint(&tint, tintColor, 1.0f);           // C2D_TintMult (set in fontInit): white = as baked
    C2D_Image img = { &atlas, &subs[slot] };
    C2D_DrawImageAt(img, x, y, 0.0f, &tint, 1.0f, 1.0f);
}
void drawOreBlock(int ore, float x, float y, int shadePct, int crackStage) {
    if (!ready || ore < 0 || ore >= ORE_ART_COUNT) return;
    int s = shadePct < 0 ? 0 : shadePct > 100 ? 100 : shadePct;
    int v = s * 255 / 100;
    drawSlot(ore, x, y, C2D_Color32(v, v, v, 255));
    if (crackStage > 0) drawSlot(SLOT_CRACK + (crackStage > 3 ? 2 : crackStage - 1), x, y, C2D_Color32(255, 255, 255, 255));
}
void drawBackWall(int section, float x, float y, int cx, int cy, unsigned seed) {
    if (!ready) return;
    if (section < 0 || section >= NUM_SECTIONS) section = 0;
    drawSlot(NUM_SLOTS + blockArtWallSlot(section) * 16 + wallPiece(cx, cy, seed), x, y, C2D_Color32(255, 255, 255, 255));
}
#endif
