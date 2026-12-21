// The 3D Rebirth Room. See room3d.h for the layout and the 2D design it follows.
#include "room3d.h"
#include "rebmods.h"
#include "cave3d.h"
#include "portals3d.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>

#ifndef M_PI
#define M_PI 3.14159265358979f
#endif

// ===================================================================
//  Layout (room coordinates: door wall at z = 0, the hall runs to -z)
// ===================================================================
#define W          R3_HALF_W
#define LEN        R3_LEN
#define HGT        R3_HEIGHT
#define CARPET_HW  1.4f
#define DAIS1_Z    (-20.6f)          // front of the lower step
#define DAIS2_Z    (-21.4f)          // front of the upper step
#define DAIS1_HW   4.6f
#define DAIS2_HW   3.8f
#define STEP_H     0.35f
#define GUIDE_Z    (-23.3f)
#define GUIDE_Y    (STEP_H * 2)
#define CIRCLE_Z   (-16.0f)
#define CIRCLE_R   3.0f
#define HOLE_HW    2.0f              // the opening in the ceiling over the rune circle
#define SKY_UP     1.3f              // how far above the ceiling the night sky is
#define PILLAR_X   4.1f
#define PLINTH_HW  0.62f
#define PORTAL_Y   1.75f
#define PORTAL_R   1.3f
#define ALTAR_X    (-5.2f)           // the Star Altar (chase #50): against the left wall under the banner
#define ALTAR_Z    (-10.25f)
#define ALTAR_TOP  1.33f
static const float PILLAR_Z[4] = { -3.5f, -8.0f, -12.5f, -17.5f };

typedef struct { float x, y, z, nx, nz; } WallThing;
static const WallThing TORCH[8] = {
    { -W, 2.5f, -5.75f, 1, 0 }, { -W, 2.5f, -15.0f, 1, 0 }, { W, 2.5f, -5.75f, -1, 0 }, { W, 2.5f, -15.0f, -1, 0 },
    { -5.0f, 2.5f, -LEN, 0, 1 }, { 5.0f, 2.5f, -LEN, 0, 1 },
    { -2.75f, 2.3f, 0.0f, 0, -1 }, { 2.75f, 2.3f, 0.0f, 0, -1 },
};
static const WallThing BANNER[4] = {
    { -W, 6.55f, -10.25f, 1, 0 }, { W, 6.55f, -10.25f, -1, 0 }, { -3.1f, 6.7f, -LEN, 0, 1 }, { 3.1f, 6.7f, -LEN, 0, 1 },
};

// ===================================================================
//  Small helpers
// ===================================================================
static float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static unsigned hash32(unsigned n) {
    n = (n << 13) ^ n;
    return (n * (n * n * 15731u + 789221u) + 1376312589u) & 0x7fffffffu;
}
static float hashf(unsigned n) { return (float)(hash32(n) % 10000) / 10000.0f; }
static float lx(float x) { return x - R3_ORIGIN_X; }      // world -> room
static float lz(float z) { return z - R3_ORIGIN_Z; }

// ===================================================================
//  Frame state from main.c
// ===================================================================
static int   talk, fxT;
static int   altarMod = -1;        // the modifier whose emblem floats over the Star Altar (-1 none)
static int   frame;
static float camEye[3], camRX = 1, camRZ = 0;            // camera position (room coords) and right vector
static float guideYaw, guideArm, guideArms;              // the guide turns to you and gestures
void r3SetState(int talkState, int rebirthFx) { talk = talkState; fxT = rebirthFx; }
void r3SetAltarEmblem(int mod) { altarMod = mod; }

// ===================================================================
//  Player placement, collision, spots
// ===================================================================
void r3StartPos(float* x, float* z, float* yaw) {
    *x = R3_ORIGIN_X; *z = R3_ORIGIN_Z - 2.2f; *yaw = 0.0f;          // yaw 0 looks toward -z: at the guide
}
static bool solidLocal(float x, float z) {
    if (fabsf(x) > W - 0.05f || z > -0.05f || z < -LEN + 0.05f) return true;
    if (fabsf(x) < DAIS1_HW && z < DAIS1_Z) return true;               // the dais
    if (x < ALTAR_X + 0.9f && fabsf(z - ALTAR_Z) < 0.95f) return true;  // the Star Altar
    for (int i = 0; i < 4; i++)
        if (fabsf(fabsf(x) - PILLAR_X) < PLINTH_HW && fabsf(z - PILLAR_Z[i]) < PLINTH_HW) return true;
    return false;
}
bool r3Solid(float x, float z) { return solidLocal(lx(x), lz(z)); }
bool r3CamSolid(float x, float y, float z) {
    x = lx(x); z = lz(z);
    if (y < 0.15f || y > HGT - 0.2f || fabsf(x) > W - 0.2f || z > -0.2f || z < -LEN + 0.2f) return true;
    if (fabsf(x) < DAIS1_HW + 0.1f && z < DAIS1_Z + 0.1f && y < GUIDE_Y + 0.2f) return true;
    if (x < ALTAR_X + 0.95f && fabsf(z - ALTAR_Z) < 1.0f && y < 2.3f) return true;
    for (int i = 0; i < 4; i++)
        if (fabsf(fabsf(x) - PILLAR_X) < 0.55f && fabsf(z - PILLAR_Z[i]) < 0.55f && y < 5.7f) return true;
    return false;
}
bool r3InPortal(float x, float z) { return fabsf(lx(x)) < 1.0f && lz(z) > -0.6f; }
int r3Spot(float x, float z) {
    x = lx(x); z = lz(z);
    if (z < -17.6f && fabsf(x) < 3.6f) return R3_SPOT_GUIDE;
    if (z > -2.8f && fabsf(x) < 2.2f) return R3_SPOT_DOOR;
    if (x < -2.9f && fabsf(z - ALTAR_Z) < 1.9f) return R3_SPOT_ALTAR;
    return R3_SPOT_NONE;
}
void r3SpotLabel(int spot, float out[3]) {
    out[0] = R3_ORIGIN_X;
    if (spot == R3_SPOT_GUIDE) { out[1] = GUIDE_Y + 3.7f; out[2] = R3_ORIGIN_Z + GUIDE_Z; }
    else if (spot == R3_SPOT_ALTAR) { out[0] = R3_ORIGIN_X + ALTAR_X + 0.3f; out[1] = 2.75f; out[2] = R3_ORIGIN_Z + ALTAR_Z; }
    else                       { out[1] = PORTAL_Y + PORTAL_R + 0.75f; out[2] = R3_ORIGIN_Z - 0.3f; }
}
void r3Fog(float col[3], float* fogNear, float* fogFar) {
    col[0] = 0.035f; col[1] = 0.02f; col[2] = 0.065f;
    *fogNear = 13.0f; *fogFar = 48.0f;
}

// ===================================================================
//  Lighting: torches (warm), star braziers on the pillars (violet),
//  the rune circle, the light from the ceiling opening, the guide, the portal
// ===================================================================
typedef struct { float x, y, z, r2, c[3]; } Lamp;
static Lamp lamps[24];
static int  nLamps;
static void initLamps(void) {
    nLamps = 0;
    for (int i = 0; i < 8; i++) {
        Lamp* l = &lamps[nLamps++];
        l->x = TORCH[i].x + TORCH[i].nx * 0.45f; l->y = TORCH[i].y + 0.5f; l->z = TORCH[i].z + TORCH[i].nz * 0.45f;
        l->r2 = 24.0f; l->c[0] = 1.05f; l->c[1] = 0.62f; l->c[2] = 0.30f;
    }
    for (int s = 0; s < 2; s++)
        for (int i = 0; i < 4; i++) {
            Lamp* l = &lamps[nLamps++];
            l->x = s ? PILLAR_X : -PILLAR_X; l->y = 5.7f; l->z = PILLAR_Z[i];
            l->r2 = 13.0f; l->c[0] = 0.55f; l->c[1] = 0.30f; l->c[2] = 0.95f;
        }
    Lamp* al = &lamps[nLamps++];                                       // the Star Altar's crystal
    al->x = ALTAR_X + 0.3f; al->y = 1.9f; al->z = ALTAR_Z; al->r2 = 9.0f;
    al->c[0] = 0.55f; al->c[1] = 0.4f; al->c[2] = 1.0f;
    Lamp L[4] = {
        { 0, 0.5f, CIRCLE_Z, 20.0f, { 0.50f, 0.24f, 0.90f } },          // rune circle
        { 0, 4.0f, CIRCLE_Z, 30.0f, { 0.26f, 0.24f, 0.42f } },          // starlight through the ceiling
        { 0, 1.8f, GUIDE_Z + 0.8f, 16.0f, { 0.50f, 0.30f, 0.85f } },    // the guide's aura
        { 0, PORTAL_Y, -0.4f, 13.0f, { 0.50f, 0.25f, 0.85f } },         // the exit portal
    };
    for (int i = 0; i < 4; i++) lamps[nLamps++] = L[i];
}
static void lightLocal(float x, float y, float z, float shade, float out[3]) {
    float l[3] = { 0.62f, 0.54f, 0.74f };                               // dim violet ambient (the 2D room's palette)
    for (int i = 0; i < nLamps; i++) {
        const Lamp* p = &lamps[i];
        float dz = z - p->z;
        if (dz * dz > p->r2) continue;
        float dx = x - p->x, dy = y - p->y;
        float d2 = dx * dx + dy * dy + dz * dz;
        if (d2 >= p->r2) continue;
        float a = 1.0f - d2 / p->r2;
        a *= a;
        l[0] += a * p->c[0]; l[1] += a * p->c[1]; l[2] += a * p->c[2];
    }
    float top = clampf((y - 4.5f) / 3.0f, 0, 1);                        // darker up in the rafters
    for (int i = 0; i < 3; i++) {
        float v = l[i] * shade * (1.0f - 0.35f * top);
        out[i] = v > 1.45f ? 1.45f : v;
    }
}
void r3Light(float x, float y, float z, float shade, float out[3]) {
    if (nLamps == 0) initLamps();
    lightLocal(lx(x), y, lz(z), shade, out);
}

// ===================================================================
//  Batches
// ===================================================================
static Vtx3* buf[R3B_NUM];
static int   cnt[R3B_NUM];
static Batch3 bat[R3B_NUM];
static const int CAP[R3B_NUM] = { R3_CAP_STATIC, R3_CAP_DYNAMIC, R3_CAP_GLOW };
static int   staticVer;
static bool  staticBuilt;

Batch3* r3Batch(int which) { bat[which].v = buf[which]; bat[which].n = cnt[which]; return &bat[which]; }
int r3StaticVersion(void) { return staticVer; }

