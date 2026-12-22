// The rebirth worlds' Shops: rooms, lights, shop-front props. See shops3d.h.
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
static float dayOf(const C3State* s) { return s ? (s->outside[0] + s->outside[1] + s->outside[2]) / 3.0f : 1.0f; }

// The rooms are built in two parts: what never moves is recorded once (PASS_STATIC, see
// shops3dBuildRoom) and copied every frame; only the ANIM { ... } pieces are built each frame
// (PASS_ANIM). PASS_ALL builds everything (no recording). ON = may the helpers emit right now.
enum { PASS_ALL, PASS_STATIC, PASS_ANIM };
static int  PASS;
static bool ON = true;
static int  animIn(void) { int a = 1 | (ON ? 2 : 0); ON = PASS != PASS_STATIC; return a; }
static int  animOut(int a) { ON = (a & 2) != 0; return 0; }
#define ANIM for (int anim_ = animIn(); anim_; anim_ = animOut(anim_))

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
    if (!ON) return;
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
    if (!ON) return;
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
static void zGlow(float x0, float y0, float x1, float y1, float z, float r, float g, float b) {   // on a wall facing +-z
    float o[3] = { x0, y1, z }, U[3] = { x1 - x0, 0, 0 }, V[3] = { 0, y0 - y1, 0 };
    glowRect(o, U, V, r, g, b);
}
static void xGlow(float z0, float y0, float z1, float y1, float x, float r, float g, float b) {   // on a wall facing +-x
    float o[3] = { x, y1, z0 }, U[3] = { 0, 0, z1 - z0 }, V[3] = { 0, y0 - y1, 0 };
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
    if (!ON) return;
    float sx = x1 - x0, sy = y1 - y0, sz = z1 - z0;
    if (fabsf(sx - sy) < 0.001f && fabsf(sy - sz) < 0.001f) { voxGlowCube(c, sx * 0.5f, rgb); return; }
    float o[6][3] = { { x0, y1, z1 }, { x1, y1, z0 }, { x1, y1, z1 }, { x0, y1, z0 }, { x0, y1, z0 }, { x0, y0, z1 } };
    float U[6][3] = { { sx, 0, 0 }, { -sx, 0, 0 }, { 0, 0, -sz }, { 0, 0, sz }, { sx, 0, 0 }, { sx, 0, 0 } };
    float V[6][3] = { { 0, -sy, 0 }, { 0, -sy, 0 }, { 0, -sy, 0 }, { 0, -sy, 0 }, { 0, 0, sz }, { 0, 0, -sz } };
    for (int i = 0; i < 6; i++) glowRect(o[i], U[i], V[i], r, g, b);
}
static void tboxT(int tex, float x0, float y0, float z0, float x1, float y1, float z1, float uvs, const float tint[3]) {
    if (!ON) return;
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
    if (!ON) return;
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
    if (!ON) return;
    float c[3] = { r, g, b };
    c3pSprite(MT_GLOW, x, y, z, size, c);
}
// a lit cube from voxel land (small props: coins, gems, sparks that don't glow)
static void litCube(float x, float y, float z, float half, int r, int g, int b) {
    if (!ON) return;
    float c[3] = { x, y, z }, rgb[3] = { r / 255.0f, g / 255.0f, b / 255.0f }, l[3];
    c3pLight(x, y, z, 1.0f, l);
    voxLitCube(c, half, rgb, l);
}
static void glowCube(float x, float y, float z, float half, float r, float g, float b) {
    if (!ON) return;
    float c[3] = { x, y, z }, rgb[3] = { r, g, b };
    voxGlowCube(c, half, rgb);
}

// ===================================================================
//  The room shell
// ===================================================================
#define X0 (-SHOP_HX)
#define X1 SHOP_HX
#define Z0 SHOP_Z0
#define Z1 SHOP_Z1
#define H  SHOP_H

static void floorTex(int tex, float tile, const float tint[3]) {
    if (!ON) return;
    float o[3] = { X0, 0, Z0 }, U[3] = { X1 - X0, 0, 0 }, V[3] = { 0, 0, Z1 - Z0 };
    c3pFaceTint(tex, o, U, V, 0, 0, (X1 - X0) / tile, (Z1 - Z0) / tile, 0.85f, tint);
}
static void ceilTex(int tex, float tile, const float tint[3]) {
    if (!ON) return;
    float o[3] = { X0, H, Z1 }, U[3] = { X1 - X0, 0, 0 }, V[3] = { 0, 0, Z0 - Z1 };
    c3pFaceTint(tex, o, U, V, 0, 0, (X1 - X0) / tile, (Z1 - Z0) / tile, 0.5f, tint);
}
// a band of all four walls from y0 to y1, textured (tile = units per repeat)
static void wallBand(int tex, float y0, float y1, float tile, const float tint[3]) {
    if (!ON) return;
    struct { float ox, oz, ux, uz, sh; } W[4] = {
        { X0, Z0, X1 - X0, 0, 0.8f }, { X1, Z1, X0 - X1, 0, 0.7f }, { X0, Z1, 0, Z0 - Z1, 0.85f }, { X1, Z0, 0, Z1 - Z0, 0.78f } };
    for (int i = 0; i < 4; i++) {
        float len = fabsf(W[i].ux) + fabsf(W[i].uz);
        int n = (int)ceilf(len / 2.0f);                                  // cut so the room's lights fall smoothly
        for (int k = 0; k < n; k++) {
            float o[3] = { W[i].ox + W[i].ux * k / n, y1, W[i].oz + W[i].uz * k / n };
            float U[3] = { W[i].ux / n, 0, W[i].uz / n }, V[3] = { 0, y0 - y1, 0 };
            c3pFaceTint(tex, o, U, V, 0, (y1 - y0) / tile, len / n / tile, 0, W[i].sh, tint);
        }
    }
}
// plain colored band of all four walls (split into tiles for the light)
static void wallColor(float y0, float y1, int r, int g, int b) {
    struct { float ox, oz, ux, uz, sh; } W[4] = {
        { X0, Z0, X1 - X0, 0, 0.8f }, { X1, Z1, X0 - X1, 0, 0.7f }, { X0, Z1, 0, Z0 - Z1, 0.85f }, { X1, Z0, 0, Z1 - Z0, 0.78f } };
    for (int i = 0; i < 4; i++) {
        float len = fabsf(W[i].ux) + fabsf(W[i].uz);
        int n = (int)ceilf(len / 1.0f);
        for (int k = 0; k < n; k++) {
            float o[3] = { W[i].ox + W[i].ux * k / n, y1, W[i].oz + W[i].uz * k / n };
            float U[3] = { W[i].ux / n, 0, W[i].uz / n }, V[3] = { 0, y0 - y1, 0 };
            crect(o, U, V, r, g, b, W[i].sh);
        }
    }
}
// a trim strip running round all four walls (stands 0.05 out)
static void wallTrim(float y0, float y1, int r, int g, int b) {
    cbox(X0, y0, Z0, X1, y1, Z0 + 0.05f, r, g, b);
    cbox(X0, y0, Z1 - 0.05f, X1, y1, Z1, r, g, b);
    cbox(X0, y0, Z0, X0 + 0.05f, y1, Z1, r, g, b);
    cbox(X1 - 0.05f, y0, Z0, X1, y1, Z1, r, g, b);
}
// the door (inside) with its frame, the EXIT sign and a mat
static void door(const float frame[3], const float leaf[3], int mr, int mg, int mb, int knobR, int knobG, int knobB) {
    tboxT(TEX_DARKWOOD, -0.85f, 0, Z1 - 0.12f, -0.7f, 2.4f, Z1, 0.6f, frame);
    tboxT(TEX_DARKWOOD, 0.7f, 0, Z1 - 0.12f, 0.85f, 2.4f, Z1, 0.6f, frame);
    tboxT(TEX_DARKWOOD, -0.85f, 2.4f, Z1 - 0.12f, 0.85f, 2.55f, Z1, 0.6f, frame);
    float o[3] = { -0.7f, 2.4f, Z1 - 0.02f }, U[3] = { 1.4f, 0, 0 }, V[3] = { 0, -2.4f, 0 };
    if (ON) c3pFaceTint(TEX_PLANK, o, U, V, 0, 1.6f, 1.0f, 0, 0.7f, leaf);
    cbox(0.45f, 1.05f, Z1 - 0.1f, 0.55f, 1.15f, Z1 - 0.02f, knobR, knobG, knobB);
    float so[3] = { 0.65f, 2.95f, Z1 - 0.05f }, sU[3] = { -1.3f, 0, 0 }, sV[3] = { 0, -0.33f, 0 };
    boardFace(SIGN_EXIT, so, sU, sV, 0.5f);
    floorRect(-0.9f, Z1 - 1.1f, 0.9f, Z1 - 0.15f, 0.012f, mr, mg, mb);
}
// the big name sign over the back shelves and the UPGRADES label
static void backSigns(void) {
    float so[3] = { -1.95f, 3.5f, Z0 + 0.12f }, sU[3] = { 3.9f, 0, 0 }, sV[3] = { 0, -0.65f, 0 };
    boardFace(SIGN_SHOP, so, sU, sV, 0.5f);
    float lo[3] = { -3.4f, 1.24f, Z0 + 0.46f }, lU[3] = { 1.3f, 0, 0 }, lV[3] = { 0, -0.18f, 0 };
    boardFace(SIGN_UPGRADES, lo, lU, lV, 0.5f);
}
// a window in the front wall (z = Z1), x0..x1 by y0..y1: glass color, frame color
static void frontWindow(float x0, float x1, float y0, float y1, float gr, float gg, float gb, int fr, int fg, int fb) {
    zGlow(x0, y0, x1, y1, Z1 - 0.01f, gr, gg, gb);
    float zi = Z1 - 0.08f;
    cbox(x0 - 0.08f, y1, zi, x1 + 0.08f, y1 + 0.1f, Z1, fr, fg, fb);
    cbox(x0 - 0.08f, y0 - 0.1f, zi - 0.12f, x1 + 0.08f, y0, Z1, fr, fg, fb);          // sill
    cbox(x0 - 0.08f, y0, zi, x0, y1, Z1, fr, fg, fb);
    cbox(x1, y0, zi, x1 + 0.08f, y1, Z1, fr, fg, fb);
    float xm = (x0 + x1) * 0.5f, ym = (y0 + y1) * 0.5f;
    cbox(xm - 0.03f, y0, zi + 0.04f, xm + 0.03f, y1, Z1, fr, fg, fb);
    cbox(x0, ym - 0.03f, zi + 0.04f, x1, ym + 0.03f, Z1, fr, fg, fb);
}

// ===================================================================
//  Lights
// ===================================================================
typedef struct { float x, y, z, r, g, b, r2; int flicker; } SLight;
#define MAX_SL 6
static const float AMB[5][3] = { { 0.3f, 0.26f, 0.22f }, { 0.5f, 0.36f, 0.31f }, { 0.52f, 0.52f, 0.58f }, { 0.56f, 0.6f, 0.56f }, { 0.5f, 0.48f, 0.64f } };
static const SLight LIGHTS[5][MAX_SL] = {
    { { 0, 0, 0, 0, 0, 0, 0, 0 } },
    { { -2.6f, 2.5f, 298.6f, 0.8f, 0.42f, 0.18f, 16, 1 }, { 2.6f, 2.5f, 298.6f, 0.8f, 0.42f, 0.18f, 16, 2 }, { 0.0f, 2.5f, 300.4f, 0.7f, 0.38f, 0.16f, 14, 3 },
      { -3.6f, 0.8f, 298.5f, 1.15f, 0.5f, 0.16f, 12, 4 }, { 0.0f, 0.15f, 299.0f, 0.55f, 0.22f, 0.06f, 5, 5 }, { 0, 0, 0, 0, 0, 0, 0, 0 } },
    { { -2.6f, 2.75f, 298.6f, 0.72f, 0.58f, 0.36f, 16, 0 }, { 2.6f, 2.75f, 298.6f, 0.72f, 0.58f, 0.36f, 16, 0 },
      { -3.7f, 0.7f, 298.5f, 0.9f, 0.48f, 0.2f, 10, 1 }, { -2.3f, 1.9f, 301.8f, 0.3f, 0.38f, 0.5f, 7, -1 }, { 2.3f, 1.9f, 301.8f, 0.3f, 0.38f, 0.5f, 7, -1 }, { 0, 0, 0, 0, 0, 0, 0, 0 } },
    { { -2.6f, 2.55f, 298.6f, 0.22f, 0.7f, 0.66f, 14, 0 }, { 2.6f, 2.55f, 298.6f, 0.66f, 0.32f, 0.78f, 14, 0 }, { 0.0f, 2.55f, 300.4f, 0.42f, 0.78f, 0.38f, 14, 0 },
      { -4.3f, 0.8f, 295.3f, 0.2f, 0.65f, 0.38f, 5, 0 }, { -3.9f, 1.9f, 298.5f, 0.55f, 0.28f, 0.42f, 6, 0 }, { 0, 0, 0, 0, 0, 0, 0, 0 } },
    { { -3.6f, 2.6f, 296.7f, 0.42f, 0.4f, 0.7f, 12, 0 }, { 3.4f, 2.6f, 296.7f, 0.42f, 0.4f, 0.7f, 12, 0 }, { -3.6f, 2.6f, 300.6f, 0.42f, 0.4f, 0.7f, 12, 0 },
      { 3.4f, 2.6f, 300.6f, 0.42f, 0.4f, 0.7f, 12, 0 }, { 0.0f, 2.7f, 298.8f, 0.75f, 0.66f, 0.38f, 10, 0 }, { -1.8f, 1.45f, 296.0f, 0.38f, 0.28f, 0.6f, 3, 0 } },
};
void shops3dLight(int w, const C3State* s, float x, float y, float z, float shade, float out[3]) {
    if (w < 1 || w > 4) w = 1;
    float day = dayOf(s);
    int fr = s ? s->frame : 0;
    float l[3] = { AMB[w][0], AMB[w][1], AMB[w][2] };
    for (int i = 0; i < MAX_SL; i++) {
        const SLight* L = &LIGHTS[w][i];
        if (L->r2 <= 0) break;
        float dx = x - L->x, dy = y - L->y, dz = z - L->z;
        float a = 1.0f - (dx * dx + dy * dy + dz * dz) / (L->r2 * 1.5f);
        if (a <= 0) continue;
        a *= 1.2f;
        if (L->flicker > 0 && PASS == PASS_STATIC) a *= 0.86f;         // recorded: no flicker (its average)
        else if (L->flicker > 0) a *= 0.86f + 0.14f * sinf(fr * 0.23f + L->flicker * 1.7f) * sinf(fr * 0.11f + L->flicker);
        if (L->flicker < 0) a *= day;                                    // daylight through a window
        l[0] += a * L->r; l[1] += a * L->g; l[2] += a * L->b;
    }
    for (int i = 0; i < 3; i++) { float v = l[i] * shade; out[i] = v > 1.25f ? 1.25f : v; }
}
void shops3dFog(int w, float out[3]) {
    static const float F[5][3] = { { 0.08f, 0.06f, 0.05f }, { 0.11f, 0.04f, 0.03f }, { 0.07f, 0.08f, 0.11f }, { 0.04f, 0.06f, 0.05f }, { 0.03f, 0.03f, 0.08f } };
    if (w < 0 || w > 4) w = 0;
    memcpy(out, F[w], sizeof F[w]);
}
void shops3dRackTint(int w, float frame[3], float board[3]) {
    static const float FT[5][3] = { { 1, 1, 1 }, { 0.42f, 0.4f, 0.44f }, { 1.15f, 1.05f, 0.95f }, { 0.75f, 0.62f, 0.55f }, { 1.4f, 1.15f, 0.7f } };
    static const float BT[5][3] = { { 1, 1, 1 }, { 0.42f, 0.36f, 0.36f }, { 1.05f, 1.0f, 0.95f }, { 0.7f, 0.62f, 0.7f }, { 0.45f, 0.42f, 0.8f } };
    if (w < 0 || w > 4) w = 0;
    memcpy(frame, FT[w], sizeof FT[w]); memcpy(board, BT[w], sizeof BT[w]);
}

