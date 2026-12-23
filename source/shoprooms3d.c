// The inside of every world's Shop. See shoprooms3d.h.
//
// Each room has two functions: roomX() stands everything that keeps still (called once, when you
// walk in), liveX() draws what moves or glows (every frame: keep it short). All rooms share the
// layout in shops3d.h: x -5..5, z 294 (keeper's wall) .. 302 (door), 3.6 high, and what you can
// bump into (places3d.c shopSolid): a big thing in each west slot, the counter, the east-wall tool rack.
#include "shoprooms3d.h"
#include "boards3d.h"
#include "c3parts.h"
#include "mesh3d.h"
#include "shopkit3d.h"
#include "shops3d.h"
#include "tex3d.h"
#include "vox3d.h"
#include <math.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979f
#endif
#define X0 (-SHOP_HX)
#define X1 SHOP_HX
#define Z0 SHOP_Z0
#define Z1 SHOP_Z1
#define H  SHOP_H
#define CT 1.1f                        // the counter's top
#define CZ (COUNTER_Z0 + 0.45f)        // the middle of it
#define P2 ((float)M_PI * 0.5f)        // yaw of a prop on the west wall (faces +x); -P2: east wall
#define PI_ ((float)M_PI)              // ... on the front wall
static const float SH[3] = { 1.3f, 1.85f, 2.4f };   // the three shelves behind the counter
#define SZ (Z0 + 0.24f)                // the middle of a shelf

static const C3State* S;
static int FR;
static unsigned hsh(unsigned n) { n = (n << 13) ^ n; return (n * (n * n * 15731u + 789221u) + 1376312589u) & 0x7fffffffu; }
static float hf(unsigned n) { return (float)(hsh(n) % 10000) / 10000.0f; }
static float dayOf(const C3State* s) { return s ? (s->outside[0] + s->outside[1] + s->outside[2]) / 3.0f : 1.0f; }

// ===================================================================
//  Lights
// ===================================================================
typedef struct { float x, y, z, r, g, b, r2; int flicker; } SLight;   // r2: how far it reaches; flicker -1 = daylight
#define MAX_SL 8
static const float AMB[5][3] = { { 0.40f, 0.35f, 0.30f }, { 0.44f, 0.33f, 0.30f }, { 0.48f, 0.47f, 0.52f }, { 0.44f, 0.48f, 0.47f }, { 0.44f, 0.43f, 0.58f } };
static const SLight LIGHTS[5][MAX_SL] = {
    { { -2.6f, 2.7f, 298.6f, 0.62f, 0.48f, 0.30f, 14, 0 }, { 2.6f, 2.7f, 298.6f, 0.62f, 0.48f, 0.30f, 14, 0 }, { 0.0f, 2.7f, 300.3f, 0.50f, 0.39f, 0.25f, 10, 0 },
      { -2.4f, 2.2f, 296.1f, 0.66f, 0.50f, 0.30f, 8, 0 }, { 2.4f, 2.2f, 296.1f, 0.66f, 0.50f, 0.30f, 8, 0 },
      { -4.6f, 2.0f, 298.4f, 0.46f, 0.50f, 0.56f, 9, -1 }, { 0.0f, 1.9f, 301.6f, 0.42f, 0.46f, 0.52f, 10, -1 } },
    { { -2.6f, 2.5f, 298.6f, 0.62f, 0.34f, 0.15f, 14, 1 }, { 2.6f, 2.5f, 298.6f, 0.62f, 0.34f, 0.15f, 14, 2 }, { 0.0f, 2.6f, 300.4f, 0.48f, 0.27f, 0.12f, 12, 3 },
      { -3.6f, 0.8f, 298.5f, 1.10f, 0.46f, 0.14f, 11, 4 }, { 0.0f, 0.15f, 299.0f, 0.55f, 0.22f, 0.06f, 5, 5 },
      { -2.4f, 2.2f, 296.0f, 0.66f, 0.38f, 0.18f, 8, 6 }, { 2.4f, 2.2f, 296.0f, 0.66f, 0.38f, 0.18f, 8, 7 } },
    { { -2.6f, 2.7f, 298.6f, 0.60f, 0.46f, 0.28f, 14, 0 }, { 2.6f, 2.7f, 298.6f, 0.60f, 0.46f, 0.28f, 14, 0 }, { -3.7f, 0.7f, 298.5f, 0.90f, 0.46f, 0.18f, 9, 1 },
      { -2.4f, 2.2f, 296.1f, 0.62f, 0.50f, 0.34f, 8, 0 }, { 2.4f, 2.2f, 296.1f, 0.62f, 0.50f, 0.34f, 8, 0 },
      { -2.2f, 1.9f, 301.7f, 0.34f, 0.42f, 0.54f, 7, -1 }, { 2.2f, 1.9f, 301.7f, 0.34f, 0.42f, 0.54f, 7, -1 } },
    { { -2.6f, 2.5f, 298.6f, 0.20f, 0.62f, 0.58f, 13, 0 }, { 2.6f, 2.5f, 298.6f, 0.60f, 0.30f, 0.70f, 13, 0 }, { 0.0f, 2.6f, 300.4f, 0.40f, 0.66f, 0.34f, 12, 0 },
      { -4.3f, 0.8f, 295.3f, 0.20f, 0.60f, 0.38f, 5, 0 }, { -3.7f, 1.5f, 298.5f, 0.62f, 0.36f, 0.42f, 6, 0 },
      { -2.4f, 2.2f, 296.0f, 0.62f, 0.52f, 0.28f, 8, 0 }, { 2.4f, 2.2f, 296.0f, 0.62f, 0.52f, 0.28f, 8, 0 }, { 4.2f, 0.9f, 301.0f, 0.24f, 0.66f, 0.26f, 5, 0 } },
    { { -3.6f, 2.6f, 297.4f, 0.40f, 0.38f, 0.66f, 11, 0 }, { 3.6f, 2.6f, 300.9f, 0.40f, 0.38f, 0.66f, 11, 0 }, { -3.4f, 2.6f, 300.9f, 0.40f, 0.38f, 0.66f, 11, 0 },
      { 0.0f, 2.9f, 300.1f, 0.74f, 0.62f, 0.34f, 12, 0 }, { -2.4f, 2.2f, 296.0f, 0.58f, 0.52f, 0.44f, 8, 0 }, { 2.4f, 2.2f, 296.0f, 0.58f, 0.52f, 0.44f, 8, 0 },
      { -1.8f, 1.45f, 296.0f, 0.34f, 0.24f, 0.56f, 3, 0 }, { 3.6f, 2.6f, 297.4f, 0.40f, 0.38f, 0.66f, 11, 0 } },
};
static int  lightW;                                    // the room being built
static const C3State* lightS;
// n: the way the surface faces (NULL = light from all round, for people and other moving things)
static void roomLight(const float p[3], const float n[3], bool still, float l[3]) {
    float day = dayOf(lightS), up = n ? 0.88f + 0.12f * n[1] : 1.0f;
    int fr = lightS ? lightS->frame : 0;
    for (int i = 0; i < 3; i++) l[i] = AMB[lightW][i] * up;
    for (int i = 0; i < MAX_SL; i++) {
        const SLight* L = &LIGHTS[lightW][i];
        if (L->r2 <= 0) break;
        float d[3] = { L->x - p[0], L->y - p[1], L->z - p[2] }, d2 = d[0] * d[0] + d[1] * d[1] + d[2] * d[2];
        float a = 1.0f - d2 / (L->r2 * 1.5f);
        if (a <= 0) continue;
        if (n) {                                       // a face turned to the lamp gets the most, one turned away a third
            float c = (d[0] * n[0] + d[1] * n[1] + d[2] * n[2]) / sqrtf(d2 + 0.05f);
            a *= 0.80f + 0.50f * c;
        }
        a *= 1.12f;
        if (L->flicker > 0) a *= still ? 0.92f : 0.90f + 0.10f * sinf(fr * 0.23f + L->flicker * 1.7f) * sinf(fr * 0.11f + L->flicker);
        if (L->flicker < 0) a *= day;
        l[0] += a * L->r; l[1] += a * L->g; l[2] += a * L->b;
    }
}
static void stillLight(const float p[3], const float n[3], float out[3]) {
    roomLight(p, n, true, out);
    for (int i = 0; i < 3; i++) if (out[i] > 1.3f) out[i] = 1.3f;
}
void shopRoomLight(int w, const C3State* s, float x, float y, float z, float shade, float out[3]) {
    float p[3] = { x, y, z }, l[3];
    lightW = w < 0 || w > 4 ? 0 : w; lightS = s;
    roomLight(p, NULL, false, l);
    for (int i = 0; i < 3; i++) { float v = l[i] * shade; out[i] = v > 1.25f ? 1.25f : v; }
}

