// The Shop rooms' texture atlas: 40 material tiles, then this world's rug, banners, pictures and
// friezes. Painted on the CPU when you first walk into a world's Shop. See shopkit3d.h.
#include "shopkit3d.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979f
#endif

static uint32_t* pix;                    // SK_TEX x SK_TEX
static bool fresh;
static float avg[SK_TILES][3];

static unsigned hs(unsigned x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16; return x; }
static float hf(int x, int y, int seed) { return (hs((unsigned)x * 73856093u ^ (unsigned)y * 19349663u ^ (unsigned)seed * 83492791u) & 0xffffff) * (1.0f / 16777216.0f); }
static int   wr(int v, int n) { v %= n; return v < 0 ? v + n : v; }
static float cl(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
static float qz(float v, float s) { return floorf(v / s + 0.5f) * s; }          // a few flat shades, like pixel art

// ===================================================================
//  Tiles (32 x 32, seamless)
// ===================================================================
static float T[32][32][3];
static void put(int x, int y, float r, float g, float b) { float* o = T[wr(y, 32)][wr(x, 32)]; o[0] = cl(r); o[1] = cl(g); o[2] = cl(b); }
static void gray(int x, int y, float v) { put(x, y, v, v, v); }
static void hex(int x, int y, int c, float k) { put(x, y, (c >> 16) / 255.0f * k, (c >> 8 & 255) / 255.0f * k, (c & 255) / 255.0f * k); }
static float vn(float x, float y, int cx, int cy, int seed) {                   // value noise that wraps
    float fx = x * cx / 32, fy = y * cy / 32;
    int ix = (int)floorf(fx), iy = (int)floorf(fy);
    float u = fx - ix, v = fy - iy;
    u = u * u * (3 - 2 * u); v = v * v * (3 - 2 * v);
    float a = hf(wr(ix, cx), wr(iy, cy), seed), b = hf(wr(ix + 1, cx), wr(iy, cy), seed);
    float c = hf(wr(ix, cx), wr(iy + 1, cy), seed), d = hf(wr(ix + 1, cx), wr(iy + 1, cy), seed);
    return (a + (b - a) * u) * (1 - v) + (c + (d - c) * u) * v;
}
static float wd(float a, float b) { float d = a - b; if (d > 16) d -= 32; if (d < -16) d += 32; return d; }
// distance to the nearest and second nearest of n scattered points; *id = the nearest
static void cells(float x, float y, int n, int seed, float sx, float* d1, float* d2, int* id, float* ox, float* oy) {
    *d1 = *d2 = 1e9f; *id = 0;
    for (int i = 0; i < n; i++) {
        float dx = wd(x, hf(i, 0, seed) * 32) * sx, dy = wd(y, (i + hf(i, 1, seed)) * 32 / n), d = sqrtf(dx * dx + dy * dy);
        if (d < *d1) { *d2 = *d1; *d1 = d; *id = i; *ox = dx; *oy = dy; } else if (d < *d2) *d2 = d;
    }
}
#define EACH for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++)

static float grain(int x, int y, float rings, int seed) {                       // wood along x, a knot in it
    float kx = 6 + hf(1, 0, seed) * 20, ky = 6 + hf(1, 1, seed) * 20, yy = y + 2.4f * (vn(x, y, 2, 3, seed) - 0.5f) * 2;
    float dx = wd(x + 0.5f, kx), dy = wd(y + 0.5f, ky), e = sqrtf(dx * dx * 0.28f + dy * dy);
    yy += (dy >= 0 ? 1 : -1) * 3.0f * expf(-e * e / 8.0f);
    if (e < 2.0f) return e < 1.0f ? 0.50f : 0.62f;
    float ph = yy * rings / 32; ph -= floorf(ph);
    float v = 0.90f - 0.14f * ph;
    if (ph > 0.84f) v = 0.64f;
    if (hf(x / 3, y, seed + 3) > 0.92f) v -= 0.10f;                             // pores
    return v;
}
static void bricks(int bw, int bh, int seed, float gap, float lo, float hi, bool round) {   // running bond
    EACH {
        int row = y / bh, xx = wr(x + (row & 1) * bw / 2, 32), col = xx / bw, bx = xx % bw, by = y % bh;
        float v = lo + (hi - lo) * hf(col, row, seed) + 0.10f * (vn(x, y, 8, 8, seed + 1) - 0.5f);
        if (by == 0 || bx == 0) v = gap;
        else if (by == 1 || bx == 1) v += 0.10f;                               // lit upper left edge
        else if (by == bh - 1 || bx == bw - 1) v -= 0.12f;
        if (round && ((by == 1 && (bx == 1 || bx == bw - 1)) || (by == bh - 1 && (bx == 1 || bx == bw - 1)))) v = gap + 0.1f;
        if (hf(x, y, seed + 2) > 0.95f) v -= 0.12f;                             // chips
        gray(x, y, qz(v, 0.04f));
    }
}
static const int BOOKC[8] = { 0xa8323a, 0x2f5f9e, 0x3f8a52, 0xd09a34, 0x6f4aa0, 0x8a5a34, 0x2f8f94, 0xc9c0a4 };
static void books(int seed) {                                                    // spines, 16 voxels tall: leaning, bands, gold titles
    EACH hex(x, y, 0x1c1210, 1);
    for (int x = 0, i = 0; x < 32; i++) {
        int w = 3 + (int)(hf(i, 0, seed) * 3), h = 20 + (int)(hf(i, 1, seed) * 10), c = BOOKC[(int)(hf(i, 2, seed) * 8) & 7];
        if (x + w > 32) w = 32 - x;
        for (int y = 32 - h; y < 32; y++) for (int k = 0; k < w; k++) hex(x + k, y, c, k == 0 ? 1.18f : k == w - 1 ? 0.62f : y == 32 - h ? 1.25f : 0.95f);
        int b0 = 32 - h + 3, b1 = 28, st = (int)(hf(i, 3, seed) * 3);
        for (int k = 0; k < w; k++) {
            if (st != 1) { hex(x + k, b0, 0xf0c860, 0.9f); hex(x + k, b1, 0xf0c860, 0.9f); }
            if (st == 1) { hex(x + k, b0 + 2, 0xf4ead0, 0.9f); hex(x + k, b0 + 3, 0xf4ead0, 0.8f); hex(x + k, b0 + 4, 0xf4ead0, 0.9f); }
            if (st == 2 && k > 0 && k < w - 1) for (int y = b0 + 3; y < b0 + 9; y += 2) hex(x + k, y, 0xf0c860, 0.75f);
        }
        x += w;
    }
}
static void paintTile(int t) {
    float d1, d2, ox = 0, oy = 0; int id;
    EACH gray(x, y, 1);
    switch (t) {
    case SK_FLAT: break;
    case SK_GRIT: EACH gray(x, y, qz(0.88f + 0.16f * (vn(x, y, 8, 8, 5) - 0.5f) + 0.08f * (hf(x, y, 6) - 0.5f), 0.03f)); break;
    case SK_WOOD: EACH gray(x, y, qz(grain(x, y, 4.0f, 11), 0.03f)); break;
    case SK_PLANK:                                       // two boards, butt joints, nails
        EACH {
            int b = y / 16, by = y % 16, jx = b ? 21 : 7;
            float v = grain(x, y, 6.0f, 21 + b) * (b ? 0.94f : 1.0f);
            if (by == 0) v = 0.40f; else if (by == 1) v += 0.09f; else if (by == 15) v -= 0.12f;
            if (x == jx && by) v = 0.44f; else if (x == jx + 1 && by) v += 0.08f;
            if ((x == jx - 3 || x == jx + 3) && (by == 4 || by == 11)) v = 0.42f;
            gray(x, y, qz(v, 0.03f));
        }
        break;
    case SK_BARK:                                        // ridges running along x
        EACH {
            int s = wr(y + (int)(3.0f * vn(x, y, 4, 4, 31)), 6);
            static const float P[6] = { 0.48f, 0.72f, 0.90f, 0.98f, 0.82f, 0.62f };
            float v = P[s] + 0.10f * (hf(x / 4, y / 2, 32) - 0.5f);
            if (hf(x / 5, y / 3, 33) > 0.90f) v *= 0.7f;
            gray(x, y, qz(v, 0.04f));
        }
        break;
    case SK_IRON:                                        // brushed plate, soft dents, scratches
        EACH { float v = 0.80f + 0.10f * sinf((x + y) * 2 * (float)M_PI / 32) + 0.05f * (vn(x, y, 8, 32, 41) - 0.5f) + 0.04f * (vn(x, y, 16, 16, 42) - 0.5f);
            int dx = (x & 15) - 7, dy = (y & 15) - 7; if (dx * dx + dy * dy < 14) v += dx + dy < 0 ? -0.05f : 0.05f;     // dents
            gray(x, y, qz(v, 0.03f)); }
        for (int i = 0; i < 5; i++) { int x0 = (int)(hf(i, 0, 43) * 32), y0 = (int)(hf(i, 1, 43) * 32); for (int k = 0; k < 6; k++) gray(x0 + k, y0 - k / 2, 0.98f); }
        break;
    case SK_BRASS:                                       // polished: soft vertical sheens, fine turning lines
        EACH { float v = 0.82f + 0.16f * sinf(x * 2 * (float)M_PI / 16) + (y % 8 == 0 ? -0.10f : y % 8 == 1 ? 0.06f : 0) + 0.04f * (hf(x, y, 51) - 0.5f); gray(x, y, qz(v, 0.05f)); }
        break;
    case SK_LEATHER:
        EACH { cells(x + 0.5f, y + 0.5f, 60, 61, 1, &d1, &d2, &id, &ox, &oy); float v = 0.86f + 0.10f * (vn(x, y, 4, 4, 62) - 0.5f); if (d2 - d1 < 0.8f) v -= 0.12f; gray(x, y, qz(v, 0.04f)); }
        for (int x = 0; x < 32; x++) { gray(x, 3, 0.62f); if (x % 4 < 2) gray(x, 3, 1.0f); gray(x, 28, 0.62f); if (x % 4 < 2) gray(x, 28, 1.0f); }   // stitched seams
        break;
    case SK_CLOTH: EACH { bool w = ((x / 2 + y / 2) & 1); float v = (w ? 0.96f : 0.84f) - (w ? (y & 1) : (x & 1)) * 0.08f + 0.06f * (vn(x, y, 4, 4, 71) - 0.5f); gray(x, y, qz(v, 0.03f)); } break;
    case SK_KNIT:                                        // rows of V stitches
        EACH { int cx = x % 8, cy = wr(y + (cx < 4 ? cx : 7 - cx), 6); float v = cy == 0 ? 0.58f : cy == 1 ? 1.0f : cy == 5 ? 0.76f : 0.90f; if (cx == 0 || cx == 7) v -= 0.16f; gray(x, y, qz(v, 0.03f)); }
        break;
    case SK_FUR:                                         // long hairs in soft overlapping locks
        EACH { int row = wr((int)(y + 3 * vn(x, y, 4, 4, 81) + (x / 4 & 1) * 3), 32), r = row % 8;
            float v = 0.97f - 0.032f * r + 0.10f * (hf(x, row / 8, 82) - 0.5f) + 0.05f * (vn(x, y, 8, 4, 83) - 0.5f); if (r == 7 && hf(x, row / 8, 84) < 0.5f) v -= 0.10f; gray(x, y, qz(v, 0.03f)); }
        break;
    case SK_ROPE: EACH { static const float P[8] = { 0.98f, 0.94f, 0.88f, 0.80f, 0.70f, 0.56f, 0.44f, 0.80f }; gray(x, y, qz(P[wr(x + y, 8)] + 0.06f * (hf(x, y, 91) - 0.5f), 0.03f)); } break;
    case SK_PAPER:
        EACH gray(x, y, qz(0.95f + 0.07f * (vn(x, y, 4, 4, 101) - 0.5f), 0.02f));
        for (int l = 4; l < 30; l += 4) { int x1 = 20 + (int)(hf(l, 0, 102) * 9); for (int x = 3; x < x1; x++) if (hf(x / 2, l, 103) > 0.18f) gray(x, l, 0.52f); }
        break;
    case SK_GLASS:                                       // slanted glints
        EACH { int s = wr(x + y, 32); float v = 0.80f + 0.05f * (vn(x, y, 4, 4, 111) - 0.5f); if ((s > 5 && s < 11) || s == 14) v = 1.0f; if (y < 2) v = 1.0f; if (y > 29) v = 0.66f; gray(x, y, v); }
        break;
    case SK_BRICK:  bricks(16, 8, 121, 0.38f, 0.72f, 0.98f, false); break;
    case SK_BLOCK:  bricks(32, 16, 131, 0.42f, 0.80f, 0.92f, true); break;
    case SK_MARBLE:
        EACH { float n = 0.6f * vn(x, y, 3, 3, 141) + 0.4f * vn(x, y, 8, 8, 142), v = 0.94f - 0.10f * n, w = fabsf(vn(x, y, 4, 4, 143) - 0.5f); if (w < 0.025f) v = 0.66f; else if (w < 0.05f) v -= 0.08f; gray(x, y, qz(v, 0.03f)); }
        break;
    case SK_LEAF:                                        // clumped leaves, lit from above
        EACH { cells(x + 0.5f, y + 0.5f, 34, 151, 1, &d1, &d2, &id, &ox, &oy); float v = 0.70f - 0.10f * oy + 0.16f * hf(id, 2, 152); if (d2 - d1 < 0.8f) v = 0.44f; else if (fabsf(ox) < 0.6f && d1 < 2.2f) v += 0.10f; gray(x, y, qz(v, 0.05f)); }
        break;
    case SK_MOSS: EACH { float v = 0.60f + 0.42f * vn(x, y, 8, 8, 161) + 0.16f * (hf(x, y, 162) - 0.5f); gray(x, y, qz(v, 0.07f)); } break;
    case SK_CRYSTAL:                                     // a cut face: ridge, facets, sparks
        EACH { int r = 15 + (y > 20) - (y < 8); float v = x < r ? 0.88f : 0.68f, sl = (x < r ? x : 2 * r - x) * 0.7f + y; int b = (int)floorf(sl / 10.67f); v += 0.2f * (hf(wr(b, 3), x < r, 171) - 0.5f);
            if (x == r) v = 1;
            if (sl - b * 10.67f < 1.2f) v += 0.16f;
            gray(x, y, qz(v, 0.04f)); }
        for (int i = 0; i < 6; i++) gray((int)(hf(i, 0, 172) * 32), (int)(hf(i, 1, 172) * 32), 1);
        break;
    case SK_BOOKS:  books(181); break;
    case SK_BOOKS2: books(191); break;
    case SK_COINS:                                       // a heap of gold: overlapping discs, lit rims
        EACH hex(x, y, 0x8a5a18, 1);
        for (int i = 0; i < 46; i++) {
            int cx = (int)(hf(i, 0, 201) * 32), cy = i * 32 / 46;
            for (int y = -3; y <= 3; y++) for (int x = -4; x <= 4; x++) { float d = x * x / 12.5f + y * y / 6.5f; if (d < 1) hex(cx + x, cy + y, d > 0.62f ? (y < 0 ? 0xffe27a : 0xb87a22) : (x == 0 ? 0xffd860 : 0xe8ae3a), 1); }
        }
        break;
    case SK_COALS:                                       // black lumps, fire between them
        EACH { cells(x + 0.5f, y + 0.5f, 15, 211, 1, &d1, &d2, &id, &ox, &oy); float e = d2 - d1; if (e < 0.9f) hex(x, y, 0xffd25a, 1); else if (e < 1.9f) hex(x, y, 0xff7a20, 1); else if (e < 2.8f) hex(x, y, 0xb8300e, 1); else hex(x, y, ox + oy < 0 ? 0x54322c : 0x2c1c1c, 1); }
        break;
    case SK_ORE:                                         // rough lumps with cut faces
        EACH { cells(x + 0.5f, y + 0.5f, 13, 221, 1, &d1, &d2, &id, &ox, &oy); float v = ox + oy < -1 ? 0.98f : ox - oy > 1 ? 0.60f : 0.78f; if (d2 - d1 < 1.0f) v = 0.36f; if (hf(x, y, 222) > 0.97f) v = 1; gray(x, y, qz(v, 0.04f)); }
        break;
    case SK_TINS: {                                      // a shelf of labelled cans, 8 texels each
        static const int C[4] = { 0xb8323a, 0x3a7ab0, 0x4a9a50, 0xe0a030 };
        EACH { int c = x / 8, cx = x % 8, yy = y % 16; float k = cx == 0 ? 0.55f : cx == 1 ? 1.1f : cx == 2 ? 1.25f : cx == 7 ? 0.55f : cx == 6 ? 0.75f : 1.0f;
            int col = yy == 0 || yy == 15 ? 0x50545c : yy < 3 || yy > 13 ? 0xb8bcc4 : (yy > 6 && yy < 11 && cx > 1 && cx < 7) ? 0xf4ead0 : C[(c + (y / 16) * 3) & 3]; if (yy == 8 && cx > 2 && cx < 6) col = 0x6a4a34; hex(x, y, col, k > 1.2f ? 1.2f : k); }
        break; }
    case SK_GILL: EACH { int s = x % 4; gray(x, y, qz((s == 0 ? 0.52f : s == 1 ? 1.0f : s == 2 ? 0.88f : 0.70f) + 0.05f * (hf(x, y / 3, 231) - 0.5f), 0.03f)); } break;
    case SK_CAP: EACH { float v = 0.86f + 0.22f * (vn(x, y, 4, 4, 241) - 0.5f); if (hf(x / 2, y / 2, 242) > 0.94f) v += 0.12f; gray(x, y, qz(v, 0.04f)); } break;
    case SK_SNOW: EACH { float v = 0.93f + 0.10f * (vn(x, y, 4, 4, 251) - 0.5f); if (hf(x, y, 252) > 0.97f) v = 1; if (hf(x, y, 253) > 0.96f) v -= 0.08f; gray(x, y, qz(v, 0.02f)); } break;
    case SK_ICE:
        EACH { cells(x + 0.5f, y + 0.5f, 6, 261, 1, &d1, &d2, &id, &ox, &oy); float v = 0.76f + 0.10f * hf(id, 0, 262) + 0.06f * vn(x, y, 8, 8, 263); if (d2 - d1 < 0.7f) v = 1; else if (d2 - d1 < 1.6f) v -= 0.10f; if (wr(x + y, 32) < 4) v += 0.12f; gray(x, y, qz(v, 0.04f)); }
        break;
    case SK_STARS:
        EACH { float n = qz(0.6f * vn(x, y, 3, 3, 271) + 0.4f * vn(x, y, 8, 8, 272), 0.12f); put(x, y, 0.10f + 0.13f * n, 0.09f + 0.10f * n, 0.27f + 0.24f * n); }
        for (int i = 0; i < 14; i++) { int sx = (int)(hf(i, 0, 273) * 32), sy = (int)(hf(i, 1, 273) * 32); float k = i < 4 ? 1.0f : 0.65f; put(sx, sy, k, k, k); if (i < 2) { for (int e = -2; e <= 2; e++) { put(sx + e, sy, 0.85f, 0.85f, 1); put(sx, sy + e, 0.85f, 0.85f, 1); } put(sx, sy, 1, 1, 0.8f); } }
        break;
    case SK_FILIGREE:                                    // scrollwork in relief between two rails
        EACH { float v = 0.66f; int yy = y % 16, xx = x % 16; if (yy < 2 || yy > 13) v = yy == 0 || yy == 14 ? 1.0f : 0.80f;
            else { float dx = xx - 7.5f, dy = yy - 7.5f, d = sqrtf(dx * dx + dy * dy); if (fabsf(d - 4.4f) < 0.7f) v = 1.0f; else if (d < 1.6f) v = 1.0f; else if (fabsf(dy) < 0.8f && d > 4.4f) v = 0.96f; else if (yy == 2) v = 0.50f; }
            gray(x, y, v); }
        break;
    case SK_PLASTER: EACH { float v = 0.93f + 0.12f * (vn(x, y, 4, 4, 281) - 0.5f) + 0.06f * (vn(x, y, 16, 8, 282) - 0.5f); gray(x, y, qz(v, 0.025f)); } break;
    case SK_WICKER: EACH { bool a = ((x / 4 + y / 4) & 1); int e = a ? y % 4 : x % 4; float v = a ? 0.94f : 0.80f; if (e == 0) v -= 0.30f; if (e == 1) v += 0.06f; gray(x, y, v); } break;
    case SK_SLAB:                                        // big worn flagstones
        EACH { int row = y / 16, xx = wr(x + row * 11, 32), bw = 32; int bx = xx % bw, by = y % 16; float v = 0.80f + 0.10f * hf(row, 0, 291) + 0.14f * (vn(x, y, 8, 8, 292) - 0.5f); if (!by || !bx) v = 0.44f; else if (by == 1 || bx == 1) v += 0.08f; if (hf(x, y, 293) > 0.96f) v -= 0.1f; gray(x, y, qz(v, 0.04f)); }
        break;
    case SK_COBBLE:
        EACH { cells(x + 0.5f, y + 0.5f, 15, 301, 1, &d1, &d2, &id, &ox, &oy); float v = 0.74f + 0.18f * hf(id, 1, 302) - 0.028f * (ox + oy); if (d2 - d1 < 1.1f) v = 0.40f; gray(x, y, qz(v, 0.05f)); }
        break;
    case SK_PARQUET:                                     // herringbone
        EACH { int a = wr(x + y, 32), b = wr(x - y, 32); bool f = ((a / 16) ^ (b / 16)) & 1; int l = (f ? a : b) % 8, e = (f ? b : a) % 16; float v = 0.86f + 0.14f * (hf((f ? a : b) / 8, (f ? b : a) / 16 + 4 * f, 311) - 0.5f) * 2 - (f ? 0.06f : 0); if (l == 0 || e == 0) v = 0.55f; else if (l == 1) v += 0.06f; v += 0.05f * (hf((x + y) / 3, (x - y) / 2, 312) - 0.5f); gray(x, y, qz(v, 0.03f)); }
        break;
    case SK_DRAWER:                                      // two drawer fronts with knobs, 16 texels high
        EACH { int yy = y % 16; float v = grain(x, y, 5, 321) * 0.95f; if (yy == 0 || x == 0 || x == 31) v = 0.36f; else if (yy == 2 || x == 2) v = 1.0f; else if (yy == 14 || x == 29) v = 0.60f; else if (yy == 1 || yy == 15 || x == 1 || x == 30) v = 0.74f; gray(x, y, qz(v, 0.03f)); }
        for (int d = 0; d < 2; d++) for (int y = 0; y < 3; y++) for (int x = 0; x < 6; x++) gray(13 + x, d * 16 + 7 + y, y == 0 ? 1.0f : y == 1 ? 0.85f : 0.3f);
        break;
    case SK_FLOWERS:                                     // a dense flower bed
        EACH { cells(x + 0.5f, y + 0.5f, 40, 331, 1, &d1, &d2, &id, &ox, &oy); hex(x, y, d2 - d1 < 0.8f ? 0x24501e : 0x4f9a3a, 0.8f + 0.3f * hf(id, 0, 332)); }
        for (int i = 0; i < 13; i++) { static const int C[4] = { 0xf05a6a, 0xffd24a, 0xf4f0ff, 0xb070f0 }; int cx = (int)(hf(i, 0, 333) * 32), cy = i * 32 / 13, c = C[i & 3]; for (int k = -1; k <= 1; k++) { hex(cx + k * 2, cy, c, 1); hex(cx + k, cy, c, 1); hex(cx, cy + k * 2, c, 0.9f); hex(cx, cy + k, c, 1); } hex(cx, cy, i & 1 ? 0xffe080 : 0xfff4c0, 1); }
        break;
    case SK_CHECK: EACH { bool a = ((x / 8 + y / 8) & 1); float v = (a ? 1.0f : 0.66f) + 0.05f * (vn(x, y, 8, 8, 341) - 0.5f); if (x % 8 == 0 || y % 8 == 0) v -= 0.08f; gray(x, y, v); } break;
    }
}
void skTileAvg(int t, float rgb[3]) { t &= 63; for (int i = 0; i < 3; i++) rgb[i] = t < SK_TILES ? avg[t][i] : 1.0f; }

// ===================================================================
//  Pictures: a little canvas with pixel-art tools
// ===================================================================
static const unsigned char RECT[SKD_PICS][4] = {        // x, y - 160, w, h
    { 0, 0, 128, 96 }, { 128, 0, 32, 64 }, { 160, 0, 32, 64 }, { 192, 0, 32, 32 }, { 224, 0, 32, 32 }, { 192, 32, 32, 32 }, { 224, 32, 32, 32 }, { 128, 64, 128, 16 }, { 128, 80, 128, 16 },
};
void skPicRect(int p, int* x, int* y, int* w, int* h) { *x = RECT[p][0]; *y = 160 + RECT[p][1]; *w = RECT[p][2]; *h = RECT[p][3]; }
static int cx0, cy0, CW, CH;
static void canvas(int p) { skPicRect(p, &cx0, &cy0, &CW, &CH); }
static void px(int x, int y, int c) { if (x >= 0 && y >= 0 && x < CW && y < CH) pix[(cy0 + y) * SK_TEX + cx0 + x] = c < 0 ? 0 : ((uint32_t)c << 8) | 255u; }
static int  shade(int c, float k) { int r = (int)((c >> 16) * k), g = (int)((c >> 8 & 255) * k), b = (int)((c & 255) * k); return (r > 255 ? 255 : r) << 16 | (g > 255 ? 255 : g) << 8 | (b > 255 ? 255 : b); }
static int  blend(int a, int b, float t) { int o = 0; for (int s = 16; s >= 0; s -= 8) { int p = a >> s & 255, q = b >> s & 255; o |= (int)(p + (q - p) * t) << s; } return o; }
static void rc(int x0, int y0, int x1, int y1, int c) { for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) px(x, y, c); }
static void frameR(int x0, int y0, int x1, int y1, int c) { rc(x0, y0, x1, y0 + 1, c); rc(x0, y1 - 1, x1, y1, c); rc(x0, y0, x0 + 1, y1, c); rc(x1 - 1, y0, x1, y1, c); }
static void disc(float cx, float cy, float rx, float ry, int c) { for (int y = (int)(cy - ry - 1); y <= cy + ry + 1; y++) for (int x = (int)(cx - rx - 1); x <= cx + rx + 1; x++) { float dx = (x + 0.5f - cx) / rx, dy = (y + 0.5f - cy) / ry; if (dx * dx + dy * dy < 1) px(x, y, c); } }
static void ringP(float cx, float cy, float r, float w, int c) { for (int y = (int)(cy - r - w); y <= cy + r + w; y++) for (int x = (int)(cx - r - w); x <= cx + r + w; x++) { float dx = x + 0.5f - cx, dy = y + 0.5f - cy, d = sqrtf(dx * dx + dy * dy); if (fabsf(d - r) < w * 0.5f) px(x, y, c); } }
static void ln(float x0, float y0, float x1, float y1, float w, int c) { int n = (int)(fmaxf(fabsf(x1 - x0), fabsf(y1 - y0)) * 2) + 1; for (int i = 0; i <= n; i++) { float x = x0 + (x1 - x0) * i / n, y = y0 + (y1 - y0) * i / n; if (w <= 1) px((int)x, (int)y, c); else disc(x, y, w * 0.5f, w * 0.5f, c); } }
static void dia(int cx, int cy, int r, int c) { for (int y = -r; y <= r; y++) for (int x = -(r - abs(y)); x <= r - abs(y); x++) px(cx + x, cy + y, c); }   // a diamond
static void star(float cx, float cy, float r0, float r1, int n, float a0, int hi, int lo) {                   // an n-pointed star, each ray lit on one side
    for (int y = (int)(cy - r1); y <= cy + r1; y++) for (int x = (int)(cx - r1); x <= cx + r1; x++) {
        float dx = x + 0.5f - cx, dy = y + 0.5f - cy, d = sqrtf(dx * dx + dy * dy), a = (atan2f(dy, dx) - a0) * n / (2 * (float)M_PI);
        a -= floorf(a);
        float t = fabsf(a - 0.5f) * 2;                                        // 1 on a ray, 0 between two
        if (d < r0 + (r1 - r0) * t * t * t * t || d < r0 * (0.6f + 0.4f * t)) px(x, y, a > 0.5f ? hi : lo);
    }
}
static void weave(int x0, int y0, int x1, int y1) {                            // threads over what's painted
    for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) { uint32_t p = pix[(cy0 + y) * SK_TEX + cx0 + x]; if (p) px(x, y, shade((int)(p >> 8), ((x + y) & 1 ? 0.93f : 1.03f) + 0.05f * (hf(x, y, 7) - 0.5f))); }
}
static void fringe(int c) { for (int y = 0; y < CH; y++) for (int s = 0; s < 2; s++) for (int k = 0; k < 4; k++) px(s ? CW - 1 - k : k, y, y & 1 ? -1 : shade(c, 0.8f + 0.06f * k)); }
// a forked cloth banner: field, border, swallow-tail foot
static void bannerCloth(int field, int trim) {
    for (int y = 0; y < CH; y++) for (int x = 0; x < CW; x++) {
        int foot = CH - 1 - abs(x * 2 + 1 - CW) / 2 * 0 - (CW / 2 - abs(x - CW / 2)) / 2 * 1;       // cut up in the middle
        if (y > foot) { px(x, y, -1); continue; }
        bool edge = x < 2 || x > CW - 3 || y < 3 || y > foot - 2;
        float fold = 0.90f + 0.12f * sinf(x * 0.62f + 0.4f);
        px(x, y, shade(edge ? trim : field, fold - 0.10f * y / CH));
    }
}
static void snowflake(float cx, float cy, float r, int c) {
    for (int i = 0; i < 6; i++) { float a = i * (float)M_PI / 3; float ex = cx + cosf(a) * r, ey = cy + sinf(a) * r; ln(cx, cy, ex, ey, 1, c);
        for (int s = -1; s <= 1; s += 2) { float m = 0.6f, b = a + s * 0.8f; ln(cx + cosf(a) * r * m, cy + sinf(a) * r * m, cx + cosf(a) * r * m + cosf(b) * r * 0.32f, cy + sinf(a) * r * m + sinf(b) * r * 0.32f, 1, c); } }
}
static void shroomP(float cx, float base, float r, int cap, int spot) {
    rc((int)(cx - r * 0.25f), (int)(base - r), (int)(cx + r * 0.25f) + 1, (int)base, 0xeee2c8);
    for (int y = 0; y < r; y++) { float w = r * sqrtf(1 - (float)(y * y) / (r * r)); rc((int)(cx - w), (int)(base - r - y), (int)(cx + w), (int)(base - r - y) + 1, shade(cap, 0.8f + 0.3f * y / r)); }
    disc(cx - r * 0.4f, base - r * 1.35f, r * 0.17f, r * 0.14f, spot); disc(cx + r * 0.35f, base - r * 1.3f, r * 0.2f, r * 0.15f, spot); disc(cx, base - r * 1.7f, r * 0.18f, r * 0.14f, spot);
}
static void pickP(float cx, float cy, float r, bool flip, int head, int wood) {      // a pickaxe, leaning
    float s = flip ? -1 : 1;
    ln(cx - s * r * 0.7f, cy + r * 0.8f, cx + s * r * 0.45f, cy - r * 0.55f, 2.2f, wood);
    for (int i = -8; i <= 8; i++) { float t = i / 8.0f, a = (float)M_PI * 0.25f + t * 0.95f; float x = cx - s * r * 0.35f + s * cosf(a - (float)M_PI * 0.0f) * r * 1.15f, y = cy + r * 0.35f - sinf(a) * r * 1.15f; disc(x, y, 1.7f - fabsf(t), 1.7f - fabsf(t), i < 0 ? shade(head, 0.75f) : head); }
}

