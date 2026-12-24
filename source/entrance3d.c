// The cave entrances, one per world. See entrance3d.h.
#include "entrance3d.h"
#include "mesh3d.h"
#include "tex3d.h"
#include "vox3d.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979f
#endif

#define CLIFF_TOP 10.0f            // cave3d.c CLIFF_H
enum { HAVEN, CRIMSON, FROST, FUNGAL, CELESTIAL };

static unsigned hs(unsigned x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16; return x; }
static float hf(int x, int y, int seed) {          // 0..1
    return (hs((unsigned)x * 73856093u ^ (unsigned)y * 19349663u ^ (unsigned)seed * 83492791u) & 0xffffff) * (1.0f / 16777216.0f);
}
static int   wr(int v, int n) { v %= n; return v < 0 ? v + n : v; }
static float cl(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }

// ===================================================================
//  Tiles: 32 x 32 texels for 2 x 2 world units, painted from short
//  color ramps (dark .. light) like the rest of the pixel art
// ===================================================================
#define TN 32
#define TILES 16
typedef unsigned char Ramp[5][3];
static uint32_t* AP;                                // the atlas being painted
static int TT;                                      // the tile being painted
static void tput(int x, int y, int r, int g, int b) {
    x = wr(x, TN); y = wr(y, TN);
    r = r < 0 ? 0 : r > 255 ? 255 : r; g = g < 0 ? 0 : g > 255 ? 255 : g; b = b < 0 ? 0 : b > 255 ? 255 : b;
    AP[((TT >> 2) * TN + y) * GATE_ATLAS + (TT & 3) * TN + x] = (uint32_t)r << 24 | (uint32_t)g << 16 | (uint32_t)b << 8 | 255u;
}
static void tclear(int x, int y) { AP[((TT >> 2) * TN + wr(y, TN)) * GATE_ATLAS + (TT & 3) * TN + wr(x, TN)] = 0; }
static void tr(int x, int y, const Ramp r, float k) { int i = (int)(cl(k) * 4.999f); tput(x, y, r[i][0], r[i][1], r[i][2]); }
static float vn(float x, float y, int cx, int cy, int seed) {      // value noise, cx x cy cells, wraps round the tile
    float fx = x * cx / TN, fy = y * cy / TN;
    int ix = (int)floorf(fx), iy = (int)floorf(fy);
    float u = fx - ix, v = fy - iy;
    u = u * u * (3 - 2 * u); v = v * v * (3 - 2 * v);
    float a = hf(wr(ix, cx), wr(iy, cy), seed), b = hf(wr(ix + 1, cx), wr(iy, cy), seed);
    float c = hf(wr(ix, cx), wr(iy + 1, cy), seed), d = hf(wr(ix + 1, cx), wr(iy + 1, cy), seed);
    return (a + (b - a) * u) * (1 - v) + (c + (d - c) * u) * v;
}
static float wd(float a, float b) { float d = a - b; if (d > TN * 0.5f) d -= TN; if (d < -TN * 0.5f) d += TN; return d; }
#define EACH for (int y = 0; y < TN; y++) for (int x = 0; x < TN; x++)

// Rounded stones packed together (n x n of them): lit from the top left, dark joints. glowing: the joints are that color
static void tStones(const Ramp r, int n, int seed, const unsigned char* joint) {
    EACH {
        float d1 = 1e9f, d2 = 1e9f, bx = 0, by = 0; int id = 0;
        for (int j = 0; j < n; j++) for (int i = 0; i < n; i++) {
            float cx = (i + 0.2f + 0.6f * hf(i, j, seed) + (j & 1) * 0.5f) * TN / n, cy = (j + 0.2f + 0.6f * hf(i, j, seed + 1)) * TN / n;
            float dx = wd(x + 0.5f, cx), dy = wd(y + 0.5f, cy) * 1.25f, d = sqrtf(dx * dx + dy * dy);
            if (d < d1) { d2 = d1; d1 = d; bx = dx; by = dy; id = j * n + i; } else if (d < d2) d2 = d;
        }
        float e = d2 - d1;
        if (e < 1.3f) { if (joint) tput(x, y, joint[0], joint[1], joint[2]); else tr(x, y, r, 0.0f); continue; }
        float k = 0.42f + 0.26f * hf(id, 3, seed) - 0.035f * (bx + by) + 0.10f * (hf(x / 2, y / 2, seed + 5) - 0.5f);
        if (e < 2.8f) k += bx + by < 0 ? 0.18f : -0.18f;
        tr(x, y, r, k);
    }
}
// Dressed blocks, two courses of 16 px with bevels; chips
static void tBlocks(const Ramp r, int bw, int bh, int seed) {
    EACH {
        int row = y / bh, xx = wr(x + (row & 1) * bw / 2, TN), col = xx / bw, lx = xx % bw, ly = y % bh;
        float k = 0.46f + 0.20f * (hf(col, row, seed) - 0.5f) + 0.24f * (vn(x, y, 8, 8, seed + 1) - 0.5f);
        if (lx == 0 || ly == 0) k = 0.0f;
        else if (lx == 1 || ly == 1) k += 0.26f;
        else if (lx == bw - 1 || ly == bh - 1) k -= 0.18f;
        if (hf(x / 2, y / 2, seed + 2) > 0.95f) k -= 0.2f;
        tr(x, y, r, k);
    }
}
// Boards with grain; along: 0 = the grain runs up, 1 = sideways. w = board width in texels
static void tWood(const Ramp r, int along, int w, int seed) {
    EACH {
        int a = along ? y : x, b = along ? x : y, board = a / w, e = a % w;
        float grain = vn((float)a * 1.0f, (float)b, 16, 3, seed) * 0.5f + vn((float)a, (float)b, 32, 6, seed + 1) * 0.35f;
        float k = 0.22f + 0.62f * grain + 0.14f * (hf(board, 0, seed + 2) - 0.5f);
        float ky = (hf(board, 1, seed + 3)) * TN, dx = (e - w * 0.5f), dy = wd((float)b, ky) * 0.6f, d = sqrtf(dx * dx + dy * dy);
        if (w > 5 && d < 3.2f) k = d < 1.2f ? 0.05f : d < 2.2f ? 0.55f : 0.25f;                  // a knot
        if (e == 0) k = 0.0f; else if (e == 1) k += 0.12f;
        tr(x, y, r, k);
    }
}
static void tShingles(const Ramp r, const Ramp moss, int seed) {
    EACH {
        int row = y / 8, xx = wr(x + (row & 1) * 4, TN), col = xx / 8, lx = xx % 8, ly = y % 8;
        float k = 0.62f + 0.3f * (hf(col, row, seed) - 0.5f) - 0.035f * ly;
        bool gap = lx == 0 || (ly == 7 && (lx < 2 || lx == 7));
        if (gap || ly == 0) k = 0.05f; else if (ly == 6 || ly == 7) k += 0.22f;
        const Ramp* q = moss && hf(col, row, seed + 1) > 0.72f && ly > 1 && hf(x / 2, y / 2, seed + 2) > 0.35f ? (const Ramp*)moss : (const Ramp*)r;
        tr(x, y, *q, k);
    }
}
// Soft lumps (snow, moss, dirt, leaves): size = lumps across, big contrast for leaves
static void tLumps(const Ramp r, int size, float lo, float hi, int seed) {
    EACH {
        float n = 0.6f * vn(x, y, size, size, seed) + 0.4f * vn(x, y, size * 2, size * 2, seed + 1);
        float up = vn(x, y + 1.5f, size, size, seed);
        tr(x, y, r, lo + (hi - lo) * (n + 0.7f * (n - up)));
    }
}
static void tSpecks(int n, int seed, int r, int g, int b, int star) {
    for (int i = 0; i < n; i++) {
        int x = (int)(hf(i, 0, seed) * TN), y = (int)(hf(i, 1, seed) * TN);
        tput(x, y, r, g, b);
        if (i < star) { tput(x + 1, y, r, g, b); tput(x - 1, y, r, g, b); tput(x, y + 1, r, g, b); tput(x, y - 1, r, g, b); }
    }
}
// Smooth folds running up the tile (ice, stalks, flutes): n folds
static void tFolds(const Ramp r, int n, float wob, int seed) {
    EACH {
        float fx = x + wob * (vn(x, y, 3, 4, seed) - 0.5f) * 8.0f, t = fx * n / TN;
        t -= floorf(t);
        float k = 0.22f + 0.72f * sinf(t * (float)M_PI) + (t < 0.42f ? 0.10f : -0.08f) + 0.22f * (vn(x, y, 8, 5, seed + 1) - 0.5f);
        tr(x, y, r, k);
    }
}
// Cracks that branch down the tile, in color c (core) and c2 (edge)
static void tVeins(int n, int seed, const unsigned char c[3], const unsigned char c2[3]) {
    for (int i = 0; i < n; i++) {
        float x = hf(i, 0, seed) * TN, y = hf(i, 1, seed) * TN, a = 1.2f + 1.0f * hf(i, 2, seed);
        for (int k = 0; k < 20; k++) {
            if (k % 5 == 4) a = 0.5f + 2.2f * hf(i, k, seed + 1);
            x += cosf(a); y += sinf(a);
            for (int d = -1; d <= 1; d += 2) tput((int)x + d, (int)y, c2[0], c2[1], c2[2]);
        }
        x = hf(i, 0, seed) * TN; y = hf(i, 1, seed) * TN; a = 1.2f + 1.0f * hf(i, 2, seed);
        for (int k = 0; k < 20; k++) {
            if (k % 5 == 4) a = 0.5f + 2.2f * hf(i, k, seed + 1);
            x += cosf(a); y += sinf(a);
            tput((int)x, (int)y, c[0], c[1], c[2]);
        }
    }
}
// A cut face: facets meeting on slanted edges
static void tFacets(const Ramp r, int seed) {
    EACH {
        int ridge = 13 + (y > 20 ? 2 : 0);
        float slope = (x < ridge ? x : 2 * ridge - x) * 0.8f + y;
        int band = (int)floorf(slope / 10.667f);
        float in = slope - band * 10.667f, k = (x < ridge ? 0.62f : 0.36f) + 0.34f * (hf(wr(band, 3), x < ridge, seed) - 0.5f);
        if (x == ridge || x == ridge + 1) k = 0.95f; else if (in < 1.0f) k += 0.3f; else if (in < 2.0f) k -= 0.16f;
        tr(x, y, r, k + 0.12f * (vn(x, y, 4, 4, seed + 1) - 0.5f));
    }
}
static void tMetal(const Ramp r, int seed, bool rivets) {
    EACH {
        float k = 0.5f + 0.34f * (vn(x, y, 5, 5, seed) - 0.5f) + (y % 16 < 2 ? 0.24f : y % 16 > 13 ? -0.24f : 0);
        if (rivets) { int lx = x % 8 - 4, ly = y % 16 - 8; if (lx * lx + ly * ly < 5) k = lx + ly < 0 ? 0.98f : 0.22f; }
        tr(x, y, r, k);
    }
}
static void tPlain(void) { TT = 15; EACH { int v = 236 + (int)(19 * hf(x / 2, y / 2, 77)); tput(x, y, v, v, v); } }

// Little pictures drawn from strings: '.' leaves the tile alone, ' ' cuts a hole
static void tPict(const char* const* rows, int n, int x0, int y0, int zoom, const char* keys, const unsigned char (*cols)[3]) {
    for (int j = 0; j < n; j++) for (int i = 0; rows[j][i]; i++) {
        char c = rows[j][i];
        const char* k = strchr(keys, c);
        for (int a = 0; a < zoom; a++) for (int b = 0; b < zoom; b++) {
            int x = x0 + i * zoom + b, y = y0 + j * zoom + a;
            if (x >= TN || y >= TN) continue;
            if (c == ' ') tclear(x, y); else if (k) tput(x, y, cols[k - keys][0], cols[k - keys][1], cols[k - keys][2]);
        }
    }
}

// ---- each world's tiles ----
enum { H_FIELD, H_WOODV, H_WOODH, H_SHINGLE, H_IRON, H_LEAF, H_END, H_ORE, H_ROPE, H_EARTH, H_GLASS, H_CRATE, H_EMBLEM, H_BARREL, H_IVY };
enum { C_BASALT, C_VEIN, C_LAVA, C_BONE, C_OBSID, C_COLUMN, C_HIDE, C_IRON, C_EYE };
enum { F_SLATE, F_FLOW, F_ICE, F_SNOW, F_RUNES, F_SILVER, F_FLAKE, F_DEEP };
enum { G_STEM, G_CAP, G_GILL, G_SPOT, G_ROOT, G_MOSS, G_SHELF, G_VINE, G_BULB, G_HOLE };
enum { S_NIGHT, S_PALE, S_GOLD, S_CHART, S_CRYSTAL, S_MOON, S_STAR, S_PHASES, S_FLOOR };
#define T_PLAIN 15

static const Ramp R_WOOD = { { 58, 36, 22 }, { 92, 58, 34 }, { 124, 82, 48 }, { 152, 104, 62 }, { 182, 132, 82 } };
static const Ramp R_IRON = { { 34, 36, 44 }, { 56, 60, 70 }, { 84, 88, 100 }, { 118, 124, 138 }, { 168, 176, 190 } };
static const Ramp R_GOLD = { { 122, 70, 24 }, { 176, 112, 36 }, { 222, 160, 56 }, { 250, 206, 96 }, { 255, 244, 178 } };