// ===================================================================
//  What glows and moves (built every frame)
// ===================================================================
static void glow(float x, float y, float z, float size, float r, float g, float b) { float c[3] = { r, g, b }; c3pSprite(MT_GLOW, x, y, z, size, c); }
static void spark(float x, float y, float z, float size, float r, float g, float b) { float c[3] = { r, g, b }; c3pSprite(MT_SPARK, x, y, z, size, c); }
static void puff(float x, float y, float z, float size, float k) { float c[3] = { k, k, k * 1.05f }; c3pSprite(MT_FLUFF, x, y, z, size, c); }
static void ember(float x, float y, float z, float half, float r, float g, float b) { float c[3] = { x, y, z }, rgb[3] = { r, g, b }; voxGlowCube(c, half, rgb); }
static void pane(int side, float u0, float u1, float y0, float y1, float out, float r, float g, float b) {   // a glowing window pane
    static const float N[4][3] = { { 0, 0, 1 }, { 0, 0, -1 }, { 1, 0, 0 }, { -1, 0, 0 } };
    float p[4][3], rgb[3] = { r, g, b };
    for (int i = 0; i < 4; i++) {
        float u = i == 1 || i == 2 ? u1 : u0, y = i >= 2 ? y0 : y1;
        p[i][0] = side >= SK_WEST ? (side == SK_WEST ? X0 : X1) + N[side][0] * out : u; p[i][1] = y;
        p[i][2] = side >= SK_WEST ? u : (side == SK_BACK ? Z0 : Z1) + N[side][2] * out;
    }
    if (!meshHidden(p)) voxGlowQuad(p, rgb);
}
static void skyPane(int side, float u0, float u1, float y0, float y1, float out) {      // ...showing the sky outside
    float day = dayOf(S), g[3] = { S ? S->sky[0] : 0.5f, S ? S->sky[1] : 0.7f, S ? S->sky[2] : 1.0f };
    pane(side, u0, u1, y0, y1, out, 0.16f + g[0] * day, 0.19f + g[1] * day, 0.28f + g[2] * day);
}
static void flame(float x, float y, float z, float size, unsigned seed) {               // a flickering stack of glowing cubes
    for (int i = 0; i < 5; i++) {
        float t = fmodf(FR * 0.07f + i * 0.21f + hf(seed) * 3, 1.0f), s = size * (0.42f - t * 0.32f);
        float jx = sinf(FR * 0.19f + i * 2.1f + seed) * size * 0.12f, jz = cosf(FR * 0.17f + i * 1.3f) * size * 0.12f;
        ember(x + jx, y + t * size * 1.6f, z + jz, s, 1.0f, 0.78f - t * 0.5f, t < 0.8f ? 0.28f - t * 0.3f : 0.04f);
    }
    glow(x, y + size * 0.4f, z, size * 3.4f, 0.55f, 0.27f, 0.09f);
}
static void sparks(float x, float y, float z, float spread, float height, int n, unsigned seed) {   // drifting up
    for (int i = 0; i < n; i++) {
        float t = fmodf(FR * (0.006f + hf(seed + i) * 0.006f) + hf(seed + i * 7), 1.0f);
        float ex = x + (hf(seed + i * 3) - 0.5f) * spread + sinf(FR * 0.05f + i) * 0.08f, ez = z + (hf(seed + i * 5) - 0.5f) * spread + cosf(FR * 0.04f + i) * 0.08f;
        ember(ex, y + t * height, ez, 0.018f * (1.0f - t * 0.6f), 1.0f, 0.55f + 0.3f * (1 - t), 0.15f);
    }
}
static void candle(float x, float y, float z, unsigned seed) {                          // just the flame
    float j = 0.004f * sinf(FR * 0.31f + seed);
    ember(x + j, y + 0.03f, z, 0.018f, 1.0f, 0.82f, 0.36f); ember(x + j * 2, y + 0.06f, z, 0.010f, 1.0f, 0.62f, 0.20f);
    glow(x, y + 0.04f, z, 0.34f + 0.02f * sinf(FR * 0.27f + seed * 2), 0.40f, 0.25f, 0.09f);
}
static void steam(float x, float y, float z, float rise, float size, unsigned seed) {
    for (int i = 0; i < 3; i++) { float t = fmodf(FR * 0.008f + i * 0.33f + hf(seed), 1.0f); puff(x + sinf(t * 6 + i + seed) * 0.05f, y + t * rise, z, size * (0.5f + t), 0.52f * (1 - t)); }
}
// The writing: signs painted by boards3d.c. They hang in the room's layer too, but light themselves a little.
static void signOn(int area, int side, float u0, float u1, float y0, float y1, float out) {
    float bu0, bv0, bu1, bv1, p[4][3], c[4][3];
    boardsUV(area, &bu0, &bv0, &bu1, &bv1);
    float uv[4][2] = { { bu0, bv0 }, { bu1, bv0 }, { bu1, bv1 }, { bu0, bv1 } };
    bool flip = side == SK_FRONT || side == SK_WEST;
    for (int i = 0; i < 4; i++) {
        bool right = i == 1 || i == 2;
        float u = right != flip ? u1 : u0;
        p[i][0] = side == SK_WEST ? X0 + out : side == SK_EAST ? X1 - out : u; p[i][1] = i >= 2 ? y0 : y1;
        p[i][2] = side == SK_BACK ? Z0 + out : side == SK_FRONT ? Z1 - out : u;
        stillLight(p[i], NULL, c[i]);
        for (int k = 0; k < 3; k++) { c[i][k] *= 0.9f; if (c[i][k] < 0.62f) c[i][k] = 0.62f; }
    }
    meshQuadSeen(TEX_BOARD, p, uv, c);
}

// ===================================================================
//  Fittings every room has, each in its own materials
// ===================================================================
typedef struct { int tile, lo, hi; } Stuff;             // a material: tile, color at the foot, color at the top
#define BEAM(x0, y0, z0, x1, y1, z1, m, size) skBeam(x0, y0, z0, x1, y1, z1, (m).tile, (m).lo, (m).hi, size)
#define WALL(side, u0, u1, y0, y1, out, m, size) skWall(side, u0, u1, y0, y1, out, (m).tile, (m).lo, (m).hi, size)