// ===================================================================
//  1  THE EMBER FORGE (Crimson): basalt, iron and a roaring forge
// ===================================================================
static void flame(float x, float y, float z, float size, unsigned seed) {   // a flickering stack of glowing cubes
    ANIM {
    for (int i = 0; i < 5; i++) {
        float t = fmodf(FR * 0.07f + i * 0.21f + hf(seed) * 3, 1.0f);
        float h = t * size * 1.6f, s = size * (0.42f - t * 0.32f);
        float jx = sinf(FR * 0.19f + i * 2.1f + seed) * size * 0.12f, jz = cosf(FR * 0.17f + i * 1.3f) * size * 0.12f;
        float r = 1.0f, g = 0.75f - t * 0.5f, b = 0.25f - t * 0.2f;
        glowCube(x + jx, y + h, z + jz, s, r, g, b > 0 ? b : 0);
    }
    glowSprite(x, y + size * 0.4f, z, size * 3.2f, 0.6f, 0.3f, 0.1f);
    }
}
static void embers(float x, float y, float z, float spread, float height, int n, unsigned seed) {   // sparks drifting up
    ANIM for (int i = 0; i < n; i++) {
        float t = fmodf(FR * (0.006f + hf(seed + i) * 0.006f) + hf(seed + i * 7), 1.0f);
        float ex = x + (hf(seed + i * 3) - 0.5f) * spread + sinf(FR * 0.05f + i) * 0.08f;
        float ez = z + (hf(seed + i * 5) - 0.5f) * spread + cosf(FR * 0.04f + i) * 0.08f;
        glowCube(ex, y + t * height, ez, 0.018f * (1.0f - t * 0.6f), 1.0f, 0.55f + 0.3f * (1 - t), 0.15f);
    }
}
static void rivets(float x0, float x1, float y, float z, float step) {          // a row of rivets on a z-facing plate
    for (float x = x0; x <= x1 + 0.001f; x += step) cbox(x - 0.025f, y - 0.025f, z, x + 0.025f, y + 0.025f, z + 0.03f, 140, 136, 146);
}
static void brazier(float x, float y, float z) {                                 // hanging iron fire basket
    cbox(x - 0.015f, y + 0.25f, z - 0.015f, x + 0.015f, H - 0.24f, z + 0.015f, 46, 42, 46);
    for (int k = 0; k < 3; k++) {                                                  // three chains
        float a = k * 2.094f;
        cbox(x + cosf(a) * 0.17f - 0.01f, y + 0.02f, z + sinf(a) * 0.17f - 0.01f, x + cosf(a) * 0.04f + 0.01f, y + 0.27f, z + sinf(a) * 0.04f + 0.01f, 60, 56, 60);
    }
    cbox6(x - 0.22f, y - 0.14f, z - 0.22f, x + 0.22f, y + 0.02f, z + 0.22f, 52, 48, 52);
    cbox6(x - 0.12f, y - 0.22f, z - 0.12f, x + 0.12f, y - 0.14f, z + 0.12f, 40, 38, 42);
    for (int i = 0; i < 4; i++) gbox(x - 0.16f + i * 0.08f, y, z - 0.12f + (i & 1) * 0.12f, x - 0.1f + i * 0.08f, y + 0.05f, z - 0.06f + (i & 1) * 0.12f, 1.0f, 0.45f, 0.1f);
    flame(x, y + 0.02f, z, 0.2f, (unsigned)(x * 10 + 50));
}
static void anvil(float x, float y, float z, float s) {                          // facing +z / -z, horn toward -x
    cbox(x - 0.16f * s, y, z - 0.12f * s, x + 0.16f * s, y + 0.06f * s, z + 0.12f * s, 58, 56, 62);
    cbox(x - 0.09f * s, y + 0.06f * s, z - 0.07f * s, x + 0.09f * s, y + 0.18f * s, z + 0.07f * s, 66, 64, 70);
    cbox(x - 0.22f * s, y + 0.18f * s, z - 0.1f * s, x + 0.24f * s, y + 0.27f * s, z + 0.1f * s, 84, 82, 90);
    cbox(x - 0.34f * s, y + 0.21f * s, z - 0.05f * s, x - 0.22f * s, y + 0.27f * s, z + 0.05f * s, 84, 82, 90);   // the horn
    cbox(x - 0.4f * s, y + 0.23f * s, z - 0.025f * s, x - 0.34f * s, y + 0.27f * s, z + 0.025f * s, 84, 82, 90);
    cbox(x - 0.2f * s, y + 0.27f * s, z - 0.09f * s, x + 0.22f * s, y + 0.275f * s, z + 0.09f * s, 150, 150, 160);   // worn bright top
}
static void hammer(float x, float y, float z, bool alongX) {
    if (alongX) { cbox(x - 0.22f, y, z - 0.02f, x + 0.12f, y + 0.04f, z + 0.02f, 140, 94, 54); cbox(x + 0.1f, y, z - 0.07f, x + 0.2f, y + 0.07f, z + 0.07f, 96, 96, 108); }
    else        { cbox(x - 0.02f, y, z - 0.22f, x + 0.02f, y + 0.04f, z + 0.12f, 140, 94, 54); cbox(x - 0.07f, y, z + 0.1f, x + 0.07f, y + 0.07f, z + 0.2f, 96, 96, 108); }
}
static void ingot(float x, float y, float z, bool alongX, int r, int g, int b) {
    if (alongX) { cbox(x - 0.12f, y, z - 0.05f, x + 0.12f, y + 0.05f, z + 0.05f, r, g, b); cbox(x - 0.1f, y + 0.05f, z - 0.035f, x + 0.1f, y + 0.06f, z + 0.035f, r + 30 > 255 ? 255 : r + 30, g + 30 > 255 ? 255 : g + 30, b + 30 > 255 ? 255 : b + 30); }
    else        { cbox(x - 0.05f, y, z - 0.12f, x + 0.05f, y + 0.05f, z + 0.12f, r, g, b); }
}
static void buildForge(void) {
    static const float BASALT[3] = { 0.36f, 0.31f, 0.31f }, BRICK[3] = { 0.62f, 0.34f, 0.27f }, CEIL[3] = { 0.24f, 0.2f, 0.2f };
    static const float FLOOR[3] = { 0.48f, 0.4f, 0.38f }, IRONWOOD[3] = { 0.45f, 0.4f, 0.42f }, DOOR[3] = { 0.55f, 0.42f, 0.38f };
    float pulse = 0.82f + 0.18f * sinf(FR * 0.05f);
    floorTex(TEX_STONE, 1.3f, FLOOR);
    // the forge grate in the floor: glowing coals under iron bars
    ANIM {
        floorGlow(-0.9f, 298.1f, 0.9f, 299.9f, 0.004f, 0.75f * pulse, 0.26f * pulse, 0.05f);
        floorGlow(-0.6f, 298.4f, 0.6f, 299.6f, 0.006f, 1.0f * pulse, 0.55f * pulse, 0.12f);
    }
    cbox(-1.0f, 0, 298.0f, 1.0f, 0.05f, 298.12f, 50, 46, 50); cbox(-1.0f, 0, 299.88f, 1.0f, 0.05f, 300.0f, 50, 46, 50);
    cbox(-1.0f, 0, 298.0f, -0.88f, 0.05f, 300.0f, 50, 46, 50); cbox(0.88f, 0, 298.0f, 1.0f, 0.05f, 300.0f, 50, 46, 50);
    for (int i = 1; i < 7; i++) { float x = -1.0f + i * 0.2857f; cbox(x - 0.03f, 0, 298.1f, x + 0.03f, 0.04f, 299.9f, 40, 36, 40); }
    // walls: basalt below, red brick above, an iron band with rivets between
    wallBand(TEX_STONE, 0, 1.2f, 1.1f, BASALT);
    wallBand(TEX_STONE, 1.2f, H, 0.9f, BRICK);
    wallTrim(1.15f, 1.27f, 56, 54, 60);
    wallTrim(H - 0.22f, H, 46, 44, 50);
    rivets(-4.6f, 4.6f, 1.21f, Z0 + 0.05f, 0.6f);
    // iron pillars on the long walls, with rivets
    for (int k = 0; k <= 4; k++) {
        float x = X0 + k * (X1 - X0) / 4;
        if (x > X0 + 0.1f && x < X1 - 0.1f) cbox(x - 0.1f, 0, Z0, x + 0.1f, H, Z0 + 0.12f, 62, 60, 66);
        if (k != 2) cbox(x - 0.1f, 0, Z1 - 0.12f, x + 0.1f, H, Z1, 62, 60, 66);
    }
    cbox(X0, 0, Z0, X0 + 0.14f, H, Z0 + 0.14f, 62, 60, 66); cbox(X1 - 0.14f, 0, Z0, X1, H, Z0 + 0.14f, 62, 60, 66);
    cbox(X0, 0, Z1 - 0.14f, X0 + 0.14f, H, Z1, 62, 60, 66); cbox(X1 - 0.14f, 0, Z1 - 0.14f, X1, H, Z1, 62, 60, 66);
    // ceiling: soot-dark stone with iron girders and hanging chains
    ceilTex(TEX_STONE, 1.2f, CEIL);
    for (int k = 1; k < 4; k++) { float z = Z0 + k * (Z1 - Z0) / 4; cbox6(X0, H - 0.22f, z - 0.1f, X1, H, z + 0.1f, 48, 46, 52); }
    for (int i = 0; i < 4; i++) {
        float x = -4.0f + i * 2.7f, z = 297.5f + (i & 1) * 2.6f, len = 0.5f + hf(i + 3) * 0.5f;
        for (float y = H - 0.22f; y > H - 0.22f - len; y -= 0.1f) {
            bool a = ((int)((H - y) * 10) & 1);
            cbox6(x - (a ? 0.035f : 0.01f), y - 0.09f, z - (a ? 0.01f : 0.035f), x + (a ? 0.035f : 0.01f), y, z + (a ? 0.01f : 0.035f), 70, 66, 70);
        }
    }
    for (int i = 0; i < 3; i++) brazier(LIGHTS[1][i].x, LIGHTS[1][i].y, LIGHTS[1][i].z);
    door(IRONWOOD, DOOR, 70, 40, 30, 200, 160, 80);
    cbox(-0.7f, 0.5f, Z1 - 0.05f, 0.7f, 0.6f, Z1 - 0.01f, 46, 44, 50); cbox(-0.7f, 1.8f, Z1 - 0.05f, 0.7f, 1.9f, Z1 - 0.01f, 46, 44, 50);   // iron straps
    backSigns();
    // ---- west wall: quench trough, the forge with its hood, coal and ingots ----
    {   // quench trough (barrels' spot)
        cbox(X0 + 0.05f, 0, Z0 + 0.2f, X0 + 0.9f, 0.72f, Z0 + 2.3f, 72, 52, 40);
        cbox(X0 + 0.03f, 0.18f, Z0 + 0.18f, X0 + 0.92f, 0.24f, Z0 + 2.32f, 56, 54, 60);
        cbox(X0 + 0.03f, 0.58f, Z0 + 0.18f, X0 + 0.92f, 0.64f, Z0 + 2.32f, 56, 54, 60);
        floorRect(X0 + 0.12f, Z0 + 0.27f, X0 + 0.83f, Z0 + 2.23f, 0.7f, 34, 50, 60);
        float t = fmodf(FR * 0.01f, 1.0f);                                         // a wisp of steam
        ANIM glowSprite(X0 + 0.5f, 0.85f + t * 0.8f, Z0 + 1.1f, 0.35f + t * 0.3f, 0.18f * (1 - t), 0.18f * (1 - t), 0.2f * (1 - t));
        cbox(X0 + 0.45f, 0.72f, Z0 + 0.5f, X0 + 0.5f, 1.25f, Z0 + 0.55f, 80, 78, 86);    // tongs standing in it
        cbox(X0 + 0.55f, 0.72f, Z0 + 0.55f, X0 + 0.6f, 1.2f, Z0 + 0.6f, 80, 78, 86);
    }
    {   // the forge (the mine cart's spot): brick body, glowing mouth, hood + chimney to the ceiling
        static const float FB[3] = { 0.5f, 0.28f, 0.22f };
        tboxT(TEX_STONE, X0, 0, 297.55f, X0 + 1.1f, 1.1f, 299.45f, 1.6f, FB);
        cbox(X0 + 1.1f, 0.3f, 297.95f, X0 + 1.11f, 0.98f, 299.05f, 26, 16, 14);    // the mouth (dark)
        ANIM {
            xGlow(298.05f, 0.34f, 298.95f, 0.62f, X0 + 1.115f, 1.0f * pulse, 0.42f * pulse, 0.08f);
            xGlow(298.15f, 0.62f, 298.85f, 0.9f, X0 + 1.115f, 0.7f * pulse, 0.22f * pulse, 0.05f);
        }
        for (int i = 0; i < 6; i++) gbox(X0 + 0.9f, 0.34f, 298.1f + i * 0.14f, X0 + 1.05f, 0.42f + (i & 1) * 0.05f, 298.2f + i * 0.14f, 1.0f, 0.5f + 0.2f * (i & 1), 0.1f);
        cbox(X0 + 1.05f, 0.24f, 297.85f, X0 + 1.2f, 0.32f, 299.15f, 70, 66, 72);    // the lip
        for (int k = 0; k < 4; k++) {                                              // hood narrowing up
            float i0 = k * 0.12f;
            cbox(X0, 1.1f + k * 0.28f, 297.6f + i0, X0 + 1.15f - k * 0.2f, 1.38f + k * 0.28f, 299.4f - i0, 60, 56, 62);
        }
        cbox(X0, 2.22f, 298.2f, X0 + 0.45f, H, 298.8f, 56, 52, 58);
        rivets(-4.85f, -4.4f, 1.24f, 299.41f, 0.2f);
        flame(X0 + 0.75f, 0.42f, 298.5f, 0.24f, 77);
        embers(X0 + 0.9f, 0.5f, 298.5f, 0.4f, 2.6f, 10, 900);
        // the bellows beside it
        cbox(X0 + 0.1f, 0.3f, 299.6f, X0 + 0.7f, 0.52f, 300.15f, 110, 70, 42);
        cbox(X0 + 0.15f, 0.52f, 299.65f, X0 + 0.62f, 0.58f, 300.1f, 140, 94, 54);
        cbox(X0 + 0.7f, 0.38f, 299.82f, X0 + 0.95f, 0.44f, 299.92f, 70, 66, 72);
        cbox(X0 + 0.25f, 0, 299.75f, X0 + 0.32f, 0.3f, 299.82f, 140, 94, 54); cbox(X0 + 0.25f, 0, 299.95f, X0 + 0.32f, 0.3f, 300.02f, 140, 94, 54);
    }
    {   // coal heap + stacked ingots (the crates' spot)
        for (int i = 0; i < 14; i++) {
            float x = X0 + 0.15f + hf(i) * 0.7f, z = 300.55f + hf(i + 40) * 1.2f, s = 0.07f + hf(i + 80) * 0.06f;
            float hgt = 0.35f * (1.0f - fabsf(z - 301.1f) / 0.8f) * (1.0f - (x - X0) / 1.1f);
            cbox(x - s, 0, z - s, x + s, hgt + s > 0.05f ? hgt + s : 0.05f, z + s, 30 + (i % 3) * 6, 28 + (i % 3) * 6, 30 + (i % 3) * 6);
        }
        for (int l = 0; l < 4; l++) for (int i = 0; i < 3 - (l > 1); i++) {
            bool ax = l & 1;
            ingot(X0 + 0.55f + (ax ? 0 : (i - 1) * 0.12f), l * 0.06f, 301.55f + (ax ? (i - 1) * 0.12f : 0), ax, l == 3 ? 220 : 150, l == 3 ? 176 : 150, l == 3 ? 70 : 160);
        }
        ANIM gbox(X0 + 0.35f, 0, 300.6f, X0 + 0.6f, 0.05f, 300.7f, 1.0f, 0.45f + 0.15f * pulse, 0.1f);   // still glowing hot
        gbox(X0 + 0.4f, 0.05f, 300.75f, X0 + 0.65f, 0.1f, 300.85f, 1.0f, 0.4f, 0.08f);
    }
    // ---- back wall: iron shelves of ingots, crucibles, horseshoes, hammers ----
    for (int k = 0; k < 3; k++) {
        float y = 1.3f + k * 0.55f;
        cbox(-3.6f, y - 0.05f, Z0, 3.6f, y, Z0 + 0.45f, 58, 56, 62);
        for (int b = 0; b < 4; b++) { float x = -3.3f + b * 2.2f; cbox(x - 0.03f, y - 0.2f, Z0, x + 0.03f, y - 0.05f, Z0 + 0.4f, 46, 44, 50); }
    }
    cbox(-3.7f, 1.0f, Z0, -3.55f, 2.6f, Z0 + 0.47f, 50, 48, 54); cbox(3.55f, 1.0f, Z0, 3.7f, 2.6f, Z0 + 0.47f, 50, 48, 54);
    for (int i = 0; i < 4; i++) {                                                   // shelf 1: crucibles of molten metal
        float x = -3.1f + i * 0.55f;
        cbox(x - 0.12f, 1.3f, Z0 + 0.12f, x + 0.12f, 1.52f, Z0 + 0.36f, 96, 90, 92);
        gbox(x - 0.09f, 1.5f, Z0 + 0.15f, x + 0.09f, 1.53f, Z0 + 0.33f, 1.0f, 0.5f + 0.1f * i, 0.12f);
    }
    for (int i = 0; i < 3; i++) for (int l = 0; l < 2; l++) ingot(0.6f + i * 0.5f, 1.3f + l * 0.05f, Z0 + 0.25f, true, i == 1 ? 225 : 160, i == 1 ? 180 : 40 + l * 20, i == 1 ? 70 : 40);
    cbox(2.4f, 1.3f, Z0 + 0.1f, 3.25f, 1.45f, Z0 + 0.4f, 60, 40, 40);              // a box of crimson ore
    for (int i = 0; i < 5; i++) gbox(2.5f + i * 0.14f, 1.45f, Z0 + 0.2f + (i & 1) * 0.08f, 2.6f + i * 0.14f, 1.53f, Z0 + 0.28f + (i & 1) * 0.08f, 0.85f, 0.12f, 0.16f);
    for (int i = 0; i < 4; i++) hammer(-3.0f + i * 0.7f, 1.85f, Z0 + 0.25f, true);   // shelf 2: hammers + horseshoes
    for (int i = 0; i < 4; i++) {
        float x = 0.5f + i * 0.55f;
        cbox(x - 0.12f, 1.85f, Z0 + 0.05f, x - 0.08f, 2.12f, Z0 + 0.09f, 120, 116, 126);
        cbox(x + 0.08f, 1.85f, Z0 + 0.05f, x + 0.12f, 2.12f, Z0 + 0.09f, 120, 116, 126);
        cbox(x - 0.12f, 2.08f, Z0 + 0.05f, x + 0.12f, 2.12f, Z0 + 0.09f, 120, 116, 126);
    }
    for (int i = 0; i < 6; i++) {                                                   // shelf 3: helmets + tool heads
        float x = -3.2f + i * 1.25f;
        cbox(x - 0.2f, 2.4f, Z0 + 0.1f, x + 0.2f, 2.62f, Z0 + 0.38f, 92, 90, 100);
        cbox(x - 0.16f, 2.62f, Z0 + 0.14f, x + 0.16f, 2.7f, Z0 + 0.34f, 92, 90, 100);
        cbox(x - 0.22f, 2.4f, Z0 + 0.36f, x + 0.22f, 2.44f, Z0 + 0.42f, 72, 70, 78);
        if (i & 1) gbox(x - 0.03f, 2.55f, Z0 + 0.38f, x + 0.03f, 2.6f, Z0 + 0.39f, 1.0f, 0.5f, 0.15f);
    }
    // ---- the counter: a basalt slab with iron corners, an anvil, a hot pick head ----
    tboxT(TEX_STONE, -COUNTER_HX, 0, COUNTER_Z0, COUNTER_HX, 1.0f, COUNTER_Z1, 1.4f, BASALT);
    cbox(-COUNTER_HX - 0.1f, 1.0f, COUNTER_Z0 - 0.1f, COUNTER_HX + 0.1f, 1.1f, COUNTER_Z1 + 0.12f, 70, 66, 72);
    for (int k = 0; k < 5; k++) {
        float x = -COUNTER_HX + 0.05f + k * 1.475f;
        cbox(x - 0.06f, 0, COUNTER_Z1, x + 0.06f, 1.0f, COUNTER_Z1 + 0.04f, 56, 54, 60);
        cbox(x - 0.03f, 0.85f, COUNTER_Z1 + 0.04f, x + 0.03f, 0.91f, COUNTER_Z1 + 0.06f, 150, 146, 156);
        cbox(x - 0.03f, 0.15f, COUNTER_Z1 + 0.04f, x + 0.03f, 0.21f, COUNTER_Z1 + 0.06f, 150, 146, 156);
    }
    for (int k = 0; k < 4; k++) {                                                    // lava-glass inlays in the front
        float x = -COUNTER_HX + 0.35f + k * 1.475f;
        float o[3] = { x, 0.75f, COUNTER_Z1 + 0.005f }, U[3] = { 0.9f, 0, 0 }, V[3] = { 0, -0.45f, 0 };
        ANIM glowRect(o, U, V, 0.4f * pulse, 0.1f * pulse, 0.04f);
    }
    anvil(1.95f, 1.1f, COUNTER_Z0 + 0.45f, 1.3f);
    ANIM gbox(1.85f, 1.455f, COUNTER_Z0 + 0.4f, 2.25f, 1.49f, COUNTER_Z0 + 0.5f, 1.0f, 0.55f + 0.2f * pulse, 0.15f);   // red-hot pick head
    hammer(2.45f, 1.1f, COUNTER_Z0 + 0.7f, false);
    embers(2.05f, 1.5f, COUNTER_Z0 + 0.45f, 0.15f, 0.6f, 4, 333);
    floorRect(-2.55f, COUNTER_Z0 + 0.2f, -1.65f, COUNTER_Z0 + 0.6f, 1.111f, 214, 200, 170);   // a scorched order book
    for (int l = 0; l < 4; l++) floorRect(-2.5f, COUNTER_Z0 + 0.27f + l * 0.08f, -1.75f, COUNTER_Z0 + 0.285f + l * 0.08f, 1.113f, 110, 90, 80);
    cbox(-1.4f, 1.1f, COUNTER_Z0 + 0.3f, -1.1f, 1.18f, COUNTER_Z0 + 0.6f, 120, 116, 126);   // a tray of rivets
    for (int i = 0; i < 6; i++) litCube(-1.35f + (i % 3) * 0.1f, 1.19f, COUNTER_Z0 + 0.38f + (i / 3) * 0.12f, 0.02f, 170, 166, 176);
    // the keeper's step: an iron grate platform
    cbox(-1.2f, 0, BARNABY_Z - 0.55f, 1.2f, BARNABY_STEP, COUNTER_Z0, 54, 50, 56);
    // the tall corner: a rack of spare pick heads + a water barrel
    cbox(X1 - 0.9f, 0, Z0, X1, 0.08f, Z0 + 1.2f, 50, 48, 54);
    cbox(X1 - 0.88f, 0, Z0 + 0.02f, X1 - 0.8f, 2.6f, Z0 + 0.1f, 58, 56, 62); cbox(X1 - 0.88f, 0, Z0 + 1.1f, X1 - 0.8f, 2.6f, Z0 + 1.18f, 58, 56, 62);
    for (int l = 0; l < 4; l++) {
        float y = 0.6f + l * 0.55f;
        cbox(X1 - 0.88f, y, Z0 + 0.02f, X1 - 0.8f, y + 0.05f, Z0 + 1.18f, 58, 56, 62);
        for (int i = 0; i < 3; i++) cbox(X1 - 0.95f, y + 0.05f, Z0 + 0.2f + i * 0.35f, X1 - 0.75f, y + 0.12f, Z0 + 0.4f + i * 0.35f, 110 + l * 20, 104 + l * 10, 112);
    }
    // embers drifting through the whole room
    embers(0.0f, 0.2f, 299.0f, 1.8f, 3.2f, 8, 1200);
}