static void paintHaven(void) {
    static const Ramp field = { { 62, 56, 56 }, { 112, 104, 98 }, { 146, 137, 126 }, { 178, 168, 152 }, { 208, 200, 182 } };
    static const Ramp roof = { { 60, 28, 26 }, { 112, 48, 38 }, { 148, 66, 48 }, { 178, 88, 60 }, { 208, 122, 84 } };
    static const Ramp moss = { { 40, 62, 34 }, { 62, 98, 44 }, { 86, 130, 54 }, { 114, 160, 66 }, { 150, 192, 88 } };
    static const Ramp leaf = { { 24, 60, 34 }, { 40, 96, 44 }, { 62, 130, 54 }, { 92, 164, 68 }, { 140, 204, 96 } };
    static const Ramp coal = { { 34, 34, 42 }, { 58, 58, 68 }, { 82, 82, 94 }, { 108, 108, 122 }, { 140, 142, 156 } };
    static const Ramp rope = { { 104, 78, 44 }, { 144, 112, 66 }, { 178, 144, 90 }, { 206, 174, 116 }, { 230, 204, 150 } };
    static const Ramp earth = { { 66, 44, 30 }, { 92, 64, 42 }, { 114, 82, 54 }, { 138, 102, 68 }, { 162, 126, 88 } };
    static const Ramp glass = { { 255, 150, 50 }, { 255, 184, 74 }, { 255, 212, 110 }, { 255, 234, 160 }, { 255, 250, 214 } };
    TT = H_FIELD;   tStones(field, 4, 11, NULL);
    TT = H_WOODV;   tWood(R_WOOD, 0, 16, 21);
    TT = H_WOODH;   tWood(R_WOOD, 1, 16, 23);
    TT = H_SHINGLE; tShingles(roof, moss, 31);
    TT = H_IRON;    tMetal(R_IRON, 41, true);
    TT = H_LEAF;    tLumps(leaf, 8, -0.15f, 1.15f, 51); tSpecks(6, 52, 250, 226, 110, 0); tSpecks(5, 53, 250, 250, 250, 0);
    TT = H_END;     EACH { int lx = x % 16 - 8, ly = y % 16 - 8; float d = sqrtf(lx * lx + ly * ly + lx * 0.6f); tr(x, y, R_WOOD, ((int)(d * 1.1f)) & 1 ? 0.55f : 0.86f - 0.03f * d); }
    TT = H_ORE;     tStones(coal, 6, 61, NULL);
    for (int i = 0; i < 13; i++) {                                                  // copper, gold and a blue gem or two
        static const unsigned char K[3][2][3] = { { { 226, 138, 74 }, { 255, 196, 130 } }, { { 246, 196, 62 }, { 255, 240, 160 } }, { { 70, 170, 230 }, { 190, 240, 255 } } };
        int x = (int)(hf(i, 0, 63) * TN), y = (int)(hf(i, 1, 63) * TN), c = i % 5 == 4 ? 2 : i & 1;
        for (int k = 0; k < 6; k++) tput(x + k % 3, y + k / 3, K[c][0][0], K[c][0][1], K[c][0][2]);
        tput(x, y, K[c][1][0], K[c][1][1], K[c][1][2]);
    }
    TT = H_ROPE;    EACH { int s = wr(x + y, 4); tr(x, y, rope, s == 0 ? 0.05f : s == 1 ? 0.5f : s == 2 ? 0.95f : 0.6f); }
    TT = H_EARTH;   tLumps(earth, 7, 0.0f, 1.0f, 71); tSpecks(12, 72, 150, 146, 140, 0);
    TT = H_GLASS;   EACH { int lx = x % 8, d = abs(lx - 4) + abs(y % 16 - 9) / 2; tr(x, y, glass, 1.0f - d * 0.17f); }
    TT = H_CRATE;   tWood(R_WOOD, 1, 8, 81);                                          // a crate's side: a frame, a brace, nails
    EACH {
        bool fr = x < 4 || x > 27 || y < 4 || y > 27, br = abs(x - y) < 3;
        if (!fr && !br) continue;
        bool edge = x == 3 || x == 28 || y == 3 || y == 28 || (!fr && abs(x - y) == 2);
        tr(x, y, R_WOOD, edge ? 0.1f : 0.72f + 0.2f * (hf(x / 3, y / 3, 83) - 0.5f));
        if (fr && (x % 28 == 2) && (y % 28 == 2)) tput(x, y, 190, 196, 206);
    }
    TT = H_EMBLEM;  EACH tclear(x, y);                                                // two crossed pickaxes
    {
        static const char* const P[16] = {
            "  iii      iii  ", " iiwii    iiwii ", "ii  wii  iiw  ii", "i    iiiiii    i", "i    whiihw    i", "    wh iiii hw  ",
            "     hh iihh    ", "      hhhh      ", "      hhhh      ", "     hh  hh     ", "    hh    hh    ", "   hh      hh   ",
            "  hh        hh  ", " hh          hh ", " h            h ", "                " };
        static const unsigned char C[3][3] = { { 150, 158, 176 }, { 228, 234, 244 }, { 146, 98, 56 } };
        tPict(P, 16, 0, 0, 2, "iwh", C);
    }
    TT = H_BARREL;  tWood(R_WOOD, 0, 5, 85);
    TT = H_IVY;     EACH tclear(x, y);                                                // strands of ivy hanging down
    for (int i = 0; i < 9; i++) {
        int len = 12 + (int)(hf(i, 0, 91) * 20), x = 1 + i * 7 / 2;
        for (int y = 0; y < len && y < TN; y++) {
            if (y % 5 == 4) x += hf(i, y, 92) > 0.5f ? 1 : -1;
            int xx = x < 1 ? 1 : x > 30 ? 30 : x, sd = (y / 3 + i) & 1 ? 1 : -1, k = 1 + (int)(hf(i, y / 3, 93) * 3.99f);
            tput(xx, y, 40, 84, 40);
            if (y < 4 || y % 3 != 2) { int lx = xx + sd * (1 + (y % 3 == 0)); if (lx >= 0 && lx < TN) tr(lx, y, leaf, k * 0.24f); lx = xx + sd; if (lx >= 0 && lx < TN) tr(lx, y, leaf, k * 0.24f + 0.12f); }
            if (y < 3 && xx < TN - 2) { tr(xx + 1, y, leaf, 0.5f); tr(xx + 2, y, leaf, 0.7f); }
        }
    }
}
static void paintCrimson(void) {
    static const Ramp basalt = { { 22, 16, 22 }, { 42, 30, 38 }, { 62, 46, 54 }, { 86, 64, 70 }, { 118, 88, 90 } };
    static const Ramp hide = { { 40, 12, 18 }, { 74, 20, 28 }, { 104, 32, 38 }, { 136, 48, 48 }, { 176, 74, 62 } };
    static const Ramp bone = { { 120, 88, 70 }, { 172, 138, 108 }, { 208, 178, 142 }, { 232, 210, 176 }, { 250, 238, 212 } };
    static const Ramp obsid = { { 18, 10, 22 }, { 34, 20, 40 }, { 56, 34, 60 }, { 96, 62, 92 }, { 178, 132, 160 } };
    static const Ramp lava = { { 206, 40, 14 }, { 242, 86, 18 }, { 255, 138, 30 }, { 255, 196, 62 }, { 255, 246, 170 } };
    static const unsigned char hot[3] = { 255, 214, 90 }, edge[3] = { 230, 74, 20 };
    TT = C_BASALT; tStones(basalt, 3, 11, NULL);
    TT = C_VEIN;   tStones(basalt, 3, 11, NULL); tVeins(5, 13, hot, edge);
    TT = C_LAVA;   EACH { float n = 0.55f * vn(x, y, 6, 3, 21) + 0.45f * vn(x, y, 10, 5, 22); tr(x, y, lava, 1.35f * n - 0.12f); }
    TT = C_BONE;   EACH { float n = vn(x, y, 5, 8, 31); int l = wr(y + (int)(3 * vn(x, y, 4, 4, 32)), 11); tr(x, y, bone, 0.66f + 0.55f * (n - 0.5f) + (l == 1 && n > 0.5f ? 0.14f : 0)); }
    for (int i = 0; i < 5; i++) {                                                     // hairline cracks and a few pits
        int cx = (int)(hf(i, 0, 33) * TN), cy = (int)(hf(i, 1, 33) * TN);
        for (int k = 0; k < 7; k++) { tr(cx, cy, bone, 0.1f); cy++; if (hf(i, k, 34) > 0.55f) cx += hf(i, k, 35) > 0.5f ? 1 : -1; }
    }
    TT = C_OBSID;  tFacets(obsid, 41);
    TT = C_COLUMN; EACH {                                                             // basalt columns: joints here and there, a lit edge
        int c = x / 8, lx = x % 8, j = wr(y + (int)(hf(c, 0, 51) * 32), 16);
        float k = lx == 0 ? 0.0f : lx < 3 ? 0.80f : lx < 6 ? 0.5f : 0.3f;
        if (j == 0) k = 0.02f; else if (j == 1) k += 0.18f;
        tr(x, y, basalt, k + 0.2f * (vn(x, y, 8, 8, 52) - 0.5f));
    }
    TT = C_HIDE;   EACH {                                                             // overlapping scales
        int row = y / 6, xx = wr(x + (row & 1) * 4, 32), lx = xx % 8 - 4, ly = y % 6;
        float d = sqrtf(lx * lx * 1.1f + ly * ly * 1.4f), k = 0.72f - 0.07f * d + 0.24f * (hf(xx / 8, row, 61) - 0.5f);
        if (d > 5.0f) k = 0.05f; else if (ly == 0) k += 0.18f;
        tr(x, y, hide, k);
    }
    TT = C_IRON;   tMetal(R_IRON, 71, true);
    TT = C_EYE;    EACH { float dx = (x - 15.5f) / 15.5f, dy = (y - 15.5f) / 15.5f, d = sqrtf(dx * dx + dy * dy); bool slit = fabsf(dx) < 0.16f * (1.0f - dy * dy) + 0.02f; if (slit) tput(x, y, 60, 8, 8); else tr(x, y, lava, 1.05f - 0.75f * d + 0.2f * (vn(x, y, 6, 6, 81) - 0.5f)); }
}
static void paintFrost(void) {
    static const Ramp slate = { { 30, 42, 66 }, { 52, 68, 98 }, { 76, 94, 128 }, { 104, 124, 160 }, { 150, 172, 204 } };
    static const Ramp flow = { { 74, 138, 196 }, { 110, 178, 226 }, { 150, 208, 242 }, { 196, 232, 252 }, { 244, 252, 255 } };
    static const Ramp ice = { { 52, 116, 196 }, { 84, 160, 226 }, { 128, 200, 244 }, { 184, 230, 252 }, { 248, 254, 255 } };
    static const Ramp snow = { { 178, 200, 230 }, { 208, 224, 244 }, { 228, 240, 252 }, { 244, 250, 255 }, { 255, 255, 255 } };
    static const Ramp deep = { { 14, 38, 88 }, { 24, 62, 124 }, { 38, 92, 162 }, { 60, 128, 200 }, { 110, 180, 236 } };
    TT = F_SLATE;  tBlocks(slate, 16, 16, 11);
    TT = F_FLOW;   tFolds(flow, 5, 1.0f, 21); tSpecks(10, 22, 255, 255, 255, 2);
    TT = F_ICE;    tFacets(ice, 31); tSpecks(6, 32, 255, 255, 255, 2);
    TT = F_SNOW;   tLumps(snow, 5, 0.15f, 1.0f, 41); tSpecks(6, 42, 200, 226, 250, 0);
    TT = F_DEEP;   tFolds(deep, 4, 1.4f, 51); tSpecks(8, 52, 170, 220, 250, 1);
    TT = F_SILVER; { static const Ramp r = { { 70, 86, 116 }, { 112, 130, 162 }, { 156, 176, 206 }, { 200, 216, 238 }, { 246, 252, 255 } }; tMetal(r, 61, false); }
    TT = F_RUNES;  EACH tclear(x, y);                                                 // a column of four runes, twice
    {
        static const char* const R[32] = {
            "   x  x ", "   xxx  ", "   x    ", "   xxx  ", "   x  x ", "   x    ", "   x    ", "        ",
            "  x   x ", "  xx  x ", "  x x x ", "  x  xx ", "  x   x ", "  x   x ", "  x   x ", "        ",
            "    x   ", "   xxx  ", "  x x x ", "    x   ", "    x   ", "    x   ", "    x   ", "        ",
            "   x    ", "   xx   ", "   x x  ", "   xx   ", "   xx   ", "   x x  ", "   x  x ", "        " };
        static const unsigned char C[1][3] = { { 150, 240, 255 } };
        for (int i = 0; i < 4; i++) tPict(R, 32, i * 8, 0, 1, "x", C);
    }
    TT = F_FLAKE;  EACH tclear(x, y);                                                 // a big snowflake
    for (int a = 0; a < 6; a++) {
        float c = cosf(a * 1.0472f), s = sinf(a * 1.0472f);
        for (int k = 0; k < 15; k++) {
            float px = 15.5f + s * k, py = 15.5f - c * k;
            tput((int)px, (int)py, 236, 250, 255); tput((int)(px + 0.6f), (int)py, 200, 236, 255);
            if (k == 6 || k == 10) for (int sd = -1; sd <= 1; sd += 2) for (int j = 1; j < (k == 6 ? 5 : 4); j++) {
                float ca = cosf(a * 1.0472f + sd * 0.9f), sa = sinf(a * 1.0472f + sd * 0.9f);
                tput((int)(px + sa * j), (int)(py - ca * j), 214, 242, 255);
            }
        }
    }
}
static void paintFungal(void) {
    static const Ramp stem = { { 132, 112, 104 }, { 176, 156, 134 }, { 208, 192, 162 }, { 230, 218, 190 }, { 248, 242, 220 } };
    static const Ramp cap = { { 96, 22, 84 }, { 148, 38, 118 }, { 190, 58, 146 }, { 224, 92, 176 }, { 250, 146, 210 } };
    static const Ramp gill = { { 120, 60, 110 }, { 176, 104, 146 }, { 220, 154, 176 }, { 246, 202, 204 }, { 255, 234, 226 } };
    static const Ramp spot = { { 160, 236, 150 }, { 190, 250, 170 }, { 216, 255, 194 }, { 238, 255, 218 }, { 254, 255, 242 } };
    static const Ramp root = { { 46, 32, 40 }, { 74, 54, 58 }, { 102, 78, 76 }, { 132, 104, 94 }, { 168, 138, 118 } };
    static const Ramp moss = { { 26, 58, 48 }, { 44, 92, 62 }, { 66, 126, 76 }, { 98, 164, 90 }, { 156, 214, 112 } };
    static const Ramp shelf = { { 122, 52, 34 }, { 178, 84, 40 }, { 222, 126, 54 }, { 246, 176, 88 }, { 255, 226, 158 } };
    static const Ramp bulb = { { 60, 200, 140 }, { 90, 232, 160 }, { 136, 252, 180 }, { 196, 255, 208 }, { 246, 255, 236 } };
    TT = G_STEM;  tFolds(stem, 6, 1.6f, 11); tSpecks(7, 12, 150, 122, 116, 0);
    TT = G_CAP;   EACH { float n = 0.55f * vn(x, y, 4, 4, 21) + 0.45f * vn(x, y, 9, 9, 22); tr(x, y, cap, 0.06f + 0.92f * n); }
    TT = G_GILL;  EACH { int l = x % 4; tr(x, y, gill, (l == 0 ? 0.04f : l == 1 ? 0.55f : l == 2 ? 0.95f : 0.6f) + 0.14f * (vn(x, y, 4, 4, 31) - 0.5f)); }
    TT = G_SPOT;  tLumps(spot, 5, 0.2f, 1.05f, 41);
    TT = G_ROOT;  tFolds(root, 4, 2.6f, 51); tSpecks(6, 52, 98, 164, 90, 1);
    TT = G_MOSS;  tLumps(moss, 8, -0.1f, 1.15f, 61); tSpecks(7, 62, 200, 255, 150, 0);
    TT = G_SHELF; EACH { int l = wr(y + (int)(2.5f * vn(x, y, 4, 2, 71)), 8); tr(x, y, shelf, l < 2 ? 0.98f : 0.86f - 0.12f * l); }
    TT = G_VINE;  EACH tclear(x, y);                                                  // four vines with leaves, 8 texels wide each
    for (int i = 0; i < 4; i++) for (int y = 0; y < TN; y++) {
        int c = i * 8 + 3 + (int)floorf(1.4f * sinf(y * 0.39f + i * 1.7f) + 0.5f), sd = (y / 4 + i) & 1 ? 1 : -1;
        tr(c, y, moss, 0.35f); tr(c + 1, y, moss, 0.15f);
        if (y % 4 < 3) { tr(c + (sd > 0 ? 2 : -1), y, moss, 0.75f + 0.1f * (y % 4)); if (y % 4 == 1) tr(c + (sd > 0 ? 3 : -2), y, moss, 1.0f); }
    }
    TT = G_BULB;  EACH { float dx = (x % 16 - 7.5f) / 8, dy = (y % 16 - 6.0f) / 8; tr(x, y, bulb, 1.05f - 0.6f * sqrtf(dx * dx + dy * dy)); }
    TT = G_HOLE;  EACH { float dx = (x - 15.5f) / 15.5f, dy = (y - 13.0f) / 15.5f, d = sqrtf(dx * dx + dy * dy); tr(x, y, bulb, 0.95f - 0.8f * d); if (x == 15 || x == 16 || y == 15 || y == 16) tput(x, y, 74, 54, 58); }
}
static void paintCelestial(void) {
    static const Ramp night = { { 24, 18, 62 }, { 38, 28, 88 }, { 54, 40, 116 }, { 74, 56, 146 }, { 104, 82, 184 } };
    static const Ramp pale = { { 150, 134, 194 }, { 188, 174, 222 }, { 216, 204, 240 }, { 238, 230, 252 }, { 255, 252, 255 } };
    static const Ramp crys = { { 60, 96, 210 }, { 92, 150, 238 }, { 142, 204, 252 }, { 214, 190, 255 }, { 252, 246, 255 } };
    static const Ramp moon = { { 176, 170, 206 }, { 214, 208, 232 }, { 238, 234, 246 }, { 250, 248, 255 }, { 255, 255, 255 } };
    static const Ramp star = { { 255, 190, 80 }, { 255, 214, 110 }, { 255, 234, 150 }, { 255, 246, 200 }, { 255, 255, 240 } };
    TT = S_NIGHT;  EACH {
        float n = 0.65f * vn(x, y, 3, 3, 11) + 0.35f * vn(x, y, 8, 8, 12);
        if (fabsf(vn(x, y, 4, 4, 13) - 0.5f) < 0.02f) tput(x, y, 236, 190, 100); else tr(x, y, night, 0.05f + 0.95f * n);
    }
    tSpecks(11, 14, 226, 232, 255, 3);
    TT = S_PALE;   tFolds(pale, 4, 0.25f, 21);
    TT = S_GOLD;   tMetal(R_GOLD, 31, false);
    TT = S_CRYSTAL; tFacets(crys, 41); tSpecks(5, 42, 255, 255, 255, 2);
    TT = S_MOON;   tLumps(moon, 4, 0.25f, 1.05f, 51);
    for (int i = 0; i < 5; i++) { int cx = (int)(hf(i, 0, 52) * TN), cy = (int)(hf(i, 1, 52) * TN), r = 2 + i % 2; for (int b = -r; b <= r; b++) for (int a = -r; a <= r; a++) if (a * a + b * b <= r * r) tr(cx + a, cy + b, moon, a + b < 0 ? 0.05f : 0.35f); }
    TT = S_STAR;   EACH { float dx = (x - 15.5f) / 16, dy = (y - 15.5f) / 16; tr(x, y, star, 1.1f - 0.7f * sqrtf(dx * dx + dy * dy)); }
    // two carved bands a tile, 1 unit high each: constellations and the moon's phases, between gold rails
    for (int t = 0; t < 2; t++) {
        TT = t ? S_PHASES : S_CHART;
        EACH {
            int ly = y % 16;
            tr(x, y, night, 0.10f + 0.4f * vn(x, y, 4, 4, 61));
            if (ly < 2 || ly > 13) tr(x, y, R_GOLD, ly == 0 || ly == 14 ? 0.92f : 0.45f);
        }
        for (int b = 0; b < 2; b++) {
            if (t) for (int m = 0; m < 4; m++) for (int j = -3; j < 3; j++) for (int i = -3; i < 3; i++) {
                float dx = i + 0.5f, dy = j + 0.5f, off = m == 0 ? -9 : m == 1 ? -2.2f : m == 2 ? 9 : 2.2f;
                if (dx * dx + dy * dy > 9.5f) continue;
                bool dark = m == 2 || (m != 0 && (dx - off) * (dx - off) + dy * dy < 8.5f);
                if (dark) tput(4 + m * 8 + i, b * 16 + 8 + j, 82, 70, 140); else tput(4 + m * 8 + i, b * 16 + 8 + j, 255, 244, 206);
            } else {
                static const signed char S[7][2] = { { 2, 10 }, { 7, 5 }, { 13, 8 }, { 18, 4 }, { 22, 10 }, { 27, 7 }, { 34, 10 } };
                for (int i = 0; i < 6; i++) for (int k = 0; k <= 16; k++)
                    tput(S[i][0] + (S[i + 1][0] - S[i][0]) * k / 16, b * 16 + S[i][1] + (S[i + 1][1] - S[i][1]) * k / 16, 104, 112, 206);
                for (int i = 0; i < 6; i++) for (int k = -1; k <= 1; k++) { tput(S[i][0] + k, b * 16 + S[i][1], 255, 244, 206); tput(S[i][0], b * 16 + S[i][1] + k, 255, 244, 206); }
            }
        }
    }
    TT = S_FLOOR;  EACH {                                                             // inlaid paving
        int lx = x % 16, ly = y % 16, d = abs(lx - 8) + abs(ly - 8);
        if (d == 7 || d == 6) tr(x, y, R_GOLD, d == 7 ? 0.45f : 0.75f); else tr(x, y, d < 6 ? night : pale, 0.35f + 0.4f * vn(x, y, 6, 6, 71));
    }
}