// The shelves behind the counter: a back board, three boards on brackets, end posts with a cap
static void shelves(Stuff board, Stuff post, Stuff back, int bracket) {
    WALL(SK_BACK, -3.6f, 3.6f, 0.95f, 2.82f, 0.025f, back, 0.8f);
    for (int k = 0; k < 3; k++) {
        BEAM(-3.62f, SH[k] - 0.06f, Z0, 3.62f, SH[k], Z0 + 0.45f, board, 0.8f);
        BEAM(-3.62f, SH[k] - 0.09f, Z0 + 0.42f, 3.62f, SH[k] - 0.02f, Z0 + 0.465f, post, 0.8f);         // its lip
        for (int b = 0; b < 4; b++) {                                                                  // scrolled brackets
            skBegin(3, 7, 10); int c = skTint(bracket, SK_IRON);
            skBox(1, 0, 0, 2, 7, 1, c); skBox(1, 6, 0, 2, 7, 10, c);
            for (int i = 0; i < 3; i++) skBox(1, 4 - i * 2, 7 - i * 2, 2, 6 - i * 2, 9 - i * 2, c);
            skPutAt(-2.7f + b * 1.8f, SH[k] - 0.06f, Z0 + 0.03f, 0, 1, 1.5f, 7, 0);
        }
    }
    for (int s = -1; s <= 1; s += 2) {
        BEAM(s * 3.64f - 0.09f, 0, Z0, s * 3.64f + 0.09f, 2.82f, Z0 + 0.5f, post, 0.8f);
        BEAM(s * 3.64f - 0.13f, 2.82f, Z0, s * 3.64f + 0.13f, 2.92f, Z0 + 0.54f, board, 0.8f);
    }
    signOn(SIGN_SHOP, SK_BACK, -1.95f, 1.95f, 2.86f, 3.5f, 0.14f);
    BEAM(-2.0f, 2.84f, Z0, 2.0f, 3.52f, Z0 + 0.12f, post, 0.8f);                                   // the board behind the sign
    signOn(SIGN_UPGRADES, SK_BACK, -3.45f, -2.15f, 1.075f, 1.235f, 0.475f);
}
// The counter's carcass: panels between posts, a skirting, the top with a rounded edge
static void counter(Stuff body, Stuff panel, Stuff top, Stuff post, float trim) {
    BEAM(-COUNTER_HX, 0, COUNTER_Z0, COUNTER_HX, 1.0f, COUNTER_Z1, body, 0.8f);
    BEAM(-COUNTER_HX - 0.12f, 1.0f, COUNTER_Z0 - 0.1f, COUNTER_HX + 0.12f, 1.1f, COUNTER_Z1 + 0.10f, top, 0.8f);
    BEAM(-COUNTER_HX - 0.09f, 0.95f, COUNTER_Z0 - 0.07f, COUNTER_HX + 0.09f, 1.0f, COUNTER_Z1 + 0.07f, post, 0.8f);
    BEAM(-COUNTER_HX - 0.04f, 0, COUNTER_Z1, COUNTER_HX + 0.04f, 0.12f, COUNTER_Z1 + 0.05f, post, 0.8f);
    for (int k = 0; k < 6; k++) {
        float x = -COUNTER_HX + k * 1.2f;
        BEAM(x - 0.06f, 0.12f, COUNTER_Z1, x + 0.06f, 0.95f, COUNTER_Z1 + 0.05f, post, 0.8f);
        if (k == 5) break;
        BEAM(x + 0.18f, 0.24f, COUNTER_Z1, x + 1.02f, 0.84f, COUNTER_Z1 + trim, panel, 0.8f);
    }
    BEAM(-1.2f, 0, BARNABY_Z - 0.55f, 1.2f, BARNABY_STEP, COUNTER_Z0, body, 0.8f);               // the keeper's step
}
// The way out: a paneled door in a frame, strap hinges, a knob, the EXIT sign
static void doorway(Stuff frame, Stuff leaf, int metal, int knob) {
    BEAM(-0.86f, 0, Z1 - 0.13f, -0.7f, 2.4f, Z1, frame, 0.6f); BEAM(0.7f, 0, Z1 - 0.13f, 0.86f, 2.4f, Z1, frame, 0.6f);
    BEAM(-0.95f, 2.4f, Z1 - 0.16f, 0.95f, 2.56f, Z1, frame, 0.6f);
    WALL(SK_FRONT, -0.7f, 0.7f, 0, 2.4f, 0.02f, leaf, 0.7f);
    for (int s = -1; s <= 1; s += 2) for (int k = 0; k < 2; k++) {                                // raised panels
        float y0 = k ? 1.32f : 0.22f, y1 = k ? 2.2f : 1.12f, xm = s * 0.33f;
        BEAM(xm - 0.24f, y0, Z1 - 0.05f, xm + 0.24f, y1, Z1, frame, 0.5f);
        BEAM(xm - 0.18f, y0 + 0.07f, Z1 - 0.065f, xm + 0.18f, y1 - 0.07f, Z1, leaf, 0.5f);
    }
    skBegin(22, 4, 2); int c = skTint(metal, SK_IRON); skBox(0, 1, 0, 16, 3, 1, c); skBox(16, 0, 0, 19, 4, 1, c); skBox(19, 1, 0, 22, 3, 1, c); skBox(2, 1, 1, 4, 3, 2, c); skBox(9, 1, 1, 11, 3, 2, c);
    skPut(0.36f, 0.32f, Z1 - 0.07f, PI_, 1); skPut(0.36f, 2.0f, Z1 - 0.07f, PI_, 1);
    skBegin(6, 9, 4); c = skTint(knob, SK_BRASS); skBox(1, 0, 0, 5, 9, 1, c); skBall(3, 5, 2.5f, 1.8f, 1.8f, 1.6f, c);
    skPut(-0.55f, 0.98f, Z1 - 0.1f, PI_, 1);
    signOn(SIGN_EXIT, SK_FRONT, -0.65f, 0.65f, 2.62f, 2.95f, 0.08f);
    BEAM(-0.68f, 2.6f, Z1 - 0.07f, 0.68f, 2.97f, Z1, frame, 0.6f);
}
// A window: frame, cross bars and sill (the panes glow: skyPane in the live part)
static void window(int side, float u0, float u1, float y0, float y1, Stuff f) {
    float um = (u0 + u1) * 0.5f, ym = (y0 + y1) * 0.5f;
#define BAR(a0, a1, b0, b1, d) do { if (side == SK_WEST) BEAM(X0, b0, a0, X0 + (d), b1, a1, f, 0.6f); else BEAM(a0, b0, Z1 - (d), a1, b1, Z1, f, 0.6f); } while (0)
    BAR(u0 - 0.1f, u1 + 0.1f, y1, y1 + 0.12f, 0.12f); BAR(u0 - 0.14f, u1 + 0.14f, y0 - 0.1f, y0, 0.26f);
    BAR(u0 - 0.1f, u0, y0, y1, 0.09f); BAR(u1, u1 + 0.1f, y0, y1, 0.09f);
    BAR(um - 0.03f, um + 0.03f, y0, y1, 0.05f); BAR(u0, um - 0.03f, ym - 0.03f, ym + 0.03f, 0.05f); BAR(um + 0.03f, u1, ym - 0.03f, ym + 0.03f, 0.05f);
#undef BAR
}
static void curtains(int side, float u0, float u1, float y0, float y1, int rgb, int band) {      // tied back at both sides, on a rod
    int h = (int)((y1 - y0) * 28);
    if (h > 44) h = 44;
    for (int s = 0; s < 2; s++) {
        skBegin(11, h, 4);
        int c = skTint(rgb, SK_CLOTH), t = skTint(band, SK_CLOTH);
        for (int y = 0; y < h; y++) {
            float q = (float)y / h, w = q > 0.35f ? 4.0f + 6.0f * (q - 0.35f) / 0.65f : 4.0f + 2.5f * (0.35f - q) / 0.35f;   // pinched where it's tied
            for (int x = 0; x < (int)w; x++) skBox(s ? 10 - x : x, y, 0, s ? 11 - x : x + 1, y + 1, 1 + (x % 3 != 2) + (y > h - 3), y < 2 || (y >= h * 35 / 100 && y < h * 35 / 100 + 2) ? t : c);
        }
        float u = s ? u1 - 0.1f : u0 + 0.1f;
        if (side == SK_WEST) skPut(X0 + 0.14f, y0, u0 + u1 - u, P2, 1); else skPut(u0 + u1 - u, y0, Z1 - 0.14f, PI_, 1);
    }
    Stuff rod = { SK_BRASS, 0xb08030, 0xe0b050 };
    if (side == SK_WEST) BEAM(X0 + 0.12f, y0 + h * SK_V, u0 - 0.16f, X0 + 0.17f, y0 + h * SK_V + 0.05f, u1 + 0.16f, rod, 0.6f);
    else BEAM(u0 - 0.16f, y0 + h * SK_V, Z1 - 0.17f, u1 + 0.16f, y0 + h * SK_V + 0.05f, Z1 - 0.12f, rod, 0.6f);
}
static void picture(int pic, int side, float u, float y, float w, float h, Stuff f) {              // framed
    skWallPic(pic, side, u, y, w, h, 0.05f);
    float t = 0.05f;
#define BAR(a0, a1, b0, b1) do { if (side == SK_WEST) BEAM(X0, b0, a0, X0 + 0.08f, b1, a1, f, 0.5f); else if (side == SK_EAST) BEAM(X1 - 0.08f, b0, a0, X1, b1, a1, f, 0.5f); \
        else if (side == SK_FRONT) BEAM(a0, b0, Z1 - 0.08f, a1, b1, Z1, f, 0.5f); else BEAM(a0, b0, Z0, a1, b1, Z0 + 0.08f, f, 0.5f); } while (0)
    BAR(u - w * 0.5f - t, u + w * 0.5f + t, y + h * 0.5f, y + h * 0.5f + t); BAR(u - w * 0.5f - t, u + w * 0.5f + t, y - h * 0.5f - t, y - h * 0.5f);
    BAR(u - w * 0.5f - t, u - w * 0.5f, y - h * 0.5f, y + h * 0.5f); BAR(u + w * 0.5f, u + w * 0.5f + t, y - h * 0.5f, y + h * 0.5f);
#undef BAR
}
static void frieze(int pic, float y0, float y1, float out, float len) {                           // a painted band round the walls
    float ym = (y0 + y1) * 0.5f, h = y1 - y0;
    for (int side = 0; side < 4; side++) {
        float a = side >= SK_WEST ? Z0 : X0, b = side >= SK_WEST ? Z1 : X1;
        int n = (int)((b - a) / len + 0.5f);
        for (int i = 0; i < n; i++) skWallPic(pic, side, a + (b - a) * (i + 0.5f) / n, ym, (b - a) / n, h, out);
    }
}
static void trim(float y0, float y1, float d, Stuff m) {                                          // a molding round the walls
    BEAM(X0, y0, Z0, X1, y1, Z0 + d, m, 0.8f); BEAM(X0, y0, Z1 - d, X1, y1, Z1, m, 0.8f);
    BEAM(X0, y0, Z0, X0 + d, y1, Z1, m, 0.8f); BEAM(X1 - d, y0, Z0, X1, y1, Z1, m, 0.8f);
}
static void walls(float y0, float y1, Stuff m, float size) {
    for (int side = 0; side < 4; side++) WALL(side, side >= SK_WEST ? Z0 : X0, side >= SK_WEST ? Z1 : X1, y0, y1, 0, m, size);
}
static void floorShades(void) {                                                                  // soft shadows round what stands on every room's floor
    skShade(-COUNTER_HX - 0.1f, Z0, COUNTER_HX + 0.1f, COUNTER_Z1 + 0.05f, 0.6f); skShade(X0, Z0, X0 + 0.9f, 296.4f, 0.5f);
    skShade(X0, 297.6f, X0 + 1.1f, 299.4f, 0.55f); skShade(X0, 300.5f, X0 + 0.95f, Z1, 0.5f);
    skShade(X1 - 0.35f, 295.9f, X1, 300.1f, 0.45f); skShade(X1 - 0.9f, Z0, X1, 295.3f, 0.5f); skShade(X1 - 0.95f, 300.75f, X1, Z1, 0.5f);
}
static void chain(float x, float z, float y0, float y1, int rgb) {
    int n = (int)((y1 - y0) * 28);
    if (n > 40) n = 40;
    skBegin(3, n, 3); int c = skTint(rgb, SK_IRON);
    for (int y = 0; y < n; y++) { int k = y % 4; if (k == 3) skBox(1, y, 1, 2, y + 1, 2, c); else if (y / 4 & 1) skBox(0, y, 1, 3, y + 1, 2, c); else skBox(1, y, 0, 2, y + 1, 3, c); if (k == 1) skBox(1, y, 1, 2, y + 1, 2, 0); }
    skPut(x, y1 - n * SK_V, z, 0, 1);
}

