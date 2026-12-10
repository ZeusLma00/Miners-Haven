// Pixel-art ore blocks and mine back walls. See blockart.h.
// The text maps in blockart_data.c are painted into an RGBA8 atlas:
//   top 64 rows: 16x16 slots, 16 per row. Slot 0-40 = ores, 41-43 = cracks.
//   below: the 12 back walls, 64x64 each, 4 per row, starting at y = 64.
#include "blockart.h"
#include <string.h>

#define ATLAS_W 256
#define ATLAS_H 256
#define SLOT_CRACK (ORE_ART_COUNT)
#define NUM_SLOTS  (ORE_ART_COUNT + 3)
#define WALL_Y0    64

static unsigned int pix[ATLAS_W * ATLAS_H];    // 0xRRGGBBAA, row 0 = top

static void put(int slot, int x, int y, int r, int g, int b, int a) {
    int px = (slot % 16) * 16 + x, py = (slot / 16) * 16 + y;
    pix[py * ATLAS_W + px] = ((unsigned)r << 24) | ((unsigned)g << 16) | ((unsigned)b << 8) | (unsigned)a;
}
static int clamp255(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }
static void mixc(const int* c, int pctToWhite, int mul, int* out) {   // lighten toward white, then scale (%)
    for (int i = 0; i < 3; i++) out[i] = clamp255((c[i] + (255 - c[i]) * pctToWhite / 100) * mul / 100);
}
static void blend(int* c, int r, int g, int b, int a) {
    c[0] = (c[0] * (255 - a) + r * a) / 255; c[1] = (c[1] * (255 - a) + g * a) / 255; c[2] = (c[2] * (255 - a) + b * a) / 255;
}

// Palette slot for an ore map letter
enum { P_M, P_N, P_O, P_K, P_B, P_D, P_X, P_L, P_H, P_A, P_AA, NUM_P };
static int slotOf(char ch) {
    switch (ch) {
    case 'm': return P_M; case 'n': return P_N; case 'o': return P_O; case 'k': return P_K;
    case 'b': return P_B; case 'd': return P_D; case 'x': return P_X; case 'l': return P_L;
    case 'h': return P_H; case 'a': return P_A; case 'A': return P_AA;
    default:  return P_B;
    }
}

static void bakeOre(int i, const unsigned char rgb[3], int tintPct, int tr, int tg, int tb) {
    const OreArt* art = &ORE_ART[i];
    int base[3] = { rgb[0], rgb[1], rgb[2] }, host[3] = { art->host[0], art->host[1], art->host[2] },
        acc[3] = { art->accent[0], art->accent[1], art->accent[2] };
    int pal[NUM_P][3];
    mixc(host, 0, 100, pal[P_M]);  mixc(host, 0, 68, pal[P_N]);  mixc(host, 22, 100, pal[P_O]); mixc(host, 0, 35, pal[P_K]);
    mixc(base, 0, 100, pal[P_B]);  mixc(base, 0, 66, pal[P_D]);  mixc(base, 0, 42, pal[P_X]);
    mixc(base, 35, 100, pal[P_L]); mixc(base, 72, 100, pal[P_H]);
    mixc(acc, 0, 100, pal[P_A]);   mixc(acc, 50, 100, pal[P_AA]);
    if (tintPct > 0)                                        // same as caveTint() in main.c
        for (int k = 0; k < NUM_P; k++) {
            int* c = pal[k];
            c[0] = (c[0] * (100 - tintPct) + tr * tintPct) / 100 * 85 / 100;
            c[1] = (c[1] * (100 - tintPct) + tg * tintPct) / 100 * 85 / 100;
            c[2] = (c[2] * (100 - tintPct) + tb * tintPct) / 100 * 85 / 100;
        }
    for (int y = 0; y < 16; y++)
        for (int x = 0; x < 16; x++) {
            if (x == 15 || y == 15) { put(i, x, y, 0, 0, 0, 0); continue; }   // the 1px gap between blocks
            int c[3];
            memcpy(c, pal[slotOf(art->rows[y][x])], sizeof c);
            if (y == 0)       blend(c, 255, 255, 255, 46);            // bevel: lit top/left, dark bottom/right
            else if (x == 0)  blend(c, 255, 255, 255, 30);
            if (y == 14)      blend(c, 0, 0, 0, 80);
            else if (x == 14) blend(c, 0, 0, 0, 60);
            put(i, x, y, c[0], c[1], c[2], 255);
        }
}

static void bakeStatic(void) {
    for (int s = 0; s < 3; s++)
        for (int y = 0; y < 16; y++)
            for (int x = 0; x < 16; x++)
                put(SLOT_CRACK + s, x, y, 0, 0, 0, (x < 15 && y < 15 && CRACK_ART[s][y][x] == 'x') ? 150 : 0);
    for (int s = 0; s < NUM_SECTIONS; s++) {
        const BackWallArt* w = &BACKWALL_ART[s];
        const unsigned char* pal[7] = { w->pal[0], w->pal[1], w->pal[2], w->pal[3], w->pal[4], w->glow, w->glowHi };
        int ax = (s % 4) * 64, ay = WALL_Y0 + (s / 4) * 64;
        for (int y = 0; y < 64; y++)
            for (int x = 0; x < 64; x++) {
                char ch = w->rows[y][x];
                int k = (ch >= '0' && ch <= '4') ? ch - '0' : ch == 'a' ? 5 : ch == 'A' ? 6 : 1;
                pix[(ay + y) * ATLAS_W + ax + x] = ((unsigned)pal[k][0] << 24) | ((unsigned)pal[k][1] << 16) | ((unsigned)pal[k][2] << 8) | 255u;
            }
    }
}