// one quad in room coordinates; c = per-corner colors
static void quadC(int b, const float p[4][3], const float uv[4][2], const float c[4][3]) {
    if (!buf[b] || cnt[b] + 4 > 4 * CAP[b]) return;
    Vtx3* v = &buf[b][cnt[b]];
    for (int i = 0; i < 4; i++) {
        v[i].x = p[i][0] + R3_ORIGIN_X; v[i].y = p[i][1]; v[i].z = p[i][2] + R3_ORIGIN_Z;
        v[i].u = uv[i][0]; v[i].v = uv[i][1];
        v[i].r = c[i][0]; v[i].g = c[i][1]; v[i].b = c[i][2];
    }
    cnt[b] += 4;
}
// a face: o = top-left corner, U = right edge, V = down edge; lit (col == NULL) or fixed color
static void faceUV(int b, const float o[3], const float U[3], const float V[3],
                   float u0, float v0, float u1, float v1, float shade, const float* col, const float* tint) {
    float p[4][3], uv[4][2], c[4][3];
    for (int i = 0; i < 3; i++) {
        p[0][i] = o[i]; p[1][i] = o[i] + U[i]; p[2][i] = o[i] + U[i] + V[i]; p[3][i] = o[i] + V[i];
    }
    uv[0][0] = u0; uv[0][1] = v0; uv[1][0] = u1; uv[1][1] = v0;
    uv[2][0] = u1; uv[2][1] = v1; uv[3][0] = u0; uv[3][1] = v1;
    for (int k = 0; k < 4; k++) {
        if (col) { c[k][0] = col[0]; c[k][1] = col[1]; c[k][2] = col[2]; }
        else lightLocal(p[k][0], p[k][1], p[k][2], shade, c[k]);
        if (tint) { c[k][0] *= tint[0]; c[k][1] *= tint[1]; c[k][2] *= tint[2]; }
    }
    quadC(b, p, uv, c);
}
// tile rectangle in the atlas
typedef struct { int x, y, w, h; } Tile;
static void tileUV(Tile t, float a0, float b0, float a1, float b1, float* u0, float* v0, float* u1, float* v1) {
    // a, b = 0..1 inside the tile (a across, b down)
    const float s = 1.0f / R3_ATLAS, in = 0.04f;
    float x0 = t.x + in + (t.w - 2 * in) * a0, x1 = t.x + in + (t.w - 2 * in) * a1;
    float y0 = t.y + in + (t.h - 2 * in) * b0, y1 = t.y + in + (t.h - 2 * in) * b1;
    *u0 = x0 * s; *u1 = x1 * s; *v0 = 1.0f - y0 * s; *v1 = 1.0f - y1 * s;
}
// A big face covered by a repeating atlas tile (repU x repV units per repeat), cut into
// pieces of at most step units (fine enough for the per-vertex lighting).
static void tiled(int b, const float o[3], const float U[3], const float V[3], Tile t, float repU, float repV,
                  float step, float shade, const float* col, const float* tint) {
    float lu = sqrtf(U[0] * U[0] + U[1] * U[1] + U[2] * U[2]), lv = sqrtf(V[0] * V[0] + V[1] * V[1] + V[2] * V[2]);
    if (lu < 1e-4f || lv < 1e-4f) return;
    for (float a = 0; a < lu - 1e-3f; ) {
        float ra = fmodf(a, repU);
        if (repU - ra < 1e-3f) ra = 0;
        float na = a + fminf(step, fminf(repU - ra, lu - a));
        for (float bb = 0; bb < lv - 1e-3f; ) {
            float rb = fmodf(bb, repV);
            if (repV - rb < 1e-3f) rb = 0;
            float nb = bb + fminf(step, fminf(repV - rb, lv - bb));
            float so[3], sU[3], sV[3];
            for (int k = 0; k < 3; k++) {
                so[k] = o[k] + U[k] * (a / lu) + V[k] * (bb / lv);
                sU[k] = U[k] * ((na - a) / lu); sV[k] = V[k] * ((nb - bb) / lv);
            }
            float u0, v0, u1, v1;
            tileUV(t, ra / repU, rb / repV, (ra + (na - a)) / repU, (rb + (nb - bb)) / repV, &u0, &v0, &u1, &v1);
            faceUV(b, so, sU, sV, u0, v0, u1, v1, shade, col, tint);
            bb = nb;
        }
        a = na;
    }
}
static const Tile T_WALL = { R3T_WALL_X, R3T_WALL_Y, 64, 64 }, T_FLOOR = { R3T_FLOOR_X, R3T_FLOOR_Y, 64, 64 },
                  T_CARPET = { R3T_CARPET_X, R3T_CARPET_Y, 32, 32 }, T_FLUTE = { R3T_FLUTE_X, R3T_FLUTE_Y, 32, 64 },
                  T_STONE = { R3T_STONE_X, R3T_STONE_Y, 32, 32 }, T_DAIS = { R3T_DAIS_X, R3T_DAIS_Y, 32, 32 },
                  T_RUNE[4] = { { R3T_RUNES_X, R3T_RUNES_Y, 8, 16 }, { R3T_RUNES_X + 8, R3T_RUNES_Y, 8, 16 },
                                { R3T_RUNES_X + 16, R3T_RUNES_Y, 8, 16 }, { R3T_RUNES_X + 24, R3T_RUNES_Y, 8, 16 } },
                  T_SKY = { R3T_SKY_X, R3T_SKY_Y, 32, 32 }, T_WHITE = { R3T_WHITE_X + 4, R3T_WHITE_Y + 4, 8, 8 },
                  T_STAR = { R3T_STAR_X, R3T_STAR_Y, 16, 16 }, T_BANNER = { R3T_BANNER_X, R3T_BANNER_Y, 32, 96 },
                  T_DIAMOND = { R3T_DIAMOND_X, R3T_DIAMOND_Y, 16, 32 }, T_SHAFT = { R3T_SHAFT_X, R3T_SHAFT_Y, 16, 64 },
                  T_CIRCLE = { R3T_CIRCLE_X, R3T_CIRCLE_Y, 64, 64 },
                  T_CGLOW = { R3T_CGLOW_X, R3T_CGLOW_Y, 64, 64 }, T_ROBE = { R3T_ROBE_X, R3T_ROBE_Y, 32, 32 },
                  T_HEM = { R3T_HEM_X, R3T_HEM_Y, 32, 16 }, T_GLOW = { R3T_GLOW_X, R3T_GLOW_Y, 32, 32 },
                  T_MIST = { R3T_MIST_X, R3T_MIST_Y, 48, 16 };
static Tile flameTile(bool purple, int f) { Tile t = { (purple ? R3T_FLAMEP_X : R3T_FLAMEO_X) + (f % 3) * 16, R3T_FLAMEO_Y, 16, 24 }; return t; }

// whole-tile face
static void faceT(int b, const float o[3], const float U[3], const float V[3], Tile t, float shade, const float* col, const float* tint) {
    float u0, v0, u1, v1;
    tileUV(t, 0, 0, 1, 1, &u0, &v0, &u1, &v1);
    faceUV(b, o, U, V, u0, v0, u1, v1, shade, col, tint);
}

// Axis-aligned box with a repeating tile (rep = units per repeat). col = fixed color (emissive), tint multiplies the light.
static const float FSH[6] = { 0.80f, 0.70f, 0.88f, 0.84f, 1.0f, 0.55f };   // +z, -z, +x, -x, top, bottom
static void boxT(int b, float x0, float y0, float z0, float x1, float y1, float z1, Tile t, float rep, const float* col, const float* tint) {
    float sx = x1 - x0, sy = y1 - y0, sz = z1 - z0;
    float O[6][3] = { { x0, y1, z1 }, { x1, y1, z0 }, { x1, y1, z1 }, { x0, y1, z0 }, { x0, y1, z0 }, { x0, y0, z1 } };
    float Us[6][3] = { { sx, 0, 0 }, { -sx, 0, 0 }, { 0, 0, -sz }, { 0, 0, sz }, { sx, 0, 0 }, { sx, 0, 0 } };
    float Vs[6][3] = { { 0, -sy, 0 }, { 0, -sy, 0 }, { 0, -sy, 0 }, { 0, -sy, 0 }, { 0, 0, sz }, { 0, 0, -sz } };
    for (int i = 0; i < 6; i++) tiled(b, O[i], Us[i], Vs[i], t, rep, rep, 1.0f, FSH[i], col, tint);
}
static void boxC(int b, float x0, float y0, float z0, float x1, float y1, float z1, const float tint[3]) {
    boxT(b, x0, y0, z0, x1, y1, z1, T_WHITE, 99.0f, NULL, tint);
}
// a tapered square beam from a to b (cross sections w0 x d0 at a, w1 x d1 at b), lit, times tint
static void beam(int b, const float A[3], const float B[3], float w0, float w1, Tile t, const float* tint, const float* col) {
    float ax[3] = { B[0] - A[0], B[1] - A[1], B[2] - A[2] };
    float len = sqrtf(ax[0] * ax[0] + ax[1] * ax[1] + ax[2] * ax[2]);
    if (len < 1e-4f) return;
    for (int i = 0; i < 3; i++) ax[i] /= len;
    float up[3] = { 0, 1, 0 };
    if (fabsf(ax[1]) > 0.9f) { up[0] = 0; up[1] = 0; up[2] = 1; }
    float s1[3] = { ax[1] * up[2] - ax[2] * up[1], ax[2] * up[0] - ax[0] * up[2], ax[0] * up[1] - ax[1] * up[0] };
    float l1 = sqrtf(s1[0] * s1[0] + s1[1] * s1[1] + s1[2] * s1[2]);
    for (int i = 0; i < 3; i++) s1[i] /= l1;
    float s2[3] = { ax[1] * s1[2] - ax[2] * s1[1], ax[2] * s1[0] - ax[0] * s1[2], ax[0] * s1[1] - ax[1] * s1[0] };
    float ca[4][3], cb[4][3];
    static const float SG[4][2] = { { -1, -1 }, { 1, -1 }, { 1, 1 }, { -1, 1 } };
    for (int k = 0; k < 4; k++)
        for (int i = 0; i < 3; i++) {
            ca[k][i] = A[i] + (s1[i] * SG[k][0] + s2[i] * SG[k][1]) * w0 * 0.5f;
            cb[k][i] = B[i] + (s1[i] * SG[k][0] + s2[i] * SG[k][1]) * w1 * 0.5f;
        }
    float u0, v0, u1, v1;
    tileUV(t, 0, 0, 1, 1, &u0, &v0, &u1, &v1);
    for (int k = 0; k < 4; k++) {
        int n = (k + 1) & 3;
        float p[4][3], uv[4][2] = { { u0, v0 }, { u1, v0 }, { u1, v1 }, { u0, v1 } }, c[4][3];
        memcpy(p[0], ca[k], 12); memcpy(p[1], ca[n], 12); memcpy(p[2], cb[n], 12); memcpy(p[3], cb[k], 12);
        float sh = 0.7f + 0.3f * (float)(k % 2);
        for (int q = 0; q < 4; q++) {
            if (col) { c[q][0] = col[0]; c[q][1] = col[1]; c[q][2] = col[2]; }
            else lightLocal(p[q][0], p[q][1], p[q][2], sh, c[q]);
            if (tint) { c[q][0] *= tint[0]; c[q][1] *= tint[1]; c[q][2] *= tint[2]; }
        }
        quadC(b, p, uv, c);
    }
    {   // end cap at b
        float p[4][3], uv[4][2] = { { u0, v0 }, { u1, v0 }, { u1, v1 }, { u0, v1 } }, c[4][3];
        for (int k = 0; k < 4; k++) memcpy(p[k], cb[k], 12);
        for (int q = 0; q < 4; q++) {
            if (col) { c[q][0] = col[0]; c[q][1] = col[1]; c[q][2] = col[2]; }
            else lightLocal(p[q][0], p[q][1], p[q][2], 0.6f, c[q]);
            if (tint) { c[q][0] *= tint[0]; c[q][1] *= tint[1]; c[q][2] *= tint[2]; }
        }
        quadC(b, p, uv, c);
    }
}
// Octagonal (n-sided) frustum around (cx, cz): radius r0 at y0, r1 at y1; tile u range per face
static void prism(int b, int n, float cx, float cz, float y0, float y1, float r0, float r1, Tile t, float ua, float ub,
                  float vrep, const float* col, const float* tint, bool capTop) {
    for (int k = 0; k < n; k++) {
        float a0 = (float)k / n * 2 * M_PI + M_PI / n, a1 = (float)(k + 1) / n * 2 * M_PI + M_PI / n;
        float p[4][3] = { { cx + sinf(a0) * r1, y1, cz + cosf(a0) * r1 }, { cx + sinf(a1) * r1, y1, cz + cosf(a1) * r1 },
                          { cx + sinf(a1) * r0, y0, cz + cosf(a1) * r0 }, { cx + sinf(a0) * r0, y0, cz + cosf(a0) * r0 } };
        float u0, v0, u1, v1;
        float vb = vrep > 0 ? (y1 - y0) / vrep : 1.0f;
        tileUV(t, ua, 0, ub, vb > 1 ? 1 : vb, &u0, &v0, &u1, &v1);
        float uv[4][2] = { { u0, v0 }, { u1, v0 }, { u1, v1 }, { u0, v1 } }, c[4][3];
        float mid = (a0 + a1) * 0.5f;
        float sh = 0.74f + 0.2f * cosf(mid - 0.6f);                     // light from the front-left
        for (int q = 0; q < 4; q++) {
            if (col) { c[q][0] = col[0]; c[q][1] = col[1]; c[q][2] = col[2]; }
            else lightLocal(p[q][0], p[q][1], p[q][2], sh, c[q]);
            if (tint) { c[q][0] *= tint[0]; c[q][1] *= tint[1]; c[q][2] *= tint[2]; }
        }
        quadC(b, p, uv, c);
        if (capTop) {
            float q4[4][3] = { { cx, y1, cz }, { cx, y1, cz }, { p[1][0], y1, p[1][2] }, { p[0][0], y1, p[0][2] } };
            float cc[4][3];
            for (int q = 0; q < 4; q++) {
                if (col) { cc[q][0] = col[0]; cc[q][1] = col[1]; cc[q][2] = col[2]; }
                else lightLocal(q4[q][0], q4[q][1], q4[q][2], 1.0f, cc[q]);
                if (tint) { cc[q][0] *= tint[0]; cc[q][1] *= tint[1]; cc[q][2] *= tint[2]; }
            }
            quadC(b, q4, uv, cc);
        }
    }
}
// camera-facing (around y) sprite, centered at x, y, z
static void sprite(int b, Tile t, float x, float y, float z, float w, float h, const float col[3], bool flip) {
    float o[3] = { x - camRX * w * 0.5f, y + h * 0.5f, z - camRZ * w * 0.5f };
    float U[3] = { camRX * w, 0, camRZ * w }, V[3] = { 0, -h, 0 };
    float u0, v0, u1, v1;
    tileUV(t, flip ? 1.f : 0.f, 0, flip ? 0.f : 1.f, 1, &u0, &v0, &u1, &v1);
    faceUV(b, o, U, V, u0, v0, u1, v1, 1.0f, col, NULL);
}
// fully camera-facing sprite (particles, glows): uses the camera's up as well
static float camUX, camUY, camUZ;
static void spriteFull(int b, Tile t, float x, float y, float z, float size, const float col[3]) {
    float h = size * 0.5f;
    float p[4][3] = {
        { x - camRX * h + camUX * h, y + camUY * h, z - camRZ * h + camUZ * h },
        { x + camRX * h + camUX * h, y + camUY * h, z + camRZ * h + camUZ * h },
        { x + camRX * h - camUX * h, y - camUY * h, z + camRZ * h - camUZ * h },
        { x - camRX * h - camUX * h, y - camUY * h, z - camRZ * h - camUZ * h } };
    float u0, v0, u1, v1;
    tileUV(t, 0, 0, 1, 1, &u0, &v0, &u1, &v1);
    float uv[4][2] = { { u0, v0 }, { u1, v0 }, { u1, v1 }, { u0, v1 } }, c[4][3];
    for (int k = 0; k < 4; k++) { c[k][0] = col[0]; c[k][1] = col[1]; c[k][2] = col[2]; }
    quadC(b, p, uv, c);
}
// flat quad on the floor (or any horizontal plane), rotated by ang around its center
static void floorQuad(int b, Tile t, float cx, float y, float cz, float hw, float hd, float ang, bool mirrorU, bool mirrorV,
                      const float* col, float shade) {
    float ca = cosf(ang), sa = sinf(ang);
    float c4[4][2] = { { -hw, -hd }, { hw, -hd }, { hw, hd }, { -hw, hd } };
    float p[4][3];
    for (int k = 0; k < 4; k++) {
        p[k][0] = cx + c4[k][0] * ca - c4[k][1] * sa;
        p[k][1] = y;
        p[k][2] = cz + c4[k][0] * sa + c4[k][1] * ca;
    }
    float u0, v0, u1, v1;
    tileUV(t, mirrorU ? 1.f : 0.f, mirrorV ? 1.f : 0.f, mirrorU ? 0.f : 1.f, mirrorV ? 0.f : 1.f, &u0, &v0, &u1, &v1);
    float uv[4][2] = { { u0, v0 }, { u1, v0 }, { u1, v1 }, { u0, v1 } }, c[4][3];
    for (int k = 0; k < 4; k++) {
        if (col) { c[k][0] = col[0]; c[k][1] = col[1]; c[k][2] = col[2]; }
        else lightLocal(p[k][0], p[k][1], p[k][2], shade, c[k]);
    }
    quadC(b, p, uv, c);
}
// triangle (as a quad with a repeated corner), fixed colors per corner
static void tri(int b, const float a[3], const float bb[3], const float c[3], const float col[3]) {
    float p[4][3], uv[4][2], cc[4][3];
    memcpy(p[0], a, 12); memcpy(p[1], bb, 12); memcpy(p[2], c, 12); memcpy(p[3], c, 12);
    float u0, v0, u1, v1;
    tileUV(T_WHITE, 0, 0, 1, 1, &u0, &v0, &u1, &v1);
    for (int k = 0; k < 4; k++) { uv[k][0] = u0; uv[k][1] = v0; cc[k][0] = col[0]; cc[k][1] = col[1]; cc[k][2] = col[2]; }
    quadC(b, p, uv, cc);
}