// ===================================================================
//  Goods
// ===================================================================
enum { BT_ROUND, BT_TALL, BT_SQUARE, BT_FLASK };
static void bottle(float x, float y, float z, int kind, int liquid, int seed) {
    skBegin(9, 15, 9);
    int g = skInk(0xa8c4c8, 0xe0f2f4, SK_GLASS), l = skInk(liquid, liquid, SK_GLASS | SK_GLOWS), k = skTint(0xa87846, SK_WOOD), p = skInk(0xf0e4c4, 0xf0e4c4, SK_FLAT);
    if (kind == BT_ROUND)       { skBall(4.5f, 4, 4.5f, 4, 4, 4, l); skTubeY(4.5f, 4.5f, 3.2f, 1.6f, 6, 9, g); skTubeY(4.5f, 4.5f, 1.6f, 1.6f, 9, 11, g); skTubeY(4.5f, 4.5f, 1.2f, 1.2f, 11, 13, k); }
    else if (kind == BT_TALL)   { skTubeY(4.5f, 4.5f, 2.7f, 2.7f, 0, 7, l); skTubeY(4.5f, 4.5f, 2.7f, 1.6f, 7, 10, g); skTubeY(4.5f, 4.5f, 1.2f, 1.2f, 10, 12, g); skTubeY(4.5f, 4.5f, 1.2f, 1.2f, 12, 14, k); skBox(3, 2, 7, 6, 5, 8, p); }
    else if (kind == BT_SQUARE) { skBox(1, 0, 1, 8, 6, 8, l); skBox(1, 6, 1, 8, 8, 8, g); skBox(3, 8, 3, 6, 10, 6, g); skBox(3, 10, 3, 6, 12, 6, k); skBox(2, 2, 8, 7, 5, 9, p); }
    else                        { skTubeY(4.5f, 4.5f, 4, 1.8f, 0, 6, l); skTubeY(4.5f, 4.5f, 1.8f, 1.2f, 6, 10, g); skTubeY(4.5f, 4.5f, 2, 2, 10, 11, g); }
    skPut(x, y, z, hf(seed) * 0.8f - 0.4f, 1);
}
static void jar(float x, float y, float z, int fill, int tile, int lid, int seed) {               // preserves under a tied cloth
    skBegin(9, 13, 9);
    int f = skTint(fill, tile), g = skInk(0xb8d0d4, 0xe4f4f6, SK_GLASS), c = skTint(lid, SK_CHECK), p = skInk(0xf4ead0, 0xf4ead0, SK_FLAT);
    skTubeY(4.5f, 4.5f, 3.8f, 3.8f, 0, 7, f); skTubeY(4.5f, 4.5f, 3.8f, 3.8f, 7, 9, g); skTubeY(4.5f, 4.5f, 4.2f, 4.2f, 9, 11, c); skTubeY(4.5f, 4.5f, 2.6f, 2.6f, 11, 12, c);
    skBox(3, 2, 8, 6, 5, 9, p);
    skPut(x, y, z, hf(seed) * 0.7f - 0.35f, 1);
}
static void sack(float x, float y, float z, float yaw, float sc, int rgb, int fill, int tile) {   // open at the top when it has a fill
    skBegin(16, 17, 16);
    int c = skTint(rgb, SK_CLOTH), s = skTint(0x8a6438, SK_ROPE), f = skInk(fill, fill, tile);
    skTubeY(8, 8, 7.8f, 7.8f, 0, 7, c); skTubeY(8, 8, 6.4f, 6.4f, 7, 9, c);
    if (fill) { skTubeY(8, 8, 7.4f, 7.4f, 9, 12, c); skBox(4, 11, 4, 12, 12, 12, f); skBox(5, 12, 5, 11, 13, 11, f); }
    else { skTubeY(8, 8, 4.4f, 2.4f, 9, 12, c); skTubeY(8, 8, 2.8f, 2.8f, 12, 13, s); skTubeY(8, 8, 2.4f, 4, 13, 16, c); }
    skPut(x, y, z, yaw, sc);
}
static void crate(float x, float y, float z, float yaw, int w, int h, int d, int wood, int mark) {  // boards, battens, iron corners, a stencil
    skBegin(w, h, d);
    int b = skTint(wood, SK_PLANK), f = skTint(wood, SK_WOOD), i = skTint(0x6a6a74, SK_IRON), m = skTint(mark, SK_FLAT);
    skBox(1, 0, 1, w - 1, h - 1, d - 1, b);
    for (int k = 0; k < 2; k++) {
        int y0 = k ? h - 3 : 0, x0 = k ? w - 3 : 0;
        skBox(0, y0, 0, w, y0 + 3, d, f); skBox(x0, 0, 0, x0 + 3, h, d, f); skBox(x0, 0, 0, x0 + 3, h, d, f);
        for (int e = 0; e < 2; e++) for (int g = 0; g < 2; g++) { int zz = e ? d - 1 : 0, yy = g ? h - 2 : 0; skBox(x0 ? w - 2 : 0, yy, zz, x0 ? w : 2, yy + 2, zz + 1, i); }
    }
    skBox(3, h - 2, 3, w - 3, h - 1, d - 3, b); skBox(3, h - 1, 3, w - 3, h, d - 3, 0);
    skBox(3, 3, d - 1, w - 3, h - 3, d, 0); skBox(3, 3, 0, w - 3, h - 3, 1, 0);
    int cx = w / 2, cy = h / 2;                                                                   // a pickaxe stencil on the front
    for (int k = -3; k <= 3; k++) skBox(cx + k, cy + 2 - (k * k + 2) / 4, d - 2, cx + k + 1, cy + 3 - (k * k + 2) / 4, d - 1, m);
    skBox(cx, cy - 3, d - 2, cx + 1, cy + 2, d - 1, m);
    skPut(x, y, z, yaw, 1);
}
static void barrel(float x, float y, float z, float sc, int wood, int hoop, int fill, int tile) {   // open on top when it has a fill
    skBegin(22, 27, 22);
    int c = skTint(wood, SK_PLANK | SK_ROT), i = skTint(hoop, SK_IRON), f = skInk(fill, fill, tile), r = skTint(wood, SK_WOOD);
    skTubeY(11, 11, 9, 9, 0, 26, c); skTubeY(11, 11, 10.4f, 10.4f, 4, 22, c);                     // staves, fuller in the middle
    skTubeY(11, 11, 10.4f, 10.4f, 4, 7, i); skTubeY(11, 11, 10.4f, 10.4f, 19, 22, i);
    skTubeY(11, 11, 7.4f, 7.4f, fill ? 23 : 25, 26, 0); if (fill) skTubeY(11, 11, 7.4f, 7.4f, 22, 23, f); else skBox(10, 25, 4, 12, 26, 18, r);
    skPut(x, y, z, 0, sc);
}
static void pick(float x, float y, float z, float yaw, float lean, float roll, int head, int wood) {   // a working pickaxe, standing on its handle
    skBegin(21, 32, 3);
    int w = skTint(wood, SK_WOOD | SK_ROT), m = skTint(head, SK_IRON), g = skTint(0x5a3a26, SK_LEATHER), e = skInk(0xb8bcc8, 0xd8dce8, SK_FLAT);
    skBox(10, 0, 0, 12, 29, 2, w); skBox(10, 2, 0, 12, 9, 2, g); skBox(9, 25, 0, 13, 30, 3, m);
    for (int k = 0; k < 4; k++) { int d = k * k * 4 / 14; skBox(8 - k * 2, 27 - d, 0, 10 - k * 2, 30 - d - k / 2, 2, k > 2 ? e : m); skBox(12 + k * 2, 27 - d, 0, 14 + k * 2, 30 - d - k / 2, 2, k > 2 ? e : m); }
    skTilt(lean, roll); skPut(x, y, z, yaw, 0.95f);
}
static void books(float x, float y, float z, float yaw, int n, int seed) {                        // a pile lying flat
    static const int C[6] = { 0xa8323a, 0x2f5f9e, 0x3f8a52, 0xc08a30, 0x6f4aa0, 0x8a5a34 };
    skBegin(14, n * 3, 11);
    int p = skInk(0xe8dcbc, 0xf4ead0, SK_FLAT);
    for (int i = 0; i < n; i++) { int c = skTint(C[hsh(seed + i) % 6], SK_LEATHER), in = hsh(seed + i * 5) % 3; skBox(in, i * 3, 0, 14 - in / 2, i * 3 + 3, 11 - in, c); skBox(in + 1, i * 3 + 1, 1, 14 - in / 2, i * 3 + 2, 11 - in, p); }
    skPut(x, y, z, yaw, 0.95f);
}
static void openBook(float x, float y, float z, float yaw, int cover) {
    skBegin(24, 3, 16);
    int c = skTint(cover, SK_LEATHER), p = skInk(0xf0e4c4, 0xfaf0d6, SK_PAPER), r = skInk(0xc83a3a, 0xc83a3a, SK_FLAT);
    skBox(0, 0, 0, 24, 1, 16, c); skBox(1, 1, 1, 11, 2, 15, p); skBox(13, 1, 1, 23, 2, 15, p); skBox(9, 1, 1, 15, 3, 15, p); skBox(12, 1, 1, 12, 3, 15, c); skBox(14, 2, 15, 15, 3, 16, r);
    skPut(x, y, z, yaw, 0.95f);
}
static void quill(float x, float y, float z, int ink, int feather) {
    skBegin(8, 16, 7); int g = skTint(ink, SK_GLASS), b = skTint(0x2a2438, SK_FLAT), f = skTint(feather, SK_FUR);
    skTubeY(3, 3, 2.8f, 2.8f, 0, 3, g); skTubeY(3, 3, 1.5f, 1.5f, 3, 5, b); skLine(3, 4, 3, 6, 15, 4, 0.5f, f); skLine(4, 8, 3, 7, 15, 4, 0.5f, f); skLine(5, 9, 4, 7, 13, 5, 0.5f, f);
    skPut(x, y, z, 0.3f, 1);
}
static void bell(float x, float y, float z, int metal) {
    skBegin(10, 8, 10); int w = skTint(0x6a4028, SK_WOOD), b = skTint(metal, SK_BRASS);
    skTubeY(5, 5, 4.6f, 4.6f, 0, 1, w); skTubeY(5, 5, 4, 3.6f, 1, 3, b); skTubeY(5, 5, 3.2f, 2, 3, 5, b); skBox(4, 5, 4, 6, 7, 6, b);
    skPut(x, y, z, 0, 1);
}
static void potPlant(float x, float y, float z, int pot, int leaf, int flower, int seed) {
    skBegin(13, 18, 13);
    int p = skTint(pot, SK_GRIT), l = skTint(leaf, SK_LEAF), f = skInk(flower, flower, SK_FLAT), c = skInk(0xffe070, 0xffe070, SK_FLAT);
    skBox(3, 0, 3, 10, 5, 10, p); skBox(2, 5, 2, 11, 7, 11, p);
    skBox(1, 8, 3, 12, 12, 10, l); skBox(3, 8, 1, 10, 12, 12, l); skBox(3, 7, 3, 10, 14, 10, l);
    for (int i = 0; i < 6; i++) { float a = i * 1.05f + seed; int fx = (int)(6.5f + cosf(a) * 4.4f), fz = (int)(6.5f + sinf(a) * 4.4f), fy = 10 + (i % 3) * 2; if (flower) { skBox(fx - 1, fy, fz - 1, fx + 1, fy + 2, fz + 1, i == 3 ? c : f); } }
    skPut(x, y, z, hf(seed) * 3, 0.95f);
}
static void helmet(float x, float y, float z, float yaw, int rgb, bool lamp) {
    skBegin(15, 10, 17);
    int c = skTint(rgb, SK_CAP), b = skTint(rgb, SK_FLAT), k = skTint(0x3a3030, SK_LEATHER), l = skInk(0xfff4b8, 0xfffce0, SK_FLAT | SK_GLOWS);
    skBox(1, 2, 2, 14, 5, 14, c); skBox(2, 5, 3, 13, 7, 13, c); skBox(4, 7, 5, 11, 8, 11, c); skBox(2, 2, 1, 13, 5, 15, c); skBox(0, 0, 1, 15, 2, 15, b); skBox(4, 0, 14, 11, 1, 17, b); skBox(7, 3, 1, 8, 9, 15, b); (void)k;
    if (lamp) { skBox(5, 3, 14, 10, 8, 16, b); skBox(6, 4, 15, 9, 7, 17, l); }
    skPut(x, y, z, yaw, 0.95f);
}
static void lamp(float x, float y, float z, float top, int metal, int light, bool chainUp) {       // a hanging miner's lantern, y = its middle
    skBegin(12, 18, 12);
    int m = skTint(metal, SK_BRASS), g = skInk(light, light, SK_GLASS | SK_GLOWS), f = skInk(0xfff8d8, 0xffffff, SK_FLAT | SK_GLOWS);
    skTubeY(6, 6, 5, 5, 0, 2, m); skBox(3, 3, 3, 9, 10, 9, g); skBox(4, 4, 2, 8, 9, 10, f); skBox(2, 4, 4, 10, 9, 8, f);
    for (int k = 0; k < 4; k++) { int a = k & 1 ? 10 : 1, b = k & 2 ? 10 : 1; skBox(a, 2, b, a + 1, 11, b + 1, m); }
    skTubeY(6, 6, 5, 5, 10, 12, m); skBox(3, 12, 3, 9, 14, 9, m); skBox(5, 14, 5, 7, 17, 7, m);
    skPutAt(x, y, z, 0.4f, 1, 6, 6.5f, 6);
    if (chainUp) chain(x, z, y + 0.36f, top, metal);
}
static void lampGlow(float x, float y, float z, float r, float g, float b) { float k = 0.94f + 0.06f * sinf(FR * 0.06f + x * 3); glow(x, y, z, 0.95f, r * k, g * k, b * k); }

