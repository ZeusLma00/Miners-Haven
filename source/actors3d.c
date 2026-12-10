// The miner, the co-op partner and the pets as 3D voxel models. See actors3d.h.
//
// Every model is built from the 2D art's own palettes (scenery.c CHARS,
// HATS, OUTFITS, PICKSKINS and the PET_* sprites; the colors are copied here,
// keep them in step if the 2D art changes). 1 voxel = 1 pixel of the 2D art
// = 1/14 of a block, so the 3D miner is the same 21 px tall as the sprite.
// Model space: x = the model's right, y = up, -z = the way it faces.
#include "actors3d.h"
#include "vox3d.h"
#include "mesh3d.h"
#include "c3parts.h"
#include "cart3d.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>

#ifndef M_PI
#define M_PI 3.14159265358979f
#endif
#define PX (1.0f / 14.0f)

static float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static float smooth01(float t) { t = clampf(t, 0, 1); return t * t * (3 - 2 * t); }
static float lerpf(float a, float b, float t) { return a + (b - a) * t; }
static unsigned hsh(unsigned n) { n ^= n >> 16; n *= 0x7feb352du; n ^= n >> 15; n *= 0x846ca68bu; n ^= n >> 16; return n; }
static float wrapA(float a) { while (a > M_PI) a -= 2 * M_PI; while (a < -M_PI) a += 2 * M_PI; return a; }
static float approachA(float a, float b, float k) { return wrapA(a + wrapA(b - a) * k); }

// ===================================================================
//  Part builder: voxels written in model pixels, meshed relative to a pivot
// ===================================================================
typedef struct { int q0, q1; float pv[3]; } Part;
static int PX0, PY0, PZ0;
static void partBegin(int x0, int y0, int z0, int x1, int y1, int z1) { PX0 = x0; PY0 = y0; PZ0 = z0; voxBegin(x1 - x0, y1 - y0, z1 - z0); }
static void B(int x0, int y0, int z0, int x1, int y1, int z1, int c) { voxBox(x0 - PX0, y0 - PY0, z0 - PZ0, x1 - PX0, y1 - PY0, z1 - PZ0, c); }
static void V(int x, int y, int z, int c) { voxSet(x - PX0, y - PY0, z - PZ0, c); }
static int  Gt(int x, int y, int z) { return voxGet(x - PX0, y - PY0, z - PZ0); }
static void Ell(float cx, float cy, float cz, float rx, float ry, float rz, int c) {
    for (int y = (int)floorf(cy - ry); y <= (int)ceilf(cy + ry); y++)
        for (int z = (int)floorf(cz - rz); z <= (int)ceilf(cz + rz); z++)
            for (int x = (int)floorf(cx - rx); x <= (int)ceilf(cx + rx); x++) {
                float dx = (x + 0.5f - cx) / rx, dy = (y + 0.5f - cy) / ry, dz = (z + 0.5f - cz) / rz;
                if (dx * dx + dy * dy + dz * dz <= 1.0f) V(x, y, z, c);
            }
}
// recolor solid voxels inside a box
static void Rc(int x0, int y0, int z0, int x1, int y1, int z1, int c) {
    for (int y = y0; y < y1; y++) for (int z = z0; z < z1; z++) for (int x = x0; x < x1; x++) if (Gt(x, y, z)) V(x, y, z, c);
}
static void partEnd(VoxMesh* m, Part* p, float px, float py, float pz, float sx) {
    p->q0 = m->n;
    voxMesh(m, PX0 - px + sx, PY0 - py, PZ0 - pz, 1.0f);
    p->q1 = m->n;
    p->pv[0] = px; p->pv[1] = py; p->pv[2] = pz;
}
static void drawPart(const VoxMesh* m, const Part* p, const VoxXf* xf, const VoxCol* pal, const float L[3]) {
    voxDraw(m, p->q0, p->q1, xf, pal, L);
}
// child transform: parent * T(pivot) * extra rotations (applied by the caller after)
static void atPivot(VoxXf* out, const VoxXf* parent, const Part* p) { *out = *parent; voxXfTrans(out, p->pv[0], p->pv[1], p->pv[2]); }

// ===================================================================
//  The miner's palettes (copied from scenery.c)
// ===================================================================
#define N_CHARS 7
#define N_HATS 11
#define N_OUTFITS 10
#define N_PICKS 9
enum { CH_MAX, CH_RUBY, CH_BROKK, CH_YUKI, CH_SPORE, CH_BOLT, CH_NOVA };
typedef unsigned char C3[3];
typedef struct { C3 hair, hair2, skin, eye, x1, x2; bool eyeGlow, x1Glow; } CharCol;
static const CharCol CHAR3[N_CHARS] = {
    { { 120, 72, 36 },  { 90, 52, 26 },   { 240, 190, 150 }, { 40, 30, 30 },   { 0, 0, 0 },       { 0, 0, 0 },     false, false },  // Max
    { { 215, 80, 40 },  { 170, 55, 30 },  { 245, 200, 165 }, { 40, 30, 30 },   { 205, 130, 95 },  { 0, 0, 0 },     false, false },  // Ruby
    { { 190, 100, 40 }, { 150, 75, 30 },  { 235, 180, 140 }, { 40, 30, 30 },   { 215, 120, 45 },  { 170, 90, 35 }, false, false },  // Brokk
    { { 240, 245, 250 }, { 200, 210, 225 }, { 150, 190, 230 }, { 30, 40, 70 }, { 60, 70, 110 },   { 0, 0, 0 },     false, false },  // Yuki
    { { 210, 55, 55 },  { 160, 40, 45 },  { 240, 225, 190 }, { 50, 35, 30 },   { 250, 245, 235 }, { 0, 0, 0 },     false, false },  // Spore
    { { 175, 180, 195 }, { 120, 125, 140 }, { 175, 180, 195 }, { 90, 235, 255 }, { 255, 70, 60 }, { 0, 0, 0 },     true,  true },   // Bolt
    { { 46, 36, 100 },  { 34, 26, 76 },   { 110, 90, 190 },  { 255, 230, 120 }, { 255, 240, 170 }, { 0, 0, 0 },    true,  true },   // Nova
};
static const unsigned char OUTFIT3[N_OUTFITS][5][3] = {      // shirt, shirt shade, overalls, overalls shade, boots
    { { 70, 120, 200 }, { 50, 90, 160 },  { 150, 95, 55 },  { 110, 70, 40 },  { 60, 45, 40 } },
    { { 70, 140, 70 },  { 50, 105, 50 },  { 160, 140, 95 }, { 125, 108, 70 }, { 80, 60, 40 } },
    { { 235, 205, 60 }, { 200, 165, 40 }, { 70, 115, 85 },  { 50, 88, 64 },   { 45, 70, 55 } },
    { { 150, 235, 245 }, { 100, 200, 220 }, { 230, 250, 255 }, { 180, 215, 230 }, { 90, 160, 190 } },
    { { 55, 55, 66 },   { 38, 38, 46 },   { 32, 32, 40 },   { 22, 22, 28 },   { 170, 35, 45 } },
    { { 205, 45, 40 },  { 150, 28, 30 },  { 80, 32, 30 },   { 56, 22, 20 },   { 235, 185, 60 } },
    { { 255, 140, 40 }, { 215, 100, 25 }, { 240, 240, 245 }, { 190, 190, 200 }, { 40, 40, 50 } },
    { { 250, 212, 70 }, { 210, 165, 40 }, { 240, 196, 60 }, { 190, 150, 40 }, { 140, 100, 30 } },
    { { 125, 55, 175 }, { 92, 38, 135 },  { 232, 192, 64 }, { 182, 142, 42 }, { 92, 38, 135 } },
    { { 42, 42, 115 },  { 30, 30, 84 },   { 64, 44, 136 },  { 46, 32, 104 },  { 245, 225, 125 } },
};
typedef struct { C3 c[4]; unsigned char glow; } HatCol;      // glow: bit per color
static const HatCol HAT3[N_HATS] = {
    { { { 240, 200, 60 }, { 190, 150, 40 }, { 255, 250, 200 }, { 90, 80, 60 } }, 4 },     // Miner Helmet
    { { { 0, 0, 0 } }, 0 },                                                               // No Hat
    { { { 160, 105, 52 }, { 120, 76, 36 }, { 64, 42, 30 } }, 0 },                         // Cowboy
    { { { 205, 55, 65 }, { 160, 38, 50 }, { 245, 245, 245 } }, 0 },                       // Beanie
    { { { 170, 176, 192 }, { 238, 228, 200 }, { 220, 178, 60 }, { 235, 240, 250 } }, 0 }, // Viking
    { { { 72, 62, 172 }, { 52, 42, 132 }, { 255, 230, 110 } }, 4 },                       // Wizard
    { { { 235, 130, 45 }, { 255, 190, 190 } }, 0 },                                       // Fox Ears
    { { { 38, 38, 48 }, { 26, 26, 34 }, { 185, 32, 44 } }, 0 },                           // Top Hat
    { { { 245, 200, 60 }, { 80, 230, 120 }, { 255, 70, 80 }, { 90, 170, 255 } }, 14 },    // Crown
    { { { 255, 240, 150 } }, 1 },                                                         // Halo
    { { { 34, 30, 44 }, { 245, 200, 60 }, { 170, 240, 255 } }, 4 },                       // Drip Cap
};
typedef struct { C3 h, hs, m, ms, g; bool glow; } PickCol;
static const PickCol PICK3C[N_PICKS] = {
    { { 150, 100, 56 }, { 110, 70, 40 },  { 190, 196, 210 }, { 130, 135, 150 }, { 240, 245, 255 }, false },
    { { 120, 72, 40 },  { 90, 52, 30 },   { 250, 210, 70 },  { 200, 150, 40 },  { 255, 250, 200 }, false },
    { { 245, 245, 245 }, { 220, 50, 55 }, { 230, 45, 55 },   { 250, 250, 250 }, { 255, 210, 210 }, false },
    { { 110, 90, 140 }, { 80, 64, 104 },  { 120, 235, 255 }, { 70, 170, 230 },  { 230, 255, 255 }, true },
    { { 230, 140, 40 }, { 170, 70, 30 },  { 255, 170, 40 },  { 255, 90, 30 },   { 255, 245, 160 }, true },
    { { 228, 220, 200 }, { 188, 178, 158 }, { 242, 236, 220 }, { 196, 188, 168 }, { 255, 255, 255 }, false },
    { { 70, 60, 90 },   { 50, 42, 66 },   { 215, 160, 255 }, { 160, 100, 230 }, { 255, 255, 255 }, true },
    { { 56, 56, 120 },  { 38, 38, 90 },   { 255, 225, 120 }, { 230, 180, 70 },  { 255, 255, 230 }, true },
    { { 240, 240, 250 }, { 190, 190, 205 }, { 255, 0, 0 },   { 0, 0, 255 },     { 255, 255, 255 }, true },
};
#define PICK_PRISM (N_PICKS - 1)

