// The Worlds Portal and the Rebirth portal. See portals3d.h.
//
// The stone, crystal and gold never move: each portal is a list of small voxel models ("parts",
// each with its own turn, so arch stones and wing feathers can lean), meshed once and baked into
// the town's static layer (portals3dBuildStatic), which costs the CPU nothing per frame. Only the
// light is built every frame (portals3dBuild): the vortex, runes, flames, sparks.
//
// Model space, in world units: x = across (the viewer's left is +x), y = up from the ground, the
// front faces -z and depth runs toward +z.
#include "portals3d.h"
#include "vox3d.h"
#include "c3parts.h"
#include "tex3d.h"
#include "toolmat3d.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#ifdef PORTAL_STATS
#include <stdio.h>
#endif

#ifndef M_PI
#define M_PI 3.14159265358979f
#endif
#define TAU 6.2831853f

static unsigned hsh(unsigned n) { n ^= n >> 16; n *= 0x7feb352du; n ^= n >> 15; n *= 0x846ca68bu; n ^= n >> 16; return n; }
static float h01(unsigned n) { return (hsh(n) & 0xffff) / 65536.0f; }
static float lerpf(float a, float b, float t) { return a + (b - a) * t; }
static float cl01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }

// ===================================================================
//  Inks: what a voxel is made of
// ===================================================================
// Surfaces: tiles of the misc atlas borrowed from the tool materials (toolmat3d.c), 2 texels a voxel
enum { S_FLAT, S_STONE, S_ICE, S_FACET, S_GOLD, S_IRON, S_WOOD, S_MARBLE, NUM_S };
static const signed char SURF[NUM_S][2] = {           // the tool and palette key that use the tile
    { -1, -1 }, { 1, 2 }, { 8, 2 }, { 14, 8 }, { 16, 9 }, { 10, 6 }, { 0, 0 }, { 13, 2 },
};
static const VoxMat* surfMat[NUM_S];
typedef struct { unsigned char lo[3], hi[3], surf, glow; } Ink;      // the color runs lo -> hi up the part; glow: lights itself
#define MAX_INK 24
static Ink inks[MAX_INK];
static int nInk;
static int ink(int lo, int hi, int surf, int glow) {                 // 0xRRGGBB
    if (nInk >= MAX_INK) return MAX_INK - 1;
    Ink* k = &inks[nInk];
    for (int i = 0; i < 3; i++) { k->lo[i] = lo >> (16 - 8 * i) & 255; k->hi[i] = hi >> (16 - 8 * i) & 255; }
    k->surf = surf; k->glow = glow;
    return nInk++;
}

// ===================================================================
//  Parts
// ===================================================================
// One face, in voxels of its part: corner p, w along the axis after the one it faces, h along the next
typedef struct { unsigned char p[3], w, h, dir, rgb[4][3], uv[4], surf, glow; } PQ;
#define MAX_PQ 4200
static PQ  pq[MAX_PQ];
static int nPq;
typedef struct { short q0, n; } Run;
typedef struct { Run lod[2]; } Shape;                                 // every voxel / half as many each way (Low detail, far away)
typedef struct { Shape s; VoxXf xf; bool mirror; } Part;              // xf: voxels -> model; mirror: again on the other side
#define MAX_PART 96
static Part parts[MAX_PART];
static int  nPart, first[3];                                          // portal w's parts: first[w] .. first[w + 1]
static int  gw, gh, gd;

static void grid(int w, int h, int d) { gw = w; gh = h; gd = d; voxBegin(w, h, d); nInk = 1; }
static void bx(int x0, int y0, int z0, int x1, int y1, int z1, int c) { voxBox(x0, y0, z0, x1, y1, z1, c); }

// How dark a corner is: the more voxels crowd round it, the darker
static float nook(const VoxQuad* q, const float c[3], int s) {
    int a = q->dir >> 1, u = (a + 1) % 3, v = (a + 2) % 3, n = 0, at[3];
    at[a] = (int)c[a] / s - (q->dir & 1 ? 1 : 0);
    for (int i = -1; i <= 0; i++) for (int j = -1; j <= 0; j++) {
        at[u] = (int)c[u] / s + i; at[v] = (int)c[v] / s + j;
        n += voxGet(at[0], at[1], at[2]) != 0;
    }
    static const float K[5] = { 1.0f, 0.84f, 0.70f, 0.60f, 0.56f };
    return K[n];
}
// Meshes the grid (whose voxels are s of the model's, once halved)
static Run faces(int s) {
    static VoxQuad tmp[600];
    VoxMesh m = { tmp, 0, 600 };
    voxMesh(&m, 0, 0, 0, (float)s);
    Run R = { (short)nPq, 0 };
    for (int i = 0; i < m.n && nPq < MAX_PQ; i++) {
        const VoxQuad* q = &tmp[i];
        const Ink* k = &inks[q->col < nInk ? q->col : 0];
        PQ* o = &pq[nPq++];
        for (int j = 0; j < 3; j++) o->p[j] = (unsigned char)q->p[j];
        o->w = (unsigned char)q->w; o->h = (unsigned char)q->h; o->dir = q->dir; o->surf = k->surf; o->glow = k->glow;
        float c[4][3], jit = 1.0f - 0.07f * h01(i * 7 + q->dir);
        voxCorners(q, c);
        for (int j = 0; j < 4; j++) {
            float f = cl01(c[j][1] / gh), sh = k->glow ? 1.0f : jit * nook(q, c[j], s);
            for (int e = 0; e < 3; e++) o->rgb[j][e] = (unsigned char)((k->lo[e] + (k->hi[e] - k->lo[e]) * f) * sh);
        }
        int a = q->dir >> 1, U = a == 0 ? 2 : 0, V = a == 1 ? 2 : 1;      // the face's two axes on the tile: across, up
        for (int e = 0; e < 2; e++) {                                  // where it lies on the 16-voxel tile (bigger faces show all of it, stretched)
            int x0 = (int)c[0][e ? V : U], w0 = (int)c[2][e ? V : U] - x0, u0 = x0 % 16;
            if (w0 >= 16) { u0 = 0; w0 = 16; } else if (u0 + w0 > 16) u0 = 16 - w0;
            o->uv[e] = (unsigned char)u0; o->uv[2 + e] = (unsigned char)(u0 + w0);
        }
    }
    R.n = (short)(nPq - R.q0);
    return R;
}
// The grid as a shape: every voxel, and halved for Low detail and far away
static Shape shape(void) {
    Shape S;
    int w = gw, h = gh, d = gd;
    S.lod[0] = faces(1);
    voxHalve(&w, &h, &d);
    S.lod[1] = faces(2);
    if (S.lod[1].n * 7 < S.lod[0].n) { nPq = S.lod[1].q0; S.lod[1] = S.lod[0]; }     // (thin parts vanish when halved)
    return S;
}
// Stands a shape in the portal: voxel (ox, oy, oz) at xf's origin, each voxel vs big
static void place(Shape s, const VoxXf* xf, float vs, float ox, float oy, float oz, bool mirror) {
    if (nPart >= MAX_PART) return;
    Part* P = &parts[nPart++];
    P->s = s; P->xf = *xf; P->mirror = mirror;
    voxXfScale(&P->xf, vs); voxXfTrans(&P->xf, -ox, -oy, -oz);
}
static VoxXf at(float x, float y, float z) { VoxXf t; voxXfIdent(&t); voxXfTrans(&t, x, y, z); return t; }