// ===================================================================
//  0  HAVEN: Barnaby's general store. Warm oak, brass and a bit of everything
// ===================================================================
static const Stuff OAK = { SK_WOOD, 0x7a4c2a, 0xa06a3c }, OAKD = { SK_WOOD, 0x4e2f1c, 0x6e4528 }, OAKL = { SK_WOOD, 0xa87440, 0xc89458 };

static void mineCart(void) {                            // on its own bit of track, heaped with gems
    BEAM(X0, 0.05f, 297.62f, X0 + 1.02f, 0.06f, 299.38f, ((Stuff){ SK_COBBLE, 0x5a5048, 0x6a5e54 }), 0.7f);
    for (int i = 0; i < 5; i++) BEAM(X0 + 0.02f, 0.05f, 297.72f + i * 0.35f, X0 + 1.08f, 0.10f, 297.86f + i * 0.35f, OAKD, 0.5f);
    static const Stuff IRON = { SK_IRON, 0x6a6e78, 0x9aa0ac };
    BEAM(X0 + 0.24f, 0.10f, 297.62f, X0 + 0.30f, 0.16f, 299.38f, IRON, 0.5f); BEAM(X0 + 0.84f, 0.10f, 297.62f, X0 + 0.90f, 0.16f, 299.38f, IRON, 0.5f);
    skBegin(42, 32, 26);
    int c = skTint(0x7c818c, SK_IRON), r = skTint(0xb06a38, SK_IRON), w = skTint(0x4a4e58, SK_IRON), hub = skTint(0xd0a040, SK_BRASS), wd = skTint(0x4e6478, SK_IRON);
    int ore = skTint(0x7a7064, SK_COBBLE), g1 = skInk(0x2f8fe0, 0x9fe4ff, SK_CRYSTAL | SK_GLOWS), g2 = skInk(0xc02858, 0xff90a8, SK_CRYSTAL | SK_GLOWS), g3 = skInk(0x2fa050, 0xa8ffb0, SK_CRYSTAL | SK_GLOWS), g4 = skInk(0xd89a20, 0xffe890, SK_ORE);
    for (int y = 6; y < 21; y++) { int in = (20 - y) / 4; skBox(1 + in, y, 1 + in / 2, 41 - in, y + 1, 25 - in / 2, wd); }
    skBox(5, 6, 3, 37, 8, 23, c);
    skBox(0, 20, 0, 42, 23, 26, r); skBox(2, 21, 2, 40, 23, 24, 0);                                // the rim
    for (int k = 0; k < 4; k++) { int x = 5 + k * 10; for (int y = 7; y < 21; y++) { int in = (20 - y) / 8; skBox(x, y, 24 - in, x + 2, y + 1, 26 - in, c); if (y == 9 || y == 17) skBox(x, y, 25 - in, x + 2, y + 1, 26 - in, hub); } }
    for (int k = 0; k < 2; k++) for (int s = 0; s < 2; s++) { float x = 10.5f + k * 21; int z = s ? 22 : 2; skTubeZ(x, 4.5f, 4.5f, 4.5f, z, z + 2, w); skTubeZ(x, 4.5f, 2.8f, 2.8f, z + (s ? 1 : 0), z + (s ? 2 : 1), c); skTubeZ(x, 4.5f, 1.4f, 1.4f, s ? 22 : 1, s ? 25 : 4, hub); }
    skBox(3, 21, 3, 39, 23, 23, ore); skBox(6, 23, 5, 36, 25, 21, ore); skBox(11, 25, 8, 30, 27, 18, ore);
    skLine(12, 22, 14, 10, 29, 15, 1.7f, g1); skLine(15, 23, 11, 17, 28, 10, 1.3f, g1); skLine(27, 23, 15, 30, 29, 17, 1.8f, g2); skLine(31, 22, 11, 34, 26, 10, 1.3f, g2);
    skLine(21, 24, 16, 21, 30, 18, 1.6f, g3); skLine(23, 25, 9, 24, 29, 8, 1.2f, g3); skBall(14, 24, 18, 2.2f, 1.8f, 2, g4); skBall(34, 23, 17, 2, 1.8f, 2, g4);
    skPut(X0 + 0.57f, 0.16f, 298.5f, P2, 1);
}
static void cashRegister(float x, float y, float z) {
    skBegin(22, 24, 17);
    int b = skTint(0xd8a040, SK_BRASS), f = skTint(0xc08830, SK_FILIGREE), w = skTint(0x6a3c22, SK_WOOD), k = skInk(0xf0ead8, 0xfffaf0, SK_FLAT), d = skTint(0x2e2a34, SK_FLAT), g = skInk(0xd8f0e0, 0xf0fff4, SK_GLASS | SK_GLOWS), r = skInk(0xc83030, 0xc83030, SK_FLAT);
    skBox(0, 0, 0, 22, 6, 17, w); skBox(1, 1, 16, 21, 5, 17, f); skBox(9, 2, 16, 13, 4, 17, k);
    for (int y1 = 6; y1 < 18; y1++) { int zf = 16 - (y1 - 6); if (y1 > 13) zf = 9; skBox(1, y1, 1, 21, y1 + 1, zf, b); }
    for (int row = 0; row < 3; row++) for (int c = 0; c < 6; c++) { int yy = 8 + row * 2, zz = 16 - (yy - 6); skBox(3 + c * 3, yy, zz - 1, 5 + c * 3, yy + 1, zz + 1, row == 2 && c == 5 ? r : k); }
    skBox(3, 17, 3, 19, 23, 7, f); skBox(4, 18, 6, 18, 22, 7, g); skBox(0, 16, 1, 22, 18, 9, b);
    for (int n = 0; n < 3; n++) skBox(6 + n * 4, 19, 6, 8 + n * 4, 21, 7, d);
    skLine(21, 10, 8, 21, 15, 12, 0.5f, b); skBox(20, 15, 11, 22, 17, 13, w);
    skPut(x, y, z, 0, 0.95f);
}
static void scales(float x, float y, float z, int metal, int load, int tile) {
    skBegin(28, 20, 10);
    int b = skTint(metal, SK_BRASS), w = skTint(0x6a3c22, SK_WOOD), o = skInk(load, load, tile);
    skBox(7, 0, 1, 21, 2, 9, w); skTubeY(14, 5, 1.2f, 1.2f, 2, 17, b); skBall(14, 17.5f, 5, 1.8f, 1.8f, 1.8f, b); skLine(4, 14, 5, 24, 17, 5, 0.5f, b); skLine(4, 13, 5, 24, 16, 5, 0.5f, b);
    for (int s = 0; s < 2; s++) { int cx = s ? 23 : 5, y0 = s ? 7 : 4; skTubeY(cx, 5, 2.4f, 4.4f, y0, y0 + 2, b); skLine(cx - 4, y0 + 2, 5, cx, y0 + 9, 5, 0.5f, b); skLine(cx + 3, y0 + 2, 5, cx, y0 + 9, 5, 0.5f, b); if (!s) skBall(5, 7, 5, 3, 2, 3, o); else skBox(21, 9, 3, 25, 12, 7, b); }
    skPut(x, y, z, 0, 0.95f);
}
static void backpack(float x, float y, float z, float yaw, int rgb, int roll) {
    skBegin(18, 24, 13);
    int c = skTint(rgb, SK_CLOTH), l = skTint(0x6a4024, SK_LEATHER), b = skTint(0xe0b050, SK_BRASS), r = skTint(roll, SK_KNIT);
    skBox(1, 0, 0, 17, 13, 9, c); skBox(2, 13, 0, 16, 16, 8, c); skBox(2, 12, 1, 16, 17, 10, l); skBox(3, 10, 9, 15, 13, 11, l);
    skBox(4, 2, 9, 14, 8, 11, c); skBox(4, 7, 10, 14, 9, 12, l); skBox(8, 6, 11, 10, 8, 13, b); skBox(5, 9, 10, 6, 11, 12, b); skBox(12, 9, 10, 13, 11, 12, b);
    skBox(0, 17, 3, 18, 23, 8, r); skBox(0, 18, 2, 18, 22, 9, r); skBox(4, 16, 2, 6, 24, 10, l); skBox(12, 16, 2, 14, 24, 10, l); 
    skPut(x, y, z, yaw, 0.9f);
}
static void openChest(float x, float y, float z, float yaw, float sc, int wood, int metal) {         // treasure!
    skBegin(26, 25, 18);
    int w = skTint(wood, SK_PLANK), m = skTint(metal, SK_BRASS), g = skInk(0xffffff, 0xffffff, SK_COINS), r = skInk(0xd02a50, 0xff88a0, SK_CRYSTAL | SK_GLOWS), b = skInk(0x2878e0, 0x90dcff, SK_CRYSTAL | SK_GLOWS), in = skTint(0x8a2a34, SK_CLOTH);
    skBox(0, 0, 2, 26, 11, 18, w); skBox(2, 2, 4, 24, 11, 16, 0); skBox(2, 2, 4, 24, 3, 16, in);
    skBox(2, 3, 4, 24, 10, 16, g); skBox(4, 10, 6, 22, 12, 15, g); skBox(8, 12, 8, 19, 13, 13, g);
    for (int k = 0; k < 3; k++) { int xx = k * 12; skBox(xx, 0, 17, xx + 2, 11, 18, m); skBox(xx, 0, 1, xx + 2, 11, 3, m); } skBox(0, 9, 17, 26, 11, 18, m); skBox(11, 6, 17, 15, 11, 18, m); skBox(12, 7, 17, 14, 9, 18, 0);
    skBox(0, 11, 0, 26, 23, 5, w); skBox(2, 12, 2, 24, 21, 5, 0); skBox(2, 12, 1, 24, 21, 2, in);     // the lid, thrown back
 for (int k = 0; k < 3; k++) skBox(k * 12, 11, 0, k * 12 + 2, 23, 2, m); skBox(0, 21, 0, 26, 23, 5, m);
    skLine(8, 13, 12, 9, 15, 13, 1.2f, r); skLine(17, 13, 10, 18, 16, 11, 1.2f, b); skBox(13, 13, 13, 15, 15, 15, r);
    skPut(x, y, z, yaw, sc);
}
static void candyJar(float x, float y, float z, int lo, int hi) {
    skBegin(12, 17, 12);
    int g = skInk(0xc8e4e8, 0xf0fcff, SK_GLASS), l = skTint(0xc89038, SK_BRASS), a = skInk(lo, lo, SK_CHECK), b = skInk(hi, hi, SK_CHECK);
    skTubeY(6, 6, 5.1f, 5.1f, 0, 1, g); skTubeY(6, 6, 5.1f, 5.1f, 1, 5, a); skTubeY(6, 6, 5.1f, 5.1f, 5, 10, b); skTubeY(6, 6, 4.4f, 4.4f, 10, 12, g); skTubeY(6, 6, 5.1f, 5.1f, 12, 14, l); skBall(6, 15, 6, 1.6f, 1.6f, 1.6f, l);
    skPut(x, y, z, 0, 1);
}
static void boots(float x, float y, float z, float yaw, int rgb, int cuff) {
    skBegin(16, 13, 13);
    int c = skTint(rgb, SK_LEATHER), s = skTint(0x2e2420, SK_FLAT), f = skTint(cuff, SK_FUR), l = skInk(0xe8d8b0, 0xe8d8b0, SK_FLAT);
    for (int k = 0; k < 2; k++) { int o = k * 9; skBox(o, 0, 0, o + 7, 1, 12, s); skBox(o, 1, 0, o + 7, 5, 12, c); skBox(o, 5, 10, o + 7, 6, 12, 0); skBox(o, 5, 0, o + 7, 11, 7, c); skBox(o, 5, 7, o + 7, 6, 10, c); skBox(o, 10, 0, o + 7, 13, 7, f); skBox(o + 2, 11, 2, o + 5, 13, 6, 0); for (int y1 = 5; y1 < 10; y1 += 2) skBox(o + 2, y1, 6, o + 5, y1 + 1, 8, l); }
    skPut(x, y, z, yaw, 0.95f);
}
static void scrolls(float x, float y, float z, int basket) {                                       // rolled maps in a basket
    skBegin(15, 24, 13);
    int b = skTint(basket, SK_WICKER), p = skInk(0xe0cfa0, 0xf4e8c4, SK_PAPER), r = skInk(0xb83038, 0xb83038, SK_FLAT), s = skInk(0x3868a8, 0x3868a8, SK_FLAT);
    skTubeY(7.5f, 6.5f, 5, 6, 0, 10, b); skTubeY(7.5f, 6.5f, 4.5f, 4.5f, 8, 10, 0);
    skLine(4, 6, 6, 1, 20, 6, 1.4f, p); skLine(7, 6, 5, 8, 22, 4, 1.4f, p); skLine(10, 6, 7, 13, 19, 8, 1.4f, p); skLine(7, 6, 9, 6, 18, 11, 1.4f, p);
    skBox(1, 14, 5, 4, 15, 8, r); skBox(7, 15, 3, 9, 16, 6, s); skBox(11, 14, 6, 14, 15, 9, r);
    skPut(x, y, z, 0, 0.95f);
}
static void tins(float x, float y, float z, int seed) {                                            // a little pyramid of tins
    skBegin(18, 16, 8);
    int t = skInk(0xffffff, 0xffffff, SK_TINS), l = skTint(0xc0c4cc, SK_IRON);
    for (int k = 0; k < 3; k++) { int cx = k == 2 ? 9 : 4 + k * 10, yy = k == 2 ? 8 : 0; skTubeY(cx, 4, 3.9f, 3.9f, yy, yy + 7, t); skTubeY(cx, 4, 3.6f, 3.6f, yy + 7, yy + 8, l); }
    skPut(x, y, z, hf(seed) * 0.4f - 0.2f, 0.95f);
}
static void coil(float x, float y, float z, float sc, int rgb) {                                   // a coil of rope
    skBegin(18, 9, 18); int c = skTint(rgb, SK_ROPE);
    skTubeY(9, 9, 8.4f, 8.4f, 0, 7, c); skBox(6, 3, 6, 12, 9, 12, 0); skLine(9, 8, 2, 17, 8, 9, 0.9f, c);
    skPut(x, y, z, 0.5f, sc);
}
static void bookRow(float x, float y, float z, float yaw, int w, int h, int tile) {                // standing in a shelf
    skBegin(w, h, 8); int b = skInk(0xffffff, 0xffffff, tile), p = skInk(0xe8dcbc, 0xf4ead0, SK_FLAT);
    for (int i = 0; i < w; i += 3) { int hh = h - (int)(hsh(i + w * 7) % 3); skBox(i, 0, 0, i + 3, hh, 8, b); skBox(i, hh - 1, 1, i + 2, hh, 7, p); }
    skPut(x, y, z, yaw, 1);
}
static void tableTop(void) {                                                                       // Haven: the checkers corner
    barrel(4.42f, 0, 301.32f, 1.05f, 0x8a5c34, 0x5a5e68, 0, 0);
    skBegin(26, 3, 26); int w = skTint(0x7a4a28, SK_WOOD), a = skInk(0xe8d4a8, 0xe8d4a8, SK_FLAT), b = skInk(0x4a2818, 0x4a2818, SK_FLAT);
    skBox(0, 0, 0, 26, 2, 26, w); for (int i = 0; i < 64; i++) skBox(1 + i % 8 * 3, 1, 1 + i / 8 * 3, 4 + i % 8 * 3, 2, 4 + i / 8 * 3, (i % 8 + i / 8) & 1 ? b : a);
    skBox(0, 1, 0, 26, 3, 1, w); skBox(0, 1, 25, 26, 3, 26, w); skBox(0, 1, 0, 1, 3, 26, w); skBox(25, 1, 0, 26, 3, 26, w);
    skPut(4.42f, 1.02f, 301.32f, 0.25f, 0.95f);
    skBegin(26, 3, 26); int r = skInk(0xd83838, 0xff7060, SK_FLAT), k = skInk(0x28242c, 0x4a4654, SK_FLAT);
    static const unsigned char M[9][2] = { { 1, 0 }, { 3, 0 }, { 6, 1 }, { 2, 3 }, { 5, 2 }, { 4, 5 }, { 1, 6 }, { 6, 7 }, { 3, 6 } };
    for (int i = 0; i < 9; i++) skTubeY(2.5f + M[i][0] * 3, 2.5f + M[i][1] * 3, 1.2f, 1.2f, 0, i == 3 ? 2 : 1, i < 5 ? r : k);
    skPut(4.42f, 1.02f + 2 * SK_V * 0.95f, 301.32f, 0.25f, 0.95f);
}
static void stool(float x, float z, int wood, int seat, float yaw) {
    skBegin(16, 17, 16); int w = skTint(wood, SK_WOOD | SK_ROT), c = skTint(seat, SK_LEATHER);
    for (int i = 0; i < 4; i++) { int a = i & 1 ? 1 : 0, b = i & 2 ? 1 : 0; skLine(a ? 13 : 2, 0, b ? 13 : 2, a ? 11 : 4, 13, b ? 11 : 4, 0.9f, w); }
    skBox(3, 5, 3, 4, 6, 13, w); skBox(12, 5, 3, 13, 6, 13, w); skBox(3, 7, 3, 13, 8, 4, w); skBox(3, 7, 12, 13, 8, 13, w);
    skTubeY(8, 8, 7.6f, 7.6f, 13, 15, w); skTubeY(8, 8, 7, 5.5f, 15, 17, c);
    skPut(x, 0, z, yaw, 1);
}
static void bunting(float x0, float z0, float x1, float z1, float y, int a, int b, int c, float drop) {
    int cols[3] = { a, b, c };
    for (int i = 0; i < 12; i++) {
        float t = (i + 0.5f) / 12, sag = drop * 4 * t * (1 - t), yy = y - sag;
        skBegin(9, 9, 1); int f = skTint(cols[i % 3], SK_CLOTH), r = skInk(0xe8dcc0, 0xe8dcc0, SK_FLAT);
        for (int k = 0; k < 4; k++) skBox(3 - k, k * 2, 0, 6 + k, k * 2 + 2, 1, f);
        skBox(0, 8, 0, 9, 9, 1, r);
        skPutAt(x0 + (x1 - x0) * t, yy, z0 + (z1 - z0) * t, atan2f(-(z1 - z0), x1 - x0), 0.9f, 4.5f, 9, 0);
    }
}
static void coatHook(float x, float y, int kind, int rgb) {                                        // on the front wall
    skBegin(18, 34, 9);
    int b = skTint(0xc89038, SK_BRASS), c = skTint(rgb, SK_CLOTH), d = skTint(0x5a3a24, SK_LEATHER);
    skBox(8, 30, 0, 10, 33, 3, b); skBox(8, 30, 3, 10, 31, 5, b);
    if (kind == 0) {                                                                                // a coat
        for (int k = 0; k < 28; k++) { float w = k > 23 ? 3 + (28 - k) : 6.5f + (24 - k) * 0.09f; skBox((int)(9 - w), k + 3, 0, (int)(9 + w), k + 4, 4 + (k < 20), c); }
        skBox(8, 4, 4, 10, 27, 6, d); for (int k = 0; k < 4; k++) skBox(10, 8 + k * 5, 5, 11, 9 + k * 5, 6, b); skBox(1, 7, 1, 4, 25, 6, c); skBox(14, 7, 1, 17, 25, 6, c); skBox(4, 9, 4, 8, 12, 6, d); skBox(11, 9, 4, 15, 12, 6, d); skBox(4, 26, 1, 14, 30, 6, d); skBox(6, 28, 1, 12, 30, 6, 0);
    } else if (kind == 1) {                                                                         // a lantern
        int g = skInk(0xffd070, 0xfff0b0, SK_GLASS | SK_GLOWS); skLine(9, 22, 4, 9, 30, 4, 0.5f, b); skTubeY(9, 4.5f, 4, 2, 20, 23, b); skTubeY(9, 4.5f, 3.2f, 3.2f, 13, 20, g); skTubeY(9, 4.5f, 4.2f, 4.2f, 11, 13, b);
    } else {                                                                                        // a hat
        skTubeZ(9, 24, 8, 8, 1, 2, d); skTubeZ(9, 24, 4.6f, 4, 2, 6, d); skTubeZ(9, 24, 4.8f, 4.8f, 2, 3, c);
    }
    skPut(x, y, Z1 - 0.18f, PI_, 1);
}

