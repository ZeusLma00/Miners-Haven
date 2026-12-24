// Pixel-art ore blocks and mine back walls. See blockart.h / blockart_layout.h.
// The text maps (blockart_data.c, blockart_hd.c) are painted into one RGBA8 atlas:
//   left half:  16x16 slots for the bottom screen (ores 0-40, cracks 41-47), then the
//               current world's back walls (64x64, 4 per row, from y = 64)
//   right half: 32x32 HD ores + cracks for the 3D view
//   bottom half: walls made from the others (seams between cave types, lead-in floors)
// The bottom-screen ores are shrunk from the HD ones, so both match.
#include "blockart.h"
#include "laglog.h"
#include <string.h>
#include <math.h>

#define ATLAS_W    BLOCKART_W
#define ATLAS_H    BLOCKART_H
#define SLOT_CRACK (ORE_ART_COUNT)
#define NUM_SLOTS  (ORE_ART_COUNT + BLOCKART_CRACKS)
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
    if (s >= SEC_FINALE) return s - SEC_FINALE;
    int w = 4;
    while (w > 0 && s < WORLD_FIRST[w]) w--;
    return w;
}
int mineSection(int cave, int floor) {
    if (cave < 0) cave = 0;
    if (cave > 4) cave = 4;
    int band = (floor - 1) / SEC_FLOORS;
    if (band < 0) band = 0;
    if (floor >= WORLD_SECS[cave] * SEC_FLOORS) return SEC_FINALE + cave;
    return WORLD_FIRST[cave] + band;
}
static int bakedWorld = -1;                    // the world in the atlas
int mineLeadsTo(int cave, int floor, int* last) {
    int sec = mineSection(cave, floor);
    if (sec >= SEC_FINALE) return -1;
    int end = ((floor - 1) / SEC_FLOORS + 1) * SEC_FLOORS;
    if (mineSection(cave, end) != sec) end--;      // (the finale cave starts on the last boss floor, not after it)
    if (last) *last = end;
    return floor > end - LEAD_FLOORS ? mineSection(cave, end + 1) : -1;
}
int blockArtWallSlot(int section) {
    if (section < 0 || section >= NUM_SECTIONS) return 0;
    if (section >= SEC_FINALE) return WALL_SLOT_FINALE;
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

// Crack letters: X deep gap, x crack, y lit lip, s hollow. (The 3D view only draws pixels over half
// solid, so every alpha here is above 128.)
static unsigned crackColor(char ch) {
    switch (ch) {
    case 'X': return rgba(8, 5, 4, 240);
    case 'x': return rgba(14, 9, 6, 185);
    case 'y': return rgba(225, 215, 200, 135);
    case 's': return rgba(20, 14, 10, 140);
    default:  return 0;
    }
}
static void bakeCracks(void) {
    for (int s = 0; s < BLOCKART_CRACKS; s++) {
        for (int y = 0; y < 15; y++)
            for (int x = 0; x < 15; x++) {
                unsigned c = crackColor(CRACK_ART[s][y][x]);
                put(SLOT_CRACK + s, x, y, c >> 24, (c >> 16) & 255, (c >> 8) & 255, c & 255);
            }
        for (int y = 0; y < HD; y++)
            for (int x = 0; x < HD; x++) putHD(SLOT_CRACK + s, x, y, crackColor(CRACK_HD[s][y][x]));
    }
}

// ---------------------------------------------------------------------------
//  Back walls of the baked world + their animation
// ---------------------------------------------------------------------------
static void wallOrigin(int section, int* ax, int* ay) {
    blockArtSlotXY(blockArtWallSlot(section), ax, ay);
}
static unsigned wallColor(const BackWallArt* w, char ch) {
    const unsigned char* pal[7] = { w->pal[0], w->pal[1], w->pal[2], w->pal[3], w->pal[4], w->glow, w->glowHi };
    int k = (ch >= '0' && ch <= '4') ? ch - '0' : ch == 'a' ? 5 : ch == 'A' ? 6 : 1;
    return rgba(pal[k][0], pal[k][1], pal[k][2], 255);
}
static void bakeWalls(int cave) {
    for (int k = 0; k <= WORLD_SECS[cave]; k++) {
        int s = k < WORLD_SECS[cave] ? WORLD_FIRST[cave] + k : SEC_FINALE + cave, ax, ay;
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

// ---------------------------------------------------------------------------
//  Moving details (V1.3.1, chase: "seeing the little details of the walls move"):
//  every small glowing shape on a wall (a snowflake, a star, a spore, an ember, a
//  crystal, a little planet...) is a "feature". It's lifted off the wall once (the
//  rock under it is filled in from its neighbours) and then drawn every animation
//  tick at an offset: snowflakes drift down, embers and spores rise, planets circle,
//  caps sway, stars twinkle with a little cross of light. The big glowing shapes
//  (veins, cracks, bands) keep the old glow animations below.
// ---------------------------------------------------------------------------
enum { FM_NONE, FM_SPARKLE, FM_FALL, FM_RISE, FM_SWAY, FM_ORBIT, FM_DRIFT };
// per section: how small features (< FEAT_BIG pixels) and bigger ones move
static const unsigned char FMODE[NUM_SECTIONS][2] = {
    // Haven: Topsoil (worms), Stone Layer, Crystal Caverns, Magma Depths
    { FM_NONE, FM_NONE }, { FM_FALL, FM_NONE }, { FM_SPARKLE, FM_SPARKLE }, { FM_RISE, FM_NONE },
    // Crimson: Ashen Gate, Crimson Depths, Bloodstone Hollow, Obsidian Fault, The Void, Hellforge Core
    { FM_RISE, FM_SWAY }, { FM_RISE, FM_NONE }, { FM_RISE, FM_NONE }, { FM_SPARKLE, FM_NONE }, { FM_SPARKLE, FM_ORBIT }, { FM_RISE, FM_NONE },
    // Frost: Frozen Deep, Snowdrift Grotto, Icicle Gallery, Glacier Heart, Rime Catacombs, Aurora Vault, Permafrost Tomb, Absolute Zero
    { FM_FALL, FM_FALL }, { FM_FALL, FM_SPARKLE }, { FM_FALL, FM_NONE }, { FM_SPARKLE, FM_SPARKLE }, { FM_SPARKLE, FM_SPARKLE },
    { FM_FALL, FM_NONE }, { FM_SPARKLE, FM_ORBIT }, { FM_FALL, FM_FALL },
    // Fungal: Fungal Hollows (worms), Mossy Burrows, Spore Caverns, Toxic Bloom, Rootwood Tangle, Glowcap Grotto,
    //         Hive Chambers, Lichen Ruins, Rot Marrow, Mother Mycelium
    { FM_NONE, FM_NONE }, { FM_SPARKLE, FM_SWAY }, { FM_RISE, FM_RISE }, { FM_RISE, FM_SWAY }, { FM_ORBIT, FM_NONE }, { FM_RISE, FM_SWAY },
    { FM_FALL, FM_NONE }, { FM_SPARKLE, FM_SPARKLE }, { FM_RISE, FM_NONE }, { FM_RISE, FM_NONE },
    // Celestial: Celestial Rift, Moonstone Halls, Comet Trail, Starforge, Prism Spire, Gravity Well, Constellation Vault,
    //            Solar Furnace, Cosmic Reef, Eclipse Chamber, Quasar Core, Event Horizon
    { FM_SPARKLE, FM_SPARKLE }, { FM_SPARKLE, FM_ORBIT }, { FM_SPARKLE, FM_DRIFT }, { FM_SPARKLE, FM_SPARKLE }, { FM_SPARKLE, FM_NONE },
    { FM_ORBIT, FM_NONE }, { FM_SPARKLE, FM_SPARKLE }, { FM_RISE, FM_NONE }, { FM_RISE, FM_SWAY }, { FM_SPARKLE, FM_ORBIT },
    { FM_SPARKLE, FM_SPARKLE }, { FM_ORBIT, FM_NONE },
    // The finale caves: Heart of the Haven, Throne of Cinders, Crown of Winter, The Elder Bloom, Throne of the Cosmos
    { FM_SPARKLE, FM_NONE }, { FM_RISE, FM_NONE }, { FM_SPARKLE, FM_NONE }, { FM_SPARKLE, FM_SWAY }, { FM_SPARKLE, FM_NONE },
};
#define FEAT_MAX     96
#define FEAT_PIXMAX  1400
#define FEAT_MAXN    140       // a shape bigger than this (or wider than FEAT_SPAN) is a vein: it stays put
#define FEAT_SPAN    30
#define FEAT_BIG     10
typedef struct { unsigned char x0, y0, mode, ph; short start, n; } Feat;
typedef struct { signed char dx, dy; unsigned char hi; } FeatPix;
#define WALLS_LIVE 3            // walls that move at once: both sides of a change of cave type + the floor you dig
static Feat     feat[WALLS_LIVE][FEAT_MAX];
static FeatPix  featPix[WALLS_LIVE][FEAT_PIXMAX];
static int      nFeat[WALLS_LIVE], featSec[WALLS_LIVE] = { -1, -1, -1 };
static unsigned featBg[WALLS_LIVE][64 * 64];            // the wall with its moving shapes lifted off
static unsigned char featMask[WALLS_LIVE][64 * 64];     // 1 = this pixel belongs to a moving shape (glowFind skips it)

static unsigned hsh(unsigned n);
static void featFind(int k, int sec) {
    const BackWallArt* w = &BACKWALL_ART[sec];
    static unsigned char seen[64 * 64];
    static short qx[64 * 64], qy[64 * 64], qdx[64 * 64], qdy[64 * 64];
    memset(seen, 0, sizeof seen);
    memset(featMask[k], 0, sizeof featMask[k]);
    nFeat[k] = 0;
    featSec[k] = sec;
    int np = 0;
    for (int y = 0; y < 64; y++)
        for (int x = 0; x < 64; x++) featBg[k][y * 64 + x] = wallColor(w, w->rows[y][x]);
    if (FMODE[sec][0] == FM_NONE && FMODE[sec][1] == FM_NONE) return;
    for (int y0 = 0; y0 < 64; y0++)
        for (int x0 = 0; x0 < 64; x0++) {
            char c0 = w->rows[y0][x0];
            if ((c0 != 'a' && c0 != 'A') || seen[y0 * 64 + x0]) continue;
            // flood the shape (glow pixels up to 2 apart belong together, so a flake's loose bits move
            // as one; wrapping round the tile), keeping offsets from its first pixel
            int head = 0, tail = 0, minx = 0, maxx = 0, miny = 0, maxy = 0;
            qx[tail] = (short)x0; qy[tail] = (short)y0; qdx[tail] = 0; qdy[tail] = 0; tail++;
            seen[y0 * 64 + x0] = 1;
            while (head < tail) {
                int x = qx[head], y = qy[head], dx = qdx[head], dy = qdy[head];
                head++;
                for (int oy = -2; oy <= 2; oy++)
                    for (int ox = -2; ox <= 2; ox++) {
                        int nx = (x + ox) & 63, ny = (y + oy) & 63;
                        char c = w->rows[ny][nx];
                        if ((c != 'a' && c != 'A') || seen[ny * 64 + nx]) continue;
                        seen[ny * 64 + nx] = 1;
                        qx[tail] = (short)nx; qy[tail] = (short)ny; qdx[tail] = (short)(dx + ox); qdy[tail] = (short)(dy + oy);
                        if (dx + ox < minx) minx = dx + ox;
                        if (dx + ox > maxx) maxx = dx + ox;
                        if (dy + oy < miny) miny = dy + oy;
                        if (dy + oy > maxy) maxy = dy + oy;
                        tail++;
                    }
            }
            int mode = FMODE[sec][tail >= FEAT_BIG ? 1 : 0];
            if (mode == FM_NONE || tail > FEAT_MAXN || maxx - minx > FEAT_SPAN || maxy - miny > FEAT_SPAN) continue;
            if (nFeat[k] >= FEAT_MAX || np + tail > FEAT_PIXMAX) continue;
            Feat* f = &feat[k][nFeat[k]++];
            f->x0 = (unsigned char)x0; f->y0 = (unsigned char)y0; f->mode = (unsigned char)mode;
            f->ph = (unsigned char)(hsh((unsigned)(x0 * 131 + y0 * 977 + sec * 7)) & 255);
            f->start = (short)np; f->n = (short)tail;
            for (int i = 0; i < tail; i++) {
                FeatPix* p = &featPix[k][np++];
                p->dx = (signed char)qdx[i]; p->dy = (signed char)qdy[i];
                p->hi = w->rows[qy[i]][qx[i]] == 'A';
                featMask[k][qy[i] * 64 + qx[i]] = 1;
            }
        }
        // fill the rock under every lifted shape: the commonest plain shade around it (growing in from the edge)
    static char shade[64 * 64];
    for (int i = 0; i < 64 * 64; i++) shade[i] = w->rows[i / 64][i % 64];
    for (int pass = 0; pass < 6; pass++)
        for (int y = 0; y < 64; y++)
            for (int x = 0; x < 64; x++) {
                if (featMask[k][y * 64 + x] != 1) continue;
                int cnt[5] = { 0 }, best = -1;
                for (int oy = -1; oy <= 1; oy++)
                    for (int ox = -1; ox <= 1; ox++) {
                        int nx = (x + ox) & 63, ny = (y + oy) & 63;
                        char c = shade[ny * 64 + nx];
                        if (featMask[k][ny * 64 + nx] == 1) continue;
                        if (c >= '0' && c <= '4') { int i = c - '0'; if (++cnt[i], best < 0 || cnt[i] > cnt[best]) best = i; }
                    }
                if (best < 0 && pass < 5) continue;   // nothing plain next to it yet: try again next pass
                shade[y * 64 + x] = best < 0 ? '1' : (char)('0' + best);
                featBg[k][y * 64 + x] = wallColor(w, shade[y * 64 + x]);
                featMask[k][y * 64 + x] = 2;          // filled (still a moving-shape pixel for glowFind)
            }
}

// Glow pixels of one wall, found once per wall (positions + whether it's the bright 'A')
#define GLOW_MAX 1400
typedef struct { unsigned char x, y, hi, ph; } GlowPix;
static GlowPix glowPix[WALLS_LIVE][GLOW_MAX];
static int     glowN[WALLS_LIVE], glowSec[WALLS_LIVE] = { -1, -1, -1 };

static unsigned hsh(unsigned n) { n ^= n >> 16; n *= 0x7feb352du; n ^= n >> 15; n *= 0x846ca68bu; n ^= n >> 16; return n; }
static void glowFind(int k, int sec) {
    const BackWallArt* w = &BACKWALL_ART[sec];
    glowN[k] = 0;
    glowSec[k] = sec;
    for (int y = 0; y < 64; y++)
        for (int x = 0; x < 64; x++) {
            char ch = w->rows[y][x];
            if (featSec[k] == sec && featMask[k][y * 64 + x]) continue;   // a moving shape: drawn by featPaint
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

// Draw a wall with moving shapes for this frame: the lifted wall, the big shapes' glow, then every
// shape at its offset. Writes the whole 64 x 64 wall (sendWall then sends it all).
static void featPaint(int k, int frame) {
    int sec = featSec[k];
    const BackWallArt* w = &BACKWALL_ART[sec];
    int ax, ay;
    wallOrigin(sec, &ax, &ay);
    for (int y = 0; y < 64; y++) memcpy(&pix[(ay + y) * ATLAS_W + ax], &featBg[k][y * 64], 64 * sizeof(unsigned));
    if (w->anim != BWA_NONE && w->anim != BWA_WORMS) glowPaint(k, frame);
    int G[3] = { w->glow[0], w->glow[1], w->glow[2] }, H[3] = { w->glowHi[0], w->glowHi[1], w->glowHi[2] };
    int Gd[3], Hd[3], Wt[3];
    for (int i = 0; i < 3; i++) {
        Gd[i] = (G[i] * 2 + w->pal[2][i] * 3) / 5;
        Hd[i] = (H[i] + G[i]) / 2;
        Wt[i] = H[i] + (255 - H[i]) / 2;
    }
    float t = frame * (1.0f / 60.0f);
    for (int i = 0; i < nFeat[k]; i++) {
        const Feat* f = &feat[k][i];
        float ph = f->ph * (1.0f / 256.0f), ox = 0, oy = 0, v;
        float sp = f->n >= 40 ? 1.0f : 0.75f + 0.5f * ph;     // each shape its own pace (big ones all together: no pile-ups)
        bool cross = false;
        switch (f->mode) {
        case FM_SPARKLE: {                                    // twinkles, with a little cross of light at its peak
            float s2 = sinT(t / (2.0f + ph * 1.8f) + ph);
            v = s2 > 0 ? s2 * s2 * s2 : 0;
            cross = v > 0.75f && f->n < FEAT_BIG * 3;
            v = 0.3f + 0.7f * v;
            break;
        }
        case FM_FALL:                                         // drifts down, swaying (wraps round: the wall tiles)
            oy = t * 3.2f * sp + ph * 64.0f;
            ox = 1.4f * sinT(t / (3.0f + ph * 2.0f) + ph);
            v = 0.7f + 0.3f * sinT(t / 1.7f + ph);
            break;
        case FM_RISE:                                         // floats up, wavering
            oy = -(t * 2.6f * sp + ph * 64.0f);
            ox = 1.2f * sinT(t / (2.4f + ph * 1.5f) + ph);
            v = 0.55f + 0.45f * sinT(t / 1.3f + ph * 3.0f);
            break;
        case FM_SWAY:                                         // rocks gently from side to side
            ox = 1.3f * sinT(t / (2.8f + ph * 1.6f) + ph);
            oy = 0.5f * sinT(t / (4.1f + ph) + ph * 2.0f);
            v = 0.6f + 0.4f * sinT(t / 2.1f + ph);
            break;
        case FM_ORBIT:                                        // circles slowly round its spot
            ox = 1.8f * sinT(t / (6.0f + ph * 3.0f) + ph);
            oy = 1.8f * sinT(t / (6.0f + ph * 3.0f) + ph + 0.25f);
            v = 0.7f + 0.3f * sinT(t / 2.5f + ph);
            break;
        default:                                              // FM_DRIFT: comets crossing the sky
            ox = t * 4.0f * sp + ph * 64.0f; oy = -ox * 0.45f;
            v = 0.75f + 0.25f * sinT(t / 0.9f + ph);
            break;
        }
        int ix = (int)floorf(ox + 0.5f), iy = (int)floorf(oy + 0.5f);
        unsigned clo = lerpCol(Gd, H, v), chi = lerpCol(Hd, Wt, v);
        for (int j = 0; j < f->n; j++) {
            const FeatPix* p = &featPix[k][f->start + j];
            int x = (f->x0 + p->dx + ix) & 63, y = (f->y0 + p->dy + iy) & 63;
            pix[(ay + y) * ATLAS_W + ax + x] = p->hi ? chi : clo;
            if (cross && p->hi) {                             // the sparkle: light the 4 pixels round a bright one
                static const int CX[4] = { 1, -1, 0, 0 }, CY[4] = { 0, 0, 1, -1 };
                for (int q = 0; q < 4; q++) {
                    int xx = (x + CX[q]) & 63, yy = (y + CY[q]) & 63;
                    unsigned* d = &pix[(ay + yy) * ATLAS_W + ax + xx];
                    if (*d != chi) *d = clo;
                }
            }
        }
    }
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

// ---------------------------------------------------------------------------
//  Seam walls: where one cave type turns into the next (the last two floors before a
//  change and the first blocks after it), the next wall grows into this one pixel by
//  pixel, in clumps that get bigger, so there's no edge to see. Both walls keep
//  moving: the seam copies their live pixels.
// ---------------------------------------------------------------------------
static int viewEye = -1, viewA = -1, viewB = -1, viewZ, viewLen;   // see blockArtView
static float viewEyeZ;
#define SEAM_STEP 1024                                     // pixels worked out per frame, ahead of time
static int seamDone;                                       // seam pixels worked out so far (of NUM_SEAMS * 64 * 64)
static int seamSrc[NUM_SEAMS][64 * 64];                    // each seam pixel's place in pix, in the texture's own order
static int leadSec = -1, leadTo = -1, leadPart;            // the floor you dig, if it's a lead-in floor
static int leadSrc[64 * 64];                               // same, for the bottom screen's wall of that floor
static void seamXY(int k, int* x, int* y) {                // k-th pixel of a 64x64 wall in 8x8 Morton tiles
    int m = k & 63, t = k >> 6;
    *x = (t & 7) * 8 + ((m & 1) | ((m >> 1) & 2) | ((m >> 2) & 4));
    *y = (t >> 3) * 8 + (((m >> 1) & 1) | ((m >> 2) & 2) | ((m >> 3) & 4));
}
static float seamNoise(int x, int y, int wrapX, int cell, unsigned salt) {   // smooth 0..1; y wraps every 64 pixels, x every wrapX
    int nx = wrapX / cell, ny = 64 / cell, x0 = x / cell, y0 = y / cell;
    float fx = (float)(x % cell) / cell, fy = (float)(y % cell) / cell, v[4];
    fx = fx * fx * (3 - 2 * fx); fy = fy * fy * (3 - 2 * fy);
    for (int i = 0; i < 4; i++)
        v[i] = (float)(hsh((unsigned)(((y0 + (i >> 1)) % ny) * 256 + (x0 + (i & 1)) % nx) + salt) & 1023) / 1023.0f;
    return (v[0] + (v[1] - v[0]) * fx) * (1 - fy) + (v[2] + (v[3] - v[2]) * fx) * fy;
}
// Which pixel of pix a seam pixel shows: wall a's or wall b's (x, y) once the mix passes this spot's height
static int seamPick(int a, int b, int x, int y, int along, int across, int wrap, float mix, unsigned salt) {
    // (bent a little, so no edge runs dead straight along the noise's grid)
    along = (along + wrap + (int)floorf(3.0f * sinT(across / 32.0f) + 2.0f * sinT(across * 3 / 64.0f + 0.3f) + 0.5f)
             + (int)(hsh((unsigned)across + salt) % 5u)) % wrap;
    float n = 0.62f * seamNoise(along, across, wrap, 16, salt) + 0.38f * seamNoise(along, across, wrap, 4, salt + 991u);
    char ch = BACKWALL_ART[b].rows[y][x];
    n += ch == '0' ? -0.10f : ch == 'a' || ch == 'A' ? -0.05f : ch >= '3' ? 0.05f : 0.0f;   // its dark lines come first
    n = 0.5f + (n - 0.5f) * 1.8f;
    n = n < 0.03f ? 0.03f : n > 0.97f ? 0.97f : n;
    int ox, oy;
    wallOrigin(mix > n ? b : a, &ox, &oy);
    return (oy + y) * ATLAS_W + ox + x;
}
static void madePaint(int slot, const int* src);
static void seamNext(void) {                               // the next SEAM_STEP pixels; a finished wall is painted
    int v = seamDone / (64 * 64), k0 = seamDone % (64 * 64), dir = v % NUM_SEAM_DIRS, tile = v / NUM_SEAM_DIRS, ph = (viewZ & 3) * 16;
    unsigned salt = 7000u * (unsigned)(dir + 1) + (unsigned)viewB;
    for (int k = k0; k < k0 + SEAM_STEP; k++) {
        int x, y;
        seamXY(k, &x, &y);
        // d = pixels past the start of this tile, going down the mine (which way the art runs: wallFace in cave3d.c)
        int d = dir == SEAM_LEFT ? x + ph : dir == SEAM_RIGHT ? ph - 1 - x : dir == SEAM_FLOOR ? ph - 1 - y : y + ph;
        d = (d & 63) + tile * 64;
        float mix = seamMix((d + 0.5f) / (viewLen * 16.0f));
        seamSrc[v][k] = seamPick(viewA, viewB, x, y, d, dir == SEAM_LEFT || dir == SEAM_RIGHT ? y : x, 1024, mix, salt);
    }
    seamDone += SEAM_STEP;
    if (seamDone % (64 * 64) == 0) madePaint(WALL_SLOT_SEAM + v, seamSrc[v]);
}
static void leadFind(void) {
    for (int k = 0; k < 64 * 64; k++) {
        int x, y;
        seamXY(k, &x, &y);
        leadSrc[k] = seamPick(leadSec, leadTo, x, y, x, y, 64, leadPart ? 0.5f : 0.27f, 77u + (unsigned)leadTo);
    }
}

// Which walls move now: the ones in the 3D view and the floor's own (the bottom screen shows it).
// One wall a frame, each every 3rd frame, and up to 3 made walls. Calls send(section) when a wall
// changed.
static void animateWalls(int cave, int floor, int frame, void (*send)(int)) {
    if (cave != bakedWorld) return;
    int last = 0, to = mineLeadsTo(cave, floor, &last), sec0 = mineSection(cave, floor), part = floor == last;
    if (to < 0) leadSec = -1;
    else if (leadSec != sec0 || leadTo != to || leadPart != part) {
        leadSec = sec0; leadTo = to; leadPart = part;
        leadFind();
        madePaint(WALL_SLOT_LEAD, leadSrc);
    }
    int want[5] = { viewEye, viewA, viewB, sec0, to }, secs[WALLS_LIVE], n = 0;
    for (int i = 0; i < 5; i++) {
        bool dup = want[i] < 0 || worldOfSection(want[i]) != cave;
        for (int j = 0; j < n; j++) dup = dup || secs[j] == want[i];
        if (!dup && n < WALLS_LIVE) secs[n++] = want[i];
    }
    int turn = frame % 3;
    if (turn < n) {
        int sec = secs[turn];
        const BackWallArt* w = &BACKWALL_ART[sec];
        bool changed = true;
        if (w->anim == BWA_WORMS) {
            if (wormSec != sec) wormsFind(sec);
            changed = wormsPaint(frame);
        } else {
            int k = -1;                             // where its shapes are kept, or a place nobody needs now
            for (int i = 0; i < WALLS_LIVE; i++) if (featSec[i] == sec) k = i;
            for (int i = 0; i < WALLS_LIVE && k < 0; i++) {
                bool used = false;
                for (int j = 0; j < n; j++) used = used || featSec[i] == secs[j];
                if (!used) k = i;
            }
            if (featSec[k] != sec) { featFind(k, sec); glowSec[k] = -1; }
            if (glowSec[k] != sec) glowFind(k, sec);
            featPaint(k, frame);                    // (moving shapes + the big shapes' glow)
        }
        if (changed && send) send(sec);
    }
    if (leadSec >= 0 && frame % 6 == 0) madePaint(WALL_SLOT_LEAD, leadSrc);
    if (viewA < 0) return;
    if (seamDone < NUM_SEAMS * 64 * 64) { seamNext(); return; }   // still working them out, ahead of time
    // the 8 round you every 4th frame, the 8 further off (in the dark) every 8th
    int near = (int)floorf((viewZ - viewEyeZ) / SEAM_TILE - 0.5f);
    near = near < 0 ? 0 : near > SEAM_TILES - 2 ? SEAM_TILES - 2 : near;
    for (int i = 0; i < 2; i++) {
        int v = near * NUM_SEAM_DIRS + (frame & 3) * 2 + i;
        madePaint(WALL_SLOT_SEAM + v, seamSrc[v]);
    }
    int v = ((near + 2) * NUM_SEAM_DIRS + (frame & 7)) % NUM_SEAMS;
    madePaint(WALL_SLOT_SEAM + v, seamSrc[v]);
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
    blockArtSlotXY(slot, px, py);
    *px += (piece & 3) * 16;
    *py += (piece >> 2) * 16;
}
static int backWallSlot(int cave, int floor) {
    int sec = mineSection(cave, floor);
    return leadSec == sec && mineLeadsTo(cave, floor, NULL) >= 0 ? WALL_SLOT_LEAD : blockArtWallSlot(sec);
}

const unsigned int* blockArtPixels(void) { return pix; }

static void bakeAll(int cave, const unsigned char rgb[][3], int tintPct, int tr, int tg, int tb) {
    for (int i = 0; i < ORE_ART_COUNT; i++) { bakeOreHD(i, rgb[i], tintPct, tr, tg, tb); shrinkOre(i); }
    if (cave < 0) cave = 0;
    if (cave > 4) cave = 4;
    bakeWalls(cave);
    bakedWorld = cave;
    for (int k = 0; k < WALLS_LIVE; k++) glowSec[k] = featSec[k] = -1;
    viewEye = viewA = viewB = leadSec = -1;
    wormSec = -1;
}

void blockArtView(int secEye, int secA, int secB, int z0, int len, float eyeZ, int hurry) {
    if (bakedWorld < 0 || worldOfSection(secEye) != bakedWorld) return;
    viewEye = secEye;
    viewEyeZ = eyeZ;
    if (secA < 0) { viewA = viewB = -1; return; }
    if (secA != viewA || secB != viewB || z0 != viewZ || len != viewLen) {
        viewA = secA; viewB = secB; viewZ = z0; viewLen = len;
        seamDone = 0;
    }
    if (hurry == 1 && seamDone < NUM_SEAMS * 64 * 64) seamNext();       // (blockArtAnimate does the other one)
    while (hurry > 1 && seamDone < NUM_SEAMS * 64 * 64) seamNext();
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
static void madePaint(int slot, const int* src) {
    int ax, ay;
    blockArtSlotXY(slot, &ax, &ay);
    for (int k = 0; k < 64 * 64; k++) {
        int x, y;
        seamXY(k, &x, &y);
        pix[(ay + y) * ATLAS_W + ax + x] = pix[src[k]];
    }
}
void blockArtExit(void) {}
void blockArtBake(int cave, const unsigned char rgb[][3], int tintPct, int tr, int tg, int tb) {
    bakeStatic();
    bakeAll(cave, rgb, tintPct, tr, tg, tb);
}
void drawOreBlock(int ore, float x, float y, int shadePct, int crackStage) {
    if (ore < 0 || ore >= ORE_ART_COUNT) return;
    blitAt((ore % 16) * 16, (ore / 16) * 16, x, y, 15, 15, shadePct);
    int c = SLOT_CRACK + (crackStage > BLOCKART_CRACKS ? BLOCKART_CRACKS : crackStage) - 1;
    if (crackStage > 0) blitAt((c % 16) * 16, (c / 16) * 16, x, y, 15, 15, 100);
}
void drawBackWall(int cave, int floor, float x, float y, int cx, int cy, unsigned seed) {
    int px, py;
    wallPieceXY(backWallSlot(cave, floor), wallPiece(cx, cy, seed), &px, &py);
    blitAt(px, py, x, y, 16, 16, 100);
}
#else
// ---- 3DS: one texture, one quad per cell ----
static C3D_Tex atlas;
static bool ready;
static Tex3DS_SubTexture subs[NUM_SLOTS + WALL_SLOT_SEAM * 16];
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
    for (int y = 0; y < 256 + 64; y++)             // (the made walls below go straight into the texture)
        for (int x = 0; x < ATLAS_W; x++) dst[swz(x, y)] = pix[y * ATLAS_W + x];
    C3D_TexFlush(&atlas);
    lagMark(LAG_M_ORES);
}
void blockArtInit(void) {
    if (!C3D_TexInit(&atlas, ATLAS_W, ATLAS_H, GPU_RGBA8)) return;
    C3D_TexSetFilter(&atlas, GPU_NEAREST, GPU_NEAREST);          // crisp pixels
    C3D_TexSetWrap(&atlas, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);
    memset(pix, 0, sizeof pix);
    bakeStatic();
    for (int s = 0; s < NUM_SLOTS; s++) setSub(&subs[s], (s % 16) * 16, (s / 16) * 16, 15);
    for (int s = 0; s < WALL_SLOT_SEAM; s++)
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
    } else {                                       // moving shapes: the whole 64 x 64 wall
        for (int y = ay; y < ay + 64; y++)
            for (int x = ax; x < ax + 64; x++) dst[swz(x, y)] = pix[y * ATLAS_W + x];
    }
    GSPGPU_FlushDataCache(dst + ((ay >> 3) * (ATLAS_W >> 3) << 6), 64 * ATLAS_W * sizeof(u32));
}
void blockArtAnimate(int cave, int floor, int frame) {
    if (!ready) return;
    animateWalls(cave, floor, frame, sendWall);
}
// Copy a made wall's pixels from the walls it mixes straight into the texture (8 rows of 8 tiles)
static void madePaint(int slot, const int* src) {
    if (!ready) return;
    int ax, ay;
    blockArtSlotXY(slot, &ax, &ay);
    for (int ty = 0; ty < 8; ty++) {
        u32* dst = (u32*)atlas.data + swz(ax, ay + ty * 8);
        for (int k = 0; k < 8 * 64; k++) dst[k] = pix[src[k]];
        GSPGPU_FlushDataCache(dst, 8 * 64 * sizeof(u32));
        src += 8 * 64;
    }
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
    if (crackStage > 0) drawSlot(SLOT_CRACK + (crackStage > BLOCKART_CRACKS ? BLOCKART_CRACKS : crackStage) - 1, x, y, C2D_Color32(255, 255, 255, 255));
}
void drawBackWall(int cave, int floor, float x, float y, int cx, int cy, unsigned seed) {
    if (!ready) return;
    drawSlot(NUM_SLOTS + backWallSlot(cave, floor) * 16 + wallPiece(cx, cy, seed), x, y, C2D_Color32(255, 255, 255, 255));
}
#endif