// ===================================================================
//  The Worlds Portal: an arch of dressed stone round the red gateway
// ===================================================================
#define VS (1.0f / 28)
#define WP_IN   0.57f            // half the opening's width... in units of 2 (1.14 each side)
#define WP_Y    3.71f            // the opening's height
#define WP_D    0.86f            // how deep the arch is
// the five worlds' colors (Haven, Crimson, Frost, Fungal, Celestial): the gems along the top, the ore in the cart
static const int WORLD_LO[5] = { 0x2f9e4a, 0xb02020, 0x3f9ad8, 0x7a35b8, 0xd8a030 }, WORLD_HI[5] = { 0x8cf09a, 0xff7a5a, 0xc8f4ff, 0xe28cff, 0xfff0a0 };

// A dressed stone w x h x d: its corners cut, a chip, a hairline crack, moss
static Shape stone(int w, int h, int d, int lo, int hi, int seed) {
    grid(w, h, d);
    int body = ink(lo, hi, S_STONE, 0), crack = ink(0x3c3640, 0x3c3640, S_FLAT, 0), moss = ink(0x4c6b38, 0x6f8f48, S_STONE, 0);
    bx(0, 0, 1, w, h, d - 1, body); bx(1, 0, 0, w - 1, h, d, body);
    for (int k = 0; k < 1; k++) {                                     // a knocked corner
        unsigned r = hsh(seed * 31 + k);
        int x = r & 1 ? w - 3 : 0, y = r & 2 ? h - 3 : 0;
        bx(x, y, 0, x + 3, y + 3, 2, 0);
    }
    if (hsh(seed) % 3 == 0) {                                         // a crack down the face
        int x = w / 3 + hsh(seed + 5) % (w / 3);
        for (int y = h - 1; y > h / 3; y -= 4) { bx(x, y - 4, 0, x + 1, y, 1, crack); x += hsh(seed + y) & 1 ? 1 : -1; }
    }
    if (seed % 5 == 1) { bx(1, h - 1, 0, w / 2, h, d - 1, moss); bx(1, h - 3, 0, w / 4, h, 1, moss); }
    return shape();
}
static void buildWorlds(void) {
    static const unsigned char COURSE[6] = { 18, 15, 19, 16, 18, 15 };          // the pillars' stones, bottom up (voxels)
    static const int TONE[3][2] = { { 0x6f6872, 0x8a828c }, { 0x787078, 0x958d96 }, { 0x67606c, 0x807884 } };
    VoxXf t;
    for (int s = 0; s < 2; s++) {
        float x = s ? -1.57f : 1.57f, y = 0.16f;
        t = at(x, 0, WP_D / 2);                                       // the plinth
        grid(30, 6, 30);
        { int c = ink(0x5c5660, 0x787080, S_STONE, 0), i = ink(0x33303a, 0x4a4652, S_IRON, 0);
          bx(0, 0, 0, 30, 4, 30, c); bx(1, 4, 1, 29, 5, 29, i); bx(2, 5, 2, 28, 6, 28, c); }
        place(shape(), &t, VS, 15, 0, 15, false);
        grid(10, 46, 10);                                             // the mortar the stones sit in
        bx(0, 0, 0, 10, 46, 10, ink(0x3a343e, 0x4a434e, S_FLAT, 0));
        t = at(x, 0.1f, WP_D / 2);
        place(shape(), &t, (WP_Y - 0.1f) / 46, 5, 0, 5, false);
        y = 6 * VS;
        for (int k = 0; k < 6; k++) {
            int h = COURSE[(k + s * 3) % 6], w = k % 2 ? 24 : 26;                  // every other stone stands out a little
            t = at(x, y, WP_D / 2);
            place(stone(w, h - 1, w, TONE[(k + s) % 3][0], TONE[(k + s) % 3][1], k * 2 + s + 1), &t, VS, w / 2.0f, 0, w / 2.0f, false);
            y += h * VS;
        }
    }
    // the lintel: wedge stones leaning in on a keystone
    for (int k = 0; k < 2; k++) {
        int w = k ? 20 : 22, h = 26;
        grid(w + 6, h, 26);
        int body = ink(TONE[k][0], TONE[k][1], S_STONE, 0), line = ink(0x4a4450, 0x4a4450, S_FLAT, 0);
        for (int y = 0; y < h; y++) {                                 // the joint slopes toward the key
            int sl = y / 9 * 2, sr = y / 9 * 2;
            bx(sr, y, 0, w + (k ? sl : 6), y + 1, 26, body);
        }
        bx(8, 5, 0, w - 1, 6, 1, line); bx(8, 20, 0, w - 1, 21, 1, line);          // a carved panel
        t = at(k ? 0.74f : 1.454f, WP_Y, WP_D / 2);
        place(shape(), &t, VS, 13, 0, 13, true);
    }
    grid(22, 34, 32);                                                 // the keystone, red, with its gem in a gold claw
    {
        int red = ink(0x8a2420, 0xd8483a, S_STONE, 0), gold = ink(0x9c6a24, 0xf0c050, S_GOLD, 0), dark = ink(0x4a100e, 0x4a100e, S_FLAT, 0);
        for (int y = 0; y < 34; y++) { int e = 4 - y / 9; bx(e, y, 2, 22 - e, y + 1, 30, red); }
        for (int y = 30; y < 34; y++) bx(0, y, 1, 22, y + 1, 31, gold);
        for (int y = 0; y < 3; y++) bx(4, y, 1, 18, y + 1, 31, gold);
        bx(5, 9, 0, 17, 24, 2, gold); bx(7, 11, 0, 15, 22, 2, 0); bx(7, 11, 1, 15, 22, 2, dark);
    }
    t = at(0, WP_Y - 0.06f, WP_D / 2);
    place(shape(), &t, VS, 11, 0, 16, false);
    // the cornice, with a gem for each world set in it
    grid(44, 9, 30);
    { int a = ink(0x5e5862, 0x7c7480, S_STONE, 0), b = ink(0x8a828c, 0xa69ea8, S_STONE, 0), g = ink(0x9c6a24, 0xe0ac44, S_GOLD, 0);
      bx(0, 0, 3, 44, 5, 27, a); bx(0, 5, 1, 44, 7, 29, b); bx(1, 7, 3, 44, 9, 27, a); bx(0, 2, 2, 44, 3, 28, g); }
    t = at(1.18f, WP_Y + 26 * VS, WP_D / 2);
    place(shape(), &t, VS, 22, 0, 15, true);
    for (int k = 0; k < 5; k++) {
        if (k == 2) continue;                                         // (the keystone stands where Frost's would go: it sits on top)
        grid(8, 8, 4);
        int g = ink(0x9c6a24, 0xf0c050, S_GOLD, 0), c = ink(WORLD_LO[k], WORLD_HI[k], S_FLAT, 1);
        bx(0, 0, 1, 8, 8, 4, g); bx(1, 2, 0, 7, 6, 1, c); bx(2, 1, 0, 6, 7, 1, c);
        t = at((2 - k) * 0.68f + (k < 2 ? 0.12f : -0.12f), WP_Y + 26 * VS + 0.13f, 0.02f);
        place(shape(), &t, VS * 1.4f, 4, 4, 2, false);
    }
    grid(16, 28, 16);                                                 // on top, a Frost-blue crystal in a gold cup
    { int g = ink(0x9c6a24, 0xf0c050, S_GOLD, 0), c = ink(WORLD_LO[2], WORLD_HI[2], S_ICE, 0);
      bx(3, 0, 3, 13, 2, 13, g); bx(5, 2, 5, 11, 4, 11, g); bx(3, 4, 3, 13, 6, 13, g);
      bx(5, 6, 5, 11, 9, 11, c); bx(4, 9, 4, 12, 16, 12, c); bx(5, 16, 5, 11, 21, 11, c); bx(6, 21, 6, 10, 25, 10, c); bx(7, 25, 7, 9, 28, 9, c); }
    t = at(0, WP_Y + 33 * VS, WP_D / 2);
    place(shape(), &t, VS, 8, 0, 8, false);
    // two lanterns of red crystal on iron brackets
    grid(12, 24, 16);
    { int i = ink(0x26242c, 0x46424e, S_IRON, 0), c = ink(0xff5a28, 0xffc070, S_FLAT, 1);
      bx(5, 18, 3, 7, 20, 16, i); bx(4, 14, 15, 8, 23, 16, i); bx(5, 16, 5, 7, 18, 7, i);
      bx(2, 14, 2, 10, 16, 10, i); bx(3, 5, 3, 9, 14, 9, c); bx(2, 3, 2, 10, 5, 10, i); bx(4, 1, 4, 8, 3, 8, i);
      bx(5, 5, 2, 7, 14, 10, i); bx(2, 5, 5, 10, 14, 7, i); }
    t = at(1.57f, 2.1f, 0.0f);
    place(shape(), &t, VS, 6, 0, 16, true);
    // the threshold, and the back wall of the gateway
    grid(34, 3, 32);
    { int a = ink(0x6a626c, 0x8c8490, S_STONE, 0), r = ink(0xc03018, 0xc03018, S_FLAT, 1);
      bx(0, 0, 0, 34, 2, 32, a); bx(1, 2, 1, 33, 3, 32, a);
      for (int k = 0; k < 5; k++) bx(3 + k * 6, 2, 3, 7 + k * 6, 3, 5, r); }
    t = at(0, 0, 0.0f);
    place(shape(), &t, 2.28f / 34, 17, 0, 3, false);
    grid(33, 47, 3);
    { int a = ink(0x4c4650, 0x6a626e, S_STONE, 0), b = ink(0x3a343e, 0x3a343e, S_FLAT, 0);
      bx(0, 0, 0, 33, 47, 3, a);
      for (int y = 9; y < 47; y += 10) bx(0, y, 2, 33, y + 1, 3, b); }
    t = at(0, 0, 0.74f);
    place(shape(), &t, 2.36f / 33, 16.5f, 0, 0, false);

    // ---- the mine cart beside it, heaped with ore from every world ----
    const float cx = 2.75f, cz = 0.42f;
    grid(42, 5, 34);                                                  // a bit of track
    { int w = ink(0x4a3018, 0x6e4a28, S_WOOD, 0), r = ink(0x5a5c66, 0x8a8c98, S_IRON, 0);
      for (int k = 0; k < 4; k++) bx(2 + k * 11, 0, 3, 7 + k * 11, 2, 31, w);
      bx(0, 2, 8, 42, 4, 10, r); bx(0, 2, 24, 42, 4, 26, r); }
    t = at(cx, 0, cz);
    place(shape(), &t, VS, 21, 0, 17, false);
    grid(34, 24, 28);
    {
        int b = ink(0x3e4048, 0x666874, S_IRON, 0), rim = ink(0x7c7e8a, 0xa4a6b2, S_IRON, 0), rv = ink(0xb4b6c0, 0xd0d2dc, S_FLAT, 0), in = ink(0x24242a, 0x24242a, S_FLAT, 0);
        for (int y = 0; y < 16; y++) { int e = 4 - y / 4 * 4 / 3; bx(e, y, 2, 34 - e, y + 1, 26, b); }
        bx(2, 12, 4, 32, 16, 24, in);
        bx(0, 15, 1, 34, 18, 27, rim); bx(2, 14, 3, 32, 18, 25, 0); bx(2, 13, 3, 32, 14, 25, in);
        for (int s = 0; s < 2; s++) { int z = s ? 26 : 1; bx(9, 1, z, 11, 15, z + 1, rim); bx(23, 1, z, 25, 15, z + 1, rim);
            for (int k = 0; k < 4; k++) { if (!s) bx(9 + (k & 1) * 14, 3 + (k >> 1) * 8, 0, 10 + (k & 1) * 14, 4 + (k >> 1) * 8, 1, rv); } }
    }
    t = at(cx, 0.27f, cz);
    place(shape(), &t, VS, 17, 0, 14, false);
    for (int k = 0; k < 7; k++) {                                     // lumps of ore, one glinting color per world
        grid(9, 8, 9);
        int e = k % 5, c = ink(WORLD_LO[e], WORLD_HI[e], S_FACET, 0), r = ink(0x4c4650, 0x7a727c, S_STONE, 0);
        bx(0, 1, 1, 9, 6, 8, r); bx(1, 0, 0, 8, 5, 9, r);
        bx(2, 6, 2, 7, 8, 7, c); bx(3, 2, 0, 7, 5, 1, c);
        static const float O[7][3] = { { -0.36f, 0, -0.14f }, { -0.05f, 0.02f, -0.16f }, { 0.28f, 0, -0.12f }, { -0.22f, 0, 0.16f }, { 0.12f, 0.01f, 0.17f }, { 0.36f, -0.02f, 0.14f }, { 0.0f, 0.2f, 0.0f } };
        t = at(cx + O[k][0], 0.72f + O[k][1], cz + O[k][2]);
        voxXfRotY(&t, k * 1.3f); voxXfRotX(&t, 0.25f * (k % 3 - 1));
        place(shape(), &t, VS * 1.1f, 4.5f, 0, 4.5f, false);
    }
    grid(10, 10, 3);                                                  // spoked wheels
    { int i = ink(0x2a2a32, 0x4e505a, S_IRON, 0), h = ink(0x8a8c98, 0xa4a6b2, S_FLAT, 0);
      bx(2, 0, 0, 8, 10, 2, i); bx(0, 2, 0, 10, 8, 2, i); bx(4, 4, 2, 6, 6, 3, h); }
    Shape wheel = shape();
    for (int k = 0; k < 4; k++) {
        t = at(cx + (k & 1 ? 0.33f : -0.33f), 0.14f, cz + (k & 2 ? 0.33f : -0.33f));
        if (!(k & 2)) voxXfRotY(&t, M_PI);
        place(wheel, &t, VS, 5, 0, 1, false);
    }
}