enum { K_NONE, K_SKIN, K_SKIN2, K_MOUTH, K_HAIR, K_HAIR2, K_EYE, K_X1, K_X2,
       K_SHIRT, K_SHIRT2, K_OVER, K_OVER2, K_BOOT, K_BOOT2, K_HAND,
       K_HAT1, K_HAT2, K_HAT3, K_HAT4, K_PH, K_PH2, K_PM, K_PM2, K_PG, NUM_K };

// ===================================================================
//  Miner model
// ===================================================================
enum { MP_TORSO, MP_HEAD, MP_HAT, MP_ARM_L, MP_ARM_R, MP_PICK, MP_LEG_L, MP_LEG_R, NUM_MP };
#define MINER_QUADS 1100
typedef struct {
    int look[4];
    bool used;
    unsigned stamp;
    VoxQuad quads[MINER_QUADS];
    VoxMesh mesh;
    Part part[NUM_MP];
    VoxCol pal[NUM_K];
} MinerModel;
#define MINER_CACHE 6
static MinerModel minerCache[MINER_CACHE];
static unsigned cacheClock;

static void setCol(VoxCol* c, const unsigned char rgb[3], bool glow) { c->r = rgb[0]; c->g = rgb[1]; c->b = rgb[2]; c->glow = glow; }
static void scaleCol(VoxCol* c, const unsigned char rgb[3], int pct) {
    c->r = (unsigned char)(rgb[0] * pct / 100); c->g = (unsigned char)(rgb[1] * pct / 100); c->b = (unsigned char)(rgb[2] * pct / 100); c->glow = 0;
}

// Head: an 8x8x8 cube; hx 0..7 (x -4..4), hy 0..7 (y 13..21), hz 0 = the face
static int headCol(int ch, int hx, int hy, int hz) {
    int r = 7 - hy;
    bool front = hz == 0, back = hz == 7, side = hx == 0 || hx == 7, top = hy == 7;
    unsigned h = hsh((unsigned)(hx * 73 + hy * 151 + hz * 37 + ch * 997));
    if (ch == CH_YUKI) {
        if (front && r >= 2 && r <= 6 && hx >= 1 && hx <= 6) {
            if ((r == 3 || r == 4) && (hx == 2 || hx == 5)) return K_EYE;
            if (r == 6 && (hx == 3 || hx == 4)) return K_X1;
            return K_SKIN;
        }
        return h % 5 == 0 ? K_HAIR2 : K_HAIR;
    }
    if (ch == CH_SPORE) {
        if (r <= 2) return h % 5 == 0 ? K_X1 : K_HAIR;
        if (front) {
            if ((r == 4 || r == 5) && (hx == 2 || hx == 5)) return K_EYE;
            if (r == 6 && (hx == 3 || hx == 4)) return K_MOUTH;
        }
        return K_SKIN;
    }
    if (ch == CH_BOLT) {
        int edges = (hx == 0 || hx == 7) + (hy == 0 || hy == 7) + (hz == 0 || hz == 7);
        if (front) {
            if ((r == 3 || r == 4) && hx >= 1 && hx <= 6) return K_EYE;
            if (r == 6 && hx >= 2 && hx <= 5) return (hx & 1) ? K_HAIR2 : K_SKIN;
        }
        if (side && r == 4 && (hz == 3 || hz == 4)) return K_HAIR2;
        return edges >= 2 ? K_HAIR2 : K_SKIN;
    }
    // people: Max, Ruby, Brokk, Nova
    int hair = (ch == CH_NOVA && h % 6 == 0) ? K_X1 : ((hx * 3 + hz * 5 + hy) % 7 == 0 ? K_HAIR2 : K_HAIR);
    int backRows = ch == CH_RUBY ? 6 : 5;
    if (top || r <= 1) return hair;
    if (front) {
        if (r == 2) return (hx <= 1 || hx >= 6) ? hair : (hx == 5 ? K_HAIR2 : K_SKIN);
        if (ch == CH_BROKK) {
            if (r == 3 && (hx == 1 || hx == 2 || hx == 5 || hx == 6)) return K_HAIR2;
            if (r == 4 && (hx == 2 || hx == 5)) return K_EYE;
            if (r == 5) return (hx >= 1 && hx <= 6) ? K_X1 : K_SKIN;
            if (r >= 6) return (hx == 2 || hx == 5) ? K_X2 : K_X1;
            return K_SKIN;
        }
        if ((r == 4 || r == 5) && (hx == 2 || hx == 5)) return K_EYE;
        if (ch == CH_RUBY && r == 6 && (hx == 1 || hx == 6)) return K_X1;
        if (r == 6 && (hx == 3 || hx == 4)) return K_MOUTH;
        return K_SKIN;
    }
    if (back) return r <= backRows ? hair : K_SKIN2;
    if (side) {
        if (r <= 2) return hair;
        if (hz >= 4 && r <= backRows) return hair;
        if (ch == CH_BROKK && r >= 5 && hz <= 3) return K_X1;
        if (hz == 3 && r == 4) return K_SKIN2;
        return K_SKIN;
    }
    return K_SKIN;
}

static void hatDome(int y0, int y1, int rad, int col) {           // rounded square layers, x/z -rad..rad
    for (int y = y0; y < y1; y++)
        for (int z = -rad; z < rad; z++)
            for (int x = -rad; x < rad; x++)
                if (!((x == -rad || x == rad - 1) && (z == -rad || z == rad - 1))) V(x, y, z, col);
}
static void hatDisc(int y, float rad, int col) {
    for (int z = -8; z < 8; z++)
        for (int x = -8; x < 8; x++)
            if ((x + 0.5f) * (x + 0.5f) + (z + 0.5f) * (z + 0.5f) <= rad * rad) V(x, y, z, col);
}
static void hatRing(int y, float r0, float r1, int col) {
    for (int z = -8; z < 8; z++)
        for (int x = -8; x < 8; x++) {
            float d = (x + 0.5f) * (x + 0.5f) + (z + 0.5f) * (z + 0.5f);
            if (d >= r0 * r0 && d <= r1 * r1) V(x, y, z, col);
        }
}

