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
static void floorGlow(float x0, float z0, float x1, float z1, float y, float r, float g, float b) {
    float o[3] = { x0, y, z0 }, U[3] = { x1 - x0, 0, 0 }, V[3] = { 0, 0, z1 - z0 };
    glowRect(o, U, V, r, g, b);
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
// a box with its bottom too (things that hang or float)
static void cbox6(float x0, float y0, float z0, float x1, float y1, float z1, int r, int g, int b) {
    cbox(x0, y0, z0, x1, y1, z1, r, g, b);
    float o[3] = { x0, y0, z1 }, U[3] = { x1 - x0, 0, 0 }, V[3] = { 0, 0, z0 - z1 };
    crect(o, U, V, r, g, b, 0.55f);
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
static void boardFace(int area, const float o[3], const float U[3], const float V[3], float minLight) {
    float u0, v0, u1, v1;
    boardsUV(area, &u0, &v0, &u1, &v1);
    float p[4][3], c[4][3];
    for (int i = 0; i < 3; i++) { p[0][i] = o[i]; p[1][i] = o[i] + U[i]; p[2][i] = o[i] + U[i] + V[i]; p[3][i] = o[i] + V[i]; }
    float uv[4][2] = { { u0, v0 }, { u1, v0 }, { u1, v1 }, { u0, v1 } };
    for (int k = 0; k < 4; k++) {
        c3pLight(p[k][0], p[k][1], p[k][2], 1.0f, c[k]);
        for (int j = 0; j < 3; j++) if (c[k][j] < minLight) c[k][j] = minLight;
    }
    meshQuadC(TEX_BOARD, p, uv, c);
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

static void icicle(float x, float y, float z, float len) {                     // hangs down from y
    float w = 0.05f;
    for (int i = 0; i < 4 && w > 0.008f; i++) {
        float y1 = y - len * i / 4, y0 = y - len * (i + 1) / 4;
        cbox6(x - w, y0, z - w, x + w, y1, z + w, 200 + i * 10, 228 + i * 6, 246);
        w *= 0.68f;
    }
}

static void mushroom(float x, float y, float z, float stem, float capR, int cr, int cg, int cb, bool glowGills, float gr, float gg, float gb) {
    float sw = capR * 0.28f;
    cbox(x - sw, y, z - sw, x + sw, y + stem, z + sw, 236, 226, 206);
    cbox(x - sw * 1.2f, y, z - sw * 1.2f, x + sw * 1.2f, y + stem * 0.12f, z + sw * 1.2f, 214, 200, 176);
    cbox6(x - capR, y + stem, z - capR, x + capR, y + stem + capR * 0.35f, z + capR, cr, cg, cb);
    cbox(x - capR * 0.7f, y + stem + capR * 0.35f, z - capR * 0.7f, x + capR * 0.7f, y + stem + capR * 0.6f, z + capR * 0.7f, cr, cg, cb);
    cbox(x - capR * 0.35f, y + stem + capR * 0.6f, z - capR * 0.35f, x + capR * 0.35f, y + stem + capR * 0.72f, z + capR * 0.35f, cr, cg, cb);
    for (int i = 0; i < 5; i++) {                                                    // spots
        float a = i * 1.26f + x, rr = capR * (i == 4 ? 0 : 0.5f);
        float sx = x + cosf(a) * rr, sz = z + sinf(a) * rr, sy = y + stem + capR * (i == 4 ? 0.72f : 0.6f);
        cbox(sx - capR * 0.1f, sy, sz - capR * 0.1f, sx + capR * 0.1f, sy + 0.012f, sz + capR * 0.1f, 250, 244, 232);
    }
    if (glowGills) floorGlow(x - capR * 0.95f, z - capR * 0.95f, x + capR * 0.95f, z + capR * 0.95f, y + stem - 0.004f, gr, gg, gb);
}
static void tinyShroom(float x, float y, float z, float s, float r, float g, float b) {   // a glowing button mushroom
    cbox(x - s * 0.3f, y, z - s * 0.3f, x + s * 0.3f, y + s * 1.2f, z + s * 0.3f, 230, 222, 200);
    gbox(x - s, y + s * 1.2f, z - s, x + s, y + s * 1.7f, z + s, r, g, b);
}

// ===================================================================
//  The shop fronts in town (the Shop's facade: x -12, z 13.8 .. 20.2, facing +x)
// ===================================================================
#define FX   (-12.0f)          // the facade plane
#define DOOR_Z 15.35f          // the door in the facade art
static bool near3(float x, float z, float d) {
    float e[3];
    c3pCamera(e, NULL, NULL);
    return (e[0] - x) * (e[0] - x) + (e[2] - z) * (e[2] - z) < d * d;
}
// The 3D slate roof behind the facade (cave3d.c gableRoof), re-dressed per world:
// rust tiles + glowing ember seams, a blanket of snow with icicles, a red mushroom cap
// with white spots, midnight slate with a gold ridge and stars.
static void roofDress(int w) {
    float fw, fh;
    if (!c3PlacedSize(SPOT_SHOP, &fw, &fh)) { fw = 6.4f; fh = 7.0f; }
    const float eave = 0.3f, wm = 17.0f;
    float bw = fw * 0.9f, bh = fh * 0.62f, half = bw * 0.5f + eave;
    float top = bh + half * 0.75f;
    if (top > fh - 0.05f) top = fh - 0.05f;
    if (top < bh + 0.4f) top = bh + 0.4f;
    float ey = bh - 0.12f, xb = FX - 4.5f - eave, xf = FX - 0.06f + eave, lift = 0.03f;
    float lu = xf - xb, lv = sqrtf(half * half + (top - ey) * (top - ey));
    for (int side = 0; side < 2; side++) {
        float we = side ? wm + half : wm - half, sh = side ? 0.72f : 0.95f;
        float o[3] = { xb, top + lift, wm }, U[3] = { lu, 0, 0 }, V[3] = { 0, ey - top, we - wm };
        // a point on this slope: s along the ridge (0 back .. 1 front), t down the slope (0 ridge .. 1 eave)
#define SP(out, s_, t_) do { (out)[0] = o[0] + U[0] * (s_); (out)[1] = o[1] + V[1] * (t_) + 0.008f; (out)[2] = o[2] + V[2] * (t_); } while (0)
        if (w == 1) {
            static const float RUST[3] = { 1.35f, 0.62f, 0.5f };
            c3pFaceTint(TEX_ROOF, o, U, V, 0, lv * 0.5f, lu * 0.5f, 0, sh, RUST);
            float a[3], b[3];
            SP(a, 0, 0.985f); SP(b, 1, 0.985f);
            float gu[3] = { b[0] - a[0], 0, 0 }, gv[3] = { 0, V[1] * 0.015f, V[2] * 0.015f };
            glowRect(a, gu, gv, 1.0f, 0.42f, 0.12f);                                           // the eave glows
        } else if (w == 2) {
            crect(o, U, V, 236, 242, 252, sh);                                                // a blanket of snow
            for (int i = 0; i < 6; i++) {                                                     // drifts on it
                float p[3]; SP(p, 0.1f + i * 0.15f, 0.35f + hf(i + side * 9 + 3500) * 0.4f);
                cbox(p[0] - 0.3f, p[1] - 0.02f, p[2] - 0.18f, p[0] + 0.3f, p[1] + 0.08f, p[2] + 0.18f, 244, 248, 255);
            }
            float zE = we + (side ? 0.04f : -0.04f);
            for (int i = 0; i < 14; i++) {                                                    // icicles along the eave
                float x = xb + 0.2f + i * (lu - 0.4f) / 13 + hf(i + side * 20 + 3540) * 0.08f;
                icicle(x, ey + lift, zE, 0.15f + hf(i + side * 20 + 3560) * 0.35f);
            }
            float a[3]; SP(a, 1, 1);                                                          // the snow lip over the gable edge
            for (int k = 0; k < 8; k++) {
                float t0 = k / 8.0f, t1 = (k + 1) / 8.0f, p0[3], p1[3];
                SP(p0, 1, t0); SP(p1, 1, t1);
                float z0 = fminf(p0[2], p1[2]), z1 = fmaxf(p0[2], p1[2]);
                cbox(xf - 0.02f, fminf(p0[1], p1[1]) - 0.04f, z0, xf + 0.1f, fmaxf(p0[1], p1[1]) + 0.06f, z1, 240, 246, 255);
            }
            (void)a;
        } else if (w == 3) {
            crect(o, U, V, 186, 56, 62, sh);                                                  // a mushroom cap of a roof
            for (int i = 0; i < 9; i++) {
                float p[3]; SP(p, 0.08f + hf(i + side * 11 + 3600) * 0.84f, 0.15f + hf(i + side * 11 + 3620) * 0.7f);
                float r = 0.14f + hf(i + 3640) * 0.12f, su[3] = { r * 2, 0, 0 }, sv[3] = { 0, V[1] * r * 1.6f / lv, V[2] * r * 1.6f / lv };
                p[0] -= r;
                crect(p, su, sv, 250, 240, 226, sh);
            }
            for (int i = 0; i < 16; i++) {                                                    // moss dripping off the eave
                float x = xb + 0.15f + i * (lu - 0.3f) / 15, len = 0.08f + hf(i + side * 30 + 3660) * 0.3f;
                float zE = we + (side ? 0.03f : -0.03f);
                cbox(x - 0.05f, ey - len, zE - 0.03f, x + 0.05f, ey + lift, zE + 0.03f, 80 + (i % 3) * 12, 136, 58);
            }
        } else {
            static const float NIGHT[3] = { 0.5f, 0.48f, 1.05f };
            c3pFaceTint(TEX_ROOF, o, U, V, 0, lv * 0.5f, lu * 0.5f, 0, sh, NIGHT);
            for (int i = 0; i < 7; i++) {                                                     // gold stars set in the slate
                float p[3]; SP(p, 0.1f + hf(i + side * 13 + 3700) * 0.8f, 0.15f + hf(i + side * 13 + 3720) * 0.7f);
                float r = 0.05f, su[3] = { r * 2, 0, 0 }, sv[3] = { 0, V[1] * r * 2 / lv, V[2] * r * 2 / lv };
                p[0] -= r;
                glowRect(p, su, sv, 1.0f, 0.86f, 0.45f);
            }
            float zE = we + (side ? 0.03f : -0.03f);
            cbox(xb, ey - 0.06f, zE - 0.04f, xf, ey + 0.04f, zE + 0.04f, 228, 192, 96);           // gold gutter
        }
#undef SP
    }
    if (w == 4) cbox(xb, top - 0.02f, wm - 0.07f, xf, top + 0.1f, wm + 0.07f, 236, 200, 104);   // the gold ridge
    if (w == 2) cbox(xb, top - 0.02f, wm - 0.12f, xf, top + 0.12f, wm + 0.12f, 244, 248, 255);  // snow on the ridge
}
// the name board over the door (all rebirth worlds)
static void frontSign(void) {
    // hung out in front of the wall (clear of the roof's eave), over the door
    float sx = FX + 0.36f;
    float o[3] = { sx + 0.02f, 4.85f, DOOR_Z + 1.25f }, U[3] = { 0, 0, -2.0f }, V[3] = { 0, -1.0f, 0 };
    boardFace(SIGN_SHOPFRONT, o, U, V, 0.45f);
    cbox(sx - 0.05f, 3.82f, DOOR_Z - 0.78f, sx, 4.88f, DOOR_Z + 1.28f, 60, 50, 46);        // the backing plank
    for (int k = 0; k < 2; k++) {                                                         // iron brackets into the wall
        float z = k ? DOOR_Z - 0.55f : DOOR_Z + 1.05f;
        cbox(FX, 4.66f, z - 0.03f, sx - 0.05f, 4.72f, z + 0.03f, 50, 48, 54);
        cbox(FX, 4.0f, z - 0.03f, sx - 0.05f, 4.06f, z + 0.03f, 50, 48, 54);
    }
}
static void outsideForge(int part) {
    float fx = FX + 0.9f, fz = 21.0f;
    if (part == 1) {
        // a brick chimney up the side of the building
        static const float BR[3] = { 0.62f, 0.34f, 0.27f };
        tboxT(TEX_STONE, -15.4f, 0, 19.9f, -14.4f, 7.6f, 20.7f, 1.0f, BR);
        tboxT(TEX_STONE, -15.5f, 7.4f, 19.8f, -14.3f, 7.8f, 20.8f, 1.0f, BR);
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
        roofDress(1);
        frontSign();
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
    if (part == 1) {
        // snow on the roof edge, the awning and the sills, icicles, drifts, a sled of furs
        roofDress(2);
        cbox(FX, 3.72f, 16.6f, FX + 0.42f, 3.86f, 20.1f, 240, 244, 250);
        for (int i = 0; i < 10; i++) icicle(FX + 0.3f, 3.72f, 16.75f + i * 0.33f, 0.1f + hf(i + 3030) * 0.25f);
        for (int k = 0; k < 3; k++) {                                                 // drifts against the wall
            float h = 0.45f - k * 0.14f, d = 0.7f - k * 0.2f;
            cbox(FX, 0, 17.0f + k * 0.2f, FX + d, h, 20.4f - k * 0.3f, 236 + k * 4, 240 + k * 4, 248);
            cbox(FX, 0, 13.4f + k * 0.15f, FX + d * 0.8f, h * 0.8f, 14.7f - k * 0.2f, 236 + k * 4, 240 + k * 4, 248);
        }
        // a snowman by the corner, with a scarf and a pick
        float sx = FX + 1.0f, sz = 21.3f;
        cbox(sx - 0.42f, 0, sz - 0.42f, sx + 0.42f, 0.72f, sz + 0.42f, 244, 246, 252);
        cbox(sx - 0.34f, 0.1f, sz - 0.46f, sx + 0.34f, 0.62f, sz + 0.46f, 244, 246, 252);
        cbox(sx - 0.3f, 0.72f, sz - 0.3f, sx + 0.3f, 1.22f, sz + 0.3f, 244, 246, 252);
        cbox(sx - 0.22f, 1.22f, sz - 0.22f, sx + 0.22f, 1.62f, sz + 0.22f, 244, 246, 252);
        cbox(sx - 0.24f, 1.16f, sz - 0.24f, sx + 0.24f, 1.26f, sz + 0.24f, 200, 50, 56);
        cbox(sx + 0.18f, 0.88f, sz - 0.24f, sx + 0.25f, 1.18f, sz - 0.12f, 200, 50, 56);
        cbox(sx + 0.22f, 1.38f, sz - 0.03f, sx + 0.4f, 1.44f, sz + 0.03f, 240, 140, 50);   // carrot nose
        cbox(sx + 0.22f, 1.48f, sz - 0.12f, sx + 0.24f, 1.53f, sz - 0.07f, 30, 30, 34);
        cbox(sx + 0.22f, 1.48f, sz + 0.07f, sx + 0.24f, 1.53f, sz + 0.12f, 30, 30, 34);
        cbox(sx - 0.25f, 1.62f, sz - 0.25f, sx + 0.25f, 1.67f, sz + 0.25f, 40, 40, 46);    // a little hat
        cbox(sx - 0.16f, 1.67f, sz - 0.16f, sx + 0.16f, 1.9f, sz + 0.16f, 40, 40, 46);
        cbox(sx, 0.7f, sz + 0.3f, sx + 0.05f, 1.5f, sz + 0.35f, 140, 100, 64);              // stick arm with a pick
        cbox(sx - 0.15f, 1.45f, sz + 0.28f, sx + 0.2f, 1.52f, sz + 0.37f, 140, 200, 230);
        // a sled with fur bundles
        float lx = FX + 1.1f, lz = 14.1f;
        cbox(lx - 0.4f, 0.12f, lz - 0.75f, lx + 0.4f, 0.2f, lz + 0.75f, 150, 104, 60);
        cbox(lx - 0.42f, 0, lz - 0.8f, lx - 0.34f, 0.12f, lz + 0.8f, 90, 90, 100);
        cbox(lx + 0.34f, 0, lz - 0.8f, lx + 0.42f, 0.12f, lz + 0.8f, 90, 90, 100);
        cbox(lx - 0.42f, 0.08f, lz + 0.8f, lx + 0.42f, 0.3f, lz + 0.88f, 90, 90, 100);
        cbox(lx - 0.34f, 0.2f, lz - 0.6f, lx + 0.34f, 0.5f, lz + 0.1f, 236, 236, 240);
        cbox(lx - 0.3f, 0.2f, lz + 0.15f, lx + 0.3f, 0.45f, lz + 0.65f, 150, 120, 90);
        cbox(lx - 0.36f, 0.32f, lz - 0.62f, lx + 0.36f, 0.36f, lz + 0.67f, 200, 50, 56);
        frontSign();
        return;
    }
    for (int i = 0; i < 4; i++) {                                                    // little flakes falling off the roof
        float t = fmodf(FR * 0.004f + i * 0.25f, 1.0f);
        glowCube(FX + 0.4f + t * 0.4f, 5.9f - t * 5.8f, 14.0f + i * 1.7f + sinf(FR * 0.03f + i) * 0.2f, 0.02f, 0.9f, 0.93f, 1.0f);
    }
}
static void outsideFungal(int part) {
    float pulse = 0.85f + 0.15f * sinf(FR * 0.03f);
    if (part == 1) {
        mushroom(FX - 0.3f, 0, 21.4f, 3.4f, 1.5f, 186, 50, 60, false, 0, 0, 0);       // a towering mushroom at the corner
        mushroom(FX + 0.6f, 0, 22.2f, 1.2f, 0.6f, 160, 90, 180, false, 0, 0, 0);
        mushroom(FX + 0.5f, 0, 13.95f, 1.6f, 0.75f, 230, 150, 70, false, 0, 0, 0);
        mushroom(FX + 1.1f, 0, 13.6f, 0.8f, 0.4f, 186, 50, 60, false, 0, 0, 0);
        // moss on the roof edge and awning, vines hanging down
        roofDress(3);
        cbox(FX, 3.72f, 16.6f, FX + 0.4f, 3.84f, 20.1f, 84, 136, 58);
        for (int i = 0; i < 8; i++) {                                                 // vines down off the awning
            float z = 16.8f + i * 0.42f + hf(i + 3100) * 0.15f, len = 0.25f + hf(i + 3110) * 0.7f;
            cbox(FX + 0.3f, 3.72f - len, z - 0.02f, FX + 0.34f, 3.72f, z + 0.02f, 70, 120, 50);
            for (float y = 3.72f - len + 0.08f; y < 3.68f; y += 0.22f) cbox(FX + 0.28f, y, z - 0.06f, FX + 0.36f, y + 0.05f, z + 0.06f, 96, 160, 66);
        }
        for (int i = 0; i < 12; i++) floorRect(FX + hf(i + 3120) * 1.6f, 12.0f + hf(i + 3130) * 10.0f, FX + 0.25f + hf(i + 3120) * 1.6f, 12.2f + hf(i + 3130) * 10.0f, 0.02f, 80, 130, 56);
        frontSign();
        return;
    }
    floorGlow(FX - 1.4f, 20.0f, FX + 0.8f, 22.8f, 3.395f, 0.55f * pulse, 0.25f * pulse, 0.45f * pulse);   // under the big cap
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
        // gold trim on the roof edge and the awning, a star-lantern post, a telescope
        roofDress(4);
        cbox(FX, 3.72f, 16.6f, FX + 0.3f, 3.82f, 20.1f, 228, 192, 96);
        float lx = FX + 1.0f, lz = 21.3f;
        cbox(lx - 0.18f, 0, lz - 0.18f, lx + 0.18f, 0.2f, lz + 0.18f, 236, 234, 246);
        cbox(lx - 0.06f, 0.2f, lz - 0.06f, lx + 0.06f, 2.6f, lz + 0.06f, 228, 192, 96);
        float bx = FX + 1.2f, bz = 13.95f;
        for (int k = 0; k < 3; k++) {
            float a = k * 2.094f + 0.3f;
            for (int s = 0; s < 6; s++) {
                float t = s / 6.0f, px = bx + cosf(a) * 0.5f * (1 - t), pz = bz + sinf(a) * 0.5f * (1 - t);
                cbox(px - 0.03f, t * 1.2f, pz - 0.03f, px + 0.03f, t * 1.2f + 0.22f, pz + 0.03f, 180, 140, 70);
            }
        }
        for (int s = 0; s < 14; s++) {
            float t = s / 13.0f, px = bx - 0.3f + t * 0.9f, py = 1.3f + t * 1.0f, pz = bz + 0.2f - t * 0.5f, r = 0.08f - t * 0.025f;
            cbox(px - r, py - r, pz - r, px + r, py + r, pz + r, s == 0 || s == 13 ? 228 : 196, s == 0 || s == 13 ? 192 : 150, s == 0 || s == 13 ? 96 : 70);
        }
        frontSign();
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