// ===================================================================
//  The Rebirth portal: a phoenix of amethyst and gold rising round a ring of rune stones
// ===================================================================
#define RP_CY   2.92f            // the middle of the vortex
#define RP_R    1.40f            // its radius
#define RP_Z    0.55f            // the ring's middle, front to back
#define RP_WX   1.78f            // where the wings leave the ring
#define NUM_FEATHER 17
static struct { float ox, oy, oz, dx, dy, len; } feather[NUM_FEATHER];   // where each one runs, for the light that climbs them
static int nFeather;

// A feather w voxels wide and len tall: a quill, a vane that widens then comes to a glowing point,
// notched where the barbs part, a raised gold spine
static Shape featherShape(int w, int len, int lo, int hi) {
    grid(w, len, 4);
    int v = ink(lo, hi, S_ICE, 0), g = ink(0xa86c22, 0xffe08a, S_FLAT, 0), t = ink(0xff70b8, 0xffcc78, S_FLAT, 1);
    int half = w / 2;
    // the vane in bands: a quill, the full width, two steps in, the glowing point. The spine floats
    // a voxel in front of it, so it doesn't cut the vane's faces in two
    bx(0, 6, 2, w, len - 11, 4, v); bx(half - 1, 0, 2, half + 2, 6, 4, v); bx(1, len - 11, 2, w - 1, len - 7, 4, v);
    bx(half - 1, len - 7, 2, half + 2, len - 3, 4, t); bx(half, len - 3, 2, half + 1, len, 4, t);
    if (len > 30) bx(0, len * 5 / 9, 2, 2, len * 5 / 9 + 1, 4, 0);       // parted barbs
    bx(half, 0, 0, half + 1, len - 5, 1, g);
    Shape S;
    S.lod[0] = faces(1);
    voxBegin(w, len, 4);                                              // Low detail: just the blade and its point
    bx(1, 2, 2, w - 1, len - 9, 4, v); bx(half - 1, len - 9, 2, half + 2, len, 4, t);
    S.lod[1] = faces(1);
    return S;
}
// Fans a feather out of the wing: its root (from the wing's shoulder), its angle from straight up
static void plume(Shape s, float vs, int w, int len, float x, float y, float z, float deg) {
    const float sweep = 0.20f;                                        // the wings are swept back
    VoxXf t = at(RP_WX, RP_CY, RP_Z);
    voxXfRotY(&t, -sweep);
    voxXfTrans(&t, x, y, z);
    voxXfRotZ(&t, -deg * M_PI / 180);
    place(s, &t, vs, w / 2 + 0.5f, 0, 2, true);
    if (nFeather < NUM_FEATHER) {
        float a[3] = { 0, 0.15f * len * vs, -2.2f * vs }, b[3] = { 0, 0.95f * len * vs, -2.2f * vs }, A[3], B[3];
        voxXfApply(&t, a, A); voxXfApply(&t, b, B);
        feather[nFeather].ox = A[0]; feather[nFeather].oy = A[1]; feather[nFeather].oz = A[2];
        feather[nFeather].dx = B[0] - A[0]; feather[nFeather].dy = B[1] - A[1]; feather[nFeather].len = B[2] - A[2];
        nFeather++;
    }
}
static void buildRebirth(void) {
    VoxXf t;
    // ---- three steps of violet marble, gold-edged, runes cut in the risers ----
    for (int k = 0; k < 3; k++) {
        static const unsigned char GW[3] = { 48, 42, 35 }, GD[3] = { 22, 19, 15 };
        const float V = 0.079f;
        int w = GW[k], d = GD[k];
        grid(w, 3, d);
        int a = ink(0x4c3f66, 0x6c5a8c, S_STONE, 0), b = ink(0x8772aa, 0xa48cc8, S_MARBLE, 0), g = ink(0xb07a2a, 0xeebc58, S_GOLD, 0), r = ink(0xb050f0, 0xe090ff, S_FLAT, 1), d2 = ink(0x342a48, 0x342a48, S_FLAT, 0);
        for (int z = 0; z < d; z++) {                                  // cut corners
            int e = z < 2 || z >= d - 2 ? 3 : 0;
            bx(e, 0, z, w - e, 2, z + 1, a); bx(e, 2, z, w - e, 3, z + 1, b);
        }
        bx(5, 2, 1, w - 5, 3, 2, g);
        if (k == 1) for (int i = 0; i < 5; i++) {                      // runes on the middle riser, between carved panels
            int x = w / 2 - 17 + i * 8;
            bx(x, 0, 0, x + 1, 2, 1, r); bx(x + 1, i & 1, 0, x + 2, (i & 1) + 1, 1, r); if (i % 2 == 0) bx(x + 2, 0, 0, x + 3, 2, 1, r);
        } else for (int i = 0; i < 6 - k; i++) { int x = w / 2 - (6 - k) * 3 + i * 6; bx(x + 1, 0, 0, x + 5, 1, 1, d2); }
        t = at(0, k * 3 * V, RP_Z);
        place(shape(), &t, V, w / 2.0f, 0, d * 0.5f, false);
    }
    // ---- the ring: eight rune stones between eight plain ones, on a gold inner band ----
    grid(24, 17, 16);
    {
        int c = ink(0x5a4680, 0x8468b4, S_STONE, 0), hi = ink(0x9c84c8, 0xb8a0e0, S_MARBLE, 0), g = ink(0xb07a2a, 0xf4c65c, S_GOLD, 0), dk = ink(0x1c0c34, 0x1c0c34, S_FLAT, 0);
        for (int y = 0; y < 17; y++) { int e = y < 2 ? 4 : y < 9 ? 3 : 1; bx(e, y, y < 2 ? 1 : 0, 24 - e, y + 1, y < 2 ? 15 : 16, y < 2 ? g : c); }
        bx(0, 15, 0, 24, 17, 16, hi);
        bx(6, 4, 0, 18, 14, 1, g); bx(7, 5, 0, 17, 13, 1, dk);           // a gold frame for the rune (portals3dBuild lights it)
    }
    Shape big = shape();
    grid(24, 14, 12);
    {
        int c = ink(0x423258, 0x5e4a80, S_STONE, 0), g = ink(0xb07a2a, 0xf4c65c, S_GOLD, 0), l = ink(0x7a62a4, 0x7a62a4, S_FLAT, 0);
        for (int y = 0; y < 14; y++) { int e = y < 2 ? 4 : 2; bx(e, y, 0, 24 - e, y + 1, 12, y < 2 ? g : c); }
        bx(5, 11, 0, 19, 12, 1, l);
        bx(10, 6, 0, 14, 10, 1, g); bx(11, 7, 0, 13, 9, 1, l);
    }
    Shape small = shape();
    for (int k = 0; k < 16; k++) {
        t = at(0, RP_CY, RP_Z);
        voxXfRotZ(&t, k * TAU / 16);
        voxXfTrans(&t, 0, RP_R - 0.03f, 0);
        if (k % 2) place(small, &t, VS * 0.98f, 12, 0, 6, false); else place(big, &t, VS * 0.98f, 12, 0, 8, false);
    }
    // the ring's closed back: dark stone with a golden sun, for whoever comes up from the river
    grid(25, 25, 3);
    {
        int c = ink(0x2c2040, 0x4a3a68, S_STONE, 0), g = ink(0xa87428, 0xecba54, S_GOLD, 0);
        bx(4, 0, 0, 21, 25, 2, c); bx(0, 4, 0, 25, 21, 2, c); bx(2, 2, 0, 23, 23, 2, c);
        bx(9, 9, 2, 16, 16, 3, g); bx(12, 2, 2, 13, 23, 3, g); bx(2, 12, 2, 23, 13, 3, g);
        for (int k = 0; k < 4; k++) for (int i = 5; i < 8; i++) { int x = 12 + (k & 1 ? i : -i), y = 12 + (k & 2 ? i : -i); bx(x, y, 2, x + 1, y + 1, 3, g); }
    }
    t = at(0, RP_CY, RP_Z + 0.20f);
    place(shape(), &t, 1.44f / 12.5f, 12.5f, 12.5f, 0, false);
    // ---- the cradle that holds the ring: a talon either side ----
    grid(30, 34, 18);
    {
        int c = ink(0x54427a, 0x7c64aa, S_STONE, 0), g = ink(0xb07a2a, 0xf4c65c, S_GOLD, 0), d = ink(0x3a2c56, 0x3a2c56, S_FLAT, 0);
        for (int y = 0; y < 34; y++) {
            int q = y < 6 ? -1 : (y - 6) / 4 * 4, in = q < 0 ? 0 : (int)(30 - 30 * cosf(q / 28.0f * 1.15f)) + 1, out = 22 + y / 12 * 4;      // the inside follows the ring
            if (in < out) bx(in, y, y < 28 ? 0 : 3, out, y + 1, y < 28 ? 18 : 15, c);
        }
        bx(0, 0, 0, 23, 3, 18, g); bx(18, 12, 0, 26, 14, 18, g);
        bx(5, 6, 0, 13, 7, 1, d);
    }
    t = at(0.40f, 9 * 0.079f, RP_Z);
    place(shape(), &t, VS * 1.15f, 0, 0, 9, true);
    grid(26, 12, 12);
    { int c = ink(0x3e305a, 0x5c4882, S_STONE, 0); bx(0, 0, 0, 26, 12, 12, c); }
    t = at(0, 9 * 0.079f, RP_Z);
    place(shape(), &t, VS * 1.15f, 13, 0, 6, false);
    // ---- the phoenix's head over the ring ----
    grid(18, 30, 30);
    {
        int v = ink(0x7030c8, 0xd878f8, S_ICE, 0), l = ink(0xe890ff, 0xffb8f0, S_FLAT, 0), g = ink(0xb07a2a, 0xffd468, S_GOLD, 0), e = ink(0xfff4c0, 0xfff4c0, S_FLAT, 1), dk = ink(0x3a1470, 0x3a1470, S_FLAT, 0);
        bx(2, 0, 10, 16, 3, 26, g); bx(3, 3, 11, 15, 4, 25, g);           // a gold collar
        bx(4, 4, 11, 14, 12, 24, v); bx(5, 10, 9, 13, 16, 22, v);        // the neck, leaning forward
        for (int k = 0; k < 4; k++) { bx(5 + k, 9 - k, 10, 6 + k, 11 - k, 11, l); bx(12 - k, 9 - k, 10, 13 - k, 11 - k, 11, l); }      // a ruff
        bx(8, 4, 10, 10, 7, 11, e);
        bx(4, 14, 8, 14, 23, 20, v); bx(5, 23, 9, 13, 25, 19, v); bx(5, 13, 7, 13, 22, 8, v);      // the head
        bx(3, 17, 8, 7, 21, 11, dk); bx(11, 17, 8, 15, 21, 11, dk); bx(5, 17, 6, 7, 21, 8, dk); bx(11, 17, 6, 13, 21, 8, dk);
        bx(3, 18, 7, 6, 20, 10, e); bx(12, 18, 7, 15, 20, 10, e);         // eyes, gold brows over them
        bx(3, 21, 6, 7, 22, 14, g); bx(11, 21, 6, 15, 22, 14, g); bx(7, 20, 6, 11, 24, 8, g); bx(8, 24, 8, 10, 27, 12, g);
        bx(7, 14, 3, 11, 20, 7, g); bx(7, 13, 1, 11, 17, 3, g); bx(8, 10, 0, 10, 15, 2, g);         // the hooked beak
    }
    t = at(0, RP_CY + RP_R + 0.52f, RP_Z);
    place(shape(), &t, VS * 1.35f, 9, 0, 17, false);
    {   // its crest: three plumes thrown back
        Shape c = featherShape(7, 26, 0xa038e0, 0xff90e8);
        for (int k = 0; k < 3; k++) {
            t = at((k - 1) * 0.12f, RP_CY + RP_R + 1.62f, RP_Z + 0.02f);
            voxXfRotZ(&t, -(k - 1) * 0.55f); voxXfRotX(&t, 0.42f);
            place(c, &t, VS * (k == 1 ? 1.2f : 1.0f), 3.5f, 1, 2, false);
        }
    }
    // ---- the wings: flight feathers, then a row of short ones over their roots, then the gold arm ----
    nFeather = 0;
    {
        Shape p0 = featherShape(9, 46, 0x3a1a98, 0xd84cf0), p1 = featherShape(9, 38, 0x3a1a98, 0xd84cf0);
        Shape s0 = featherShape(9, 28, 0x4a1ca0, 0xc850ec), c0 = featherShape(9, 20, 0x9a34d8, 0xff9cf0);
        static const float P[7][4] = {          // root x, y, angle, size
            { 0.34f, 1.02f, 2, 0.046f }, { 0.40f, 0.92f, 15, 0.047f }, { 0.45f, 0.80f, 28, 0.045f }, { 0.48f, 0.66f, 41, 0.050f }, { 0.48f, 0.50f, 54, 0.045f }, { 0.45f, 0.34f, 67, 0.041f }, { 0.40f, 0.18f, 80, 0.038f } };
        for (int k = 0; k < 7; k++) plume(k < 3 ? p0 : p1, P[k][3], 9, k < 3 ? 46 : 38, P[k][0], P[k][1], 0.07f + (k & 1) * 0.05f, P[k][2]);
        for (int k = 0; k < 4; k++) plume(s0, 0.040f - k * 0.002f, 9, 28, 0.32f - k * 0.10f, 0.02f - k * 0.20f, 0.07f + (k & 1) * 0.05f, 94 + k * 13.0f);
        for (int k = 0; k < 6; k++) plume(c0, 0.040f - k * 0.0012f, 9, 20, 0.28f + (k < 3 ? k * 0.04f : (5 - k) * 0.05f), 0.92f - k * 0.24f, -0.07f - (k & 1) * 0.04f, 8 + k * 19.0f);
    }
    for (int k = 0; k < 3; k++) {                                     // the arm: shoulder, forearm, wrist
        static const float A[3][4] = { { -0.10f, -0.62f, 24, 26 }, { 0.10f, -0.10f, 14, 24 }, { 0.24f, 0.46f, 2, 20 } };
        int len = (int)A[k][3];
        grid(9, len, 9);
        int g = ink(0x9c6824, 0xf8cc64, S_GOLD, 0), d = ink(0x6a4210, 0x6a4210, S_FLAT, 0);
        bx(1, 0, 1, 8, len, 8, g); bx(0, len - 6, 0, 9, len - 1, 9, g); bx(3, 3, 0, 6, len - 8, 1, d);
        t = at(RP_WX, RP_CY, RP_Z);
        voxXfRotY(&t, -0.20f); voxXfTrans(&t, A[k][0], A[k][1], -0.03f); voxXfRotZ(&t, -A[k][2] * M_PI / 180);
        place(shape(), &t, VS * (1.0f - k * 0.1f), 4.5f, 0, 4.5f, true);
    }
    grid(11, 13, 9);                                                  // a gem at the wrist
    { int g = ink(0xb07a2a, 0xffd468, S_GOLD, 0), c = ink(0xe040d0, 0xffb0ff, S_FLAT, 1), w = ink(0xffe8ff, 0xffe8ff, S_FLAT, 1);
      bx(1, 1, 2, 10, 12, 8, g); bx(3, 2, 1, 8, 11, 2, c); bx(2, 4, 1, 9, 9, 2, c); bx(4, 4, 0, 7, 9, 1, c); bx(4, 7, 0, 6, 9, 1, w); }
    t = at(RP_WX, RP_CY, RP_Z);
    voxXfRotY(&t, -0.20f); voxXfTrans(&t, 0.29f, 1.08f, -0.10f);
    place(shape(), &t, VS, 5.5f, 6.5f, 5, true);
    // ---- a fire bowl at each front corner ----
    grid(18, 26, 18);
    {
        int c = ink(0x54427a, 0x7c64aa, S_STONE, 0), g = ink(0xa87428, 0xf4c65c, S_GOLD, 0), f = ink(0xd070ff, 0xd070ff, S_FLAT, 1);
        bx(4, 0, 4, 14, 3, 14, c); bx(6, 3, 6, 12, 17, 12, c); bx(5, 9, 5, 13, 11, 13, g);
        bx(4, 17, 4, 14, 19, 14, g); bx(2, 19, 2, 16, 23, 16, g);
        bx(4, 22, 4, 14, 23, 14, f);
        for (int k = 0; k < 4; k++) bx(k & 1 ? 14 : 2, 23, k & 2 ? 14 : 2, k & 1 ? 16 : 4, 26, k & 2 ? 16 : 4, g);
    }
    t = at(1.52f, 3 * 0.079f, 0.10f);
    place(shape(), &t, VS, 9, 0, 9, true);
}