static void buildHat(int hat) {
    switch (hat) {
    case 0:   // Miner Helmet
        hatDome(19, 22, 5, K_HAT1); hatDome(22, 23, 4, K_HAT1); B(-2, 23, -2, 2, 24, 2, K_HAT1);
        B(-5, 19, -6, 5, 20, 5, K_HAT2);
        B(-2, 20, -6, 2, 23, -5, K_HAT4); B(-1, 21, -7, 1, 23, -6, K_HAT3);
        break;
    case 2:   // Cowboy
        hatDisc(19, 7.2f, K_HAT1); hatRing(19, 6.2f, 7.2f, K_HAT2);
        for (int z = -3; z < 3; z++) { V(-7, 20, z, K_HAT2); V(6, 20, z, K_HAT2); }
        hatDome(20, 25, 4, K_HAT1); hatDome(20, 21, 4, K_HAT3);
        B(-1, 24, -3, 1, 25, 3, 0);
        break;
    case 3:   // Beanie
        hatDome(19, 23, 5, K_HAT1); hatDome(23, 24, 4, K_HAT1);
        for (int y = 20; y < 24; y++) for (int z = -5; z < 5; z++) for (int x = -5; x < 5; x++)
            if (Gt(x, y, z) && ((x + 5) % 3 == 0 || (z + 5) % 3 == 0) && (x == -5 || x == 4 || z == -5 || z == 4)) V(x, y, z, K_HAT2);
        hatDome(19, 20, 5, K_HAT3); B(-1, 24, -1, 1, 26, 1, K_HAT3);
        break;
    case 4:   // Viking
        hatDome(20, 23, 5, K_HAT1); hatDome(23, 24, 4, K_HAT1);
        V(-3, 23, -3, K_HAT4); V(-4, 22, -4, K_HAT4); V(-2, 23, -4, K_HAT4);
        hatDome(19, 20, 5, K_HAT3); B(-1, 16, -6, 1, 19, -5, K_HAT3);
        B(5, 21, -1, 7, 23, 1, K_HAT2); B(6, 23, -1, 8, 25, 1, K_HAT2); B(7, 25, -1, 8, 27, 0, K_HAT2);
        B(-7, 21, -1, -5, 23, 1, K_HAT2); B(-8, 23, -1, -6, 25, 1, K_HAT2); B(-8, 25, -1, -7, 27, 0, K_HAT2);
        break;
    case 5:   // Wizard
        hatDisc(19, 6.6f, K_HAT2);
        hatDome(20, 22, 4, K_HAT1); hatDome(22, 24, 3, K_HAT1);
        B(-2, 24, -1, 2, 26, 3, K_HAT1); B(-1, 26, 1, 1, 28, 3, K_HAT1);
        B(0, 22, -4, 1, 23, -3, K_HAT3);
        break;
    case 6:   // Fox Ears
        B(-4, 21, -1, -1, 22, 1, K_HAT1); B(-4, 22, -1, -2, 23, 1, K_HAT1); B(-4, 23, -1, -3, 24, 1, K_HAT1); V(-3, 21, -1, K_HAT2);
        B(1, 21, -1, 4, 22, 1, K_HAT1); B(2, 22, -1, 4, 23, 1, K_HAT1); B(3, 23, -1, 4, 24, 1, K_HAT1); V(2, 21, -1, K_HAT2);
        break;
    case 7:   // Top Hat
        hatDisc(19, 6.6f, K_HAT2); hatDome(20, 28, 4, K_HAT1); hatDome(20, 21, 4, K_HAT3);
        break;
    case 8:   // Crown
        for (int y = 20; y < 22; y++) for (int z = -5; z < 5; z++) for (int x = -5; x < 5; x++)
            if (x == -5 || x == 4 || z == -5 || z == 4) V(x, y, z, K_HAT1);
        for (int z = -5; z < 5; z++) for (int x = -5; x < 5; x++)
            if ((x == -5 || x == 4 || z == -5 || z == 4) && ((x + z) & 1) == 0) {
                V(x, 22, z, K_HAT1);
                if ((x == -5 || x == 4) && (z == -5 || z == 4)) V(x, 23, z, K_HAT1);
            }
        V(-3, 21, -5, K_HAT2); V(-1, 21, -5, K_HAT3); V(0, 21, -5, K_HAT3); V(2, 21, -5, K_HAT4);
        break;
    case 9:   // Halo
        hatRing(24, 3.0f, 5.0f, K_HAT1);
        break;
    case 10:  // Drip Cap
        hatDome(19, 23, 5, K_HAT1); hatDome(23, 24, 4, K_HAT1);
        B(-4, 19, -9, 4, 20, -5, K_HAT2); B(1, 21, -6, 3, 22, -5, K_HAT3);
        break;
    default: break;
    }
}

static void buildMiner(MinerModel* M, const int look[4]) {
    int ch = look[0] < 0 || look[0] >= N_CHARS ? 0 : look[0];
    int hat = look[1] < 0 || look[1] >= N_HATS ? 0 : look[1];
    int out = look[2] < 0 || look[2] >= N_OUTFITS ? 0 : look[2];
    int pk = look[3] >= N_PICKS ? 0 : look[3];
    memcpy(M->look, look, sizeof M->look);
    M->mesh.q = M->quads; M->mesh.n = 0; M->mesh.cap = MINER_QUADS;
    // palette
    const CharCol* cc = &CHAR3[ch];
    memset(M->pal, 0, sizeof M->pal);
    setCol(&M->pal[K_SKIN], cc->skin, false);
    scaleCol(&M->pal[K_SKIN2], cc->skin, 84);
    scaleCol(&M->pal[K_MOUTH], cc->skin, 62);
    setCol(&M->pal[K_HAIR], cc->hair, false);
    setCol(&M->pal[K_HAIR2], cc->hair2, false);
    setCol(&M->pal[K_EYE], cc->eye, cc->eyeGlow);
    setCol(&M->pal[K_X1], cc->x1, cc->x1Glow);
    setCol(&M->pal[K_X2], cc->x2, false);
    setCol(&M->pal[K_SHIRT], OUTFIT3[out][0], false);
    setCol(&M->pal[K_SHIRT2], OUTFIT3[out][1], false);
    setCol(&M->pal[K_OVER], OUTFIT3[out][2], false);
    setCol(&M->pal[K_OVER2], OUTFIT3[out][3], false);
    setCol(&M->pal[K_BOOT], OUTFIT3[out][4], false);
    scaleCol(&M->pal[K_BOOT2], OUTFIT3[out][4], 70);
    setCol(&M->pal[K_HAND], (ch == CH_YUKI || ch == CH_BOLT) ? cc->hair2 : cc->skin, false);
    for (int i = 0; i < 4; i++) setCol(&M->pal[K_HAT1 + i], HAT3[hat].c[i], (HAT3[hat].glow >> i) & 1);
    if (pk >= 0) {
        const PickCol* p = &PICK3C[pk];
        setCol(&M->pal[K_PH], p->h, false); setCol(&M->pal[K_PH2], p->hs, false);
        setCol(&M->pal[K_PM], p->m, p->glow); setCol(&M->pal[K_PM2], p->ms, p->glow);
        setCol(&M->pal[K_PG], p->g, true);
    }

    // head (+ hair extras) — pivot at the neck
    partBegin(-6, 10, -6, 6, 24, 6);
    for (int hy = 0; hy < 8; hy++) for (int hz = 0; hz < 8; hz++) for (int hx = 0; hx < 8; hx++)
        V(-4 + hx, 13 + hy, -4 + hz, headCol(ch, hx, hy, hz));
    switch (ch) {
    case CH_RUBY:  B(-1, 17, 4, 1, 20, 5, K_HAIR2); B(-1, 13, 5, 1, 19, 6, K_HAIR); break;            // ponytail
    case CH_BROKK: B(-3, 11, -5, 3, 13, -2, K_X1); B(-2, 10, -5, 2, 11, -3, K_X1);                    // beard below the chin
                   B(-2, 10, -5, -1, 13, -4, K_X2); B(1, 10, -5, 2, 13, -4, K_X2); break;
    case CH_YUKI:  V(-2, 21, -1, K_HAIR); V(1, 21, 0, K_HAIR); V(-1, 21, 1, K_HAIR2); V(2, 21, -2, K_HAIR);
                   B(-5, 15, -2, -4, 18, 1, K_HAIR2); B(4, 15, -2, 5, 18, 1, K_HAIR2); break;
    case CH_SPORE:
        for (int z = -6; z < 6; z++) for (int x = -6; x < 6; x++)
            if (!((x == -6 || x == 5) && (z == -6 || z == 5))) V(x, 18, z, K_HAIR2);
        B(-5, 19, -5, 5, 20, 5, K_HAIR); B(-3, 21, -3, 3, 22, 3, K_HAIR);
        for (int y = 19; y < 22; y++) for (int z = -6; z < 6; z++) for (int x = -6; x < 6; x++)
            if (Gt(x, y, z) == K_HAIR && hsh((unsigned)(x * 31 + y * 7 + z * 131)) % 5 == 0) V(x, y, z, K_X1);
        break;
    case CH_BOLT:  B(0, 21, 0, 1, 23, 1, K_HAIR2); V(0, 23, 0, K_X1); break;
    default: break;
    }
    partEnd(&M->mesh, &M->part[MP_HEAD], 0, 13, 0, 0);

    // hat (moves with the head)
    partBegin(-8, 16, -10, 8, 28, 10);
    buildHat(hat);
    partEnd(&M->mesh, &M->part[MP_HAT], 0, 13, 0, 0);

    // torso — pivot at the hips
    partBegin(-3, 7, -2, 3, 13, 2);
    for (int ty = 0; ty < 6; ty++) for (int tz = 0; tz < 4; tz++) for (int tx = 0; tx < 6; tx++) {
        int r = 5 - ty, c = K_SHIRT;
        bool side = tx == 0 || tx == 5;
        if (tz == 0) {                       // front: straps, then the bib
            if (r == 1 || r == 2) c = (tx == 1 || tx == 4) ? K_OVER : (side && r == 2 ? K_SHIRT2 : K_SHIRT);
            else if (r == 3) c = (tx >= 1 && tx <= 4) ? K_OVER : K_SHIRT2;
            else if (r >= 4) c = (r == 4 && (tx == 2 || tx == 3)) ? K_OVER2 : K_OVER;
        } else if (tz == 3) {                // back: crossed straps
            if (r == 1) c = (tx == 1 || tx == 4) ? K_OVER : K_SHIRT;
            else if (r == 2) c = (tx == 2 || tx == 3) ? K_OVER : K_SHIRT;
            else if (r >= 3) c = K_OVER;
        } else {
            c = r <= 2 ? K_SHIRT : (r == 3 ? K_SHIRT2 : K_OVER2);
        }
        if (ch == CH_YUKI && side && r <= 3) c = K_HAIR;
        V(-3 + tx, 7 + ty, -2 + tz, c);
    }
    partEnd(&M->mesh, &M->part[MP_TORSO], 0, 7, 0, 0);

    // arms — pivot at the shoulders
    for (int s = 0; s < 2; s++) {
        int x0 = s ? 3 : -5;
        partBegin(x0, 7, -1, x0 + 2, 13, 1);
        for (int ay = 0; ay < 6; ay++) {
            int c = ay <= 1 ? K_HAND : (ay == 2 ? K_SHIRT2 : K_SHIRT);
            if (ch == CH_YUKI && ay >= 2) c = ay == 2 ? K_HAIR2 : K_HAIR;
            B(x0, 7 + ay, -1, x0 + 2, 8 + ay, 1, c);
        }
        partEnd(&M->mesh, &M->part[s ? MP_ARM_R : MP_ARM_L], s ? 4.0f : -4.0f, 12.5f, 0, 0);
    }

    // legs — pivot at the hips; boots have a toe
    for (int s = 0; s < 2; s++) {
        int x0 = s ? 0 : -3;
        partBegin(x0, 0, -2, x0 + 3, 7, 2);
        B(x0, 0, -2, x0 + 3, 2, 2, K_BOOT); B(x0, 0, -2, x0 + 3, 1, 2, K_BOOT2);
        B(x0, 2, -1, x0 + 3, 7, 2, K_OVER);
        B(s ? x0 : x0 + 2, 2, -1, s ? x0 + 1 : x0 + 3, 6, 2, K_OVER2);    // inner shade
        B(x0, 6, -1, x0 + 3, 7, 2, K_OVER2);                                // belt
        partEnd(&M->mesh, &M->part[s ? MP_LEG_R : MP_LEG_L], s ? 1.5f : -1.5f, 7, 0.5f, 0);
    }

    // pickaxe in the right hand (shares the arm's pivot). Side view, front tip on the left.
    M->part[MP_PICK].q0 = M->part[MP_PICK].q1 = M->mesh.n;
    if (pk >= 0) {
        static const char* const PK[9] = {
            "..G.........", ".Mm.........", ".M..........", "MM..........", "MMhHHHHHHHHh",
            "MM..........", ".M..........", ".Mm.........", "..m.........",
        };
        int q0 = M->mesh.n;
        for (int pass = 0; pass < 2; pass++) {          // 0: handle (1 wide), 1: head (2 wide)
            partBegin(3, 3, -11, 5, 12, 1);
            for (int r = 0; r < 9; r++) for (int c = 0; c < 12; c++) {
                char ch2 = PK[r][c];
                int col = ch2 == 'H' ? K_PH : ch2 == 'h' ? K_PH2 : ch2 == 'M' ? K_PM : ch2 == 'm' ? K_PM2 : ch2 == 'G' ? K_PG : 0;
                bool handle = col == K_PH || col == K_PH2;
                if (!col || handle != (pass == 0)) continue;
                int y = 7 + (4 - r), z = -11 + c;
                V(3, y, z, col);
                if (!handle) V(4, y, z, col);
            }
            Part tmp;
            partEnd(&M->mesh, &tmp, 4.0f, 12.5f, 0, pass == 0 ? 0.5f : 0.0f);
        }
        M->part[MP_PICK].q0 = q0; M->part[MP_PICK].q1 = M->mesh.n;
        M->part[MP_PICK].pv[0] = 4.0f; M->part[MP_PICK].pv[1] = 12.5f; M->part[MP_PICK].pv[2] = 0;
    }
    M->used = true;
}

