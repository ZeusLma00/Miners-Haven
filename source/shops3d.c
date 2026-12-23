// The rebirth worlds' Shops: names and the props round their fronts. See shops3d.h.
#include "shops3d.h"
#include "c3parts.h"
#include "boards3d.h"
#include "tex3d.h"
#include "vox3d.h"
#include <math.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979f
#endif

static const char* const NAMES[5]  = { "THE SHOP", "THE EMBER FORGE", "FROSTBITE OUTFITTERS", "SPORE & SPROUT", "STARFALL EMPORIUM" };
static const char* const MOTTOS[5] = {
    "Upgrades  -  Pickaxes  -  Est. Floor 1",
    "Forged hot  -  Tempered true  -  Est. Floor 1",
    "Furs  -  Picks  -  Warm hands since the first frost",
    "Spores  -  Drills  -  Grown fresh every night",
    "Drills  -  Star charts  -  Wonders from the sky",
};
const char* shops3dName(int w)  { return NAMES[w < 0 || w > 4 ? 0 : w]; }
const char* shops3dMotto(int w) { return MOTTOS[w < 0 || w > 4 ? 0 : w]; }

static const C3State* S;
static int FR;                                     // frame
static unsigned hsh(unsigned n) { n = (n << 13) ^ n; return (n * (n * n * 15731u + 789221u) + 1376312589u) & 0x7fffffffu; }
static float hf(unsigned n) { return (float)(hsh(n) % 10000) / 10000.0f; }