// ===================================================================
//  The builder: voxel parts -> finished quads
// ===================================================================
typedef struct { unsigned char tile, glow, rot, cell; float c[3]; } Mat;   // rot: the picture turned a quarter; cell: voxels a tile spans (0 = 2 units)
typedef struct { float p[4][3], uv[4][2]; unsigned char sh[4], mat, lod, part, flip; } GQuad;   // sh: shade x 180; part: 0 = stands still, 1.. = moving piece; flip: which way its corners go round

#define MAX_MATS 48
#define MAX_PARTS 4
static Mat    M[MAX_MATS];
static int    nMat;
static GQuad* Q;
static int    nQ, capQ;
static int    bakedWorld = -1;
static int    shortWorld = -1;                      // there wasn't enough memory for this world's entrance (entrance3dRetry)
static unsigned builds;
static bool   lost;                                 // a list couldn't grow: faces are missing
static int    part;                                 // where new quads go
static int    partAt[MAX_PARTS + 2];                // the moving pieces' quads: [partAt[p], partAt[p + 1])
static VoxMesh tmp;

static int mt(int tile, float r, float g, float b) { Mat* m = &M[nMat]; memset(m, 0, sizeof *m); m->tile = (unsigned char)tile; m->c[0] = r; m->c[1] = g; m->c[2] = b; return nMat++; }
static int mg(int tile, float k) { int i = mt(tile, k, k, k); M[i].glow = 1; return i; }          // lights itself
static int mr(int tile, float k) { int i = mt(tile, k, k, k); M[i].rot = 1; return i; }

static void tileUV(int t, float a, float b, float uv[2]) {                 // a, b 0..1 across / up the tile
    const float in = 0.04f / GATE_ATLAS, s = (float)TN / GATE_ATLAS - 2 * in;
    a = a < 0 ? 0 : a > 1 ? 1 : a; b = b < 0 ? 0 : b > 1 ? 1 : b;
    uv[0] = (t & 3) * (float)TN / GATE_ATLAS + in + a * s;
    uv[1] = 1.0f - ((t >> 2) + 1) * (float)TN / GATE_ATLAS + in + b * s;
}
static GQuad* newQuad(void) {
    if (nQ >= capQ) {
        int c = capQ ? capQ * 3 / 2 : 3000;
        GQuad* n = (GQuad*)realloc(Q, sizeof(GQuad) * (size_t)c);
        if (!n) { lost = true; return NULL; }
        Q = n; capQ = c;
    }
    return &Q[nQ++];
}
// Sun from above and in front; darker near the ground and back against the cliff
static void shadeQuad(GQuad* q, const float n[3]) {
    float s = 0.74f + 0.27f * n[1] + 0.12f * n[2] + 0.05f * n[0];
    if (s < 0.40f) s = 0.40f;
    float u[3], v[3];
    for (int i = 0; i < 3; i++) { u[i] = q->p[1][i] - q->p[0][i]; v[i] = q->p[3][i] - q->p[0][i]; }
    q->flip = (u[1] * v[2] - u[2] * v[1]) * n[0] + (u[2] * v[0] - u[0] * v[2]) * n[1] + (u[0] * v[1] - u[1] * v[0]) * n[2] < 0;
    for (int k = 0; k < 4; k++) {
        float y = q->p[k][1], z = q->p[k][2], v = s;
        if (!part) {
            if (y < 0.8f && n[1] < 0.5f) v *= 0.70f + 0.375f * (y < 0 ? 0 : y);
            if (y < CLIFF_TOP && z < 1.0f) v *= 0.76f + 0.24f * (z < 0 ? 0 : z);
        }
        q->sh[k] = (unsigned char)(v * 180.0f);
    }
}

// Can the camera ever look at this side? It stays in town, never higher than a jump in third person.
// (Tops high up, backs and undersides near the ground are never seen, so they're never stored.)
static bool unseen(const float p[3], const float n[3]) {
    if (part) return false;
    if (n[2] < -0.35f) return true;                         // nobody gets behind it
    if (fabsf(p[0]) < 0.01f && fabsf(n[0]) > 0.99f) return true;   // where the two halves meet
    static const float LO[3] = { -26, 0.1f, 0 }, HI[3] = { 27, 5.7f, 45 };
    float m = 0;
    for (int i = 0; i < 3; i++) m += n[i] * ((n[i] > 0 ? HI[i] : LO[i]) - p[i]);
    return m <= 0;
}
static bool buried(const float p[4][3]) {                   // wholly in the ground or the cliff
    bool behind = true, under = true;
    for (int c = 0; c < 4; c++) {
        if (p[c][2] > 0.02f || p[c][1] > CLIFF_TOP) behind = false;
        if (p[c][1] > 0.02f) under = false;
    }
    return !part && (behind || under);
}

// the scratch grid, with a mirror so one description makes both sides
static int GW, GH, GD, MX;
static void grid(int w, int h, int d) { GW = w; GH = h; GD = d; voxBegin(w, h, d); }
static void S(int x, int y, int z, int c) { voxSet(MX ? GW - 1 - x : x, y, z, c); }
static int  at(int x, int y, int z) { return voxGet(MX ? GW - 1 - x : x, y, z); }
static void B(int x0, int y0, int z0, int x1, int y1, int z1, int c) {
    for (int y = y0; y < y1; y++) for (int z = z0; z < z1; z++) for (int x = x0; x < x1; x++) S(x, y, z, c);
}
static void EL(float cx, float cy, float cz, float rx, float ry, float rz, int c) {
    for (int y = (int)(cy - ry); y <= (int)(cy + ry); y++) for (int z = (int)(cz - rz); z <= (int)(cz + rz); z++) for (int x = (int)(cx - rx); x <= (int)(cx + rx); x++) {
        float a = (x + 0.5f - cx) / rx, b = (y + 0.5f - cy) / ry, e = (z + 0.5f - cz) / rz;
        if (a * a + b * b + e * e <= 1.0f) S(x, y, z, c);
    }
}
static void CY(float cx, float cz, float r, int y0, int y1, int c) {        // an upright cylinder
    for (int y = y0; y < y1; y++) for (int z = (int)(cz - r); z <= (int)(cz + r); z++) for (int x = (int)(cx - r); x <= (int)(cx + r); x++) {
        float a = x + 0.5f - cx, e = z + 0.5f - cz;
        if (a * a + e * e <= r * r) S(x, y, z, c);
    }
}