// ---------------------------------------------------------------------------
//  Fungal Hollows worms: the beige squiggles ('a') in that wall are worms that
//  crawl. Each squiggle is turned into a path of pixels once; the worm's body
//  (half of it) then inches back and forth along its own path, head
//  first, and the pixels it leaves show the soil around them.
// ---------------------------------------------------------------------------
#define WORM_SEC     SEC_FUNGAL
#define WORM_MAXPIX  420                           // worm pixels in that wall
#define WORM_MAX     48
typedef struct { short start, n; } WormPath;
static unsigned char wormX[WORM_MAXPIX], wormY[WORM_MAXPIX];   // all paths, one after another
static unsigned int  wormBg[WORM_MAXPIX];                      // the soil under each worm pixel
static WormPath      worms[WORM_MAX];
static int           nWorms, nWormPix;
static bool          wormsReady;

static unsigned wallColor(const BackWallArt* w, char ch) {
    const unsigned char* pal[7] = { w->pal[0], w->pal[1], w->pal[2], w->pal[3], w->pal[4], w->glow, w->glowHi };
    int k = (ch >= '0' && ch <= '4') ? ch - '0' : ch == 'a' ? 5 : ch == 'A' ? 6 : 1;
    return ((unsigned)pal[k][0] << 24) | ((unsigned)pal[k][1] << 16) | ((unsigned)pal[k][2] << 8) | 255u;
}
static void wormsFind(void) {
    const BackWallArt* w = &BACKWALL_ART[WORM_SEC];
    static bool used[64][64];
    memset(used, 0, sizeof used);
    nWorms = nWormPix = 0;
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
                    // the soil under it: the commonest non-worm neighbour
                    int cnt[8] = { 0 }; char best = '1';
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
                nWorms++;                            // (a 1-2 pixel speck is a worm too short to move: wormsPaint keeps it whole)
            }
    wormsReady = true;
}
static bool wormsPaint(int frame) {                 // true if any pixel changed
    const BackWallArt* w = &BACKWALL_ART[WORM_SEC];
    int ax = (WORM_SEC % 4) * 64, ay = WALL_Y0 + (WORM_SEC / 4) * 64;
    unsigned body = wallColor(w, 'a');
    unsigned head = wallColor(w, 'A');
    bool changed = false;
    for (int i = 0; i < nWorms; i++) {
        const WormPath* wp = &worms[i];
        int n = wp->n, len = n / 2;
        if (len < 2) len = n;
        int room = n - len;                          // how far it can crawl along its path
        int pos = 0;
        bool forward = true;
        if (room > 0) {                              // inch along: 2 steps, a rest; then turn round at the end
            int t = frame / 7 + i * 37;
            int steps = (t / 3) * 2 + (t % 3 < 2 ? t % 3 : 2);
            int cyc = steps % (room * 2);
            forward = cyc < room;
            pos = forward ? cyc : room * 2 - cyc;
        }
        for (int k = 0; k < n; k++) {
            int p = wp->start + k;
            unsigned c = wormBg[p];
            if (k >= pos && k < pos + len) {
                c = body;
                if (room > 0 && k == (forward ? pos + len - 1 : pos)) c = head;   // the head leads the way
            }
            unsigned* dst = &pix[(ay + wormY[p]) * ATLAS_W + ax + wormX[p]];
            if (*dst != c) { *dst = c; changed = true; }
        }
    }
    return changed;
}

// Which 16x16 piece (0-15) of the 64x64 wall a cell shows
static int wallPiece(int cx, int cy, unsigned seed) {
    unsigned h = seed * 2654435761u;
    h ^= h >> 15;
    int ox = (int)(h & 3), oy = (int)((h >> 2) & 3);
    return ((cy + oy) & 3) * 4 + ((cx + ox) & 3);
}
static void wallPieceXY(int section, int piece, int* px, int* py) {
    *px = (section % 4) * 64 + (piece & 3) * 16;
    *py = WALL_Y0 + (section / 4) * 64 + (piece >> 2) * 16;
}

int mineSection(int cave, int floor) {
    switch (cave) {
    case 0:  return floor <= 25 ? SEC_TOPSOIL : floor <= 50 ? SEC_STONE : floor <= 75 ? SEC_CRYSTAL : SEC_MAGMA;
    case 1:  return floor <= 75 ? SEC_CRIMSON : SEC_VOID;
    case 2:  return floor <= 100 ? SEC_FROST : SEC_GLACIER;
    case 3:  return floor <= 125 ? SEC_FUNGAL : SEC_TOXIC;
    default: return floor <= 150 ? SEC_RIFT : SEC_STARFORGE;
    }
}
const char* mineSectionName(int section) {
    return (section >= 0 && section < NUM_SECTIONS) ? BACKWALL_ART[section].name : "";
}

