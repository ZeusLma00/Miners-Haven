// What grows and stands along the plaza's border (see plaza3d.h): three little voxel models a world, each used in
// about six places. A voxel is as big as a pixel of the floor. All of it is baked into mesh3d's static town layer
// (only drawn close by, and not at all at Low detail), and low enough to walk over, so nobody bumps into it.
#include "plaza3d.h"
#include "c3parts.h"
#include "vox3d.h"
#include "deco3d.h"
#include "tex3d.h"
#include <math.h>
#include <string.h>

#define VX   (3.0f / 64.0f)       // a voxel, in world units
#define GR   16                   // the grid: 16 x 16, 14 high
#define GH   14
#define KINDS 3
#define MAXQ 300                  // quads a world's three models may have (the most now: 278, Fungal)

static VoxQuad quads[MAXQ];
static VoxMesh mesh = { quads, 0, MAXQ };
static int first[KINDS + 1];
static VoxCol inks[24];
static int nInk, bakedWorld;

static int ink(int rgb) { if (nInk < 23) nInk++; inks[nInk] = (VoxCol){ (unsigned char)(rgb >> 16), (unsigned char)(rgb >> 8), (unsigned char)rgb, 0 }; return nInk; }
static int lit(int rgb) { int i = ink(rgb); inks[i].glow = 1; return i; }                     // shines by itself
static int tone(const uint8_t c[3], float k) {                                               // the world's ground, lighter or darker
    int v[3]; for (int i = 0; i < 3; i++) { v[i] = (int)(c[i] * k); if (v[i] > 255) v[i] = 255; }
    return ink(v[0] << 16 | v[1] << 8 | v[2]);
}
static void bx(int x, int y, int z, int w, int h, int d, int c) { voxBox(x, y, z, x + w, y + h, z + d, c); }
// Two boxes across each other and a lid: round enough at this size, and few faces. x, z = its middle
static void lump(int x, int y, int z, int r, int h, int c, int top) {
    bx(x - r, y, z - r + 1, 2 * r, h, 2 * r - 2, c); bx(x - r + 1, y, z - r, 2 * r - 2, h, 2 * r, c);
    bx(x - r + 1, y + h, z - r + 1, 2 * r - 2, 1, 2 * r - 2, top);
}
static void begin(int k) { first[k] = mesh.n; voxBegin(GR, GH, GR); }
static void end(void) { if (mesh.n < MAXQ) voxMesh(&mesh, -GR / 2 * VX, 0, -GR / 2 * VX, VX); }