static const float HL[5][3] = { { -2.6f, 2.72f, 298.6f }, { 2.6f, 2.72f, 298.6f }, { 0, 2.78f, 300.3f }, { -2.4f, 2.62f, 296.6f }, { 2.4f, 2.62f, 296.6f } };   // the lanterns
static void roomHaven(void) {
    static const Stuff WAIN = { SK_PLANK | SK_ROT, 0x6e4426, 0x93602f }, PLAS = { SK_PLASTER, 0xc8a878, 0xe4cca0 }, PANEL = { SK_PLANK, 0x8a5a30, 0xb07c44 };
    floorShades();
    skFloor(X0, Z0, X1, Z1, 0, SK_PLANK, 0x9a6a3e, 1.0f);
    skCeil(X0, Z0, X1, Z1, H, SK_PLANK, 0x7a5230, 1.0f);
    walls(0, 1.12f, WAIN, 0.8f); walls(1.12f, H, PLAS, 1.0f);
    trim(0, 0.14f, 0.05f, OAKD); trim(1.08f, 1.18f, 0.06f, OAK); trim(H - 0.16f, H, 0.09f, OAKD);
    frieze(SKD_FRIEZE, 1.2f, 1.42f, 0.02f, 1.6f);
    for (int i = 0; i < 4; i++) {                                                                  // posts and the beams over them, with braces
        float z = 294.09f + i * 2.605f;
        for (int s = -1; s <= 1; s += 2) {
            if (s < 0 || i == 0 || i == 3) BEAM(s * 4.92f - 0.09f, 0, z - 0.09f, s * 4.92f + 0.09f, H - 0.2f, z + 0.09f, OAK, 0.8f);
            skBegin(16, 16, 4); int c = skTint(0x8a5a32, SK_WOOD); for (int k = 0; k < 7; k++) skBox(k * 2, k * 2, 0, k * 2 + 4, k * 2 + 4, 4, c);
            skPutAt(s * 4.84f, H - 0.76f, z, s < 0 ? 0 : PI_, 1, 0, 0, 2);
        }
        if (i) BEAM(X0, H - 0.22f, z - 0.1f, X1, H, z + 0.1f, OAK, 0.8f);
    }
    BEAM(-0.1f, H - 0.14f, Z0 + 2, 0.1f, H, Z1, OAKD, 0.8f);
    skRug(SKD_RUG, -1.75f, 297.25f, 1.75f, 299.87f);
    doorway(OAK, PANEL, 0x4a4a52, 0xe0b050);
    counter(PANEL, OAKL, OAKL, OAKD, 0.03f);
    shelves(OAKL, OAKD, WAIN, 0x6a6a74);

    // on the counter: the till, sweets, scales, the ledger, a bell (the middle is for your tool)
    cashRegister(-2.45f, CT, CZ - 0.08f); candyJar(-1.72f, CT, CZ + 0.12f, 0xf04858, 0xffd0c0); candyJar(-1.38f, CT, CZ - 0.12f, 0x3aa8e8, 0xffe070);
    bell(-1.0f, CT, CZ + 0.2f, 0xe8b848); scales(1.62f, CT, CZ - 0.05f, 0xd8a040, 0xe8b830, SK_COINS); openBook(2.42f, CT, CZ + 0.05f, -0.15f, 0x7a2a30); quill(2.86f, CT, CZ - 0.16f, 0x2a4a90, 0xf0ece0);
    // hanging off the counter's front: sacks of feed, a coil, a basket
    sack(-2.55f, 0, 296.86f, 0.3f, 0.95f, 0xc8a878, 0xe0b858, SK_GRIT); sack(2.62f, 0, 296.84f, -0.4f, 0.95f, 0xbca070, 0x8a5a34, SK_GRIT);

    // the shelves behind Barnaby
    for (int k = 0; k < 2; k++) { helmet(-3.2f + k * 0.62f, SH[0], SZ, 0.2f, k ? 0xd84038 : 0xe8b030, true); helmet(3.2f - k * 0.62f, SH[0], SZ, -0.2f, k ? 0x4a9a50 : 0x3878c0, true); }
    books(-1.92f, SH[0], SZ, 0.1f, 4, 3); tins(-1.35f, SH[0], SZ, 4); tins(1.4f, SH[0], SZ, 9); scrolls(1.98f, SH[0], SZ, 0xb08850);
    potPlant(-0.85f, SH[0], SZ, 0xb8603a, 0x4a9a48, 0xf06a90, 2); potPlant(0.88f, SH[0], SZ, 0xb8603a, 0x4a9a48, 0xffc848, 5);
    static const int LQ[8] = { 0xe04058, 0x3f9ae8, 0x58c860, 0xf0a030, 0xa868e0, 0x40c8c0, 0xf0d040, 0xe070a8 };
    for (int k = 0; k < 7; k++) bottle(-3.3f + k * 0.34f, SH[1], SZ + (k & 1 ? 0.04f : -0.04f), k % 4, LQ[k], k);
    openChest(3.0f, SH[1], SZ - 0.02f, 0, 0.72f, 0x7a4826, 0xd8a840); sack(2.36f, SH[1], SZ, 0.2f, 0.68f, 0xc09a60, 0xffffff, SK_COINS); sack(1.86f, SH[1], SZ, -0.2f, 0.62f, 0xa87848, 0, 0);
    for (int k = 0; k < 3; k++) jar(0.85f + k * 0.34f, SH[1], SZ, k == 1 ? 0x9fd850 : k ? 0xf09030 : 0xc83048, k == 1 ? SK_LEAF : SK_GRIT, k & 1 ? 0xc83a40 : 0x3a6ab0, k);
    for (int k = 0; k < 3; k++) jar(-0.9f + k * 0.33f, SH[1], SZ, k == 1 ? 0xe8c060 : k ? 0x8a4a28 : 0x7a3a90, SK_GRIT, k & 1 ? 0x3a8a50 : 0xc83a40, k + 4);
    bookRow(-3.05f, SH[2] - 0.0f, SZ - 0.04f, 0, 27, 11, SK_BOOKS); bookRow(-2.3f, SH[2], SZ - 0.04f, 0, 12, 10, SK_BOOKS2); coil(-1.75f, SH[2], SZ, 0.68f, 0xc09a5c); tins(3.15f, SH[2], SZ, 21); coil(2.5f, SH[2], SZ, 0.68f, 0xa87a48); bookRow(1.75f, SH[2], SZ - 0.04f, 0, 24, 11, SK_BOOKS2);
    for (int k = 0; k < 4; k++) jar(-1.05f + k * 0.68f, SH[2], SZ, LQ[k * 2 + 1], SK_GRIT, k & 1 ? 0xc83a40 : 0x3a6ab0, k + 11);

    // west: tools in barrels, Barnaby's mine cart under the window, deliveries by the door
    barrel(-4.56f, 0, 296.05f, 1, 0x8a5c34, 0x5a5e68, 0x5a4030, SK_GRIT); barrel(-4.56f, 0, 295.18f, 1, 0x7a4e2c, 0x9a6a30, 0x5a4030, SK_GRIT);
    static const int HD[6] = { 0x9aa0ac, 0xc87a40, 0xd8b040, 0x70a8d8, 0xb84848, 0x9aa0ac };
    for (int k = 0; k < 6; k++) pick(-4.56f + 0.16f * cosf(k * 2.1f), 0.62f, (k < 3 ? 296.05f : 295.18f) + 0.17f * sinf(k * 2.1f), P2 + (k * 1.1f - 0.9f) * 0.5f, 0.05f + 0.05f * (k % 3), (k % 3 - 1) * 0.16f, HD[k], k & 1 ? 0xa87440 : 0x8a5a32);
    openChest(-4.55f, 0, 294.45f, 0.5f, 0.95f, 0x6a4020, 0xc89038);
    mineCart();
    window(SK_WEST, 297.85f, 299.15f, 1.6f, 2.75f, OAKL); curtains(SK_WEST, 297.75f, 299.25f, 1.55f, 2.84f, 0xc03a3a, 0xf0d890);
    for (int k = 0; k < 3; k++) potPlant(X0 + 0.16f, 1.6f, 298.1f + k * 0.4f, 0xa85a34, 0x4a9a48, k == 1 ? 0xffffff : k ? 0xf0c040 : 0xe86090, k);
    crate(-4.5f, 0, 301.42f, P2 + 0.05f, 26, 22, 24, 0xa87a48, 0xb83028); crate(-4.55f, 22 * SK_V, 301.52f, P2 - 0.12f, 20, 17, 18, 0x96683a, 0x3060a0); sack(-4.52f, 0, 300.72f, P2, 0.95f, 0xc8a878, 0xb8c878, SK_GRIT); coil(-4.56f, 39 * SK_V, 301.5f, 0.75f, 0xc09a5c);
    picture(SKD_PIC1, SK_WEST, 300.65f, 2.15f, 0.85f, 0.85f, OAKD); picture(SKD_PIC3, SK_WEST, 296.0f, 2.2f, 0.9f, 0.9f, OAKD);

    // east: the hutch, a bench of drawers with boots under the tool rack, checkers by the door
    BEAM(4.06f, 0, Z0, 4.14f, 2.62f, 295.3f, OAK, 0.8f); BEAM(4.0f, 2.62f, Z0, X1, 2.76f, 295.36f, OAKD, 0.8f); BEAM(4.14f, 0, 295.2f, X1, 0.86f, 295.28f, ((Stuff){ SK_DRAWER, 0x7a4c2a, 0xa06a3c }), 0.8f);
    for (int k = 0; k < 4; k++) { float y = k == 0 ? 0.86f : 0.86f + k * 0.44f; BEAM(4.1f, y, Z0, X1, y + 0.05f, 295.3f, OAKL, 0.8f); }
    BEAM(4.92f, 0.86f, 295.22f, X1, 2.62f, 295.3f, OAK, 0.8f);
    bookRow(4.55f, 0.91f, 295.1f, 0, 27, 11, SK_BOOKS); openBook(4.5f, 1.35f, 295.05f, 0.1f, 0x2f5f9e); books(4.75f, 1.35f, 294.6f, 0, 3, 7); helmet(4.45f, 1.79f, 295.0f, 0.1f, 0xe8b030, true); bottle(4.78f, 1.79f, 295.12f, BT_ROUND, 0x58c860, 3); bookRow(4.5f, 2.23f, 295.1f, 0, 24, 10, SK_BOOKS2);
    potPlant(4.5f, 2.76f, 294.9f, 0x4a78b0, 0x4a9a48, 0, 3);
    BEAM(X1 - 0.33f, 0.06f, 295.95f, X1, 0.5f, 300.05f, ((Stuff){ SK_DRAWER, 0x7a4c2a, 0xa06a3c }), 0.55f); BEAM(X1 - 0.36f, 0.5f, 295.9f, X1, 0.56f, 300.1f, OAKL, 0.8f);
    static const int BC[4] = { 0x8a5230, 0x5a3a26, 0xb8783a, 0x6a2c28 };
    for (int k = 0; k < 4; k++) boots(X1 - 0.19f, 0.56f, 296.35f + k * 0.62f, -P2 + 0.1f * (k - 1), BC[k], k & 1 ? 0xe8dcc0 : 0xc8a070);
    openChest(X1 - 0.22f, 0.56f, 299.0f, -P2, 0.62f, 0x7a4826, 0xd8a840); coil(X1 - 0.2f, 0.56f, 299.72f, 0.62f, 0xc09a5c);
    tableTop(); stool(3.72f, 301.6f, 0x9a6a3c, 0xa83a34, 0.4f);
    picture(SKD_PIC2, SK_EAST, 301.1f, 2.1f, 0.85f, 0.85f, OAKD);

    // round the door: Barnaby's map, coats, a banner
    picture(SKD_PIC4, SK_FRONT, 2.9f, 2.1f, 1.15f, 1.15f, OAKL);
    BEAM(-2.95f, 2.0f, Z1 - 0.05f, -1.35f, 2.14f, Z1, OAK, 0.6f);
    coatHook(-2.6f, 0.86f, 0, 0x3a5a8a); coatHook(-2.1f, 1.02f, 2, 0xc83a3a); coatHook(-1.65f, 0.98f, 1, 0);
    skWallPic(SKD_BANNER, SK_FRONT, 1.6f, 1.95f, 0.7f, 1.4f, 0.04f); BEAM(1.2f, 2.65f, Z1 - 0.1f, 2.0f, 2.7f, Z1 - 0.03f, OAKD, 0.5f);
    backpack(1.55f, 0, 301.72f, PI_ + 0.15f, 0x4a7a4a, 0xc83a3a); backpack(2.25f, 0, 301.7f, PI_ - 0.2f, 0xa8642e, 0x3a6ab0); barrel(3.05f, 0, 301.55f, 0.9f, 0x8a5c34, 0x5a5e68, 0xd83a34, SK_CAP);
    for (int k = 0; k < 5; k++) lamp(HL[k][0], HL[k][1], HL[k][2], k < 3 ? H - 0.14f : H - 0.05f, 0xb88838, 0xffc868, true);
    bunting(X0 + 0.2f, 297.0f, X1 - 0.2f, 297.0f, H - 0.24f, 0xc83a3a, 0xf0e4c4, 0x3a6ab0, 0.34f);
}
static void liveHaven(void) {
    for (int k = 0; k < 5; k++) lampGlow(HL[k][0], HL[k][1], HL[k][2], 0.42f, 0.28f, 0.11f);
    skyPane(SK_WEST, 297.85f, 299.15f, 1.6f, 2.75f, 0.03f);
    float t = fmodf(FR * 0.02f, 3.0f);                                                             // a twinkle on the gems, now and then
    if (t < 1) spark(X0 + 0.7f, 0.98f + 0.04f * t, 298.1f + 0.8f * hf((int)(FR * 0.02f / 3)), 0.22f * sinf(t * 3.1416f), 0.9f, 0.95f, 1.0f);
}