// ===================================================================
//  Geometry helpers (same as places3d.c's)
// ===================================================================
static void miscUVc(float uv[4][2]) {
    float u0, v0, u1, v1;
    tex3dMiscUV(MT_WHITE, &u0, &v0, &u1, &v1);
    float cu = (u0 + u1) * 0.5f, cv = (v0 + v1) * 0.5f;
    for (int i = 0; i < 4; i++) { uv[i][0] = cu; uv[i][1] = cv; }
}
static void cquad(const float p[4][3], int r, int g, int b, float shade) {
    float uv[4][2], t[3] = { r / 255.0f, g / 255.0f, b / 255.0f };
    miscUVc(uv);
    c3pQuadTint(TEX_MISC, p, uv, shade, t, 0);
}
static void crect(const float o[3], const float U[3], const float V[3], int r, int g, int b, float shade) {
    float p[4][3];
    for (int i = 0; i < 3; i++) { p[0][i] = o[i]; p[1][i] = o[i] + U[i]; p[2][i] = o[i] + U[i] + V[i]; p[3][i] = o[i] + V[i]; }
    cquad(p, r, g, b, shade);
}
static void glowRect(const float o[3], const float U[3], const float V[3], float r, float g, float b) {
    float p[4][3], uv[4][2], t[3] = { r, g, b };
    for (int i = 0; i < 3; i++) { p[0][i] = o[i]; p[1][i] = o[i] + U[i]; p[2][i] = o[i] + U[i] + V[i]; p[3][i] = o[i] + V[i]; }
    miscUVc(uv);
    c3pQuadTint(TEX_MISC, p, uv, 1.0f, t, 1.0f);
}
// flat rectangles on the axis planes: on the floor (y), on a z wall, on an x wall
static void floorRect(float x0, float z0, float x1, float z1, float y, int r, int g, int b) {
    float o[3] = { x0, y, z0 }, U[3] = { x1 - x0, 0, 0 }, V[3] = { 0, 0, z1 - z0 };
    crect(o, U, V, r, g, b, 1.0f);
}
static void cbox(float x0, float y0, float z0, float x1, float y1, float z1, int r, int g, int b) {
    int seen = meshBoxSides(x0, y0, z0, x1, y1, z1, false);
    if (!seen) return;
    float sx = x1 - x0, sy = y1 - y0, sz = z1 - z0;
    float o[5][3] = { { x0, y1, z1 }, { x1, y1, z0 }, { x1, y1, z1 }, { x0, y1, z0 }, { x0, y1, z0 } };
    float U[5][3] = { { sx, 0, 0 }, { -sx, 0, 0 }, { 0, 0, -sz }, { 0, 0, sz }, { sx, 0, 0 } };
    float V[5][3] = { { 0, -sy, 0 }, { 0, -sy, 0 }, { 0, -sy, 0 }, { 0, -sy, 0 }, { 0, 0, sz } };
    static const float SH[5] = { 0.72f, 0.62f, 0.84f, 0.78f, 1.0f };
    for (int i = 0; i < 5; i++) if (seen >> i & 1) crect(o[i], U[i], V[i], r, g, b, SH[i]);
}
static void gbox(float x0, float y0, float z0, float x1, float y1, float z1, float r, float g, float b) {   // glowing box
    float c[3] = { (x0 + x1) * 0.5f, (y0 + y1) * 0.5f, (z0 + z1) * 0.5f }, rgb[3] = { r, g, b };
    float sx = x1 - x0, sy = y1 - y0, sz = z1 - z0;
    if (fabsf(sx - sy) < 0.001f && fabsf(sy - sz) < 0.001f) { voxGlowCube(c, sx * 0.5f, rgb); return; }
    float o[6][3] = { { x0, y1, z1 }, { x1, y1, z0 }, { x1, y1, z1 }, { x0, y1, z0 }, { x0, y1, z0 }, { x0, y0, z1 } };
    float U[6][3] = { { sx, 0, 0 }, { -sx, 0, 0 }, { 0, 0, -sz }, { 0, 0, sz }, { sx, 0, 0 }, { sx, 0, 0 } };
    float V[6][3] = { { 0, -sy, 0 }, { 0, -sy, 0 }, { 0, -sy, 0 }, { 0, -sy, 0 }, { 0, 0, sz }, { 0, 0, -sz } };
    for (int i = 0; i < 6; i++) glowRect(o[i], U[i], V[i], r, g, b);
}
static void tboxT(int tex, float x0, float y0, float z0, float x1, float y1, float z1, float uvs, const float tint[3]) {
    int seen = meshBoxSides(x0, y0, z0, x1, y1, z1, false);
    if (!seen) return;
    float sx = x1 - x0, sy = y1 - y0, sz = z1 - z0;
    float o[5][3] = { { x0, y1, z1 }, { x1, y1, z0 }, { x1, y1, z1 }, { x0, y1, z0 }, { x0, y1, z0 } };
    float U[5][3] = { { sx, 0, 0 }, { -sx, 0, 0 }, { 0, 0, -sz }, { 0, 0, sz }, { sx, 0, 0 } };
    float V[5][3] = { { 0, -sy, 0 }, { 0, -sy, 0 }, { 0, -sy, 0 }, { 0, -sy, 0 }, { 0, 0, sz } };
    float W[5] = { sx, sx, sz, sz, sx }, Hh[5] = { sy, sy, sy, sy, sz };
    static const float SH[5] = { 0.72f, 0.62f, 0.84f, 0.78f, 1.0f };
    for (int i = 0; i < 5; i++) if (seen >> i & 1) c3pFaceTint(tex, o[i], U[i], V[i], 0, Hh[i] * uvs, W[i] * uvs, 0, SH[i], tint);
}
static void glowSprite(float x, float y, float z, float size, float r, float g, float b) {
    float c[3] = { r, g, b };
    c3pSprite(MT_GLOW, x, y, z, size, c);
}
static void glowCube(float x, float y, float z, float half, float r, float g, float b) {
    float c[3] = { x, y, z }, rgb[3] = { r, g, b };
    voxGlowCube(c, half, rgb);
}

void shops3dFog(int w, float out[3]) {
    static const float F[5][3] = { { 0.08f, 0.06f, 0.05f }, { 0.11f, 0.04f, 0.03f }, { 0.07f, 0.08f, 0.11f }, { 0.04f, 0.06f, 0.05f }, { 0.03f, 0.03f, 0.08f } };
    if (w < 0 || w > 4) w = 0;
    memcpy(out, F[w], sizeof F[w]);
}