static void blades(const signed char (*b)[3], int n, int c0, int c1) {       // grass: x, z, how high
    for (int i = 0; i < n; i++) bx(b[i][0], 0, b[i][1], 1, b[i][2], 1, i & 1 ? c1 : c0);
}
static void bloom(int x, int z, int h, int stem, int petal, int heart) { bx(x, 0, z, 1, h, 1, stem); bx(x - 1, h, z - 1, 3, 1, 3, petal); voxSet(x, h + 1, z, heart); }
static void tulip(int x, int z, int h, int stem, int c) { bx(x, 0, z, 1, h, 1, stem); bx(x - 1, h, z - 1, 3, 3, 3, c); voxSet(x, h + 2, z - 1, 0); voxSet(x, h + 2, z + 1, 0); }
static void haven(const uint8_t* g, const uint8_t* gl) {
    int dark = tone(g, 0.80f), mid = tone(g, 1.0f), light = tone(gl, 1.08f), white = ink(0xfff6ea), gold = ink(0xf6c03c), blue = ink(0x5f86e6), red = ink(0xe0483e), pale = ink(0xe6d2aa), sand = ink(0xbd9868), slate = ink(0x64708e);
    static const signed char T[][3] = { { 6, 8, 5 }, { 9, 6, 4 }, { 8, 10, 3 }, { 5, 4, 3 } }, L[][3] = { { 5, 9, 4 }, { 10, 6, 3 }, { 8, 11, 3 } };
    begin(0); blades(T, 4, mid, light); bloom(4, 7, 6, dark, white, gold); bloom(10, 10, 7, dark, white, gold); bloom(10, 4, 4, dark, blue, white); end();        // daisies
    begin(1); lump(6, 0, 7, 4, 4, sand, pale); bx(9, 0, 9, 5, 3, 4, slate); bx(4, 5, 5, 3, 1, 3, mid); bx(2, 0, 11, 4, 1, 2, dark); bloom(11, 6, 5, dark, red, gold); end();     // stones left over from the paving
    begin(2); blades(L, 3, mid, light); tulip(4, 6, 6, dark, red); tulip(8, 4, 8, dark, gold); tulip(11, 9, 7, dark, blue); end();
}
static void crimson(void) {
    int rock = ink(0x54464f), top = ink(0x74646c), dark = ink(0x2a2026), bone = ink(0xe4d6b4), bone2 = ink(0xb8a684), lava = lit(0xff8a28), hot = lit(0xffd862), iron = ink(0x5c5664);
    begin(0); bx(5, 0, 5, 6, 1, 6, lava); lump(4, 0, 7, 2, 5, rock, top); lump(8, 0, 4, 2, 9, rock, top); lump(12, 0, 8, 2, 6, rock, top); lump(8, 0, 12, 2, 3, rock, top); end();       // broken basalt columns, hot between them
    begin(1); lump(8, 0, 8, 4, 2, iron, dark); bx(6, 3, 6, 4, 3, 4, bone2); bx(7, 6, 6, 3, 3, 3, bone); bx(8, 9, 7, 2, 2, 2, bone); bx(9, 11, 7, 1, 2, 1, bone); end();              // a dragon's tooth in iron
    begin(2); lump(8, 0, 8, 5, 1, dark, dark); lump(8, 1, 8, 5, 1, lava, lava); lump(8, 2, 8, 5, 2, rock, dark); bx(7, 4, 4, 1, 1, 8, hot); bx(8, 4, 7, 4, 1, 1, hot); bx(1, 0, 11, 3, 2, 3, rock); end();    // a clod of lava with a crust
}
static void frost(void) {
    int snow = ink(0xf6faff), shade = ink(0xc4d8ee), ice = ink(0x86c4ea), deep = ink(0x4a8cc8), tip = lit(0xd4f6ff), stone = ink(0x7f90ae), pine = ink(0x2f6a50), berry = ink(0xd83a40), flame = lit(0xffc65a);
    static const signed char S[][4] = { { 7, 6, 9, 3 }, { 4, 9, 5, 2 }, { 11, 9, 6, 2 }, { 11, 4, 4, 2 } }, B[][3] = { { 5, 0, 5 }, { 11, 0, 5 }, { 5, 0, 11 }, { 11, 0, 11 } };
    begin(0);                                                               // ice growing out of the snow
    lump(8, 0, 8, 6, 1, shade, snow);
    for (int i = 0; i < 4; i++) { int x = S[i][0], z = S[i][1], h = S[i][2], w = S[i][3]; bx(x, 1, z, w, h, w, i & 1 ? deep : ice); bx(x, h + 1, z, w - 1, 2, w - 1, tip); }
    end();
    begin(1);                                                               // a snow lantern: snowballs piled up round a candle
    for (int i = 0; i < 4; i++) bx(B[i][0] - 2, 0, B[i][2] - 2, 4, 4, 4, shade);
    bx(6, 0, 6, 4, 7, 4, flame); bx(4, 4, 4, 3, 3, 3, snow); bx(9, 4, 9, 3, 3, 3, snow); bx(4, 4, 9, 3, 3, 3, snow); bx(9, 4, 4, 3, 3, 3, snow); bx(6, 7, 6, 4, 3, 4, snow); end();
    begin(2); lump(7, 0, 8, 4, 3, stone, snow); bx(10, 0, 9, 4, 2, 4, stone); bx(10, 2, 9, 4, 1, 4, snow); bx(4, 4, 8, 6, 1, 1, pine); bx(6, 4, 6, 1, 1, 5, pine); bx(7, 4, 7, 1, 2, 1, berry); bx(5, 4, 9, 1, 2, 1, berry); end();      // a stone in the snow, pine and berries on it
}
static void cap(int x, int z, int h, int r, int stem, int c, int under, int spot) {       // a mushroom: r = how far its cap reaches
    bx(x - 1, 0, z - 1, 2, h, 2, stem);
    lump(x, h, z, r, 2, c, c); bx(x - r + 1, h, z - r + 1, 2 * r - 2, 1, 2 * r - 2, under);
    bx(x - r + 1, h + 2, z - 1, 2, 1, 2, spot); voxSet(x + r - 2, h + 2, z + r - 2, spot); bx(x - 1, h + 1, z + r - 1, 2, 1, 1, spot); bx(x + r - 1, h + 1, z - 1, 1, 1, 2, spot);
}
static void fungal(const uint8_t* g, const uint8_t* gl) {
    int moss = tone(g, 0.85f), moss2 = tone(gl, 1.05f), stem = ink(0xefe4d2), under = ink(0xc8a890), red = ink(0xd8323c), white = ink(0xfff4ec), blue = ink(0x2c8fae), violet = ink(0x7a4cc0), orange = ink(0xe88a2c), glow = lit(0x7cffd8), puff = ink(0xd8c8e4), puff2 = ink(0xb09cc8);
    begin(0); cap(6, 6, 7, 5, stem, red, under, white); cap(12, 12, 3, 3, stem, orange, under, white); end();
    begin(1); cap(9, 7, 6, 4, stem, blue, glow, glow); cap(4, 12, 3, 3, stem, violet, glow, glow); end();
    begin(2); lump(6, 0, 7, 4, 5, puff2, puff); lump(12, 0, 11, 3, 3, puff2, puff); bx(5, 5, 6, 2, 1, 2, glow); bx(12, 0, 4, 1, 8, 1, moss2); bx(9, 8, 4, 4, 1, 1, moss2); bx(9, 6, 4, 1, 2, 1, moss); end();      // puffballs and a fern's curl
}
static void celestial(void) {
    int marble = ink(0xe6e2f4), lilac = ink(0xc6bce6), navy = ink(0x26266c), gold = ink(0xf2c662), gold2 = ink(0xb8863c), star = lit(0xfff6d4), pink = ink(0xe49ae0), sky = ink(0x86c8f0), tipP = lit(0xffd0f6), tipS = lit(0xd0f6ff), mint = ink(0x7ce0c0);
    static const signed char S[][4] = { { 6, 6, 8, 3 }, { 10, 8, 5, 2 }, { 4, 10, 4, 2 }, { 10, 4, 4, 2 } };
    begin(0); bx(4, 0, 4, 8, 2, 8, lilac); bx(5, 2, 5, 6, 1, 6, gold2); bx(6, 3, 6, 4, 4, 4, marble); bx(5, 7, 5, 6, 1, 6, gold); bx(7, 8, 7, 2, 5, 2, star); bx(5, 10, 7, 6, 1, 2, star); end();      // a bollard with a star on top
    begin(1);                                                               // moon crystals
    lump(8, 0, 8, 6, 1, navy, navy);
    for (int i = 0; i < 4; i++) { int x = S[i][0], z = S[i][1], h = S[i][2], w = S[i][3]; bx(x, 1, z, w, h, w, i & 1 ? sky : pink); bx(x, h + 1, z, w - 1, 2, w - 1, i & 1 ? tipS : tipP); }
    end();
    begin(2); bx(5, 0, 5, 6, 1, 6, gold2); bx(7, 1, 7, 2, 3, 2, gold); lump(8, 4, 8, 3, 1, navy, navy); lump(8, 5, 8, 4, 4, navy, navy); lump(8, 9, 8, 3, 1, mint, mint); bx(3, 7, 3, 10, 1, 1, gold); bx(3, 7, 12, 10, 1, 1, gold); bx(3, 7, 4, 1, 1, 8, gold); bx(12, 7, 4, 1, 1, 8, gold); end();     // a little planet with its ring
}
void plaza3dRimBake(int world, const uint8_t grass[3], const uint8_t grassLit[3]) {
    mesh.n = nInk = 0; bakedWorld = world;
    switch (world) {
    case 1:  crimson(); break;
    case 2:  frost(); break;
    case 3:  fungal(grass, grassLit); break;
    case 4:  celestial(); break;
    default: haven(grass, grassLit); break;
    }
    first[KINDS] = mesh.n;
}