// The grid's faces into quads: voxels are v units; ox.. = voxel 0's place in voxels (keeps the tiles lined up)
static void meshOut(const VoxXf* xf, int ox, int oy, int oz, int cell, float k, int lod) {
    tmp.n = 0;
    voxMeshCell((int)(cell / k), NULL);
    voxMesh(&tmp, (float)ox, (float)oy, (float)oz, k);
    voxMeshCell(0, NULL);
    for (int i = 0; i < tmp.n; i++) {
        const VoxQuad* q = &tmp.q[i];
        const Mat* m = &M[q->col];
        float l[4][3], n[3];
        voxCorners(q, l);
        int a = q->dir >> 1, sg = q->dir & 1 ? -1 : 1;
        float len = 0;
        for (int e = 0; e < 3; e++) { n[e] = xf->m[e * 3 + a] * sg; len += n[e] * n[e]; }
        len = 1.0f / sqrtf(len);
        for (int e = 0; e < 3; e++) n[e] *= len;
        GQuad g;
        for (int c = 0; c < 4; c++) voxXfApply(xf, l[c], g.p[c]);
        if (unseen(g.p[0], n) || buried(g.p)) continue;
        int U = a == 0 ? 2 : 0, V = a == 1 ? 2 : 1;
        if (m->rot) { int t = U; U = V; V = t; }
        float cl2 = m->cell ? m->cell : (float)cell;
        float bu = floorf((l[0][U] + l[2][U]) * 0.5f / cl2) * cl2, bv = floorf((l[0][V] + l[2][V]) * 0.5f / cl2) * cl2;
        for (int c = 0; c < 4; c++) tileUV(m->tile, (l[c][U] - bu) / cl2, (l[c][V] - bv) / cl2, g.uv[c]);
        g.mat = q->col; g.lod = (unsigned char)lod; g.part = (unsigned char)part;
        shadeQuad(&g, n);
        GQuad* o = newQuad();
        if (o) *o = g;
    }
}
static int farSteps = 1;                            // how many times the far copy is halved (0: not there at all)
static void out(const VoxXf* xf, int ox, int oy, int oz, float v, bool farToo) {
    int cell = (int)(2.0f / v + 0.5f), w = GW, h = GH, d = GD;
    if (part) { meshOut(xf, ox, oy, oz, cell, 1.0f, MESH_ST_ALL); return; }
    meshOut(xf, ox, oy, oz, cell, 1.0f, MESH_ST_NEAR);
    if (!farToo || farSteps == 0) return;
    float k = 1;
    for (int i = 0; i < farSteps; i++, k *= 2) voxHalve(&w, &h, &d);        // the copy for far away
    meshOut(xf, ox, oy, oz, cell, k, MESH_ST_FAR);
}
// Voxel (0, 0, 0)'s low corner stands at x, y, z (mirrored: on the other side)
static void put(float v, float x, float y, float z) {
    if (MX) x = -(x + GW * v);
    VoxXf xf; voxXfIdent(&xf);
    int ox = (int)floorf(x / v + 0.5f), oy = (int)floorf(y / v + 0.5f), oz = (int)floorf(z / v + 0.5f);
    voxXfTrans(&xf, x - ox * v, y - oy * v, z - oz * v);
    voxXfScale(&xf, v);
    out(&xf, ox, oy, oz, v, true);
}
// Voxel point (px, py, pz) goes to x, y, z; turned about it by ry, then rz, then rx
static void putRot(float v, float x, float y, float z, float rx, float ry, float rz, float px, float py, float pz) {
    if (MX) { x = -x; ry = -ry; rz = -rz; px = GW - px; }
    VoxXf xf; voxXfIdent(&xf);
    voxXfTrans(&xf, x, y, z);
    if (ry != 0) voxXfRotY(&xf, ry);
    if (rz != 0) voxXfRotZ(&xf, rz);
    if (rx != 0) voxXfRotX(&xf, rx);
    voxXfScale(&xf, v);
    voxXfTrans(&xf, -px, -py, -pz);
    out(&xf, 0, 0, 0, v, true);
}
// A bar from a to b, r0 thick at a, r1 at b (half widths); round = cut corners
static void limb(float v, float ax, float ay, float az, float bx, float by, float bz, float r0, float r1, int c) {
    float dx = bx - ax, dy = by - ay, dz = bz - az, len = sqrtf(dx * dx + dy * dy + dz * dz);
    float R = r0 > r1 ? r0 : r1;
    int w = (int)(2 * R / v + 0.99f), h = (int)(len / v + 0.99f);
    if (w < 1) w = 1;
    if (h > VOX_MAX) h = VOX_MAX;
    grid(w, h, w);
    float m = w * 0.5f;
    for (int y = 0; y < h; y++) {
        float r = (r0 + (r1 - r0) * (y + 0.5f) / h) / v;
        for (int z = 0; z < w; z++) for (int x = 0; x < w; x++) {
            float a = fabsf(x + 0.5f - m), b = fabsf(z + 0.5f - m);
            if (w < 3 || (a < r && b < r && (r < 2.0f || a + b < r * 1.55f))) S(x, y, z, c);
        }
    }
    putRot(v, ax, ay, az, asinf(dz / len), 0, atan2f(-dx, dy), m, 0, m);
}
// ---- smooth shapes: horns, teeth, crystals, rings (a few quads each, the same near and far) ----
static void face4(int mat, const float p[4][3], float a0, float b0, float a1, float b1, const float from[3]) {   // from: a point inside
    GQuad g;
    float u[3], v[3], n[3], d = 0, l = 0;
    for (int i = 0; i < 3; i++) { u[i] = p[1][i] - p[0][i] + p[2][i] - p[3][i]; v[i] = p[3][i] - p[0][i] + p[2][i] - p[1][i]; }
    n[0] = u[1] * v[2] - u[2] * v[1]; n[1] = u[2] * v[0] - u[0] * v[2]; n[2] = u[0] * v[1] - u[1] * v[0];
    for (int i = 0; i < 3; i++) { d += n[i] * ((p[0][i] + p[2][i]) * 0.5f - from[i]); l += n[i] * n[i]; }
    if (l < 1e-12f) return;
    l = (d < 0 ? -1.0f : 1.0f) / sqrtf(l);
    for (int i = 0; i < 3; i++) n[i] *= l;
    if (unseen(p[0], n)) return;
    const float A[4] = { a0, a1, a1, a0 }, C[4] = { b0, b0, b1, b1 };
    memcpy(g.p, p, sizeof g.p);
    if (buried(p)) return;
    for (int k = 0; k < 4; k++) tileUV(M[mat].tile, A[k], C[k], g.uv[k]);
    g.mat = (unsigned char)mat; g.lod = MESH_ST_ALL; g.part = (unsigned char)part;
    shadeQuad(&g, n);
    GQuad* o = newQuad();
    if (o) *o = g;
}
// A tube through pts (x, y, z, radius), sides faces round, a tile every `rep` units along it
static void tube(const float (*pts)[4], int n, int sides, float rep, int mat) {
    float ring[2][12][3], along = 0, X[3] = { 1, 0, 0 };
    const float mx = MX ? -1.0f : 1.0f;
    for (int i = 0; i < n; i++) {
        const float* a = pts[i > 0 ? i - 1 : 0]; const float* b = pts[i < n - 1 ? i + 1 : n - 1];
        float t[3] = { b[0] - a[0], b[1] - a[1], b[2] - a[2] }, l = 1.0f / sqrtf(t[0] * t[0] + t[1] * t[1] + t[2] * t[2]), k, Y[3];
        for (int j = 0; j < 3; j++) t[j] *= l;
        if (i == 0) { X[0] = t[1]; X[1] = -t[0]; X[2] = 0; if (fabsf(t[0]) + fabsf(t[1]) < 0.1f) { X[0] = 1; X[1] = X[2] = 0; } }
        k = X[0] * t[0] + X[1] * t[1] + X[2] * t[2];
        for (int j = 0; j < 3; j++) X[j] -= t[j] * k;
        l = 1.0f / sqrtf(X[0] * X[0] + X[1] * X[1] + X[2] * X[2]);
        for (int j = 0; j < 3; j++) X[j] *= l;
        Y[0] = t[1] * X[2] - t[2] * X[1]; Y[1] = t[2] * X[0] - t[0] * X[2]; Y[2] = t[0] * X[1] - t[1] * X[0];
        for (int s = 0; s < sides; s++) {
            float an = (s + 0.5f) * 2 * (float)M_PI / sides, c = cosf(an) * pts[i][3], q = sinf(an) * pts[i][3];
            for (int j = 0; j < 3; j++) ring[1][s][j] = (pts[i][j] + X[j] * c + Y[j] * q) * (j == 0 ? mx : 1);
        }
        if (i > 0) {
            float d = 0;
            for (int j = 0; j < 3; j++) d += (pts[i][j] - pts[i - 1][j]) * (pts[i][j] - pts[i - 1][j]);
            d = sqrtf(d) / rep;
            float b0 = along - floorf(along); if (b0 + d > 1.001f) b0 = 0;
            const float in[3] = { (pts[i][0] + pts[i - 1][0]) * 0.5f * mx, (pts[i][1] + pts[i - 1][1]) * 0.5f, (pts[i][2] + pts[i - 1][2]) * 0.5f };
            for (int s = 0; s < sides; s++) {
                int e = (s + 1) % sides;
                float p[4][3];
                memcpy(p[0], ring[0][s], 12); memcpy(p[1], ring[0][e], 12); memcpy(p[2], ring[1][e], 12); memcpy(p[3], ring[1][s], 12);
                float a0 = (s % 3) / 3.0f;
                face4(mat, p, a0, b0, a0 + 0.333f, b0 + d, in);
            }
            along += d;
        }
        memcpy(ring[0], ring[1], sizeof ring[0]);
    }
}
static void spike(float ax, float ay, float az, float bx, float by, float bz, float r0, float r1, int sides, int mat) {
    const float P[2][4] = { { ax, ay, az, r0 }, { bx, by, bz, r1 } };
    float l = sqrtf((bx - ax) * (bx - ax) + (by - ay) * (by - ay) + (bz - az) * (bz - az));
    tube(P, 2, sides, l > 2 ? l : 2, mat);
}
// A crystal from its foot: leaning by rz (left) and rx (forward), a shaft that widens a little, then its point
static void shard(float x, float y, float z, float rz, float rx, float len, float r, int c) {
    float d[3] = { -sinf(rz) * cosf(rx), cosf(rz) * cosf(rx), sinf(rx) }, P[5][4];
    static const float T[5] = { 0, 0.34f, 0.68f, 0.86f, 1.0f }, W[5] = { 0.74f, 0.92f, 1.0f, 0.55f, 0.02f };
    for (int i = 0; i < 5; i++) {
        for (int j = 0; j < 3; j++) P[i][j] = (j == 0 ? x : j == 1 ? y : z) + d[j] * len * T[i];
        P[i][3] = r * W[i];
    }
    P[4][0] += r * 0.35f * cosf(rz); P[4][1] += r * 0.35f * sinf(rz);                 // the point sits off to one side
    float rep = len * 0.35f;
    tube((const float (*)[4])P, 5, 6, rep < 1.2f ? 1.2f : rep, c);
}
// A flat ring standing up, n pieces round: its face, rim and inside
static void hoop(float x, float y, float z0, float z1, float ri, float ro, int n, int mat, int side) {
    for (int i = 0; i < n; i++) {
        float a = (i + (side ? 0 : 0.5f)) * 2 * (float)M_PI / n, b = a + 2 * (float)M_PI / n, sa = sinf(a), ca = cosf(a), sb = sinf(b), cb = cosf(b);
        const float mid[3] = { x + (sa + sb) * 0.25f * (ri + ro), y + (ca + cb) * 0.25f * (ri + ro), (z0 + z1) * 0.5f };
        float u0 = (i % 4) * 0.25f, u1 = u0 + 0.25f, w = cl((ro - ri) / 2), dp = cl((z1 - z0) / 2);
        for (int f = 0; f < 4; f++) {
            if (f == 3 && !part) continue;                      // its back
            float R0 = f == 1 ? ro : ri, R1 = f == 2 ? ri : ro, zz0 = f == 1 || f == 2 ? z0 : f == 0 ? z1 : z0, zz1 = f == 3 ? z0 : z1;
            float p[4][3] = { { x + sa * R0, y + ca * R0, zz0 }, { x + sb * R0, y + cb * R0, zz0 }, { x + sb * R1, y + cb * R1, zz1 }, { x + sa * R1, y + ca * R1, zz1 } };
            face4(f == 0 || f == 3 ? mat : side ? side : mat, p, u0, 0, u1, f == 0 || f == 3 ? w : dp, mid);
        }
    }
}
// One flat picture (a whole tile, or part of it a0..a1 x b0..b1), its middle at x, y, z, turned to ry, leaning back by rx
static void decalPart(int mat, float x, float y, float z, float w, float h, float ry, float rx, float a0, float b0, float a1, float b1) {
    if (MX) { x = -x; ry = -ry; }
    VoxXf xf; voxXfIdent(&xf);
    voxXfTrans(&xf, x, y, z); voxXfRotY(&xf, ry); voxXfRotX(&xf, rx);
    const float L[4][3] = { { -w / 2, h / 2, 0 }, { w / 2, h / 2, 0 }, { w / 2, -h / 2, 0 }, { -w / 2, -h / 2, 0 } };
    const float A[4] = { a0, a1, a1, a0 }, C[4] = { b1, b1, b0, b0 };
    GQuad g;
    float n[3] = { xf.m[2], xf.m[5], xf.m[8] };
    for (int k = 0; k < 4; k++) { voxXfApply(&xf, L[k], g.p[k]); tileUV(M[mat].tile, MX ? 1 - A[k] : A[k], C[k], g.uv[k]); }
    g.mat = (unsigned char)mat; g.lod = MESH_ST_ALL; g.part = (unsigned char)part;
    shadeQuad(&g, n);
    GQuad* o = newQuad();
    if (o) *o = g;
}
static void decal(int mat, float x, float y, float z, float w, float h, float ry, float rx) { decalPart(mat, x, y, z, w, h, ry, rx, 0, 0, 1, 1); }
#define BOTH for (MX = 0; MX < 2; MX++)