static void build(void) {
    static bool built;
    if (built) return;
    built = true;
    for (int k = 1; k < NUM_S; k++) surfMat[k] = voxMatGet(toolmat3dGlow(SURF[k][0], SURF[k][1], 0));
    first[0] = nPart; buildWorlds();
    first[1] = nPart; buildRebirth();
    first[2] = nPart;
#ifdef PORTAL_STATS
    for (int w = 0; w < 2; w++) {
        int n[2] = { 0, 0 };
        for (int k = first[w]; k < first[w + 1]; k++) for (int l = 0; l < 2; l++) n[l] += parts[k].s.lod[l].n * (parts[k].mirror ? 2 : 1);
        for (int k = first[w]; k < first[w + 1]; k++) printf("%d/%d%s ", parts[k].s.lod[0].n, parts[k].s.lod[1].n, parts[k].mirror ? "x2" : "");
        printf("\nportal %d: %d parts, %d quads near, %d far\n", w, first[w + 1] - first[w], n[0], n[1]);
    }
    printf("%d of %d faces kept, %d of %d parts\n", nPq, MAX_PQ, nPart, MAX_PART);
#endif
}

// ===================================================================
//  Drawing
// ===================================================================
static VoxXf XF;                                                      // model -> world for the portal being drawn
static void stand(float x, float z, int dir) {
    static const float NX[4] = { 0, 1, 0, -1 }, NZ[4] = { 1, 0, -1, 0 };
    XF = at(x, 0, z);
    voxXfRotY(&XF, atan2f(-NX[dir & 3], -NZ[dir & 3]));                  // the front (-z) looks the way the building faces
}
static const float NRM[6][3] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };
static void emit(const Part* P, int lod, bool flip, const float light[3]) {
    VoxXf M = P->xf, X;
    if (flip) { for (int i = 0; i < 3; i++) M.m[i] = -M.m[i]; M.t[0] = -M.t[0]; }
    voxXfMul(&X, &XF, &M);
    float shade[6], wu, wv, wu1, wv1;
    tex3dMiscUV(MT_WHITE, &wu, &wv, &wu1, &wv1);
    wu = (wu + wu1) * 0.5f; wv = (wv + wv1) * 0.5f;
    float nrm[6][3];
    for (int d = 0; d < 6; d++) {                                      // the sun is overhead, a little to one side
        float* n = nrm[d]; float l = 0;
        for (int i = 0; i < 3; i++) { n[i] = X.m[i * 3] * NRM[d][0] + X.m[i * 3 + 1] * NRM[d][1] + X.m[i * 3 + 2] * NRM[d][2]; l += n[i] * n[i]; }
        l = l > 0 ? 1.0f / sqrtf(l) : 1;
        shade[d] = 0.78f + 0.24f * n[1] * l - 0.09f * n[0] * l + 0.04f * n[2] * l;
    }
    const PQ* q = &pq[P->s.lod[lod].q0];
    for (int k = 0; k < P->s.lod[lod].n; k++, q++) {
        VoxQuad v = { { q->p[0], q->p[1], q->p[2] }, q->w, q->h, 1, q->dir };
        float c[4][3], p[4][3], col[4][3], uv[4][2];
        voxCorners(&v, c);
        const VoxMat* m = surfMat[q->surf];
        for (int j = 0; j < 4; j++) {
            voxXfApply(&X, c[j], p[j]);
            for (int e = 0; e < 3; e++) {
                float o = q->rgb[j][e] / 255.0f * (m ? m->inv[e] : 1.0f) * (q->glow ? 1.1f : light[e] * shade[q->dir]);
                col[j][e] = o > 1.9f ? 1.9f : o;
            }
            uv[j][0] = wu; uv[j][1] = wv;
        }
        if (m) {
            const float in = 0.04f / TX_MISC_SIZE;
            int U = (q->dir >> 1) == 0 ? 2 : 0;                        // which of the corners' axes runs across the tile
            for (int j = 0; j < 4; j++) {
                float a = c[j][U] == c[0][U] ? q->uv[0] : q->uv[2];
                int V = (q->dir >> 1) == 1 ? 2 : 1;
                float b = c[j][V] == c[0][V] ? q->uv[1] : q->uv[3];
                uv[j][0] = m->u0 + m->du * a / 16 + (a > 8 ? -in : in); uv[j][1] = m->v0 - m->du * (16 - b) / 16 + (b > 8 ? -in : in);
            }
        }
        meshQuadOut(TEX_MISC, p, uv, col, nrm[q->dir]);
    }
}
void portals3dBuildStatic(int which, float x, float z, int dir) {
    build();
    stand(x, z, dir);
    float L[3];
    c3pLight(x, 2.0f, z, 1.0f, L);
    // From MESH_ST_FINE on a voxel is half a pixel: there the halved copy looks the same for a third of the faces
    for (int lod = c3Detail == C3_DETAIL_LOW ? 1 : 0; lod < 2; lod++) {
        if (c3Detail != C3_DETAIL_LOW) meshStaticLod(lod ? MESH_ST_FAR_F : MESH_ST_NEAR_F);
        for (int k = first[which]; k < first[which + 1]; k++) {
            emit(&parts[k], lod, false, L);
            if (parts[k].mirror) emit(&parts[k], lod, true, L);
        }
    }
    meshStaticLod(MESH_ST_ALL);
}