// ===================================================================
//  2  FROSTBITE OUTFITTERS (Frost): a log cabin trading post
// ===================================================================
static void icicle(float x, float y, float z, float len) {                     // hangs down from y
    float w = 0.05f;
    for (int i = 0; i < 4 && w > 0.008f; i++) {
        float y1 = y - len * i / 4, y0 = y - len * (i + 1) / 4;
        cbox6(x - w, y0, z - w, x + w, y1, z + w, 200 + i * 10, 228 + i * 6, 246);
        w *= 0.68f;
    }
}
static void logWall(void) {
    static const float LOG[2][3] = { { 0.95f, 0.78f, 0.6f }, { 0.82f, 0.66f, 0.5f } };
    struct { float ox, oz, ux, uz, nx, nz; } W[4] = {
        { X0, Z0, X1 - X0, 0, 0, 1 }, { X1, Z1, X0 - X1, 0, 0, -1 }, { X0, Z1, 0, Z0 - Z1, 1, 0 }, { X1, Z0, 0, Z1 - Z0, -1, 0 } };
    int n = 9;
    for (int i = 0; i < 4; i++)
        for (int k = 0; k < n; k++) {
            float y0 = k * H / n, y1 = (k + 1) * H / n, mid = (y0 + y1) * 0.5f;
            float ax0 = fminf(W[i].ox, W[i].ox + W[i].ux), ax1 = fmaxf(W[i].ox, W[i].ox + W[i].ux);
            float az0 = fminf(W[i].oz, W[i].oz + W[i].uz), az1 = fmaxf(W[i].oz, W[i].oz + W[i].uz);
            float d = 0.07f;
            // each log: a flat back + a rounded front (two bevels)
            float bx0 = ax0, bx1 = ax1, bz0 = az0, bz1 = az1;
            if (W[i].nx > 0) bx1 = ax0 + d;
            if (W[i].nx < 0) bx0 = ax1 - d;
            if (W[i].nz > 0) bz1 = az0 + d;
            if (W[i].nz < 0) bz0 = az1 - d;
            if (i == 1 && fabsf(mid) < 2.6f && mid < 2.6f) {                        // the door and its windows: skip the logs there
                tboxT(TEX_DARKWOOD, bx0, y0 + 0.01f, bz0, -2.95f, y1 - 0.01f, bz1, 0.8f, LOG[k & 1]);
                tboxT(TEX_DARKWOOD, 2.95f, y0 + 0.01f, bz0, bx1, y1 - 0.01f, bz1, 0.8f, LOG[k & 1]);
                if (y0 < 1.3f || y1 > 2.6f) {
                    tboxT(TEX_DARKWOOD, -2.95f, y0 + 0.01f, bz0, -0.86f, y1 - 0.01f, bz1, 0.8f, LOG[k & 1]);
                    tboxT(TEX_DARKWOOD, 0.86f, y0 + 0.01f, bz0, 2.95f, y1 - 0.01f, bz1, 0.8f, LOG[k & 1]);
                } else {
                    tboxT(TEX_DARKWOOD, -1.45f, y0 + 0.01f, bz0, -0.86f, y1 - 0.01f, bz1, 0.8f, LOG[k & 1]);
                    tboxT(TEX_DARKWOOD, 0.86f, y0 + 0.01f, bz0, 1.45f, y1 - 0.01f, bz1, 0.8f, LOG[k & 1]);
                }
                if (y1 > 2.6f) tboxT(TEX_DARKWOOD, -0.86f, fmaxf(y0, 2.55f) + 0.01f, bz0, 0.86f, y1 - 0.01f, bz1, 0.8f, LOG[k & 1]);
                continue;
            }
            tboxT(TEX_DARKWOOD, bx0, y0 + 0.01f, bz0, bx1, y1 - 0.01f, bz1, 0.8f, LOG[k & 1]);
        }
    // gaps between the logs: dark chinking
    wallColor(0, H, 70, 52, 38);
    // log ends crossing at the four corners
    for (int k = 0; k < n; k++) {
        float y0 = k * H / n + 0.03f, y1 = (k + 1) * H / n - 0.03f;
        float cx[4] = { X0 + 0.12f, X1 - 0.12f, X0 + 0.12f, X1 - 0.12f }, cz[4] = { Z0 + 0.12f, Z0 + 0.12f, Z1 - 0.12f, Z1 - 0.12f };
        for (int c = 0; c < 4; c++) {
            cbox(cx[c] - 0.12f, y0, cz[c] - 0.12f, cx[c] + 0.12f, y1, cz[c] + 0.12f, 168, 128, 90);
            cbox(cx[c] - 0.07f, y0 + 0.05f, cz[c] - 0.07f, cx[c] + 0.07f, y1 - 0.05f, cz[c] + 0.07f, 206, 170, 120);
        }
    }
}
static void buildFrost(void) {
    static const float PLANK[3] = { 0.86f, 0.84f, 0.84f }, CEIL[3] = { 0.62f, 0.56f, 0.5f }, BEAM[3] = { 0.9f, 0.76f, 0.6f };
    static const float FRAME[3] = { 0.95f, 0.82f, 0.68f }, LEAF[3] = { 0.85f, 0.72f, 0.6f };
    float day = dayOf(S);
    float fl = 0.85f + 0.15f * sinf(FR * 0.21f) * sinf(FR * 0.09f);
    floorTex(TEX_PLANK, 1.4f, PLANK);
    // a big white fur rug with a grey border, oval-ish
    for (int k = 0; k < 6; k++) {
        float ix = k * 0.12f, iz = k * 0.1f, w = (k < 2) ? 0 : 0.1f * (k - 1);
        (void)w;
        floorRect(-2.0f + ix + (k ? 0 : 0.3f), 297.6f + iz, 2.0f - ix - (k ? 0 : 0.3f), 300.6f - iz, 0.008f + k * 0.002f,
                  k == 0 ? 196 : k == 1 ? 214 : 236 + (k & 1) * 8, k == 0 ? 200 : k == 1 ? 218 : 238 + (k & 1) * 6, k == 0 ? 210 : k == 1 ? 228 : 244);
    }
    for (int i = 0; i < 6; i++) floorRect(-1.2f + hf(i) * 2.2f, 298.2f + hf(i + 9) * 1.6f, -1.05f + hf(i) * 2.2f, 298.32f + hf(i + 9) * 1.6f, 0.022f, 210, 212, 222);
    logWall();
    // ceiling: planks, three log beams, icicles where the cold creeps in
    ceilTex(TEX_PLANK, 1.6f, CEIL);
    for (int k = 1; k < 4; k++) {
        float z = Z0 + k * (Z1 - Z0) / 4;
        tboxT(TEX_DARKWOOD, X0, H - 0.3f, z - 0.15f, X1, H, z + 0.15f, 0.8f, BEAM);
        cbox6(X0, H - 0.31f, z - 0.15f, X1, H - 0.3f, z + 0.15f, 236, 244, 252);
        for (int i = 0; i < 9; i++) {
            float x = X0 + 0.5f + i * 1.1f + hf(k * 20 + i) * 0.3f;
            if (fabsf(x) < 1.6f && k == 1) continue;                           // keep them out of the keeper's face
            icicle(x, H - 0.31f, z + (hf(k * 7 + i) - 0.5f) * 0.2f, 0.12f + hf(k * 31 + i) * 0.22f);
        }
    }
    // lanterns
    for (int i = 0; i < 2; i++) {
        float lx = LIGHTS[2][i].x, ly = LIGHTS[2][i].y, lz = LIGHTS[2][i].z;
        cbox(lx - 0.015f, ly + 0.2f, lz - 0.015f, lx + 0.015f, H - 0.3f, lz + 0.015f, 40, 34, 30);
        float lc[3] = { 1.35f, 1.2f, 0.9f };
        if (ON) c3pSprite(MT_LANTERN, lx, ly, lz, 0.42f, lc);
        glowSprite(lx, ly, lz, 1.1f, 0.55f, 0.42f, 0.2f);
    }
    // the door with frosted windows either side
    door(FRAME, LEAF, 150, 60, 56, 236, 196, 84);
    for (int s = 0; s < 2; s++) {
        float x0 = s ? 1.45f : -2.95f, x1 = s ? 2.95f : -1.45f;
        frontWindow(x0, x1, 1.35f, 2.55f, 0.55f + 0.35f * day, 0.62f + 0.33f * day, 0.72f + 0.28f * day, 120, 90, 64);
        for (int c = 0; c < 4; c++) {                                          // frost creeping in from the corners
            float cx = c & 1 ? x1 - 0.22f : x0, cy = c & 2 ? 2.33f : 1.35f;
            zGlow(cx, cy, cx + 0.22f, cy + 0.22f, Z1 - 0.015f, 0.92f, 0.96f, 1.0f);
        }
        cbox(x0 - 0.08f, 1.25f, Z1 - 0.22f, x1 + 0.08f, 1.3f, Z1 - 0.08f, 240, 244, 250);   // snow drift on the sill
    }
    backSigns();
    // crossed skis over the door
    for (int s = 0; s < 2; s++) {
        float p[4][3] = { { -1.1f + s * 2.2f, 3.35f, Z1 - 0.06f }, { -0.95f + s * 1.9f, 3.35f, Z1 - 0.06f }, { 1.1f - s * 2.2f, 2.75f, Z1 - 0.06f }, { 0.95f - s * 1.9f, 2.75f, Z1 - 0.06f } };
        float q[4][3] = { { p[0][0], p[0][1], p[0][2] }, { p[1][0], p[1][1], p[1][2] }, { p[3][0], p[3][1], p[3][2] }, { p[2][0], p[2][1], p[2][2] } };
        cquad(q, s ? 200 : 60, s ? 60 : 120, s ? 56 : 190, 0.9f);
    }
    // ---- west wall: firewood, the pot-bellied stove, skis + snowshoes + a sled ----
    for (int l = 0; l < 5; l++) for (int i = 0; i < 6 - (l > 2); i++) {           // firewood stack, log ends showing
        float z = Z0 + 0.3f + i * 0.33f + (l & 1) * 0.16f, y = l * 0.2f, x0 = X0 + 0.05f, x1 = X0 + 0.85f;
        if (z > Z0 + 2.3f) continue;
        cbox(x0, y, z - 0.15f, x1, y + 0.19f, z + 0.15f, 120, 84, 52);
        float o[3] = { x1 + 0.001f, y + 0.17f, z - 0.13f }, U[3] = { 0, 0, 0.26f }, V[3] = { 0, -0.15f, 0 };
        crect(o, U, V, 206, 168, 116, 1.0f);
        float o2[3] = { x1 + 0.002f, y + 0.12f, z - 0.05f }, U2[3] = { 0, 0, 0.1f }, V2[3] = { 0, -0.05f, 0 };
        crect(o2, U2, V2, 150, 110, 70, 1.0f);
    }
    {   // the stove
        float cx = X0 + 0.65f, cz = 298.5f;
        for (int i = 0; i < 4; i++) cbox(cx - 0.4f + (i & 1) * 0.72f, 0, cz - 0.4f + (i >> 1) * 0.72f, cx - 0.32f + (i & 1) * 0.72f, 0.18f, cz - 0.32f + (i >> 1) * 0.72f, 30, 30, 34);
        cbox(cx - 0.42f, 0.18f, cz - 0.42f, cx + 0.42f, 0.3f, cz + 0.42f, 44, 44, 50);
        cbox(cx - 0.5f, 0.3f, cz - 0.5f, cx + 0.5f, 0.85f, cz + 0.5f, 40, 40, 46);       // the belly
        cbox(cx - 0.42f, 0.85f, cz - 0.42f, cx + 0.42f, 1.0f, cz + 0.42f, 48, 48, 54);
        cbox(cx - 0.46f, 1.0f, cz - 0.46f, cx + 0.46f, 1.05f, cz + 0.46f, 70, 70, 78);
        cbox(cx + 0.5f, 0.4f, cz - 0.24f, cx + 0.52f, 0.75f, cz + 0.24f, 30, 30, 34);   // the grate door
        ANIM xGlow(cz - 0.2f, 0.44f, cz + 0.2f, 0.71f, cx + 0.525f, 1.0f * fl, 0.48f * fl, 0.12f);
        for (int i = 0; i < 3; i++) cbox(cx + 0.52f, 0.47f + i * 0.09f, cz - 0.2f, cx + 0.54f, 0.5f + i * 0.09f, cz + 0.2f, 30, 30, 34);
        ANIM glowSprite(cx + 0.6f, 0.58f, cz, 0.9f, 0.5f * fl, 0.24f * fl, 0.06f);
        cbox(cx - 0.08f, 1.05f, cz - 0.08f, cx + 0.08f, 2.4f, cz + 0.08f, 34, 34, 38);   // stovepipe
        cbox(cx - 0.08f, 2.3f, cz - 0.08f, cx - 0.5f, 2.46f, cz + 0.08f, 34, 34, 38);
        cbox(X0, 2.25f, cz - 0.14f, X0 + 0.05f, 2.51f, cz + 0.14f, 60, 60, 66);
        cbox(cx + 0.12f, 1.05f, cz - 0.25f, cx + 0.36f, 1.22f, cz - 0.02f, 190, 110, 60);   // copper kettle
        cbox(cx + 0.36f, 1.12f, cz - 0.16f, cx + 0.46f, 1.16f, cz - 0.12f, 190, 110, 60);
        cbox(cx + 0.2f, 1.22f, cz - 0.17f, cx + 0.28f, 1.27f, cz - 0.1f, 160, 90, 50);
        ANIM for (int i = 0; i < 3; i++) {                                               // steam
            float t = fmodf(FR * 0.008f + i * 0.33f, 1.0f);
            float c[3] = { 0.55f * (1 - t), 0.56f * (1 - t), 0.6f * (1 - t) };
            if (ON) c3pSprite(MT_FLUFF, cx + 0.5f + t * 0.2f, 1.2f + t * 0.9f, cz - 0.14f + sinf(t * 6 + i) * 0.05f, 0.12f + t * 0.25f, c);
        }
    }
    // skis, snowshoes and a sled in the corner
    for (int i = 0; i < 3; i++) {
        float z = 300.55f + i * 0.12f;
        int r = i == 1 ? 200 : 60, g = i == 1 ? 60 : 120, b = i == 1 ? 56 : 190;
        cbox(X0 + 0.04f, 0, z, X0 + 0.1f, 1.75f, z + 0.08f, r, g, b);
        cbox(X0 + 0.04f, 1.65f, z, X0 + 0.16f, 1.8f, z + 0.08f, r, g, b);
    }
    for (int s = 0; s < 2; s++) {                                                     // snowshoes on pegs
        float z = 301.05f + s * 0.4f, y = 1.3f;
        cbox(X0 + 0.02f, y, z - 0.15f, X0 + 0.06f, y + 0.55f, z - 0.11f, 150, 104, 60);
        cbox(X0 + 0.02f, y, z + 0.11f, X0 + 0.06f, y + 0.55f, z + 0.15f, 150, 104, 60);
        cbox(X0 + 0.02f, y - 0.04f, z - 0.11f, X0 + 0.06f, y, z + 0.11f, 150, 104, 60);
        cbox(X0 + 0.02f, y + 0.55f, z - 0.11f, X0 + 0.06f, y + 0.59f, z + 0.11f, 150, 104, 60);
        for (int k = 1; k < 5; k++) cbox(X0 + 0.03f, y + k * 0.11f, z - 0.11f, X0 + 0.05f, y + k * 0.11f + 0.015f, z + 0.11f, 210, 196, 160);
    }
    cbox(X0 + 0.2f, 0.12f, 300.5f, X0 + 0.95f, 0.18f, 301.85f, 150, 104, 60);         // the sled
    cbox(X0 + 0.2f, 0, 300.45f, X0 + 0.26f, 0.12f, 301.9f, 90, 90, 100); cbox(X0 + 0.89f, 0, 300.45f, X0 + 0.95f, 0.12f, 301.9f, 90, 90, 100);
    cbox(X0 + 0.28f, 0.18f, 300.6f, X0 + 0.88f, 0.6f, 301.2f, 170, 120, 70);
    cbox(X0 + 0.3f, 0.18f, 301.25f, X0 + 0.85f, 0.42f, 301.75f, 236, 236, 240);       // a bundle of white furs
    cbox(X0 + 0.34f, 0.42f, 301.3f, X0 + 0.8f, 0.5f, 301.7f, 214, 218, 228);
    // ---- back wall: shelves of blankets, fur hats, boots, preserves and frost crystals ----
    for (int k = 0; k < 3; k++) {
        float y = 1.3f + k * 0.55f;
        tboxT(TEX_DARKWOOD, -3.6f, y - 0.07f, Z0, 3.6f, y, Z0 + 0.45f, 0.8f, BEAM);
        cbox6(-3.6f, y, Z0 + 0.02f, 3.6f, y + 0.02f, Z0 + 0.45f, 240, 246, 252);
    }
    tboxT(TEX_DARKWOOD, -3.7f, 1.0f, Z0, -3.55f, 2.6f, Z0 + 0.47f, 0.8f, BEAM); tboxT(TEX_DARKWOOD, 3.55f, 1.0f, Z0, 3.7f, 2.6f, Z0 + 0.47f, 0.8f, BEAM);
    static const unsigned char BL[5][3] = { { 200, 56, 60 }, { 60, 120, 180 }, { 236, 232, 220 }, { 80, 140, 90 }, { 220, 170, 70 } };
    for (int i = 0; i < 5; i++) {                                                    // folded blankets
        float x = -3.2f + (i % 3) * 0.55f, y = 1.32f + (i / 3) * 0.13f;
        cbox(x - 0.22f, y, Z0 + 0.08f, x + 0.22f, y + 0.12f, Z0 + 0.4f, BL[i][0], BL[i][1], BL[i][2]);
        cbox(x - 0.22f, y + 0.05f, Z0 + 0.4f, x + 0.22f, y + 0.07f, Z0 + 0.41f, 255, 255, 255);
    }
    for (int i = 0; i < 3; i++) {                                                    // fur hats
        float x = 0.5f + i * 0.6f;
        cbox(x - 0.18f, 1.32f, Z0 + 0.1f, x + 0.18f, 1.52f, Z0 + 0.38f, BL[i + 1][0], BL[i + 1][1], BL[i + 1][2]);
        cbox(x - 0.2f, 1.32f, Z0 + 0.08f, x + 0.2f, 1.4f, Z0 + 0.4f, 240, 240, 244);
        cbox(x - 0.04f, 1.52f, Z0 + 0.2f, x + 0.04f, 1.6f, Z0 + 0.28f, 240, 240, 244);
    }
    for (int i = 0; i < 2; i++) { float x = 2.5f + i * 0.45f; cbox(x - 0.1f, 1.32f, Z0 + 0.12f, x + 0.1f, 1.62f, Z0 + 0.3f, 124, 86, 56); cbox(x - 0.1f, 1.32f, Z0 + 0.3f, x + 0.1f, 1.42f, Z0 + 0.42f, 124, 86, 56); cbox(x - 0.11f, 1.58f, Z0 + 0.11f, x + 0.11f, 1.65f, Z0 + 0.31f, 240, 240, 244); }
    for (int i = 0; i < 6; i++) {                                                    // jars of cloudberry preserves
        float x = -3.2f + i * 0.4f;
        cbox(x - 0.1f, 1.87f, Z0 + 0.14f, x + 0.1f, 2.1f, Z0 + 0.34f, i & 1 ? 230 : 190, i & 1 ? 150 : 50, i & 1 ? 60 : 80);
        cbox(x - 0.11f, 2.1f, Z0 + 0.13f, x + 0.11f, 2.14f, Z0 + 0.35f, 220, 60, 60);
    }
    for (int i = 0; i < 5; i++) {                                                    // frost crystals that glow
        float x = 0.4f + i * 0.6f, h = 0.15f + hf(i + 70) * 0.15f;
        gbox(x - 0.05f, 1.87f, Z0 + 0.2f, x + 0.05f, 1.87f + h, Z0 + 0.3f, 0.55f, 0.85f, 1.0f);
        gbox(x + 0.05f, 1.87f, Z0 + 0.22f, x + 0.11f, 1.87f + h * 0.6f, Z0 + 0.28f, 0.7f, 0.92f, 1.0f);
    }
    glowSprite(1.6f, 2.0f, Z0 + 0.35f, 1.4f, 0.12f, 0.2f, 0.28f);
    for (int i = 0; i < 4; i++) {                                                    // lanterns + rope coils on top
        float x = -3.0f + i * 1.9f;
        cbox(x - 0.12f, 2.4f, Z0 + 0.12f, x + 0.12f, 2.68f, Z0 + 0.36f, 60, 56, 50);
        cbox(x - 0.08f, 2.44f, Z0 + 0.1f, x + 0.08f, 2.64f, Z0 + 0.38f, 230, 200, 120);
        cbox(x + 0.3f, 2.4f, Z0 + 0.1f, x + 0.6f, 2.5f, Z0 + 0.4f, 196, 170, 120);
    }
    // ---- the counter: thick logs, an ice display case, a steaming mug, a bell ----
    tboxT(TEX_DARKWOOD, -COUNTER_HX, 0, COUNTER_Z0, COUNTER_HX, 1.0f, COUNTER_Z1, 0.8f, BEAM);
    for (int k = 0; k < 4; k++) {                                                    // log faces on its front
        float y0 = k * 0.25f;
        cbox(-COUNTER_HX, y0 + 0.02f, COUNTER_Z1, COUNTER_HX, y0 + 0.23f, COUNTER_Z1 + 0.06f, 168 - (k & 1) * 20, 128 - (k & 1) * 16, 90 - (k & 1) * 12);
    }
    cbox(-COUNTER_HX - 0.12f, 1.0f, COUNTER_Z0 - 0.1f, COUNTER_HX + 0.12f, 1.1f, COUNTER_Z1 + 0.14f, 186, 144, 100);
    for (int s = 0; s < 2; s++) {
        float x = s ? COUNTER_HX + 0.02f : -COUNTER_HX - 0.22f;
        cbox(x, 0, COUNTER_Z0, x + 0.2f, 1.1f, COUNTER_Z1 + 0.14f, 168, 128, 90);
        cbox(x + 0.05f, 1.0f, COUNTER_Z1 + 0.14f, x + 0.15f, 1.1f, COUNTER_Z1 + 0.15f, 206, 170, 120);
    }
    {   // the ice display case with a frozen gem
        float x0 = 1.4f, x1 = 2.5f, z0 = COUNTER_Z0 + 0.12f, z1 = COUNTER_Z0 + 0.78f, y0 = 1.1f, y1 = 1.5f;
        cbox(x0 - 0.04f, y0, z0 - 0.04f, x1 + 0.04f, y0 + 0.05f, z1 + 0.04f, 120, 90, 64);
        gbox(x0, y0 + 0.05f, z0, x1, y1, z1, 0.62f, 0.82f, 0.95f);
        gbox(x0 + 0.02f, y1 - 0.02f, z0 + 0.02f, x1 - 0.02f, y1 + 0.01f, z1 - 0.02f, 0.85f, 0.95f, 1.0f);
        float gy = 1.3f + 0.02f * sinf(FR * 0.05f);
        ANIM glowCube((x0 + x1) * 0.5f, gy, (z0 + z1) * 0.5f + 0.32f, 0.07f, 0.3f, 0.7f, 1.0f);
    }
    cbox(-1.1f, 1.1f, COUNTER_Z0 + 0.4f, -0.94f, 1.28f, COUNTER_Z0 + 0.56f, 230, 230, 236);   // a steaming mug
    cbox(-0.94f, 1.14f, COUNTER_Z0 + 0.45f, -0.9f, 1.24f, COUNTER_Z0 + 0.51f, 230, 230, 236);
    floorRect(-1.08f, COUNTER_Z0 + 0.42f, -0.96f, COUNTER_Z0 + 0.54f, 1.281f, 110, 60, 40);
    ANIM {
        float t = fmodf(FR * 0.01f, 1.0f), c[3] = { 0.45f * (1 - t), 0.45f * (1 - t), 0.5f * (1 - t) };
        if (ON) c3pSprite(MT_FLUFF, -1.02f, 1.35f + t * 0.4f, COUNTER_Z0 + 0.48f, 0.08f + t * 0.12f, c);
    }
    floorRect(-2.55f, COUNTER_Z0 + 0.2f, -1.65f, COUNTER_Z0 + 0.6f, 1.111f, 236, 228, 200);   // the ledger
    for (int l = 0; l < 4; l++) floorRect(-2.5f, COUNTER_Z0 + 0.27f + l * 0.08f, -1.75f, COUNTER_Z0 + 0.285f + l * 0.08f, 1.113f, 120, 104, 90);
    cbox(0.9f, 1.1f, COUNTER_Z0 + 0.45f, 1.1f, 1.13f, COUNTER_Z0 + 0.65f, 120, 90, 50);    // bell
    cbox(0.93f, 1.13f, COUNTER_Z0 + 0.48f, 1.07f, 1.22f, COUNTER_Z0 + 0.62f, 240, 200, 70);
    tboxT(TEX_DARKWOOD, -1.2f, 0, BARNABY_Z - 0.55f, 1.2f, BARNABY_STEP, COUNTER_Z0, 0.8f, BEAM);   // the keeper's step
    // ---- the tall corner: a coat rack of parkas ----
    {
        float cx = X1 - 0.45f, cz = Z0 + 0.6f;
        cbox(cx - 0.3f, 0, cz - 0.3f, cx + 0.3f, 0.06f, cz + 0.3f, 120, 84, 52);
        cbox(cx - 0.05f, 0, cz - 0.05f, cx + 0.05f, 2.55f, cz + 0.05f, 140, 100, 64);
        static const unsigned char PK[3][3] = { { 200, 60, 56 }, { 56, 120, 164 }, { 230, 180, 60 } };
        for (int i = 0; i < 3; i++) {
            float a = i * 2.094f + 0.5f, px = cx + cosf(a) * 0.22f, pz = cz + sinf(a) * 0.22f;
            cbox(px - 0.17f, 1.1f, pz - 0.12f, px + 0.17f, 2.2f, pz + 0.12f, PK[i][0], PK[i][1], PK[i][2]);
            cbox(px - 0.2f, 2.05f, pz - 0.15f, px + 0.2f, 2.38f, pz + 0.15f, 240, 240, 244);    // the fur hood
            cbox(px - 0.18f, 1.1f, pz - 0.13f, px + 0.18f, 1.18f, pz + 0.13f, 240, 240, 244);
        }
        cbox(cx - 0.16f, 2.55f, cz - 0.16f, cx + 0.16f, 2.72f, cz + 0.16f, 236, 236, 240);    // a fur hat on top
    }
    // drifting snow-dust near the windows
    ANIM for (int i = 0; i < 10; i++) {
        float t = fmodf(FR * 0.003f + hf(i + 500), 1.0f);
        float x = (i & 1 ? 2.2f : -2.2f) + (hf(i + 510) - 0.5f) * 1.3f + sinf(FR * 0.02f + i) * 0.1f;
        glowCube(x, 2.5f - t * 2.4f, Z1 - 0.3f - hf(i + 520) * 0.6f, 0.012f, 0.8f, 0.85f, 0.9f);
    }
}