// Between the ways out (plaza3d.c), just outside the border; left out where a decoration or a lamp stands
static const short SPOT[][3] = {                             // x and z in tenths of a unit from the plaza's middle, which model
    { -94, -126, 0 }, { -94, -81, 1 }, { -94, -43, 2 }, { -94, -31, 0 }, { -94, 26, 2 }, { -94, 57, 0 }, { -94, 102, 1 }, { -94, 117, 2 },
    {  94, -126, 2 }, {  94, -79, 0 }, {  94, 9, 1 }, {  94, 24, 2 }, {  94, 39, 0 }, {  94, 55, 1 }, {  94, 96, 2 },
    { -54, -154, 1 }, { -34, -154, 2 }, { 34, -154, 0 }, { 54, -154, 1 },
};
void plaza3dRimBuild(void) {
    if (c3Detail == C3_DETAIL_LOW) return;
    static const float N[6][3] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 1, 0 }, { 0, -1, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };
    float u0, v0, u1, v1, uv[4][2];
    tex3dMiscUV(MT_WHITE, &u0, &v0, &u1, &v1);
    for (int i = 0; i < 4; i++) { uv[i][0] = (u0 + u1) * 0.5f; uv[i][1] = (v0 + v1) * 0.5f; }
    meshStaticLod(MESH_ST_NEAR);
    for (int i = 0; i < (int)(sizeof SPOT / sizeof SPOT[0]); i++) {
        const float x = SPOT[i][0] * 0.1f, z = 18.0f + SPOT[i][1] * 0.1f;
        if (deco3dSolid(bakedWorld, x, z)) continue;
        float L[3];
        c3pLight(x, 0.3f, z, 1.0f, L);
        const int turn = (i * 7 + i / 3) & 3, c = turn == 0 ? 1 : turn == 2 ? -1 : 0, k = turn == 1 ? 1 : turn == 3 ? -1 : 0;      // a quarter turn at a time
        for (int q = first[SPOT[i][2]]; q < first[SPOT[i][2] + 1]; q++) {
            const VoxQuad* Q = &mesh.q[q];
            if (Q->dir == 3) continue;                       // its underside
            const VoxCol* ic = &inks[Q->col];
            const float n[3] = { N[Q->dir][0] * c + N[Q->dir][2] * k, N[Q->dir][1], N[Q->dir][2] * c - N[Q->dir][0] * k };
            const float shade = ic->glow ? 1.1f : 0.78f + 0.24f * n[1] - 0.09f * n[0] + 0.04f * n[2];
            float p[4][3], col[4][3];
            voxCorners(Q, p);
            for (int j = 0; j < 4; j++) {
                const float a = p[j][0], b = p[j][2];
                p[j][0] = x + a * c + b * k; p[j][1] += 0.012f; p[j][2] = z + b * c - a * k;
                const float rgb[3] = { ic->r / 255.0f, ic->g / 255.0f, ic->b / 255.0f };
                for (int e = 0; e < 3; e++) col[j][e] = rgb[e] * shade * (ic->glow ? 1.0f : L[e]);
            }
            meshQuadOut(TEX_MISC, p, uv, col, n);
        }
    }
    meshStaticLod(MESH_ST_ALL);
}