// ---- light: everything below is built every frame ----
static float lightUV[4][2];
static void quadL(const float p[4][3], const float c[4][3]) { meshQuadC(TEX_MISC, p, lightUV, c); }
static void lightFrame(void) {
    float u0, v0, u1, v1;
    tex3dMiscUV(MT_WHITE, &u0, &v0, &u1, &v1);
    for (int i = 0; i < 4; i++) { lightUV[i][0] = (u0 + u1) * 0.5f; lightUV[i][1] = (v0 + v1) * 0.5f; }
}
static void toW(float x, float y, float z, float out[3]) { float p[3] = { x, y, z }; voxXfApply(&XF, p, out); }
static void glowCubeM(float x, float y, float z, float half, float r, float g, float b) {
    float c[3], rgb[3] = { r, g, b };
    toW(x, y, z, c);
    voxGlowCube(c, half, rgb);
}
// A flame: a stack of cubes that sway and shrink, hot at the foot
static void flame(float x, float y, float z, float s, int f, const float hot[3], const float cool[3]) {
    for (int k = 0; k < 7; k++) {
        float t = fmodf(f * 0.022f + k * 0.143f, 1.0f), w = 0.05f * s * sinf(f * 0.13f + k * 2.1f) * (0.3f + t);
        glowCubeM(x + w, y + t * 0.52f * s, z + 0.03f * s * sinf(f * 0.17f + k), (0.062f * sinf(M_PI * (0.30f + 0.66f * t)) + 0.006f) * s,
                  lerpf(hot[0], cool[0], t), lerpf(hot[1], cool[1], t), lerpf(hot[2], cool[2], t));
    }
}