// ===================================================================
//  3  SPORE & SPROUT (Fungal): a mushroom grotto
// ===================================================================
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
    if (glowGills) ANIM floorGlow(x - capR * 0.95f, z - capR * 0.95f, x + capR * 0.95f, z + capR * 0.95f, y + stem - 0.004f, gr, gg, gb);
}
static void tinyShroom(float x, float y, float z, float s, float r, float g, float b) {   // a glowing button mushroom
    cbox(x - s * 0.3f, y, z - s * 0.3f, x + s * 0.3f, y + s * 1.2f, z + s * 0.3f, 230, 222, 200);
    gbox(x - s, y + s * 1.2f, z - s, x + s, y + s * 1.7f, z + s, r, g, b);
}
static void vein(float x0, float y0, float x1, float y1, float zOrX, bool onX, float r, float g, float b) {   // a glowing line on a wall
    float dx = x1 - x0, dy = y1 - y0, len = sqrtf(dx * dx + dy * dy);
    if (!ON || len < 0.001f) return;
    float nx = -dy / len * 0.02f, ny = dx / len * 0.02f;
    float p[4][3];
    if (!onX) {
        float P[4][3] = { { x0 - nx, y0 - ny, zOrX }, { x1 - nx, y1 - ny, zOrX }, { x1 + nx, y1 + ny, zOrX }, { x0 + nx, y0 + ny, zOrX } };
        memcpy(p, P, sizeof p);
    } else {
        float P[4][3] = { { zOrX, y0 - ny, x0 - nx }, { zOrX, y1 - ny, x1 - nx }, { zOrX, y1 + ny, x1 + nx }, { zOrX, y0 + ny, x0 + nx } };
        memcpy(p, P, sizeof p);
    }
    float uv[4][2], t[3] = { r, g, b };
    miscUVc(uv);
    c3pQuadTint(TEX_MISC, p, uv, 1.0f, t, 1.0f);
}
// a branching mycelium vein from (x, y) along a wall
static void mycelium(float x, float y, float zOrX, bool onX, float dirX, unsigned seed, float pulse) {
    float px = x, py = y;
    ANIM for (int i = 0; i < 7; i++) {
        float ang = (hf(seed + i) - 0.5f) * 1.6f + (dirX > 0 ? 0.4f : M_PI - 0.4f) * 0.5f + 0.5f;
        float nx = px + dirX * (0.25f + hf(seed + i * 3) * 0.2f), ny = py + sinf(ang) * 0.22f;
        if (ny < 0.2f) ny = 0.2f;
        if (ny > H - 0.4f) ny = H - 0.4f;
        float k = 0.55f + 0.45f * sinf(FR * 0.03f + i * 0.6f + seed);
        vein(px, py, nx, ny, zOrX, onX, 0.22f * k * pulse, 0.85f * k * pulse, 0.72f * k * pulse);
        if (hf(seed + i * 11) < 0.35f) vein(nx, ny, nx + dirX * 0.18f, ny + 0.2f, zOrX, onX, 0.4f * k, 0.3f * k, 0.8f * k);
        px = nx; py = ny;
    }
}
static void bracketFungus(float x, float y, float z, bool onX, float sgn, float w) {   // a shelf fungus sticking out of a wall
    for (int k = 0; k < 3; k++) {
        float d = (0.28f - k * 0.08f) * w, half = (0.3f - k * 0.08f) * w, yy = y + k * 0.05f;
        int r = 190 + k * 20, g = 110 + k * 26, b = 60 + k * 20;
        if (onX) {
            float x0 = sgn > 0 ? x : x - d, x1 = sgn > 0 ? x + d : x;
            cbox6(x0, yy, z - half, x1, yy + 0.05f, z + half, r, g, b);
        } else {
            float z0 = sgn > 0 ? z : z - d, z1 = sgn > 0 ? z + d : z;
            cbox6(x - half, yy, z0, x + half, yy + 0.05f, z1, r, g, b);
        }
    }
}
static void buildFungal(void) {
    static const float EARTH[3] = { 1.15f, 1.0f, 0.95f }, WALL[3] = { 1.1f, 0.98f, 1.0f }, CEIL[3] = { 0.85f, 0.75f, 0.8f };
    static const float STUMP[3] = { 0.78f, 0.6f, 0.5f }, FRAME[3] = { 0.6f, 0.5f, 0.46f }, LEAF[3] = { 0.55f, 0.62f, 0.45f };
    float pulse = 0.85f + 0.15f * sinf(FR * 0.03f);
    floorTex(TEX_ROCK, 1.4f, EARTH);
    for (int i = 0; i < 18; i++) {                                                   // moss patches
        float x = X0 + 0.4f + hf(i + 600) * 9.2f, z = Z0 + 1.6f + hf(i + 640) * 6.2f, s = 0.15f + hf(i + 680) * 0.3f;
        if (fabsf(x) < COUNTER_HX + 0.3f && z < COUNTER_Z1 + 0.2f) continue;
        floorRect(x - s, z - s * 0.7f, x + s, z + s * 0.7f, 0.008f + (i & 3) * 0.001f, 70 + (i % 3) * 14, 118 + (i % 4) * 10, 50);
    }
    // a mossy round rug
    for (int k = 0; k < 4; k++) floorRect(-1.6f + k * 0.2f, 297.9f + k * 0.18f, 1.6f - k * 0.2f, 300.1f - k * 0.18f, 0.012f + k * 0.002f, k & 1 ? 104 : 80, k & 1 ? 150 : 128, k & 1 ? 70 : 56);
    wallBand(TEX_ROCK, 0, H, 1.6f, WALL);
    wallTrim(0, 0.12f, 70, 104, 50);
    // glowing mycelium veins on every wall
    mycelium(-4.6f, 0.4f, Z0 + 0.01f, false, 1, 11, pulse); mycelium(4.6f, 0.6f, Z0 + 0.01f, false, -1, 23, pulse);
    mycelium(Z1 - 0.3f, 0.5f, X0 + 0.01f, true, -1, 41, pulse); mycelium(296.6f, 2.6f, X0 + 0.01f, true, 1, 53, pulse);
    mycelium(Z1 - 0.4f, 0.3f, X1 - 0.01f, true, -1, 67, pulse);
    mycelium(-4.6f, 0.35f, Z1 - 0.01f, false, 1, 79, pulse); mycelium(4.6f, 2.8f, Z1 - 0.01f, false, -1, 97, pulse);
    // shelf fungi on the walls
    bracketFungus(X1, 1.2f, 300.8f, true, -1, 1.2f); bracketFungus(X1, 1.6f, 301.4f, true, -1, 0.8f);
    bracketFungus(-2.2f, 2.95f, Z1, false, -1, 1.0f); bracketFungus(2.4f, 0.8f, Z1, false, -1, 1.3f);
    // ceiling: roots hanging down, vines
    ceilTex(TEX_ROCK, 1.4f, CEIL);
    for (int i = 0; i < 16; i++) {
        float x = X0 + 0.4f + hf(i + 700) * 9.2f, z = Z0 + 0.4f + hf(i + 730) * 7.2f, len = 0.2f + hf(i + 760) * 0.7f;
        if (fabsf(x) < 1.4f && z < 297.0f) len *= 0.4f;
        cbox6(x - 0.025f, H - len, z - 0.025f, x + 0.025f, H, z + 0.025f, 110, 80, 60);
        cbox6(x - 0.012f + 0.04f, H - len * 0.6f, z - 0.012f, x + 0.012f + 0.04f, H - len * 0.3f, z + 0.012f, 110, 80, 60);
    }
    for (int i = 0; i < 10; i++) {                                                   // vines down the walls
        bool side = i & 1;
        float z = Z0 + 0.6f + hf(i + 800) * 6.8f, len = 0.6f + hf(i + 820) * 1.2f, x = side ? X1 - 0.03f : X0 + 0.03f;
        if (!side && z > 297.2f && z < 299.8f) continue;
        cbox(x - 0.02f, H - len, z - 0.02f, x + 0.02f, H, z + 0.02f, 70, 120, 50);
        for (float y = H - len + 0.1f; y < H; y += 0.22f) cbox(x - 0.04f, y, z - 0.07f, x + 0.04f, y + 0.06f, z + 0.07f, 90, 156, 64);
    }
    // the mushroom lamps
    static const float LC[3][3] = { { 0.3f, 1.0f, 0.95f }, { 0.95f, 0.45f, 1.0f }, { 0.55f, 1.0f, 0.5f } };
    static const int CAPC[3][3] = { { 60, 150, 160 }, { 150, 70, 170 }, { 90, 160, 70 } };
    ANIM for (int i = 0; i < 3; i++) {                                              // (they bob: built every frame)
        float x = LIGHTS[3][i].x, y = LIGHTS[3][i].y, z = LIGHTS[3][i].z, b = 0.04f * sinf(FR * 0.03f + i * 2);
        cbox(x - 0.015f, y + 0.25f + b, z - 0.015f, x + 0.015f, H, z + 0.015f, 90, 70, 56);
        cbox6(x - 0.26f, y + b, z - 0.26f, x + 0.26f, y + 0.07f + b, z + 0.26f, CAPC[i][0], CAPC[i][1], CAPC[i][2]);
        cbox(x - 0.21f, y + 0.07f + b, z - 0.21f, x + 0.21f, y + 0.14f + b, z + 0.21f, CAPC[i][0], CAPC[i][1], CAPC[i][2]);
        cbox(x - 0.14f, y + 0.14f + b, z - 0.14f, x + 0.14f, y + 0.2f + b, z + 0.14f, CAPC[i][0], CAPC[i][1], CAPC[i][2]);
        cbox(x - 0.07f, y + 0.2f + b, z - 0.07f, x + 0.07f, y + 0.23f + b, z + 0.07f, CAPC[i][0], CAPC[i][1], CAPC[i][2]);
        floorGlow(x - 0.24f, z - 0.24f, x + 0.24f, z + 0.24f, y - 0.003f + b, LC[i][0] * pulse, LC[i][1] * pulse, LC[i][2] * pulse);
        glowSprite(x, y - 0.05f + b, z, 0.9f, LC[i][0] * 0.25f, LC[i][1] * 0.25f, LC[i][2] * 0.25f);
        for (int k = 0; k < 4; k++) glowCube(x + cosf(k * 1.57f + i) * 0.16f, y + 0.1f + b, z + sinf(k * 1.57f + i) * 0.16f, 0.02f, 1.0f, 1.0f, 0.85f);   // spots
    }
    door(FRAME, LEAF, 80, 110, 60, 200, 230, 120);
    for (int s = 0; s < 2; s++) {                                                    // round-ish windows, moss round the frames
        float x0 = s ? 1.6f : -2.8f, x1 = x0 + 1.2f;
        float day = dayOf(S);
        frontWindow(x0, x1, 1.45f, 2.45f, 0.25f + 0.4f * day, 0.45f + 0.45f * day, 0.3f + 0.3f * day, 96, 74, 60);
        cbox(x0 - 0.12f, 2.55f, Z1 - 0.12f, x1 + 0.12f, 2.62f, Z1, 80, 130, 56);
        for (int k = 0; k < 4; k++) cbox(x0 + k * 0.35f, 2.35f - hf(k + s * 5) * 0.3f, Z1 - 0.1f, x0 + k * 0.35f + 0.05f, 2.6f, Z1 - 0.06f, 80, 140, 56);
    }
    backSigns();
    // ---- west wall: jars of glowing spores, a giant mushroom, crates of caps ----
    for (int j = 0; j < 2; j++) {
        float cz = Z0 + 0.65f + j * 1.05f, cx = X0 + 0.48f;
        cbox(cx - 0.36f, 0, cz - 0.36f, cx + 0.36f, 0.12f, cz + 0.36f, 110, 80, 56);
        gbox(cx - 0.3f, 0.12f, cz - 0.3f, cx + 0.3f, 0.32f + 0.45f * (j ? 0.7f : 1.0f), cz + 0.3f, j ? 0.25f : 0.2f, j ? 0.5f : 0.9f, j ? 0.9f : 0.5f);
        float top = 0.12f + 0.95f;
        cbox(cx - 0.33f, 0.12f, cz - 0.33f, cx - 0.3f, top, cz + 0.33f, 190, 220, 210);   // glass edges
        cbox(cx + 0.3f, 0.12f, cz - 0.33f, cx + 0.33f, top, cz + 0.33f, 190, 220, 210);
        cbox(cx - 0.33f, 0.12f, cz + 0.3f, cx + 0.33f, top, cz + 0.33f, 190, 220, 210);
        cbox(cx - 0.33f, 0.12f, cz - 0.33f, cx + 0.33f, top, cz - 0.3f, 190, 220, 210);
        cbox(cx - 0.2f, top, cz - 0.2f, cx + 0.2f, top + 0.1f, cz + 0.2f, 170, 130, 80);     // cork
        ANIM for (int i = 0; i < 5; i++) {
            float t = fmodf(FR * 0.004f + hf(i + j * 10 + 900), 1.0f);
            glowCube(cx + sinf(FR * 0.02f + i) * 0.18f, 0.6f + t * 0.4f, cz + cosf(FR * 0.017f + i * 2) * 0.18f, 0.02f, 0.85f, 1.0f, 0.9f);
        }
    }
    mushroom(X0 + 0.6f, 0, 298.5f, 1.85f, 0.95f, 186, 50, 60, true, 0.5f * pulse, 0.25f * pulse, 0.45f * pulse);
    for (int i = 0; i < 5; i++) tinyShroom(X0 + 0.3f + hf(i + 950) * 0.7f, 0, 297.7f + hf(i + 960) * 1.6f, 0.04f + hf(i + 970) * 0.03f, 0.3f, 1.0f, 0.9f);
    for (int c = 0; c < 2; c++) {                                                    // crates of mushrooms
        float z = 300.6f + c * 0.65f, y = c ? 0 : 0;
        float t[3] = { 0.85f, 0.7f, 0.6f };
        tboxT(TEX_PLANK, X0 + 0.05f, y, z, X0 + 0.85f, y + 0.5f, z + 0.58f, 1.4f, t);
        static const int MC[4][3] = { { 200, 60, 60 }, { 230, 170, 80 }, { 160, 90, 180 }, { 236, 226, 206 } };
        for (int i = 0; i < 6; i++) {
            float mx = X0 + 0.18f + (i % 3) * 0.24f, mz = z + 0.15f + (i / 3) * 0.26f;
            const int* m = MC[(i + c) & 3];
            cbox(mx - 0.1f, 0.5f, mz - 0.1f, mx + 0.1f, 0.58f, mz + 0.1f, m[0], m[1], m[2]);
            cbox(mx - 0.06f, 0.58f, mz - 0.06f, mx + 0.06f, 0.62f, mz + 0.06f, m[0], m[1], m[2]);
        }
    }
    // ---- back wall: shelf fungi as shelves; potions, herb bundles, potted sprouts ----
    for (int k = 0; k < 3; k++) {
        float y = 1.3f + k * 0.55f;
        cbox(-3.6f, y - 0.06f, Z0, 3.6f, y, Z0 + 0.45f, 196, 124, 70);
        cbox(-3.6f, y - 0.09f, Z0, 3.6f, y - 0.06f, Z0 + 0.48f, 226, 160, 96);
        for (int i = 0; i < 8; i++) { float x = -3.4f + i * 0.95f; cbox6(x - 0.14f, y - 0.09f, Z0 + 0.45f, x + 0.14f, y - 0.05f, Z0 + 0.52f, 226, 160, 96); }
    }
    static const float PC[5][3] = { { 0.3f, 1.0f, 0.8f }, { 1.0f, 0.4f, 0.9f }, { 0.6f, 1.0f, 0.3f }, { 0.4f, 0.6f, 1.0f }, { 1.0f, 0.8f, 0.3f } };
    for (int i = 0; i < 7; i++) {                                                    // shelf 1: potion bottles
        float x = -3.2f + i * 0.4f, hgt = 0.18f + (i % 3) * 0.05f;
        const float* c = PC[i % 5];
        cbox(x - 0.08f, 1.3f, Z0 + 0.16f, x + 0.08f, 1.3f + hgt, Z0 + 0.32f, 200, 220, 220);
        ANIM gbox(x - 0.065f, 1.31f, Z0 + 0.17f, x + 0.065f, 1.3f + hgt * 0.75f, Z0 + 0.31f, c[0] * pulse, c[1] * pulse, c[2] * pulse);
        cbox(x - 0.03f, 1.3f + hgt, Z0 + 0.21f, x + 0.03f, 1.3f + hgt + 0.06f, Z0 + 0.27f, 170, 130, 80);
    }
    for (int i = 0; i < 4; i++) {                                                    // potted sprouts
        float x = 0.6f + i * 0.7f;
        cbox(x - 0.12f, 1.3f, Z0 + 0.14f, x + 0.12f, 1.48f, Z0 + 0.36f, 176, 96, 62);
        floorRect(x - 0.1f, Z0 + 0.16f, x + 0.1f, Z0 + 0.34f, 1.47f, 80, 56, 40);
        tinyShroom(x, 1.48f, Z0 + 0.25f, 0.05f, PC[i][0], PC[i][1], PC[i][2]);
        cbox(x + 0.04f, 1.48f, Z0 + 0.2f, x + 0.06f, 1.6f, Z0 + 0.22f, 90, 160, 70);
    }
    for (int i = 0; i < 9; i++) {                                                    // herb bundles hanging under shelf 2 + 3
        float x = -3.3f + i * 0.8f, y = (i & 1) ? 2.31f : 1.76f;
        cbox(x - 0.01f, y - 0.06f, Z0 + 0.3f, x + 0.01f, y, Z0 + 0.32f, 170, 140, 100);
        cbox(x - 0.07f, y - 0.24f, Z0 + 0.25f, x + 0.07f, y - 0.06f, Z0 + 0.37f, i % 3 ? 96 : 150, i % 3 ? 140 : 110, i % 3 ? 60 : 70);
        cbox(x - 0.04f, y - 0.09f, Z0 + 0.24f, x + 0.04f, y - 0.06f, Z0 + 0.38f, 200, 60, 60);
    }
    for (int i = 0; i < 6; i++) {                                                    // shelf 2 + 3: jars with glowing things inside
        float x = -2.9f + i * 1.15f, y = 1.85f + (i & 1) * 0.55f;
        const float* c = PC[(i + 2) % 5];
        cbox(x - 0.13f, y, Z0 + 0.12f, x + 0.13f, y + 0.24f, Z0 + 0.38f, 190, 210, 205);
        for (int k = 0; k < 3; k++) glowCube(x - 0.06f + k * 0.06f, y + 0.07f + (k & 1) * 0.06f, Z0 + 0.25f, 0.03f, c[0], c[1], c[2]);
        cbox(x - 0.1f, y + 0.24f, Z0 + 0.15f, x + 0.1f, y + 0.29f, Z0 + 0.35f, 170, 130, 80);
    }
    // ---- the counter: a great shelf-fungus slab on a stump ----
    tboxT(TEX_DARKWOOD, -COUNTER_HX + 0.1f, 0, COUNTER_Z0 + 0.05f, COUNTER_HX - 0.1f, 0.95f, COUNTER_Z1 - 0.05f, 0.8f, STUMP);
    for (int k = 0; k < 6; k++) {                                                    // roots flaring at its foot
        float x = -COUNTER_HX + 0.3f + k * 1.08f;
        cbox(x - 0.12f, 0, COUNTER_Z1 - 0.05f, x + 0.12f, 0.22f, COUNTER_Z1 + 0.18f, 130, 92, 66);
        cbox(x - 0.07f, 0, COUNTER_Z1 + 0.18f, x + 0.07f, 0.1f, COUNTER_Z1 + 0.3f, 130, 92, 66);
    }
    for (int k = 0; k < 3; k++) {                                                    // the slab: rings of the fungus
        float in = k * 0.08f;
        cbox6(-COUNTER_HX - 0.2f + in, 0.95f + k * 0.05f, COUNTER_Z0 - 0.12f + in * 0.5f, COUNTER_HX + 0.2f - in, 1.0f + k * 0.05f, COUNTER_Z1 + 0.2f - in,
              k == 0 ? 160 : k == 1 ? 196 : 222, k == 0 ? 86 : k == 1 ? 120 : 160, k == 0 ? 44 : k == 1 ? 66 : 96);
    }
    for (int i = 0; i < 6; i++) tinyShroom(-COUNTER_HX + 0.2f + i * 1.12f, 0.95f - 0.02f, COUNTER_Z1 + 0.22f, 0.035f, PC[i % 5][0], PC[i % 5][1], PC[i % 5][2]);
    // mortar + pestle, a scale, the recipe book, a jar of spores
    cbox(-2.5f, 1.1f, COUNTER_Z0 + 0.35f, -2.2f, 1.25f, COUNTER_Z0 + 0.65f, 150, 146, 150);
    floorRect(-2.47f, COUNTER_Z0 + 0.38f, -2.23f, COUNTER_Z0 + 0.62f, 1.251f, 100, 160, 70);
    cbox(-2.32f, 1.2f, COUNTER_Z0 + 0.48f, -2.26f, 1.42f, COUNTER_Z0 + 0.54f, 170, 166, 170);
    cbox(-1.7f, 1.1f, COUNTER_Z0 + 0.3f, -0.9f, 1.112f, COUNTER_Z0 + 0.72f, 120, 60, 50);   // open book
    floorRect(-1.68f, COUNTER_Z0 + 0.32f, -1.31f, COUNTER_Z0 + 0.7f, 1.114f, 236, 224, 190);
    floorRect(-1.29f, COUNTER_Z0 + 0.32f, -0.92f, COUNTER_Z0 + 0.7f, 1.114f, 236, 224, 190);
    for (int l = 0; l < 4; l++) { floorRect(-1.64f, COUNTER_Z0 + 0.38f + l * 0.07f, -1.36f, COUNTER_Z0 + 0.39f + l * 0.07f, 1.116f, 120, 100, 80); floorRect(-1.25f, COUNTER_Z0 + 0.38f + l * 0.07f, -0.97f, COUNTER_Z0 + 0.39f + l * 0.07f, 1.116f, 120, 100, 80); }
    cbox(1.5f, 1.1f, COUNTER_Z0 + 0.3f, 1.8f, 1.42f, COUNTER_Z0 + 0.6f, 190, 210, 205);
    ANIM for (int k = 0; k < 4; k++) glowCube(1.58f + (k & 1) * 0.14f, 1.18f + (k >> 1) * 0.12f + 0.02f * sinf(FR * 0.05f + k), COUNTER_Z0 + 0.45f, 0.035f, 0.5f, 1.0f, 0.7f);
    cbox(1.52f, 1.42f, COUNTER_Z0 + 0.32f, 1.78f, 1.48f, COUNTER_Z0 + 0.58f, 170, 130, 80);
    cbox(2.1f, 1.1f, COUNTER_Z0 + 0.4f, 2.5f, 1.14f, COUNTER_Z0 + 0.6f, 214, 178, 80);    // brass scale
    cbox(2.28f, 1.14f, COUNTER_Z0 + 0.48f, 2.32f, 1.4f, COUNTER_Z0 + 0.52f, 214, 178, 80);
    cbox(2.05f, 1.38f, COUNTER_Z0 + 0.48f, 2.55f, 1.41f, COUNTER_Z0 + 0.52f, 214, 178, 80);
    cbox(2.02f, 1.28f, COUNTER_Z0 + 0.42f, 2.14f, 1.3f, COUNTER_Z0 + 0.58f, 214, 178, 80);
    cbox(2.46f, 1.28f, COUNTER_Z0 + 0.42f, 2.58f, 1.3f, COUNTER_Z0 + 0.58f, 214, 178, 80);
    tboxT(TEX_DARKWOOD, -1.2f, 0, BARNABY_Z - 0.55f, 1.2f, BARNABY_STEP, COUNTER_Z0, 0.8f, STUMP);   // the keeper's step: a stump
    floorRect(-1.15f, BARNABY_Z - 0.5f, 1.15f, COUNTER_Z0 - 0.02f, BARNABY_STEP + 0.002f, 206, 160, 110);
    // ---- the tall corner: a terrarium of glowing mushrooms on a mossy stump ----
    {
        float x0 = X1 - 0.88f, x1 = X1 - 0.05f, z0 = Z0 + 0.05f, z1 = Z0 + 1.15f;
        tboxT(TEX_DARKWOOD, x0, 0, z0, x1, 0.8f, z1, 0.8f, STUMP);
        cbox(x0 - 0.02f, 0.8f, z0 - 0.02f, x1 + 0.02f, 0.88f, z1 + 0.02f, 90, 140, 60);
        floorRect(x0 + 0.05f, z0 + 0.05f, x1 - 0.05f, z1 - 0.05f, 0.9f, 80, 120, 56);
        for (int i = 0; i < 6; i++) tinyShroom(x0 + 0.15f + hf(i + 990) * 0.55f, 0.9f, z0 + 0.15f + hf(i + 995) * 0.8f, 0.05f + hf(i + 999) * 0.04f, PC[i % 5][0], PC[i % 5][1], PC[i % 5][2]);
        for (int e = 0; e < 4; e++) {                                                // glass edges
            float ex = e & 1 ? x1 : x0, ez = e & 2 ? z1 : z0;
            cbox(ex - 0.02f, 0.88f, ez - 0.02f, ex + 0.02f, 1.9f, ez + 0.02f, 180, 200, 190);
        }
        cbox(x0, 1.88f, z0, x1, 1.92f, z1, 180, 200, 190);
        glowSprite((x0 + x1) * 0.5f, 1.2f, (z0 + z1) * 0.5f, 1.4f, 0.12f, 0.3f, 0.25f);
    }
    // tiny glowing mushrooms along the walls' feet
    for (int i = 0; i < 16; i++) {
        bool east = i & 1;
        float z = Z0 + 1.4f + hf(i + 1100) * 6.3f, x = east ? X1 - 0.12f : X0 + 0.12f;
        if (!east && z < 300.4f) continue;
        if (east && z > 295.8f && z < 300.2f) x = X1 - 0.45f;
        tinyShroom(x, 0, z, 0.03f + hf(i + 1120) * 0.03f, PC[i % 5][0], PC[i % 5][1], PC[i % 5][2]);
    }
    // spores drifting through the air
    ANIM for (int i = 0; i < 18; i++) {
        float t = fmodf(FR * 0.0015f + hf(i + 1200), 1.0f);
        float x = X0 + 0.6f + hf(i + 1210) * 8.8f + sinf(FR * 0.01f + i) * 0.3f, z = Z0 + 1.0f + hf(i + 1220) * 6.6f + cosf(FR * 0.012f + i) * 0.3f;
        const float* c = PC[i % 5];
        glowCube(x, 0.3f + t * 3.0f, z, 0.014f, c[0] * 0.9f, c[1] * 0.9f, c[2] * 0.9f);
    }
}