// ===================================================================
//  The room itself (built once: it doesn't move)
// ===================================================================
static bool inHole(float x, float z) { return fabsf(x) < HOLE_HW - 0.01f && fabsf(z - CIRCLE_Z) < HOLE_HW - 0.01f; }

static void buildShell(void) {
    const int B = R3B_STATIC;
    // floor: flagstones (not under the dais)
    for (float z = 0; z > -LEN + 0.01f; z -= 1.0f)
        for (float x = -W; x < W - 0.01f; x += 1.0f) {
            if (fabsf(x + 0.5f) < DAIS1_HW && z - 0.5f < DAIS1_Z) continue;
            float o[3] = { x, 0, z - 1.0f }, U[3] = { 1, 0, 0 }, V[3] = { 0, 0, 1 };
            float a = fmodf(x + W, 2.0f) / 2.0f, bb = fmodf(-z, 2.0f) / 2.0f;
            float u0, v0, u1, v1;
            tileUV(T_FLOOR, a, 1.0f - bb - 0.5f, a + 0.5f, 1.0f - bb, &u0, &v0, &u1, &v1);
            faceUV(B, o, U, V, u0, v0, u1, v1, 1.0f, NULL, NULL);
        }
    // side walls, back wall, door wall: stone bricks (2 x 2 units per repeat)
    {
        float o[3] = { -W, HGT, 0 }, U[3] = { 0, 0, -LEN }, V[3] = { 0, -HGT, 0 };
        tiled(B, o, U, V, T_WALL, 2.0f, 2.0f, 2.0f, 0.92f, NULL, NULL);
        float o2[3] = { W, HGT, -LEN }, U2[3] = { 0, 0, LEN };
        tiled(B, o2, U2, V, T_WALL, 2.0f, 2.0f, 2.0f, 0.86f, NULL, NULL);
        float o3[3] = { -W, HGT, -LEN }, U3[3] = { 2 * W, 0, 0 };
        tiled(B, o3, U3, V, T_WALL, 2.0f, 2.0f, 2.0f, 0.82f, NULL, NULL);
        float o4[3] = { W, HGT, 0 }, U4[3] = { -2 * W, 0, 0 };
        tiled(B, o4, U4, V, T_WALL, 2.0f, 2.0f, 2.0f, 0.82f, NULL, NULL);
    }
    // baseboard trim with violet rune studs (roomWall's trim)
    {
        float trim[3] = { 1.0f, 1.0f, 1.0f };
        boxT(B, -W, 0, -LEN, -W + 0.12f, 0.42f, 0, T_STONE, 1.0f, NULL, trim);
        boxT(B, W - 0.12f, 0, -LEN, W, 0.42f, 0, T_STONE, 1.0f, NULL, trim);
        boxT(B, -W, 0, -LEN, W, 0.42f, -LEN + 0.12f, T_STONE, 1.0f, NULL, trim);
        boxT(B, -W, 0, -0.12f, -1.7f, 0.42f, 0, T_STONE, 1.0f, NULL, trim);
        boxT(B, 1.7f, 0, -0.12f, W, 0.42f, 0, T_STONE, 1.0f, NULL, trim);
        float stud[3] = { 0.62f, 0.36f, 0.82f };
        for (float z = -0.75f; z > -LEN; z -= 1.5f) {
            boxC(B, -W + 0.12f, 0.17f, z - 0.06f, -W + 0.14f, 0.27f, z + 0.06f, stud);
            boxC(B, W - 0.14f, 0.17f, z - 0.06f, W - 0.12f, 0.27f, z + 0.06f, stud);
        }
    }
    // ceiling (dark stone) with the opening over the rune circle
    for (float z = 0; z > -LEN + 0.01f; z -= 2.0f)
        for (float x = -W; x < W - 0.01f; x += 2.0f) {
            if (inHole(x + 1.0f, z - 1.0f)) continue;
            float o[3] = { x, HGT, z - 2.0f }, U[3] = { 2, 0, 0 }, V[3] = { 0, 0, 2 };
            float dark[3] = { 0.55f, 0.5f, 0.62f };
            faceT(B, o, U, V, T_DAIS, 0.5f, NULL, dark);
        }
    // the shaft up to the night sky, and the sky
    {
        float z0 = CIRCLE_Z - HOLE_HW, z1 = CIRCLE_Z + HOLE_HW, y0 = HGT, y1 = HGT + SKY_UP;
        float a[3] = { -HOLE_HW, y1, z1 }, aU[3] = { 2 * HOLE_HW, 0, 0 }, aV[3] = { 0, y0 - y1, 0 };
        tiled(R3B_STATIC, a, aU, aV, T_WALL, 2.0f, 2.0f, 2.0f, 0.7f, NULL, NULL);
        float b2[3] = { HOLE_HW, y1, z0 }, bU[3] = { -2 * HOLE_HW, 0, 0 };
        tiled(R3B_STATIC, b2, bU, aV, T_WALL, 2.0f, 2.0f, 2.0f, 0.7f, NULL, NULL);
        float c2[3] = { -HOLE_HW, y1, z0 }, cU[3] = { 0, 0, 2 * HOLE_HW };
        tiled(R3B_STATIC, c2, cU, aV, T_WALL, 2.0f, 2.0f, 2.0f, 0.65f, NULL, NULL);
        float d2[3] = { HOLE_HW, y1, z1 }, dU[3] = { 0, 0, -2 * HOLE_HW };
        tiled(R3B_STATIC, d2, dU, aV, T_WALL, 2.0f, 2.0f, 2.0f, 0.65f, NULL, NULL);
        float so[3] = { -HOLE_HW, y1, z0 }, sU[3] = { 2 * HOLE_HW, 0, 0 }, sV[3] = { 0, 0, 2 * HOLE_HW };
        float skyCol[3] = { 1.0f, 1.0f, 1.0f };
        tiled(R3B_STATIC, so, sU, sV, T_SKY, 1.0f, 1.0f, 1.0f, 1.0f, skyCol, NULL);
        // a stone rim around the opening
        float rim[3] = { 0.9f, 0.88f, 0.95f };
        boxT(B, -HOLE_HW - 0.3f, HGT - 0.25f, z0 - 0.3f, HOLE_HW + 0.3f, HGT, z0, T_STONE, 1.0f, NULL, rim);
        boxT(B, -HOLE_HW - 0.3f, HGT - 0.25f, z1, HOLE_HW + 0.3f, HGT, z1 + 0.3f, T_STONE, 1.0f, NULL, rim);
        boxT(B, -HOLE_HW - 0.3f, HGT - 0.25f, z0, -HOLE_HW, HGT, z1, T_STONE, 1.0f, NULL, rim);
        boxT(B, HOLE_HW, HGT - 0.25f, z0, HOLE_HW + 0.3f, HGT, z1, T_STONE, 1.0f, NULL, rim);
    }
    // stone beams across the hall over the pillars (not over the opening)
    for (int i = 0; i < 3; i++)
        boxT(B, -W, HGT - 0.45f, PILLAR_Z[i] - 0.28f, W, HGT, PILLAR_Z[i] + 0.28f, T_STONE, 1.0f, NULL, NULL);
    boxT(B, -W, HGT - 0.45f, -21.8f, W, HGT, -21.25f, T_STONE, 1.0f, NULL, NULL);
}

static void buildPillar(float x, float z) {
    const int B = R3B_STATIC;
    // plinth: two steps (roomPillar)
    boxT(B, x - PLINTH_HW, 0, z - PLINTH_HW, x + PLINTH_HW, 0.24f, z + PLINTH_HW, T_STONE, 1.0f, NULL, NULL);
    float lighter[3] = { 1.1f, 1.1f, 1.12f };
    boxT(B, x - 0.52f, 0.24f, z - 0.52f, x + 0.52f, 0.44f, z + 0.52f, T_STONE, 1.0f, NULL, lighter);
    // fluted shaft: 8 sides, one flute per side
    for (int seg = 0; seg < 4; seg++) {
        float y0 = 0.44f + seg * 1.05f, y1 = y0 + 1.05f;
        prism(B, 8, x, z, y0, y1, 0.42f, 0.42f, T_FLUTE, 0.0f, 0.25f, 2.0f, NULL, NULL, false);
    }
    // grime at the foot
    float grime[3] = { 0.55f, 0.5f, 0.6f };
    prism(B, 8, x, z, 0.44f, 0.75f, 0.425f, 0.425f, T_FLUTE, 0.0f, 0.25f, 2.0f, NULL, grime, false);
    // dark band for the runes
    float band[3] = { 0.5f, 0.42f, 0.62f };
    prism(B, 8, x, z, 2.25f, 2.62f, 0.44f, 0.44f, T_STONE, 0.0f, 0.5f, 0.0f, NULL, band, false);
    // capital: necking ring, echinus, abacus
    prism(B, 8, x, z, 4.64f, 4.8f, 0.47f, 0.47f, T_STONE, 0, 0.5f, 0, NULL, lighter, false);
    boxT(B, x - 0.56f, 4.8f, z - 0.56f, x + 0.56f, 5.05f, z + 0.56f, T_STONE, 1.0f, NULL, lighter);
    boxT(B, x - 0.64f, 5.05f, z - 0.64f, x + 0.64f, 5.25f, z + 0.64f, T_STONE, 1.0f, NULL, NULL);
    // iron brazier bowl
    float iron[3] = { 0.30f, 0.28f, 0.34f };
    prism(B, 8, x, z, 5.25f, 5.5f, 0.24f, 0.4f, T_WHITE, 0, 1, 0, NULL, iron, false);
    float rimc[3] = { 0.42f, 0.40f, 0.48f };
    prism(B, 8, x, z, 5.5f, 5.56f, 0.42f, 0.42f, T_WHITE, 0, 1, 0, NULL, rimc, false);
}

static void buildTorchStatic(const WallThing* t) {
    const int B = R3B_STATIC;
    float rx = -t->nz, rz = t->nx;                                       // along the wall
    float iron[3] = { 0.22f, 0.19f, 0.27f }, ironHi[3] = { 0.36f, 0.33f, 0.42f }, wood[3] = { 0.42f, 0.27f, 0.17f };
    // wall plate
    float px0 = t->x - rx * 0.2f + t->nx * 0.0f, pz0 = t->z - rz * 0.2f;
    float px1 = t->x + rx * 0.2f + t->nx * 0.05f, pz1 = t->z + rz * 0.2f + t->nz * 0.05f;
    boxC(B, fminf(px0, px1), t->y - 0.28f, fminf(pz0, pz1), fmaxf(px0, px1), t->y + 0.22f, fmaxf(pz0, pz1), iron);
    // handle angled out from the wall, then the cup
    float A[3] = { t->x + t->nx * 0.05f, t->y - 0.12f, t->z + t->nz * 0.05f };
    float Bp[3] = { t->x + t->nx * 0.42f, t->y + 0.34f, t->z + t->nz * 0.42f };
    beam(B, A, Bp, 0.08f, 0.1f, T_WHITE, wood, NULL);
    float C0[3] = { Bp[0], Bp[1] - 0.02f, Bp[2] }, C1[3] = { Bp[0], Bp[1] + 0.12f, Bp[2] };
    beam(B, C0, C1, 0.16f, 0.24f, T_WHITE, ironHi, NULL);
}

static void buildBanner(const WallThing* t, float w, float h) {
    float rx = -t->nz, rz = t->nx;
    float o[3] = { t->x + t->nx * 0.04f - rx * w * 0.5f, t->y, t->z + t->nz * 0.04f - rz * w * 0.5f };
    float U[3] = { rx * w, 0, rz * w }, V[3] = { 0, -h, 0 };
    faceT(R3B_STATIC, o, U, V, T_BANNER, 0.95f, NULL, NULL);
    // the gold rod pokes out a little past the cloth
    float gold[3] = { 0.95f, 0.78f, 0.38f };
    float A[3] = { t->x + t->nx * 0.08f - rx * (w * 0.5f + 0.1f), t->y - 0.04f, t->z + t->nz * 0.08f - rz * (w * 0.5f + 0.1f) };
    float Bq[3] = { t->x + t->nx * 0.08f + rx * (w * 0.5f + 0.1f), t->y - 0.04f, t->z + t->nz * 0.08f + rz * (w * 0.5f + 0.1f) };
    beam(R3B_STATIC, A, Bq, 0.07f, 0.07f, T_WHITE, gold, NULL);
}

