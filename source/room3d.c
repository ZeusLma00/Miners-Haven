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
#define CIRCLE_Z   R3_CIRCLE_Z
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
static bool blastOn(void);
static bool blownOut(float x, float z);
static void blastLightAt(float x, float y, float z, float shade, float out[3]);
void r3Light(float x, float y, float z, float shade, float out[3]) {
    if (nLamps == 0) initLamps();
    lightLocal(lx(x), y, lz(z), shade, out);
    if (blastOn()) blastLightAt(lx(x), y, lz(z), shade, out);
}

// ===================================================================
//  Batches
// ===================================================================
static Vtx3* buf[R3B_NUM];
static int   cnt[R3B_NUM];
static Batch3 bat[R3B_NUM];
static const int CAP[R3B_NUM] = { R3_CAP_STATIC, R3_CAP_DYNAMIC, R3_CAP_SMOKE, R3_CAP_GLOW };
static int   staticVer;
static bool  staticBuilt;

Batch3* r3Batch(int which) { bat[which].v = buf[which]; bat[which].n = cnt[which]; return &bat[which]; }
int r3StaticVersion(void) { return staticVer; }

// one quad in room coordinates; c = per-corner colors
static void quadC(int b, const float p[4][3], const float uv[4][2], const float c[4][3]) {
    if (!buf[b] || cnt[b] + 4 > 4 * CAP[b]) return;
    Vtx3* v = &buf[b][cnt[b]];
    for (int i = 0; i < 4; i++) {
        v[i].x = p[i][0]; v[i].y = p[i][1]; v[i].z = p[i][2];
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
    float u0, v0, u1, v1, in = 0.5f / t.w;                    // (half a pixel in: the blast draws these smoothed)
    tileUV(t, in, in, 1 - in, 1 - in, &u0, &v0, &u1, &v1);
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
        if (blownOut(t->x, t->z)) continue;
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
            if (blownOut(x, z)) continue;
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
    if (blastOn() && fxT > 3) return;                                    // blown to bits (buildBlast throws the splinters)
    float p = (150 + 90 * sinf(frame * 0.06f)) / 255.0f;
    float k = 0.85f;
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
    float ga = 0.10f + 0.05f * sinf(frame * 0.06f);
    float gc[3] = { ga * 0.8f, ga * 0.35f, ga * 1.0f };
    floorQuad(R3B_GLOW, T_GLOW, 0, 0.08f, CIRCLE_Z, CIRCLE_R * 1.3f, CIRCLE_R * 1.3f, 0, false, false, gc, 1);
    // light shafts from the opening
    for (int i = 0; i < 4; i++) {
        float x = -1.35f + i * 0.9f + 0.22f * sinf(frame * 0.02f + i);
        float a = 0.11f + 0.06f * sinf(frame * 0.03f + i * 1.3f);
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
        float spin = frame * 0.02f + i * 1.3f, hh = 0.36f, rr = 0.2f;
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
        float y = fmodf(hashf(k * 7 + 3) * 6.0f - frame * 0.004f, 6.0f) + 0.3f;
        if (y < 0.3f) y += 6.0f;                    // (fmodf keeps the minus sign)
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
//  The rebirth blast (chase #41, redone for V1.8.2: "make it more realistic").
//  fxT counts frames from the moment you say yes (main.c FX_*, in step with its sound).
//  Everything is worked out from fxT alone, so both eyes and any frame rate agree:
//    0      a white flash; a fireball bursts out of the rune circle, faster than you can follow
//    0-25   the shock front crosses the floor, shatters the crystals, blows out the torches
//    5-70   the fireball climbs, cools from white to orange to soot, hits the roof and rolls
//           along it both ways down the hall; rubble with smoke trails, sparks that bounce
//    40-100 black smoke rolls over the camera, roof stones fall, embers drift, cracks glow
//    64-    as the fire dies a star lights up inside it and swells until it swallows the screen (main.c's white).
//           (chase: no standing around waiting for it)
//  The fire really lights the hall: r3BlastLight below.
// ===================================================================
#define BLAST_LAST  132                                         // main.c's screen is solid white from here on
#define BLAST_Y     2.6f                                        // where the light sits
static const Tile T_SPARK = { R3T_SPARK_X, R3T_SPARK_Y, 8, 32 };
static float clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
static float smooth(float a, float b, float v) { v = clamp01((v - a) / (b - a)); return v * v * (3 - 2 * v); }
static bool blastOn(void) { return fxT > 0 && fxT <= BLAST_LAST; }
// the shock front's reach over the floor
static float shockR(float t) { return 0.6f + 0.62f * t; }
static bool blownOut(float x, float z) {                       // torches: out once the front has passed
    float dz = z - CIRCLE_Z;
    return blastOn() && x * x + dz * dz < shockR((float)fxT) * shockR((float)fxT);
}
// The fire's brightness (0..1) and color right now
static float fireNow(float t, float col[3]) {
    float k = t < 6 ? 1 : 0.24f + 0.76f * expf(-(t - 6) / 48.0f);
    k *= 0.93f + 0.07f * sinf(t * 0.9f) * sinf(t * 0.37f + 1.0f);
    float w = expf(-t / 12.0f), s = smooth(68, 106, t);         // white at first; starlight at the end
    col[0] = 1.0f;
    col[1] = 0.46f + 0.46f * w - 0.10f * clamp01(t / 110.0f);
    col[2] = 0.13f + 0.72f * w;
    k += (1 - k) * s;
    col[0] += (0.86f - col[0]) * s; col[1] += (0.74f - col[1]) * s; col[2] += (1.0f - col[2]) * s;
    return k;
}
// added to the light on you and your pets (r3Light)
static void blastLightAt(float x, float y, float z, float shade, float out[3]) {
    float c[3], k = fireNow((float)fxT, c);
    float dz = z - CIRCLE_Z, dy = y - BLAST_Y, d2 = x * x + dy * dy + dz * dz;
    k *= 1.1f * shade / (1 + d2 * 0.05f);
    for (int i = 0; i < 3; i++) out[i] = fminf(1.9f, out[i] + c[i] * k);
}

// ---- the hall lit by the fire -------------------------------------
// Made once, during the flash: every face of the room turned toward the fireball, cut into pieces of
// a unit at most, with how much of its light gets there in the vertex colors. Pillars stand in the
// way and throw shadows. room3d_gpu.c draws it on top of the room, times r3BlastTint.
static Batch3 lightBat;
static float pillarShadow(float x, float z) {
    float k = 1;
    for (int i = 0; i < 8; i++) {
        float px = i & 1 ? PILLAR_X : -PILLAR_X, pz = PILLAR_Z[i >> 1];
        float ex = x - px, ez = z - pz;
        if (ex * ex + ez * ez < 0.62f) continue;                 // the pillar itself: its own facing does it
        float vx = x, vz = z - CIRCLE_Z, wx = px, wz = pz - CIRCLE_Z;
        float l2 = vx * vx + vz * vz, f = l2 > 0 ? (wx * vx + wz * vz) / l2 : 0;
        if (f <= 0 || f >= 1) continue;
        float ox = wx - vx * f, oz = wz - vz * f;
        k *= smooth(0.34f, 0.72f, sqrtf(ox * ox + oz * oz));
    }
    return k;
}
static void buildBlastLight(void) {
    lightBat.n = 0;
    if (!lightBat.v) lightBat.v = (Vtx3*)malloc(sizeof(Vtx3) * 4 * R3_CAP_LIGHT);
    if (!lightBat.v) return;
    float su0, sv0, su1, sv1;
    r3TileUV(R3T_SKY_X, R3T_SKY_Y, 32, 32, &su0, &sv0, &su1, &sv1);
    for (int q = 0; q + 3 < cnt[R3B_STATIC]; q += 4) {
        const Vtx3* v = &buf[R3B_STATIC][q];
        float um = (v[0].u + v[2].u) * 0.5f, vm = (v[0].v + v[2].v) * 0.5f;
        if (um > su0 && um < su1 && vm < sv0 && vm > sv1) continue;   // the night sky
        float U[3] = { v[1].x - v[0].x, v[1].y - v[0].y, v[1].z - v[0].z }, V[3] = { v[3].x - v[0].x, v[3].y - v[0].y, v[3].z - v[0].z };
        if (U[0] * U[0] + U[1] * U[1] + U[2] * U[2] < 1e-6f) { U[0] = v[2].x - v[3].x; U[1] = v[2].y - v[3].y; U[2] = v[2].z - v[3].z; }
        float n[3] = { V[1] * U[2] - V[2] * U[1], V[2] * U[0] - V[0] * U[2], V[0] * U[1] - V[1] * U[0] };
        float nl = sqrtf(n[0] * n[0] + n[1] * n[1] + n[2] * n[2]);
        if (nl < 1e-6f) continue;
        if (fabsf(n[1]) > 0.9f * nl && (v[0].y < 0.06f ? n[1] < 0 : v[0].y > HGT - 0.01f && n[1] > 0)) nl = -nl;   // floor and roof face into the room
        for (int i = 0; i < 3; i++) n[i] /= nl;
        float mx = (v[0].x + v[2].x) * 0.5f, my = (v[0].y + v[2].y) * 0.5f, mz = (v[0].z + v[2].z) * 0.5f;
        if (n[0] * -mx + n[1] * (BLAST_Y - my) + n[2] * (CIRCLE_Z - mz) <= 0) continue;      // turned away
        float lu = sqrtf(U[0] * U[0] + U[1] * U[1] + U[2] * U[2]), lv = sqrtf(V[0] * V[0] + V[1] * V[1] + V[2] * V[2]);
        int nu = lu > 1.05f ? 2 : 1, nv = lv > 1.05f ? 2 : 1;
        for (int j = 0; j < nv; j++)
            for (int i = 0; i < nu; i++) {
                if (lightBat.n + 4 > 4 * R3_CAP_LIGHT) return;
                Vtx3* o = &lightBat.v[lightBat.n];
                float best = 0;
                for (int k = 0; k < 4; k++) {
                    float a = (i + (k == 1 || k == 2)) / (float)nu, b = (j + (k >= 2)) / (float)nv;
                    float w[4] = { (1 - a) * (1 - b), a * (1 - b), a * b, (1 - a) * b };
                    float p[5] = { 0, 0, 0, 0, 0 };
                    for (int c = 0; c < 4; c++) {
                        p[0] += v[c].x * w[c]; p[1] += v[c].y * w[c]; p[2] += v[c].z * w[c]; p[3] += v[c].u * w[c]; p[4] += v[c].v * w[c];
                    }
                    float x = p[0], z = p[2];
                    float dx = -x, dy = BLAST_Y - p[1], dz = CIRCLE_Z - z, d = sqrtf(dx * dx + dy * dy + dz * dz) + 1e-3f;
                    float l = (n[0] * dx + n[1] * dy + n[2] * dz) / d;
                    l = (0.25f + 0.75f * clamp01(l)) * 1.9f / (1 + d * d * 0.024f) * pillarShadow(x, z);
                    if (l > best) best = l;
                    o[k].x = p[0] + n[0] * 0.012f; o[k].y = p[1] + n[1] * 0.012f; o[k].z = p[2] + n[2] * 0.012f;   // (just clear of the wall)
                    o[k].u = p[3]; o[k].v = p[4];
                    o[k].r = o[k].g = o[k].b = fminf(l, 1.6f);
                }
                if (best > 0.02f) lightBat.n += 4;
            }
    }
}
Batch3* r3BlastLight(void) { return blastOn() && lightBat.v ? &lightBat : NULL; }
void r3BlastTint(float out[3]) {
    float k = fireNow((float)fxT, out);
    for (int i = 0; i < 3; i++) out[i] = clamp01(out[i] * k);
}

float r3BlastDim(void) { return blastOn() ? 1 - 0.45f * smooth(3, 22, (float)fxT) : 1; }

// ---- fire and smoke puffs -----------------------------------------
// Collected first, then drawn from the back to the front (they're see-through)
typedef struct { float x, y, z, d, size, rot, c[3], lit; short tile; bool flip; } Puff;
#define MAX_PUFFS 200
static Puff   puff[MAX_PUFFS];
static int    nPuffs;
static float  camFwd[3];
enum { PF_HOT, PF_FIRE, PF_EMBER, PF_COAL, PF_SMOKE, PF_SMOKE2, PF_HAZE };
// c = its own color; lit = 0: glows by itself, 1: lit by the room and the fire
static void addPuff(int tile, float x, float y, float z, float size, unsigned seed, float turn, float r, float g, float b, float lit) {
    if (nPuffs >= MAX_PUFFS || size < 0.05f) return;
    float dx = x - camEye[0], dy = y - camEye[1], dz = z - camEye[2];
    float d = dx * camFwd[0] + dy * camFwd[1] + dz * camFwd[2];
    if (d < 0.7f) return;
    if (d < 2.6f) size *= 0.35f + 0.65f * (d - 0.7f) / 1.9f;     // right in your face: smaller, or it's just a brown screen
    float side = fabsf(dx * camRX + dz * camRZ);
    if (side > d * 1.05f + size) return;                         // off screen
    Puff* p = &puff[nPuffs++];
    p->x = x; p->y = y; p->z = z; p->d = d; p->size = size; p->tile = (short)tile;
    p->rot = hashf(seed * 3 + 71) * 6.2832f + turn; p->flip = (hash32(seed + 5) & 1) != 0;
    p->c[0] = r; p->c[1] = g; p->c[2] = b; p->lit = lit;
}
static int puffCmp(const void* a, const void* b) {
    float d = ((const Puff*)b)->d - ((const Puff*)a)->d;
    return d < 0 ? -1 : d > 0;
}
static void drawPuffs(float t, float firey) {
    float fc[3], fk = fireNow(t, fc);
    qsort(puff, (size_t)nPuffs, sizeof puff[0], puffCmp);
    for (int i = 0; i < nPuffs; i++) {
        const Puff* q = &puff[i];
        Tile T = { R3T_PUFF_X(q->tile), R3T_PUFF_Y(q->tile), R3T_PUFF_S, R3T_PUFF_S };
        float u0, v0, u1, v1, ca = cosf(q->rot) * q->size * 0.5f, sa = sinf(q->rot) * q->size * 0.5f;
        tileUV(T, q->flip ? 1.f : 0.f, 0, q->flip ? 0.f : 1.f, 1, &u0, &v0, &u1, &v1);
        float uv[4][2] = { { u0, v0 }, { u1, v0 }, { u1, v1 }, { u0, v1 } }, p[4][3], c[4][3];
        for (int k = 0; k < 4; k++) {
            float sx = k == 1 || k == 2 ? 1.f : -1.f, sy = k < 2 ? 1.f : -1.f;
            float a = sx * ca - sy * sa, b = sx * sa + sy * ca;
            p[k][0] = q->x + camRX * a + camUX * b; p[k][1] = q->y + camUY * b; p[k][2] = q->z + camRZ * a + camUZ * b;
            float l[3] = { 1, 1, 1 };
            if (q->lit > 0) {                                    // smoke: dark, except where it faces the fire
                float dx = p[k][0], dy = p[k][1] - firey, dz = p[k][2] - CIRCLE_Z;
                float f = 2.6f * fk / (1 + (dx * dx + dy * dy + dz * dz) * 0.10f);
                for (int j = 0; j < 3; j++) l[j] = 1 + (0.5f + f * fc[j] - 1) * q->lit;
            }
            for (int j = 0; j < 3; j++) c[k][j] = fminf(1.95f, q->c[j] * l[j]);
        }
        quadC(R3B_SMOKE, p, uv, c);
    }
}

// ---- flying things: thrown from (0, y0, circle), fall, bounce twice, roll to a stop ----
static void fly(float a, float r0, float sp, float up, float y0, float floor, float u, float out[3], float vel[3]) {
    const float G = 11.0f;
    float d = r0, y = y0, h = sp, v = up, left = u;
    for (int b = 0; ; b++) {
        float land = (v + sqrtf(v * v + 2 * G * fmaxf(y - floor, 0))) / G;
        if (left < land) { d += h * left; y += v * left - 0.5f * G * left * left; v -= G * left; break; }
        d += h * land; y = floor; left -= land;
        v = (G * land - v) * 0.36f; h *= 0.5f;
        if (b == 2 || v < 0.4f) { d += h * 0.3f * (1 - expf(-left * 3)); v = 0; h = 0; break; }
    }
    float x = sinf(a) * d, z = cosf(a) * d + CIRCLE_Z, sx = 1, sz = 1;
    const float WX = W - 0.25f;
    if (x > WX) { x = WX - (x - WX) * 0.4f; sx = -0.4f; }          // off the walls
    if (x < -WX) { x = -WX - (x + WX) * 0.4f; sx = -0.4f; }
    if (z > -0.3f) { z = -0.3f - (z + 0.3f) * 0.4f; sz = -0.4f; }
    if (z < -LEN + 0.3f) { z = -LEN + 0.3f - (z + LEN - 0.3f) * 0.4f; sz = -0.4f; }
    out[0] = x; out[1] = y; out[2] = z;
    vel[0] = sinf(a) * h * sx; vel[1] = v; vel[2] = cosf(a) * h * sz;
}
// a broken block of the hall's stone, tumbling
static void blastRock(const float p[3], float h, float spin, unsigned seed, const float base[3], float hot, float fk, const float fc[3]) {
    if ((p[0] - camEye[0]) * camFwd[0] + (p[1] - camEye[1]) * camFwd[1] + (p[2] - camEye[2]) * camFwd[2] < 1.6f) return;   // not in your face
    float a = spin, b = spin * 0.7f + seed, ca = cosf(a), sa = sinf(a), cb = cosf(b), sb = sinf(b);
    float R[3][3] = { { cb, sa * sb, ca * sb }, { 0, ca, -sa }, { -sb, sa * cb, ca * cb } };
    float s[3] = { h * (0.75f + 0.6f * hashf(seed + 1)), h * (0.6f + 0.4f * hashf(seed + 2)), h * (0.75f + 0.5f * hashf(seed + 3)) };
    float dx = -p[0], dy = BLAST_Y - p[1], dz = CIRCLE_Z - p[2], dl = sqrtf(dx * dx + dy * dy + dz * dz) + 0.01f;
    float fall = 1.5f * fk / (1 + dl * dl * 0.05f);
    float u0, v0, u1, v1;
    tileUV(T_WALL, 0.03f, 0.05f, 0.42f, 0.44f, &u0, &v0, &u1, &v1);
    static const signed char F[6][3] = { { 0, 1, 2 }, { 0, 2, 1 }, { 1, 2, 0 }, { 1, 0, 2 }, { 2, 0, 1 }, { 2, 1, 0 } };   // normal, right, down
    for (int f = 0; f < 6; f++) {
        float sg = f & 1 ? -1.f : 1.f;
        int n = F[f][0], uu = F[f][1], vv = F[f][2];
        float N[3], ctr[3];
        for (int k = 0; k < 3; k++) { N[k] = R[k][n] * sg; ctr[k] = p[k] + N[k] * s[n]; }
        if (N[0] * (ctr[0] - camEye[0]) + N[1] * (ctr[1] - camEye[1]) + N[2] * (ctr[2] - camEye[2]) >= 0) continue;
        float l = clamp01((N[0] * dx + N[1] * dy + N[2] * dz) / dl) * fall, amb = 0.5f + 0.22f * N[1];
        float q[4][3], uv[4][2] = { { u0, v0 }, { u1, v0 }, { u1, v1 }, { u0, v1 } }, c[4][3];
        for (int k = 0; k < 4; k++) {
            float e = (k == 1 || k == 2 ? s[uu] : -s[uu]), g = (k >= 2 ? s[vv] : -s[vv]);
            float ch = 1 - 0.22f * hashf(seed * 9 + (unsigned)(f * 4 + k));      // chipped corners
            for (int j = 0; j < 3; j++) {
                q[k][j] = ctr[j] + (R[j][uu] * e + R[j][vv] * g) * ch;
                c[k][j] = fminf(1.95f, base[j] * (amb + l * fc[j]) + hot * (j == 0 ? 1.5f : j == 1 ? 0.5f : 0.1f));
            }
        }
        quadC(R3B_DYNAMIC, q, uv, c);
    }
}
// a line of light along the way something is going, as you see it
static void streak(const float p[3], const float vel[3], float len, float w, const float col[3]) {
    float e[3] = { p[0] - camEye[0], p[1] - camEye[1], p[2] - camEye[2] };
    float s[3] = { vel[1] * e[2] - vel[2] * e[1], vel[2] * e[0] - vel[0] * e[2], vel[0] * e[1] - vel[1] * e[0] };
    float sl = sqrtf(s[0] * s[0] + s[1] * s[1] + s[2] * s[2]), vl = sqrtf(vel[0] * vel[0] + vel[1] * vel[1] + vel[2] * vel[2]);
    if (sl < 1e-4f || vl < 1e-4f) return;
    float q[4][3], uv[4][2], c[4][3], u0, v0, u1, v1;
    tileUV(T_SPARK, 0, 0, 1, 1, &u0, &v0, &u1, &v1);
    for (int k = 0; k < 4; k++) {
        float a = (k == 0 || k == 3 ? -w : w) / sl, b = (k >= 2 ? -len : 0.06f) / vl;
        for (int j = 0; j < 3; j++) { q[k][j] = p[j] + s[j] * a + vel[j] * b; c[k][j] = col[j]; }
        uv[k][0] = k == 0 || k == 3 ? u0 : u1; uv[k][1] = k < 2 ? v0 : v1;
    }
    quadC(R3B_GLOW, q, uv, c);
}
// one glowing piece of a crack in the floor: bright down the middle, fading to both sides
static void crackBit(const float a[2], const float b[2], float wa, float wb, const float col[3]) {
    float dx = b[0] - a[0], dz = b[1] - a[1], l = sqrtf(dx * dx + dz * dz) + 1e-4f, nx = -dz / l, nz = dx / l;
    float q[4][3] = { { a[0] - nx * wa, 0.075f, a[1] - nz * wa }, { a[0] + nx * wa, 0.075f, a[1] + nz * wa },
                      { b[0] + nx * wb, 0.075f, b[1] + nz * wb }, { b[0] - nx * wb, 0.075f, b[1] - nz * wb } };
    float uv[4][2], c[4][3], u0, v0, u1, v1;
    tileUV(T_GLOW, 0.02f, 0.5f, 0.98f, 0.5f, &u0, &v0, &u1, &v1);
    for (int k = 0; k < 4; k++) { uv[k][0] = k == 0 || k == 3 ? u0 : u1; uv[k][1] = v0; memcpy(c[k], col, 12); }
    quadC(R3B_GLOW, q, uv, c);
}

// A glow as wide as size at the crater, but drawn close to you, so nothing in the hall cuts a hard edge into it
static void glare(Tile T, float y, float size, const float col[3]) {
    float dx = -camEye[0], dy = y - camEye[1], dz = CIRCLE_Z - camEye[2];
    float d = dx * camFwd[0] + dy * camFwd[1] + dz * camFwd[2];
    if (d < 0.5f) return;
    float f = d > 2.0f ? 2.0f / d : 1;
    spriteFull(R3B_GLOW, T, camEye[0] + dx * f, camEye[1] + dy * f, camEye[2] + dz * f, size * f, col);
}

// The blast has a camera of its own (chase, playtest of V1.8.3: yours ended up inside the guide's robe): down the
// hall, over everyone's heads, so the fire, you and the guide are all in the picture and nothing stands in front.
// It takes over during the white flash, is pushed back by the shock, then drawn toward the star.
static bool blastFilm(const C3State* s, float eye[3], float* yaw, float* pitch) {
    (void)s;
    if (fxT <= 0) return false;                                  // (held until the screen is black and you're reborn)
    float t = fxT < BLAST_LAST ? (float)fxT : (float)BLAST_LAST;
    float back = 1 - expf(-t / 16.0f), in = smooth(58, 126, t);
    float x = 1.3f - 0.5f * in, y = 2.7f + 0.3f * back - 0.2f * in, z = -7.4f + 1.7f * back - 2.0f * in;
    float dx = -x, dy = 2.55f + 0.45f * smooth(6, 50, t) - 0.4f * in - y, dz = CIRCLE_Z - z;
    eye[0] = R3_ORIGIN_X + x; eye[1] = y; eye[2] = R3_ORIGIN_Z + z;
    *yaw = atan2f(-dx, -dz);
    *pitch = atan2f(dy, sqrtf(dx * dx + dz * dz));
    return true;
}

static void buildBlast(void) {
    if (!blastOn()) {
        if (fxT == 0 && lightBat.v) { free(lightBat.v); lightBat.v = NULL; lightBat.n = 0; }
        return;
    }
    if (!lightBat.v) buildBlastLight();
    const float t = (float)fxT, cz = CIRCLE_Z;
    const bool low = c3Detail == C3_DETAIL_LOW;
    float fc[3], fk = fireNow(t, fc);
    float firey = 1.4f + 2.4f * (1 - expf(-t / 45.0f));
    nPuffs = 0;

    // ---- the fireball: hot gas thrown out hard, stopped by the air, then climbing ----
    {
        const int N = low ? 34 : 62;
        for (int i = 0; i < N; i++) {
            float h1 = hashf(i * 23 + 1), h2 = hashf(i * 23 + 2), h3 = hashf(i * 23 + 3);
            float ey = 1 - 1.35f * (i + 0.5f) / N, er = sqrtf(1 - ey * ey), a = i * 2.39996f + h1 * 0.5f;
            float reach = (1.8f + 2.5f * h2) * (1 - expf(-t / (7.0f + 7.0f * h3)));
            float rise = (0.9f + 2.6f * h1 * (1.2f - 0.6f * h2)) * powf(t / 60.0f, 1.25f) * 2.0f;
            float size = (1.5f + 1.2f * h3) * (0.30f + 0.70f * (1 - expf(-t / 10.0f))) * (1 + t * 0.0042f);
            float hr = er * reach, y = 1.25f + ey * reach * 0.95f + rise;
            float x = sinf(a) * hr, z = cosf(a) * hr * 1.3f;                // (the hall is long: more of it goes that way)
            float roof = HGT - 0.2f - size * 0.36f, over = y - roof;
            if (over > 0) {
                if (hr < 1.1f && i % 3 == 0) y = fminf(y, HGT + 1.1f);        // some of it goes up through the opening
                else {                                                    // the rest rolls away along the roof
                    y = roof - 0.35f * sinf(over * 1.3f) * h1;
                    float k = 1 + over * 0.75f / (hr + 0.7f);
                    x *= k; z *= k * 1.15f;
                }
            }
            float wx = W - size * 0.35f;                                  // walls turn it down the hall
            if (fabsf(x) > wx) { z += (z > 0 ? 1.f : -1.f) * (fabsf(x) - wx) * 0.8f; x = x > 0 ? wx : -wx; }
            z += cz;
            if (z > -0.8f) z = -0.8f;
            if (y < size * 0.30f) y = size * 0.30f;
            float age = t / (78.0f + 74.0f * h2) + 0.10f * (hr > 2.2f), turn = (h3 - 0.5f) * 0.02f * t;
            float fl = 1 + 0.10f * sinf(t * 0.5f + i * 1.7f);
            if (age < 0.17f)      addPuff(PF_HOT, x, y, z, size, (unsigned)i, turn, 1.45f * fl, 1.40f * fl, 1.25f * fl, 0);
            else if (age < 0.42f) addPuff(PF_FIRE, x, y, z, size, (unsigned)i, turn, 1.45f * fl, 1.28f * fl, 1.1f * fl, 0);
            else if (age < 0.72f) addPuff(PF_EMBER, x, y, z, size, (unsigned)i, turn, 1.6f * fl, 1.22f * fl, 1.0f, 0.12f);
            else if (age < 1.0f)  addPuff(PF_COAL, x, y, z, size, (unsigned)i, turn, 1.6f, 1.22f, 1.05f, 0.35f);
            else                  addPuff(PF_SMOKE, x, y, z, size, (unsigned)i, turn, 0.55f, 0.47f, 0.48f, 1);
        }
    }
    // ---- the dust the shock front tears off the floor, climbing the walls where it hits them ----
    if (t > 2) {
        const int N = low ? 16 : 30;
        for (int i = 0; i < N; i++) {
            float h1 = hashf(i * 19 + 401), h2 = hashf(i * 19 + 402), a = (i + h1) * 6.2832f / N;
            float r = 1.3f + (8.5f + 3.5f * h2) * (1 - expf(-t / 24.0f)) + t * 0.012f;
            float size = (1.5f + 1.1f * h2) * (0.4f + 0.6f * clamp01(t / 16.0f)) * (1 + t * 0.012f);
            float x = sinf(a) * r, z = cz + cosf(a) * r * 1.1f, y = size * 0.30f + 0.002f * t;
            float wx = W - size * 0.3f;
            if (fabsf(x) > wx) { y += fminf((fabsf(x) - wx) * 0.45f, 2.6f); x = x > 0 ? wx : -wx; }
            if (z > -0.6f || z < -LEN + 0.6f) continue;
            addPuff(i % 4 == 0 && t < 60 ? PF_SMOKE2 : PF_HAZE, x, y, z, size, (unsigned)(i + 400), (h1 - 0.5f) * 0.02f * t, 0.78f, 0.70f, 0.72f, 1);
        }
    }
    // ---- black smoke filling the hall from the roof down, over the camera ----
    if (t > 42) {
        const int N = low ? 8 : 14;
        for (int i = 0; i < N; i++) {
            float h1 = hashf(i * 29 + 701), h2 = hashf(i * 29 + 702), u = (t - 42 - 26 * h1) / 60.0f;
            if (u <= 0) continue;
            float toCam = (i & 1) ? 1.f : (camEye[2] < cz ? -1.f : 1.f);  // half of it comes your way
            float x = (h2 - 0.5f) * 8.5f, z = cz + (i & 1 ? (h1 - 0.5f) * 10 : toCam * (2.0f + 2.2f * u));
            float size = 2.0f + 1.6f * smooth(0, 1.2f, u) + 0.5f * h1, y = HGT - 1.0f - 2.6f * smooth(0.2f, 1.7f, u) * (0.4f + 0.8f * h2);
            size *= clamp01(u * 3);
            addPuff(i % 3 ? PF_SMOKE : PF_SMOKE2, x, y, z, size, (unsigned)(i + 700), (h1 - 0.5f) * 0.6f * u, 0.46f, 0.40f, 0.43f, 1);
        }
    }

    // ---- rubble: the floor blown out, the roof coming down, crystal splinters ----
    static const float STONE[3] = { 1.8f, 1.75f, 1.65f }, GEM[3] = { 1.9f, 1.1f, 2.2f };
    float sec = t / 60.0f;
    for (int i = 0; i < (low ? 26 : 46); i++) {
        float h1 = hashf(i * 13 + 1), h2 = hashf(i * 13 + 2), h3 = hashf(i * 13 + 3), p[3], v[3];
        bool gem = i % 5 == 4;
        float size = gem ? 0.05f + 0.05f * h3 : 0.045f + 0.15f * h3 * h3 * h3;
        float a = h1 * 6.2832f, sp = 3.0f + 8.0f * h2, up = 3.2f + 6.5f * h3 * (1.1f - 0.5f * h2);
        fly(a, 0.8f, sp, up, gem ? 2.4f : 0.2f, size * 0.7f, sec, p, v);
        float still = v[0] == 0 && v[2] == 0 ? 0.8f : sec, hot = gem ? 0.15f : clamp01(0.75f - sec * 1.1f) * (h2 > 0.4f);
        blastRock(p, size, still * (6 + 8 * h1), (unsigned)(i * 31 + 7), gem ? GEM : STONE, hot, fk, fc);
        if (!gem && i < 16 && i % 2 == 0)                             // the big ones drag smoke behind them
            for (int k = 1; k <= 5; k++) {
                float s2 = sec - k * 0.055f, e[3], w[3];
                if (s2 <= 0.02f || sec > 1.15f) break;
                fly(a, 0.8f, sp, up, 0.2f, size * 0.7f, s2, e, w);
                float g = clamp01(1.4f - sec * 1.6f - k * 0.18f);
                addPuff(g > 0.55f ? PF_EMBER : k > 2 ? PF_HAZE : PF_SMOKE, e[0], e[1] + k * 0.02f, e[2], 0.22f + 0.13f * k + sec * 0.3f, (unsigned)(i * 8 + k + 900), 0,
                        0.6f + 0.7f * g, 0.5f + 0.4f * g, 0.5f, g > 0.55f ? 0 : 1);
            }
    }
    for (int i = 0; i < (low ? 8 : 16); i++) {                          // roof stones, and the grit that falls with them
        float h1 = hashf(i * 17 + 201), h2 = hashf(i * 17 + 202), h3 = hashf(i * 17 + 203), p[3], v[3];
        float u = sec - 0.40f - 1.5f * h1;                            // (the sound's rubble starts at 0.35 s)
        if (u <= 0) continue;
        bool rim = i % 3 == 0;                                       // off the edge of the opening, or anywhere on the roof
        float a = h2 * 6.2832f, r = rim ? HOLE_HW + 0.3f : 2.5f + 7.0f * h3, size = 0.07f + 0.15f * h2 * h3;
        fly(a, r * (fabsf(sinf(a)) > 0.6f ? 0.6f : 1.0f), 0.5f, 0, HGT - 0.4f, size * 0.7f, u, p, v);
        blastRock(p, size, (v[1] == 0 ? 1.0f : u) * (3 + 5 * h1), (unsigned)(i * 37 + 11), STONE, 0, fk, fc);
        if (u < 0.8f) addPuff(PF_HAZE, p[0], p[1] + 0.5f, p[2], 0.8f + u, (unsigned)(i + 1200), u, 0.6f, 0.55f, 0.6f, 1);
        else if (u > 1.08f && u < 1.9f) addPuff(PF_HAZE, p[0], 0.3f, p[2], 0.5f + 1.2f * (u - 1.08f), (unsigned)(i + 1230), u, 0.6f, 0.55f, 0.6f, 1);
    }

    // ---- the scorched floor, then all the smoke over it ----
    {
        float r = 4.3f * (1 - expf(-t / 6.0f)), c[3] = { 0.10f, 0.075f, 0.08f };
        Tile T = { R3T_PUFF_X(PF_SMOKE2), R3T_PUFF_Y(PF_SMOKE2), R3T_PUFF_S, R3T_PUFF_S };
        floorQuad(R3B_SMOKE, T, 0, 0.06f, cz, r, r, 0.4f, false, false, c, 1);
    }
    drawPuffs(t, firey);

    // ---- cracks running out from the crater, molten inside ----
    {
        float k = (0.55f + 0.45f * expf(-t / 50.0f)) * (0.88f + 0.12f * sinf(t * 0.21f));
        for (int i = 0; i < 11; i++) {
            float a = (i + 0.6f * hashf(i * 5 + 9)) * 6.2832f / 11, r = 0.5f, p[2] = { sinf(a) * r, cz + cosf(a) * r };
            float len = 3.2f + 3.6f * hashf(i * 5 + 8), grown = len * (1 - expf(-t / 9.0f)), wid = 0.17f + 0.09f * hashf(i * 5 + 6);
            for (int s = 0; s < 6; s++) {
                float seg = len / 6, f0 = s / 6.0f, f1 = (s + 1) / 6.0f;
                if (grown < seg * s + 0.05f) break;
                float l = fminf(seg, grown - seg * s);
                a += (hashf(i * 41 + s * 7) - 0.5f) * 1.25f;
                float q[2] = { p[0] + sinf(a) * l, p[1] + cosf(a) * l };
                if (fabsf(q[0]) > W - 0.2f || q[1] < DAIS1_Z) break;
                float h = k * (1.1f - 0.6f * f0), c[3] = { 1.6f * h, 0.62f * h * (1.1f - 0.5f * f0), 0.14f * h };
                crackBit(p, q, wid * (1.05f - f0), wid * (1.05f - f1), c);
                if (s >= 1 && s <= 3 && (hash32((unsigned)(i * 7 + s)) & 1)) {      // a side crack
                    float b = a + ((hash32((unsigned)(i * 3 + s)) & 2) ? 0.9f : -0.9f), m = l * 0.8f, e[2] = { p[0] + sinf(b) * m, p[1] + cosf(b) * m };
                    for (int j = 0; j < 3; j++) c[j] *= 0.7f;
                    if (fabsf(e[0]) < W - 0.2f && e[1] > DAIS1_Z) crackBit(p, e, wid * 0.55f, 0.02f, c);
                }
                p[0] = q[0]; p[1] = q[1];
            }
        }
    }
    // ---- the shock front: a thin bright edge over the floor, and the shell of squeezed air above it ----
    if (t < 26) {
        float r = shockR(t), k = 0.8f * (1 - t / 26.0f), u0, v0, u1, v1;
        tileUV(T_GLOW, 0.5f, 0.05f, 0.5f, 0.5f, &u0, &v0, &u1, &v1);
        for (int shell = 0; shell < (t < 16 ? 2 : 1); shell++)
            for (int i = 0; i < 32; i++) {
                float q[4][3], uv[4][2], c[4][3];
                for (int j = 0; j < 4; j++) {
                    float a = (i + (j == 1 || j == 2)) * 6.2832f / 32, in = j < 2 ? 0 : 1, rr = r - (1 - in) * (shell ? 0.45f + r * 0.12f : 1.2f);
                    float s = sinf(a) * rr, e = cosf(a) * rr;
                    if (shell) { q[j][0] = camRX * s + camUX * e; q[j][1] = 1.2f + camUY * e; q[j][2] = cz + camRZ * s + camUZ * e; }
                    else       { q[j][0] = s; q[j][1] = 0.09f; q[j][2] = cz + e; }
                    uv[j][0] = u0; uv[j][1] = in > 0 ? v1 : v0;
                    float g = k * (shell ? 0.35f : 1);
                    c[j][0] = g; c[j][1] = 0.85f * g; c[j][2] = 0.72f * g;
                }
                if (shell ? q[2][1] < 0 && q[3][1] < 0 : fabsf(q[0][0]) > W && fabsf(q[1][0]) > W) continue;
                quadC(R3B_GLOW, q, uv, c);
            }
    }
    // ---- sparks: white hot, cooling, bouncing; then embers floating on the hot air ----
    for (int i = 0; i < (low ? 26 : 56); i++) {
        float h1 = hashf(i * 11 + 301), h2 = hashf(i * 11 + 302), h3 = hashf(i * 11 + 303), p[3], v[3];
        float u = sec - 0.25f * h3 * h3, life = 0.7f + 1.1f * h2;
        if (u <= 0.01f || u > life) continue;
        fly(h1 * 6.2832f, 0.6f, 4 + 11 * h2, 2 + 8 * h3, 1.0f, 0.05f, u, p, v);
        float k = 1.5f * (1 - u / life), f = u / life;
        float c[3] = { k, k * (0.92f - 0.62f * f), k * (0.70f - 0.75f * f > 0 ? 0.70f - 0.75f * f : 0) };
        if (v[0] == 0 && v[2] == 0) continue;
        streak(p, v, 0.10f + 0.05f * sqrtf(v[0] * v[0] + v[1] * v[1] + v[2] * v[2]), 0.030f, c);
    }
    if (t > 26)
        for (int i = 0; i < (low ? 16 : 34); i++) {
            float h1 = hashf(i * 7 + 501), h2 = hashf(i * 7 + 502), h3 = hashf(i * 7 + 503);
            float u = (t - 26 - 50 * h3) / 60.0f;
            if (u <= 0) continue;
            float a = h1 * 6.2832f + u * 0.5f, r = 1.0f + 5.0f * h2 + 0.5f * u;
            float x = sinf(a) * r + 0.25f * sinf(t * 0.07f + i), z = cz + cosf(a) * r * 1.5f, y = 0.4f + 4.5f * h3 + (0.8f + h1) * u + 0.2f * sinf(t * 0.11f + i * 2);
            if (y > HGT - 0.2f || fabsf(x) > W - 0.2f) continue;
            float k = (0.75f + 0.45f * sinf(t * 0.35f + i * 3)) * clamp01(u * 4) * (1 - smooth(1.0f, 1.9f, u));
            float c[3] = { 1.5f * k, 0.55f * k, 0.12f * k };
            spriteFull(R3B_GLOW, T_GLOW, x, y, z, 0.10f + 0.06f * h2, c);
        }
    // ---- the glare: the burning heart early on, the air lit up around it, starlight at the end ----
    {
        float k = expf(-t / 14.0f);
        if (k > 0.04f) {
            float c[3] = { 1.5f * k, 1.25f * k, 0.9f * k };
            glare(T_GLOW, 1.6f + t * 0.03f, 3.0f + 5.0f * clamp01(t / 14.0f), c);
        }
        float s = smooth(64, 112, t);
        k = 0.34f * fk * (1 - s);                                 // (the star's own glow takes over: one full screen less to blend)
        float c[3] = { k * fc[0], k * fc[1], k * fc[2] };
        if (k > 0.02f) glare(T_GLOW, firey, 10.0f, c);
        if (s > 0) {
            float a[3] = { 1.5f * s, 1.25f * s, 1.9f * s }, b[3] = { 1.9f * s, 1.8f * s, 1.9f * s };
            glare(T_GLOW, 2.4f, 2.0f + 15.0f * s, a);
            glare(T_GLOW, 2.4f, 0.8f + 6.0f * s, b);
            glare(T_STAR, 2.4f, 1.0f + 7.0f * s * (0.9f + 0.1f * sinf(t * 0.8f)), b);
        }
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
        camUX = sinf(cam->yaw) * sp; camUY = cp; camUZ = cosf(cam->yaw) * sp;
        camFwd[0] = -sinf(cam->yaw) * cp; camFwd[1] = sp; camFwd[2] = -cosf(cam->yaw) * cp;
    }
    cnt[R3B_DYNAMIC] = 0;
    cnt[R3B_SMOKE] = 0;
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

static const C3Room ROOM_DEF = { NULL, NULL, NULL, NULL, { 0.035f, 0.02f, 0.065f }, 13.0f, 48.0f, NULL };
static bool solidCb(const C3State* s, float x, float z) { (void)s; return r3Solid(x, z); }
static bool camCb(const C3State* s, float x, float y, float z) { (void)s; return r3CamSolid(x, y, z); }
void r3Register(void) {
    static C3Room def;
    def = ROOM_DEF;
    def.solid = solidCb;
    def.camSolid = camCb;
    def.light = r3Light;
    def.build = r3Build;
    def.film = blastFilm;
    r3Fog(def.fogColor, &def.fogNear, &def.fogFar);
    c3RegisterRoom(ROOM_REBIRTH, &def);
    if (!staticBuilt) buildStatic();
}