// ===================================================================
//  Haven: the old mine
// ===================================================================
static void lanternHaven(float x, float y, float z, int iron, int glass) {   // hangs from y
    grid(9, 14, 9);
    B(1, 0, 1, 8, 1, 8, iron); B(2, 1, 2, 7, 7, 7, glass);
    for (int i = 0; i < 4; i++) B(i & 1 ? 7 : 1, 1, i & 2 ? 7 : 1, i & 1 ? 8 : 2, 7, i & 2 ? 8 : 2, iron);
    B(0, 7, 0, 9, 8, 9, iron); B(2, 8, 2, 7, 9, 7, iron); B(3, 9, 3, 6, 10, 6, iron); B(4, 10, 4, 5, 14, 5, iron);
    putRot(0.075f, x, y, z, 0, 0, 0, 4.5f, 14, 4.5f);
}
static void buildHaven(void) {
    int FIELD = mt(H_FIELD, 1, 1, 1), FIELDB = mt(H_FIELD, 0.86f, 0.92f, 1.02f), WV = mt(H_WOODV, 1, 1, 1), WH = mt(H_WOODH, 1, 1, 1);
    int WD = mt(H_WOODV, 0.74f, 0.70f, 0.70f), WDH = mt(H_WOODH, 0.74f, 0.70f, 0.70f), END = mt(H_END, 1, 1, 1), SH = mr(H_SHINGLE, 1.0f);
    int IRON = mt(H_IRON, 1, 1, 1), LEAF = mt(H_LEAF, 1, 1, 1), IVY = mt(H_IVY, 1, 1, 1), ORE = mt(H_ORE, 1, 1, 1), ROPE = mt(H_ROPE, 1, 1, 1);
    int GLASS = mg(H_GLASS, 1.0f), CRATE = mt(H_CRATE, 1, 1, 1), EMB = mt(H_EMBLEM, 1.1f, 1.1f, 1.1f), BAR = mt(H_BARREL, 1, 0.92f, 0.84f), RED = mt(T_PLAIN, 0.86f, 0.24f, 0.26f), YEL = mt(T_PLAIN, 1.0f, 0.84f, 0.28f);
    M[CRATE].cell = 8;
    BOTH {
        // the fieldstone piers, wider at the foot, ivy hanging over the top
        grid(20, 34, 13);
        for (int y = 0; y < 34; y++) {
            int foot = y < 10 ? (10 - y) / 3 : 0, st = y / 4;
            int w = 13 + foot + (hf(st, MX, 3) > 0.5f), d = 9 + foot / 2;
            for (int x = 0; x < w; x++) B(x, y, 0, x + 1, y + 1, d + (hf((x + (st & 1) * 2) / 4, st, 5) > 0.6f && x > 0 ? 1 : 0), FIELD);
        }
        for (int x = 4; x < 15; x++) for (int z = 3; z < 11; z++) if (hf(x / 3, z / 3, 12 + MX) > 0.4f) S(x, 33, z, LEAF);
        put(0.125f, 2.0f, 0, 0);
        decal(IVY, 3.12f, 3.05f, 1.36f, 1.7f, 2.3f, 0, 0);
        decal(IVY, 3.82f, 2.95f, 0.75f, 1.3f, 2.2f, (float)M_PI * 0.5f, 0);
        // boulders fallen off the cliff, moss on their backs, grass and flowers in front
        const float bv = 1.0f / 6;
        grid(30, 23, 13);
        EL(7, 5, 3, 7.5f, 10, 6, FIELDB); EL(17, 4, 3, 6, 7, 6, FIELDB); EL(25, 1.5f, 3, 4.5f, 4.5f, 4.5f, FIELDB);
        EL(11, 11, 2, 7, 7.5f, 4, FIELDB);
        for (int x = 0; x < 30; x++) for (int z = 0; z < 13; z++) {
            int y = 21; while (y > 0 && !at(x, y - 1, z)) y--;
            if (y > 3 && hf(x / 4, z / 4, 21 + MX) > 0.5f) S(x, y - 1, z, LEAF);
            if (y == 0 && z > 4 && hf(x, z, 22 + MX) > 0.90f) { int h = 1 + (int)(hf(x, z, 23) * 2.6f); B(x, 0, z, x + 1, h, z + 1, LEAF); if (h > 1) S(x, h, z, hf(x, z, 24) > 0.5f ? RED : YEL); }
        }
        farSteps = 2; put(bv, 3.7f, 0, 0); farSteps = 1;
        // stone above the mouth
        grid(29, 16, 7);
        B(0, 0, 0, 29, 16, 6, FIELD);
        put(0.125f, 0, 3.0f, 0);
        // the timber frame: post, lintel, brace, iron straps with bolts
        grid(6, 25, 6);
        B(0, 0, 0, 6, 25, 6, WV); B(0, 3, 0, 6, 5, 6, IRON); B(0, 20, 0, 6, 22, 6, IRON);
        put(0.125f, 2.0f, 0, 1.45f);
        grid(28, 6, 7);
        B(0, 0, 0, 28, 6, 7, WH); B(27, 0, 0, 28, 6, 7, END); B(18, 0, 0, 20, 6, 7, IRON);
        put(0.125f, 0, 3.02f, 1.38f);
        limb(0.1f, 2.15f, 2.05f, 1.82f, 1.35f, 3.05f, 1.82f, 0.14f, 0.14f, WD);
        // the porch roof: overlapping shingles, a bargeboard along the front, rafters under it
        grid(42, 9, 24);
        for (int x = 0; x < 42; x++) { int t = 5 + (x % 4 >= 2); B(x, 4, 0, x + 1, t + 1, 24, SH); }
        B(0, 3, 0, 42, 4, 23, WDH);
        B(0, 0, 21, 42, 4, 23, WH);
        for (int x = 6; x < 42; x += 9) B(x, 1, 2, x + 2, 3, 20, WDH);
        B(40, 1, 0, 42, 4, 23, WH);
        putRot(0.125f, 0, 7.05f, 0, 0, 0, -0.535f, 0, 5, 0);
        // the gable
        grid(33, 21, 3);
        for (int x = 0; x < 33; x++) for (int y = 0; y < 21; y++) if (y < 20 - x * 0.592f) { S(x, y, 0, WV); S(x, y, 1, WV); }
        B(0, 0, 0, 33, 2, 3, WDH);
        put(0.125f, 0, 4.4f, 2.05f);
        limb(0.125f, 3.6f, 3.0f, 0.9f, 3.6f, 4.75f, 0.9f, 0.2f, 0.2f, WD);
        // the headframe on the cliff: legs, rungs, crosses
        limb(0.125f, 2.05f, 5.2f, 0.35f, 0.85f, 10.9f, 0.35f, 0.17f, 0.17f, WD);
        limb(0.125f, 2.05f, 5.2f, 1.65f, 0.85f, 10.9f, 1.65f, 0.19f, 0.19f, WV);
        limb(0.1f, 1.62f, 7.2f, 1.62f, -1.18f, 9.2f, 1.62f, 0.1f, 0.1f, WD);
        lanternHaven(3.12f, 3.05f, 1.85f, IRON, GLASS);
        limb(0.1f, 0.55f, 11.1f, 0.45f, 0, 12.05f, 0.45f, 0.11f, 0.11f, WD);
        limb(0.1f, 0.55f, 11.1f, 1.55f, 0, 12.05f, 1.55f, 0.11f, 0.11f, WV);
        limb(0.0625f, 1.25f, 4.95f, 2.45f, 1.25f, 5.75f, 2.32f, 0.032f, 0.032f, IRON);    // the sign's chains
    }
    MX = 0;
    grid(27, 2, 3); B(0, 0, 0, 27, 2, 3, WH); put(0.125f, -1.7f, 9.1f, 1.5f);                 // rungs, the platform and its rail
    grid(20, 2, 18); B(0, 0, 0, 20, 2, 18, WH); put(0.125f, -1.25f, 10.9f, 0);
    limb(0.0625f, 1.08f, 6.2f, 1.0f, 1.08f, 12.0f, 1.0f, 0.045f, 0.045f, ROPE);               // the cable, down through the roof
    grid(4, 4, 24); B(0, 0, 0, 4, 4, 24, WD); put(0.125f, -0.25f, 7.0f, 0.02f);               // the ridge beam
    grid(12, 12, 2); for (int y = 0; y < 12; y++) { int in = y < 2 ? 2 - y : y > 9 ? y - 9 : 0; B(in, y, 0, 12 - in, y + 1, 2, y == 0 || y == 11 ? IRON : WD); }   // the miners' badge
    put(0.125f, -0.75f, 5.6f, 2.875f);
    decal(EMB, 0, 6.35f, 3.15f, 1.2f, 1.2f, 0, 0);
    // left: crates and a barrel; right: ore, with a pick stuck in it
    grid(8, 8, 8); B(0, 0, 0, 8, 8, 8, CRATE);
    putRot(0.125f, -4.75f, 0, 1.95f, 0, 0.25f, 0, 4, 0, 4);
    grid(8, 8, 8); B(0, 0, 0, 8, 8, 8, CRATE);
    putRot(0.105f, -4.65f, 1.0f, 1.9f, 0, -0.3f, 0, 4, 0, 4);
    grid(8, 10, 8); CY(4, 4, 3.7f, 0, 10, BAR); CY(4, 4, 4.3f, 2, 3, IRON); CY(4, 4, 4.3f, 7, 8, IRON); CY(4, 4, 2.8f, 9, 10, ORE);
    putRot(0.125f, -5.95f, 0, 1.95f, 0, 0.2f, 0, 4, 0, 4);
    grid(14, 7, 10); EL(7, 0, 5, 7, 6, 5, ORE); EL(10, 0, 6, 4, 4, 4, ORE);
    farSteps = 2; put(1.0f / 6, 3.95f, 0, 1.1f); farSteps = 1;
    limb(0.09f, 5.3f, 0.6f, 2.0f, 4.75f, 2.2f, 1.55f, 0.075f, 0.075f, WV);
    limb(0.09f, 4.2f, 1.98f, 1.55f, 4.78f, 2.2f, 1.55f, 0.03f, 0.11f, IRON); limb(0.09f, 5.35f, 2.12f, 1.55f, 4.78f, 2.2f, 1.55f, 0.03f, 0.11f, IRON);
    // the winding wheel turns
    part = 1;
    hoop(0, 0, -0.2f, 0.2f, 0.98f, 1.2f, 14, IRON, 0);
    for (int i = 0; i < 8; i++) { float a = i * (float)M_PI / 4; spike(0.12f * sinf(a), 0.12f * cosf(a), 0, 1.0f * sinf(a), 1.0f * cosf(a), 0, 0.09f, 0.08f, 4, i & 1 ? RED : WV); }
    grid(4, 4, 5); B(0, 0, 0, 4, 4, 5, IRON); putRot(0.1f, 0, 0, 0, 0, 0, 0, 2, 2, 2.5f);
    part = 0;
}

// ===================================================================
//  Crimson: the dragon skull
// ===================================================================
static float ell2(float x, float y, float cx, float cy, float rx, float ry, float rz) {    // how far an ellipsoid's front reaches at x, y
    float a = (x - cx) / rx, b = (y - cy) / ry, k = 1.0f - a * a - b * b;
    return k > 0 ? rz * sqrtf(k) : 0;
}
static void buildCrimson(void) {
    int BONE = mt(C_BONE, 1, 1, 1), BONED = mt(C_BONE, 0.62f, 0.50f, 0.48f), OBS = mt(C_OBSID, 1, 1, 1), COL = mt(C_COLUMN, 1.15f, 1.05f, 1.05f), BAS = mt(C_BASALT, 1.1f, 1, 1);
    int VEIN = mg(C_VEIN, 0.95f), LAVA = mg(C_LAVA, 1.0f), EYE = mg(C_EYE, 1.05f), HIDE = mt(C_HIDE, 1, 1, 1), IRON = mt(C_IRON, 0.8f, 0.72f, 0.72f);
    BOTH {
        // the skull, as deep as its shapes reach at every point
        grid(30, 37, 22);
        for (int y = 0; y < 37; y++) for (int x = 0; x < 30; x++) {
            float X = (x + 0.5f) / 6, Y = 3.0f + (y + 0.5f) / 6;
            if (Y < 3.45f && X < 1.95f) { S(x, y, 0, BONED); continue; }                       // the roof of the mouth
            float cran = ell2(X, Y, 0, 6.7f, 4.0f, 2.35f, 2.0f), snout = ell2(X, Y, 0, 4.55f, 2.45f, 1.55f, 3.0f), cheek = ell2(X, Y, 2.75f, 4.2f, 1.35f, 1.8f, 2.15f);
            float D = fmaxf(cran, fmaxf(snout, cheek));
            if (D <= 0) continue;
            int m = BONE;
            float yb = 6.28f + 0.36f * (X - 0.6f);                                            // the brow, rising outward
            if (X > 0.45f && X < 3.6f && fabsf(Y - yb) < 0.34f) D += 0.62f - fabsf(Y - yb) * 0.8f;
            float ex = X - 1.85f, ey = Y - 5.72f - 0.22f * ex, e = ex * ex / (0.95f * 0.95f) + ey * ey / (0.52f * 0.52f);
            if (e < 1.0f) { D = fminf(D, 0.85f); m = BONED; }
            float nx = (X - 0.62f) / 0.24f, ny = (Y - 5.0f - 0.5f * (X - 0.62f)) / 0.34f;
            if (nx * nx + ny * ny < 1.0f) { D -= 0.45f; m = VEIN; }
            float sx = (X - 3.15f) / 0.42f, sy = (Y - 4.75f) / 0.62f;                         // the hollow behind the cheek
            if (sx * sx + sy * sy < 1.0f) { D *= 0.55f; m = BONED; }
            if (X < 0.16f && Y > 5.4f && Y < 7.1f) { D -= 0.17f; m = BONED; }                 // the seam between the brows
            if (fabsf(Y - 3.62f) < 0.13f && snout > 0) m = BONED;                              // gums
            int d = (int)(D * 6 + 0.5f);
            for (int z = 0; z < d && z < 22; z++) S(x, y, z, m == VEIN && z < d - 1 ? BONED : m);
        }
        put(1.0f / 6, 0, 3.0f, 0);
        decal(EYE, 1.85f, 5.74f, 0.98f, 1.5f, 0.95f, 0.10f, 0);
        // jaw: the hinge beside the mouth, the lower jaw along the path with its teeth
        grid(12, 30, 21);
        for (int y = 0; y < 30; y++) { int w = 9 + (int)(2 * sinf(y * 0.21f)), d = y < 14 ? 18 : 18 - (y - 14) / 4; B(0, y, 0, w, y + 1, d, BONE); if (y > 6 && y < 22) B(w - 2, y, 4, w, y + 1, 10, BONED); }
        put(0.125f, 2.0f, 0, 0);
        grid(8, 7, 14);
        for (int z = 0; z < 14; z++) B(0, 0, z, 7 - z / 5, 6 - z / 4, z + 1, BONE);
        put(0.125f, 2.05f, 0, 2.2f);
        for (int i = 0; i < 4; i++) spike(2.32f, 0.35f, 2.35f + i * 0.44f, 2.24f, 1.32f - i * 0.12f + (i == 2 ? 0.3f : 0), 2.45f + i * 0.44f, 0.15f, 0.02f, 5, BONE);
        // fangs and teeth of the upper jaw
        spike(1.78f, 3.65f, 2.05f, 1.72f, 2.2f, 2.3f, 0.26f, 0.03f, 5, BONE);
        spike(1.28f, 3.6f, 2.52f, 1.26f, 2.82f, 2.62f, 0.18f, 0.03f, 5, BONE);
        spike(0.84f, 3.6f, 2.78f, 0.84f, 2.95f, 2.85f, 0.15f, 0.03f, 5, BONE);
        spike(0.36f, 3.6f, 2.88f, 0.36f, 2.72f, 2.98f, 0.19f, 0.03f, 5, BONE);
        // the horns: black glass in four bends, a bone collar at the root
        static const float H[6][4] = { { 2.6f, 7.7f, 0.9f, 0.62f }, { 3.9f, 8.7f, 1.5f, 0.54f }, { 4.95f, 9.9f, 1.8f, 0.43f }, { 5.35f, 11.2f, 1.6f, 0.31f }, { 5.05f, 12.4f, 1.2f, 0.19f }, { 4.45f, 13.2f, 0.9f, 0.03f } };
        tube(H, 6, 8, 2.0f, OBS);
        for (int i = 1; i < 4; i++) {                                                         // bands of bone round them
            float dx = H[i + 1][0] - H[i][0], dy = H[i + 1][1] - H[i][1], k = 0.12f;
            spike(H[i][0] - dx * k, H[i][1] - dy * k, H[i][2], H[i][0] + dx * k, H[i][1] + dy * k, H[i][2], H[i][3] + 0.11f, H[i][3] + 0.07f, 8, i == 1 ? BONE : HIDE);
        }
        spike(3.3f, 6.3f, 0.6f, 4.9f, 6.9f, 1.3f, 0.34f, 0.03f, 6, OBS);                  // spikes behind the cheek
        spike(3.5f, 4.9f, 0.5f, 4.8f, 5.2f, 1.2f, 0.28f, 0.03f, 6, OBS);
        spike(1.15f, 8.6f, 0.7f, 1.6f, 9.8f, 0.9f, 0.26f, 0.03f, 6, OBS);
        // basalt columns, a basin of lava between them, the fall's lip on the cliff
        grid(44, 46, 20);
        static const signed char K[11][5] = { { 1, 0, 6, 7, 30 }, { 7, 0, 5, 6, 19 }, { 5, 6, 6, 6, 11 }, { 30, 0, 7, 7, 38 }, { 36, 0, 6, 6, 25 }, { 35, 6, 6, 6, 14 }, { 30, 7, 5, 6, 20 }, { 11, 11, 6, 5, 6 }, { 17, 12, 7, 5, 4 }, { 24, 11, 6, 6, 7 }, { 40, 3, 4, 6, 8 } };
        for (int i = 0; i < 11; i++) {
            const signed char* k = K[i];
            int h = k[4] + (MX && i < 7 ? (i & 1 ? 3 : -3) : 0);
            B(k[0], 0, k[1], k[0] + k[2], h, k[1] + k[3], COL);
            B(k[0] + 1, h, k[1] + 1, k[0] + k[2] - 1, h + 1, k[1] + k[3] - 1, BAS);
        }
        B(12, 0, 0, 30, 3, 12, LAVA);
        put(0.125f, 3.45f, 0, 0);
        grid(22, 10, 10);
        B(0, 0, 0, 5, 9, 9, BAS); B(17, 0, 0, 22, 8, 9, BAS); B(1, 9, 1, 4, 10, 7, BAS); B(5, 0, 0, 17, 3, 5, VEIN);
        put(0.125f, 4.85f, 9.4f, 0);
        spike(1.1f, 7.6f, 2.35f, 2.9f, 8.6f, 1.6f, 0.06f, 0.06f, 4, IRON);                // the sign's chains, up to the horns
        spike(0.02f, 8.7f, 0.4f, 0.3f, 10.0f, 0.4f, 0.2f, 0.03f, 6, OBS);
    }
    MX = 0;
    grid(24, 1, 1); B(0, 0, 0, 24, 1, 1, IRON); put(0.11f, -1.32f, 8.3f, 2.12f);
}