static void buildDais(void) {
    const int B = R3B_STATIC;
    boxT(B, -DAIS1_HW, 0, -LEN, DAIS1_HW, STEP_H, DAIS1_Z, T_DAIS, 1.0f, NULL, NULL);
    float lighter[3] = { 1.15f, 1.12f, 1.18f };
    boxT(B, -DAIS2_HW, STEP_H, -LEN, DAIS2_HW, GUIDE_Y, DAIS2_Z, T_DAIS, 1.0f, NULL, lighter);
    // the red carpet: from the door to the circle, the circle to the dais, then up the steps
    float yC = 0.02f;
    float o1[3] = { -CARPET_HW, yC, -CIRCLE_R + CIRCLE_Z + 0.0f }, U1[3] = { 2 * CARPET_HW, 0, 0 }, V1[3] = { 0, 0, -(CIRCLE_Z + CIRCLE_R) + 0.02f };
    o1[2] = CIRCLE_Z + CIRCLE_R - 0.3f; V1[2] = -0.02f - o1[2];                       // door -> circle (runs under its lip)
    {
        float o[3] = { -CARPET_HW, yC, -0.02f }, U[3] = { 2 * CARPET_HW, 0, 0 }, V[3] = { 0, 0, (CIRCLE_Z + CIRCLE_R - 0.3f) + 0.02f };
        // texture runs along -z: flip so the tile's rows go down the hall
        tiled(B, o, U, V, T_CARPET, 2 * CARPET_HW, 2 * CARPET_HW, 1.0f, 1.0f, NULL, NULL);
    }
    {
        float o[3] = { -CARPET_HW, yC, CIRCLE_Z - CIRCLE_R + 0.3f }, U[3] = { 2 * CARPET_HW, 0, 0 }, V[3] = { 0, 0, DAIS1_Z - (CIRCLE_Z - CIRCLE_R + 0.3f) };
        tiled(B, o, U, V, T_CARPET, 2 * CARPET_HW, 2 * CARPET_HW, 1.0f, 1.0f, NULL, NULL);
    }
    (void)o1; (void)U1; (void)V1;
    {   // up the steps
        float a[3] = { -CARPET_HW, STEP_H, DAIS1_Z + 0.02f }, aU[3] = { 2 * CARPET_HW, 0, 0 }, aV[3] = { 0, -STEP_H, 0 };
        tiled(B, a, aU, aV, T_CARPET, 2 * CARPET_HW, 2 * CARPET_HW, 1.0f, 0.8f, NULL, NULL);
        float b[3] = { -CARPET_HW, STEP_H + 0.02f, DAIS2_Z }, bV[3] = { 0, 0, DAIS1_Z - DAIS2_Z };
        tiled(B, b, aU, bV, T_CARPET, 2 * CARPET_HW, 2 * CARPET_HW, 1.0f, 1.0f, NULL, NULL);
        float c[3] = { -CARPET_HW, GUIDE_Y, DAIS2_Z + 0.02f };
        tiled(B, c, aU, aV, T_CARPET, 2 * CARPET_HW, 2 * CARPET_HW, 1.0f, 0.8f, NULL, NULL);
        float d[3] = { -CARPET_HW, GUIDE_Y + 0.02f, GUIDE_Z + 0.2f }, dV[3] = { 0, 0, DAIS2_Z - (GUIDE_Z + 0.2f) };
        tiled(B, d, aU, dV, T_CARPET, 2 * CARPET_HW, 2 * CARPET_HW, 1.0f, 1.0f, NULL, NULL);
    }
    // the rune circle's stone (lit like the floor); its glowing rings are drawn every frame
    for (int q = 0; q < 4; q++) {
        float sx = (q & 1) ? 1.f : -1.f, sz = (q & 2) ? 1.f : -1.f;
        floorQuad(B, T_CIRCLE, sx * CIRCLE_R * 0.5f, 0.03f, CIRCLE_Z + sz * CIRCLE_R * 0.5f, CIRCLE_R * 0.5f, CIRCLE_R * 0.5f, 0,
                  sx < 0, sz < 0, NULL, 1.0f);
    }
    // the arch behind the guide: a tall niche opening onto the night sky
    {
        float z = -LEN + 0.02f, hw = 1.5f, y0 = GUIDE_Y, y1 = GUIDE_Y + 4.6f;
        float skyCol[3] = { 0.95f, 0.95f, 1.0f };
        float o[3] = { -hw, y1, z }, U[3] = { 2 * hw, 0, 0 }, V[3] = { 0, y0 - y1, 0 };
        tiled(B, o, U, V, T_SKY, 1.0f, 1.0f, 1.0f, 1.0f, skyCol, NULL);
        // stepped (pixel) arch top
        for (int k = 0; k < 4; k++) {
            float w = hw * (1.0f - k * 0.22f);
            float o2[3] = { -w, y1 + 0.25f * (k + 1), z }, U2[3] = { 2 * w, 0, 0 }, V2[3] = { 0, -0.25f, 0 };
            tiled(B, o2, U2, V2, T_SKY, 1.0f, 1.0f, 1.0f, 1.0f, skyCol, NULL);
        }
        float fr[3] = { 1.05f, 1.02f, 1.1f };
        boxT(B, -hw - 0.3f, y0, z, -hw, y1 + 0.3f, z + 0.25f, T_STONE, 1.0f, NULL, fr);
        boxT(B, hw, y0, z, hw + 0.3f, y1 + 0.3f, z + 0.25f, T_STONE, 1.0f, NULL, fr);
        for (int k = 0; k < 4; k++) {
            float w = hw * (1.0f - k * 0.22f);
            float wn = hw * (1.0f - (k + 1) * 0.22f);
            float yy = y1 + 0.25f * (k + 1);
            boxT(B, -w - 0.3f, yy - 0.25f, z, -wn, yy + 0.05f, z + 0.25f, T_STONE, 1.0f, NULL, fr);
            boxT(B, wn, yy - 0.25f, z, w + 0.3f, yy + 0.05f, z + 0.25f, T_STONE, 1.0f, NULL, fr);
        }
        boxT(B, -hw * 0.12f - 0.3f, y1 + 1.0f, z, hw * 0.12f + 0.3f, y1 + 1.3f, z + 0.25f, T_STONE, 1.0f, NULL, fr);
    }
    // the exit portal's stone ring on the door wall
    for (int k = 0; k < 16; k++) {
        float a0 = k * (2 * M_PI / 16), a1 = (k + 1) * (2 * M_PI / 16);
        float r0 = PORTAL_R, r1 = PORTAL_R + 0.28f;
        float p[4][3] = { { sinf(a0) * r1, PORTAL_Y + cosf(a0) * r1, -0.56f }, { sinf(a1) * r1, PORTAL_Y + cosf(a1) * r1, -0.56f },
                          { sinf(a1) * r0, PORTAL_Y + cosf(a1) * r0, -0.56f }, { sinf(a0) * r0, PORTAL_Y + cosf(a0) * r0, -0.56f } };
        float u0, v0, u1, v1;
        tileUV(T_STONE, 0, 0, 1, 0.3f, &u0, &v0, &u1, &v1);
        float uv[4][2] = { { u0, v0 }, { u1, v0 }, { u1, v1 }, { u0, v1 } }, c[4][3];
        for (int q = 0; q < 4; q++) lightLocal(p[q][0], p[q][1], p[q][2], 0.95f, c[q]);
        quadC(B, p, uv, c);
        // ring thickness (outer edge)
        float e[4][3] = { { sinf(a0) * r1, PORTAL_Y + cosf(a0) * r1, -0.56f }, { sinf(a1) * r1, PORTAL_Y + cosf(a1) * r1, -0.56f },
                          { sinf(a1) * r1, PORTAL_Y + cosf(a1) * r1, 0 }, { sinf(a0) * r1, PORTAL_Y + cosf(a0) * r1, 0 } };
        for (int q = 0; q < 4; q++) lightLocal(e[q][0], e[q][1], e[q][2], 0.7f, c[q]);
        quadC(B, e, uv, c);
    }
    // its base: two stone steps
    boxT(B, -1.9f, 0, -0.85f, 1.9f, 0.12f, 0, T_STONE, 1.0f, NULL, NULL);
}

// The Star Altar (chase #50): a carved stone pedestal on two steps, fluted like the
// pillars, a glowing rune band, a wide bowl with a gold rim and four gold claws
// holding up a floating star crystal (drawn every frame in buildAltarFx)
static void buildAltar(void) {
    const int B = R3B_STATIC;
    const float x = ALTAR_X, z = ALTAR_Z;
    float lighter[3] = { 1.12f, 1.1f, 1.15f }, gold[3] = { 1.2f, 0.9f, 0.34f }, goldD[3] = { 0.7f, 0.5f, 0.18f };
    boxT(B, x - 0.8f, 0, z - 0.95f, x + 0.85f, 0.2f, z + 0.95f, T_DAIS, 1.0f, NULL, NULL);              // steps
    boxT(B, x - 0.7f, 0.2f, z - 0.78f, x + 0.68f, 0.38f, z + 0.78f, T_STONE, 1.0f, NULL, lighter);
    prism(B, 8, x, z, 0.38f, 0.5f, 0.62f, 0.56f, T_STONE, 0, 0.5f, 0, NULL, lighter, false);            // foot moulding
    for (int seg = 0; seg < 2; seg++)                                                                 // fluted body
        prism(B, 8, x, z, 0.5f + seg * 0.31f, 0.81f + seg * 0.31f, 0.44f, 0.44f, T_FLUTE, 0.0f, 0.25f, 2.0f, NULL, NULL, false);
    float band[3] = { 0.5f, 0.42f, 0.62f };
    prism(B, 8, x, z, 0.66f, 0.84f, 0.46f, 0.46f, T_STONE, 0.0f, 0.5f, 0.0f, NULL, band, false);       // the rune band
    prism(B, 8, x, z, 1.12f, 1.2f, 0.46f, 0.5f, T_STONE, 0, 0.5f, 0, NULL, lighter, false);           // neck
    prism(B, 8, x, z, 1.2f, 1.3f, 0.52f, 0.76f, T_STONE, 0, 0.5f, 0, NULL, NULL, true);              // the bowl
    prism(B, 8, x, z, 1.29f, ALTAR_TOP, 0.79f, 0.79f, T_WHITE, 0, 1, 0, NULL, gold, false);           // gold rim
    prism(B, 8, x, z, 1.3f, 1.31f, 0.0f, 0.7f, T_WHITE, 0, 1, 0, NULL, goldD, false);                 // the bowl's inside (dark gold)
    for (int k = 0; k < 4; k++) {                                                                    // four gold claws
        float a = k * M_PI * 0.5f + M_PI * 0.25f;
        float A[3] = { x + sinf(a) * 0.7f, ALTAR_TOP, z + cosf(a) * 0.7f };
        float M[3] = { x + sinf(a) * 0.62f, ALTAR_TOP + 0.32f, z + cosf(a) * 0.62f };
        float T[3] = { x + sinf(a) * 0.24f, ALTAR_TOP + 0.56f, z + cosf(a) * 0.24f };
        beam(B, A, M, 0.08f, 0.07f, T_WHITE, gold, NULL);
        beam(B, M, T, 0.07f, 0.04f, T_WHITE, gold, NULL);
    }
}

static void buildStatic(void) {
    if (!buf[0])
        for (int b = 0; b < R3B_NUM; b++) buf[b] = (Vtx3*)malloc(sizeof(Vtx3) * 4 * CAP[b]);
    if (nLamps == 0) initLamps();
    cnt[R3B_STATIC] = 0;
    buildShell();
    for (int i = 0; i < 4; i++) { buildPillar(-PILLAR_X, PILLAR_Z[i]); buildPillar(PILLAR_X, PILLAR_Z[i]); }
    for (int i = 0; i < 8; i++) buildTorchStatic(&TORCH[i]);
    for (int i = 0; i < 4; i++) buildBanner(&BANNER[i], i < 2 ? 1.0f : 1.2f, i < 2 ? 3.0f : 3.6f);
    buildDais();
    buildAltar();
    staticBuilt = true;
    staticVer++;
}

// ===================================================================
//  Things that move (every frame)
// ===================================================================
static float pulse(float speed, float phase) { return 0.5f + 0.5f * sinf(frame * speed + phase); }