// ---- the five worlds' pictures ----
static void paintHaven(void) {
    canvas(SKD_RUG);                                     // a red Persian-style rug: gold key border, medallion, corner leaves
    rc(0, 0, CW, CH, 0x8c2028);
    rc(5, 1, CW - 5, CH - 1, 0x3a1a26); rc(6, 2, CW - 6, CH - 2, 0xd8a648); rc(8, 4, CW - 8, CH - 4, 0x7a1c26);
    for (int i = 0; i < 30; i++) { int x = 11 + i * 4 - (i > 26 ? 999 : 0); dia(x, 8, 1, 0xf0d080); dia(x, CH - 9, 1, 0xf0d080); }
    for (int i = 0; i < 20; i++) { dia(12, 12 + i * 4, 1, 0xf0d080); dia(CW - 13, 12 + i * 4, 1, 0xf0d080); }
    rc(16, 12, CW - 16, CH - 12, 0xd8a648); rc(17, 13, CW - 17, CH - 13, 0xa42c30);
    for (int s = 0; s < 4; s++) { float x = s & 1 ? CW - 17 : 17, y = s & 2 ? CH - 13 : 13; disc(x, y, 22, 16, 0x274a5e); }
    rc(0, 0, 5, CH, 0); rc(CW - 5, 0, CW, CH, 0);
    for (int y = 0; y < CH; y++) for (int k = 0; k < 2; k++) for (int x = 0; x < 17; x++) { int xx = k ? CW - 1 - x : x; if (y < 13 || y >= CH - 13 || x < 17) { if (x >= 5) { bool gold = x == 6 || x == 7 || x == 16; if (gold) px(xx, y > 1 && y < CH - 2 ? y : 0, 0xd8a648); } } }
    for (int s = 0; s < 4; s++) { float x = s & 1 ? CW - 24 : 24, y = s & 2 ? CH - 18 : 18; star(x, y, 2, 6, 4, 0.78f, 0xf0d080, 0xd8a648); }
    disc(64, 48, 36, 26, 0xd8a648); disc(64, 48, 34, 24, 0x274a5e); disc(64, 48, 27, 19, 0xe8d8b0); disc(64, 48, 25, 17, 0xa42c30);
    star(64, 48, 6, 22, 8, 0, 0xf4d888, 0xcf9a40); disc(64, 48, 5, 5, 0x274a5e); dia(64, 48, 2, 0xf4e4c0);
    for (int i = 0; i < 12; i++) { float a = i * (float)M_PI / 6; dia((int)(64 + cosf(a) * 30.5f), (int)(48 + sinf(a) * 21.5f), 1, 0xf0d080); }
    weave(5, 0, CW - 5, CH); fringe(0xe8d8b0);
    canvas(SKD_BANNER);                                  // the miners' guild: crossed picks over a lantern
    bannerCloth(0x9a2a30, 0xe0b050);
    disc(16, 24, 11, 11, 0xe0b050); disc(16, 24, 9.5f, 9.5f, 0x5a1a22);
    pickP(16, 24, 6, false, 0xe0e4ee, 0xb87a40); pickP(16, 24, 6, true, 0xe0e4ee, 0xb87a40);
    rc(12, 38, 20, 47, 0x3a2a22); rc(13, 39, 19, 46, 0xffd870); rc(15, 36, 17, 38, 0x3a2a22);
    canvas(SKD_BANNER2);                                 // the wanted-style price list
    rc(0, 0, 32, 64, 0xe6d6ac); frameR(0, 0, 32, 64, 0xa88a54); rc(4, 4, 28, 6, 0x7a4a2a); rc(8, 8, 24, 9, 0x7a4a2a);
    for (int i = 0; i < 6; i++) { static const int C[6] = { 0xb87333, 0xc8ccd4, 0xffd24a, 0x5ad8e8, 0xe04a5a, 0x9a6af0 }; dia(7, 16 + i * 8, 3, C[i]); dia(6, 15 + i * 8, 1, shade(C[i], 1.4f)); rc(13, 15 + i * 8, 22 + (i * 5) % 6, 16 + i * 8, 0x5a4030); rc(13, 18 + i * 8, 19 + (i * 3) % 7, 19 + i * 8, 0x9a7a54); }
    canvas(SKD_PIC1);                                    // a landscape: the cave mouth in the hills
    for (int y = 0; y < 32; y++) rc(0, y, 32, y + 1, blend(0x6ab8f0, 0xf8e0b0, y / 20.0f > 1 ? 1 : y / 20.0f));
    disc(24, 8, 4, 4, 0xfff0a0); disc(6, 24, 12, 13, 0x6a9a50); disc(24, 27, 14, 13, 0x4f8440); disc(14, 26, 10, 11, 0x8a7a6a);
    disc(14, 27, 5, 7, 0x221a1e); rc(0, 27, 32, 32, 0x3f7a34);
    ln(14, 28, 18, 32, 2, 0xc8a878); for (int i = 0; i < 6; i++) dia(3 + i * 5, 29 + (i & 1), 0, i & 1 ? 0xffe060 : 0xff8090);
    canvas(SKD_PIC2);                                    // the founder: a bearded miner in a gold helmet
    rc(0, 0, 32, 32, 0x3a4a3e); disc(16, 16, 15, 15, 0x55685a); rc(6, 25, 26, 32, 0x3a5a8a); rc(11, 24, 21, 28, 0xb88860); disc(16, 16, 8, 9, 0xe8b890);
    disc(16, 22, 8, 6, 0xd8d8d8); rc(10, 13, 13, 14, 0xd8d8d8); rc(19, 13, 22, 14, 0xd8d8d8); rc(11, 15, 13, 17, 0x2a2430);
    rc(19, 15, 21, 17, 0x2a2430); rc(15, 16, 18, 19, 0xd89a78); rc(13, 21, 19, 22, 0x8a4a40);
    disc(16, 9, 10, 6, 0xf0b830); rc(6, 10, 26, 12, 0xc88a20); disc(16, 7, 3, 3, 0xfff8d0);
    canvas(SKD_PIC3);                                    // a mine map: tunnels, a dotted trail, an X
    rc(0, 0, 32, 32, 0xe4d2a4); for (int i = 0; i < 40; i++) px((int)(hf(i, 0, 9) * 32), (int)(hf(i, 1, 9) * 32), 0xcdb684);
    ln(4, 4, 4, 26, 2, 0x8a6a44); ln(4, 9, 20, 9, 2, 0x8a6a44); ln(20, 9, 20, 17, 2, 0x8a6a44); ln(4, 18, 13, 18, 2, 0x8a6a44);
    ln(20, 17, 28, 17, 2, 0x8a6a44); ln(13, 18, 13, 26, 2, 0x8a6a44);
    for (int i = 0; i < 5; i++) px(13 + i * 3, 27 - (i & 1), 0xb03028);
    ln(25, 22, 30, 27, 1.6f, 0xc02820); ln(30, 22, 25, 27, 1.6f, 0xc02820); star(26, 6, 1, 4, 4, 0, 0x5a4030, 0x8a6a44);
    canvas(SKD_PIC4);                                    // chalkboard: today's special
    rc(0, 0, 32, 32, 0x2c4038);
    for (int i = 0; i < 5; i++) { static const int C[3] = { 0xf0f0e8, 0xffe080, 0x9ae0ff }; rc(4, 4 + i * 5, 14 + (i * 7) % 13, 5 + i * 5, C[i % 3]); }
    pickP(23, 23, 5, false, 0xf0f0e8, 0xffe080);
    canvas(SKD_FRIEZE);                                  // bunting: little flags on a string
    rc(0, 0, CW, CH, -1); for (int x = 0; x < CW; x++) { int y = 1 + (int)(1.6f * sinf((x % 32) * (float)M_PI / 32)); px(x, y, 0xe8dcc0); }
    for (int i = 0; i < 16; i++) { static const int C[4] = { 0xc83a3a, 0xf0c040, 0x3a7ab8, 0x4a9a50 }; for (int y = 0; y < 11; y++) for (int x = y / 2 + (y & 0); x < 7 - y / 2; x++) px(i * 8 + x + 1 - (y > 9), 3 + y, shade(C[i & 3], x > 4 ? 0.8f : 1.05f)); }
    canvas(SKD_FRIEZE2);                                 // painted leaf border for the walls
    rc(0, 0, CW, CH, 0xd8c49a); rc(0, 1, CW, 2, 0x8a5a34); rc(0, 14, CW, 15, 0x8a5a34);
    for (int x = 0; x < CW; x++) px(x, 8 + (int)(2.6f * sinf(x * (float)M_PI / 16)), 0x5a8a48);
    for (int i = 0; i < 16; i++) { int x = i * 8 + 4, y = 8 + (int)(2.6f * sinf(x * (float)M_PI / 16)); disc(x + 2, y - 2, 2.6f, 1.6f, 0x6aa050); disc(x - 1, y + 3, 2.6f, 1.6f, 0x4a8040); if (i % 4 == 1) { disc(x, y, 2.4f, 2.4f, 0xc84a44); px(x, y, 0xffe080); } }
}
static void paintCrimson(void) {
    canvas(SKD_RUG);                                     // a dragon-hide war rug, singed at the edge
    rc(0, 0, CW, CH, 0x1e1418); rc(3, 3, CW - 3, CH - 3, 0xb8782e); rc(5, 5, CW - 5, CH - 5, 0x2a1a1e);
    for (int y = 7; y < CH - 7; y++) for (int x = 7; x < CW - 7; x++) { int r = (y - 7) / 6, xx = x + (r & 1) * 5, c = xx % 10, e = (y - 7) % 6; bool rim = e == 5 - abs(c - 5) / 2 || c == 0; px(x, y, rim ? 0x4a1418 : shade(0x8a2420, 1.1f - 0.08f * e)); }
    disc(64, 48, 34, 30, 0xb8782e); disc(64, 48, 32, 28, 0x1e1418); star(64, 48, 9, 30, 8, 0.39f, 0xe85a20, 0xa82c14);
    disc(64, 48, 12, 12, 0xb8782e); disc(64, 48, 10.5f, 10.5f, 0x2a1a1e);
    ln(64, 41, 64, 55, 3, 0xd8d4d8); rc(58, 40, 71, 45, 0xd8d4d8); rc(58, 40, 71, 41, 0xffffff);                   // a smith's hammer
    for (int s = 0; s < 4; s++) star(s & 1 ? CW - 17 : 17, s & 2 ? CH - 17 : 17, 2, 8, 4, 0, 0xf0a040, 0xb8782e);
    canvas(SKD_BANNER);
    bannerCloth(0x6a1418, 0xc8842e);                     // a flame crest
    for (int k = 0; k < 3; k++) { static const int C[3] = { 0xd83a18, 0xf88a28, 0xffe070 }; float r = 9 - k * 2.6f; for (int y = 0; y < (int)(r * 2.4f); y++) { float t = y / (r * 2.4f), w = r * sinf(t * (float)M_PI * 0.93f + 0.1f) * (0.5f + 0.5f * t) + (t < 0.3f ? 0 : 0.4f); int cx = 16 + (int)(2.0f * sinf(t * 7 + k)); rc(cx - (int)w, 40 - (int)(r * 2.4f) + y, cx + (int)w + 1, 41 - (int)(r * 2.4f) + y, C[k]); } }
    rc(8, 44, 24, 46, 0xc8842e);
    canvas(SKD_BANNER2);                                 // hammer and tongs crossed
    bannerCloth(0x2a2024, 0xa83020); ln(9, 40, 22, 18, 2.4f, 0x9a6a3a); rc(17, 14, 27, 21, 0xc0c0cc); rc(17, 14, 27, 16, 0xf0f0f8);
    ln(23, 40, 12, 18, 1.6f, 0x8a8a96); ln(20, 40, 9, 20, 1.6f, 0x8a8a96); disc(10, 17, 2.5f, 2.5f, 0xff9a30);
    canvas(SKD_PIC1);                                    // a volcano at night
    for (int y = 0; y < 32; y++) rc(0, y, 32, y + 1, blend(0x1e0c1c, 0xb83418, y / 26.0f > 1 ? 1 : y / 26.0f));
    for (int y = 10; y < 32; y++) { int w = 3 + (y - 10) * 2 / 3; rc(16 - w, y, 16 + w, y + 1, 0x2a161a); }
    rc(13, 9, 19, 11, 0xffd860); ln(16, 11, 14, 18, 2, 0xff7a20); ln(14, 18, 17, 25, 2, 0xff7a20); ln(17, 25, 13, 31, 2.6f, 0xffa030);
    disc(16, 6, 3, 3, 0xff9030); disc(10, 4, 1, 1, 0xffb050); disc(22, 5, 1, 1, 0xffb050); rc(0, 29, 32, 32, 0x180c10);
    canvas(SKD_PIC2);                                    // blueprint of a pickaxe
    rc(0, 0, 32, 32, 0x3a2420);
    for (int i = 0; i < 32; i += 4) { rc(i, 0, i + 1, 32, 0x4c302a); rc(0, i, 32, i + 1, 0x4c302a); }
    pickP(16, 16, 9, false, 0xffe0b0, 0xf0a060); ln(4, 28, 28, 28, 1, 0xffc080); ln(4, 26, 4, 30, 1, 0xffc080); ln(28, 26, 28, 30, 1, 0xffc080);
    canvas(SKD_PIC3);                                    // a round boss shield's face
    rc(0, 0, 32, 32, -1); disc(16, 16, 15.5f, 15.5f, 0x5a5860); disc(16, 16, 13, 13, 0x7a1c1c);
    for (int i = 0; i < 8; i++) { float a = i * (float)M_PI / 4; ln(16, 16, 16 + cosf(a) * 13, 16 + sinf(a) * 13, 1.8f, 0x4a4850); disc(16 + cosf(a) * 14.2f, 16 + sinf(a) * 14.2f, 1, 1, 0xf0c060); }
    disc(16, 16, 5.5f, 5.5f, 0xc8842e); disc(15, 15, 3, 3, 0xffe0a0);
    canvas(SKD_PIC4);                                    // a glowing rune plate
    rc(0, 0, 32, 32, 0x241c22); frameR(1, 1, 31, 31, 0x5a4a50); ln(16, 5, 7, 16, 2, 0xff7a28); ln(16, 5, 25, 16, 2, 0xff7a28);
    ln(7, 16, 16, 27, 2, 0xff7a28); ln(25, 16, 16, 27, 2, 0xff7a28); ln(16, 9, 16, 23, 2, 0xffd060); ln(11, 16, 21, 16, 2, 0xffd060);
    canvas(SKD_FRIEZE);                                  // iron band: flames between rivets
    rc(0, 0, CW, CH, 0x34303a); rc(0, 0, CW, 2, 0x5c5864); rc(0, 14, CW, 16, 0x1c1a20);
    for (int i = 0; i < 8; i++) { int x = i * 16; disc(x + 2.5f, 7.5f, 2, 2, 0x8a8694); px(x + 2, 6, 0xe0dce8); for (int y = 0; y < 9; y++) { int w = y < 6 ? y / 2 + 1 : 9 - y; rc(x + 9 - w + (y < 3), 3 + y, x + 10 + w, 4 + y, y > 5 ? 0xffd060 : y > 2 ? 0xff8a28 : 0xd84018); } }
    canvas(SKD_FRIEZE2);                                 // hazard-red fretwork
    rc(0, 0, CW, CH, 0x2a1a1c);
    for (int i = 0; i < 16; i++) { dia(i * 8 + 4, 8, 4, 0x8a2a1c); dia(i * 8 + 4, 8, 2, 0xf09030); px(i * 8, 8, 0xf09030); }
    rc(0, 1, CW, 2, 0xb8782e); rc(0, 14, CW, 15, 0xb8782e);
}
static void paintFrost(void) {
    canvas(SKD_RUG);                                     // a Nordic knit: snowflakes, pines and reindeer
    rc(0, 0, CW, CH, 0xb83440); rc(5, 3, CW - 5, CH - 3, 0xf4f0e8); rc(6, 4, CW - 6, CH - 4, 0xb83440);
    for (int i = 0; i < 29; i++) for (int s = 0; s < 2; s++) { int x = 8 + i * 4, y = s ? CH - 9 : 8; dia(x, y, 1, 0xf4f0e8); }
    rc(8, 12, CW - 8, 13, 0xf4f0e8); rc(8, CH - 13, CW - 8, CH - 12, 0xf4f0e8); rc(8, 14, CW - 8, CH - 14, 0x24507c);
    for (int i = 0; i < 9; i++) for (int s = 0; s < 2; s++) { int x = 15 + i * 12, y = s ? CH - 18 : 26; for (int k = 0; k < 8; k++) rc(x - k / 2, y - 8 + k, x + k / 2 + 1, y - 7 + k, k % 3 == 2 ? 0xf4f0e8 : 0x4a9a78); rc(x, y, x + 1, y + 2, 0xf4f0e8); }
    for (int i = 0; i < 3; i++) snowflake(34 + i * 30, 48, i == 1 ? 16 : 11, 0xf4f8ff);
    disc(64, 48, 3, 3, 0xffd860);
    for (int s = 0; s < 2; s++) { int x = s ? 108 : 20, d = s ? -1 : 1; rc(x - 4, 46, x + 5, 50, 0xf4f0e8); for (int l = 0; l < 4; l++) rc(x - 4 + l * 2 + (l > 1) * 2, 50, x - 3 + l * 2 + (l > 1) * 2, 54, 0xf4f0e8); rc(x + d * 5, 41, x + d * 5 + 2, 47, 0xf4f0e8); rc(x + d * 6, 40, x + d * 6 + 2, 43, 0xf4f0e8); ln(x + d * 5, 40, x + d * 3, 35, 1, 0xf4f0e8); ln(x + d * 6, 40, x + d * 8, 35, 1, 0xf4f0e8); ln(x + d * 7, 37, x + d * 10, 36, 1, 0xf4f0e8); }
    for (int y = 0; y < CH; y++) for (int x = 5; x < CW - 5; x++) { uint32_t p = pix[(cy0 + y) * SK_TEX + cx0 + x]; px(x, y, shade((int)(p >> 8), (y & 1) ? ((x & 1) ? 0.86f : 0.97f) : 1.03f)); }
    fringe(0xf4f0e8);
    canvas(SKD_BANNER); bannerCloth(0x24507c, 0xf0f4fa); snowflake(16, 24, 11, 0xffffff); disc(16, 24, 2, 2, 0xffd860);
    for (int k = 0; k < 8; k++) rc(16 - k / 2, 40 + k, 17 + k / 2, 41 + k, 0x8ad0c0);
    canvas(SKD_BANNER2);                                 // a snowy pine at night
    rc(0, 0, 32, 64, 0x16243e);
    for (int i = 0; i < 26; i++) px((int)(hf(i, 0, 3) * 32), (int)(hf(i, 1, 3) * 46), 0xe0ecff);
    ln(2, 10, 30, 16, 5, 0x3a9a8a); ln(0, 16, 32, 22, 3, 0x5ac0a0);
    for (int t = 0; t < 4; t++) for (int k = 0; k < 11; k++) { int w = 2 + t * 2 + k * 2 / 3; rc(16 - w, 14 + t * 9 + k, 17 + w, 15 + t * 9 + k, k < 3 ? 0xf0f6ff : 0x2a6a58); }
    rc(14, 52, 19, 58, 0x6a4a34); rc(0, 57, 32, 64, 0xe8f2ff); frameR(0, 0, 32, 64, 0x9a6a40);
    canvas(SKD_PIC1);                                    // aurora over the mountains
    for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) { float b = sinf(x * 0.24f + 1) * 3 + 9, d = (y - b) / 5; px(x, y, blend(blend(0x101c3c, 0x2a4a78, y / 32.0f), x > 16 ? 0x9a70f0 : 0x50f0b0, d > 0 && d < 1 ? 1 - d : 0)); }
    for (int i = 0; i < 10; i++) px((int)(hf(i, 0, 4) * 32), (int)(hf(i, 1, 4) * 12), 0xffffff);
    for (int k = 0; k < 14; k++) { rc(9 - k * 3 / 4, 16 + k, 9 + k * 3 / 4, 17 + k, k < 4 ? 0xffffff : 0x5a78a0); rc(23 - k * 3 / 4, 19 + k, 23 + k * 3 / 4, 20 + k, k < 4 ? 0xffffff : 0x4a6890); }
    rc(0, 29, 32, 32, 0xe8f2ff);
    canvas(SKD_PIC2);                                    // a friendly polar bear
    rc(0, 0, 32, 32, 0x6ab0d8); disc(9, 9, 4, 4, 0xe0e6ee); disc(23, 9, 4, 4, 0xe0e6ee); disc(9, 9, 2, 2, 0xb0b8c8); disc(23, 9, 2, 2, 0xb0b8c8);
    disc(16, 17, 12, 11, 0xf8fafc); disc(16, 21, 6, 5, 0xdfe6ee); disc(16, 18.5f, 2.5f, 1.8f, 0x2a2a34); rc(10, 13, 12, 16, 0x2a2a34);
    rc(20, 13, 22, 16, 0x2a2a34); rc(15, 21, 17, 23, 0x2a2a34); rc(6, 28, 26, 32, 0xc83a44);
    canvas(SKD_PIC3);                                    // trail map with ski runs
    rc(0, 0, 32, 32, 0xf0f4f8);
    for (int k = 0; k < 20; k++) rc(16 - k * 3 / 4, 6 + k, 16 + k * 3 / 4, 7 + k, blend(0xd0e0f0, 0x90b0d0, k / 20.0f));
    ln(16, 7, 10, 16, 1.6f, 0xd04040); ln(10, 16, 15, 25, 1.6f, 0xd04040); ln(16, 7, 23, 18, 1.6f, 0x3070c0); ln(23, 18, 19, 25, 1.6f, 0x3070c0);
    rc(4, 28, 20, 29, 0x506080);
    canvas(SKD_PIC4);                                    // a frost rune
    rc(0, 0, 32, 32, 0x9ac8e4); disc(16, 16, 14, 14, 0xc8e8f8); snowflake(16, 16, 12, 0x3a80c0); disc(16, 16, 3, 3, 0xffffff);
    canvas(SKD_FRIEZE);                                  // a string of colored bulbs
    rc(0, 0, CW, CH, -1); for (int x = 0; x < CW; x++) px(x, 2 + (int)(3.0f * sinf((x % 32) * (float)M_PI / 32)), 0x2e4a34);
    for (int i = 0; i < 16; i++) { static const int C[4] = { 0xff5050, 0xffd850, 0x50b8ff, 0x60e070 }; int x = i * 8 + 4, y = 3 + (int)(3.0f * sinf((x % 32) * (float)M_PI / 32)); rc(x - 1, y, x + 1, y + 2, 0x2e4a34); disc(x, y + 4.5f, 2.2f, 3.0f, C[i & 3]); px(x - 1, y + 3, 0xffffff); }
    canvas(SKD_FRIEZE2);                                 // carved wave of pines and hearts
    rc(0, 0, CW, CH, 0x7a4a30); rc(0, 1, CW, 2, 0xe8d8b8); rc(0, 14, CW, 15, 0xe8d8b8);
    for (int i = 0; i < 8; i++) { int x = i * 16 + 4; for (int k = 0; k < 8; k++) rc(x - k / 2, 4 + k, x + k / 2 + 1, 5 + k, 0x8ac0a8); disc(x + 6.5f, 7, 2, 2, 0xd84a50); disc(x + 9.5f, 7, 2, 2, 0xd84a50); dia(x + 8, 9, 2, 0xd84a50); }
}
static void paintFungal(void) {
    canvas(SKD_RUG);                                     // a round moss rug with a fairy ring, vines to the corners
    rc(0, 0, CW, CH, -1);
    for (int y = 0; y < CH; y++) for (int x = 0; x < CW; x++) {
        float dx = (x + 0.5f - 64) / 63, dy = (y + 0.5f - 48) / 47, d = sqrtf(dx * dx + dy * dy), a = atan2f(dy, dx), e = 0.95f + 0.05f * sinf(a * 14);
        if (d > e) continue;
        float n = hf(x / 2, y / 2, 5);
        int c = d > e - 0.05f ? 0x2e5a2a : d > 0.84f ? 0x5a9a44 : d > 0.80f ? 0xd8c870 : d > 0.52f ? 0x3e7a3a : d > 0.49f ? 0xd8c870 : 0x2c4a3e;
        px(x, y, shade(c, 0.86f + 0.26f * n));
    }
    for (int i = 0; i < 10; i++) { float a = i * (float)M_PI / 5; static const int C[3] = { 0xc83a48, 0x9a50c0, 0x38b0a8 }; shroomP(64 + cosf(a) * 42, 52 + sinf(a) * 31, 5.5f, C[i % 3], 0xfff4e0); }
    star(64, 48, 6, 24, 5, -1.57f, 0x9af0b0, 0x58c08a); disc(64, 48, 7, 7, 0xd8c870); shroomP(64, 54, 6, 0xe04a58, 0xffffff);
    canvas(SKD_BANNER); bannerCloth(0x3a5a34, 0xc0a050); shroomP(16, 38, 9, 0xc83a48, 0xfff4e0);
    for (int i = 0; i < 5; i++) { disc(7 + i * 4.5f, 12 - (i & 1) * 2, 1.5f, 1.5f, 0x9affc0); }
    ln(6, 44, 26, 44, 2, 0x8ac060);
    canvas(SKD_BANNER2);                                 // an herbarium sheet
    rc(0, 0, 32, 64, 0xe8dfc0); frameR(0, 0, 32, 64, 0x8a6a4a); ln(16, 54, 15, 14, 1.4f, 0x4a7a3a);
    for (int i = 0; i < 6; i++) { float y = 48 - i * 6; disc(16 + (i & 1 ? 6 : -6), y - 2, 5.5f, 2.6f, i & 1 ? 0x5a9a48 : 0x4a8840); }
    disc(15, 11, 5, 5, 0xb060d0); disc(15, 11, 2, 2, 0xffe080); rc(6, 58, 24, 59, 0x6a5a44);
    canvas(SKD_PIC1);                                    // glowing forest
    for (int y = 0; y < 32; y++) rc(0, y, 32, y + 1, blend(0x14102a, 0x1e4a48, y / 32.0f));
    shroomP(9, 30, 9, 0x38c0b0, 0xe0fff0); shroomP(23, 31, 7, 0xb050d8, 0xffe0ff); shroomP(16, 31, 4, 0xf08050, 0xfff0d0);
    for (int i = 0; i < 12; i++) px((int)(hf(i, 0, 6) * 32), (int)(hf(i, 1, 6) * 20), 0xa0ffc0);
    rc(0, 30, 32, 32, 0x20382a);
    canvas(SKD_PIC2);                                    // a pinned moth
    rc(0, 0, 32, 32, 0xd8ccb0);
    for (int s = -1; s <= 1; s += 2) { disc(16 + s * 7, 12, 7, 6, 0x7a4a9a); disc(16 + s * 6, 21, 5, 5, 0xa870c0); disc(16 + s * 8, 12, 3, 3, 0xffe080); disc(16 + s * 8, 12, 1.5f, 1.5f, 0x3a2050); ln(16, 8, 16 + s * 4, 3, 1, 0x4a3040); }
    rc(15, 7, 18, 25, 0x4a3040); px(16, 14, 0xffffff);
    canvas(SKD_PIC3);                                    // recipe: cap + leaf = potion
    rc(0, 0, 32, 32, 0xdccf9c); shroomP(8, 14, 5, 0xc83a48, 0xffffff); rc(15, 9, 18, 10, 0x5a4a34); rc(16, 8, 17, 11, 0x5a4a34);
    disc(24, 10, 5, 3, 0x5a9a48); ln(16, 16, 16, 20, 1, 0x5a4a34); disc(16, 26, 5, 4, 0x40d0a0); rc(15, 20, 18, 23, 0xb0d0d0);
    canvas(SKD_PIC4);                                    // a spiral shell rune
    rc(0, 0, 32, 32, 0x2a3a34);
    for (int i = 0; i < 90; i++) { float a = i * 0.17f, r = 1 + i * 0.145f; disc(16 + cosf(a) * r, 16 + sinf(a) * r, 1.2f, 1.2f, blend(0x9affc0, 0x38a090, i / 90.0f)); }
    canvas(SKD_FRIEZE);                                  // hanging vines
    rc(0, 0, CW, CH, -1); rc(0, 0, CW, 3, 0x3e6a30);
    for (int i = 0; i < 26; i++) { int x = i * 5, l = 4 + (int)(hf(i, 0, 8) * 11); for (int y = 0; y < l; y++) { px(x + 2, y, 0x3e6a30); if (y % 3 == 1) { px(x + 1 - (y & 1), y, 0x6aa848); px(x + 3 + (y & 1), y, 0x82c058); px(x + 2, y, 0x82c058); } } if (hf(i, 1, 8) > 0.66f) { rc(x + 1, l - 1, x + 4, l + 1, i & 1 ? 0xf080c0 : 0xffe070); } }
    canvas(SKD_FRIEZE2);                                 // mushrooms in a row
    rc(0, 0, CW, CH, 0x3a2a34); rc(0, 14, CW, 16, 0x6aa048);
    for (int i = 0; i < 16; i++) { static const int C[4] = { 0xc83a48, 0x38b0a8, 0xe0a040, 0x9a50c0 }; shroomP(i * 8 + 4, 15, i & 1 ? 3.6f : 4.8f, C[i & 3], 0xfff4e0); }
}
static void paintCelestial(void) {
    canvas(SKD_RUG);                                     // the zodiac dial: midnight blue, gold rings, moon phases, a compass star
    for (int y = 0; y < CH; y++) for (int x = 0; x < CW; x++) {
        float dx = x + 0.5f - 64, dy = (y + 0.5f - 48), d = sqrtf(dx * dx + dy * dy);
        int c = blend(0x1a1850, 0x34207a, hf(x / 6, y / 6, 12) * 0.5f + 0.3f * d / 60);
        if (x < 3 || y < 3 || x > CW - 4 || y > CH - 4) c = 0xe8bc58;
        else if (x < 5 || y < 5 || x > CW - 6 || y > CH - 6) c = 0x141238; else if (x == 5 || y == 5 || x == CW - 6 || y == CH - 6) c = 0xb08030;
        if (fabsf(d - 41) < 0.9f || fabsf(d - 30) < 0.7f) c = 0xe8bc58;
        px(x, y, c);
    }
    for (int i = 0; i < 40; i++) px(7 + (int)(hf(i, 0, 13) * 114), 7 + (int)(hf(i, 1, 13) * 82), i & 1 ? 0xffffff : 0xa0a8ff);
    for (int i = 0; i < 8; i++) { float a = i * (float)M_PI / 4 - (float)M_PI / 2, x = 64 + cosf(a) * 35.5f, y = 48 + sinf(a) * 35.5f, o = (i < 4 ? 1 : -1) * (i == 0 ? 0 : i == 4 ? 99 : 0) ; disc(x, y, 4, 4, i == 4 ? 0x5a50a0 : 0xfff4d0); if (i && i != 4) disc(x + (i < 4 ? -1 : 1) * (4 - abs(4 - i)) * -1.6f + (i < 4 ? -6.5f : 6.5f), y, 4.4f, 4.4f, 0x5a50a0); (void)o; }
    star(64, 48, 6, 27, 8, (float)M_PI / 8, 0x8ad0ff, 0x5a78d8); star(64, 48, 7, 29, 4, 0, 0xffe49a, 0xc88a34); disc(64, 48, 5, 5, 0x1a1850);
    disc(64, 48, 3, 3, 0xfff4d0);
    for (int s = 0; s < 4; s++) { float x = s & 1 ? 113 : 15, y = s & 2 ? 81 : 15; star(x, y, 2, 8, 4, 0, 0xffe49a, 0xc88a34); }
    weave(5, 5, CW - 5, CH - 5);
    canvas(SKD_BANNER); bannerCloth(0x2a2478, 0xe8bc58); disc(16, 21, 9, 9, 0xfff0c0); disc(20, 19, 8, 8, 0x2a2478);
    star(21, 21, 1.5f, 6, 4, 0, 0xffffff, 0xa0c8ff);
    for (int i = 0; i < 3; i++) star(8 + i * 8, 40 + (i == 1) * 4, 1, 4, 4, 0, 0xffe49a, 0xe8bc58);
    canvas(SKD_BANNER2);                                 // a comet
    bannerCloth(0x4a2a88, 0xc8d0f0);
    for (int k = 0; k < 24; k++) ln(20 - k * 0.45f, 16 + k, 21 - k * 0.45f + 2 - k * 0.08f, 16 + k, 1, blend(0xffffff, 0x4a2a88, k / 24.0f));
    star(21, 15, 2.5f, 8, 5, -1.57f, 0xffffff, 0x9ad8ff);
    canvas(SKD_PIC1);                                    // a ringed planet
    rc(0, 0, 32, 32, 0x100e30);
    for (int i = 0; i < 24; i++) px((int)(hf(i, 0, 14) * 32), (int)(hf(i, 1, 14) * 32), i & 1 ? 0xffffff : 0x8080d0);
    for (int k = 0; k < 2; k++) { if (k) disc(16, 16, 8, 8, 0xe89a70); if (k) { rc(10, 13, 22, 15, 0xf8c090); rc(9, 18, 23, 19, 0xc87058); disc(13, 12, 2, 1.5f, 0xffe0b8); } for (int i = 0; i < 80; i++) { float a = i * (float)M_PI / 40; if (k && sinf(a) < 0.05f) continue; float x = 16 + cosf(a) * 14, y = 16 + sinf(a) * 4 - cosf(a) * 3; px((int)x, (int)y, 0xf0e0c0); px((int)x, (int)y + 1, 0xa890c0); } }
    canvas(SKD_PIC2);                                    // a spiral galaxy
    rc(0, 0, 32, 32, 0x0c0a24);
    for (int i = 0; i < 260; i++) { float t = i / 260.0f, a = t * 9 + (i & 1 ? (float)M_PI : 0), r = t * 14 + hf(i, 0, 15) * 2; px((int)(16 + cosf(a) * r), (int)(16 + sinf(a) * r * 0.75f), blend(0xfff0d0, 0x7050e0, t)); }
    disc(16, 16, 3, 2.4f, 0xffffff);
    canvas(SKD_PIC3);                                    // a constellation chart
    rc(0, 0, 32, 32, 0xe8dcb8); ringP(16, 16, 13, 1.2f, 0x3a3480);
    { static const signed char P[6][2] = { { 6, 14 }, { 11, 9 }, { 16, 13 }, { 21, 10 }, { 25, 17 }, { 18, 23 } }; for (int i = 0; i < 5; i++) ln(P[i][0], P[i][1], P[i + 1][0], P[i + 1][1], 1, 0x7a74b0); for (int i = 0; i < 6; i++) dia(P[i][0], P[i][1], 1, 0x2a2478); }
    canvas(SKD_PIC4);                                    // sun and moon medallion
    rc(0, 0, 32, 32, 0x2a2478); star(16, 16, 10, 15, 12, 0, 0xffe49a, 0xd89a3a); disc(16, 16, 9, 9, 0xffd870);
    for (int y = 7; y < 25; y++) for (int x = 16; x < 25; x++) { float dx = x + 0.5f - 16, dy = y + 0.5f - 16; if (dx * dx + dy * dy < 81) px(x, y, 0xd8e0ff); }
    rc(12, 13, 14, 15, 0x6a4020); rc(18, 13, 20, 15, 0x3a3a70); rc(13, 19, 19, 20, 0x6a4020);
    canvas(SKD_FRIEZE);                                  // the moon's phases on a gold rail
    rc(0, 0, CW, CH, 0x1c1a50); rc(0, 0, CW, 2, 0xe8bc58); rc(0, 14, CW, 16, 0xb08030);
    for (int i = 0; i < 8; i++) { float x = i * 16 + 8; disc(x, 8, 4.6f, 4.6f, i == 4 ? 0x3a3680 : 0xfff4d0); if (i && i != 4) disc(x + (i < 4 ? -1 : 1) * (9.0f - 2.2f * (i < 4 ? i : 8 - i)), 8, 5.0f, 5.0f, 0x3a3680); px(i * 16, 8, 0xffffff); }
    canvas(SKD_FRIEZE2);                                 // stars on a wave of nebula
    for (int y = 0; y < CH; y++) for (int x = 0; x < CW; x++) { float d = (y - 8 - 3 * sinf(x * (float)M_PI / 32)) / 4; px(x, y, blend(0x181648, x & 32 ? 0x7a50d0 : 0x4a70e0, fabsf(d) < 1 ? 0.7f * (1 - fabsf(d)) : 0)); }
    for (int i = 0; i < 8; i++) star(i * 16 + 8, 8 + 3 * sinf((i * 16 + 8) * (float)M_PI / 32), 1.2f, 5, 4, 0, 0xffffff, 0xffe49a);
}