// ===================================================================
//  Frost: the frozen fall
// ===================================================================
static void buildFrost(void) {
    int SL = mt(F_SLATE, 1, 1, 1), FLOW = mt(F_FLOW, 1, 1, 1), DEEP = mt(F_DEEP, 1.1f, 1.1f, 1.1f), ICE = mt(F_ICE, 1.05f, 1.05f, 1.05f), ICEL = mt(F_ICE, 1.3f, 1.22f, 1.12f);
    int SNOW = mt(F_SNOW, 1, 1, 1), RUNE = mg(F_RUNES, 1.1f), SILV = mt(F_SILVER, 1, 1, 1), FLAKE = mg(F_FLAKE, 1.0f), FLAME = mg(T_PLAIN, 1.0f), COREL = mg(T_PLAIN, 1.0f), ICEG = mg(F_ICE, 0.95f);
    M[FLAME].c[0] = 0.36f; M[FLAME].c[1] = 0.80f; M[COREL].c[0] = 0.85f;
    BOTH {
        // the fall: frozen ropes of ice side by side, dark clefts between them, ragged where it ends over the mouth
        for (int piece = 0; piece < 2; piece++) {
            grid(46, 42, 14);
            for (int i = 0; i < 15; i++) {
                int x0 = i * 3, w = 3, top = 84, end = i < 6 ? 25 + (int)(5 * hf(i, MX, 4)) : 0;
                float body = 3.5f + 5.0f * fabsf(sinf(i * 1.27f + 0.5f + MX * 0.8f)) - (i > 11 ? (i - 11) * 1.4f : 0);
                bool cleft = hf(i, MX, 6) > 0.72f && i > 0;
                if (cleft) body *= 0.45f;
                int k1 = 46 + (int)(14 * hf(i, MX, 7)), k2 = 18 + (int)(16 * hf(i, MX, 8));     // where it swells on the way down
                for (int y = end; y < top; y++) {
                    int d = (int)(body + (y < k1 ? 1.6f : 0) + (y < k2 ? 1.8f : 0) + 0.5f);
                    if (i < 6 && y < end + 5) d = d * (y - end + 3) / 8;
                    if (d < 1) d = 1;
                    if (y / 42 == piece) B(x0, y % 42, 0, x0 + w, y % 42 + 1, d > 14 ? 14 : d, cleft ? DEEP : FLOW);
                }
            }
            put(0.125f, 0, piece * 5.25f, 0);
        }
        grid(24, 5, 9);                                                                        // snow hanging over the edge of the cliff
        for (int x = 0; x < 24; x++) { int k = x / 3, h = 2 + (int)(2.6f * hf(k, MX, 9)), d = 6 + (int)(3 * hf(k, MX, 10)); B(x, 0, 0, x + 1, x > 21 ? 1 : h, d, SNOW); if (h > 3) B(x, h - 1, d - 1, x + 1, h, d, 0); }
        put(0.25f, 0, 9.7f, -0.6f);
        // the rune pillars, a silver band, a bowl of cold fire on top
        grid(11, 34, 11);
        for (int y = 0; y < 34; y++) { int in = y < 3 ? 0 : y > 30 ? 0 : 1 + (y > 20); B(in, y, in, 11 - in, y + 1, 11 - in, y == 3 || y == 30 ? SILV : SL); }
        put(0.125f, 2.02f, 0, 0.95f);
        decalPart(RUNE, 2.71f, 2.05f, 2.235f, 0.74f, 2.96f, 0, 0, 0, 0, 0.25f, 1);
        decalPart(RUNE, 2.13f, 2.05f, 1.64f, 0.74f, 2.96f, -(float)M_PI * 0.5f, 0, 0.25f, 0, 0.5f, 1);
        grid(13, 13, 13);
        CY(6.5f, 6.5f, 3.5f, 0, 2, SILV); CY(6.5f, 6.5f, 5.0f, 2, 3, SILV); CY(6.5f, 6.5f, 6.4f, 3, 5, SILV);
        CY(6.5f, 6.5f, 5.0f, 5, 6, FLAME); EL(6.5f, 6, 6.5f, 3.6f, 5, 3.6f, FLAME); EL(6.5f, 6, 6.5f, 2.0f, 6.5f, 2.0f, COREL);
        putRot(0.095f, 2.71f, 4.24f, 1.64f, 0, 0, 0, 6.5f, 0, 6.5f);
        // two great shards lean together over the mouth, the crown behind them
        shard(3.55f, 3.1f, 1.05f, 0.92f, 0.0f, 5.3f, 0.42f, ICE);
        static const float C[5][6] = { { 0.55f, 5.6f, 0.75f, -0.13f, 5.4f, 0.52f }, { 1.5f, 5.2f, 0.7f, -0.42f, 4.6f, 0.46f }, { 2.5f, 4.9f, 0.7f, -0.74f, 3.9f, 0.42f }, { 3.3f, 4.2f, 0.8f, -1.06f, 3.2f, 0.36f }, { 1.05f, 5.2f, 1.3f, -0.27f, 2.7f, 0.30f } };
        for (int i = 0; i < 5; i++) shard(C[i][0], C[i][1], C[i][2], C[i][3], 0.12f, C[i][4], C[i][5], i == 1 || i == 4 ? ICEL : ICE);
        // shards out of the ground, one glowing from inside, drifts of snow round them
        shard(4.5f, 0, 1.0f, -0.16f, 0.12f, 3.0f, 0.42f, ICE);
        shard(5.4f, 0, 0.9f, -0.42f, 0.18f, 2.3f, 0.36f, ICEL);
        shard(3.9f, 0, 1.55f, 0.10f, 0.34f, 1.6f, 0.26f, ICEG);
        shard(5.0f, 0, 1.6f, -0.30f, 0.42f, 1.35f, 0.24f, ICE);
        shard(6.5f, 0, 0.8f, -0.55f, 0.12f, 1.7f, 0.28f, ICEG);
        grid(27, 5, 14);
        EL(6, 0, 6, 6, 3.3f, 6, SNOW); EL(14, 0, 6, 7, 4.4f, 7, SNOW); EL(22, 0, 5, 5, 3.0f, 5, SNOW);
        farSteps = 2; put(0.1875f, 3.05f, 0, 0); farSteps = 1;
        // icicles
        for (int i = 0; i < 6; i++) { float x = 0.18f + i * 0.335f + 0.1f * hf(i, MX, 31), l = 0.35f + 0.5f * hf(i, MX, 32) + (i == 5 ? 0.35f : 0); spike(x, 3.62f, 0.72f, x, 3.62f - l - (i == 5 ? 0.3f : 0), 0.72f, 0.13f, 0.015f, 4, ICEL); }
        for (int i = 0; i < 5; i++) { float x = 3.7f + i * 0.4f, l = 0.6f + 0.9f * hf(i, MX, 33); spike(x, 5.3f - i * 0.28f, 1.12f, x, 5.3f - i * 0.28f - l, 1.12f, 0.13f, 0.015f, 4, ICEL); }
        spike(1.15f, 4.9f, 1.55f, 1.15f, 5.5f, 1.45f, 0.045f, 0.045f, 4, SILV);
    }
    MX = 0;
    decal(FLAKE, 0, 6.9f, 1.62f, 2.0f, 2.0f, 0, 0);
}