static void buildFlames(void) {
    // wall torches: flickering orange flames + a warm halo
    for (int i = 0; i < 8; i++) {
        const WallThing* t = &TORCH[i];
        float x = t->x + t->nx * 0.42f, y = t->y + 0.62f, z = t->z + t->nz * 0.42f;
        int f = (frame / 5 + i) % 3;
        float c[3] = { 1.0f, 1.0f, 1.0f };
        sprite(R3B_DYNAMIC, flameTile(false, f), x, y, z, 0.3f, 0.45f, c, (i & 1) != 0);
        float g = 0.32f + 0.06f * sinf(frame * 0.3f + i * 2.1f);
        float gc[3] = { g * 1.0f, g * 0.55f, g * 0.22f };
        spriteFull(R3B_GLOW, T_GLOW, x, y - 0.02f, z, 1.5f, gc);
    }
    // star braziers on the pillars: violet starfire, rising star motes
    for (int s = 0; s < 2; s++)
        for (int i = 0; i < 4; i++) {
            int idx = s * 4 + i;
            float x = s ? PILLAR_X : -PILLAR_X, z = PILLAR_Z[i], y = 5.56f;
            float em = 0.75f + 0.25f * sinf(frame * 0.09f + idx);
            float ember[3] = { 0.8f * em, 0.45f * em, 1.25f * em };
            floorQuad(R3B_DYNAMIC, T_WHITE, x, y - 0.03f, z, 0.32f, 0.32f, 0.785f, false, false, ember, 1);
            float c[3] = { 1.0f, 1.0f, 1.0f };
            sprite(R3B_DYNAMIC, flameTile(true, (frame / 6 + idx) % 3), x, y + 0.26f, z, 0.42f, 0.6f, c, (idx & 1) != 0);
            float gc[3] = { 0.26f * em, 0.12f * em, 0.42f * em };
            spriteFull(R3B_GLOW, T_GLOW, x, y + 0.25f, z, 1.9f, gc);
            for (int k = 0; k < 4; k++) {
                unsigned q = hash32((unsigned)(idx * 53 + k * 7));
                int life = 110 + (int)(q % 50);
                int tt = (frame + (int)((q >> 8) % life)) % life;
                float fl = (float)tt / life;
                float a = fl < 0.15f ? fl / 0.15f : 1.0f - (fl - 0.15f) / 0.85f;
                float mx = x + (((int)(q >> 4) % 13) - 6) * 0.03f * (0.3f + fl) + 0.18f * sinf(frame * 0.04f + k * 1.9f);
                float mz = z + 0.15f * cosf(frame * 0.035f + k * 2.3f);
                float my = y + 0.2f + tt * 0.02f;
                bool tw = ((frame / 7 + k + idx) % 5) == 0;
                float sc[3] = { 0.9f * a, 0.75f * a, 1.0f * a };
                if (q & 2) { sc[0] = 1.0f * a; sc[1] = 0.86f * a; sc[2] = 0.62f * a; }
                spriteFull(R3B_GLOW, T_STAR, mx, my, mz, tw ? 0.22f : 0.13f, sc);
            }
        }
}

static void buildCircleFx(void) {
    float fx = fxT > 0 ? clampf(fxT / 40.0f, 0, 1) : 0;
    float p = (150 + 90 * sinf(frame * 0.06f)) / 255.0f;
    float k = 0.85f + fx * 0.8f;
    float glow[3] = { p * 1.0f * k, 0.32f * k, 0.95f * k };
    for (int q = 0; q < 4; q++) {
        float sx = (q & 1) ? 1.f : -1.f, sz = (q & 2) ? 1.f : -1.f;
        floorQuad(R3B_DYNAMIC, T_CGLOW, sx * CIRCLE_R * 0.5f, 0.045f, CIRCLE_Z + sz * CIRCLE_R * 0.5f, CIRCLE_R * 0.5f, CIRCLE_R * 0.5f,
                  0, sx < 0, sz < 0, glow, 1.0f);
    }
    // runes circling between the rings (roomRuneCircle)
    for (int i = 0; i < 10; i++) {
        float ang = i * 0.6283f + frame * 0.004f;
        float r = CIRCLE_R * 0.745f;
        float a = (140 + 115 * sinf(frame * 0.08f + i)) / 255.0f;
        float rc[3] = { 1.0f * a * k, 0.66f * a * k, 1.0f * a * k };
        floorQuad(R3B_DYNAMIC, T_RUNE[i % 4], sinf(ang) * r, 0.05f, CIRCLE_Z + cosf(ang) * r, 0.09f, 0.18f, -ang, false, false, rc, 1);
    }
    // the aura over the circle (additive)
    float ga = 0.10f + 0.05f * sinf(frame * 0.06f) + fx * 0.5f;
    float gc[3] = { ga * 0.8f, ga * 0.35f, ga * 1.0f };
    floorQuad(R3B_GLOW, T_GLOW, 0, 0.08f, CIRCLE_Z, CIRCLE_R * 1.3f, CIRCLE_R * 1.3f, 0, false, false, gc, 1);
    // light shafts from the opening
    for (int i = 0; i < 4; i++) {
        float x = -1.35f + i * 0.9f + 0.22f * sinf(frame * 0.02f + i);
        float a = (0.11f + 0.06f * sinf(frame * 0.03f + i * 1.3f)) * (1.0f + fx * 2.5f);
        float sc[3] = { a * 0.8f, a * 0.62f, a * 1.0f };
        float top = HGT + SKY_UP, w = 0.6f;
        float o1[3] = { x - w * 0.5f, top, CIRCLE_Z + (i - 1.5f) * 0.4f }, U1[3] = { w, 0, 0 }, V1[3] = { 0, -top, 0 };
        faceT(R3B_GLOW, o1, U1, V1, T_SHAFT, 1.0f, sc, NULL);
        float o2[3] = { x, top, CIRCLE_Z + (i - 1.5f) * 0.4f - w * 0.5f }, U2[3] = { 0, 0, w };
        faceT(R3B_GLOW, o2, U2, V1, T_SHAFT, 1.0f, sc, NULL);
    }
    // the three floating crystals (roomGem): faceted, spinning, bobbing
    for (int i = 0; i < 3; i++) {
        float cx = -1.4f + i * 1.4f, cz = CIRCLE_Z, cy = 2.5f + (i == 1 ? 0.35f : 0) + 0.18f * sinf(frame * 0.05f + i * 2.0f);
        float spin = frame * (0.02f + fx * 0.25f) + i * 1.3f, hh = 0.36f, rr = 0.2f;
        float T[3] = { cx, cy + hh, cz }, Bt[3] = { cx, cy - hh * 1.25f, cz }, E[4][3];
        for (int k = 0; k < 4; k++) { float a = spin + k * (M_PI * 0.5f); E[k][0] = cx + sinf(a) * rr; E[k][1] = cy; E[k][2] = cz + cosf(a) * rr; }
        for (int k = 0; k < 4; k++) {
            int n = (k + 1) & 3;
            float a = spin + (k + 0.5f) * (M_PI * 0.5f);
            float facing = 0.5f + 0.5f * cosf(a - 0.8f);                     // lit facet toward the front-left
            float top[3] = { (200 + 36 * facing) / 255.0f * 1.15f, (120 + 50 * facing) / 255.0f * 1.15f, 250 / 255.0f * 1.15f };
            float bot[3] = { (130 + 40 * facing) / 255.0f, (60 + 30 * facing) / 255.0f, (190 + 30 * facing) / 255.0f };
            tri(R3B_DYNAMIC, T, E[k], E[n], top);
            tri(R3B_DYNAMIC, Bt, E[n], E[k], bot);
        }
        float gc[3] = { 0.22f, 0.12f, 0.32f };
        spriteFull(R3B_GLOW, T_GLOW, cx, cy, cz, 1.3f, gc);
        if ((frame / 9 + i * 3) % 8 == 0) { float wc[3] = { 0.9f, 0.9f, 1.0f }; spriteFull(R3B_GLOW, T_STAR, cx - 0.06f, cy + 0.12f, cz + 0.1f, 0.3f, wc); }
    }
    // stars twinkling in the sky above the opening
    for (int i = 0; i < 10; i++) {
        float tw = pulse(0.05f, i * 1.7f);
        if (tw < 0.55f) continue;
        float sc[3] = { tw * 0.8f, tw * 0.75f, tw * 1.0f };
        spriteFull(R3B_GLOW, T_STAR, (hashf(i * 3 + 1) - 0.5f) * 3.6f, HGT + SKY_UP - 0.05f, CIRCLE_Z + (hashf(i * 3 + 2) - 0.5f) * 3.6f,
                   0.18f + 0.1f * hashf(i), sc);
    }
}

static void buildWallFx(void) {
    // the banners' diamond runes pulse (drawRebirthRoomBackdrop)
    for (int i = 0; i < 4; i++) {
        const WallThing* t = &BANNER[i];
        float w = i < 2 ? 1.0f : 1.2f, h = i < 2 ? 3.0f : 3.6f;
        float rx = -t->nz, rz = t->nx;
        float p = (170 + 70 * sinf(frame * 0.06f + i)) / 255.0f;
        float c[3] = { p, 0.55f, 1.05f };
        float dw = w * 0.5f, dh = h * 0.333f;
        float cy = t->y - h * 0.27f;
        float o[3] = { t->x + t->nx * 0.06f - rx * dw * 0.5f, cy + dh * 0.5f, t->z + t->nz * 0.06f - rz * dw * 0.5f };
        float U[3] = { rx * dw, 0, rz * dw }, V[3] = { 0, -dh, 0 };
        faceT(R3B_DYNAMIC, o, U, V, T_DIAMOND, 1.0f, c, NULL);
    }
    // glowing rune bands on the pillars: four glyphs on the sides you can see
    for (int s = 0; s < 2; s++)
        for (int i = 0; i < 4; i++) {
            float x = s ? PILLAR_X : -PILLAR_X, z = PILLAR_Z[i];
            float p = (140 + 90 * sinf(frame * 0.05f + (s * 4 + i) * 1.7f)) / 255.0f;
            float c[3] = { p * 1.05f, 0.30f, 0.95f };
            for (int k = 0; k < 8; k++) {
                float a = k * (M_PI / 4);
                float nx = sinf(a), nz = cosf(a), r = 0.445f;
                float gw = 0.12f, gh = 0.28f;
                float o[3] = { x + nx * r - nz * gw * 0.5f, 2.58f, z + nz * r + nx * gw * 0.5f };
                float U[3] = { nz * gw, 0, -nx * gw }, V[3] = { 0, -gh, 0 };
                faceT(R3B_DYNAMIC, o, U, V, T_RUNE[(k + i) % 4], 1.0f, c, NULL);
            }
            float gc[3] = { p * 0.1f, 0.03f, 0.12f };
            spriteFull(R3B_GLOW, T_GLOW, x - (s ? 0.5f : -0.5f), 2.44f, z, 1.0f, gc);
        }
    // rune line on the front of the upper step (drawRebirthRoomBottom's dais)
    {
        float p = (140 + 90 * sinf(frame * 0.06f)) / 255.0f;
        float c[3] = { p, 0.32f, 1.0f };
        for (int k = 0; k < 9; k++) {
            float x = -DAIS2_HW + 0.35f + k * ((2 * DAIS2_HW - 0.7f) / 8.0f);
            if (fabsf(x) < CARPET_HW + 0.1f) continue;
            float o[3] = { x - 0.07f, GUIDE_Y - 0.06f, DAIS2_Z + 0.015f }, U[3] = { 0.14f, 0, 0 }, V[3] = { 0, -0.22f, 0 };
            faceT(R3B_DYNAMIC, o, U, V, T_RUNE[k % 4], 1.0f, c, NULL);
        }
    }
    // the exit portal: a vortex turning inside the ring, runes around it, a glow
    {
        // the same vortex as the Rebirth portal in town (portals3d.c), facing into the room
        float c[3] = { R3_ORIGIN_X, PORTAL_Y, R3_ORIGIN_Z - 0.5f }, right[3] = { -1, 0, 0 }, up[3] = { 0, 1, 0 }, nrm[3] = { 0, 0, -1 };
        float eye[3] = { camEye[0] + R3_ORIGIN_X, camEye[1], camEye[2] + R3_ORIGIN_Z };
        portals3dDrawVortex(c, right, up, nrm, PORTAL_R, frame, eye);
        float pg = 0.2f + 0.06f * sinf(frame * 0.08f);
        float gc[3] = { pg * 0.9f, pg * 0.4f, pg * 1.2f };
        float go[3] = { -2.2f, PORTAL_Y + 2.2f, -0.62f }, gU[3] = { 4.4f, 0, 0 }, gV[3] = { 0, -4.4f, 0 };
        faceT(R3B_GLOW, go, gU, gV, T_GLOW, 1.0f, gc, NULL);
        for (int k = 0; k < 8; k++) {
            float a = k * (M_PI / 4) + 0.2f;
            float r = PORTAL_R + 0.14f;
            float p = (140 + 115 * sinf(frame * 0.07f + k)) / 255.0f;
            float c[3] = { 0.86f * p, 0.6f * p, 1.0f * p };
            float ca = cosf(-a), sa = sinf(-a);
            float c4[4][2] = { { -0.06f, 0.12f }, { 0.06f, 0.12f }, { 0.06f, -0.12f }, { -0.06f, -0.12f } };
            float p4[4][3];
            for (int q = 0; q < 4; q++) {
                p4[q][0] = sinf(a) * r + c4[q][0] * ca - c4[q][1] * sa;
                p4[q][1] = PORTAL_Y + cosf(a) * r + c4[q][0] * sa + c4[q][1] * ca;
                p4[q][2] = -0.58f;
            }
            float u0, v0, u1, v1;
            tileUV(T_RUNE[k % 4], 0, 0, 1, 1, &u0, &v0, &u1, &v1);
            float uv[4][2] = { { u0, v0 }, { u1, v0 }, { u1, v1 }, { u0, v1 } }, cc[4][3];
            for (int q = 0; q < 4; q++) { cc[q][0] = c[0]; cc[q][1] = c[1]; cc[q][2] = c[2]; }
            quadC(R3B_DYNAMIC, p4, uv, cc);
        }
    }
}