// ===================================================================
//  4  STARFALL EMPORIUM (Celestial): an observatory shop
// ===================================================================
static void star4(float x, float y, float z, float s, bool onX, float r, float g, float b) {   // a 4-point star on a wall / ceiling
    if (onX) { xGlow(z - s, y - s * 0.25f, z + s, y + s * 0.25f, x, r, g, b); xGlow(z - s * 0.25f, y - s, z + s * 0.25f, y + s, x, r, g, b); }
    else     { zGlow(x - s, y - s * 0.25f, x + s, y + s * 0.25f, z, r, g, b); zGlow(x - s * 0.25f, y - s, x + s * 0.25f, y + s, z, r, g, b); }
}
static void ring3(float cx, float cy, float cz, float rad, float tiltX, float spin, int n, float half, int r, int g, int b) {   // a ring of small cubes
    for (int i = 0; i < n; i++) {
        float a = spin + i * 2.0f * M_PI / n;
        float px = cosf(a) * rad, py = sinf(a) * rad * sinf(tiltX), pz = sinf(a) * rad * cosf(tiltX);
        litCube(cx + px, cy + py, cz + pz, half, r, g, b);
    }
}
static void sphere(float cx, float cy, float cz, float rad, int r, int g, int b) {    // a rounded blob of lit boxes
    for (int k = -2; k <= 2; k++) {
        float y = cy + k * rad * 0.38f, w = rad * sqrtf(1.0f - (k * 0.38f) * (k * 0.38f) * 0.9f);
        cbox6(cx - w, y - rad * 0.2f, cz - w, cx + w, y + rad * 0.2f, cz + w, r, g, b);
    }
}
static void column(float x, float z, float w) {
    cbox(x - w * 1.3f, 0, z - w * 1.3f, x + w * 1.3f, 0.22f, z + w * 1.3f, 228, 192, 96);
    cbox(x - w, 0.22f, z - w, x + w, H - 0.35f, z + w, 236, 234, 246);
    for (int k = 0; k < 3; k++) cbox(x - w * 1.02f, 0.4f + k * 1.0f, z - w * 0.15f, x + w * 1.02f, 1.2f + k * 1.0f, z + w * 0.15f, 220, 218, 232);   // flutes
    cbox(x - w * 1.35f, H - 0.35f, z - w * 1.35f, x + w * 1.35f, H - 0.18f, z + w * 1.35f, 228, 192, 96);
}
static void buildCelestial(void) {
    static const float MARBLE[3] = { 0.98f, 0.96f, 1.08f }, MARBLE2[3] = { 0.9f, 0.88f, 1.02f }, FRAME[3] = { 1.4f, 1.15f, 0.7f }, LEAF[3] = { 0.42f, 0.4f, 0.78f };
    float tw = FR * 0.04f;
    floorTex(TEX_STONE, 1.0f, MARBLE);
    // the floor inlay: a navy disc with a gold compass star and constellation points
    for (int k = 0; k < 5; k++) {
        float w = 1.6f - k * 0.0f, hz = 1.6f;
        float cut = (4 - k) * 0.12f;
        floorRect(-w + cut * 3.0f, 299.0f - hz + (k ? 0 : 0), w - cut * 3.0f, 299.0f + hz, 0.006f + k * 0.0005f, 40, 38, 104);
        (void)hz;
        if (k == 4) break;
    }
    floorRect(-1.6f, 297.75f, 1.6f, 300.25f, 0.006f, 40, 38, 104);
    floorRect(-1.25f, 297.4f, 1.25f, 300.6f, 0.0062f, 40, 38, 104);
    floorRect(-1.7f, 297.72f, 1.7f, 297.78f, 0.007f, 228, 192, 96); floorRect(-1.7f, 300.22f, 1.7f, 300.28f, 0.007f, 228, 192, 96);
    floorRect(-1.28f, 297.36f, 1.28f, 297.42f, 0.007f, 228, 192, 96); floorRect(-1.28f, 300.58f, 1.28f, 300.64f, 0.007f, 228, 192, 96);
    ANIM for (int i = 0; i < 8; i++) {                                               // compass star rays
        float a = i * M_PI / 4, len = (i & 1) ? 0.7f : 1.2f, w = 0.13f;
        float cx = 0, cz = 299.0f, ex = cx + cosf(a) * len, ez = cz + sinf(a) * len;
        float px = -sinf(a) * w, pz = cosf(a) * w;
        float p[4][3] = { { cx + px, 0.009f, cz + pz }, { ex, 0.009f, ez }, { ex, 0.009f, ez }, { cx - px, 0.009f, cz - pz } };
        float uv[4][2], t[3] = { 0.95f, 0.78f, 0.38f };
        miscUVc(uv);
        if (ON) c3pQuadTint(TEX_MISC, p, uv, 1.0f, t, 0.75f + 0.25f * sinf(tw + i));
    }
    for (int i = 0; i < 12; i++) {
        float a = i * 0.52f + 0.2f, rr = 1.0f + hf(i + 1300) * 0.4f;
        floorGlow(cosf(a) * rr - 0.025f, 299.0f + sinf(a) * rr - 0.025f, cosf(a) * rr + 0.025f, 299.0f + sinf(a) * rr + 0.025f, 0.01f, 0.9f, 0.92f, 1.0f);
    }
    // walls: marble below, a painted night sky above, gold trim
    wallBand(TEX_STONE, 0, 1.25f, 0.9f, MARBLE2);
    wallColor(1.25f, H, 34, 32, 86);
    wallTrim(1.2f, 1.3f, 228, 192, 96);
    wallTrim(H - 0.2f, H, 228, 192, 96);
    wallTrim(0, 0.1f, 228, 192, 96);
    ANIM for (int i = 0; i < 70; i++) {                                                   // the painted stars twinkle
        int wsel = i % 4;
        float u = hf(i + 1400), v = 1.4f + hf(i + 1450) * (H - 1.7f), s = 0.015f + hf(i + 1500) * 0.03f;
        float k = 0.55f + 0.45f * sinf(tw * (0.7f + hf(i) * 0.8f) + i);
        float c = k;
        if (wsel == 0)      { float x = X0 + 0.2f + u * 9.6f; if (fabsf(x) < 2.1f && v > 2.7f) continue; zGlow(x - s, v - s, x + s, v + s, Z0 + 0.01f, c, c, c * 0.95f); }
        else if (wsel == 1) { float x = X0 + 0.2f + u * 9.6f; if (fabsf(x) < 1.0f && v < 2.7f) continue; zGlow(x - s, v - s, x + s, v + s, Z1 - 0.01f, c, c, c * 0.95f); }
        else if (wsel == 2) { float z = Z0 + 0.2f + u * 7.6f; if (z > 297.4f && z < 299.4f && v < 2.8f) continue; xGlow(z - s, v - s, z + s, v + s, X0 + 0.01f, c, c * 0.95f, c); }
        else                { float z = Z0 + 0.2f + u * 7.6f; xGlow(z - s, v - s, z + s, v + s, X1 - 0.01f, c, c * 0.95f, c); }
    }
    star4(-3.2f, 2.9f, Z1 - 0.012f, 0.09f, false, 1.0f, 0.95f, 0.7f); star4(3.4f, 2.4f, Z1 - 0.012f, 0.07f, false, 1.0f, 0.95f, 0.7f);
    star4(-4.0f, 3.0f, Z0 + 0.012f, 0.08f, false, 1.0f, 0.95f, 0.7f); star4(4.1f, 2.0f, Z0 + 0.012f, 0.06f, false, 1.0f, 0.95f, 0.7f);
    // columns
    for (int k = 0; k <= 4; k++) {
        float x = X0 + k * (X1 - X0) / 4;
        if (k > 0 && k < 4) { column(x, Z0 + 0.12f, 0.1f); if (k != 2) column(x, Z1 - 0.12f, 0.1f); }
    }
    column(X0 + 0.14f, Z0 + 0.14f, 0.12f); column(X1 - 0.14f, Z0 + 0.14f, 0.12f); column(X0 + 0.14f, Z1 - 0.14f, 0.12f); column(X1 - 0.14f, Z1 - 0.14f, 0.12f);
    // ceiling: deep navy with stars and constellation lines
    {
        float o[3] = { X0, H, Z1 }, U[3] = { X1 - X0, 0, 0 }, V[3] = { 0, 0, Z0 - Z1 };
        crect(o, U, V, 24, 22, 66, 0.6f);
        ANIM for (int i = 0; i < 40; i++) {
            float x = X0 + 0.3f + hf(i + 1600) * 9.4f, z = Z0 + 0.3f + hf(i + 1650) * 7.4f, s = 0.015f + hf(i + 1700) * 0.025f;
            float k = 0.6f + 0.4f * sinf(tw * 0.9f + i * 1.3f);
            float o2[3] = { x - s, H - 0.01f, z + s }, U2[3] = { 2 * s, 0, 0 }, V2[3] = { 0, 0, -2 * s };
            glowRect(o2, U2, V2, k, k, k);
        }
    }
    // ---- the orrery: a glowing sun with planets circling, hung from the ceiling ----
    {
        float cx = LIGHTS[4][4].x, cy = LIGHTS[4][4].y, cz = LIGHTS[4][4].z;
        cbox6(cx - 0.02f, cy + 0.2f, cz - 0.02f, cx + 0.02f, H, cz + 0.02f, 228, 192, 96);
        glowCube(cx, cy, cz, 0.16f, 1.0f, 0.85f, 0.4f);
        glowCube(cx, cy, cz, 0.12f, 1.0f, 0.95f, 0.6f);
        glowSprite(cx, cy, cz, 1.6f, 0.5f, 0.4f, 0.15f);
        ring3(cx, cy, cz, 0.45f, 0.25f, 0.0f, 24, 0.012f, 228, 192, 96);
        ring3(cx, cy, cz, 0.8f, 0.25f, 0.0f, 36, 0.012f, 228, 192, 96);
        static const int PL[4][3] = { { 120, 180, 255 }, { 230, 120, 90 }, { 200, 160, 255 }, { 120, 230, 170 } };
        static const float PR_[4] = { 0.45f, 0.8f, 1.1f, 1.35f }, PS[4] = { 0.035f, 0.05f, 0.07f, 0.045f }, SP[4] = { 0.02f, 0.012f, 0.008f, 0.005f };
        ANIM for (int i = 0; i < 4; i++) {
            float a = FR * SP[i] + i * 1.7f, px = cx + cosf(a) * PR_[i], py = cy + sinf(a) * PR_[i] * sinf(0.25f), pz = cz + sinf(a) * PR_[i] * cosf(0.25f);
            cbox6(fminf(cx, px) - 0.008f, cy - 0.01f, cz - 0.008f, fmaxf(cx, px) + 0.008f, cy + 0.01f, cz + 0.008f, 200, 168, 84);   // its arm (roughly)
            litCube(px, py, pz, PS[i], PL[i][0], PL[i][1], PL[i][2]);
            if (i == 2) ring3(px, py, pz, 0.12f, 0.6f, FR * 0.01f, 12, 0.01f, 230, 210, 160);   // a ringed planet
        }
    }
    // floating crystal orbs (the room's lights) bob gently
    ANIM for (int i = 0; i < 4; i++) {
        float b = 0.06f * sinf(FR * 0.03f + i * 1.6f);
        float x = LIGHTS[4][i].x, y = LIGHTS[4][i].y + b, z = LIGHTS[4][i].z;
        glowCube(x, y, z, 0.1f, 0.75f, 0.7f, 1.0f);
        glowCube(x, y + 0.13f, z, 0.05f, 0.9f, 0.88f, 1.0f);
        glowCube(x, y - 0.13f, z, 0.05f, 0.9f, 0.88f, 1.0f);
        glowSprite(x, y, z, 1.1f, 0.3f, 0.28f, 0.5f);
        ring3(x, y, z, 0.2f, 1.2f, FR * 0.03f + i, 8, 0.012f, 228, 192, 96);
    }
    door(FRAME, LEAF, 60, 56, 130, 240, 210, 120);
    for (int i = 0; i < 8; i++) glowCube(-0.5f + (i & 3) * 0.33f, 0.7f + (i >> 2) * 1.0f, Z1 - 0.025f, 0.02f, 1.0f, 0.95f, 0.7f);   // stars on the door
    backSigns();
    // the west window: a starry night, whatever the time
    {
        float zc = 298.4f;
        xGlow(zc - 0.9f, 1.45f, zc + 0.9f, 2.65f, X0 + 0.012f, 0.1f, 0.1f, 0.3f);
        ANIM for (int i = 0; i < 14; i++) { float z = zc - 0.85f + hf(i + 1800) * 1.7f, y = 1.5f + hf(i + 1810) * 1.1f, k = 0.6f + 0.4f * sinf(tw + i); xGlow(z - 0.015f, y - 0.015f, z + 0.015f, y + 0.015f, X0 + 0.014f, k, k, k); }
        xGlow(zc + 0.3f, 2.2f, zc + 0.55f, 2.45f, X0 + 0.014f, 0.95f, 0.92f, 0.75f);   // a moon
        xGlow(zc + 0.38f, 2.28f, zc + 0.6f, 2.5f, X0 + 0.016f, 0.1f, 0.1f, 0.3f);
        cbox(X0, 2.65f, zc - 1.0f, X0 + 0.1f, 2.75f, zc + 1.0f, 228, 192, 96);
        cbox(X0, 1.35f, zc - 1.0f, X0 + 0.2f, 1.45f, zc + 1.0f, 228, 192, 96);
        cbox(X0, 1.45f, zc - 1.0f, X0 + 0.1f, 2.65f, zc - 0.9f, 228, 192, 96);
        cbox(X0, 1.45f, zc + 0.9f, X0 + 0.1f, 2.65f, zc + 1.0f, 228, 192, 96);
        cbox(X0, 1.45f, zc - 0.03f, X0 + 0.06f, 2.65f, zc + 0.03f, 228, 192, 96);
    }
    // ---- west wall: a brass telescope, a celestial globe, a crate of star charts ----
    {
        float bx = X0 + 0.5f, bz = Z0 + 1.2f;
        for (int k = 0; k < 3; k++) {                                                 // tripod legs (stepped toward the middle)
            float a = k * 2.094f + 0.3f;
            for (int s = 0; s < 6; s++) {
                float t = s / 6.0f, lx = bx + cosf(a) * 0.4f * (1 - t), lz = bz + sinf(a) * 0.4f * (1 - t);
                cbox(lx - 0.025f, t * 1.0f, lz - 0.025f, lx + 0.025f, t * 1.0f + 0.18f, lz + 0.025f, 180, 140, 70);
            }
        }
        cbox(bx - 0.06f, 1.0f, bz - 0.06f, bx + 0.06f, 1.12f, bz + 0.06f, 228, 192, 96);
        for (int s = 0; s < 12; s++) {                                               // the tube, tilted up toward the window
            float t = s / 11.0f, px = bx + 0.25f - t * 0.55f, py = 1.12f + 0.05f + t * 0.85f, pz = bz - 0.15f + t * 0.95f;
            float r = 0.065f - t * 0.02f;
            litCube(px, py, pz, r, s == 0 || s == 11 ? 228 : 196, s == 0 || s == 11 ? 192 : 150, s == 0 || s == 11 ? 96 : 70);
        }
        glowCube(bx - 0.3f, 2.02f, bz + 0.8f, 0.035f, 0.7f, 0.8f, 1.0f);             // its lens catching starlight
    }
    {   // celestial globe on a marble pedestal (the old mine cart's spot)
        float gx = X0 + 0.6f, gz = 298.5f;
        tboxT(TEX_STONE, gx - 0.35f, 0, gz - 0.35f, gx + 0.35f, 0.75f, gz + 0.35f, 1.5f, MARBLE);
        cbox(gx - 0.4f, 0.72f, gz - 0.4f, gx + 0.4f, 0.8f, gz + 0.4f, 228, 192, 96);
        sphere(gx, 1.18f, gz, 0.32f, 40, 38, 110);
        ANIM for (int i = 0; i < 10; i++) {
            float a = FR * 0.01f + i * 0.63f, yy = 1.0f + hf(i + 1900) * 0.36f;
            glowCube(gx + cosf(a) * 0.33f, yy, gz + sinf(a) * 0.33f, 0.018f, 1.0f, 0.95f, 0.7f);
        }
        ANIM ring3(gx, 1.18f, gz, 0.42f, 1.5708f, FR * 0.006f, 28, 0.014f, 228, 192, 96);
        ring3(gx, 1.18f, gz, 0.42f, 0.0f, 0.0f, 28, 0.014f, 228, 192, 96);
    }
    {   // a crate of star charts with crystals floating above
        float t2[3] = { 0.5f, 0.45f, 0.85f };
        tboxT(TEX_PLANK, X0 + 0.05f, 0, 300.5f, X0 + 0.85f, 0.6f, 301.6f, 1.4f, t2);
        cbox(X0 + 0.03f, 0.55f, 300.48f, X0 + 0.87f, 0.6f, 301.62f, 228, 192, 96);
        for (int i = 0; i < 6; i++) {
            float z = 300.65f + i * 0.16f;
            cbox(X0 + 0.15f, 0.6f, z - 0.05f, X0 + 0.75f, 0.7f, z + 0.05f, 236, 226, 196);
            cbox(X0 + 0.42f, 0.6f, z - 0.055f, X0 + 0.48f, 0.71f, z + 0.055f, 170, 60, 80);
        }
        ANIM for (int i = 0; i < 3; i++) {
            float b = 0.08f * sinf(FR * 0.035f + i * 2.1f), cx = X0 + 0.45f, cz = 300.8f + i * 0.35f, cy = 1.05f + i * 0.12f + b;
            float rot = FR * 0.02f + i;
            gbox(cx - 0.05f, cy - 0.1f, cz - 0.05f, cx + 0.05f, cy + 0.1f, cz + 0.05f, 0.6f + 0.2f * sinf(rot), 0.55f, 1.0f);
            glowSprite(cx, cy, cz, 0.5f, 0.2f, 0.18f, 0.4f);
        }
    }
    // ---- back wall: glass shelves of crystals, star jars, books, an hourglass, a meteorite ----
    for (int k = 0; k < 3; k++) {
        float y = 1.3f + k * 0.55f;
        cbox(-3.6f, y - 0.04f, Z0, 3.6f, y, Z0 + 0.45f, 170, 210, 230);
        cbox(-3.6f, y - 0.06f, Z0 + 0.43f, 3.6f, y - 0.04f, Z0 + 0.46f, 228, 192, 96);
        for (int b = 0; b < 4; b++) { float x = -3.3f + b * 2.2f; cbox(x - 0.025f, y - 0.16f, Z0, x + 0.025f, y - 0.04f, Z0 + 0.35f, 228, 192, 96); }
    }
    cbox(-3.7f, 1.0f, Z0, -3.55f, 2.6f, Z0 + 0.47f, 228, 192, 96); cbox(3.55f, 1.0f, Z0, 3.7f, 2.6f, Z0 + 0.47f, 228, 192, 96);
    for (int i = 0; i < 6; i++) {                                                    // shelf 1: glowing crystal clusters
        float x = -3.2f + i * 0.5f, h = 0.15f + hf(i + 2000) * 0.15f;
        float r = i & 1 ? 0.75f : 0.5f, g = i % 3 == 0 ? 0.9f : 0.6f;
        gbox(x - 0.04f, 1.3f, Z0 + 0.2f, x + 0.04f, 1.3f + h, Z0 + 0.28f, r, g, 1.0f);
        gbox(x - 0.1f, 1.3f, Z0 + 0.22f, x - 0.04f, 1.3f + h * 0.55f, Z0 + 0.27f, r, g, 1.0f);
        gbox(x + 0.04f, 1.3f, Z0 + 0.18f, x + 0.09f, 1.3f + h * 0.7f, Z0 + 0.24f, r, g, 1.0f);
    }
    for (int i = 0; i < 3; i++) {                                                    // star jars
        float x = 0.6f + i * 0.6f;
        cbox(x - 0.13f, 1.3f, Z0 + 0.12f, x + 0.13f, 1.6f, Z0 + 0.38f, 190, 210, 235);
        ANIM for (int k = 0; k < 5; k++) glowCube(x - 0.07f + hf(k + i * 7) * 0.14f, 1.37f + hf(k + i * 7 + 3) * 0.17f, Z0 + 0.25f, 0.02f, 1.0f, 0.95f, 0.6f + 0.3f * sinf(tw + k));
        cbox(x - 0.1f, 1.6f, Z0 + 0.15f, x + 0.1f, 1.65f, Z0 + 0.35f, 228, 192, 96);
    }
    {   // an hourglass
        float x = 2.85f;
        cbox(x - 0.13f, 1.3f, Z0 + 0.14f, x + 0.13f, 1.34f, Z0 + 0.36f, 228, 192, 96);
        cbox(x - 0.13f, 1.66f, Z0 + 0.14f, x + 0.13f, 1.7f, Z0 + 0.36f, 228, 192, 96);
        cbox(x - 0.09f, 1.34f, Z0 + 0.18f, x + 0.09f, 1.44f, Z0 + 0.32f, 236, 208, 140);
        cbox(x - 0.03f, 1.44f, Z0 + 0.22f, x + 0.03f, 1.56f, Z0 + 0.28f, 200, 220, 240);
        cbox(x - 0.07f, 1.56f, Z0 + 0.2f, x + 0.07f, 1.62f, Z0 + 0.3f, 236, 208, 140);
    }
    static const unsigned char BK[6][3] = { { 120, 40, 60 }, { 40, 60, 120 }, { 60, 110, 80 }, { 150, 110, 40 }, { 90, 50, 130 }, { 40, 40, 70 } };
    for (int i = 0; i < 14; i++) {                                                   // shelf 2: rows of books
        float x = -3.3f + i * 0.17f + (i > 6 ? 0.3f : 0);
        float hgt = 0.26f + hf(i + 2100) * 0.1f;
        cbox(x, 1.85f, Z0 + 0.12f, x + 0.15f, 1.85f + hgt, Z0 + 0.4f, BK[i % 6][0], BK[i % 6][1], BK[i % 6][2]);
        cbox(x + 0.02f, 1.85f + hgt * 0.7f, Z0 + 0.4f, x + 0.13f, 1.85f + hgt * 0.74f, Z0 + 0.41f, 228, 192, 96);
    }
    {   // a meteorite with glowing veins
        float x = 1.8f;
        cbox(x - 0.22f, 1.85f, Z0 + 0.1f, x + 0.24f, 2.1f, Z0 + 0.4f, 50, 44, 56);
        cbox(x - 0.15f, 2.1f, Z0 + 0.14f, x + 0.12f, 2.18f, Z0 + 0.34f, 56, 50, 62);
        gbox(x - 0.1f, 1.95f, Z0 + 0.4f, x + 0.12f, 1.97f, Z0 + 0.405f, 0.6f, 0.4f, 1.0f);
        gbox(x, 1.9f, Z0 + 0.4f, x + 0.02f, 2.05f, Z0 + 0.405f, 0.6f, 0.4f, 1.0f);
    }
    for (int i = 0; i < 5; i++) {                                                    // shelf 3: scrolls + brass instruments
        float x = -3.0f + i * 1.5f;
        cbox(x - 0.25f, 2.4f, Z0 + 0.15f, x + 0.25f, 2.5f, Z0 + 0.25f, 236, 226, 196);
        cbox(x - 0.25f, 2.5f, Z0 + 0.2f, x + 0.25f, 2.6f, Z0 + 0.3f, 236, 226, 196);
        ring3(x + 0.6f, 2.58f, Z0 + 0.25f, 0.14f, 1.5708f, 0.3f * i, 14, 0.012f, 228, 192, 96);
    }
    // ---- the counter: white marble, gold trim, a glowing constellation panel, a crystal ball ----
    tboxT(TEX_STONE, -COUNTER_HX, 0, COUNTER_Z0, COUNTER_HX, 1.0f, COUNTER_Z1, 1.4f, MARBLE);
    cbox(-COUNTER_HX - 0.1f, 1.0f, COUNTER_Z0 - 0.1f, COUNTER_HX + 0.1f, 1.1f, COUNTER_Z1 + 0.12f, 244, 242, 252);
    cbox(-COUNTER_HX - 0.1f, 1.0f, COUNTER_Z1 + 0.12f, COUNTER_HX + 0.1f, 1.04f, COUNTER_Z1 + 0.13f, 228, 192, 96);
    cbox(-COUNTER_HX - 0.05f, 0, COUNTER_Z1, COUNTER_HX + 0.05f, 0.1f, COUNTER_Z1 + 0.06f, 228, 192, 96);
    {
        float o[3] = { -COUNTER_HX + 0.3f, 0.85f, COUNTER_Z1 + 0.005f }, U[3] = { 2 * COUNTER_HX - 0.6f, 0, 0 }, V[3] = { 0, -0.55f, 0 };
        crect(o, U, V, 30, 28, 80, 1.0f);
        static const float CST[8][2] = { { -2.4f, 0.6f }, { -1.9f, 0.75f }, { -1.3f, 0.5f }, { -0.5f, 0.68f }, { 0.4f, 0.45f }, { 1.1f, 0.72f }, { 1.8f, 0.55f }, { 2.4f, 0.7f } };
        for (int i = 0; i < 8; i++) {
            float k = 0.7f + 0.3f * sinf(tw + i);
            ANIM zGlow(CST[i][0] - 0.03f, CST[i][1] - 0.03f, CST[i][0] + 0.03f, CST[i][1] + 0.03f, COUNTER_Z1 + 0.008f, k, k, k * 0.85f);
            if (i < 7) {
                float x0 = CST[i][0], y0 = CST[i][1], x1 = CST[i + 1][0], y1 = CST[i + 1][1];
                vein(x0, y0, x1, y1, COUNTER_Z1 + 0.007f, false, 0.3f, 0.35f, 0.6f);
            }
        }
    }
    {   // the crystal ball on a gold stand
        float cx = LIGHTS[4][5].x, cz = LIGHTS[4][5].z;
        cbox(cx - 0.12f, 1.1f, cz - 0.12f, cx + 0.12f, 1.16f, cz + 0.12f, 228, 192, 96);
        cbox(cx - 0.06f, 1.16f, cz - 0.06f, cx + 0.06f, 1.2f, cz + 0.06f, 228, 192, 96);
        float p = 0.75f + 0.25f * sinf(FR * 0.06f);
        ANIM {
            glowCube(cx, 1.33f, cz, 0.13f, 0.55f * p, 0.45f * p, 0.95f * p);
            glowCube(cx, 1.33f, cz, 0.1f, 0.75f * p, 0.7f * p, 1.0f * p);
            glowSprite(cx, 1.33f, cz, 0.8f, 0.3f * p, 0.25f * p, 0.5f * p);
        }
    }
    ANIM {                                                                           // an astrolabe
        ring3(1.9f, 1.24f, COUNTER_Z0 + 0.45f, 0.14f, 0.9f, FR * 0.015f, 16, 0.012f, 228, 192, 96);
        ring3(1.9f, 1.24f, COUNTER_Z0 + 0.45f, 0.1f, -0.6f, -FR * 0.02f, 12, 0.012f, 228, 192, 96);
    }
    cbox(1.87f, 1.1f, COUNTER_Z0 + 0.42f, 1.93f, 1.24f, COUNTER_Z0 + 0.48f, 228, 192, 96);
    for (int i = 0; i < 3; i++) cbox(2.3f, 1.1f + i * 0.06f, COUNTER_Z0 + 0.3f, 2.65f, 1.16f + i * 0.06f, COUNTER_Z0 + 0.6f, BK[i][0], BK[i][1], BK[i][2]);
    floorRect(-1.0f, COUNTER_Z0 + 0.25f, -0.4f, COUNTER_Z0 + 0.7f, 1.111f, 30, 28, 80);    // a star chart, unrolled
    for (int i = 0; i < 6; i++) floorGlow(-0.95f + hf(i + 2200) * 0.5f, COUNTER_Z0 + 0.3f + hf(i + 2210) * 0.35f, -0.93f + hf(i + 2200) * 0.5f, COUNTER_Z0 + 0.32f + hf(i + 2210) * 0.35f, 1.113f, 1.0f, 0.95f, 0.7f);
    cbox(-0.32f, 1.1f, COUNTER_Z0 + 0.6f, -0.3f, 1.35f, COUNTER_Z0 + 0.62f, 240, 240, 250);   // a quill
    tboxT(TEX_STONE, -1.2f, 0, BARNABY_Z - 0.55f, 1.2f, BARNABY_STEP, COUNTER_Z0, 1.4f, MARBLE2);   // the keeper's step
    cbox(-1.22f, BARNABY_STEP - 0.03f, BARNABY_Z - 0.57f, 1.22f, BARNABY_STEP, COUNTER_Z0, 228, 192, 96);
    // ---- the tall corner: a bookcase ----
    {
        float x0 = X1 - 0.9f, x1 = X1 - 0.02f, z0 = Z0 + 0.02f, z1 = Z0 + 1.18f;
        static const float WOOD[3] = { 0.55f, 0.42f, 0.5f };
        tboxT(TEX_DARKWOOD, x0, 0, z0, x1, 2.6f, z0 + 0.06f, 0.8f, WOOD);
        tboxT(TEX_DARKWOOD, x0, 0, z1 - 0.06f, x1, 2.6f, z1, 0.8f, WOOD);
        for (int l = 0; l < 5; l++) {
            float y = l * 0.58f;
            tboxT(TEX_DARKWOOD, x0, y, z0, x1, y + 0.05f, z1, 0.8f, WOOD);
            if (l == 4) break;
            for (int i = 0; i < 6; i++) {
                float z = z0 + 0.1f + i * 0.17f, hgt = 0.3f + hf(l * 9 + i + 2300) * 0.15f;
                cbox(x0 + 0.1f, y + 0.05f, z, x1 - 0.06f, y + 0.05f + hgt, z + 0.15f, BK[(i + l) % 6][0], BK[(i + l) % 6][1], BK[(i + l) % 6][2]);
                cbox(x0 + 0.09f, y + 0.05f + hgt * 0.7f, z + 0.02f, x0 + 0.1f, y + 0.05f + hgt * 0.75f, z + 0.13f, 228, 192, 96);
            }
        }
        cbox(x0, 2.6f, z0, x1, 2.68f, z1, 228, 192, 96);
    }
    // stardust drifting down through the room
    ANIM for (int i = 0; i < 16; i++) {
        float t = fmodf(FR * 0.0016f + hf(i + 2400), 1.0f);
        float x = X0 + 0.6f + hf(i + 2410) * 8.8f, z = Z0 + 1.0f + hf(i + 2420) * 6.6f;
        float k = 0.6f + 0.4f * sinf(tw * 2 + i);
        glowCube(x + sinf(FR * 0.01f + i) * 0.2f, H - 0.3f - t * 3.0f, z, 0.012f, k, k * 0.95f, k * 0.75f);
    }
}