// ===================================================================
//  Fungal: the elder mushroom
// ===================================================================
static void toadstool(float v, float x, float z, float h, float r, float lean, int stem, int cap, int gill, int spot) {
    int R = (int)(r / v), H = (int)(h / v), w = R * 2 + 2, ch = R * 3 / 4 + 1;
    grid(w, H + ch, w);
    float m = w * 0.5f;
    CY(m, m, R * 0.30f + 0.8f, 0, H + 1, stem);
    CY(m, m, R * 0.36f + 1.4f, 0, 2, stem);
    for (int y = 0; y < ch; y++) { float t = (y + 0.3f) / ch; CY(m, m, R * sqrtf(1 - t * t) + 0.2f, H + y, H + y + 1, y ? cap : gill); }
    for (int zz = 0; zz < w; zz++) for (int xx = 0; xx < w; xx++) {
        int y = H + ch - 1; while (y > H && !at(xx, y, zz)) y--;
        if (y <= H + 1) continue;
        float a = (xx + (zz / 5 & 1) * 2) % 5 - 2.0f, b = zz % 5 - 2.0f;
        if (a * a + b * b < 1.4f) S(xx, y, zz, spot);
    }
    farSteps = r < 0.7f ? 0 : 1;
    putRot(v, x, 0, z, 0, 0, lean, m, 0, m);
    farSteps = 1;
}
static void buildFungal(void) {
    int STEM = mt(G_STEM, 1, 1, 1), STEMD = mt(G_STEM, 0.80f, 0.74f, 0.78f), CAP = mt(G_CAP, 1.12f, 1.05f, 1.1f), GILL = mg(G_GILL, 0.82f), SPOT = mg(G_SPOT, 0.98f), ROOT = mt(G_ROOT, 1.1f, 1.05f, 1.05f);
    int MOSS = mt(G_MOSS, 1, 1, 1), SHELF = mr(G_SHELF, 1.0f), VINE = mt(G_VINE, 1, 1, 1), BULB = mg(G_BULB, 1.0f), HOLE = mg(G_HOLE, 1.0f), TEAL = mt(G_CAP, 0.5f, 1.9f, 1.5f), GILLT = mg(G_GILL, 0.7f);
    M[GILLT].c[0] = 0.45f; M[GILLT].c[1] = 0.95f;
    BOTH {
        // the trunk, hollowed out where you walk in, a gnarled lip round the hole
        grid(34, 36, 20);
        for (int y = 0; y < 36; y++) for (int x = 0; x < 34; x++) {
            float X = (x + 0.5f) / 6, Y = (y + 0.5f) / 6;
            float R = 3.45f + 1.9f * expf(-Y / 0.75f) + 0.10f * sinf(Y * 2.2f + MX) + (Y > 4.8f ? (Y - 4.8f) * 0.5f : 0);
            if (X >= R) continue;
            bool hole = (X < 2.0f && Y < 2.72f) || (X * X / (2.0f * 2.0f) + (Y - 2.6f) * (Y - 2.6f) / (0.62f * 0.62f) < 1.0f && Y >= 2.6f) || (X < 1.55f && Y < 3.05f);
            if (hole) continue;
            float D = 2.35f * sqrtf(1.0f - (X / R) * (X / R)) + 0.16f * sinf(X * 6.0f + Y * 0.7f) * (Y < 5 ? 1 : 0.4f) + 0.5f * expf(-Y / 0.6f) * (0.5f + 0.5f * sinf(X * 4.2f));
            float lx = X / 2.42f, ly = (Y - 2.5f) / 1.18f, rim = Y < 2.5f ? lx : sqrtf(lx * lx + ly * ly);
            int m = STEM;
            if (rim < 1.0f) { D += 0.32f; m = ROOT; }
            else if (Y < 0.5f + 1.2f * hf(x / 5, MX, 3)) m = MOSS;
            else if (sinf(X * 6.0f + Y * 0.7f) < -0.75f) m = STEMD;
            int d = (int)(D * 6 + 0.5f);
            if (d < 1) d = 1;
            for (int z = 0; z < d && z < 20; z++) S(x, y, z, m);
        }
        put(1.0f / 6, 0, 0, 0);
        // the cap: a dome with a rolled rim, glowing gills under it, glowing spots
        grid(30, 22, 30);
        for (int y = 0; y < 22; y++) for (int z = 0; z < 30; z++) for (int x = 0; x < 30; x++) {
            float X = (x + 0.5f) / 4, Y = (y + 0.5f) / 4 - 0.75f, Z = (z + 0.5f) / 4 - 2.4f;            // from the middle of the cap
            float rr = X * X / (6.9f * 6.9f) + Z * Z / (4.3f * 4.3f);
            if (rr >= 1.0f) continue;
            float top = 4.1f * powf(1.0f - rr, 0.62f), bot = -0.75f + 1.15f * (1.0f - rr) * (rr < 0.93f ? 1 : 0.6f);
            if (Y > top + 0.1f || Y < bot) continue;
            S(x, y, z, Y - bot < 0.25f && rr < 0.9f ? GILL : CAP);
        }
        static const float P[12][3] = { { 1.4f, 4.12f, 0.5f }, { 3.7f, 3.5f, 0.55f }, { 5.7f, 2.3f, 0.5f }, { 0, 3.35f, 0.7f }, { 2.6f, 3.0f, 0.62f }, { 4.7f, 1.9f, 0.6f }, { 1.4f, 2.0f, 0.62f }, { 3.5f, 1.0f, 0.65f }, { 0, 0.7f, 0.75f }, { 2.2f, 0, 0.6f }, { 5.2f, 0.1f, 0.6f }, { 6.45f, 0.7f, 0.42f } };
        for (int i = 0; i < 12; i++) {
            float px = P[i][0] + (MX && P[i][0] > 0 ? 0.35f * (i % 3 - 1) : 0), pz = P[i][1], rr = px * px / (6.9f * 6.9f) + pz * pz / (4.3f * 4.3f), py = 4.1f * powf(rr < 0.97f ? 1.0f - rr : 0.03f, 0.62f);
            for (int y = 0; y < 22; y++) for (int z = 0; z < 30; z++) for (int x = 0; x < 30; x++) {
                float a = (x + 0.5f) / 4 - px, b = (y + 0.5f) / 4 - 0.75f - py, c = (z + 0.5f) / 4 - 2.4f - pz;
                if (at(x, y, z) == CAP && a * a + b * b + c * c < P[i][2] * P[i][2]) S(x, y, z, SPOT);
            }
        }
        put(0.25f, 0, 5.55f, -1.4f);
        // roots over the ground
        static const float RT[4][4][4] = {
            { { 3.0f, 1.3f, 1.2f, 0.46f }, { 3.6f, 0.62f, 1.9f, 0.40f }, { 4.4f, 0.36f, 2.3f, 0.26f }, { 5.1f, -0.05f, 2.9f, 0.10f } },
            { { 2.6f, 1.1f, 1.7f, 0.40f }, { 2.72f, 0.5f, 2.5f, 0.34f }, { 2.95f, 0.26f, 3.1f, 0.22f }, { 2.85f, -0.05f, 3.8f, 0.08f } },
            { { 3.6f, 1.4f, 0.6f, 0.44f }, { 4.6f, 0.60f, 0.9f, 0.40f }, { 5.7f, 0.34f, 1.0f, 0.26f }, { 6.8f, -0.05f, 1.6f, 0.10f } },
            { { 3.3f, 1.0f, 1.3f, 0.30f }, { 4.0f, 0.45f, 1.6f, 0.26f }, { 4.7f, 0.42f, 1.5f, 0.20f }, { 5.5f, -0.05f, 1.9f, 0.08f } } };
        for (int i = 0; i < 4; i++) tube(RT[i], 4, 6, 2.0f, ROOT);
        // shelves up the trunk, lit windows, toadstools at its foot
        for (int i = 0; i < 3; i++) {
            grid(12, 3, 8);
            for (int z = 0; z < 8; z++) for (int x = 0; x < 12; x++) { float a = (x - 5.5f) / (6.0f - i * 0.7f), b = z / (7.6f - i), q = a * a + b * b; if (q < 1) { S(x, 1, z, SHELF); S(x, 0, z, q < 0.7f ? GILL : SHELF); if (q < 0.5f) S(x, 2, z, SHELF); } }
            putRot(0.15f, 3.35f - 0.22f * i, 2.0f + i * 0.95f + MX * 0.25f, 0.55f + 0.18f * i, 0, 0.95f - 0.12f * i, 0, 6, 0, 0);
        }
        decal(HOLE, 2.42f, 4.55f, 1.86f, 0.75f, 0.85f, 0.72f, 0);
        toadstool(0.16f, 5.15f, 1.35f, 1.5f, 0.75f, -0.07f, STEM, MX ? TEAL : CAP, MX ? GILLT : GILL, SPOT);
        toadstool(0.19f, 6.25f, 0.85f, 2.4f, 1.0f, -0.10f, STEM, MX ? CAP : TEAL, MX ? GILL : GILLT, SPOT);
        toadstool(0.14f, 4.35f, 2.05f, 0.7f, 0.45f, 0.10f, STEM, TEAL, GILLT, SPOT);
        toadstool(0.16f, 7.3f, 1.3f, 0.9f, 0.55f, -0.15f, STEM, CAP, GILL, SPOT);
        // vines with light bulbs, hanging from the rim
        static const float W[6][3] = { { 1.5f, 3.75f, 1.0f }, { 2.75f, 3.45f, 1.9f }, { 3.7f, 3.0f, 1.2f }, { 4.7f, 2.45f, 2.3f }, { 5.6f, 1.6f, 1.5f }, { 6.2f, 0.75f, 2.4f } };
        for (int i = 0; i < 6; i++) {
            float len = W[i][2] + (MX ? 0.35f * (i & 1 ? -1 : 1) : 0);
            float x = W[i][0], z = W[i][1], y = 5.75f - len, u = (i & 3) * 0.25f;
            decalPart(VINE, x, 5.75f - len / 2, z, 0.42f, len, 0.5f, 0, u, 0, u + 0.25f, len / 2.4f);
            decalPart(VINE, x, 5.75f - len / 2, z, 0.42f, len, -0.9f, 0, u, 0, u + 0.25f, len / 2.4f);
            const float BU[5][4] = { { x, y + 0.14f, z, 0.05f }, { x, y + 0.04f, z, 0.17f }, { x, y - 0.12f, z, 0.21f }, { x, y - 0.27f, z, 0.13f }, { x, y - 0.35f, z, 0.02f } };
            tube(BU, 5, 6, 1.0f, BULB);
        }
        decalPart(VINE, 1.1f, 5.6f, 2.62f, 0.4f, 1.1f, 0, 0, 0.5f, 0, 0.75f, 0.5f);
    }
    MX = 0;
}

// ===================================================================
//  Celestial: the star gate
// ===================================================================
static void buildCelestial(void) {
    int NIGHT = mt(S_NIGHT, 1.1f, 1.1f, 1.1f), PALE = mt(S_PALE, 1, 1, 1), GOLD = mt(S_GOLD, 1.05f, 1.05f, 1.05f), CHART = mt(S_CHART, 1.15f, 1.15f, 1.15f), PH = mt(S_PHASES, 1.15f, 1.15f, 1.15f);
    int CRY = mt(S_CRYSTAL, 1.1f, 1.1f, 1.1f), CRYG = mg(S_CRYSTAL, 1.0f), MOON = mg(S_MOON, 0.98f), STAR = mg(S_STAR, 1.0f), FLOOR = mt(S_FLOOR, 1, 1, 1);
    BOTH {
        // the wall, a gold frame round the mouth
        grid(45, 42, 8);
        B(0, 24, 0, 45, 42, 5, NIGHT); B(16, 0, 0, 45, 24, 5, NIGHT);
        B(16, 0, 5, 18, 26, 7, GOLD); B(0, 24, 5, 18, 26, 7, GOLD);
        B(28, 6, 5, 34, 34, 6, PH); B(27, 5, 5, 35, 6, 6, GOLD); B(27, 34, 5, 35, 35, 6, GOLD); B(27, 6, 5, 28, 34, 6, GOLD); B(34, 6, 5, 35, 34, 6, GOLD);
        put(0.125f, 0, 0, 0);
        // the step the columns stand on
        grid(29, 3, 18);
        B(0, 0, 0, 29, 2, 18, NIGHT); B(0, 2, 0, 28, 3, 17, FLOOR); B(0, 1, 17, 29, 2, 18, GOLD);
        put(0.125f, 2.05f, 0, 0);
        for (int i = 0; i < 2; i++) {
            float cx = i ? 4.95f : 2.8f;
            grid(12, 38, 12);
            B(1, 0, 1, 11, 3, 11, NIGHT); CY(6, 6, 5, 3, 4, GOLD); CY(6, 6, 4.1f, 4, 32, PALE); CY(6, 6, 4.7f, 17, 19, GOLD);
            CY(6, 6, 4.7f, 32, 33, GOLD); CY(6, 6, 5.4f, 33, 35, PALE); B(0, 35, 0, 12, 38, 12, GOLD);
            put(0.125f, cx - 0.75f, 0.37f, 0.72f);
        }
        // the beam across: constellations between gold, a cornice on top
        grid(47, 10, 18);
        B(0, 0, 0, 46, 8, 17, CHART); B(0, 8, 0, 47, 10, 18, GOLD);
        put(0.125f, 0, 5.0f, 0);
        grid(24, 6, 14);
        B(0, 0, 0, 24, 3, 14, NIGHT); B(0, 2, 13, 24, 3, 14, GOLD); B(0, 3, 0, 14, 6, 12, NIGHT); B(0, 5, 11, 14, 6, 12, GOLD);
        put(0.125f, 0, 6.25f, 0);
        for (int i = 0; i < 4; i++) {                                                         // rays round the great ring
            float a = 0.42f + i * 0.52f, s = sinf(a), c = cosf(a), l = i & 1 ? 0.7f : 1.15f;
            spike(s * 2.78f, 9.45f + c * 2.78f, 1.05f, s * (2.85f + l), 9.45f + c * (2.85f + l), 1.05f, 0.24f, 0.01f, 4, GOLD);
        }
        // moons on the corners, crystals growing out of the roof and the ground
        grid(13, 20, 13);
        CY(6.5f, 6.5f, 4, 0, 1, GOLD); CY(6.5f, 6.5f, 2, 1, 3, GOLD); CY(6.5f, 6.5f, 3.4f, 3, 4, GOLD); EL(6.5f, 9, 6.5f, 5.0f, 5.0f, 5.0f, MOON);
        putRot(0.125f, 4.95f, 6.25f, 1.3f, 0, 0, 0, 6.5f, 0, 6.5f);
        shard(3.6f, 6.1f, 0.6f, -0.30f, 0.10f, 3.4f, 0.40f, CRY);
        shard(4.1f, 6.1f, 0.5f, -0.62f, 0.10f, 2.5f, 0.32f, CRYG);
        shard(3.0f, 6.1f, 0.9f, -0.10f, 0.16f, 1.8f, 0.26f, CRYG);
        shard(6.4f, 0, 0.9f, -0.22f, 0.12f, 2.9f, 0.40f, CRY);
        shard(7.2f, 0, 0.8f, -0.52f, 0.14f, 1.9f, 0.32f, CRYG);
        shard(6.2f, 0, 1.6f, 0.08f, 0.36f, 1.3f, 0.24f, CRYG);
        spike(1.15f, 4.55f, 1.2f, 1.15f, 5.05f, 1.2f, 0.05f, 0.05f, 4, GOLD);
    }
    MX = 0;
    hoop(0, 9.45f, 0.72f, 1.36f, 2.62f, 2.86f, 24, GOLD, 0);                                  // the great ring: two gold hoops, the night between them
    hoop(0, 9.45f, 0.86f, 1.26f, 2.44f, 2.62f, 24, NIGHT, NIGHT);
    hoop(0, 9.45f, 0.72f, 1.36f, 2.30f, 2.44f, 24, GOLD, 0);
    // moving: the inner ring with its three little worlds, the star, a hovering crystal
    part = 1;
    hoop(0, 0, -0.07f, 0.07f, 1.60f, 1.80f, 14, GOLD, 0);
    for (int i = 0; i < 3; i++) {
        float a = i * 2.0944f, x = 1.70f * sinf(a), y = 1.70f * cosf(a), r = i ? 0.21f : 0.30f;
        const float W[4][4] = { { x, y - r, 0, 0.02f }, { x, y - r * 0.5f, 0, r }, { x, y + r * 0.5f, 0, r }, { x, y + r, 0, 0.02f } };
        tube(W, 4, 6, 1.0f, i == 0 ? STAR : i == 1 ? CRYG : MOON);
    }
    part = 2;
    for (int i = 0; i < 10; i++) {                                                            // a five-pointed star, both sides
        float a = (i / 2) * 1.25664f, h = 0.6283f, z = i & 1 ? 0.24f : -0.24f;
        const float o[3] = { 0, 0, 0 }, p[4][3] = { { 0, 0, z }, { 0.42f * sinf(a - h), 0.42f * cosf(a - h), 0 }, { 1.05f * sinf(a), 1.05f * cosf(a), 0 }, { 0.42f * sinf(a + h), 0.42f * cosf(a + h), 0 } };
        face4(STAR, p, 0.5f, 0.5f, 1.0f, 1.0f, o);
    }
    part = 3;
    { static const float K[4][4] = { { 0, -0.5f, 0, 0.01f }, { 0, -0.1f, 0, 0.22f }, { 0, 0.25f, 0, 0.24f }, { 0, 0.85f, 0, 0.01f } }; tube(K, 4, 6, 1.4f, CRYG); }
    part = 0;
}

// ===================================================================
//  Light, the signs' places, what's solid
// ===================================================================
typedef struct { float x, y, z, r, rgb[3]; } Glow;              // light it throws on the entrance at night (both sides of x)
static const Glow GLOWS[5][3] = {
    { { 3.1f, 2.6f, 2.2f, 4.4f, { 1.6f, 0.95f, 0.38f } }, { 0, 5.6f, 3.2f, 2.8f, { 0.55f, 0.35f, 0.15f } } },
    { { 5.9f, 1.0f, 1.6f, 4.2f, { 1.35f, 0.50f, 0.14f } }, { 5.9f, 7.5f, 1.2f, 4.4f, { 0.9f, 0.32f, 0.08f } }, { 1.85f, 5.7f, 1.8f, 2.0f, { 1.1f, 0.5f, 0.12f } } },
    { { 2.7f, 4.9f, 2.0f, 3.8f, { 0.35f, 0.85f, 1.25f } }, { 3.9f, 0.9f, 2.0f, 2.8f, { 0.25f, 0.6f, 0.9f } }, { 0, 6.9f, 2.2f, 2.6f, { 0.3f, 0.6f, 0.85f } } },
    { { 2.8f, 4.4f, 3.4f, 4.0f, { 0.50f, 1.05f, 0.62f } }, { 5.6f, 1.8f, 2.2f, 3.4f, { 0.45f, 0.85f, 0.6f } }, { 0, 5.4f, 3.4f, 3.6f, { 0.95f, 0.5f, 0.75f } } },
    { { 0, 9.4f, 1.8f, 3.6f, { 1.0f, 0.80f, 0.42f } }, { 4.95f, 7.5f, 1.8f, 2.6f, { 0.8f, 0.78f, 0.95f } }, { 3.85f, 2.4f, 1.8f, 3.2f, { 0.45f, 0.65f, 1.15f } } },
};
static const float MOUTH[5][3] = { { 1, 1, 1 }, { 1.12f, 0.92f, 0.70f }, { 0.62f, 1.10f, 2.1f }, { 0.72f, 1.42f, 1.45f }, { 0.88f, 1.10f, 2.2f } };
const float* entrance3dLight(int world) { return MOUTH[world < 0 || world > 4 ? 0 : world]; }