// ===================================================================
//  Props for the shop fronts
// ===================================================================
static void flame(float x, float y, float z, float size, unsigned seed) {   // a flickering stack of glowing cubes
    for (int i = 0; i < 5; i++) {
        float t = fmodf(FR * 0.07f + i * 0.21f + hf(seed) * 3, 1.0f);
        float h = t * size * 1.6f, s = size * (0.42f - t * 0.32f);
        float jx = sinf(FR * 0.19f + i * 2.1f + seed) * size * 0.12f, jz = cosf(FR * 0.17f + i * 1.3f) * size * 0.12f;
        float r = 1.0f, g = 0.75f - t * 0.5f, b = 0.25f - t * 0.2f;
        glowCube(x + jx, y + h, z + jz, s, r, g, b > 0 ? b : 0);
    }
    glowSprite(x, y + size * 0.4f, z, size * 3.2f, 0.6f, 0.3f, 0.1f);
}
static void embers(float x, float y, float z, float spread, float height, int n, unsigned seed) {   // sparks drifting up
    for (int i = 0; i < n; i++) {
        float t = fmodf(FR * (0.006f + hf(seed + i) * 0.006f) + hf(seed + i * 7), 1.0f);
        float ex = x + (hf(seed + i * 3) - 0.5f) * spread + sinf(FR * 0.05f + i) * 0.08f;
        float ez = z + (hf(seed + i * 5) - 0.5f) * spread + cosf(FR * 0.04f + i) * 0.08f;
        glowCube(ex, y + t * height, ez, 0.018f * (1.0f - t * 0.6f), 1.0f, 0.55f + 0.3f * (1 - t), 0.15f);
    }
}
static void anvil(float x, float y, float z, float s) {                          // facing +z / -z, horn toward -x
    cbox(x - 0.16f * s, y, z - 0.12f * s, x + 0.16f * s, y + 0.06f * s, z + 0.12f * s, 58, 56, 62);
    cbox(x - 0.09f * s, y + 0.06f * s, z - 0.07f * s, x + 0.09f * s, y + 0.18f * s, z + 0.07f * s, 66, 64, 70);
    cbox(x - 0.22f * s, y + 0.18f * s, z - 0.1f * s, x + 0.24f * s, y + 0.27f * s, z + 0.1f * s, 84, 82, 90);
    cbox(x - 0.34f * s, y + 0.21f * s, z - 0.05f * s, x - 0.22f * s, y + 0.27f * s, z + 0.05f * s, 84, 82, 90);   // the horn
    cbox(x - 0.4f * s, y + 0.23f * s, z - 0.025f * s, x - 0.34f * s, y + 0.27f * s, z + 0.025f * s, 84, 82, 90);
    cbox(x - 0.2f * s, y + 0.27f * s, z - 0.09f * s, x + 0.22f * s, y + 0.275f * s, z + 0.09f * s, 150, 150, 160);   // worn bright top
}


static void tinyShroom(float x, float y, float z, float s, float r, float g, float b) {   // a glowing button mushroom
    cbox(x - s * 0.3f, y, z - s * 0.3f, x + s * 0.3f, y + s * 1.2f, z + s * 0.3f, 230, 222, 200);
    gbox(x - s, y + s * 1.2f, z - s, x + s, y + s * 1.7f, z + s, r, g, b);
}