static MinerModel* minerFor(const int look[4]) {
    MinerModel* oldest = &minerCache[0];
    for (int i = 0; i < MINER_CACHE; i++) {
        MinerModel* m = &minerCache[i];
        if (m->used && memcmp(m->look, look, sizeof m->look) == 0) { m->stamp = ++cacheClock; return m; }
        if (!m->used || m->stamp < oldest->stamp) oldest = m;
    }
    buildMiner(oldest, look);
    oldest->stamp = ++cacheClock;
    return oldest;
}

// Right arm angle (radians, + raises it forward) through a pickaxe swing
static float swingArm(float sw, float rest, float pitch) {
    float up = 2.7f, hit = 0.12f + clampf(pitch, -0.3f, 0.9f) * 1.0f;
    if (sw < 0.38f) return lerpf(rest, up, smooth01(sw / 0.38f));
    if (sw < 0.55f) return lerpf(up, hit, smooth01((sw - 0.38f) / 0.17f));
    return lerpf(hit, rest, smooth01((sw - 0.55f) / 0.45f));
}


static void hueRgb(float h, VoxCol* c) {
    float r = clampf(fabsf(fmodf(h, 6) - 3) - 1, 0, 1), g = clampf(2 - fabsf(fmodf(h + 4, 6) - 3), 0, 1), b = clampf(2 - fabsf(fmodf(h + 2, 6) - 3), 0, 1);
    c->r = (unsigned char)(80 + r * 175); c->g = (unsigned char)(80 + g * 175); c->b = (unsigned char)(80 + b * 175); c->glow = 1;
}

// One figure. armOnly: just the right arm + pickaxe (first-person view), with base = camera space
static void minerDraw(MinerModel* M, const Miner3dPose* p, const VoxXf* base, bool armOnly) {
    if (M->look[3] == PICK_PRISM) { hueRgb(p->frame * 0.05f, &M->pal[K_PM]); hueRgb(p->frame * 0.05f + 2.0f, &M->pal[K_PM2]); }
    float st = clampf(p->stride, 0, 1);
    float ph = p->walk * 6.9f;
    float legA = sinf(ph) * 0.65f * st;
    bool hasPick = M->look[3] >= 0;
    float restR = hasPick ? 0.55f : 0.0f;
    float armR = restR + legA * 0.35f, armL = -legA * 0.8f, spreadL = -0.08f, spreadR = 0.08f;
    float bob = fabsf(sinf(ph)) * 0.7f * st + sinf(p->frame * 0.05f) * 0.25f * (1 - st);
    float twist = 0, lean = 0;
    float legL = legA, legR = -legA;
    if (p->air) { legL = 0.55f; legR = -0.35f; armL = 0.9f; armR = restR + 0.6f; spreadL = -0.35f; spreadR = 0.35f; }
    if (p->swing > 0 && hasPick) {
        float sw = p->swing;
        armR = swingArm(sw, restR, p->headPitch * 2.0f);
        float w = sw < 0.38f ? smooth01(sw / 0.38f) : sw < 0.55f ? 1 - 1.8f * smooth01((sw - 0.38f) / 0.17f) : -0.8f * (1 - smooth01((sw - 0.55f) / 0.45f));
        twist = -0.28f * w;
        lean = sw > 0.38f ? 0.18f * sinf(clampf((sw - 0.38f) / 0.62f, 0, 1) * M_PI) : 0;
        armL = 0.35f + 0.3f * w;
    }
    const float* L = p->light;
    VoxXf xf, upper;
    if (armOnly) {
        atPivot(&xf, base, &M->part[MP_ARM_R]);
        voxXfRotX(&xf, armR); voxXfRotZ(&xf, spreadR);
        drawPart(&M->mesh, &M->part[MP_ARM_R], &xf, M->pal, L);
        drawPart(&M->mesh, &M->part[MP_PICK], &xf, M->pal, L);
        return;
    }
    // legs
    atPivot(&xf, base, &M->part[MP_LEG_L]); voxXfRotX(&xf, legL); drawPart(&M->mesh, &M->part[MP_LEG_L], &xf, M->pal, L);
    atPivot(&xf, base, &M->part[MP_LEG_R]); voxXfRotX(&xf, legR); drawPart(&M->mesh, &M->part[MP_LEG_R], &xf, M->pal, L);
    // upper body: bob, twist and lean around the hips
    upper = *base;
    voxXfTrans(&upper, 0, 7 + bob, 0); voxXfRotY(&upper, twist); voxXfRotX(&upper, -lean); voxXfTrans(&upper, 0, -7, 0);
    atPivot(&xf, &upper, &M->part[MP_TORSO]); drawPart(&M->mesh, &M->part[MP_TORSO], &xf, M->pal, L);
    atPivot(&xf, &upper, &M->part[MP_HEAD]); voxXfRotX(&xf, clampf(p->headPitch, -0.45f, 0.45f));
    drawPart(&M->mesh, &M->part[MP_HEAD], &xf, M->pal, L);
    drawPart(&M->mesh, &M->part[MP_HAT], &xf, M->pal, L);
    atPivot(&xf, &upper, &M->part[MP_ARM_L]); voxXfRotX(&xf, armL); voxXfRotZ(&xf, spreadL);
    drawPart(&M->mesh, &M->part[MP_ARM_L], &xf, M->pal, L);
    atPivot(&xf, &upper, &M->part[MP_ARM_R]); voxXfRotX(&xf, armR); voxXfRotZ(&xf, spreadR);
    drawPart(&M->mesh, &M->part[MP_ARM_R], &xf, M->pal, L);
    drawPart(&M->mesh, &M->part[MP_PICK], &xf, M->pal, L);
}

void actors3dDrawMiner(const Miner3dPose* p, const float camEye[3]) {
    if (!meshBoxView(p->x - 1.5f, p->y - 0.3f, p->z - 1.5f, p->x + 1.5f, p->y + 2.6f, p->z + 1.5f)) return;   // off screen
    voxFrame(camEye);
    MinerModel* M = minerFor(p->look);
    VoxXf base; voxXfIdent(&base);
    voxXfTrans(&base, p->x, p->y, p->z); voxXfRotY(&base, p->yaw); voxXfScale(&base, PX);
    minerDraw(M, p, &base, false);
}

// ===================================================================
//  Pet models (palettes from scenery.c's PET_* sprites)
// ===================================================================
#define N_PETS 5
#define PET_QUADS 700
#define PET_PARTS 8
typedef struct { VoxQuad quads[PET_QUADS]; VoxMesh mesh; Part part[PET_PARTS]; VoxCol pal[12]; bool built; } PetModel;
static PetModel petM[N_PETS];
static bool petFlies(int pet) { return pet == 1 || pet == 3; }

static void palSet(PetModel* P, int i, int r, int g, int b, int glow) { P->pal[i].r = (unsigned char)r; P->pal[i].g = (unsigned char)g; P->pal[i].b = (unsigned char)b; P->pal[i].glow = (unsigned char)glow; }