void skTilesInit(void) {
    if (pix) return;
    pix = (uint32_t*)malloc(sizeof(uint32_t) * SK_TEX * SK_TEX);
    if (!pix) return;
    for (int t = 0; t < SK_TILES; t++) {
        paintTile(t);
        float s[3] = { 0, 0, 0 };
        for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) {
            const float* c = T[y][x];
            for (int i = 0; i < 3; i++) s[i] += c[i];
            pix[((t / 8) * 32 + y) * SK_TEX + (t % 8) * 32 + x] = (uint32_t)(c[0] * 255) << 24 | (uint32_t)(c[1] * 255) << 16 | (uint32_t)(c[2] * 255) << 8 | 255u;
        }
        bool own = t == SK_BOOKS || t == SK_BOOKS2 || t == SK_COINS || t == SK_COALS || t == SK_TINS || t == SK_STARS || t == SK_FLOWERS;
        for (int i = 0; i < 3; i++) avg[t][i] = own ? 1.0f : s[i] / 1024;       // (a tile with its own colors isn't evened out)
    }
}
void skTilesPaint(int world) {
    skTilesInit();
    if (!pix) return;
    for (int i = 160 * SK_TEX; i < SK_TEX * SK_TEX; i++) pix[i] = 0;
    switch (world) {
    case 0: paintHaven(); break;
    case 1: paintCrimson(); break;
    case 2: paintFrost(); break;
    case 3: paintFungal(); break;
    default: paintCelestial(); break;
    }
    fresh = true;
}
const uint32_t* skTexPixels(void) { return pix; }
const uint32_t* skTexFresh(void) { return fresh ? pix : NULL; }
void skTexDone(void) { fresh = false; }