// ===================================================================
//  The props round the Shop in town (its front: x -12, z 14.05 .. 19.95, facing +x; the house is bldg3d.c's)
// ===================================================================
#define FX   (-12.0f)          // the front's plane
#define DOOR_Z 15.35f          // the door
static bool near3(float x, float z, float d) {
    float e[3];
    c3pCamera(e, NULL, NULL);
    return (e[0] - x) * (e[0] - x) + (e[2] - z) * (e[2] - z) < d * d;
}
static void outsideForge(int part) {
    float fx = FX + 0.9f, fz = 21.0f;
    if (part == 1) {
        // anvil on a stump, a quench barrel, a rack of tools
        static const float ST[3] = { 0.8f, 0.62f, 0.5f };
        tboxT(TEX_DARKWOOD, fx + 0.9f - 0.3f, 0, fz - 0.3f, fx + 0.9f + 0.3f, 0.55f, fz + 0.3f, 0.8f, ST);
        anvil(fx + 0.9f, 0.55f, fz, 1.6f);
        cbox(FX + 0.05f, 0, 13.35f, FX + 0.85f, 0.9f, 14.15f, 90, 60, 40);
        cbox(FX + 0.03f, 0.2f, 13.33f, FX + 0.87f, 0.26f, 14.17f, 56, 54, 60);
        cbox(FX + 0.03f, 0.64f, 13.33f, FX + 0.87f, 0.7f, 14.17f, 56, 54, 60);
        floorRect(FX + 0.1f, 13.4f, FX + 0.8f, 14.1f, 0.88f, 30, 44, 54);
        for (int i = 0; i < 3; i++) {                                                // picks leaning on the wall
            float z = 14.14f + i * 0.2f, hy = i * 0.12f;
            cbox(FX + 0.05f, 0, z - 0.03f, FX + 0.12f, 1.3f - hy, z + 0.03f, 120, 84, 52);
            cbox(FX + 0.04f, 1.25f - hy, z - 0.22f, FX + 0.14f, 1.34f - hy, z + 0.22f, 120, 120, 130);
        }
        // the fire basket's tripod
        for (int k = 0; k < 3; k++) {
            float a = k * 2.094f;
            for (int s = 0; s < 5; s++) {
                float t = s / 5.0f, lx = fx + cosf(a) * 0.35f * (1 - t), lz = fz + sinf(a) * 0.35f * (1 - t);
                cbox(lx - 0.03f, t * 0.9f, lz - 0.03f, lx + 0.03f, t * 0.9f + 0.2f, lz + 0.03f, 50, 48, 54);
            }
        }
        cbox(fx - 0.3f, 0.9f, fz - 0.3f, fx + 0.3f, 1.05f, fz + 0.3f, 52, 48, 52);
        return;
    }
    float pulse = 0.82f + 0.18f * sinf(FR * 0.05f);
    for (int i = 0; i < 4; i++) gbox(fx - 0.22f + i * 0.12f, 1.05f, fz - 0.15f + (i & 1) * 0.15f, fx - 0.14f + i * 0.12f, 1.1f, fz - 0.07f + (i & 1) * 0.15f, 1.0f, 0.45f * pulse, 0.1f);
    flame(fx, 1.05f, fz, 0.3f, 4242);
    embers(fx, 1.2f, fz, 0.3f, 3.0f, 8, 4300);
    embers(-14.9f, 7.8f, 20.3f, 0.5f, 2.5f, 6, 4400);                               // sparks out of the chimney
    gbox(fx + 0.65f, 1.05f, fz - 0.06f, fx + 1.15f, 1.1f, fz + 0.06f, 1.0f, 0.55f + 0.2f * pulse, 0.15f);   // a hot bar on the anvil
}
static void outsideFrost(int part) {
    if (part == 1) return;                                                           // (drifts, the snowman and the sled: bldg3d.c)
    for (int i = 0; i < 4; i++) {                                                    // little flakes falling off the roof
        float t = fmodf(FR * 0.004f + i * 0.25f, 1.0f);
        glowCube(FX + 0.4f + t * 0.4f, 5.9f - t * 5.8f, 14.0f + i * 1.7f + sinf(FR * 0.03f + i) * 0.2f, 0.02f, 0.9f, 0.93f, 1.0f);
    }
}
static void outsideFungal(int part) {
    if (part == 1) {                                                                 // moss in the grass (the mushrooms: bldg3d.c)
        for (int i = 0; i < 12; i++) floorRect(FX + hf(i + 3120) * 1.6f, 12.0f + hf(i + 3130) * 10.0f, FX + 0.25f + hf(i + 3120) * 1.6f, 12.2f + hf(i + 3130) * 10.0f, 0.02f, 80, 130, 56);
        return;
    }
    for (int i = 0; i < 9; i++) tinyShroom(FX + 0.15f + hf(i + 3200) * 0.4f, 0, 13.2f + i * 0.85f, 0.04f + hf(i + 3210) * 0.03f,
                                           i % 3 == 0 ? 0.3f : i % 3 == 1 ? 1.0f : 0.5f, i % 3 == 0 ? 1.0f : i % 3 == 1 ? 0.45f : 1.0f, i % 3 == 0 ? 0.9f : i % 3 == 1 ? 1.0f : 0.5f);
    for (int i = 0; i < 10; i++) {                                                   // spores rising off the big mushroom
        float t = fmodf(FR * 0.002f + hf(i + 3300), 1.0f);
        glowCube(FX - 0.3f + (hf(i + 3310) - 0.5f) * 2.4f + sinf(FR * 0.02f + i) * 0.2f, 3.8f + t * 3.0f, 21.4f + (hf(i + 3320) - 0.5f) * 2.4f, 0.025f, 0.6f, 1.0f, 0.75f);
    }
}
static void outsideCelestial(int part) {
    float tw = FR * 0.04f;
    if (part == 1) {
        // a star-lantern post (the telescope: bldg3d.c)
        float lx = FX + 1.0f, lz = 21.3f;
        cbox(lx - 0.18f, 0, lz - 0.18f, lx + 0.18f, 0.2f, lz + 0.18f, 236, 234, 246);
        cbox(lx - 0.06f, 0.2f, lz - 0.06f, lx + 0.06f, 2.6f, lz + 0.06f, 228, 192, 96);
        return;
    }
    {   // the star lantern: a spinning gold star with a glow
        float lx = FX + 1.0f, lz = 21.3f, y = 2.85f + 0.06f * sinf(FR * 0.04f);
        glowCube(lx, y, lz, 0.12f, 1.0f, 0.92f, 0.6f);
        float a = FR * 0.03f;
        for (int k = 0; k < 4; k++) glowCube(lx + cosf(a + k * 1.5708f) * 0.2f, y, lz + sinf(a + k * 1.5708f) * 0.2f, 0.05f, 1.0f, 0.85f, 0.45f);
        glowSprite(lx, y, lz, 1.6f, 0.45f, 0.4f, 0.2f);
    }
    for (int i = 0; i < 5; i++) {                                                    // crystals orbiting over the roof
        float a = FR * 0.012f + i * 1.2566f, cx = FX - 2.0f + cosf(a) * 2.2f, cz = 17.0f + sinf(a) * 3.4f, cy = 7.6f + 0.25f * sinf(FR * 0.03f + i);
        gbox(cx - 0.08f, cy - 0.16f, cz - 0.08f, cx + 0.08f, cy + 0.16f, cz + 0.08f, 0.6f + 0.2f * sinf(tw + i), 0.55f, 1.0f);
        glowSprite(cx, cy, cz, 0.9f, 0.22f, 0.2f, 0.4f);
    }
    for (int i = 0; i < 8; i++) {                                                    // stardust round the door
        float t = fmodf(FR * 0.003f + hf(i + 3400), 1.0f);
        float k = 0.6f + 0.4f * sinf(tw * 2 + i);
        glowCube(FX + 0.3f + hf(i + 3410) * 1.2f, 3.6f - t * 3.4f, DOOR_Z - 1.2f + hf(i + 3420) * 2.4f, 0.016f, k, k * 0.95f, k * 0.7f);
    }
}
void shops3dBuildOutside(const C3State* s, int part) {
    if (!s || s->cave < 1 || s->cave > 4) return;
    S = s; FR = s->frame;
    if (part != 1 && !near3(FX, 17.0f, 45.0f)) return;
    if (part == 0) { shops3dBuildOutside(s, 1); part = 2; }
    switch (s->cave) {
    case 1: outsideForge(part); break;
    case 2: outsideFrost(part); break;
    case 3: outsideFungal(part); break;
    default: outsideCelestial(part); break;
    }
}
bool shops3dOutsideSolid(int world, float x, float z) {
    switch (world) {
    case 1: return (x > FX + 0.4f && x < FX + 2.2f && z > 20.5f && z < 21.6f) || (x < FX + 0.9f && x > FX && z > 13.25f && z < 14.25f)
                || (x > -15.6f && x < -14.2f && z > 19.7f && z < 20.9f);                     // the chimney
    case 2: return (x > FX + 0.5f && x < FX + 1.5f && z > 20.8f && z < 21.8f) || (x > FX + 0.65f && x < FX + 1.55f && z > 13.2f && z < 15.0f);
    case 3: return (x > FX - 0.8f && x < FX + 0.2f && z > 20.9f && z < 21.9f) || (x > FX + 0.3f && x < FX + 0.75f && z > 13.7f && z < 14.2f)
                || (x > FX + 0.4f && x < FX + 0.8f && z > 22.0f && z < 22.4f) || (x > FX + 0.95f && x < FX + 1.25f && z > 13.45f && z < 13.75f);
    case 4: return (x > FX + 0.75f && x < FX + 1.25f && z > 21.05f && z < 21.55f) || (x > FX + 0.7f && x < FX + 1.7f && z > 13.45f && z < 14.45f);
    default: return false;
    }
}