// ===================================================================
//  The room, baked once
// ===================================================================
static void (*const ROOMS[5])(void) = { roomHaven, roomHaven, roomHaven, roomHaven, roomHaven };
static void (*const LIVE[5])(void)  = { liveHaven, liveHaven, liveHaven, liveHaven, liveHaven };
static MeshLayer LAYER;
static int layerKey = -1, layerRoom = -1;
void shopRoomEnter(void) { layerRoom = -1; }
void shopRoomBuild(int world, const C3State* s) {
    S = s; FR = s ? s->frame : 0;
    if (world < 0 || world > 4) world = 0;
    if (layerRoom != world) {                              // you just walked in: only build it again if the world or the daylight changed since last time
        int key = world * 16 + (world == 0 || world == 2 ? (int)(dayOf(s) * 5.0f + 0.5f) : 0);
        layerRoom = world;
        if (key != layerKey) {
            layerKey = -1; lightW = world; lightS = s;
            if (skOpen(world, stillLight)) {
                meshLayerBegin();
                ROOMS[world]();
                if (meshLayerEnd(&LAYER, 298.0f)) layerKey = key; else layerRoom = -1;
                skClose();
            }
        }
    }
    if (layerKey >= 0) meshLayerShow(&LAYER);
    LIVE[world]();
}