// wing: membrane 1 voxel thick in the x-z plane, x from root to tip (sgn = -1 left)
static void wingVox(int sgn, int len, int y, int bone, int skin) {
    static const int EDGE[10] = { 2, 3, 4, 3, 4, 5, 4, 3, 2, 1 };
    for (int i = 0; i < len; i++) {
        int x = sgn < 0 ? -3 - i : 2 + i;
        int e = EDGE[i * 10 / len];
        B(x, y, -2, x + 1, y + 1, -1, bone);
        B(x, y, -1, x + 1, y + 1, e, (i % 3 == 2) ? bone : skin);
    }
}

static void buildPet(int pet) {
    PetModel* P = &petM[pet];
    P->mesh.q = P->quads; P->mesh.n = 0; P->mesh.cap = PET_QUADS;
    memset(P->part, 0, sizeof P->part);
    VoxMesh* m = &P->mesh;
    switch (pet) {
    case 0: {   // Mole: round brown digger in a yellow helmet with a lamp, pink nose, big cream claws
        palSet(P, 1, 132, 92, 70, 0); palSet(P, 2, 176, 134, 104, 0); palSet(P, 3, 96, 64, 50, 0); palSet(P, 4, 240, 196, 60, 0);
        palSet(P, 5, 196, 150, 40, 0); palSet(P, 6, 255, 250, 200, 1); palSet(P, 7, 20, 14, 16, 0); palSet(P, 8, 240, 140, 160, 0);
        palSet(P, 9, 236, 200, 180, 0); palSet(P, 10, 96, 64, 50, 0);
        partBegin(-6, 0, -9, 6, 11, 7);
        Ell(0, 3.5f, 0.5f, 4.6f, 3.6f, 5.2f, 1);
        Rc(-6, 0, -9, 6, 2, 3, 2); Rc(-6, 0, 4, 6, 11, 7, 3);
        B(-2, 1, -7, 2, 4, -4, 1); B(-1, 2, -8, 1, 4, -7, 8);
        B(-3, 4, -5, -2, 5, -4, 7); B(2, 4, -5, 3, 5, -4, 7);
        hatDome(6, 7, 4, 5); hatDome(7, 9, 3, 4); B(-2, 9, -2, 2, 10, 2, 4); B(-1, 7, -5, 1, 9, -3, 6);
        partEnd(m, &P->part[0], 0, 0, 0, 0);
        for (int s = 0; s < 2; s++) {
            int x0 = s ? 2 : -5;
            partBegin(x0, 0, -8, x0 + 3, 3, -2);
            B(x0, 0, -6, x0 + 3, 2, -3, 9); B(x0, 0, -7, x0 + 3, 1, -6, 9); V(s ? x0 + 1 : x0 + 1, 0, -8, 9);
            partEnd(m, &P->part[1 + s], x0 + 1.5f, 2, -4, 0);
            partBegin(s ? 2 : -4, 0, 3, s ? 4 : -2, 1, 6);
            B(s ? 2 : -4, 0, 3, s ? 4 : -2, 1, 6, 10);
            partEnd(m, &P->part[3 + s], s ? 3.0f : -3.0f, 1, 4, 0);
        }
        break; }
    case 1: {   // Bat: purple fluff ball, yellow eyes, fangs, membrane wings
        palSet(P, 1, 92, 70, 124, 0); palSet(P, 2, 130, 104, 164, 0); palSet(P, 3, 64, 46, 92, 0); palSet(P, 4, 110, 80, 140, 0);
        palSet(P, 5, 255, 220, 90, 1); palSet(P, 6, 250, 250, 250, 0); palSet(P, 7, 220, 130, 170, 0);
        partBegin(-3, 0, -4, 3, 9, 3);
        Ell(0, 3, 0, 2.6f, 2.9f, 2.4f, 1);
        Rc(-3, 0, -4, 3, 3, 0, 2);
        B(-2, 5, -1, -1, 8, 1, 1); B(1, 5, -1, 2, 8, 1, 1); V(-2, 6, -1, 7); V(1, 6, -1, 7);
        V(-2, 3, -3, 5); V(1, 3, -3, 5); V(-1, 1, -3, 6); V(0, 1, -3, 6);
        partEnd(m, &P->part[0], 0, 0, 0, 0);
        partBegin(-12, 2, -3, -2, 4, 6); wingVox(-1, 8, 3, 4, 3); partEnd(m, &P->part[1], -2.5f, 3.5f, 0, 0);
        partBegin(2, 2, -3, 12, 4, 6);   wingVox(1, 8, 3, 4, 3);  partEnd(m, &P->part[2], 2.5f, 3.5f, 0, 0);
        break; }
    case 2: {   // Rock Golem: grey stone, mossy shoulders, glowing cyan eyes, big fists
        palSet(P, 1, 146, 144, 136, 0); palSet(P, 2, 108, 106, 100, 0); palSet(P, 3, 186, 184, 174, 0); palSet(P, 4, 110, 240, 255, 1);
        palSet(P, 5, 90, 150, 70, 0); palSet(P, 6, 60, 110, 50, 0);
        partBegin(-4, 4, -3, 4, 11, 3);
        B(-4, 4, -3, 4, 11, 3, 1);
        for (int y = 4; y < 11; y++) for (int z = -3; z < 3; z++) for (int x = -4; x < 4; x++)
            if (hsh((unsigned)(x * 17 + y * 59 + z * 23)) % 6 == 0) V(x, y, z, 2);
        Rc(-4, 10, -3, 4, 11, 3, 3); V(-4, 10, -3, 0); V(3, 10, -3, 0); V(-4, 10, 2, 0); V(3, 10, 2, 0);
        B(-4, 10, -2, -1, 11, 1, 5); B(1, 10, 0, 4, 11, 3, 5); V(-2, 10, -1, 6); B(0, 7, -3, 2, 9, -2, 5); V(1, 7, -3, 6);
        partEnd(m, &P->part[0], 0, 4, 0, 0);
        partBegin(-3, 11, -4, 3, 16, 2);
        B(-3, 11, -3, 3, 15, 2, 1); B(-3, 14, -4, 3, 15, -3, 3); B(-2, 12, -4, -1, 13, -3, 4); B(1, 12, -4, 2, 13, -3, 4);
        Rc(-3, 14, -3, 3, 15, 2, 3); B(-1, 15, -1, 2, 16, 1, 5);
        partEnd(m, &P->part[1], 0, 11, 0, 0);
        for (int s = 0; s < 2; s++) {
            int x0 = s ? 4 : -7;
            partBegin(s ? 4 : -8, 1, -2, s ? 8 : -4, 11, 2);
            B(x0, 5, -1, x0 + 3, 10, 1, 1); B(s ? 4 : -8, 1, -2, s ? 8 : -4, 5, 2, 2); B(s ? 4 : -8, 4, -2, s ? 8 : -4, 5, -1, 3);
            B(x0, 9, -1, x0 + 2, 10, 1, 5);
            partEnd(m, &P->part[2 + s], s ? 5.5f : -5.5f, 9.5f, 0, 0);
            partBegin(s ? 1 : -4, 0, -2, s ? 4 : -1, 4, 2);
            B(s ? 1 : -4, 0, -2, s ? 4 : -1, 4, 2, 2); B(s ? 1 : -4, 0, -2, s ? 4 : -1, 1, -1, 3);
            partEnd(m, &P->part[4 + s], s ? 2.5f : -2.5f, 4, 0, 0);
        }
        break; }
    case 3: {   // Baby Dragon: red with a yellow belly, cream horns, purple wings, glowing eyes
        palSet(P, 1, 226, 84, 52, 0); palSet(P, 2, 170, 52, 36, 0); palSet(P, 3, 250, 206, 96, 0); palSet(P, 4, 150, 60, 120, 0);
        palSet(P, 5, 200, 100, 150, 0); palSet(P, 6, 240, 236, 210, 0); palSet(P, 7, 255, 255, 140, 1); palSet(P, 8, 36, 16, 16, 0);
        partBegin(-4, 0, -4, 4, 9, 6);
        Ell(0, 4, 0.5f, 3.1f, 3.1f, 4.1f, 1);
        Rc(-4, 0, -4, 4, 4, 2, 3);
        V(0, 7, -1, 2); V(0, 7, 1, 2); V(0, 7, 3, 2);
        B(-3, 0, -2, -1, 2, 0, 1); B(1, 0, -2, 3, 2, 0, 1); B(-3, 0, 2, -1, 2, 4, 1); B(1, 0, 2, 3, 2, 4, 1);
        Rc(-3, 0, -2, 3, 1, 0, 3);
        partEnd(m, &P->part[0], 0, 0, 0, 0);
        partBegin(-3, 5, -10, 3, 14, -1);
        B(-2, 7, -6, 2, 11, -2, 1); B(-2, 7, -9, 2, 10, -6, 1); B(-2, 7, -9, 2, 8, -6, 3); B(-1, 5, -4, 1, 8, -2, 1);
        V(-1, 9, -9, 8); V(0, 9, -9, 8);
        B(-3, 10, -5, -2, 11, -4, 7); B(2, 10, -5, 3, 11, -4, 7);
        B(-2, 11, -3, -1, 13, -2, 6); B(1, 11, -3, 2, 13, -2, 6); V(-2, 13, -2, 6); V(1, 13, -2, 6);
        partEnd(m, &P->part[1], 0, 6.5f, -3, 0);
        partBegin(-13, 6, -3, -2, 8, 6); wingVox(-1, 9, 7, 5, 4); partEnd(m, &P->part[2], -3, 7, 0, 0);
        partBegin(2, 6, -3, 13, 8, 6);   wingVox(1, 9, 7, 5, 4);  partEnd(m, &P->part[3], 3, 7, 0, 0);
        partBegin(-2, 1, 4, 2, 5, 13);
        B(-1, 2, 4, 1, 4, 7, 1); B(-1, 2, 7, 1, 3, 10, 1); B(-2, 2, 10, 2, 3, 12, 2); B(-1, 3, 10, 1, 4, 11, 2);
        partEnd(m, &P->part[4], 0, 3, 4.5f, 0);
        break; }
    default: {  // Crystal Fox: blue body, white face, pointy ears, a glowing crystal tail
        palSet(P, 1, 120, 170, 230, 0); palSet(P, 2, 84, 128, 200, 0); palSet(P, 3, 220, 240, 255, 0); palSet(P, 4, 168, 200, 236, 0);
        palSet(P, 5, 150, 240, 255, 1); palSet(P, 6, 80, 200, 240, 1); palSet(P, 7, 30, 30, 60, 0); palSet(P, 8, 40, 40, 70, 0);
        partBegin(-3, 3, -4, 3, 9, 6);
        B(-2, 4, -3, 2, 8, 5, 1); V(-2, 7, -3, 0); V(1, 7, -3, 0); V(-2, 7, 4, 0); V(1, 7, 4, 0);
        Rc(-2, 7, -3, 2, 8, 5, 2); Rc(-2, 4, -3, 2, 7, -2, 3); Rc(-2, 4, -2, 2, 5, 5, 4);
        partEnd(m, &P->part[0], 0, 3, 0, 0);
        partBegin(-3, 6, -11, 3, 15, -1);
        B(-2, 7, -6, 2, 11, -2, 3); B(-3, 7, -5, -2, 9, -3, 4); B(2, 7, -5, 3, 9, -3, 4);
        B(-1, 7, -9, 1, 9, -6, 4); B(-1, 8, -10, 1, 9, -9, 8);
        B(-2, 9, -7, -1, 10, -6, 7); B(1, 9, -7, 2, 10, -6, 7);
        B(-2, 11, -4, 0, 12, -2, 3); B(-2, 12, -4, -1, 14, -3, 3); V(-2, 13, -4, 5);
        B(0, 11, -4, 2, 12, -2, 3);  B(1, 12, -4, 2, 14, -3, 3);  V(1, 13, -4, 5);
        partEnd(m, &P->part[1], 0, 7, -3, 0);
        for (int k = 0; k < 4; k++) {
            int x0 = (k & 1) ? 0 : -2, z0 = (k & 2) ? 3 : -3;
            partBegin(x0, 0, z0, x0 + 2, 5, z0 + 2);
            B(x0, 0, z0, x0 + 2, 5, z0 + 2, (k & 2) ? 2 : 1); B(x0, 0, z0, x0 + 2, 1, z0 + 2, 3);
            partEnd(m, &P->part[2 + k], x0 + 1.0f, 4.5f, z0 + 1.0f, 0);
        }
        partBegin(-3, 4, 4, 3, 15, 13);
        B(-1, 6, 5, 1, 8, 7, 1);
        Ell(0, 9.5f, 9.0f, 2.3f, 3.0f, 2.6f, 5);
        for (int y = 6; y < 14; y++) for (int z = 6; z < 12; z++) for (int x = -3; x < 3; x++)
            if (Gt(x, y, z) == 5 && hsh((unsigned)(x * 7 + y * 13 + z * 29)) % 3 == 0) V(x, y, z, 6);
        V(0, 13, 9, 5); V(-1, 13, 8, 5); V(0, 14, 9, 5); V(-3, 10, 10, 6); V(2, 10, 10, 6); V(0, 9, 12, 5);
        partEnd(m, &P->part[6], 0, 7, 5, 0);
        break; }
    }
    P->built = true;
}