// The vortex: a funnel of violet light turning into a white-hot heart. Its surface is a net of
// corners whose colors carry the smooth swirl; crisp ribbons of light run down over it.
void portals3dDrawVortex(const float center[3], const float right[3], const float up[3], const float normal[3],
                         float radius, int frame, const float camEye[3]) {
    voxFrame(camEye);
    lightFrame();
    float k = radius / 17.0f, turn = frame * 0.035f, pulse = 0.5f + 0.5f * sinf(frame * 0.08f);
    // point on the vortex: a, b across (radius 17), d = depth into the portal
    #define VP(out, a, b, d) do { for (int _i = 0; _i < 3; _i++) out[_i] = center[_i] + (right[_i] * (a) + up[_i] * (b) - normal[_i] * (d)) * k; } while (0)
    enum { SEG = 20, RING = 5 };
    static const float RR[RING] = { 17.2f, 13.0f, 8.6f, 4.8f, 0.0f }, DD[RING] = { 1.0f, 3.4f, 4.9f, 5.7f, 6.1f };
    static const float LO[RING][3] = { { 0.16f, 0.05f, 0.34f }, { 0.10f, 0.02f, 0.26f }, { 0.16f, 0.04f, 0.40f }, { 0.50f, 0.18f, 0.85f }, { 1.25f, 1.0f, 1.3f } };
    static const float HI[RING][3] = { { 0.46f, 0.16f, 0.86f }, { 0.44f, 0.14f, 0.90f }, { 0.66f, 0.24f, 1.05f }, { 1.05f, 0.56f, 1.25f }, { 1.25f, 1.0f, 1.3f } };
    static float cs[SEG + 1], sn[SEG + 1];
    if (cs[0] == 0) for (int i = 0; i <= SEG; i++) { cs[i] = cosf(i * TAU / SEG); sn[i] = sinf(i * TAU / SEG); }
    float pt[RING][SEG + 1][3], cc[RING][SEG + 1][3];
    for (int r = 0; r < RING; r++) for (int i = 0; i <= SEG; i++) {
        float arm = 0.5f + 0.5f * sinf(2 * (i % SEG) * TAU / SEG + r * 1.15f - turn * 2.0f);
        arm *= arm;
        VP(pt[r][i], cs[i] * RR[r], sn[i] * RR[r], DD[r]);
        for (int e = 0; e < 3; e++) cc[r][i][e] = lerpf(LO[r][e], HI[r][e], arm);
    }
    for (int r = 0; r + 1 < RING; r++) for (int i = 0; i < SEG; i++) {
        float p[4][3], c[4][3];
        memcpy(p[0], pt[r][i], 12); memcpy(p[1], pt[r][i + 1], 12); memcpy(p[2], pt[r + 1][i + 1], 12); memcpy(p[3], pt[r + 1][i], 12);
        memcpy(c[0], cc[r][i], 12); memcpy(c[1], cc[r][i + 1], 12); memcpy(c[2], cc[r + 1][i + 1], 12); memcpy(c[3], cc[r + 1][i], 12);
        quadL(p, c);
    }
    // ribbons: 3 bright ones and 3 thin ones between them, winding in; pale on the leading edge
    for (int arm = 0; arm < 6; arm++) {
        bool thin = arm & 1;
        const int N = thin ? 6 : 9;
        float prev[2][3], pc[2][3];
        for (int j = 0; j <= N; j++) {
            float t = (float)j / N, rad = lerpf(thin ? 14.5f : 16.6f, thin ? 5.5f : 2.0f, t), a = -turn * 1.6f + arm * TAU / 6 + 2.9f * t * (0.7f + 0.3f * t);
            float w = (thin ? 0.055f : 0.13f) * sinf(M_PI * (0.12f + 0.80f * t)), dep = lerpf(0.6f, 5.2f, sqrtf(t));
            float q[2][3], c[2][3];
            VP(q[0], cosf(a - w) * rad, sinf(a - w) * rad, dep);
            VP(q[1], cosf(a + w) * rad, sinf(a + w) * rad, dep);
            float b = thin ? 0.75f : 1.0f;
            c[0][0] = lerpf(0.36f, 1.1f, t) * b; c[0][1] = lerpf(0.10f, 0.7f, t) * b; c[0][2] = lerpf(0.92f, 1.2f, t) * b;
            c[1][0] = lerpf(0.86f, 1.2f, t) * b; c[1][1] = lerpf(0.52f, 1.1f, t) * b; c[1][2] = 1.15f * b;
            if (j) {
                float p[4][3], cq[4][3];
                memcpy(p[0], prev[0], 12); memcpy(p[1], prev[1], 12); memcpy(p[2], q[1], 12); memcpy(p[3], q[0], 12);
                memcpy(cq[0], pc[0], 12); memcpy(cq[1], pc[1], 12); memcpy(cq[2], c[1], 12); memcpy(cq[3], c[0], 12);
                quadL(p, cq);
            }
            memcpy(prev, q, sizeof q); memcpy(pc, c, sizeof c);
        }
    }
    {   // the heart: an eight-pointed star that breathes
        float white[3] = { 1.35f, 1.3f, 1.35f }, vio[3] = { 1.0f, 0.55f, 1.2f }, c[4][3], p[4][3];
        for (int i = 0; i < 8; i++) {
            float a = i * TAU / 8 + turn * 0.5f, l = (i & 1 ? 2.8f : 5.0f) * (0.8f + 0.35f * pulse), w = 0.36f;
            VP(p[0], 0, 0, 4.6f); VP(p[1], cosf(a - w) * 1.7f, sinf(a - w) * 1.7f, 4.6f); VP(p[2], cosf(a) * l, sinf(a) * l, 4.6f); VP(p[3], cosf(a + w) * 1.7f, sinf(a + w) * 1.7f, 4.6f);
            for (int j = 0; j < 4; j++) memcpy(c[j], j == 2 ? vio : white, 12);
            quadL(p, c);
        }
    }
    for (int i = 0; i < 6; i++) {                                     // sparks drawn in
        float t = fmodf(frame * 0.009f + i / 6.0f, 1.0f), rad = 16.5f * (1 - t * t) + 1, a = i * 2.4f - frame * 0.02f + t * t * 5.0f, c[3];
        float rgb[3] = { 1.1f, lerpf(0.65f, 1.1f, t), 1.2f };
        VP(c, cosf(a) * rad, sinf(a) * rad, lerpf(-0.5f, 4.5f, t));
        voxGlowCube(c, (0.55f * (1 - t) + 0.2f) * k, rgb);
    }
    #undef VP
}