const unsigned int* blockArtPixels(void) { return pix; }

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
void blockArtAnimate(int cave, int frame) {
    if (mineSection(cave, 1) != WORM_SEC) return;
    if (!wormsReady) wormsFind();
    wormsPaint(frame);
}
void blockArtExit(void) {}
void blockArtBake(const unsigned char rgb[][3], int tintPct, int tr, int tg, int tb) {
    for (int i = 0; i < ORE_ART_COUNT; i++) bakeOre(i, rgb[i], tintPct, tr, tg, tb);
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
    wallPieceXY(section, wallPiece(cx, cy, seed), &px, &py);
    blitAt(px, py, x, y, 16, 16, 100);
}
#else
// ---- 3DS: one texture, one quad per cell ----
static C3D_Tex atlas;
static bool ready;
static Tex3DS_SubTexture subs[NUM_SLOTS + NUM_SECTIONS * 16];
static void setSub(Tex3DS_SubTexture* t, int px, int py, int w) {
    t->width  = (u16)w;
    t->height = (u16)w;
    t->left   = (float)px / ATLAS_W;
    t->right  = (float)(px + w) / ATLAS_W;
    t->top    = 1.0f - (float)py / ATLAS_H;                   // row 0 of the atlas is v = 1
    t->bottom = 1.0f - (float)(py + w) / ATLAS_H;
}

static void upload(void) {
    // The GPU wants textures in 8x8 tiles with Morton (Z) order inside each tile (same as font.c)
    u32* dst = (u32*)atlas.data;
    for (int y = 0; y < ATLAS_H; y++)
        for (int x = 0; x < ATLAS_W; x++) {
            u32 tile = ((y >> 3) * (ATLAS_W >> 3) + (x >> 3)) << 6;
            u32 m = (x & 1) | ((y & 1) << 1) | ((x & 2) << 1) | ((y & 2) << 2) | ((x & 4) << 2) | ((y & 4) << 3);
            dst[tile + m] = pix[y * ATLAS_W + x];
        }
    C3D_TexFlush(&atlas);
}
void blockArtInit(void) {
    if (!C3D_TexInit(&atlas, ATLAS_W, ATLAS_H, GPU_RGBA8)) return;
    C3D_TexSetFilter(&atlas, GPU_NEAREST, GPU_NEAREST);          // crisp pixels
    C3D_TexSetWrap(&atlas, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);
    memset(pix, 0, sizeof pix);
    bakeStatic();
    for (int s = 0; s < NUM_SLOTS; s++) setSub(&subs[s], (s % 16) * 16, (s / 16) * 16, 15);
    for (int s = 0; s < NUM_SECTIONS; s++)
        for (int p = 0; p < 16; p++) {
            int px, py;
            wallPieceXY(s, p, &px, &py);
            setSub(&subs[NUM_SLOTS + s * 16 + p], px, py, 16);
        }
    upload();
    ready = true;
}
C3D_Tex* blockArtTexture(void) { return ready ? &atlas : NULL; }
// Re-send only the worm wall's rows of the texture (a 64-row band = 256 whole 8x8 tiles in a row)
static void uploadWallBand(int section) {
    u32* dst = (u32*)atlas.data;
    int y0 = WALL_Y0 + (section / 4) * 64;
    for (int y = y0; y < y0 + 64; y++)
        for (int x = (section % 4) * 64; x < (section % 4) * 64 + 64; x++) {
            u32 tile = ((y >> 3) * (ATLAS_W >> 3) + (x >> 3)) << 6;
            u32 m = (x & 1) | ((y & 1) << 1) | ((x & 2) << 1) | ((y & 2) << 2) | ((x & 4) << 2) | ((y & 4) << 3);
            dst[tile + m] = pix[y * ATLAS_W + x];
        }
    GSPGPU_FlushDataCache(dst + ((y0 >> 3) * (ATLAS_W >> 3) << 6), 64 * ATLAS_W * sizeof(u32));
}
void blockArtAnimate(int cave, int frame) {
    if (!ready || mineSection(cave, 1) != WORM_SEC || frame % 7) return;   // the worms move every 7th frame at most
    if (!wormsReady) wormsFind();
    if (wormsPaint(frame)) uploadWallBand(WORM_SEC);
}
void blockArtExit(void) {
    if (ready) C3D_TexDelete(&atlas);
    ready = false;
}
void blockArtBake(const unsigned char rgb[][3], int tintPct, int tr, int tg, int tb) {
    if (!ready) return;
    for (int i = 0; i < ORE_ART_COUNT; i++) bakeOre(i, rgb[i], tintPct, tr, tg, tb);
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
    drawSlot(NUM_SLOTS + section * 16 + wallPiece(cx, cy, seed), x, y, C2D_Color32(255, 255, 255, 255));
}
#endif