void entrance3dSign(int world, float* y, float* z, float* w, float* lean) {
    static const float P[5][4] = { { 4.38f, 2.50f, 2.75f, 0 }, { 7.62f, 2.36f, 2.6f, 0.16f }, { 4.42f, 1.62f, 2.6f, 0 }, { 4.52f, 2.68f, 2.6f, 0 }, { 3.98f, 1.22f, 2.5f, 0 } };
    const float* p = P[world < 0 || world > 4 ? 0 : world];
    *y = p[0]; *z = p[1]; *w = p[2]; *lean = p[3];
}

typedef struct { float x0, x1, z, h; } Solid;                    // the same on both sides
static const Solid SOLIDS[5][4] = {
    { { 1.96f, 3.7f, 2.2f, 7.0f }, { 3.7f, 6.4f, 2.45f, 2.2f }, { 6.4f, 8.6f, 1.2f, 1.2f } },
    { { 1.98f, 3.1f, 3.8f, 1.2f }, { 1.98f, 3.6f, 2.5f, 8.5f }, { 3.6f, 8.8f, 2.2f, 4.5f } },
    { { 1.98f, 3.45f, 2.3f, 5.0f }, { 3.45f, 7.2f, 2.1f, 2.6f } },
    { { 1.98f, 3.0f, 3.0f, 5.6f }, { 3.0f, 4.9f, 2.6f, 5.6f }, { 4.9f, 7.8f, 1.9f, 2.4f } },
    { { 1.98f, 5.75f, 2.3f, 6.2f }, { 5.75f, 7.6f, 1.9f, 2.4f } },
};
static const float OVER[5] = { 2.9f, 3.1f, 1.7f, 4.6f, 2.3f };   // how far it reaches out over the path (above the mouth)
bool entrance3dSolid(int world, float x, float z) {
    if (world < 0 || world > 4) world = 0;
    if (z < 0 || z > 4.0f) return false;
    x = fabsf(x);
    for (int i = 0; i < 4; i++) { const Solid* s = &SOLIDS[world][i]; if (x >= s->x0 && x <= s->x1 && z <= s->z) return true; }
    return false;
}
bool entrance3dCamSolid(int world, float x, float y, float z) {
    if (world < 0 || world > 4) world = 0;
    if (z < 0 || z > 5.0f) return false;
    x = fabsf(x);
    const float g = 0.2f;                                        // the camera needs a little room
    if (x < (world == FUNGAL ? 6.5f : 3.8f) && z < OVER[world] + g && y > (world == FUNGAL && z > 2.6f ? 5.3f : 2.85f)) return true;
    for (int i = 0; i < 4; i++) { const Solid* s = &SOLIDS[world][i]; if (s->x1 > 0 && x >= s->x0 - g && x <= s->x1 + g && z <= s->z + g && y < s->h + g) return true; }
    return false;
}

// ===================================================================
//  Bake and draw
// ===================================================================
static void shape(int world) {
    static void (* const BUILD[5])(void) = { buildHaven, buildCrimson, buildFrost, buildFungal, buildCelestial };
    if (world == bakedWorld) return;
    bakedWorld = -1; shortWorld = world;                             // (put right when nothing failed)
    nMat = 1; nQ = 0; part = 0; MX = 0;
    tmp.cap = 4096; tmp.n = 0;
    tmp.q = (VoxQuad*)malloc(sizeof(VoxQuad) * (size_t)tmp.cap);
    if (!tmp.q) return;
    lost = false;
    BUILD[world]();
    free(tmp.q); tmp.q = NULL;
    MX = 0;
    if (lost) return;
    for (int p = 0, i = 0; p < MAX_PARTS + 2; p++) { while (i < nQ && Q[i].part < p) i++; partAt[p] = i; }   // (built in order: still pieces first)
    bakedWorld = world; shortWorld = -1;
}
void entrance3dRetry(int world) {
    static int wait, pause;
    if (world != shortWorld) { wait = pause = 0; return; }
    if (!pause) { wait = pause = 60; return; }
    if (--wait > 0) return;
    shape(world);
    if (bakedWorld == world) { builds++; pause = 0; return; }
    pause = pause < 600 ? pause * 2 : pause;
    wait = pause;
}
unsigned entrance3dVersion(void) { return builds; }
void entrance3dBake(int world, uint32_t* pix) {
    if (world < 0 || world > 4) world = 0;
    memset(pix, 0, sizeof(uint32_t) * GATE_ATLAS * GATE_ATLAS);
    AP = pix;
    tPlain();
    static void (* const PAINT[5])(void) = { paintHaven, paintCrimson, paintFrost, paintFungal, paintCelestial };
    PAINT[world]();
    AP = NULL;
    shape(world);
}

// Lamplight goes on top of the GPU's blue night light, so it's turned the other way first
static const float NIGHT_INV[3] = { 2.3f, 1.9f, 1.15f };
static void lit(const GQuad* q, const float o[3], bool night, float c[4][3]) {
    const Mat* m = &M[q->mat];
    for (int k = 0; k < 4; k++) {
        float s = q->sh[k] * (1.0f / 180.0f);
        if (m->glow) { s = 0.80f + 0.20f * s; for (int i = 0; i < 3; i++) c[k][i] = m->c[i] * s; continue; }
        float g[3] = { 1, 1, 1 };
        if (night) for (int j = 0; j < 3; j++) {                    // lamplight on the stone round it
            const Glow* w = &GLOWS[bakedWorld][j];
            if (w->r <= 0) continue;
            float dx = fabsf(q->p[k][0]) - w->x, dy = q->p[k][1] - w->y, dz = q->p[k][2] - w->z;
            float a = 1.0f - (dx * dx + dy * dy + dz * dz) / (w->r * w->r);
            if (a > 0) for (int i = 0; i < 3; i++) g[i] += a * w->rgb[i] * NIGHT_INV[i];
        }
        for (int i = 0; i < 3; i++) { float v = m->c[i] * s * g[i]; c[k][i] = (v > 1.95f ? 1.95f : v) * o[i]; }
    }
}

void entrance3dBuildStatic(const C3State* s) {
    if (bakedWorld != s->cave) return;
    bool low = c3Detail == C3_DETAIL_LOW;                           // Low detail: the simpler copy at any distance
    for (int i = 0; i < partAt[1]; i++) {
        const GQuad* q = &Q[i];
        if (low && q->lod == MESH_ST_NEAR) continue;
        meshStaticLod(low ? MESH_ST_ALL : q->lod);
        float c[4][3];
        lit(q, s->outside, s->night, c);
        if (q->flip) { meshQuadSeen(TEX_GATE, q->p, q->uv, c); continue; }
        float p[4][3], uv[4][2], cc[4][3];                          // the static layer wants V x U pointing out (lamp light, mesh3d.h)
        for (int k = 0; k < 4; k++) { memcpy(p[k], q->p[(4 - k) & 3], sizeof p[k]); memcpy(uv[k], q->uv[(4 - k) & 3], sizeof uv[k]); memcpy(cc[k], c[(4 - k) & 3], sizeof cc[k]); }
        meshQuadSeen(TEX_GATE, p, uv, cc);
    }
    meshStaticLod(MESH_ST_ALL);
}

static float EY[3];
static void drawPart(int p, const VoxXf* xf, const float o[3]) {
    if (p < 1 || p > MAX_PARTS) return;
    for (int i = partAt[p]; i < partAt[p + 1]; i++) {
        float w[4][3], c[4][3];
        for (int k = 0; k < 4; k += k == 1 ? 2 : 1) voxXfApply(xf, Q[i].p[k], w[k]);
        float u[3], v[3], e[3], n[3] = { 0, 0, 0 };                      // turned away from you?
        for (int j = 0; j < 3; j++) { u[j] = w[1][j] - w[0][j]; v[j] = w[3][j] - w[0][j]; e[j] = EY[j] - w[0][j]; }
        n[0] = u[1] * v[2] - u[2] * v[1]; n[1] = u[2] * v[0] - u[0] * v[2]; n[2] = u[0] * v[1] - u[1] * v[0];
        if ((n[0] * e[0] + n[1] * e[1] + n[2] * e[2]) * (Q[i].flip ? -1.0f : 1.0f) < 0) continue;
        voxXfApply(xf, Q[i].p[2], w[2]);
        if (meshHidden(w)) continue;
        lit(&Q[i], o, false, c);
        meshQuadSeen(TEX_GATE, w, Q[i].uv, c);
    }
}
static void place(VoxXf* xf, float x, float y, float z, float ry, float rz, float s) {
    voxXfIdent(xf);
    voxXfTrans(xf, x, y, z);
    if (ry != 0) voxXfRotY(xf, ry);
    if (rz != 0) voxXfRotZ(xf, rz);
    if (s != 1.0f) voxXfScale(xf, s);
}

void entrance3dBuild(const C3State* s, const float eye[3]) {
    if (bakedWorld != s->cave || eye[2] < 0.0f) return;
    if (!meshBoxView(-8, 0, 0, 8, 13.5f, 4.5f)) return;
    const float t = (float)(s->frame % 72000), d = sqrtf(eye[0] * eye[0] + eye[2] * eye[2]);
    memcpy(EY, eye, sizeof EY);
    const bool near = d < 22.0f && c3Detail != C3_DETAIL_LOW;
    VoxXf xf;
    switch (bakedWorld) {
    case HAVEN:
        place(&xf, 0, 12.05f, 1.0f, 0, -t * 0.012f, 1);
        drawPart(1, &xf, s->outside);
        break;
    case CRIMSON: {                                                 // two falls, sliding down piece by piece
        const Mat m = { C_LAVA, 1, 0, 0, { 1.05f, 1.0f, 0.95f } };
        for (int side = -1; side <= 1; side += 2) for (int k = 0; k < 6; k++) {
            float y1 = 9.7f - (k - 1) * 2.0f - fmodf(t * 0.02f + (side > 0 ? 0.7f : 0), 2.0f), y0 = y1 - 2.0f, a1 = 1, a0 = 0;
            if (y1 > 9.75f) { a1 = 1 - (y1 - 9.75f) / 2; y1 = 9.75f; }
            if (y0 < 0.3f) { a0 = (0.3f - y0) / 2; y0 = 0.3f; }
            if (y1 <= y0) continue;
            float x = side * 6.2f, w = 0.74f, z1 = 0.95f - y1 * 0.03f, z0 = 0.95f - y0 * 0.03f, p[4][3] = { { x - w, y1, z1 }, { x + w, y1, z1 }, { x + w, y0, z0 }, { x - w, y0, z0 } }, uv[4][2], c[4][3];
            if (meshHidden(p)) continue;
            tileUV(m.tile, 0.1f, a1, uv[0]); tileUV(m.tile, 0.84f, a1, uv[1]); tileUV(m.tile, 0.84f, a0, uv[2]); tileUV(m.tile, 0.1f, a0, uv[3]);
            for (int j = 0; j < 4; j++) for (int i = 0; i < 3; i++) c[j][i] = m.c[i];
            meshQuadSeen(TEX_GATE, p, uv, c);
        }
        break;
    }
    case CELESTIAL:
        place(&xf, 0, 9.45f, 1.08f, 0.45f * sinf(t * 0.008f), t * 0.006f, 1);
        drawPart(1, &xf, s->outside);
        place(&xf, 0, 9.45f, 1.08f, t * 0.02f, 0, 1.0f + 0.05f * sinf(t * 0.06f));
        drawPart(2, &xf, s->outside);
        if (near) for (int side = -1; side <= 1; side += 2) {
            place(&xf, side * 3.88f, 2.2f + 0.14f * sinf(t * 0.03f + side), 1.35f, t * 0.015f * side, 0, 1.25f);
            drawPart(3, &xf, s->outside);
        }
        break;
    default: break;
    }
    if (!near) return;
    // sparks, frost glints, spores: a dozen little lights
    static const float COL[5][3] = { { 1.2f, 0.9f, 0.4f }, { 1.2f, 0.5f, 0.12f }, { 0.75f, 1.05f, 1.2f }, { 0.65f, 1.2f, 0.7f }, { 1.2f, 1.1f, 0.75f } };
    int n = bakedWorld == HAVEN ? 0 : c3Detail == C3_DETAIL_MED ? 6 : 12;
    voxSetBatch(TEX_MISC);
    voxFrame(eye);
    for (int i = 0; i < n; i++) {
        int per = 150 + (int)(90 * hf(i, 1, 91)), ph = (int)t + (int)(hf(i, 2, 91) * per), k = ph % per, cyc = ph / per;
        float f = (float)k / per, side = i & 1 ? 1 : -1, r1 = hf(i, cyc, 92), r2 = hf(i, cyc, 93), c[3], sz = 0.045f;
        switch (bakedWorld) {
        case CRIMSON:  c[0] = side * (5.3f + 1.9f * r1) + 0.2f * sinf(k * 0.07f + i); c[1] = 0.5f + 4.6f * f; c[2] = 0.8f + 1.0f * r2; sz *= 1.0f - f; break;
        case FROST:    c[0] = side * 5.2f * r1; c[1] = 3.2f + 6.4f * r2; c[2] = 1.75f; sz = 0.055f * sinf(f * (float)M_PI) * (0.5f + 0.5f * sinf(k * 0.3f)); break;
        case FUNGAL:   c[0] = side * (0.8f + 5.4f * r1) + 0.4f * sinf(k * 0.03f + i); c[1] = 5.4f - 4.6f * f; c[2] = 2.6f + 1.4f * r2; sz *= sinf(f * (float)M_PI); break;
        default:       c[0] = side * (2.4f + 2.6f * r1); c[1] = 6.5f + 5.2f * f; c[2] = 1.6f + 0.5f * r2; sz *= sinf(f * (float)M_PI); break;
        }
        if (sz > 0.004f && meshPointCode(c) == 0) voxGlowCube(c, sz, COL[bakedWorld]);
    }
}