static void worldsLight(int f) {
    // the red gateway: a sheet of ember light, brighter toward the ground, waves rolling up it...
    enum { GX = 4, GY = 7 };
    float pt[GY + 1][GX + 1][3], cc[GY + 1][GX + 1][3];
    for (int j = 0; j <= GY; j++) for (int i = 0; i <= GX; i++) {
        float x = lerpf(1.16f, -1.16f, (float)i / GX), v = (float)j / GY, y = 0.12f + v * (WP_Y - 0.1f);
        float w = 0.5f + 0.5f * sinf(f * 0.05f - v * 7.0f + sinf(f * 0.021f + i * 1.7f) * 1.6f), side = 1.0f - 0.55f * fabsf(i - 2.0f) / 2;
        float h = (0.25f + 0.55f * w) * side * (1.15f - 0.55f * v);
        toW(x, y, 0.70f - 0.10f * side, pt[j][i]);
        cc[j][i][0] = 0.16f + 1.05f * h; cc[j][i][1] = 0.02f + 0.42f * h * h; cc[j][i][2] = 0.03f + 0.10f * h;
    }
    for (int j = 0; j < GY; j++) for (int i = 0; i < GX; i++) {
        float p[4][3], c[4][3];
        memcpy(p[0], pt[j][i], 12); memcpy(p[1], pt[j][i + 1], 12); memcpy(p[2], pt[j + 1][i + 1], 12); memcpy(p[3], pt[j + 1][i], 12);
        memcpy(c[0], cc[j][i], 12); memcpy(c[1], cc[j][i + 1], 12); memcpy(c[2], cc[j + 1][i + 1], 12); memcpy(c[3], cc[j + 1][i], 12);
        quadL(p, c);
    }
    // ...and the bands that drift from side to side in front of it, at three depths: molten along the
    // top, fading out at both ends
    for (int i = 0; i < 10; i++) {
        float y = 3.52f - i * 0.355f, off = 0.42f * sinf(f * 0.045f + i * 0.8f), half = 0.86f - 0.55f * fabsf(off), z = 0.16f + (i % 3) * 0.15f;
        float hot = i / 9.0f, bob = 0.04f * sinf(f * 0.07f + i * 1.9f), h = 0.085f + 0.02f * sinf(f * 0.09f + i);
        float mid[3] = { 1.25f, 0.38f + 0.62f * hot, 0.16f + 0.16f * hot }, low[3] = { 0.95f, 0.14f + 0.30f * hot, 0.06f }, end[3] = { 0.52f, 0.06f, 0.04f };
        for (int s = 0; s < 2; s++) {
            float x0 = off, x1 = off + (s ? -half : half), p[4][3], c[4][3];
            x1 = x1 > 1.1f ? 1.1f : x1 < -1.1f ? -1.1f : x1;
            toW(x0, y + h + bob, z, p[0]); toW(x1, y + h * 0.3f - bob, z, p[1]); toW(x1, y - h * 0.3f - bob, z, p[2]); toW(x0, y - h + bob, z, p[3]);
            memcpy(c[0], mid, 12); memcpy(c[1], end, 12); memcpy(c[2], end, 12); memcpy(c[3], low, 12);
            quadL(p, c);
        }
    }
    float g = 0.85f + 0.3f * sinf(f * 0.07f);                            // the keystone's gem
    glowCubeM(0, WP_Y - 0.06f + 16.5f * VS, -0.11f, 0.105f, g * 1.1f, g * 0.5f, g * 0.38f);
    glowCubeM(0, WP_Y - 0.06f + 16.5f * VS, -0.17f, 0.055f, g * 1.3f, g * 0.95f, g * 0.75f);
    for (int i = 0; i < 9; i++) {                                     // embers blown out of the gateway
        float t = fmodf(f * 0.008f + i * 0.111f, 1.0f), x = (h01(i + 5) - 0.5f) * 1.9f + 0.18f * sinf(f * 0.04f + i);
        glowCubeM(x, 0.4f + h01(i + 40) * 1.4f + t * 2.2f, 0.45f - t * 1.7f, 0.045f * (1 - t) + 0.01f, 1.25f, 0.45f + 0.35f * (i & 1), 0.18f);
    }
}