void actors3dDrawPet(int pet, float x, float y, float z, float yaw, float walk, int strike, int frame,
                     const float light[3], const float camEye[3]) {
    if (pet < 0 || pet >= N_PETS) return;
    if (!meshBoxView(x - 1.6f, y - 0.4f, z - 1.6f, x + 1.6f, y + 2.0f, z + 1.6f)) return;   // off screen: skip the whole model
    voxFrame(camEye);
    PetModel* P = &petM[pet];
    if (!P->built) buildPet(pet);
    float st = strike > 0 ? 1.0f - strike / 14.0f : 0.0f;     // 0..1 through the attack
    float atk = strike > 0 ? sinf(st * M_PI) : 0.0f;
    float ph = walk * 9.0f;
    bool moving = walk > 0.0001f;
    float mv = moving ? 1.0f : 0.0f;
    VoxXf base; voxXfIdent(&base);
    voxXfTrans(&base, x, y, z); voxXfRotY(&base, yaw); voxXfScale(&base, PX);
    VoxXf xf, body;
    const float* L = light;
    VoxMesh* m = &P->mesh;
    switch (pet) {
    case 0: {   // Mole: waddle; front claws dig when it strikes
        body = base;
        voxXfTrans(&body, 0, fabsf(sinf(ph)) * 0.8f * mv, -atk * 1.5f);
        voxXfRotZ(&body, sinf(ph) * 0.08f * mv); voxXfRotX(&body, -atk * 0.25f);
        drawPart(m, &P->part[0], &body, P->pal, L);
        for (int s = 0; s < 2; s++) {
            float a = strike > 0 ? sinf(frame * 1.1f + s * M_PI) * 0.9f : sinf(ph + s * M_PI) * 0.5f * mv;
            atPivot(&xf, &body, &P->part[1 + s]); voxXfRotX(&xf, a); drawPart(m, &P->part[1 + s], &xf, P->pal, L);
            atPivot(&xf, &body, &P->part[3 + s]); voxXfRotX(&xf, -sinf(ph + s * M_PI) * 0.5f * mv); drawPart(m, &P->part[3 + s], &xf, P->pal, L);
        }
        break; }
    case 1: {   // Bat: flaps all the time, dives at the block
        body = base;
        voxXfTrans(&body, 0, sinf(frame * 0.12f) * 1.5f - atk * 2.0f, -atk * 4.0f);
        voxXfRotX(&body, -atk * 0.5f);
        drawPart(m, &P->part[0], &body, P->pal, L);
        float flap = sinf(frame * 0.38f) * 0.75f + 0.15f;
        atPivot(&xf, &body, &P->part[1]); voxXfRotZ(&xf, -flap); drawPart(m, &P->part[1], &xf, P->pal, L);
        atPivot(&xf, &body, &P->part[2]); voxXfRotZ(&xf, flap);  drawPart(m, &P->part[2], &xf, P->pal, L);
        break; }
    case 2: {   // Rock Golem: stomps, swings its arms, pounds with both fists
        body = base;
        voxXfTrans(&body, 0, fabsf(sinf(ph * 0.7f)) * 0.6f * mv, 0);
        voxXfRotZ(&body, sinf(ph * 0.7f) * 0.06f * mv);
        float leg = sinf(ph * 0.7f) * 0.5f * mv;
        atPivot(&xf, &base, &P->part[4]); voxXfRotX(&xf, leg);  drawPart(m, &P->part[4], &xf, P->pal, L);
        atPivot(&xf, &base, &P->part[5]); voxXfRotX(&xf, -leg); drawPart(m, &P->part[5], &xf, P->pal, L);
        VoxXf up = body;
        voxXfTrans(&up, 0, 4, 0); voxXfRotX(&up, -atk * 0.2f); voxXfTrans(&up, 0, -4, 0);
        atPivot(&xf, &up, &P->part[0]); drawPart(m, &P->part[0], &xf, P->pal, L);
        atPivot(&xf, &up, &P->part[1]); voxXfRotY(&xf, sinf(frame * 0.02f) * 0.15f); drawPart(m, &P->part[1], &xf, P->pal, L);
        float pound = strike > 0 ? (st < 0.5f ? smooth01(st * 2) * 2.4f : lerpf(2.4f, 0.5f, smooth01((st - 0.5f) * 3))) : 0;
        for (int s = 0; s < 2; s++) {
            float a = strike > 0 ? pound : (s ? -leg : leg) * 0.8f;
            atPivot(&xf, &up, &P->part[2 + s]); voxXfRotX(&xf, a); drawPart(m, &P->part[2 + s], &xf, P->pal, L);
        }
        break; }
    case 3: {   // Baby Dragon: slow wing beats, tail sway, lunges with its head when it breathes fire
        body = base;
        voxXfTrans(&body, 0, sinf(frame * 0.09f) * 1.2f, 0);
        drawPart(m, &P->part[0], &body, P->pal, L);
        atPivot(&xf, &body, &P->part[1]); voxXfRotX(&xf, sinf(frame * 0.05f) * 0.1f - atk * 0.35f); voxXfTrans(&xf, 0, 0, -atk * 1.5f);
        drawPart(m, &P->part[1], &xf, P->pal, L);
        float flap = sinf(frame * 0.22f) * 0.65f + 0.2f;
        atPivot(&xf, &body, &P->part[2]); voxXfRotZ(&xf, -flap); drawPart(m, &P->part[2], &xf, P->pal, L);
        atPivot(&xf, &body, &P->part[3]); voxXfRotZ(&xf, flap);  drawPart(m, &P->part[3], &xf, P->pal, L);
        atPivot(&xf, &body, &P->part[4]); voxXfRotY(&xf, sinf(frame * 0.07f) * 0.35f); voxXfRotX(&xf, sinf(frame * 0.05f) * 0.12f);
        drawPart(m, &P->part[4], &xf, P->pal, L);
        break; }
    default: {  // Crystal Fox: trots (diagonal pairs), tail sways, pounces
        float jump = strike > 0 ? sinf(st * M_PI) : 0;
        body = base;
        voxXfTrans(&body, 0, fabsf(sinf(ph)) * 0.6f * mv + jump * 3.0f, -jump * 3.0f);
        voxXfRotX(&body, (st < 0.5f ? 0.25f : -0.25f) * jump);
        float leg = sinf(ph) * 0.6f * mv;
        for (int k = 0; k < 4; k++) {
            float a = ((k == 0 || k == 3) ? leg : -leg) + jump * ((k & 2) ? -0.7f : 0.7f);
            atPivot(&xf, &body, &P->part[2 + k]); voxXfRotX(&xf, a); drawPart(m, &P->part[2 + k], &xf, P->pal, L);
        }
        atPivot(&xf, &body, &P->part[0]); drawPart(m, &P->part[0], &xf, P->pal, L);
        atPivot(&xf, &body, &P->part[1]); voxXfRotX(&xf, -0.4f * jump + sinf(frame * 0.04f) * 0.06f); drawPart(m, &P->part[1], &xf, P->pal, L);
        atPivot(&xf, &body, &P->part[6]); voxXfRotY(&xf, sinf(frame * 0.08f + ph) * 0.35f); voxXfRotX(&xf, 0.15f * sinf(frame * 0.05f));
        drawPart(m, &P->part[6], &xf, P->pal, L);
        break; }
    }
}