static void buildWorld(int world) {
    switch (world) {
    case 1: buildForge(); break;
    case 2: buildFrost(); break;
    case 3: buildFungal(); break;
    default: buildCelestial(); break;
    }
}
// Recorded once per world (and again when the daylight through the windows has changed a
// step): everything outside ANIM, lit without the flicker. Each frame then only copies the
// chunks in view and builds the moving bits. (The rooms used to be rebuilt and relit from
// scratch every frame: ~2.5x the CPU of Haven's Shop, which kept them at 30 fps.)
static MeshRec REC;
static int     recKey = -1;
void shops3dBuildRoom(int world, const C3State* s, const C3Camera* cam) {
    (void)cam;
    S = s; FR = s ? s->frame : 0;
    if (world < 1 || world > 4) world = 4;
    int key = world * 64 + (int)(dayOf(s) * 24.0f + 0.5f);
    if (key != recKey) {
        PASS = PASS_STATIC; ON = true;
        meshRecBegin();
        buildWorld(world);
        meshRecEnd(&REC);
        recKey = REC.v ? key : -1;
        PASS = PASS_ALL; ON = true;
    }
    if (recKey < 0) { PASS = PASS_ALL; ON = true; buildWorld(world); return; }   // out of memory: build it all
    meshRecPlay(&REC);
    PASS = PASS_ANIM; ON = false;
    buildWorld(world);
    PASS = PASS_ALL; ON = true;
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