static void rebirthLight(int f, const float eye[3]) {
    {   // the vortex, set back in the ring
        float c[3], r[3], u[3], n[3], o[3], a[3];
        toW(0, RP_CY, RP_Z - 0.36f, c);
        toW(0, 0, 0, o);
        toW(-1, 0, 0, a); for (int i = 0; i < 3; i++) r[i] = a[i] - o[i];   // the viewer's right
        toW(0, 1, 0, a);  for (int i = 0; i < 3; i++) u[i] = a[i] - o[i];
        toW(0, 0, -1, a); for (int i = 0; i < 3; i++) n[i] = a[i] - o[i];
        portals3dDrawVortex(c, r, u, n, RP_R, f, eye);
    }
    // the rune stones light up one after another, round and round
    const VoxMat* rm = voxMatGet(toolmat3dGlow(10, 9, 0));             // the rune tile: 4 x 2 letters
    for (int i = 0; i < 8; i++) {
        float a = i * TAU / 8, w = 0.5f + 0.5f * sinf(f * 0.045f - i * TAU / 8), b = 0.45f + 0.95f * w * w;
        float R = RP_R - 0.03f + 9 * VS * 0.98f, hx = 0.17f, hy = 0.135f, ca = cosf(a), sa = sinf(a), z = RP_Z - 8.3f * VS;
        float p[4][3], uv[4][2], c[4][3];
        static const float K[4][2] = { { 1, 1 }, { -1, 1 }, { -1, -1 }, { 1, -1 } };
        for (int j = 0; j < 4; j++) {
            float lx = K[j][0] * hx, ly = R + K[j][1] * hy;
            toW(lx * ca - ly * sa, RP_CY + lx * sa + ly * ca, z, p[j]);
            uv[j][0] = lightUV[0][0]; uv[j][1] = lightUV[0][1];
            if (rm) {
                uv[j][0] = rm->u0 + rm->du * ((i & 3) + (K[j][0] < 0 ? 0.97f : 0.03f)) * 0.25f;
                uv[j][1] = rm->v0 - rm->du * ((i >> 2) + (K[j][1] < 0 ? 0.97f : 0.03f)) * 0.5f;
            }
            c[j][0] = 1.15f * b; c[j][1] = 0.55f * b; c[j][2] = 1.3f * b;
        }
        meshQuadC(TEX_MISC, p, uv, c);
    }
    // light climbs the wing feathers from the ring outward, in a slow wingbeat
    for (int i = 0; i < nFeather; i++) {
        float t = fmodf(f * 0.007f + (i < 11 ? i * 0.035f : 0.1f + i * 0.04f), 1.0f) * 1.5f - 0.2f, half = 0.17f;
        if (t < -0.1f || t > 1.1f) continue;
        for (int s = 0; s < 2; s++) {
            float p[4][3], c[4][3], sg = s ? -1.0f : 1.0f, L = sqrtf(feather[i].dx * feather[i].dx + feather[i].dy * feather[i].dy), wx = feather[i].dy / L * 0.028f, wy = -feather[i].dx / L * 0.028f;
            float t0 = cl01(t - half), t1 = cl01(t + half * 0.4f);
            for (int j = 0; j < 4; j++) {
                float q = j < 2 ? t0 : t1, e = j == 0 || j == 3 ? 1.0f : -1.0f;
                toW(sg * (feather[i].ox + feather[i].dx * q + wx * e), feather[i].oy + feather[i].dy * q + wy * e, feather[i].oz + feather[i].len * q, p[j]);
                c[j][0] = j < 2 ? 0.95f : 1.3f; c[j][1] = j < 2 ? 0.55f : 1.15f; c[j][2] = j < 2 ? 0.55f : 1.1f;
            }
            quadL(p, c);
        }
    }
    // violet fire in the bowls
    static const float HOT[3] = { 1.3f, 1.05f, 1.35f }, COOL[3] = { 0.55f, 0.16f, 1.0f };
    flame(1.52f, 1.12f, 0.10f, 1.25f, f, HOT, COOL);
    flame(-1.52f, 1.12f, 0.10f, 1.25f, f + 31, HOT, COOL);
    // glowing motes that rise from the steps past the ring and burn out gold
    for (int i = 0; i < 10; i++) {
        float t = fmodf(f * 0.0055f + i * 0.1f, 1.0f), a = i * 2.4f + f * 0.006f, R = 1.1f + 0.9f * h01(i + 9);
        glowCubeM(sinf(a) * R, 0.8f + t * 4.6f, RP_Z - 0.55f - 0.25f * fabsf(cosf(a)), 0.042f * (1 - t) + 0.012f, 1.2f, lerpf(0.4f, 1.0f, t), lerpf(1.2f, 0.45f, t));
    }
}

bool portals3dBuild(int which, float x, float z, int dir, const C3State* s) {
    // off screen: skip the whole portal (up to 6.4 wide with the wings, 6 tall, plus its drifting embers)
    if (!meshBoxView(x - 3.5f, -0.2f, z - 3.5f, x + 3.5f, 6.5f, z + 3.5f)) return true;
    build();
    float eye[3], rx, rz;
    c3pCamera(eye, &rx, &rz);
    // from behind there's only stone to see
    static const float NX[4] = { 0, 1, 0, -1 }, NZ[4] = { 1, 0, -1, 0 };
    if ((eye[0] - x) * NX[dir & 3] + (eye[2] - z) * NZ[dir & 3] < -1.2f) return true;
    voxFrame(eye);
    lightFrame();
    stand(x, z, dir);
    if (which == 0) worldsLight(s->frame); else rebirthLight(s->frame, eye);
    return true;
}