// ===================================================================
//  Sparks (pet poofs, dragon fire, golem dust)
// ===================================================================
#define MAX_SPARK 40
typedef struct { float p[3], v[3]; int life, max; float size, grav; float rgb[3]; } Spark;
static Spark spk[MAX_SPARK];
static int spkNext;
static void addSpark(const float p[3], const float v[3], int life, float size, float grav, float r, float g, float b) {
    Spark* s = &spk[spkNext]; spkNext = (spkNext + 1) % MAX_SPARK;
    memcpy(s->p, p, sizeof s->p); memcpy(s->v, v, sizeof s->v);
    s->life = s->max = life; s->size = size; s->grav = grav; s->rgb[0] = r; s->rgb[1] = g; s->rgb[2] = b;
}
static void poof(const float p[3], float r, float g, float b) {
    for (int i = 0; i < 8; i++) {
        float a = i * 0.785f, c[3] = { p[0], p[1] + 0.35f, p[2] }, v[3] = { cosf(a) * 0.03f, 0.02f + (i & 1) * 0.015f, sinf(a) * 0.03f };
        addSpark(c, v, 24, 0.06f, 0.0f, r, g, b);
    }
}
static void sparksTickDraw(void) {
    for (int i = 0; i < MAX_SPARK; i++) {
        Spark* s = &spk[i];
        if (s->life <= 0) continue;
        s->life--;
        for (int k = 0; k < 3; k++) s->p[k] += s->v[k];
        s->v[1] -= s->grav;
        voxGlowCube(s->p, s->size * (0.4f + 0.6f * s->life / (float)s->max), s->rgb);
    }
}

// ===================================================================
//  You, the partner and the pets in the world
// ===================================================================
static const C3State* S3;
static int lookYou[4], lookPartner[4] = { 2, 3, 4, 1 };
static int readyCalls = 999;               // PetReady/PetPick calls since the last 3D frame
static bool live3d(void) { return S3 && readyCalls < 12; }

void actors3dSetLook(const int look[4], const int partnerLook[4]) {
    if (look) memcpy(lookYou, look, sizeof lookYou);
    if (partnerLook) memcpy(lookPartner, partnerLook, sizeof lookPartner);
}

typedef struct { float yaw, stride, swing, lastX, lastZ; int lastSwing, sinceSwing; bool init; } Walker;
static Walker you, mate[C3_MATES];

static void walkerStep(Walker* w, float x, float z, float camYaw, bool newSwing, float* moved) {
    float dx = x - w->lastX, dz = z - w->lastZ, d = sqrtf(dx * dx + dz * dz);
    if (!w->init || d > 1.2f) { w->init = true; w->yaw = camYaw; d = 0; }
    w->lastX = x; w->lastZ = z;
    if (newSwing && (w->swing <= 0 || w->swing >= 0.55f)) w->swing = 0.001f;
    if (w->swing > 0) { w->swing += 1.0f / 11.0f; if (w->swing >= 1.0f) w->swing = 0; }
    if (newSwing) w->sinceSwing = 0; else if (w->sinceSwing < 999) w->sinceSwing++;
    float want = w->yaw;
    if (w->sinceSwing < 40) want = camYaw;                      // mining: face the block you aim at
    else if (d > 0.004f) want = atan2f(-dx, -dz);               // walking: face the way you go
    w->yaw = approachA(w->yaw, want, w->sinceSwing < 40 ? 0.45f : 0.28f);
    w->stride += ((d > 0.004f ? 1.0f : 0.0f) - w->stride) * 0.25f;
    *moved = d;
}

// ---- pets ----
typedef struct {
    int pet;
    float x, y, z, yaw, walk;
    int tx, ty, targetAge, goalTx, goalTy;
    bool arrived, placed;
    int strike;
    float jump;                // how high a ground pet hops to reach its block
} Pet3;
static Pet3 pets3[2];
static const float PET_SPEED[N_PETS] = { 0.055f, 0.085f, 0.045f, 0.075f, 0.09f };

static bool cellSolid(const C3State* s, int x, int y3, int z3) {
    if (x < 0 || x >= CHUNK_W || y3 < 0 || y3 >= CHUNK_H || z3 < 0 || z3 >= CHUNK_D) return false;
    int row = c3Row(y3, z3);
    if (s->bossActive && x >= s->bossX0 && x < s->bossX0 + s->bossCells && row >= s->bossY0 && row < s->bossY0 + s->bossCells) return true;
    return s->grid[row * C3_COLS + x] != 0;
}

// Where a pet stands to work block (cx, cy): the open side nearest to you
static void petGoal(const C3State* s, int pet, int cx, int cy, float g[3], float* faceYaw, float* jump) {
    int x = cx, y3 = c3CellY(cy), z3 = c3CellZ(cy);
    float c[3];
    c3CellCenter(s, cx, cy, c);
    static const int D[5][3] = { { 0, 0, -1 }, { -1, 0, 0 }, { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } };
    float best = 1e9f, n[3] = { c[0], c[1], c[2] + 1.0f };
    int bx = x, by = y3, bz = z3 - 1;
    for (int i = 0; i < 5; i++) {
        int nx = x + D[i][0], ny = y3 + D[i][1], nz = z3 + D[i][2];
        bool open;
        if (nx < 0 || nx >= CHUNK_W || ny < 0 || ny >= CHUNK_H || nz >= CHUNK_D) open = false;
        else if (nz < 0) open = true;                              // the dug-out space in front of the floor
        else open = !cellSolid(s, nx, ny, nz);
        if (!open) continue;
        float p[3] = { c[0] + D[i][0], c[1] + D[i][1], c[2] - D[i][2] };
        float dx = p[0] - c3p.x, dz = p[2] - c3p.z;
        float score = dx * dx + dz * dz + (D[i][1] > 0 && !petFlies(pet) ? 6.0f : 0.0f);
        if (score < best) { best = score; memcpy(n, p, sizeof n); bx = nx; by = ny; bz = nz; }
    }
    bool fly = petFlies(pet);
    for (int k = 0; k < 3; k++) g[k] = n[k] + (c[k] - n[k]) * (fly ? 0.42f : 0.36f);
    if (fly) g[1] = c[1] - 0.25f;
    else {
        int gy = 0;
        for (int yy = by - 1; yy >= 0; yy--) if (bz >= 0 && cellSolid(s, bx, yy, bz)) { gy = yy + 1; break; }
        g[1] = (float)gy;
    }
    *jump = fly ? 0 : clampf(c[1] - 0.45f - g[1], 0, 2.2f);
    *faceYaw = atan2f(-(c[0] - g[0]), -(c[2] - g[2]));
}