// ---- the guide: GUIDE_SPR in 3D ----
static float gx0, gy0, gz0, gcy, gsy;          // the guide's origin and facing
static void gp(float x, float y, float z, float out[3]) {                // guide space -> room (z = toward you)
    out[0] = gx0 + x * gcy + z * gsy;
    out[1] = gy0 + y;
    out[2] = gz0 - x * gsy + z * gcy;
}
static void ring(int n, float y, float rx, float rz, float out[][3], float lean) {
    for (int k = 0; k < n; k++) {
        float a = (float)k / n * 2 * M_PI;
        gp(sinf(a) * rx, y, cosf(a) * rz - lean, out[k]);
    }
}
static void band(int n, float r0[][3], float r1[][3], Tile t, float ua, float ub, float vb, const float* col, const float* tint,
                 int skipA, int skipB) {
    // faces between ring r1 (upper) and r0 (lower); face k spans vertices k..k+1. Faces skipA..skipB are left open.
    float u0, v0, u1, v1;
    for (int k = 0; k < n; k++) {
        if (skipA == -2 && (k == 0 || k == n - 1)) continue;          // -2: leave the face opening (toward you) open
        if (k >= skipA && k <= skipB) continue;
        int m = (k + 1) % n;
        bool front = (k == n - 1 || k == 0);                              // the two faces either side of "toward you"
        float a0 = ua, a1 = ub;
        if (t.x == R3T_ROBE_X && !front) { a0 = 0.0f; a1 = 0.36f; }      // the gold trim only shows down the front
        else if (t.x == R3T_ROBE_X && front) { a0 = k == 0 ? 0.5f : 0.02f; a1 = k == 0 ? 0.98f : 0.5f; }
        tileUV(t, a0, 0, a1, vb, &u0, &v0, &u1, &v1);
        float p[4][3], uv[4][2] = { { u0, v0 }, { u1, v0 }, { u1, v1 }, { u0, v1 } }, c[4][3];
        memcpy(p[0], r1[k], 12); memcpy(p[1], r1[m], 12); memcpy(p[2], r0[m], 12); memcpy(p[3], r0[k], 12);
        float mid = ((float)k + 0.5f) / n * 2 * M_PI;
        float sh = 0.72f + 0.26f * cosf(mid + 0.5f);
        for (int q = 0; q < 4; q++) {
            if (col) { c[q][0] = col[0]; c[q][1] = col[1]; c[q][2] = col[2]; }
            else lightLocal(p[q][0], p[q][1], p[q][2], sh, c[q]);
            if (tint) { c[q][0] *= tint[0]; c[q][1] *= tint[1]; c[q][2] *= tint[2]; }
        }
        quadC(R3B_DYNAMIC, p, uv, c);
    }
}
static void arm(float side, float raise, float both) {
    // shoulder -> cuff; raise lifts the hand toward you, both = arms up (the rebirth)
    float sh[3], cu[3], ha[3];
    float rest[3] = { side * 0.66f, 1.12f, 0.22f }, up[3] = { side * 0.62f, 1.95f, 0.55f }, sky[3] = { side * 0.95f, 2.55f, 0.15f };
    float t[3];
    for (int i = 0; i < 3; i++) t[i] = rest[i] + (up[i] - rest[i]) * raise;
    for (int i = 0; i < 3; i++) t[i] = t[i] + (sky[i] - t[i]) * both;
    gp(side * 0.56f, 1.74f, 0.0f, sh);
    gp(t[0], t[1], t[2], cu);
    float dir[3] = { t[0] - side * 0.56f, t[1] - 1.74f, t[2] };
    float dl = sqrtf(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
    gp(t[0] + dir[0] / dl * 0.09f, t[1] + dir[1] / dl * 0.09f, t[2] + dir[2] / dl * 0.09f, ha);
    beam(R3B_DYNAMIC, sh, cu, 0.3f, 0.38f, T_ROBE, NULL, NULL);
    float gold[3] = { 1.0f, 0.82f, 0.42f };
    float cu2[3];
    gp(t[0] + dir[0] / dl * 0.05f, t[1] + dir[1] / dl * 0.05f, t[2] + dir[2] / dl * 0.05f, cu2);
    beam(R3B_DYNAMIC, cu, cu2, 0.39f, 0.39f, T_WHITE, gold, NULL);
    float hand[3] = { 206 / 255.0f, 184 / 255.0f, 226 / 255.0f };
    float h2[3];
    gp(t[0] + dir[0] / dl * 0.2f, t[1] + dir[1] / dl * 0.2f, t[2] + dir[2] / dl * 0.2f, h2);
    beam(R3B_DYNAMIC, ha, h2, 0.13f, 0.11f, T_WHITE, hand, NULL);
}

static void buildGuide(void) {
    // turn toward you (a little), float, breathe
    float px = lx(c3p.x), pz = lz(c3p.z);
    float want = atan2f(px - 0.0f, pz - GUIDE_Z);
    want = clampf(want, -0.9f, 0.9f);
    guideYaw += (want - guideYaw) * 0.06f;
    float wantArm = (talk == R3_TALK_ASK || talk == R3_TALK_BROKE || talk == R3_TALK_WAIT) ? 1.0f : 0.0f;
    guideArm += (wantArm - guideArm) * 0.1f;
    float wantUp = fxT > 0 ? 1.0f : 0.0f;
    guideArms += (wantUp - guideArms) * 0.12f;

    float bob = 0.05f * sinf(frame * 0.07f);
    gx0 = 0; gy0 = GUIDE_Y + 0.1f + bob; gz0 = GUIDE_Z;
    gcy = cosf(guideYaw); gsy = sinf(guideYaw);

    const int N = 12;
    // robe: rings from the hem up to the shoulders (an elliptical, flaring cone)
    float rH[12][3], r0[12][3], r1[12][3], r2[12][3], r3[12][3], rLow[12][3];
    ring(N, 0.0f, 0.86f, 0.66f, rLow, 0);
    ring(N, 0.36f, 0.84f, 0.62f, rH, 0);
    ring(N, 0.95f, 0.78f, 0.56f, r0, 0);
    ring(N, 1.45f, 0.68f, 0.50f, r1, 0);
    ring(N, 1.86f, 0.58f, 0.46f, r2, 0);
    band(N, rLow, rH, T_HEM, 0, 1, 1, NULL, NULL, -1, -1);              // gold band + ragged hem
    band(N, rH, r0, T_ROBE, 0, 1, 0.75f, NULL, NULL, -1, -1);
    band(N, r0, r1, T_ROBE, 0, 1, 0.65f, NULL, NULL, -1, -1);
    band(N, r1, r2, T_ROBE, 0, 1, 0.5f, NULL, NULL, -1, -1);
    {   // dark underside so you can't see into the robe from below
        float dark[3] = { 0.06f, 0.03f, 0.10f };
        float c0[3]; gp(0, 0.02f, 0, c0);
        for (int k = 0; k < N; k++) tri(R3B_DYNAMIC, c0, rLow[(k + 1) % N], rLow[k], dark);
    }
    // hood: a pointed cowl with a dark opening facing you
    float h0[12][3], h1[12][3], h2[12][3], h3[12][3], h4[12][3];
    ring(N, 1.80f, 0.66f, 0.56f, h0, 0);
    ring(N, 1.98f, 0.66f, 0.57f, h1, 0);
    ring(N, 2.25f, 0.62f, 0.55f, h2, 0.02f);
    ring(N, 2.48f, 0.50f, 0.46f, h3, 0.05f);
    ring(N, 2.66f, 0.30f, 0.30f, h4, 0.1f);
    band(N, r2, h0, T_ROBE, 0, 0.36f, 0.2f, NULL, NULL, -1, -1);
    band(N, h0, h1, T_ROBE, 0, 0.36f, 0.25f, NULL, NULL, -1, -1);
    // the opening spans the faces either side of "toward you" (faces N-1 and 0) in the two middle bands
    band(N, h1, h2, T_ROBE, 0, 0.36f, 0.3f, NULL, NULL, -2, -2);
    band(N, h2, h3, T_ROBE, 0, 0.36f, 0.3f, NULL, NULL, -2, -2);
    band(N, h3, h4, T_ROBE, 0, 0.36f, 0.3f, NULL, NULL, -1, -1);
    {   // tip of the hood, leaning back
        float tip[3]; gp(0, 2.86f, -0.2f, tip);
        float pur[3] = { 0.36f, 0.17f, 0.52f };
        float lit[3];
        lightLocal(tip[0], tip[1], tip[2], 1.0f, lit);
        for (int i = 0; i < 3; i++) pur[i] *= lit[i] * 1.2f;
        for (int k = 0; k < N; k++) tri(R3B_DYNAMIC, tip, h4[k], h4[(k + 1) % N], pur);
    }
    {   // the face: a pitch-dark recess with two glowing eyes
        float dark[3] = { 0.03f, 0.015f, 0.05f };
        float a[3], b[3], c[3], d[3], e[3], f[3];
        gp(-0.31f, 2.45f, 0.30f, a); gp(0.31f, 2.45f, 0.30f, b);
        gp(0.31f, 1.98f, 0.40f, c);  gp(-0.31f, 1.98f, 0.40f, d);
        gp(0.0f, 2.47f, 0.40f, e);   gp(0.0f, 1.98f, 0.52f, f);
        // recess walls: from the hood rim (rings h1..h3 at faces N-1, 0) into the dark
        tri(R3B_DYNAMIC, h3[N - 1], h3[0], e, dark); tri(R3B_DYNAMIC, h3[0], h3[1], e, dark);
        tri(R3B_DYNAMIC, h3[N - 1], e, a, dark);     tri(R3B_DYNAMIC, h3[1], b, e, dark);
        tri(R3B_DYNAMIC, h3[N - 1], a, h2[N - 1], dark); tri(R3B_DYNAMIC, h3[1], h2[1], b, dark);
        tri(R3B_DYNAMIC, h2[N - 1], a, d, dark);     tri(R3B_DYNAMIC, h2[1], c, b, dark);
        tri(R3B_DYNAMIC, h2[N - 1], d, h1[N - 1], dark); tri(R3B_DYNAMIC, h2[1], h1[1], c, dark);
        tri(R3B_DYNAMIC, h1[N - 1], d, f, dark);     tri(R3B_DYNAMIC, h1[1], f, c, dark);
        tri(R3B_DYNAMIC, h1[N - 1], f, h1[0], dark); tri(R3B_DYNAMIC, h1[0], f, h1[1], dark);
        // back of the recess
        float q[4][3]; memcpy(q[0], a, 12); memcpy(q[1], b, 12); memcpy(q[2], c, 12); memcpy(q[3], d, 12);
        float u0, v0, u1, v1; tileUV(T_WHITE, 0, 0, 1, 1, &u0, &v0, &u1, &v1);
        float uv[4][2] = { { u0, v0 }, { u1, v0 }, { u1, v1 }, { u0, v1 } }, cc[4][3];
        for (int k = 0; k < 4; k++) memcpy(cc[k], dark, 12);
        quadC(R3B_DYNAMIC, q, uv, cc);
        // eyes ('Y' in GUIDE_SPR): blink now and then, blaze while speaking
        bool blink = (frame % 260) < 7;
        float eb = (talk ? 1.25f : 1.0f) + 0.6f * guideArms;
        float ec[3] = { 1.0f * eb, 236 / 255.0f * eb, 140 / 255.0f * eb };
        for (int s = -1; s <= 1; s += 2) {
            float ex = s * 0.12f, ey = 2.22f, ez = 0.355f;
            float e0[3], e1[3], e2[3], e3[3];
            float eh = blink ? 0.012f : 0.035f;
            gp(ex - 0.055f, ey + eh, ez, e0); gp(ex + 0.055f, ey + eh, ez, e1);
            gp(ex + 0.055f, ey - eh, ez, e2); gp(ex - 0.055f, ey - eh, ez, e3);
            float qq[4][3]; memcpy(qq[0], e0, 12); memcpy(qq[1], e1, 12); memcpy(qq[2], e2, 12); memcpy(qq[3], e3, 12);
            float c4[4][3]; for (int k = 0; k < 4; k++) memcpy(c4[k], ec, 12);
            quadC(R3B_DYNAMIC, qq, uv, c4);
            float gw[3]; gp(ex, ey, ez + 0.05f, gw);
            float gc[3] = { 0.22f * eb, 0.18f * eb, 0.08f * eb };
            spriteFull(R3B_GLOW, T_GLOW, gw[0], gw[1], gw[2], 0.42f, gc);
        }
    }
    // sleeves with gold cuffs and pale hands; the right one gestures while the guide speaks
    arm(-1.0f, guideArm, guideArms);
    arm(1.0f, 0.0f, guideArms);
    (void)r3; (void)r1;

    // the star orb hovering above ("a star orb hovering above")
    {
        float ob = 0.09f * sinf(frame * 0.07f);
        float o[3]; gp(0, 3.2f + ob, 0.05f, o);
        float k = 1.0f + 0.3f * guideArm + 1.2f * guideArms;
        float spin = frame * 0.03f;
        float T[3] = { o[0], o[1] + 0.14f, o[2] }, Bt[3] = { o[0], o[1] - 0.14f, o[2] }, E[4][3];
        for (int i = 0; i < 4; i++) { float a = spin + i * (M_PI * 0.5f); E[i][0] = o[0] + sinf(a) * 0.12f; E[i][1] = o[1]; E[i][2] = o[2] + cosf(a) * 0.12f; }
        for (int i = 0; i < 4; i++) {
            float f = 0.75f + 0.25f * cosf(spin + i * 1.57f);
            float c1[3] = { 220 / 255.0f * f * k, 140 / 255.0f * f * k, 1.0f * f * k }, c2[3] = { 0.62f * f * k, 0.36f * f * k, 0.9f * f * k };
            tri(R3B_DYNAMIC, T, E[i], E[(i + 1) & 3], c1);
            tri(R3B_DYNAMIC, Bt, E[(i + 1) & 3], E[i], c2);
        }
        float gc[3] = { 0.36f * k, 0.22f * k, 0.5f * k };
        spriteFull(R3B_GLOW, T_GLOW, o[0], o[1], o[2], 1.1f, gc);
        float sc[3] = { 0.9f, 0.82f, 1.0f };
        spriteFull(R3B_GLOW, T_STAR, o[0], o[1], o[2], (frame / 10) % 2 ? 0.75f : 0.6f, sc);
    }
    // starlight drifting around the guide
    for (int i = 0; i < 16; i++) {
        float t = frame * 0.012f + i * 0.39f;
        float r = 0.95f + 0.3f * hashf(i * 5 + 1);
        float y = fmodf(hashf(i * 5 + 2) * 2.9f + frame * 0.004f * (1 + hashf(i)), 2.9f);
        float s[3]; gp(sinf(t) * r, y, cosf(t) * r * 0.8f, s);
        float tw = pulse(0.09f, i * 2.3f);
        float a = 0.35f + 0.65f * tw;
        if (y > 2.5f) a *= (2.9f - y) / 0.4f;
        float c[3] = { 0.85f * a, 0.7f * a, 1.0f * a };
        if (i % 4 == 0) { c[0] = 1.0f * a; c[1] = 0.9f * a; c[2] = 0.65f * a; }
        spriteFull(R3B_GLOW, T_STAR, s[0], s[1], s[2], 0.1f + 0.1f * tw, c);
    }
    // aura: on the dais under the guide, and behind
    {
        float a = 0.18f + 0.06f * sinf(frame * 0.05f) + 0.4f * guideArms;
        float c[3] = { a * 0.75f, a * 0.4f, a * 1.0f };
        floorQuad(R3B_GLOW, T_GLOW, 0, GUIDE_Y + 0.03f, GUIDE_Z, 1.5f, 1.5f, 0, false, false, c, 1);
        float c2[3] = { a * 0.35f, a * 0.18f, a * 0.5f };
        float bk[3]; gp(0, 1.6f, -0.45f, bk);
        spriteFull(R3B_GLOW, T_GLOW, bk[0], bk[1], bk[2], 3.6f, c2);
    }
}

static void buildDust(void) {
    // faint star dust drifting through the whole room, and mist over the floor
    for (int k = 0; k < 26; k++) {
        float x = (hashf(k * 7 + 1) - 0.5f) * 2 * (W - 0.5f) + 0.4f * sinf(frame * 0.01f + k);
        float z = -hashf(k * 7 + 2) * (LEN - 1) - 0.5f;
        float y = fmodf(hashf(k * 7 + 3) * 6.0f - frame * 0.004f + 60.0f, 6.0f) + 0.3f;
        float a = 0.25f + 0.25f * sinf(frame * 0.05f + k * 2.3f);
        float c[3] = { 0.78f * a, 0.7f * a, 0.9f * a };
        spriteFull(R3B_GLOW, T_STAR, x, y, z, k % 4 == 0 ? 0.16f : 0.08f, c);
    }
    for (int i = 0; i < 8; i++) {
        float x = fmodf(frame * (0.006f + i * 0.0015f) + i * 3.1f, 2 * W + 4.0f) - W - 2.0f;
        float z = -2.5f - i * 2.9f;
        float c[3] = { 0.07f, 0.045f, 0.11f };
        float o[3] = { x - 2.0f, 0.55f, z }, U[3] = { 4.0f, 0, 0 }, V[3] = { 0, -0.55f, 0 };
        faceT(R3B_GLOW, o, U, V, T_MIST, 1.0f, c, NULL);
    }
}

// ===================================================================
//  The rebirth blast (chase #41): a nuclear-scale explosion that fills the hall.
//  fxT counts frames from the moment you say yes (main.c R3_FX_* timeline): a white
//  flash, a fireball swelling out of the rune circle, a shock ring racing across the
//  floor and up the walls, glowing cracks, a mushroom column punching out through the
//  ceiling opening, rubble thrown out and stones raining from the roof, embers, a wall
//  of lit dust, and the whole hall washed in orange light. main.c fades to white, then
//  black, then you're reborn.
// ===================================================================
static float boom01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
static void hotColor(float heat, float k, float out[3]) {     // 1 = white hot .. 0 = dull red
    heat = boom01(heat);
    out[0] = k * (0.55f + 0.45f * boom01(heat * 3.0f));
    out[1] = k * (0.10f + 0.85f * boom01(heat * 1.6f - 0.15f));
    out[2] = k * (0.04f + 0.9f * boom01(heat * 2.2f - 1.2f));
}
static void blastCube(float x, float y, float z, float h, float spin, const float col[3]) {
    float cs = cosf(spin), sn = sinf(spin);
    float P[8][3];
    for (int k = 0; k < 8; k++) {
        float a = (k & 1) ? h : -h, b = (k & 2) ? h : -h, c = (k & 4) ? h : -h;
        P[k][0] = x + a * cs - c * sn; P[k][1] = y + b * cs - (a * sn) * 0.5f; P[k][2] = z + a * sn + c * cs;
    }
    static const int F[6][4] = { { 0, 1, 3, 2 }, { 4, 6, 7, 5 }, { 0, 4, 5, 1 }, { 2, 3, 7, 6 }, { 0, 2, 6, 4 }, { 1, 5, 7, 3 } };
    static const float SH[6] = { 0.8f, 0.7f, 0.6f, 1.0f, 0.75f, 0.9f };
    float u0, v0, u1, v1;
    tileUV(T_WHITE, 0, 0, 1, 1, &u0, &v0, &u1, &v1);
    for (int f = 0; f < 6; f++) {
        float q[4][3], uv[4][2], c[4][3];
        for (int k = 0; k < 4; k++) {
            memcpy(q[k], P[F[f][k]], 12); uv[k][0] = u0; uv[k][1] = v0;
            for (int j = 0; j < 3; j++) c[k][j] = col[j] * SH[f];
        }
        quadC(R3B_DYNAMIC, q, uv, c);
    }
}
static void buildBlast(void) {
    if (fxT <= 0 || fxT > 130) return;
    float t = (float)fxT;
    const float cx = 0, cz = CIRCLE_Z;
    float fade = t < 95 ? 1.0f : boom01((130 - t) / 35.0f);   // (the screen is white / black by then anyway)
    // ---- fireball: swells fast, rises, cools from white to orange to red ----
    float R = 3.1f * (1.0f - expf(-t / 13.0f));
    float fy = 1.2f + R * 0.55f + t * 0.012f;
    float heat = 1.0f - t / 85.0f;
    float c[3];
    hotColor(heat + 0.3f, 1.0f * fade, c);
    spriteFull(R3B_GLOW, T_GLOW, cx, fy, cz, R * 1.5f + 0.5f, c);
    hotColor(heat, 0.8f * fade, c);
    spriteFull(R3B_GLOW, T_GLOW, cx, fy, cz, R * 2.6f + 0.6f, c);
    hotColor(heat - 0.3f, 0.3f * fade, c);
    spriteFull(R3B_GLOW, T_GLOW, cx, fy, cz, R * 3.8f + 1.0f, c);
    for (int k = 0; k < 22; k++) {                              // boiling puffs on its surface
        float a = hashf(k * 11 + 1) * 6.2832f + t * (0.01f + 0.02f * hashf(k * 11 + 2));
        float e = (hashf(k * 11 + 3) - 0.35f) * 2.2f;
        float r = R * (0.75f + 0.25f * sinf(t * 0.15f + k));
        float px = cx + cosf(a) * cosf(e) * r, py = fy + sinf(e) * r * 0.8f, pz = cz + sinf(a) * cosf(e) * r;
        float fl = 0.7f + 0.3f * sinf(t * 0.4f + k * 2.1f);
        hotColor(heat - 0.15f + 0.3f * hashf(k * 11 + 4), 0.55f * fl * fade, c);
        spriteFull(R3B_GLOW, T_GLOW, px, py, pz, R * 0.9f + 0.4f, c);
    }
    // ---- the stem, and the mushroom cap rolling out above the ceiling opening ----
    if (t > 12) {
        float st = boom01((t - 12) / 40.0f);
        for (int k = 0; k < 9; k++) {
            float y = 0.3f + k * (fy / 9.0f);
            float w = 1.2f + 0.5f * sinf(t * 0.2f + k) + st * 0.6f;
            hotColor(heat - 0.35f, 0.35f * st * fade, c);
            spriteFull(R3B_GLOW, T_GLOW, cx + 0.15f * sinf(t * 0.1f + k), y, cz, w, c);
        }
        float capY = HGT + 0.4f + (t - 12) * 0.06f, capR = 1.0f + st * 3.2f;
        for (int k = 0; k < 14; k++) {                          // a rolling torus of fire
            float a = k * (6.2832f / 14) + t * 0.03f;
            float roll = sinf(t * 0.12f + k * 1.3f);
            float px = cx + cosf(a) * capR, pz = cz + sinf(a) * capR, py = capY + roll * 0.5f;
            hotColor(heat - 0.25f, 0.5f * st * fade, c);
            spriteFull(R3B_GLOW, T_GLOW, px, py, pz, 2.4f + st * 1.4f, c);
        }
        for (int k = 0; k < 6; k++) {                           // the column up through the hole into the sky
            float y = HGT - 1.0f + k * 0.9f;
            hotColor(heat - 0.2f, 0.4f * st * fade, c);
            spriteFull(R3B_GLOW, T_GLOW, cx, y, cz, 2.2f + st, c);
        }
    }
    // ---- shock ring racing across the floor, and its echo up the walls ----
    for (int ring = 0; ring < 2; ring++) {
        float tt = t - ring * 9.0f;
        if (tt <= 0 || tt > 70) continue;
        float r = 0.4f + tt * 0.42f, w = 0.35f + tt * 0.02f;
        float k = (1.0f - tt / 70.0f) * (ring ? 0.5f : 1.0f) * fade;
        float col[3] = { 1.0f * k, 0.78f * k, 0.55f * k };
        const int N = 36;
        for (int i = 0; i < N; i++) {
            float a0 = i * 6.2832f / N, a1 = (i + 1) * 6.2832f / N;
            float o0[3] = { cx + cosf(a0) * (r - w), 0.07f, cz + sinf(a0) * (r - w) }, o1[3] = { cx + cosf(a1) * (r - w), 0.07f, cz + sinf(a1) * (r - w) };
            float i0[3] = { cx + cosf(a0) * (r + w), 0.07f, cz + sinf(a0) * (r + w) }, i1[3] = { cx + cosf(a1) * (r + w), 0.07f, cz + sinf(a1) * (r + w) };
            if (fabsf(o0[0]) > W && fabsf(o1[0]) > W) continue;   // past the side walls
            float q[4][3], uv[4][2], cc[4][3];
            memcpy(q[0], o0, 12); memcpy(q[1], o1, 12); memcpy(q[2], i1, 12); memcpy(q[3], i0, 12);
            float u0, v0, u1, v1;
            tileUV(T_GLOW, 0.5f, 0.15f, 0.5f, 0.5f, &u0, &v0, &u1, &v1);
            uv[0][0] = u0; uv[0][1] = v0; uv[1][0] = u0; uv[1][1] = v0; uv[2][0] = u1; uv[2][1] = v1; uv[3][0] = u1; uv[3][1] = v1;
            for (int j = 0; j < 4; j++) memcpy(cc[j], col, 12);
            quadC(R3B_GLOW, q, uv, cc);
        }
        // the dust wall riding the front, lit orange by the fireball
        for (int i = 0; i < 18; i++) {
            float a = i * (6.2832f / 18) + hashf(i + ring * 50) * 0.3f;
            float px = cx + cosf(a) * r, pz = cz + sinf(a) * r;
            if (fabsf(px) > W - 0.3f || pz > -0.3f || pz < -LEN + 0.3f) continue;
            float kk = k * 0.35f;
            float dc[3] = { 0.9f * kk, 0.5f * kk, 0.25f * kk };
            spriteFull(R3B_GLOW, T_GLOW, px, 0.7f + 0.3f * hashf(i * 3 + ring), pz, 2.2f + tt * 0.02f, dc);
        }
    }
    // ---- glowing cracks splitting out from the rune circle ----
    {
        float len = 9.0f * boom01(t / 28.0f);
        float k = boom01(1.2f - t / 110.0f) * fade;
        for (int i = 0; i < 12; i++) {
            float a = i * (6.2832f / 12) + (hashf(i * 5 + 9) - 0.5f) * 0.4f;
            float l = len * (0.55f + 0.45f * hashf(i * 5 + 8));
            float x0 = cx + cosf(a) * CIRCLE_R, z0 = cz + sinf(a) * CIRCLE_R;
            float jag = (hashf(i * 5 + 7) - 0.5f) * 0.5f;
            float x1 = x0 + cosf(a + jag) * l, z1 = z0 + sinf(a + jag) * l;
            float nx = -sinf(a) * 0.07f, nz = cosf(a) * 0.07f;
            float q[4][3] = { { x0 - nx, 0.06f, z0 - nz }, { x0 + nx, 0.06f, z0 + nz }, { x1, 0.06f, z1 }, { x1, 0.06f, z1 } };
            float uv[4][2], cc[4][3];
            float u0, v0, u1, v1;
            tileUV(T_WHITE, 0, 0, 1, 1, &u0, &v0, &u1, &v1);
            float fl = 0.8f + 0.2f * sinf(t * 0.5f + i);
            for (int j = 0; j < 4; j++) { uv[j][0] = u0; uv[j][1] = v0; cc[j][0] = 1.0f * k * fl; cc[j][1] = 0.55f * k * fl; cc[j][2] = 0.15f * k * fl; }
            quadC(R3B_GLOW, q, uv, cc);
        }
    }
    // ---- rubble: blown out of the floor, and stones falling from the ceiling opening ----
    for (int i = 0; i < 30; i++) {
        bool roof = i >= 18;
        float t0 = roof ? 6.0f + hashf(i * 13 + 1) * 40.0f : 0.0f;
        float u = (t - t0) / 60.0f;                                   // seconds since it set off
        if (u <= 0) continue;
        float a = hashf(i * 13 + 2) * 6.2832f;
        float x, y, z;
        if (roof) {
            float r = HOLE_HW + 0.2f + hashf(i * 13 + 3) * 2.5f;
            x = cx + cosf(a) * r; z = cz + sinf(a) * r;
            y = HGT - 0.2f - 4.9f * u * u * 1.6f;
        } else {
            float sp = 4.0f + hashf(i * 13 + 4) * 7.0f, up = 3.0f + hashf(i * 13 + 5) * 6.0f;
            x = cx + cosf(a) * (CIRCLE_R * 0.6f + sp * u); z = cz + sinf(a) * (CIRCLE_R * 0.6f + sp * u);
            y = 0.3f + up * u - 9.8f * u * u * 0.8f;
        }
        if (y < 0.12f) y = 0.12f;                                     // landed
        if (fabsf(x) > W - 0.2f) x = x > 0 ? W - 0.2f : -W + 0.2f;
        if (z > -0.2f) z = -0.2f;
        if (z < -LEN + 0.2f) z = -LEN + 0.2f;
        float hot = roof ? 0.0f : boom01(1.0f - u * 0.8f);
        float rc[3] = { 0.42f + 0.6f * hot, 0.36f + 0.25f * hot, 0.44f - 0.2f * hot };
        float h = 0.08f + 0.1f * hashf(i * 13 + 6);
        blastCube(x, y, z, h, t * 0.08f * (1 + (i & 3)), rc);
        if (hot > 0.2f) { float gc[3] = { 0.5f * hot, 0.22f * hot, 0.05f * hot }; spriteFull(R3B_GLOW, T_GLOW, x, y, z, h * 6, gc); }
    }
    // ---- embers flying out and up ----
    for (int i = 0; i < 48; i++) {
        float u = (t - hashf(i * 17 + 1) * 20.0f) / 60.0f;
        if (u <= 0 || u > 1.6f) continue;
        float a = hashf(i * 17 + 2) * 6.2832f, sp = 3.0f + hashf(i * 17 + 3) * 9.0f;
        float x = cx + cosf(a) * sp * u, z = cz + sinf(a) * sp * u;
        float y = 1.0f + (2.5f + hashf(i * 17 + 4) * 5.0f) * u - 3.0f * u * u;
        if (y < 0.1f) continue;
        float k = boom01(1.0f - u / 1.6f) * fade;
        float ec[3] = { 1.0f * k, (0.55f + 0.4f * hashf(i)) * k, 0.2f * k };
        spriteFull(R3B_GLOW, T_STAR, x, y, z, 0.18f + 0.1f * (i & 1), ec);
    }
    // ---- the whole hall washed in light: a glow right in front of the camera ----
    {
        float flash = t < 10 ? 1.0f - t / 10.0f : 0.0f;
        float warm = boom01(t / 8.0f) * boom01(1.0f - (t - 20) / 90.0f) * 0.55f;
        float fwdX = camRZ, fwdZ = -camRX;                              // camera forward on the ground plane
        float px = camEye[0] + fwdX * 1.2f, pz = camEye[2] + fwdZ * 1.2f;
        float wc[3] = { (flash + warm) * fade, (flash * 0.95f + warm * 0.55f) * fade, (flash * 0.9f + warm * 0.25f) * fade };
        spriteFull(R3B_GLOW, T_GLOW, px, camEye[1], pz, 7.0f, wc);
    }
}

// The Star Altar's crystal: a spinning eight-sided star gem floating over the bowl, shards
// circling it, motes rising, the rune band glowing, a violet halo
static void buildAltarFx(void) {
    const float x = ALTAR_X, z = ALTAR_Z;
    float cy = ALTAR_TOP + 0.62f + 0.06f * sinf(frame * 0.05f), r = 0.26f, h = 0.38f;
    float spin = frame * 0.025f;
    float top[3] = { x, cy + h, z }, bot[3] = { x, cy - h, z }, ring[4][3];
    for (int k = 0; k < 4; k++) { float a = spin + k * M_PI * 0.5f; ring[k][0] = x + sinf(a) * r; ring[k][1] = cy; ring[k][2] = z + cosf(a) * r; }
    float pl = 0.85f + 0.15f * sinf(frame * 0.09f);
    for (int k = 0; k < 4; k++) {                                       // facets: bright tops, deeper violet bottoms
        float facing = 0.7f + 0.3f * cosf(spin + k * M_PI * 0.5f + M_PI * 0.25f - 1.2f);
        float cT[3] = { 0.88f * facing * pl + 0.1f, 0.8f * facing * pl + 0.08f, 1.0f * pl };
        float cB[3] = { 0.5f * facing * pl, 0.3f * facing * pl, 0.85f * pl };
        tri(R3B_DYNAMIC, top, ring[k], ring[(k + 1) % 4], cT);
        tri(R3B_DYNAMIC, bot, ring[(k + 1) % 4], ring[k], cB);
    }
    float hc[3] = { 0.32f * pl, 0.2f * pl, 0.55f * pl };               // halo + the light on the bowl
    spriteFull(R3B_GLOW, T_GLOW, x, cy, z, 1.6f, hc);
    float bc[3] = { 0.18f, 0.1f, 0.3f };
    floorQuad(R3B_GLOW, T_GLOW, x, ALTAR_TOP + 0.03f, z, 0.7f, 0.7f, 0, false, false, bc, 1);
    float wc[3] = { 0.9f, 0.85f, 1.0f };
    if ((frame / 6) % 9 < 2) spriteFull(R3B_GLOW, T_STAR, x + 0.08f, cy + 0.18f, z + 0.1f, 0.35f, wc);   // glint
    for (int i = 0; i < 5; i++) {                                       // Star Shards circling it
        float a = frame * 0.03f + i * 1.2566f, rr = 0.55f;
        float sc[3] = { 0.75f, 0.6f, 1.0f };
        spriteFull(R3B_GLOW, T_STAR, x + sinf(a) * rr, cy + 0.12f * sinf(frame * 0.07f + i), z + cosf(a) * rr, 0.16f, sc);
    }
    for (int i = 0; i < 6; i++) {                                       // motes rising out of the bowl
        float t = fmodf(frame * 0.007f + i / 6.0f, 1.0f);
        float a = i * 2.1f + t * 2.0f;
        float mc[3] = { 0.5f * (1 - t), 0.35f * (1 - t), 0.85f * (1 - t) };
        spriteFull(R3B_GLOW, T_GLOW, x + sinf(a) * 0.35f, ALTAR_TOP + t * 1.6f, z + cosf(a) * 0.35f, 0.14f, mc);
    }
    for (int k = 0; k < 8; k++) {                                       // the rune band glows in turn
        float a = (k + 0.5f) * M_PI * 0.25f + M_PI / 8;
        float g = 0.25f + 0.25f * sinf(frame * 0.06f + k * 0.8f);
        float rc[3] = { g * 0.9f, g * 0.55f, g * 1.0f };
        float px = x + sinf(a) * 0.47f, pz = z + cosf(a) * 0.47f;
        float o[3] = { px - cosf(a) * 0.07f, 0.82f, pz + sinf(a) * 0.07f }, U[3] = { cosf(a) * 0.14f, 0, -sinf(a) * 0.14f }, V[3] = { 0, -0.15f, 0 };
        faceT(R3B_GLOW, o, U, V, T_RUNE[k % 4], 1.0f, rc, NULL);
    }
}

// The emblem of this run's modifier (or of the one you're looking at in the altar's menu),
// cut out of light two dots thick, hanging over the crystal and swaying toward the room
#define EMB_DOT 0.052f
static void emblemQuad(const float o[3], const float U[3], const float V[3], const unsigned char rgb[3], float shade) {
    float p[4][3], uv[4][2], c[4][3], u0, v0, u1, v1;
    tileUV(T_WHITE, 0, 0, 1, 1, &u0, &v0, &u1, &v1);
    for (int i = 0; i < 3; i++) { p[0][i] = o[i]; p[1][i] = o[i] + U[i]; p[2][i] = o[i] + U[i] + V[i]; p[3][i] = o[i] + V[i]; }
    for (int k = 0; k < 4; k++) { uv[k][0] = u0; uv[k][1] = v0; for (int i = 0; i < 3; i++) c[k][i] = rgb[i] / 255.0f * shade; }
    quadC(R3B_DYNAMIC, p, uv, c);
}
static void buildAltarEmblem(void) {
    if (altarMod < 0 || fxT > 0) return;                                 // (the blast needs the quads)
    static int shown = -1, since;
    if (shown != altarMod) { shown = altarMod; since = frame; }
    float grow = clampf((frame - since) / 14.0f, 0.05f, 1.0f), d = EMB_DOT * (grow < 1 ? grow * (1.35f - 0.35f * grow) : 1.0f);
    float a = 0.45f * sinf(frame * 0.022f), cs = cosf(a), sn = sinf(a);
    float cx = ALTAR_X + 0.05f, cy = ALTAR_TOP + 2.02f + 0.05f * sinf(frame * 0.04f + 1.0f), cz = ALTAR_Z;
    // facing +x, the reader's right is -z; N = toward the room, R = right
    float N[3] = { cs, 0, sn }, R[3] = { sn, 0, -cs };
    float glow = 1.05f + 0.1f * sinf(frame * 0.08f), h = MOD_EMBLEM * 0.5f;
    unsigned char c[3], q[3];
    bool front = (camEye[0] - cx) * N[0] + (camEye[2] - cz) * N[2] > 0;    // only the side you can see
    for (int y = 0; y < MOD_EMBLEM; y++)
        for (int x = 0; x < MOD_EMBLEM; x++) {
            if (!modEmblemPixel(altarMod, x, y, c)) continue;
            int w = 1;
            while (x + w < MOD_EMBLEM && modEmblemPixel(altarMod, x + w, y, q) && memcmp(q, c, 3) == 0) w++;
            float f = front ? d : -d, ox = (x - h) * d, oy = (h - y) * d;
            float o[3] = { cx + R[0] * ox + N[0] * f, cy + oy, cz + R[2] * ox + N[2] * f };
            float U[3] = { R[0] * w * d, 0, R[2] * w * d }, V[3] = { 0, -d, 0 }, T[3] = { -2 * N[0] * f, 0, -2 * N[2] * f };
            emblemQuad(o, U, V, c, glow);
            bool up = false, dn = false;                                 // the rim: where the emblem ends
            for (int k = 0; k < w; k++) { up |= !modEmblemPixel(altarMod, x + k, y - 1, q); dn |= !modEmblemPixel(altarMod, x + k, y + 1, q); }
            if (up && camEye[1] > cy) emblemQuad(o, U, T, c, glow * 0.95f);
            float ob[3] = { o[0], o[1] - d, o[2] };
            if (dn && camEye[1] <= cy + h * d) emblemQuad(ob, U, T, c, glow * 0.6f);
            if (!modEmblemPixel(altarMod, x - 1, y, q)) emblemQuad(o, T, V, c, glow * 0.75f);
            float oe[3] = { o[0] + U[0], o[1], o[2] + U[2] };
            if (!modEmblemPixel(altarMod, x + w, y, q)) emblemQuad(oe, T, V, c, glow * 0.75f);
            x += w - 1;
        }
    unsigned char mc[3];
    modColor(altarMod, mc);
    float hc[3] = { mc[0] / 255.0f * 0.3f, mc[1] / 255.0f * 0.3f, mc[2] / 255.0f * 0.3f };
    spriteFull(R3B_GLOW, T_GLOW, cx - 0.12f, cy, cz, 2.0f * grow, hc);
    for (int k = 0; k < 6; k++) {                                        // light climbing from the crystal to it
        float t = fmodf(frame * 0.012f + k / 6.0f, 1.0f), g = (1 - t) * 0.8f;
        float sc[3] = { mc[0] / 255.0f * g, mc[1] / 255.0f * g, mc[2] / 255.0f * g };
        spriteFull(R3B_GLOW, T_GLOW, cx + 0.12f * sinf(t * 7 + k), ALTAR_TOP + 1.0f + t * 0.7f, cz + 0.12f * cosf(t * 7 + k), 0.12f, sc);
    }
}

void r3Build(const C3State* s, const C3Camera* cam) {
    if (!staticBuilt) buildStatic();
    frame = s ? s->frame : frame + 1;
    if (cam) {
        camEye[0] = lx(cam->eye[0]); camEye[1] = cam->eye[1]; camEye[2] = lz(cam->eye[2]);
        camRX = cosf(cam->yaw); camRZ = -sinf(cam->yaw);
        // camera up (for particles facing the camera fully)
        float sp = sinf(cam->pitch), cp = cosf(cam->pitch);
        camUX = sinf(cam->yaw) * sp * -1.0f; camUY = cp; camUZ = cosf(cam->yaw) * sp * -1.0f;
    }
    cnt[R3B_DYNAMIC] = 0;
    cnt[R3B_GLOW] = 0;
    buildFlames();
    buildCircleFx();
    buildWallFx();
    buildGuide();
    buildAltarFx();
    buildAltarEmblem();
    buildDust();
    buildBlast();
}

static const C3Room ROOM_DEF = { NULL, NULL, NULL, NULL, { 0.035f, 0.02f, 0.065f }, 13.0f, 48.0f };
static bool solidCb(const C3State* s, float x, float z) { (void)s; return r3Solid(x, z); }
static bool camCb(const C3State* s, float x, float y, float z) { (void)s; return r3CamSolid(x, y, z); }
void r3Register(void) {
    static C3Room def;
    def = ROOM_DEF;
    def.solid = solidCb;
    def.camSolid = camCb;
    def.light = r3Light;
    def.build = r3Build;
    r3Fog(def.fogColor, &def.fogNear, &def.fogFar);
    c3RegisterRoom(ROOM_REBIRTH, &def);
    if (!staticBuilt) buildStatic();
}