static void petsUpdate(const C3State* s, const C3Camera* cam) {
    for (int k = 0; k < 2; k++) {
        Pet3* p = &pets3[k];
        int id = s->pets[k];
        if (id < 0 || id >= N_PETS) { p->pet = -1; p->placed = false; continue; }
        float sy = sinf(you.yaw), cy = cosf(you.yaw), side = k ? 1.0f : -1.0f;
        float follow[3] = { c3p.x + cy * side * 0.85f + sy * 0.6f, c3p.y, c3p.z - sy * side * 0.85f + cy * 0.6f };
        if (petFlies(id)) follow[1] = c3p.y + 1.05f;
        if (id != p->pet || !p->placed) {
            p->pet = id; p->placed = true; p->x = follow[0]; p->y = follow[1]; p->z = follow[2]; p->yaw = you.yaw;
            p->tx = -1; p->arrived = false; p->strike = 0;
        }
        if (p->targetAge < 1000) p->targetAge++;
        float g[3], faceYaw = you.yaw;
        bool working = p->tx >= 0 && p->targetAge < 6 && !s->cleared && s->room == 0 &&
                       p->tx < C3_COLS && p->ty < C3_ROWS && s->grid[p->ty * C3_COLS + p->tx] != 0;
        if (s->bossActive && p->tx >= 0 && p->targetAge < 6 && !s->cleared && s->room == 0) working = true;
        if (working) petGoal(s, id, p->tx, p->ty, g, &faceYaw, &p->jump);
        else { memcpy(g, follow, sizeof g); p->jump = 0; }
        float dx = g[0] - p->x, dy = g[1] - p->y, dz = g[2] - p->z, d = sqrtf(dx * dx + dz * dz);
        float moved = 0;
        if (d > 14.0f || fabsf(dy) > 6.0f) {                       // too far to walk (town <-> deep floor): pop over
            float a[3] = { p->x, p->y, p->z };
            poof(a, 1, 1, 0.9f);
            p->x = g[0]; p->y = g[1]; p->z = g[2];
            float b[3] = { p->x, p->y, p->z };
            poof(b, 1, 1, 0.9f);
        } else if (d > 0.02f) {
            float sp = PET_SPEED[id] * (d > 3.0f ? 2.2f : 1.0f);
            if (!working && s->walkMul > 1.0f && s->walkMul <= 4.0f) sp *= s->walkMul;   // keep up with a Walk Speed upgrade
            float step = sp < d ? sp : d;
            p->x += dx / d * step; p->z += dz / d * step;
            moved = step;
            if (step > 0.004f) p->yaw = approachA(p->yaw, atan2f(-dx, -dz), 0.3f);
        }
        p->y += dy * (petFlies(id) ? 0.12f : 0.25f);
        if (moved < 0.004f) p->yaw = approachA(p->yaw, faceYaw, 0.2f);
        p->walk += moved;
        p->arrived = working && d < 0.15f && fabsf(dy) < 0.3f;
        p->goalTx = p->tx; p->goalTy = p->ty;
        if (p->strike > 0) p->strike--;

        // draw (skip when it's off in the fog)
        float ex = p->x - cam->eye[0], ez = p->z - cam->eye[2];
        if (ex * ex + ez * ez > (cam->fogFar + 3) * (cam->fogFar + 3)) continue;
        float L[3];
        c3pLight(p->x, p->y + 0.4f, p->z, 1.0f, L);
        for (int i = 0; i < 3; i++) if (L[i] < 0.32f) L[i] = 0.32f;    // pets stay readable in dark tunnels
        float hop = 0;
        if (p->strike > 0 && p->jump > 0) hop = p->jump * sinf((1.0f - p->strike / 14.0f) * M_PI);
        actors3dDrawPet(id, p->x, p->y + hop, p->z, p->yaw, moved > 0.004f ? p->walk : 0.0f, p->strike, s->frame + k * 37, L, cam->eye);
    }
}

bool actors3dPetPick(int slot, int* cx, int* cy) {
    readyCalls++;
    if (!live3d() || S3->room != 0) return false;
    const C3State* s = S3;
    int other = slot ? 0 : 1;
    float rx = c3p.x, rz = c3p.z;
    if (s->targetCx >= 0) { float c[3]; c3CellCenter(s, s->targetCx, s->targetCy, c); rx = c[0]; rz = c[2]; }
    float best = 1e9f; int bx = -1, by = -1;
    for (int y = 0; y < C3_ROWS; y++)
        for (int x = 0; x < C3_COLS; x++) {
            if (s->grid[y * C3_COLS + x] == 0) continue;
            if (!c3CellExposed(s, x, y)) continue;
            if (pets3[other].tx == x && pets3[other].ty == y && pets3[other].targetAge < 6) continue;
            float c[3];
            c3CellCenter(s, x, y, c);
            float d = (c[0] - rx) * (c[0] - rx) + (c[2] - rz) * (c[2] - rz) + (float)(rand() % 300) / 100.0f;
            if (d < best) { best = d; bx = x; by = y; }
        }
    if (bx < 0) return false;
    *cx = bx; *cy = by;
    return true;
}

bool actors3dPetReady(int slot, int cx, int cy, bool fallback2d) {
    readyCalls++;
    Pet3* p = &pets3[slot & 1];
    p->tx = cx; p->ty = cy; p->targetAge = 0;
    if (!live3d() || S3->room != 0) return fallback2d;
    return p->arrived && p->goalTx == cx && p->goalTy == cy;
}

void actors3dPetHit(int slot) {
    Pet3* p = &pets3[slot & 1];
    p->strike = 14;
    if (!live3d() || p->pet < 0) return;
    if (p->pet == 3) {                                             // Baby Dragon: a puff of fire
        float fx = -sinf(p->yaw), fz = -cosf(p->yaw);
        for (int i = 0; i < 6; i++) {
            float o[3] = { p->x + fx * 0.6f, p->y + 0.62f, p->z + fz * 0.6f };
            float sp = 0.035f + i * 0.006f, v[3] = { fx * sp + (i - 2.5f) * 0.004f, 0.006f * (i & 1), fz * sp };
            addSpark(o, v, 16 + i, 0.07f, -0.001f, 1.0f, i & 1 ? 0.75f : 0.45f, 0.15f);
        }
    } else if (p->pet == 2) {                                      // Rock Golem: dust where the fists land
        float fx = -sinf(p->yaw), fz = -cosf(p->yaw);
        for (int i = 0; i < 5; i++) {
            float o[3] = { p->x + fx * 0.5f, p->y + 0.3f, p->z + fz * 0.5f }, v[3] = { (i - 2) * 0.012f, 0.03f, (i & 1) * 0.01f };
            addSpark(o, v, 20, 0.05f, 0.002f, 0.75f, 0.74f, 0.7f);
        }
    }
}

// ---- the frame ----
void actors3dBuild(const C3State* s, const C3Camera* cam) {
    S3 = s;
    readyCalls = 0;
    voxFrame(cam->eye);

    // you
    float moved;
    bool newSwing = c3p.swing > you.lastSwing;
    you.lastSwing = c3p.swing;
    walkerStep(&you, c3p.x, c3p.z, c3p.yaw, newSwing, &moved);
    Miner3dPose pose;
    memset(&pose, 0, sizeof pose);
    pose.x = c3p.x; pose.y = c3p.y + cart3dLift(0); pose.z = c3p.z; pose.yaw = you.yaw;   // riding: stands in the Mine Cart
    pose.walk = c3p.walk; pose.stride = c3p.riding ? 0 : you.stride; pose.air = !c3p.ground;
    pose.swing = you.swing;
    memcpy(pose.look, lookYou, sizeof pose.look);
    pose.headPitch = c3p.pitch * 0.5f;
    pose.frame = s->frame;
    c3pLight(c3p.x, c3p.y + 0.9f, c3p.z, 1.0f, pose.light);
    float ex = cam->eye[0] - c3p.x, ey = cam->eye[1] - (c3p.y + 1.35f), ez = cam->eye[2] - c3p.z;
    bool camAtYou = ex * ex + ey * ey + ez * ez < 0.8f * 0.8f;     // not the fishing camera
    // the whole miner when the camera is behind you, or somewhere else entirely
    // (fishing in first person moves the camera over your shoulder: you must still show)
    if ((c3p.thirdPerson && c3p.camDist > 0.6f) || (!c3p.thirdPerson && !camAtYou)) actors3dDrawMiner(&pose, cam->eye);
    else if (!c3p.thirdPerson && camAtYou && !c3p.riding && lookYou[3] >= 0) {
        // first person: your right arm and pickaxe in the corner of the screen
        MinerModel* M = minerFor(lookYou);
        VoxXf base; voxXfIdent(&base);
        voxXfTrans(&base, cam->eye[0], cam->eye[1], cam->eye[2]);
        voxXfRotY(&base, cam->yaw); voxXfRotX(&base, cam->pitch);
        voxXfTrans(&base, 0.30f, -0.34f, -0.42f);
        voxXfRotY(&base, 0.25f);
        voxXfScale(&base, PX * 0.6f);
        voxXfTrans(&base, -4.0f, -12.5f, 0);
        Miner3dPose vp = pose;
        vp.stride = 0;
        vp.headPitch = 0;
        float bobv = sinf(c3p.walk * 6.9f) * 0.012f * you.stride;
        base.t[1] += bobv;
        minerDraw(M, &vp, &base, true);
    }

    // co-op teammates (up to 3), each in their own Wardrobe look
    for (int i = 0; i < C3_MATES; i++) {
        const C3Mate* m = &s->mate[i];
        Walker* w = &mate[i];
        if (!m->on) { w->init = false; continue; }
        int anim = m->anim & 3;
        bool ns = (anim == 2 && w->lastSwing != 2);
        w->lastSwing = anim;
        walkerStep(w, m->x, m->z, m->yaw, ns, &moved);
        static float mateWalk[C3_MATES];
        mateWalk[i] += moved;
        float dx = m->x - cam->eye[0], dz = m->z - cam->eye[2];
        if (dx * dx + dz * dz < (cam->fogFar + 3) * (cam->fogFar + 3)) {
            Miner3dPose mp;
            memset(&mp, 0, sizeof mp);
            mp.x = m->x; mp.y = m->riding ? cart3dLift(1) : 0.0f; mp.z = m->z; mp.yaw = w->yaw;   // riding the Mine Cart: up in it
            mp.walk = mateWalk[i]; mp.stride = m->riding ? 0 : w->stride; mp.swing = w->swing;
            memcpy(mp.look, m->look, sizeof mp.look);
            mp.frame = s->frame + 50 + i * 23;
            c3pLight(mp.x, 0.9f, mp.z, 1.0f, mp.light);
            actors3dDrawMiner(&mp, cam->eye);
        }
    }

    petsUpdate(s, cam);
    voxFrame(cam->eye);
    sparksTickDraw();
}
