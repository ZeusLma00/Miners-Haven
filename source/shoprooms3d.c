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
    { { -2.6f, 2.5f, 298.6f, 0.66f, 0.36f, 0.20f, 14, 1 }, { 2.6f, 2.5f, 298.6f, 0.66f, 0.36f, 0.20f, 14, 2 }, { 0.0f, 2.6f, 300.4f, 0.48f, 0.27f, 0.12f, 12, 3 },
      { -3.6f, 0.8f, 298.5f, 1.10f, 0.46f, 0.14f, 11, 4 }, { 0.0f, 0.3f, 300.2f, 0.60f, 0.24f, 0.07f, 9, 5 },
      { -2.4f, 2.2f, 296.0f, 0.70f, 0.42f, 0.26f, 8, 6 }, { 2.4f, 2.2f, 296.0f, 0.70f, 0.42f, 0.26f, 8, 7 } },
    { { -2.6f, 2.7f, 298.6f, 0.60f, 0.46f, 0.28f, 14, 0 }, { 2.6f, 2.7f, 298.6f, 0.60f, 0.46f, 0.28f, 14, 0 }, { -3.7f, 0.7f, 298.5f, 0.90f, 0.46f, 0.18f, 9, 1 },
      { -2.4f, 2.2f, 296.1f, 0.62f, 0.50f, 0.34f, 8, 0 }, { 2.4f, 2.2f, 296.1f, 0.62f, 0.50f, 0.34f, 8, 0 },
      { -2.2f, 1.9f, 301.7f, 0.34f, 0.42f, 0.54f, 7, -1 }, { 2.2f, 1.9f, 301.7f, 0.34f, 0.42f, 0.54f, 7, -1 } },
    { { -2.6f, 2.5f, 298.6f, 0.20f, 0.62f, 0.58f, 13, 0 }, { 2.6f, 2.5f, 298.6f, 0.60f, 0.30f, 0.70f, 13, 0 }, { 0.0f, 2.6f, 300.4f, 0.46f, 0.60f, 0.40f, 12, 0 },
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
static void soften(float l[3], float most) {             // too bright: dimmed as a whole, so the color stays
    float m = fmaxf(l[0], fmaxf(l[1], l[2]));
    if (m > most) for (int i = 0; i < 3; i++) l[i] *= most / m;
}
static void stillLight(const float p[3], const float n[3], float out[3]) { roomLight(p, n, true, out); soften(out, 1.3f); }
void shopRoomLight(int w, const C3State* s, float x, float y, float z, float shade, float out[3]) {
    float p[3] = { x, y, z }, l[3];
    lightW = w < 0 || w > 4 ? 0 : w; lightS = s;
    roomLight(p, NULL, false, l);
    for (int i = 0; i < 3; i++) out[i] = l[i] * shade;
    soften(out, 1.25f);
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
    pane(side, u0, u1, y0, y1, out, 0.10f + 0.8f * g[0] * day, 0.12f + 0.82f * g[1] * day, 0.2f + 0.8f * g[2] * day);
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
static void steam(float x, float y, float z, float rise, float size, unsigned seed) {
    for (int i = 0; i < 3; i++) {
        float t = fmodf(FR * 0.008f + i * 0.33f + hf(seed), 1.0f);
        puff(x + sinf(t * 6 + i + seed) * 0.05f, y + t * rise, z, size * (t < 0.7f ? 0.5f + t : (1 - t) * 4), 0.85f);
    }
}
// The writing: signs painted by boards3d.c. They hang in the room's layer too, but light themselves a little.
static void signOn(int area, int side, float u0, float u1, float y0, float y1, float out) {
    float bu0, bv0, bu1, bv1, p[4][3], c[4][3];
    if (!skNext()) return;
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
static float WD;                                         // how far the walls stand in (Frost's logs)
static void shelves(Stuff board, Stuff post, Stuff back, int bracket) {
    WALL(SK_BACK, -3.6f, 3.6f, 0.95f, 2.82f, 0.025f + WD, back, 0.8f);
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
// The rack for the tools on the east wall (places3d.c hangs them on it)
static void rack(Stuff frame, Stuff board, int peg) {
    WALL(SK_EAST, 296.0f, 300.0f, 1.3f, 2.85f, 0.115f, board, 0.8f);
    BEAM(X1 - 0.16f, 1.2f, 295.9f, X1, 1.3f, 300.1f, frame, 0.7f); BEAM(X1 - 0.16f, 2.85f, 295.9f, X1, 2.95f, 300.1f, frame, 0.7f);
    BEAM(X1 - 0.16f, 1.3f, 295.9f, X1, 2.85f, 296.0f, frame, 0.7f); BEAM(X1 - 0.16f, 1.3f, 300.0f, X1, 2.85f, 300.1f, frame, 0.7f);
    BEAM(X1 - 0.13f, 1.62f, 296.0f, X1, 1.68f, 300.0f, frame, 0.7f); BEAM(X1 - 0.13f, 2.5f, 296.0f, X1, 2.56f, 300.0f, frame, 0.7f);     // rails
    for (int k = 0; k < 4; k++) {
        int m = k & 1, t = k >> 1; skBegin(6, 6, 2); int c = skTint(peg, SK_BRASS); skBox(0, 0, 0, 6, 6, 1, c); skBox(2, 2, 0, 4, 4, 2, c);
        skPut(X1 - 0.17f, t ? 2.8f : 1.17f, m ? 300.05f : 295.95f, -P2, 1);
    }
    BEAM(X1 - 0.1f, 2.95f, 297.28f, X1, 3.3f, 298.72f, frame, 0.7f);                              // the board under its sign
}
// The way out: a paneled door in a frame, strap hinges, a knob, the EXIT sign
static void doorway(Stuff frame, Stuff leaf, int metal, int knob) {
    BEAM(-0.86f, 0, Z1 - 0.17f, -0.7f, 2.4f, Z1, frame, 0.6f); BEAM(0.7f, 0, Z1 - 0.17f, 0.86f, 2.4f, Z1, frame, 0.6f);
    BEAM(-0.95f, 2.4f, Z1 - 0.2f, 0.95f, 2.56f, Z1, frame, 0.6f);
    WALL(SK_FRONT, -0.7f, 0.7f, 0, 2.4f, 0.09f, leaf, 0.7f);          // (in front of the moldings, which run on behind it)
    for (int s = -1; s <= 1; s += 2) for (int k = 0; k < 2; k++) {                                // raised panels
        float y0 = k ? 1.32f : 0.22f, y1 = k ? 2.2f : 1.12f, xm = s * 0.33f;
        BEAM(xm - 0.24f, y0, Z1 - 0.115f, xm + 0.24f, y1, Z1, frame, 0.5f);
        BEAM(xm - 0.18f, y0 + 0.07f, Z1 - 0.13f, xm + 0.18f, y1 - 0.07f, Z1, leaf, 0.5f);
    }
    skBegin(22, 4, 2); int c = skTint(metal, SK_IRON); skBox(0, 1, 0, 16, 3, 1, c); skBox(16, 0, 0, 19, 4, 1, c); skBox(19, 1, 0, 22, 3, 1, c);
    skBox(2, 1, 1, 4, 3, 2, c); skBox(9, 1, 1, 11, 3, 2, c);
    skPut(0.36f, 0.32f, Z1 - 0.145f, PI_, 1); skPut(0.36f, 2.0f, Z1 - 0.145f, PI_, 1);
    skBegin(6, 9, 4); c = skTint(knob, SK_BRASS); skBox(1, 0, 0, 5, 9, 1, c); skBall(3, 5, 2.5f, 1.8f, 1.8f, 1.6f, c);
    skPut(-0.55f, 0.98f, Z1 - 0.17f, PI_, 1);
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
            for (int x = 0; x < (int)w; x++) skBox(s ? 10 - x : x, y, 0, s ? 11 - x : x + 1, y + 1, 1 + (x % 3 != 2) + (y > h - 3),
                y < 2 || (y >= h * 35 / 100 && y < h * 35 / 100 + 2) ? t : c);
        }
        float u = s ? u1 - 0.1f : u0 + 0.1f;
        if (side == SK_WEST) skPut(X0 + 0.14f, y0, u0 + u1 - u, P2, 1); else skPut(u0 + u1 - u, y0, Z1 - 0.14f, PI_, 1);
    }
    Stuff rod = { SK_BRASS, 0xb08030, 0xe0b050 };
    if (side == SK_WEST) BEAM(X0 + 0.12f, y0 + h * SK_V, u0 - 0.16f, X0 + 0.17f, y0 + h * SK_V + 0.05f, u1 + 0.16f, rod, 0.6f);
    else BEAM(u0 - 0.16f, y0 + h * SK_V, Z1 - 0.17f, u1 + 0.16f, y0 + h * SK_V + 0.05f, Z1 - 0.12f, rod, 0.6f);
}
static void picture(int pic, int side, float u, float y, float w, float h, Stuff f) {              // framed
    skWallPic(pic, side, u, y, w, h, 0.05f + WD);
    float t = 0.05f, d = 0.08f + WD;
#define BAR(a0, a1, b0, b1) do { if (side == SK_WEST) BEAM(X0, b0, a0, X0 + d, b1, a1, f, 0.5f); else if (side == SK_EAST) BEAM(X1 - d, b0, a0, X1, b1, a1, f, 0.5f); \
        else if (side == SK_FRONT) BEAM(a0, b0, Z1 - d, a1, b1, Z1, f, 0.5f); else BEAM(a0, b0, Z0, a1, b1, Z0 + d, f, 0.5f); } while (0)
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
    for (int y = 0; y < n; y++) {
        int k = y % 4; if (k == 3) skBox(1, y, 1, 2, y + 1, 2, c); else if (y / 4 & 1) skBox(0, y, 1, 3, y + 1, 2, c); else skBox(1, y, 0, 2, y + 1, 3, c);
        if (k == 1) skBox(1, y, 1, 2, y + 1, 2, 0);
    }
    skPut(x, y1 - n * SK_V, z, 0, 1);
}

// ===================================================================
//  Goods
// ===================================================================
enum { BT_ROUND, BT_TALL, BT_SQUARE, BT_FLASK };
static void bottle(float x, float y, float z, int kind, int liquid, int seed) {
    skBegin(9, 15, 9);
    int g = skInk(0xa8c4c8, 0xe0f2f4, SK_GLASS), l = skInk(liquid, liquid, SK_GLASS | SK_GLOWS), k = skTint(0xa87846, SK_WOOD), p = skInk(0xf0e4c4, 0xf0e4c4, SK_FLAT);
    if (kind == BT_ROUND)       {
        skBall(4.5f, 4, 4.5f, 4, 4, 4, l); skTubeY(4.5f, 4.5f, 3.2f, 1.6f, 6, 9, g); skTubeY(4.5f, 4.5f, 1.6f, 1.6f, 9, 11, g);
        skTubeY(4.5f, 4.5f, 1.2f, 1.2f, 11, 13, k);
    }
    else if (kind == BT_TALL)   { skTubeY(4.5f, 4.5f, 2.7f, 2.7f, 0, 7, l); skTubeY(4.5f, 4.5f, 2.7f, 1.6f, 7, 10, g); skTubeY(4.5f, 4.5f, 1.2f, 1.2f, 10, 12,
        g); skTubeY(4.5f, 4.5f, 1.2f, 1.2f, 12, 14, k); skBox(3, 2, 7, 6, 5, 8, p); }
    else if (kind == BT_SQUARE) { skBox(1, 0, 1, 8, 6, 8, l); skBox(1, 6, 1, 8, 8, 8, g); skBox(3, 8, 3, 6, 10, 6, g); skBox(3, 10, 3, 6, 12, 6, k); skBox(2, 2, 8, 7, 5,
        9, p); }
    else                        { skTubeY(4.5f, 4.5f, 4, 1.8f, 0, 6, l); skTubeY(4.5f, 4.5f, 1.8f, 1.2f, 6, 10, g); skTubeY(4.5f, 4.5f, 2, 2, 10, 11, g); }
    skPut(x, y, z, hf(seed) * 0.8f - 0.4f, 1);
}
static void jar(float x, float y, float z, int fill, int tile, int lid, int seed) {               // preserves under a tied cloth
    skBegin(9, 13, 9);
    int f = skTint(fill, tile), g = skInk(0xb8d0d4, 0xe4f4f6, SK_GLASS), c = skTint(lid, SK_CHECK), p = skInk(0xf4ead0, 0xf4ead0, SK_FLAT);
    skTubeY(4.5f, 4.5f, 3.8f, 3.8f, 0, 7, f); skTubeY(4.5f, 4.5f, 3.8f, 3.8f, 7, 9, g); skTubeY(4.5f, 4.5f, 4.2f, 4.2f, 9, 11, c);
    skTubeY(4.5f, 4.5f, 2.6f, 2.6f, 11, 12, c);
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
        for (int e = 0; e < 2; e++) for (int g = 0; g < 2; g++) {
            int zz = e ? d - 1 : 0, yy = g ? h - 2 : 0; skBox(x0 ? w - 2 : 0, yy, zz, x0 ? w : 2, yy + 2, zz + 1, i);
        }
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
    for (int k = 0; k < 4; k++) {
        int d = k * k * 4 / 14; skBox(8 - k * 2, 27 - d, 0, 10 - k * 2, 30 - d - k / 2, 2, k > 2 ? e : m);
        skBox(12 + k * 2, 27 - d, 0, 14 + k * 2, 30 - d - k / 2, 2, k > 2 ? e : m);
    }
    skTilt(lean, roll); skPut(x, y, z, yaw, 0.95f);
}
static void books(float x, float y, float z, float yaw, int n, int seed) {                        // a pile lying flat
    static const int C[6] = { 0xa8323a, 0x2f5f9e, 0x3f8a52, 0xc08a30, 0x6f4aa0, 0x8a5a34 };
    skBegin(14, n * 3, 11);
    int p = skInk(0xe8dcbc, 0xf4ead0, SK_FLAT);
    for (int i = 0; i < n; i++) {
        int c = skTint(C[hsh(seed + i) % 6], SK_LEATHER), in = hsh(seed + i * 5) % 3; skBox(in, i * 3, 0, 14 - in / 2, i * 3 + 3, 11 - in, c);
        skBox(in + 1, i * 3 + 1, 1, 14 - in / 2, i * 3 + 2, 11 - in, p);
    }
    skPut(x, y, z, yaw, 0.95f);
}
static void openBook(float x, float y, float z, float yaw, int cover) {
    skBegin(24, 3, 16);
    int c = skTint(cover, SK_LEATHER), p = skInk(0xf0e4c4, 0xfaf0d6, SK_PAPER), r = skInk(0xc83a3a, 0xc83a3a, SK_FLAT);
    skBox(0, 0, 0, 24, 1, 16, c); skBox(1, 1, 1, 11, 2, 15, p); skBox(13, 1, 1, 23, 2, 15, p); skBox(9, 1, 1, 15, 3, 15, p); skBox(12, 1, 1, 12, 3, 15, c);
    skBox(14, 2, 15, 15, 3, 16, r);
    skPut(x, y, z, yaw, 0.95f);
}
static void quill(float x, float y, float z, int ink, int feather) {
    skBegin(8, 16, 7); int g = skTint(ink, SK_GLASS), b = skTint(0x2a2438, SK_FLAT), f = skTint(feather, SK_FUR);
    skTubeY(3, 3, 2.8f, 2.8f, 0, 3, g); skTubeY(3, 3, 1.5f, 1.5f, 3, 5, b); skLine(3, 4, 3, 6, 15, 4, 0.5f, f); skLine(4, 8, 3, 7, 15, 4, 0.5f, f);
    skLine(5, 9, 4, 7, 13, 5, 0.5f, f);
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
    for (int i = 0; i < 6; i++) {
        float a = i * 1.05f + seed; int fx = (int)(6.5f + cosf(a) * 4.4f), fz = (int)(6.5f + sinf(a) * 4.4f), fy = 10 + (i % 3) * 2;
        if (flower) { skBox(fx - 1, fy, fz - 1, fx + 1, fy + 2, fz + 1, i == 3 ? c : f); }
    }
    skPut(x, y, z, hf(seed) * 3, 0.95f);
}
static void helmet(float x, float y, float z, float yaw, int rgb, bool lamp) {
    skBegin(15, 10, 17);
    int c = skTint(rgb, SK_CAP), b = skTint(rgb, SK_FLAT), l = skInk(0xfff4b8, 0xfffce0, SK_FLAT | SK_GLOWS);
    skBox(1, 2, 2, 14, 5, 14, c); skBox(2, 5, 3, 13, 7, 13, c); skBox(4, 7, 5, 11, 8, 11, c); skBox(2, 2, 1, 13, 5, 15, c); skBox(0, 0, 1, 15, 2, 15, b);
    skBox(4, 0, 14, 11, 1, 17, b); skBox(7, 3, 1, 8, 9, 15, b);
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
static void lampGlow(float x, float y, float z, float r, float g, float b) {
    float k = 0.94f + 0.06f * sinf(FR * 0.06f + x * 3); glow(x, y, z, 0.95f, r * k, g * k, b * k);
}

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
    int ore = skTint(0x7a7064, SK_COBBLE), g1 = skInk(0x2f8fe0, 0x9fe4ff, SK_CRYSTAL | SK_GLOWS), g2 = skInk(0xc02858, 0xff90a8, SK_CRYSTAL | SK_GLOWS),
        g3 = skInk(0x2fa050, 0xa8ffb0, SK_CRYSTAL | SK_GLOWS), g4 = skInk(0xd89a20, 0xffe890, SK_ORE);
    for (int y = 6; y < 21; y++) { int in = (20 - y) / 4; skBox(1 + in, y, 1 + in / 2, 41 - in, y + 1, 25 - in / 2, wd); }
    skBox(5, 6, 3, 37, 8, 23, c);
    skBox(0, 20, 0, 42, 23, 26, r); skBox(2, 21, 2, 40, 23, 24, 0);                                // the rim
    for (int k = 0; k < 4; k++) {
        int x = 5 + k * 10;
        for (int y = 7; y < 21; y++) {
            int in = (20 - y) / 8; skBox(x, y, 24 - in, x + 2, y + 1, 26 - in, c); if (y == 9 || y == 17) skBox(x, y, 25 - in, x + 2, y + 1, 26 - in, hub);
        }
    }
    for (int k = 0; k < 2; k++) for (int s = 0; s < 2; s++) {
        float x = 10.5f + k * 21; int z = s ? 22 : 2; skTubeZ(x, 4.5f, 4.5f, 4.5f, z, z + 2, w); skTubeZ(x, 4.5f, 2.8f, 2.8f, z + (s ? 1 : 0), z + (s ? 2 : 1), c);
        skTubeZ(x, 4.5f, 1.4f, 1.4f, s ? 22 : 1, s ? 25 : 4, hub);
    }
    skBox(3, 21, 3, 39, 23, 23, ore); skBox(6, 23, 5, 36, 25, 21, ore); skBox(11, 25, 8, 30, 27, 18, ore);
    skLine(12, 22, 14, 10, 29, 15, 1.7f, g1); skLine(15, 23, 11, 17, 28, 10, 1.3f, g1); skLine(27, 23, 15, 30, 29, 17, 1.8f, g2);
    skLine(31, 22, 11, 34, 26, 10, 1.3f, g2);
    skLine(21, 24, 16, 21, 30, 18, 1.6f, g3); skLine(23, 25, 9, 24, 29, 8, 1.2f, g3); skBall(14, 24, 18, 2.2f, 1.8f, 2, g4); skBall(34, 23, 17, 2, 1.8f, 2, g4);
    skPut(X0 + 0.57f, 0.16f, 298.5f, P2, 1);
}
static void cashRegister(float x, float y, float z) {
    skBegin(22, 24, 17);
    int b = skTint(0xd8a040, SK_BRASS), f = skTint(0xc08830, SK_FILIGREE), w = skTint(0x6a3c22, SK_WOOD), k = skInk(0xf0ead8, 0xfffaf0, SK_FLAT),
        d = skTint(0x2e2a34, SK_FLAT), g = skInk(0xd8f0e0, 0xf0fff4, SK_GLASS | SK_GLOWS), r = skInk(0xc83030, 0xc83030, SK_FLAT);
    skBox(0, 0, 0, 22, 6, 17, w); skBox(1, 1, 16, 21, 5, 17, f); skBox(9, 2, 16, 13, 4, 17, k);
    for (int y1 = 6; y1 < 18; y1++) { int zf = 16 - (y1 - 6); if (y1 > 13) zf = 9; skBox(1, y1, 1, 21, y1 + 1, zf, b); }
    for (int row = 0; row < 3; row++) for (int c = 0; c < 6; c++) {
        int yy = 8 + row * 2, zz = 16 - (yy - 6); skBox(3 + c * 3, yy, zz - 1, 5 + c * 3, yy + 1, zz + 1, row == 2 && c == 5 ? r : k);
    }
    skBox(3, 17, 3, 19, 23, 7, f); skBox(4, 18, 6, 18, 22, 7, g); skBox(0, 16, 1, 22, 18, 9, b);
    for (int n = 0; n < 3; n++) skBox(6 + n * 4, 19, 6, 8 + n * 4, 21, 7, d);
    skLine(21, 10, 8, 21, 15, 12, 0.5f, b); skBox(20, 15, 11, 22, 17, 13, w);
    skPut(x, y, z, 0, 0.95f);
}
static void scales(float x, float y, float z, int metal, int load, int tile) {
    skBegin(28, 20, 10);
    int b = skTint(metal, SK_BRASS), w = skTint(0x6a3c22, SK_WOOD), o = skInk(load, load, tile);
    skBox(7, 0, 1, 21, 2, 9, w); skTubeY(14, 5, 1.2f, 1.2f, 2, 17, b); skBall(14, 17.5f, 5, 1.8f, 1.8f, 1.8f, b); skLine(4, 14, 5, 24, 17, 5, 0.5f, b);
    skLine(4, 13, 5, 24, 16, 5, 0.5f, b);
    for (int s = 0; s < 2; s++) {
        int cx = s ? 23 : 5, y0 = s ? 7 : 4; skTubeY(cx, 5, 2.4f, 4.4f, y0, y0 + 2, b); skLine(cx - 4, y0 + 2, 5, cx, y0 + 9, 5, 0.5f, b);
        skLine(cx + 3, y0 + 2, 5, cx, y0 + 9, 5, 0.5f, b); if (!s) skBall(5, 7, 5, 3, 2, 3, o); else skBox(21, 9, 3, 25, 12, 7, b);
    }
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
    int w = skTint(wood, SK_PLANK), m = skTint(metal, SK_BRASS), g = skInk(0xffffff, 0xffffff, SK_COINS), r = skInk(0xd02a50, 0xff88a0, SK_CRYSTAL | SK_GLOWS),
        b = skInk(0x2878e0, 0x90dcff, SK_CRYSTAL | SK_GLOWS), in = skTint(0x8a2a34, SK_CLOTH);
    skBox(0, 0, 2, 26, 11, 18, w); skBox(2, 2, 4, 24, 11, 16, 0); skBox(2, 2, 4, 24, 3, 16, in);
    skBox(2, 3, 4, 24, 10, 16, g); skBox(4, 10, 6, 22, 12, 15, g); skBox(8, 12, 8, 19, 13, 13, g);
    for (int k = 0; k < 3; k++) { int xx = k * 12; skBox(xx, 0, 17, xx + 2, 11, 18, m); skBox(xx, 0, 1, xx + 2, 11, 3, m); }
    skBox(0, 9, 17, 26, 11, 18, m); skBox(11, 6, 17, 15, 11, 18, m); skBox(12, 7, 17, 14, 9, 18, 0);
    skBox(0, 11, 0, 26, 23, 5, w); skBox(2, 12, 2, 24, 21, 5, 0); skBox(2, 12, 1, 24, 21, 2, in);     // the lid, thrown back
 for (int k = 0; k < 3; k++) skBox(k * 12, 11, 0, k * 12 + 2, 23, 2, m);
 skBox(0, 21, 0, 26, 23, 5, m);
    skLine(8, 13, 12, 9, 15, 13, 1.2f, r); skLine(17, 13, 10, 18, 16, 11, 1.2f, b); skBox(13, 13, 13, 15, 15, 15, r);
    skPut(x, y, z, yaw, sc);
}
static void candyJar(float x, float y, float z, int lo, int hi) {
    skBegin(12, 17, 12);
    int g = skInk(0xc8e4e8, 0xf0fcff, SK_GLASS), l = skTint(0xc89038, SK_BRASS), a = skInk(lo, lo, SK_CHECK), b = skInk(hi, hi, SK_CHECK);
    skTubeY(6, 6, 5.1f, 5.1f, 0, 1, g); skTubeY(6, 6, 5.1f, 5.1f, 1, 5, a); skTubeY(6, 6, 5.1f, 5.1f, 5, 10, b); skTubeY(6, 6, 4.4f, 4.4f, 10, 12, g);
    skTubeY(6, 6, 5.1f, 5.1f, 12, 14, l); skBall(6, 15, 6, 1.6f, 1.6f, 1.6f, l);
    skPut(x, y, z, 0, 1);
}
static void boots(float x, float y, float z, float yaw, int rgb, int cuff) {
    skBegin(16, 13, 13);
    int c = skTint(rgb, SK_LEATHER), s = skTint(0x2e2420, SK_FLAT), f = skTint(cuff, SK_FUR), l = skInk(0xe8d8b0, 0xe8d8b0, SK_FLAT);
    for (int k = 0; k < 2; k++) {
        int o = k * 9; skBox(o, 0, 0, o + 7, 1, 12, s); skBox(o, 1, 0, o + 7, 5, 12, c); skBox(o, 5, 10, o + 7, 6, 12, 0); skBox(o, 5, 0, o + 7, 11, 7, c);
        skBox(o, 5, 7, o + 7, 6, 10, c); skBox(o, 10, 0, o + 7, 13, 7, f); skBox(o + 2, 11, 2, o + 5, 13, 6, 0);
        for (int y1 = 5; y1 < 10; y1 += 2) skBox(o + 2, y1, 6, o + 5, y1 + 1, 8, l);
    }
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
    for (int k = 0; k < 3; k++) {
        int cx = k == 2 ? 9 : 4 + k * 10, yy = k == 2 ? 8 : 0; skTubeY(cx, 4, 3.9f, 3.9f, yy, yy + 7, t); skTubeY(cx, 4, 3.6f, 3.6f, yy + 7, yy + 8, l);
    }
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
        skBox(8, 4, 4, 10, 27, 6, d); for (int k = 0; k < 4; k++) skBox(10, 8 + k * 5, 5, 11, 9 + k * 5, 6, b);
        skBox(1, 7, 1, 4, 25, 6, c); skBox(14, 7, 1, 17, 25, 6, c); skBox(4, 9, 4, 8, 12, 6, d); skBox(11, 9, 4, 15, 12, 6, d); skBox(4, 26, 1, 14, 30, 6, d);
        skBox(6, 28, 1, 12, 30, 6, 0);
    } else if (kind == 1) {                                                                         // a lantern
        int g = skInk(0xffd070, 0xfff0b0, SK_GLASS | SK_GLOWS); skLine(9, 22, 4, 9, 30, 4, 0.5f, b); skTubeY(9, 4.5f, 4, 2, 20, 23, b);
        skTubeY(9, 4.5f, 3.2f, 3.2f, 13, 20, g); skTubeY(9, 4.5f, 4.2f, 4.2f, 11, 13, b);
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
    bell(-1.0f, CT, CZ + 0.2f, 0xe8b848); scales(1.62f, CT, CZ - 0.05f, 0xd8a040, 0xe8b830, SK_COINS); openBook(2.42f, CT, CZ + 0.05f, -0.15f, 0x7a2a30);
    quill(2.86f, CT, CZ - 0.16f, 0x2a4a90, 0xf0ece0);
    // hanging off the counter's front: sacks of feed, a coil, a basket
    sack(-2.55f, 0, 296.86f, 0.3f, 0.95f, 0xc8a878, 0xe0b858, SK_GRIT); sack(2.62f, 0, 296.84f, -0.4f, 0.95f, 0xbca070, 0x8a5a34, SK_GRIT);

    // the shelves behind Barnaby
    for (int k = 0; k < 2; k++) {
        helmet(-3.2f + k * 0.62f, SH[0], SZ, 0.2f, k ? 0xd84038 : 0xe8b030, true); helmet(3.2f - k * 0.62f, SH[0], SZ, -0.2f, k ? 0x4a9a50 : 0x3878c0, true);
    }
    books(-1.92f, SH[0], SZ, 0.1f, 4, 3); tins(-1.35f, SH[0], SZ, 4); tins(1.4f, SH[0], SZ, 9); scrolls(1.98f, SH[0], SZ, 0xb08850);
    potPlant(-0.85f, SH[0], SZ, 0xb8603a, 0x4a9a48, 0xf06a90, 2); potPlant(0.88f, SH[0], SZ, 0xb8603a, 0x4a9a48, 0xffc848, 5);
    static const int LQ[8] = { 0xe04058, 0x3f9ae8, 0x58c860, 0xf0a030, 0xa868e0, 0x40c8c0, 0xf0d040, 0xe070a8 };
    for (int k = 0; k < 7; k++) bottle(-3.3f + k * 0.34f, SH[1], SZ + (k & 1 ? 0.04f : -0.04f), k % 4, LQ[k], k);
    openChest(3.0f, SH[1], SZ - 0.02f, 0, 0.72f, 0x7a4826, 0xd8a840); sack(2.36f, SH[1], SZ, 0.2f, 0.68f, 0xc09a60, 0xffffff, SK_COINS);
    sack(1.86f, SH[1], SZ, -0.2f, 0.62f, 0xa87848, 0, 0);
    for (int k = 0; k < 3; k++) jar(0.85f + k * 0.34f, SH[1], SZ, k == 1 ? 0x9fd850 : k ? 0xf09030 : 0xc83048, k == 1 ? SK_LEAF : SK_GRIT, k & 1 ? 0xc83a40 : 0x3a6ab0,
        k);
    for (int k = 0; k < 3; k++) jar(-0.9f + k * 0.33f, SH[1], SZ, k == 1 ? 0xe8c060 : k ? 0x8a4a28 : 0x7a3a90, SK_GRIT, k & 1 ? 0x3a8a50 : 0xc83a40, k + 4);
    bookRow(-3.05f, SH[2] - 0.0f, SZ - 0.04f, 0, 27, 11, SK_BOOKS); bookRow(-2.3f, SH[2], SZ - 0.04f, 0, 12, 10, SK_BOOKS2); coil(-1.75f, SH[2], SZ, 0.68f, 0xc09a5c);
    tins(3.15f, SH[2], SZ, 21); coil(2.5f, SH[2], SZ, 0.68f, 0xa87a48); bookRow(1.75f, SH[2], SZ - 0.04f, 0, 24, 11, SK_BOOKS2);
    for (int k = 0; k < 4; k++) jar(-1.05f + k * 0.68f, SH[2], SZ, LQ[k * 2 + 1], SK_GRIT, k & 1 ? 0xc83a40 : 0x3a6ab0, k + 11);

    // west: tools in barrels, Barnaby's mine cart under the window, deliveries by the door
    barrel(-4.56f, 0, 296.05f, 1, 0x8a5c34, 0x5a5e68, 0x5a4030, SK_GRIT); barrel(-4.56f, 0, 295.18f, 1, 0x7a4e2c, 0x9a6a30, 0x5a4030, SK_GRIT);
    static const int HD[6] = { 0x9aa0ac, 0xc87a40, 0xd8b040, 0x70a8d8, 0xb84848, 0x9aa0ac };
    for (int k = 0; k < 6; k++) pick(-4.56f + 0.16f * cosf(k * 2.1f), 0.62f, (k < 3 ? 296.05f : 295.18f) + 0.17f * sinf(k * 2.1f), P2 + (k * 1.1f - 0.9f) * 0.5f,
        0.05f + 0.05f * (k % 3), (k % 3 - 1) * 0.16f, HD[k], k & 1 ? 0xa87440 : 0x8a5a32);
    openChest(-4.55f, 0, 294.45f, 0.5f, 0.95f, 0x6a4020, 0xc89038);
    mineCart();
    window(SK_WEST, 297.85f, 299.15f, 1.6f, 2.75f, OAKL); curtains(SK_WEST, 297.75f, 299.25f, 1.55f, 2.84f, 0xc03a3a, 0xf0d890);
    for (int k = 0; k < 3; k++) potPlant(X0 + 0.16f, 1.6f, 298.1f + k * 0.4f, 0xa85a34, 0x4a9a48, k == 1 ? 0xffffff : k ? 0xf0c040 : 0xe86090, k);
    crate(-4.5f, 0, 301.42f, P2 + 0.05f, 26, 22, 24, 0xa87a48, 0xb83028); crate(-4.55f, 22 * SK_V, 301.52f, P2 - 0.12f, 20, 17, 18, 0x96683a, 0x3060a0);
    sack(-4.52f, 0, 300.72f, P2, 0.95f, 0xc8a878, 0xb8c878, SK_GRIT); coil(-4.56f, 39 * SK_V, 301.5f, 0.75f, 0xc09a5c);
    picture(SKD_PIC1, SK_WEST, 300.65f, 2.15f, 0.85f, 0.85f, OAKD); picture(SKD_PIC3, SK_WEST, 296.0f, 2.2f, 0.9f, 0.9f, OAKD);

    // east: the hutch, a bench of drawers with boots under the tool rack, checkers by the door
    BEAM(4.06f, 0, Z0, 4.14f, 2.62f, 295.3f, OAK, 0.8f); BEAM(4.0f, 2.62f, Z0, X1, 2.76f, 295.36f, OAKD, 0.8f);
    BEAM(4.14f, 0, 295.2f, X1, 0.86f, 295.28f, ((Stuff){ SK_DRAWER, 0x7a4c2a, 0xa06a3c }), 0.8f);
    for (int k = 0; k < 4; k++) { float y = k == 0 ? 0.86f : 0.86f + k * 0.44f; BEAM(4.1f, y, Z0, X1, y + 0.05f, 295.3f, OAKL, 0.8f); }
    BEAM(4.92f, 0.86f, 295.22f, X1, 2.62f, 295.3f, OAK, 0.8f);
    bookRow(4.55f, 0.91f, 295.1f, 0, 27, 11, SK_BOOKS); openBook(4.5f, 1.35f, 295.05f, 0.1f, 0x2f5f9e); books(4.75f, 1.35f, 294.6f, 0, 3, 7);
    helmet(4.45f, 1.79f, 295.0f, 0.1f, 0xe8b030, true); bottle(4.78f, 1.79f, 295.12f, BT_ROUND, 0x58c860, 3); bookRow(4.5f, 2.23f, 295.1f, 0, 24, 10, SK_BOOKS2);
    potPlant(4.5f, 2.76f, 294.9f, 0x4a78b0, 0x4a9a48, 0, 3);
    BEAM(X1 - 0.33f, 0.06f, 295.95f, X1, 0.5f, 300.05f, ((Stuff){ SK_DRAWER, 0x7a4c2a, 0xa06a3c }), 0.55f); BEAM(X1 - 0.36f, 0.5f, 295.9f, X1, 0.56f, 300.1f, OAKL, 0.8f);
    static const int BC[4] = { 0x8a5230, 0x5a3a26, 0xb8783a, 0x6a2c28 };
    for (int k = 0; k < 4; k++) boots(X1 - 0.19f, 0.56f, 296.35f + k * 0.62f, -P2 + 0.1f * (k - 1), BC[k], k & 1 ? 0xe8dcc0 : 0xc8a070);
    openChest(X1 - 0.22f, 0.56f, 299.0f, -P2, 0.62f, 0x7a4826, 0xd8a840); coil(X1 - 0.2f, 0.56f, 299.72f, 0.62f, 0xc09a5c);
    rack(OAK, ((Stuff){ SK_PLANK, 0x5a3a24, 0x7c5232 }), 0xe0b050);
    tableTop(); stool(3.72f, 301.6f, 0x9a6a3c, 0xa83a34, 0.4f);
    picture(SKD_PIC2, SK_EAST, 301.1f, 2.1f, 0.85f, 0.85f, OAKD);

    // round the door: Barnaby's map, coats, a banner
    picture(SKD_PIC4, SK_FRONT, 2.9f, 2.1f, 1.15f, 1.15f, OAKL);
    BEAM(-2.95f, 2.0f, Z1 - 0.05f, -1.35f, 2.14f, Z1, OAK, 0.6f);
    coatHook(-2.6f, 0.86f, 0, 0x3a5a8a); coatHook(-2.1f, 1.02f, 2, 0xc83a3a); coatHook(-1.65f, 0.98f, 1, 0);
    skWallPic(SKD_BANNER, SK_FRONT, 1.6f, 1.95f, 0.7f, 1.4f, 0.04f); BEAM(1.2f, 2.65f, Z1 - 0.1f, 2.0f, 2.7f, Z1 - 0.03f, OAKD, 0.5f);
    backpack(1.55f, 0, 301.72f, PI_ + 0.15f, 0x4a7a4a, 0xc83a3a); backpack(2.25f, 0, 301.7f, PI_ - 0.2f, 0xa8642e, 0x3a6ab0);
    barrel(3.05f, 0, 301.55f, 0.9f, 0x8a5c34, 0x5a5e68, 0xd83a34, SK_CAP);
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
//  1  CRIMSON: the Ember Forge. Basalt, brick and iron, lit by the coals
// ===================================================================
static const Stuff BASALT = { SK_BLOCK, 0x48383e, 0x6a5259 }, IRON = { SK_IRON, 0x54464e, 0x8a7a84 }, DIRON = { SK_IRON, 0x32282e, 0x54464e },
    CBRICK = { SK_BRICK, 0x6e2a20, 0xa04430 }, CWOOD = { SK_WOOD, 0x4a2a20, 0x6e4030 }, CPLANK = { SK_PLANK, 0x54302a, 0x7c4a3a };

static void anvil(float x, float y, float z, float yaw, float sc) {
    skBegin(27, 14, 10); int m = skTint(0x7a6c76, SK_IRON), t = skInk(0xb8aab4, 0xd2c4ce, SK_IRON), d = skTint(0x4e424a, SK_IRON);
    skBox(6, 0, 0, 21, 3, 10, d); skBox(8, 3, 1, 19, 5, 9, m); skBox(10, 5, 2, 17, 8, 8, m); skBox(6, 8, 1, 22, 10, 9, m); skBox(7, 10, 0, 22, 14, 10, t);
    skBox(3, 11, 2, 7, 14, 8, t); skBox(0, 12, 3, 3, 14, 7, t); skBox(22, 11, 1, 26, 14, 9, t); skBox(23, 13, 4, 25, 14, 6, 0);
    skPut(x, y, z, yaw, sc);
}
static void hammer(float x, float y, float z, float yaw, bool standing) {                          // lying down, or head up against something
    skBegin(standing ? 11 : 20, standing ? 20 : 5, 5); int w = skTint(0x8a5a34, SK_WOOD), m = skTint(0x8c909c, SK_IRON), b = skTint(0xc08a38, SK_BRASS);
    if (standing) { skBox(4, 0, 1, 6, 16, 3, w); skBox(0, 14, 0, 11, 19, 5, m); skBox(4, 13, 0, 7, 20, 5, b); }
    else { skBox(0, 1, 1, 16, 3, 3, w); skBox(14, 0, 0, 19, 5, 5, m); skBox(16, 0, 0, 17, 5, 5, b); }
    skPut(x, y, z, yaw, 1);
}
static void ingots(float x, float y, float z, float yaw, int n, int rgb) {                         // a cross-laid stack
    skBegin(15, n * 4, 15); int c = skTint(rgb, SK_FLAT), h = skInk(rgb, rgb, SK_BRASS);
    for (int l = 0; l < n; l++) for (int k = 0; k < 3; k++) {
        int o = k * 5;
        if (l & 1) { skBox(o, l * 4, 0, o + 4, l * 4 + 2, 15, c); skBox(o + 1, l * 4 + 2, 1, o + 3, l * 4 + 4, 14, h); } else { skBox(0, l * 4, o, 15, l * 4 + 2, o + 4,
            c); skBox(1, l * 4 + 2, o + 1, 14, l * 4 + 4, o + 3, h); }
    }
    skPut(x, y, z, yaw, 0.8f);
}
static void bucket(float x, float y, float z, int metal, int fill, int tile, float sc) {
    skBegin(14, 18, 14); int m = skTint(metal, SK_IRON), r = skTint(metal, SK_BRASS), f = skInk(fill, fill, tile);
    skTubeY(7, 7, 4.8f, 4.8f, 0, 5, m); skTubeY(7, 7, 5.8f, 5.8f, 5, 11, m); skTubeY(7, 7, 6.6f, 6.6f, 9, 11, r); skBox(4, 10, 4, 10, 12, 10, f);
    skLine(1, 11, 7, 3, 16, 7, 0.5f, r); skLine(12, 11, 7, 10, 16, 7, 0.5f, r); skBox(3, 16, 7, 11, 17, 8, r);
    skPut(x, y, z, 0.4f, sc);
}
static void crucible(float x, float y, float z, int metal) {                                        // full of glowing melt
    skBegin(12, 12, 12); int c = skTint(0x8a5444, SK_GRIT), d = skTint(0x3a3038, SK_IRON), g = skInk(metal, metal, SK_COALS | SK_GLOWS);
    skBox(3, 0, 3, 9, 2, 9, d); skTubeY(6, 6, 4.4f, 4.4f, 2, 6, c); skTubeY(6, 6, 5.4f, 5.4f, 6, 10, c); skBox(3, 9, 3, 9, 11, 9, 0); skBox(3, 8, 3, 9, 9, 9, g);
    skBox(5, 9, 10, 7, 10, 12, c);
    skPut(x, y, z, 0.2f, 1);
}
static void horseshoe(float x, float y, float z, int side) {                                        // side: 0 on a z wall, 1 on an x wall
    skBegin(10, 11, 1); int m = skTint(0x9498a4, SK_IRON);
    skBox(0, 0, 0, 2, 7, 1, m); skBox(8, 0, 0, 10, 7, 1, m); skBox(1, 7, 0, 3, 9, 1, m); skBox(7, 7, 0, 9, 9, 1, m); skBox(2, 9, 0, 8, 11, 1, m);
    skPut(x, y, z, side ? P2 : 0, 1);
}
static void knightHelm(float x, float y, float z, float yaw, int metal, int plume) {
    skBegin(13, 21, 15); int m = skTint(metal, SK_IRON), b = skTint(0xd0963a, SK_BRASS), k = skInk(0x120c10, 0x120c10, SK_FLAT), p = skTint(plume, SK_FUR);
    skBox(1, 0, 1, 12, 10, 13, m); skBox(2, 10, 2, 11, 13, 12, m); skBox(0, 0, 0, 13, 2, 14, b); skBox(2, 6, 13, 11, 8, 14, k); skBox(6, 2, 13, 7, 13, 15, b);
    skBox(3, 3, 13, 5, 4, 14, k); skBox(8, 3, 13, 10, 4, 14, k); skBox(1, 8, 13, 12, 9, 14, b);
    skBox(5, 13, 1, 8, 17, 9, p); skBox(5, 15, 0, 8, 20, 5, p); skBox(5, 9, 0, 8, 15, 2, p);
    skPut(x, y, z, yaw, 0.9f);
}
static void suitOfArmor(float x, float y, float z, float yaw) {                                     // on a plinth, hands on a sword
    skBegin(28, 48, 20);
    int m = skTint(0x9e909c, SK_IRON), d = skTint(0x5e505a, SK_IRON), b = skTint(0xd89c3c, SK_BRASS), r = skTint(0xa82424, SK_CLOTH),
        k = skInk(0x140c10, 0x140c10, SK_FLAT), s = skInk(0xb8c0d0, 0xe0e8f4, SK_FLAT), st = skTint(0x5a4e52, SK_BLOCK);
    skBox(2, 0, 0, 26, 4, 20, st); skBox(3, 4, 1, 25, 6, 19, st);
    for (int e = 0; e < 2; e++) {
        int o = e ? 15 : 7; skBox(o, 6, 6, o + 6, 8, 14, d); skBox(o, 8, 6, o + 6, 14, 11, m); skBox(o, 14, 5, o + 6, 17, 12, b); skBox(o, 17, 6, o + 6, 23, 11, m);
    }
    skBox(6, 22, 5, 22, 25, 13, d); skBox(6, 25, 5, 22, 37, 13, m); skBox(8, 27, 13, 20, 36, 14, m); skBox(13, 26, 13, 15, 37, 15, b); skBox(7, 20, 4, 21, 23, 13, r);
    skBox(11, 14, 12, 17, 23, 13, r);
    for (int e = 0; e < 2; e++) {
        int o = e ? 21 : 1; skBox(o, 32, 5, o + 6, 38, 13, m); skBox(o, 33, 13, o + 6, 34, 14, b); skBox(o + (e ? 0 : 1), 25, 6, o + (e ? 5 : 6), 32, 12, d);
        skBox(e ? 17 : 5, 24, 12, e ? 23 : 11, 28, 16, m); skBox(e ? 15 : 10, 23, 15, e ? 18 : 13, 27, 18, b);
    }
    skBox(13, 6, 16, 15, 22, 17, s); skBox(9, 22, 16, 19, 24, 18, b); skBox(13, 24, 16, 15, 29, 18, r);
    skBox(9, 37, 5, 19, 46, 14, m); skBox(10, 46, 6, 18, 48, 13, m); skBox(10, 41, 14, 18, 43, 15, k); skBox(13, 38, 14, 15, 47, 15, b); skBox(9, 37, 4, 19, 39, 14, b);
    skBox(12, 44, 3, 16, 48, 6, r); skBox(12, 34, 2, 16, 46, 5, r);
    skPut(x, y, z, yaw, 1.15f);
}
static void grindstone(float x, float z, float yaw) {
    skBegin(24, 30, 18); int w = skTint(0x7a4a34, SK_WOOD), s = skTint(0xa09890, SK_GRIT), m = skTint(0x786a74, SK_IRON), l = skTint(0x5a7a9a, SK_GLASS);
    for (int e = 0; e < 2; e++) {
        int zz = e ? 14 : 2; skLine(3, 0, zz, 11, 16, zz, 1.1f, w); skLine(20, 0, zz, 12, 16, zz, 1.1f, w); skBox(5, 5, zz - 1, 19, 7, zz + 1, w);
    }
    skTubeZ(12, 18, 10.4f, 10.4f, 6, 11, s); skTubeZ(12, 18, 2, 2, 1, 17, m); skBox(12, 17, 16, 14, 25, 18, m); skBox(12, 24, 14, 14, 26, 18, w);
    skBox(5, 5, 4, 19, 8, 13, w); skBox(6, 7, 5, 18, 8, 12, l);
    skPut(x, 0, z, yaw, 1);
}
static void tongs(float x, float y, float z, float yaw) {
    skBegin(9, 26, 2); int m = skTint(0x786a74, SK_IRON); skLine(1, 0, 0, 5, 18, 0, 0.5f, m); skLine(7, 0, 0, 3, 18, 0, 0.5f, m); skBox(3, 16, 0, 6, 19, 2, m);
    skBox(1, 19, 0, 3, 24, 1, m); skBox(6, 19, 0, 8, 24, 1, m); skBox(3, 24, 0, 6, 26, 1, m); skPut(x, y, z, yaw, 1);
}
static void sword(float x, float y, float z, float yaw, float roll, int gem) {
    skBegin(11, 36, 2);
    int s = skInk(0xc0c8d8, 0x9098a8, SK_FLAT), e = skInk(0xf0f4ff, 0xc0c8d8, SK_FLAT), b = skTint(0xd89c3c, SK_BRASS), l = skTint(0x5a2a24, SK_LEATHER),
        g = skInk(gem, gem, SK_CRYSTAL | SK_GLOWS);
    skBox(4, 0, 0, 7, 24, 1, s); skBox(5, 0, 0, 6, 24, 2, e); skBox(1, 24, 0, 10, 26, 2, b); skBox(4, 26, 0, 7, 32, 2, l); skBox(3, 32, 0, 8, 35, 2, b);
    skBox(4, 33, 1, 7, 35, 2, g);
    skTilt(0, roll); skPutAt(x, y, z, yaw, 1, 5.5f, 18, 1);
}
static void brazier(float x, float y, float z) {                                                    // a fire basket on three chains
    skBegin(20, 12, 20); int d = skTint(0x564852, SK_IRON), c = skInk(0xffffff, 0xffffff, SK_COALS | SK_GLOWS);
    skTubeY(10, 10, 4, 4, 0, 2, d); skTubeY(10, 10, 7.4f, 7.4f, 2, 6, d); skTubeY(10, 10, 9.4f, 9.4f, 6, 9, d); skTubeY(10, 10, 7.4f, 7.4f, 8, 9, 0);
    skBox(5, 8, 5, 15, 10, 15, c);
    skPut(x, y, z, 0, 1);
    for (int k = 0; k < 3; k++) {
        float a = k * 2.094f;
        BEAM(x + cosf(a) * 0.27f - 0.012f, y + 0.3f, z + sinf(a) * 0.27f - 0.012f, x + cosf(a) * 0.27f + 0.012f, H, z + sinf(a) * 0.27f + 0.012f, DIRON, 0.5f);
    }
}
static const float BZ[4][3] = { { -2.6f, 2.3f, 299.3f }, { 2.6f, 2.3f, 299.3f }, { -2.45f, 2.35f, 296.75f }, { 2.45f, 2.35f, 296.75f } };
static void theForge(void) {
    static const Stuff HOOD = { SK_BRASS, 0x6a3a24, 0xa8603c }, STONE = { SK_BLOCK, 0x64484a, 0x8a6866 };
    BEAM(X0, 0, 297.62f, -3.9f, 0.78f, 299.38f, CBRICK, 0.8f); BEAM(X0, 0.78f, 297.56f, -3.84f, 0.9f, 299.44f, STONE, 0.8f);
    BEAM(X0, 0, 297.56f, -3.84f, 0.12f, 299.44f, STONE, 0.8f);
    BEAM(-3.9f, 0.18f, 298.1f, -3.86f, 0.62f, 298.9f, DIRON, 0.6f);   // the ash door
    for (int k = 0; k < 5; k++) BEAM(-3.86f, 0.24f, 298.18f + k * 0.14f, -3.84f, 0.56f, 298.24f + k * 0.14f, IRON, 0.5f);
    BEAM(X0, 0.9f, 297.62f, X0 + 0.22f, 1.75f, 299.38f, CBRICK, 0.8f);
    for (int s = 0; s < 2; s++) {
        float z = s ? 299.18f : 297.62f; BEAM(X0, 0.9f, z, -4.1f, 1.6f, z + 0.2f, CBRICK, 0.8f); BEAM(X0, 1.5f, z - 0.03f, -4.04f, 1.62f, z + 0.23f, STONE, 0.8f);
    }
    for (int k = 0; k < 6; k++) {
        float in = k * 0.13f; BEAM(X0, 1.62f + k * 0.17f, 297.56f + in, -3.92f - in * 1.05f, 1.62f + (k + 1) * 0.17f, 299.44f - in, HOOD, 0.8f);
    }
    BEAM(X0, 1.6f, 297.52f, -3.88f, 1.7f, 299.48f, IRON, 0.6f); BEAM(X0, 2.64f, 298.18f, -4.36f, H, 298.82f, STONE, 0.8f);
    BEAM(X0, 2.6f, 298.12f, -4.3f, 2.72f, 298.88f, IRON, 0.6f);
    skBegin(28, 6, 38);
    int c = skInk(0xffffff, 0xffffff, SK_COALS | SK_GLOWS), d = skTint(0x3a3036, SK_ORE), h = skInk(0xff7020, 0xffd060, SK_FLAT | SK_GLOWS),
        st = skTint(0x786a74, SK_IRON);
    skBox(0, 0, 0, 28, 1, 38, d); skBox(1, 1, 3, 27, 3, 35, c); skBox(4, 3, 8, 22, 5, 29, c); skBox(8, 4, 18, 22, 6, 20, h); skBox(20, 4, 18, 28, 6, 20, st);
    skPut(X0 + 0.62f, 0.9f, 298.5f, 0, 1);
    horseshoe(-3.88f, 1.02f, 299.2f, 1); tongs(-3.86f, 0.3f, 299.24f, P2); hammer(-3.86f, 0.12f, 297.8f, P2, true);
}
static void coalBin(float x, float z) {
    skBegin(30, 24, 28);
    int w = skTint(0x6e4030, SK_PLANK), i = skTint(0x786a74, SK_IRON), c = skTint(0x4a4048, SK_ORE), e = skInk(0xffffff, 0xffffff, SK_COALS | SK_GLOWS);
    skBox(0, 0, 0, 30, 14, 28, w); skBox(0, 14, 0, 30, 18, 14, w); skBox(2, 12, 2, 28, 18, 26, 0); skBox(2, 11, 2, 28, 14, 26, c); skBox(4, 14, 3, 25, 18, 20, c);
    skBox(7, 18, 4, 20, 21, 14, c); skBox(16, 14, 20, 21, 17, 24, e);
    for (int k = 0; k < 2; k++) { skBox(k ? 27 : 0, 0, 27, k ? 30 : 3, 14, 28, i); skBox(k ? 29 : 0, 0, 0, k ? 30 : 1, 18, 3, i); }
    skBox(0, 5, 27, 30, 7, 28, i);
    skPut(x, 0, z, P2, 1);
}
// A flat ring or gear, exact to the voxel: from r0 out to r1, with teeth sticking out `tooth` more
static void gear(float cx, float cy, float r0, float r1, int teeth, float tooth, float turn, int z0, int z1, int ink) {
    float R = r1 + tooth;
    for (int y = (int)(cy - R); y <= (int)(cy + R); y++) for (int x = (int)(cx - R), from = -1; x <= (int)(cx + R) + 1; x++) {
        float dx = x + 0.5f - cx, dy = y + 0.5f - cy, d = sqrtf(dx * dx + dy * dy);
        bool in = d >= r0 && (d <= r1 || (teeth && d <= R && cosf((atan2f(dy, dx) - turn) * teeth) > 0.1f));
        if (in && from < 0) from = x;
        if (!in && from >= 0) { skBox(from, y, z0, x, y + 1, z1, ink); from = -1; }
    }
}
static void oval(float cx, float cy, float rx, float ry, int z0, int z1, int ink) {                  // filled, exact to the voxel
    for (int y = (int)(cy - ry); y <= (int)(cy + ry); y++) {
        float dy = (y + 0.5f - cy) / ry, w = 1 - dy * dy;
        if (w <= 0) continue;
        w = sqrtf(w) * rx;
        int a = (int)(cx - w + 0.5f), b = (int)(cx + w + 0.5f);
        if (b > a) skBox(a, y, z0, b, y + 1, z1, ink);
    }
}
static void peak(int cx, int y0, int h, float w, int z0, int z1, int ink) {                          // a triangle standing on y0
    for (int i = 0; i < h; i++) { int a = (int)(w * (h - i) / h + 0.5f); skBox(cx - a, y0 + i, z0, cx + a + 1, y0 + i + 1, z1, ink); }
}
static void bar(float x0, float y0, float x1, float y1, float w0, float w1, int z0, int z1, int ink) {   // a slanted strip, w0 wide at one end, w1 at the other
    float dx = x1 - x0, dy = y1 - y0, l = sqrtf(dx * dx + dy * dy), w = (w0 > w1 ? w0 : w1) * 0.5f + 1;
    int xa = (int)((x0 < x1 ? x0 : x1) - w), xb = (int)((x0 > x1 ? x0 : x1) + w), ya = (int)((y0 < y1 ? y0 : y1) - w), yb = (int)((y0 > y1 ? y0 : y1) + w);
    dx /= l; dy /= l;
    for (int y = ya; y <= yb; y++) for (int x = xa, from = -1; x <= xb + 1; x++) {
        float a = (x + 0.5f - x0) * dx + (y + 0.5f - y0) * dy, c = (y + 0.5f - y0) * dx - (x + 0.5f - x0) * dy;
        bool in = x <= xb && a >= 0 && a <= l && fabsf(c) <= (w0 + (w1 - w0) * a / l) * 0.5f;
        if (in && from < 0) from = x;
        if (!in && from >= 0) { skBox(from, y, z0, x, y + 1, z1, ink); from = -1; }
    }
}
static void star(int x, int y, int r, int z1, int ink) {                                             // four points
    skBox(x, y - r, 2, x + 1, y + r + 1, z1, ink); skBox(x - r, y, 2, x + r + 1, y + 1, z1, ink);
    if (r > 2) skBox(x - 1, y - 1, 2, x + 2, y + 2, z1, ink);
}
// The panels on a counter's front, five different ones in a world: a frame with knobs round a plate (40 x 28),
// something of the world raised on it from z 2 on
static void panelBegin(int back, int frame, int knob) {
    skBox(0, 0, 0, 40, 28, 2, back);
    skBox(0, 0, 0, 40, 2, 3, frame); skBox(0, 26, 0, 40, 28, 3, frame); skBox(0, 0, 0, 2, 28, 3, frame); skBox(38, 0, 0, 40, 28, 3, frame);
    for (int i = 0; i < 4; i++) { int a = i & 1 ? 36 : 0, b = i & 2 ? 24 : 0; skBox(a, b, 0, a + 4, b + 4, 3, frame); skBox(a + 1, b + 1, 3, a + 3, b + 3, 4, knob); }
}
static void panelPut(int k) { skPut(-2.4f + k * 1.2f, 0.24f, COUNTER_Z1 + 0.05f, 0, 0.6f); }
static void forgePanel(int k) {
    skBegin(40, 28, 5);
    int fr = skTint(0x8a7e8c, SK_IRON), rv = skTint(0xe0a040, SK_BRASS), bk = k & 1 ? skInk(0x5c1c1c, 0x8a2c24, SK_GRIT) : skInk(0x2c262e, 0x443a46, SK_IRON);
    int st = skInk(0x8c8894, 0xd8d4dc, SK_IRON), br = skInk(0xb87020, 0xffc850, SK_BRASS), cu = skInk(0xa04420, 0xf08848, SK_BRASS), wd = skInk(0x6a3c22, 0x9a5c34, SK_WOOD);
    int hot = skInk(0xff8020, 0xffd860, SK_FLAT | SK_GLOWS), red = skInk(0xe84418, 0xc82c14, SK_FLAT | SK_GLOWS), pale = skInk(0xfff0a0, 0xffe070, SK_FLAT | SK_GLOWS);
    panelBegin(bk, fr, rv);
    if (k == 0) {                                                       // crossed hammers
        for (int m = 0; m < 2; m++) {
            float d = m ? -1 : 1;
            skLine(20 - d * 11, 5, 2 + m, 20 + d * 9, 22.5f, 2 + m, 1.1f, wd);
            bar(20 + d * 3.2f, 23, 20 + d * 11.2f, 15, 4.6f, 4.6f, 2 + m, 4 + m, st);
            skBox(20 - (int)(d * 11) - 1, 4, 2, 20 - (int)(d * 11) + 2, 7, 4 + m, br);
        }
        skBox(18, 11, 3, 22, 15, 5, br);
    } else if (k == 1) {                                                // an anvil, sparks flying off it
        skBox(11, 4, 2, 29, 7, 4, st); skBox(14, 7, 2, 26, 9, 4, st); skBox(16, 9, 2, 24, 12, 4, st);
        skBox(12, 12, 2, 30, 17, 5, st); skBox(9, 13, 2, 12, 17, 4, st); skBox(6, 14, 2, 9, 17, 4, st); skBox(4, 15, 2, 6, 17, 3, st); skBox(30, 14, 2, 33, 17, 4, st);
        skBox(16, 17, 2, 25, 19, 4, hot);
        static const signed char SP[9][2] = { { 20, 21 }, { 14, 20 }, { 27, 20 }, { 17, 23 }, { 24, 23 }, { 10, 22 }, { 31, 22 }, { 7, 19 }, { 34, 19 } };
        for (int i = 0; i < 9; i++) skBox(SP[i][0], SP[i][1], 2, SP[i][0] + 1 + (i < 3), SP[i][1] + 1 + (i < 3), 3, i & 1 ? hot : pale);
    } else if (k == 2) {                                                // the forge's flame in a brass ring
        gear(20, 14, 10.2f, 11.6f, 0, 0, 0, 2, 3, br);
        static const unsigned char FL[3][17][2] = {                     // each row from the bottom: first and last voxel
            { { 16, 24 }, { 14, 26 }, { 13, 27 }, { 13, 28 }, { 12, 28 }, { 12, 28 }, { 13, 28 }, { 13, 27 }, { 14, 27 }, { 14, 26 }, { 15, 25 }, { 16, 25 }, { 17, 24 }, { 18, 23 }, { 19, 22 }, { 20, 22 }, { 21, 22 } },
            { { 17, 23 }, { 16, 24 }, { 15, 25 }, { 15, 26 }, { 15, 26 }, { 15, 25 }, { 16, 25 }, { 16, 24 }, { 17, 24 }, { 18, 23 }, { 19, 22 }, { 20, 22 } },
            { { 18, 22 }, { 18, 23 }, { 17, 23 }, { 17, 23 }, { 18, 23 }, { 19, 22 }, { 20, 21 } } };
        static const unsigned char ROWS[3] = { 17, 12, 7 };
        for (int l = 0; l < 3; l++) for (int i = 0; i < ROWS[l]; i++) skBox(FL[l][i][0], 5 + i, 2 + l, FL[l][i][1], 6 + i, 3 + l, l == 0 ? red : l == 1 ? hot : pale);
        skBox(13, 15, 2, 15, 19, 3, red); skBox(26, 14, 2, 28, 17, 3, red);
    } else if (k == 3) {                                                // a stack of ingots, one still hot
        for (int r = 0; r < 3; r++) for (int i = 0; i < 3 - r; i++) {
            int a = 5 + r * 5 + i * 10, b = 4 + r * 6, m = r == 2 ? hot : (r + i) & 1 ? cu : br;
            skBox(a, b, 2, a + 9, b + 3, 5, m); skBox(a + 1, b + 3, 2, a + 8, b + 5, 4, m);
        }
        for (int i = 0; i < 2; i++) { skBox(8 + i * 22, 19, 2, 10 + i * 22, 23, 3, br); skBox(7 + i * 22, 20, 2, 11 + i * 22, 22, 3, br); }   // a glint either side
    } else {                                                            // gears
        gear(13.5f, 13.5f, 4.6f, 7.4f, 10, 2.2f, 0, 2, 4, br); gear(13.5f, 13.5f, 0, 2.4f, 0, 0, 0, 2, 5, st);
        gear(28.0f, 17.5f, 2.6f, 4.8f, 8, 1.9f, 0.2f, 2, 4, cu); gear(28.0f, 17.5f, 0, 1.5f, 0, 0, 0, 2, 5, st);
        skBox(26, 5, 2, 34, 7, 4, st); skBox(24, 4, 2, 26, 8, 5, st);    // a bolt under the small one
    }
    panelPut(k);
}
static void roomCrimson(void) {
    static const Stuff LAVA = { SK_COALS | SK_GLOWS, 0xffffff, 0xffffff };
    floorShades();
    skFloor(X0, Z0, X1, Z1, 0, SK_BLOCK, 0x6c525a, 1.0f); skCeil(X0, Z0, X1, Z1, H, SK_PLANK, 0x4e3430, 1.0f);
    walls(0, 1.0f, BASALT, 1.0f); walls(1.0f, H, CBRICK, 1.0f);
    trim(0, 0.16f, 0.06f, DIRON); trim(1.0f, 1.12f, 0.07f, IRON); trim(H - 0.18f, H, 0.1f, DIRON);
    frieze(SKD_FRIEZE, 2.86f, 3.08f, 0.02f, 1.6f);
    for (int i = 0; i < 4; i++) {                                                                  // stone piers, iron beams with rivets and plates
        float z = 294.12f + i * 2.587f;
        for (int s = -1; s <= 1; s += 2) if (s < 0 || i == 0 || i == 3) {
            BEAM(s * 4.88f - 0.14f, 0, z - 0.14f, s * 4.88f + 0.14f, H - 0.3f, z + 0.14f, BASALT, 0.8f);
            BEAM(s * 4.86f - 0.18f, H - 0.55f, z - 0.18f, s * 4.86f + 0.18f, H - 0.3f, z + 0.18f, IRON, 0.6f);
            BEAM(s * 4.86f - 0.18f, 0, z - 0.18f, s * 4.86f + 0.18f, 0.22f, z + 0.18f, IRON, 0.6f);
        }
        if (i) {
            BEAM(X0, H - 0.08f, z - 0.14f, X1, H, z + 0.14f, IRON, 0.8f); BEAM(X0, H - 0.24f, z - 0.04f, X1, H - 0.08f, z + 0.04f, DIRON, 0.8f);
            BEAM(X0, H - 0.3f, z - 0.12f, X1, H - 0.24f, z + 0.12f, IRON, 0.8f);
        }
    }
    skRug(SKD_RUG, -1.75f, 297.2f, 1.75f, 299.82f);
    // a channel of embers under a grate, right across the room
    BEAM(-3.7f, -0.02f, 300.02f, 3.9f, 0.006f, 300.34f, LAVA, 0.6f); BEAM(-3.74f, 0, 299.98f, 3.94f, 0.02f, 300.03f, IRON, 0.6f);
    BEAM(-3.74f, 0, 300.33f, 3.94f, 0.02f, 300.38f, IRON, 0.6f);
    for (int k = 0; k < 24; k++) BEAM(-3.62f + k * 0.32f, 0, 300.03f, -3.54f + k * 0.32f, 0.018f, 300.33f, DIRON, 0.5f);
    doorway(IRON, CPLANK, 0x988a96, 0xd89c3c);
    counter(BASALT, CBRICK, CPLANK, IRON, 0.02f);
    for (int k = 0; k < 5; k++) forgePanel(k);
    BEAM(-3.13f, 0.99f, COUNTER_Z1 + 0.07f, 3.13f, 1.11f, COUNTER_Z1 + 0.12f, IRON, 0.6f);                          // an iron edge on the top
    shelves(CPLANK, IRON, CBRICK, 0x988a96);

    // the counter: a little anvil, ingots, a crucible, the order book
    anvil(-2.4f, CT, CZ, 0.15f, 1); hammer(-1.72f, CT, CZ + 0.18f, -0.5f, false); ingots(-1.3f, CT, CZ - 0.12f, 0.3f, 2, 0xe07838);
    crucible(1.6f, CT, CZ - 0.05f, 0xffffff); openBook(2.3f, CT, CZ + 0.05f, -0.15f, 0x5a2420); quill(2.78f, CT, CZ - 0.14f, 0x2a1a20, 0xc83028);
    bell(-0.95f, CT, CZ + 0.22f, 0xd08a30);

    // the shelves
    static const int IG[6] = { 0xe07838, 0xb8bcc8, 0xf0b840, 0xc84830, 0x88a0c0, 0xe07838 };
    knightHelm(-3.2f, SH[0], SZ, 0.15f, 0xac9eaa, 0xc83028); knightHelm(-2.55f, SH[0], SZ, 0.1f, 0xb8743c, 0xf0b840);
    knightHelm(2.55f, SH[0], SZ, -0.1f, 0x5c6070, 0x3878c0); knightHelm(3.2f, SH[0], SZ, -0.15f, 0xac9eaa, 0xc83028);
    for (int k = 0; k < 3; k++) ingots(-1.95f + k * 0.55f, SH[0], SZ, 0, 2 + (k == 1), IG[k]);
    for (int k = 0; k < 3; k++) ingots(0.85f + k * 0.55f, SH[0], SZ, 0, 3 - (k == 1), IG[k + 3]);
    for (int k = 0; k < 3; k++) crucible(-3.25f + k * 0.42f, SH[1], SZ, 0xffffff);
    hammer(-1.95f, SH[1], SZ, 0, true); hammer(-1.6f, SH[1], SZ, 0, true); anvil(-1.0f, SH[1], SZ, 0, 0.62f);
    for (int k = 0; k < 4; k++) bottle(0.85f + k * 0.32f, SH[1], SZ, (k + 1) % 4, k & 1 ? 0xff9030 : 0xf04828, k + 5);
    books(2.3f, SH[1], SZ, 0.1f, 3, 31); bucket(2.75f, SH[1], SZ, 0x988a96, 0xffffff, SK_COINS, 0.75f); openChest(3.24f, SH[1], SZ - 0.02f, 0, 0.62f, 0x54302a, 0xd89c3c);
    for (int s = -1; s <= 1; s += 2) {
        skWallPic(SKD_PIC3, SK_BACK, s * 2.75f, SH[2] + 0.24f, 0.44f, 0.44f, 0.16f); sword(s * 3.2f, SH[2] + 0.4f, SZ - 0.1f, 0, s * 0.35f, 0xff6030);
        bookRow(s * 2.2f, SH[2], SZ - 0.04f, 0, 15, 10, SK_BOOKS);
    }
    for (int k = 0; k < 5; k++) if (k != 2) horseshoe(-1.5f + k * 0.75f, SH[2] + 0.02f, SZ - 0.02f, 0);
    skWallPic(SKD_PIC1, SK_BACK, 0, SH[1] + 0.24f, 0.44f, 0.44f, 0.08f);

    // west: the quench trough with tongs above it, the forge, the coal bin
    skBegin(40, 20, 24);
    {
        int s = skTint(0x6a5a58, SK_BLOCK), i = skTint(0x786a74, SK_IRON), w = skInk(0x2a6a90, 0x58b0d0, SK_GLASS); skBox(0, 0, 0, 40, 17, 24, s);
        skBox(0, 15, 0, 40, 18, 24, i); skBox(3, 14, 3, 37, 18, 21, 0); skBox(3, 13, 3, 37, 15, 21, w); skBox(5, 0, 23, 8, 17, 24, i); skBox(32, 0, 23, 35, 17, 24, i);
    }
    skPut(-4.52f, 0, 295.35f, P2, 1); BEAM(X0, 1.98f, 294.7f, X0 + 0.07f, 2.1f, 296.4f, CWOOD, 0.6f);
    tongs(X0 + 0.12f, 1.2f, 294.95f, P2); hammer(X0 + 0.14f, 1.42f, 295.35f, P2, true); tongs(X0 + 0.12f, 1.2f, 295.75f, P2);
    hammer(X0 + 0.14f, 1.42f, 296.15f, P2, true);
    theForge();
    coalBin(-4.48f, 301.44f); ingots(-4.3f, 0, 300.68f, 0.2f, 4, 0xe07838); ingots(-4.72f, 0, 300.66f, 0.1f, 3, 0xb8bcc8);
    picture(SKD_PIC2, SK_WEST, 300.95f, 2.05f, 0.95f, 0.95f, IRON);

    // east: a knight's armor, the workbench under the rack, the grindstone
    suitOfArmor(4.5f, 0, 294.72f, -0.25f);
    BEAM(X1 - 0.34f, 0, 295.95f, X1, 0.5f, 300.05f, CBRICK, 0.8f); BEAM(X1 - 0.37f, 0.5f, 295.9f, X1, 0.58f, 300.1f, IRON, 0.8f);
    bucket(X1 - 0.2f, 0.58f, 296.25f, 0x988a96, 0x4a4048, SK_ORE, 0.8f); ingots(X1 - 0.21f, 0.58f, 296.8f, 0, 2, 0xf0b840); crucible(X1 - 0.2f, 0.58f, 297.3f, 0xffffff);
    anvil(X1 - 0.2f, 0.58f, 297.95f, P2, 0.7f); ingots(X1 - 0.21f, 0.58f, 298.6f, 0, 3, 0xe07838); knightHelm(X1 - 0.22f, 0.58f, 299.15f, -P2, 0xb8743c, 0xc83028);
    bucket(X1 - 0.2f, 0.58f, 299.7f, 0xa8683c, 0xffffff, SK_COALS | SK_GLOWS, 0.8f);
    rack(IRON, ((Stuff){ SK_PLANK, 0x3c2826, 0x583c36 }), 0xd89c3c);
    grindstone(4.42f, 301.35f, -P2 - 0.5f); picture(SKD_PIC4, SK_EAST, 301.15f, 2.0f, 0.85f, 0.85f, IRON);

    // round the door: banners, shields with crossed swords, a barrel of blades
    for (int s = -1; s <= 1; s += 2) {
        skWallPic(s < 0 ? SKD_BANNER : SKD_BANNER2, SK_FRONT, s * 1.55f, 1.95f, 0.75f, 1.5f, 0.05f);
        BEAM(s * 1.55f - 0.44f, 2.7f, Z1 - 0.11f, s * 1.55f + 0.44f, 2.76f, Z1 - 0.03f, IRON, 0.5f);
        sword(s * 2.85f, 2.0f, Z1 - 0.12f, PI_, 0.75f, 0xff6030); sword(s * 2.85f, 2.0f, Z1 - 0.15f, PI_, -0.75f, 0xff6030);
        skWallPic(SKD_PIC3, SK_FRONT, s * 2.85f, 2.0f, 0.72f, 0.72f, 0.2f);
    }
    barrel(2.3f, 0, 301.55f, 0.95f, 0x6e4030, 0x988a96, 0x3a2a28, SK_GRIT); sword(2.2f, 0.98f, 301.5f, 0.4f, 0.12f, 0xff6030);
    sword(2.4f, 0.96f, 301.6f, -0.5f, -0.14f, 0x40b0ff); sword(2.3f, 1.0f, 301.45f, 1.2f, 0.05f, 0x60e080);
    crate(-2.45f, 0, 301.6f, PI_ + 0.1f, 26, 20, 20, 0x7c4a3a, 0xf0a030); ingots(-2.45f, 20 * SK_V, 301.6f, 0.3f, 3, 0xf0b840);
    for (int k = 0; k < 4; k++) brazier(BZ[k][0], BZ[k][1], BZ[k][2]);
    static const float HK[4][2] = { { -1.2f, 300.9f }, { 1.3f, 300.9f }, { -3.3f, 300.6f }, { 3.4f, 297.8f } };
    for (int k = 0; k < 4; k++) {
        chain(HK[k][0], HK[k][1], 2.45f + 0.15f * k, H - 0.05f, 0x786a74);
        if (k & 1) bucket(HK[k][0], 2.02f + 0.15f * k, HK[k][1], 0x988a96, 0x4a4048, SK_ORE, 0.75f); else {
            skBegin(7, 9, 2); int m = skTint(0x988a96, SK_IRON); skBox(3, 5, 0, 5, 9, 2, m); skBox(3, 0, 0, 7, 2, 2, m); skBox(5, 1, 0, 7, 5, 2, m);
            skBox(0, 1, 0, 2, 4, 2, m); skBox(1, 0, 0, 4, 2, 2, m); skPut(HK[k][0], 2.18f + 0.15f * k, HK[k][1], 0.5f, 1);
        }
    }
}
static void liveCrimson(void) {
    for (int k = 0; k < 4; k++) flame(BZ[k][0], BZ[k][1] + 0.34f, BZ[k][2], 0.20f, 11 + k * 5);
    flame(-4.45f, 1.06f, 298.25f, 0.30f, 3); flame(-4.55f, 1.06f, 298.72f, 0.26f, 8);
    sparks(-4.2f, 1.1f, 298.5f, 0.6f, 1.6f, 6, 21); sparks(0, 0.05f, 300.18f, 6.0f, 1.1f, 7, 60);
}

// ===================================================================
//  2  FROST: Frostbite Outfitters. A log cabin full of fur, wool and good boots
// ===================================================================
static const Stuff PINE = { SK_WOOD, 0x8a5c38, 0xb88450 }, PINED = { SK_WOOD, 0x5e3c26, 0x80553a }, LOGS = { SK_BARK, 0x7c5030, 0xa87448 },
    SNOWY = { SK_SNOW, 0xc4d4e8, 0xf4faff }, CHINK = { SK_SNOW, 0x9a9ca8, 0xc4c8d4 };

static void logCabin(void) {                             // round logs, two faces each, crossing at the corners
    float dy = 0.3f;
    for (int k = 0; k < 12; k++) {
        float y = k * dy;
        for (int side = 0; side < 4; side++) {
            float a = side >= SK_WEST ? Z0 : X0, b = side >= SK_WEST ? Z1 : X1;
            static const Stuff L2 = { SK_WOOD, 0x6e4628, 0x9c6c44 };
            WALL(side, a, b, y + 0.03f, y + dy - 0.03f, 0.06f, L2, 0.8f);
        }
    }
    for (int k = 0; k < 13; k++) for (int side = 0; side < 4; side++) WALL(side, side >= SK_WEST ? Z0 : X0, side >= SK_WEST ? Z1 : X1, k ? k * dy - 0.04f : 0,
        k == 12 ? H : k * dy + 0.04f, 0.04f, CHINK, 1.6f);
}
static void stove(void) {                                // an iron pot-belly stove on a stone hearth, the pipe going up
    static const Stuff HEARTH = { SK_COBBLE, 0x8a96a8, 0xb4c0d0 }, PIPE = { SK_IRON, 0x3c4250, 0x5e6678 };
    BEAM(X0, 0, 297.62f, -3.88f, 0.1f, 299.38f, HEARTH, 0.7f); BEAM(X0, 0.1f, 297.72f, X0 + 0.14f, 1.5f, 299.28f, HEARTH, 0.7f);
    BEAM(X0, 1.5f, 297.68f, X0 + 0.2f, 1.6f, 299.32f, PINE, 0.7f);
    skBegin(30, 40, 30);
    int m = skTint(0x4a5060, SK_IRON), d = skTint(0x363a48, SK_IRON), b = skTint(0xd8a040, SK_BRASS), g = skInk(0xffffff, 0xffffff, SK_COALS | SK_GLOWS);
    for (int k = 0; k < 4; k++) { int a = k & 1 ? 22 : 5, c = k & 2 ? 22 : 5; skBox(a, 0, c, a + 3, 5, c + 3, d); }
    skTubeY(15, 15, 11, 11, 4, 8, d); skTubeY(15, 15, 13.4f, 13.4f, 8, 22, m); skTubeY(15, 15, 11, 11, 22, 29, m); skTubeY(15, 15, 13.4f, 13.4f, 29, 32, d);
    skTubeY(15, 15, 14, 14, 13, 15, b);
    skBox(8, 10, 26, 22, 21, 29, d); skBox(10, 12, 28, 20, 19, 29, g); for (int k = 0; k < 3; k++) skBox(12 + k * 3, 12, 29, 13 + k * 3, 19, 30, d);
    skBox(20, 15, 29, 22, 17, 30, b); skBox(9, 5, 24, 21, 7, 29, d);
    skBox(12, 32, 8, 18, 40, 14, d);
    skPut(-4.46f, 0.1f, 298.5f, P2, 1);
    BEAM(-4.72f, 1.5f, 298.4f, -4.52f, H, 298.6f, PIPE, 0.6f); BEAM(-4.75f, 2.2f, 298.37f, -4.49f, 2.28f, 298.63f, PIPE, 0.6f);
    BEAM(-4.78f, H - 0.08f, 298.34f, -4.46f, H, 298.66f, PIPE, 0.6f);
    skBegin(15, 14, 12); int k1 = skTint(0xc84040, SK_CAP), k2 = skTint(0x3a3030, SK_FLAT); skBox(3, 0, 2, 12, 7, 10, k1); skBox(4, 7, 3, 11, 9, 9, k1);
    skBox(6, 9, 5, 9, 11, 7, k2); skBox(12, 4, 5, 14, 6, 7, k1); skBox(13, 6, 5, 15, 8, 7, k1); skBox(1, 7, 5, 2, 13, 7, k2); skBox(12, 8, 5, 13, 13, 7, k2);
    skBox(1, 12, 5, 13, 14, 7, k2);
    skPut(-4.22f, 1.24f, 298.42f, P2 + 0.4f, 0.9f);
    static const int MG[3] = { 0xc83c44, 0xe8e0d0, 0x3a78b0 };                                       // mugs on the mantel
    for (int k = 0; k < 3; k++) {
        skBegin(7, 6, 5); int c = skTint(MG[k], SK_KNIT); skBox(0, 0, 0, 5, 6, 5, c); skBox(1, 5, 1, 4, 6, 4, 0); skBox(5, 1, 2, 7, 5, 3, c); skBox(5, 2, 2, 6, 4, 3, 0);
        skPut(X0 + 0.12f, 1.6f, 298.0f + k * 0.2f, P2, 1);
    }
}
static void firewood(float x, float z, float yaw, int n) {                                          // a stack of split logs, ends out
    skBegin(34, n * 6 + 1, 22); int b = skTint(0x7a5034, SK_BARK), e = skInk(0xd8a870, 0xecc890, SK_WOOD);
    for (int r = 0; r < n; r++) for (int k = 0; k < 5 - (r & 1); k++) {
        int xx = k * 7 + (r & 1) * 3; int yy = r * 6; skBox(xx + 1, yy, 0, xx + 6, yy + 6, 21, b); skBox(xx, yy + 1, 0, xx + 7, yy + 5, 21, b);
        skBox(xx + 1, yy + 1, 20, xx + 6, yy + 5, 22, e);
    }
    skPut(x, 0, z, yaw, 0.95f);
}
static void axeStump(float x, float z) {
    skBegin(20, 34, 20);
    int b = skTint(0x7a5034, SK_BARK), e = skInk(0xd8a870, 0xe0b880, SK_WOOD), w = skTint(0xa87440, SK_WOOD), m = skTint(0xa8b0c0, SK_IRON),
        r = skTint(0xc03a3a, SK_FLAT);
    skTubeY(10, 10, 9, 9, 0, 11, b); skTubeY(10, 10, 7.4f, 7.4f, 10, 12, e); skLine(10, 13, 10, 3, 31, 12, 0.9f, w); skBox(7, 11, 7, 14, 17, 13, m);
    skBox(13, 10, 8, 17, 18, 12, m); skBox(4, 27, 10, 7, 30, 13, r);
    skPut(x, 0, z, P2, 1);
}
static void furRoll(float x, float y, float z, float yaw, int rgb, int band) {
    skBegin(24, 9, 9); int f = skTint(rgb, SK_FUR), l = skTint(band, SK_LEATHER); skTubeX(4.5f, 4.5f, 4.4f, 4.4f, 0, 24, f); skTubeX(4.5f, 4.5f, 4.4f, 4.4f, 5, 7, l);
    skTubeX(4.5f, 4.5f, 4.4f, 4.4f, 17, 19, l); skPut(x, y, z, yaw, 0.95f);
}
static void blankets(float x, float y, float z, float yaw, int n, int seed, float sc) {              // a folded pile
    static const int BC[6] = { 0xc83c44, 0x3a78b0, 0xf0e8dc, 0x4a9060, 0xe0a840, 0x7a5aa0 };
    skBegin(18, n * 4, 13);
    for (int i = 0; i < n; i++) {
        int c = skTint(BC[(seed + i) % 6], SK_KNIT), d = skTint(BC[(seed + i + 2) % 6], SK_KNIT); skBox(i & 1, i * 4, 0, 18, i * 4 + 4, 13 - (i & 1), c);
        skBox(i & 1, i * 4 + 1, 0, 18, i * 4 + 2, 13 - (i & 1), d);
    }
    skPut(x, y, z, yaw, sc);
}
static void furHat(float x, float y, float z, float yaw, int cloth, int fur) {
    skBegin(15, 12, 14); int c = skTint(cloth, SK_CLOTH), f = skTint(fur, SK_FUR), s = skTint(0xe0b050, SK_BRASS); skBox(2, 3, 1, 13, 10, 12, c);
    skBox(4, 10, 3, 11, 12, 10, c); skBox(1, 3, 0, 14, 7, 13, f); skBox(2, 4, 12, 13, 9, 14, f); skBox(0, 0, 3, 2, 7, 9, f); skBox(13, 0, 3, 15, 7, 9, f);
    skBox(6, 5, 13, 9, 8, 14, s); skPut(x, y, z, yaw, 0.95f);
}
static void parka(float x, float y, float z, float yaw, int rgb, int fur) {                         // on its hanger, 1.2 high
    skBegin(22, 34, 10);
    int c = skTint(rgb, SK_CLOTH), d = skTint(rgb, SK_KNIT), f = skTint(fur, SK_FUR), b = skTint(0x6a4024, SK_LEATHER), h = skTint(0xa87440, SK_WOOD);
    skBox(4, 4, 1, 18, 26, 8, c); skBox(3, 2, 0, 19, 5, 9, f); skBox(1, 8, 1, 5, 25, 7, d); skBox(17, 8, 1, 21, 25, 7, d); skBox(0, 6, 0, 5, 9, 8, f);
    skBox(17, 6, 0, 22, 9, 8, f); skBox(5, 25, 0, 17, 30, 9, f); skBox(7, 26, 3, 15, 30, 9, d); skBox(10, 5, 8, 12, 25, 9, f);
    for (int k = 0; k < 4; k++) skBox(8, 8 + k * 5, 8, 10, 9 + k * 5, 10, b);
    skBox(5, 10, 8, 8, 14, 9, d); skBox(14, 10, 8, 17, 14, 9, d); skBox(10, 30, 4, 12, 34, 5, h);
    skPut(x, y, z, yaw, 0.95f);
}
static void skis(float x, float y, float z, float yaw, float roll, int rgb, int band) {              // a pair crossed, 1.7 tall
    for (int s = -1; s <= 1; s += 2) {
        skBegin(5, 48, 3); int c = skTint(rgb, SK_WOOD | SK_ROT), b = skTint(band, SK_FLAT), l = skTint(0x4a3020, SK_LEATHER); skBox(0, 0, 0, 5, 45, 1, c);
        skBox(0, 6, 0, 5, 9, 1, b); skBox(0, 36, 0, 5, 40, 1, b); skBox(0, 19, 0, 5, 27, 2, l); skBox(1, 45, 0, 4, 47, 2, c); skTilt(0, s * roll);
        skPutAt(x, y, z, yaw, 1, 2.5f, 23, s < 0 ? 0 : -1.5f);
    }
}
static void snowshoes(float x, float y, float z, float yaw) {
    for (int s = -1; s <= 1; s += 2) {
        skBegin(12, 27, 2); int w = skTint(0xa87440, SK_WOOD), n = skTint(0xe8d8b0, SK_WICKER), l = skTint(0x5a3a24, SK_LEATHER); skBox(2, 6, 0, 10, 24, 1, n);
        skBox(4, 0, 0, 8, 6, 2, w); skBox(1, 6, 0, 3, 24, 2, w); skBox(9, 6, 0, 11, 24, 2, w); skBox(3, 24, 0, 9, 26, 2, w); skBox(3, 12, 0, 9, 14, 2, l);
        skTilt(0, s * 0.22f); skPutAt(x + (yaw == 0 || yaw == PI_ ? s * 0.22f : 0), y, z + (yaw == 0 || yaw == PI_ ? 0 : s * 0.22f), yaw, 1, 6, 13, 1);
    }
}
static void sled(float x, float z, float yaw) {                                                    // piled with furs, tied down
    skBegin(24, 30, 42);
    int w = skTint(0xa8703c, SK_WOOD), r = skTint(0xc03a3a, SK_WOOD), f = skTint(0xe8e0d0, SK_FUR), g = skTint(0x8a6448, SK_FUR), k = skTint(0xd8b878, SK_ROPE),
        b = skTint(0x3a78b0, SK_KNIT);
    for (int e = 0; e < 2; e++) {
        int o = e ? 20 : 2; skBox(o, 0, 0, o + 2, 2, 38, r); skBox(o, 2, 36, o + 2, 5, 40, r); skBox(o, 5, 39, o + 2, 9, 42, r); skBox(o, 2, 6, o + 2, 7, 8, w);
        skBox(o, 2, 28, o + 2, 7, 30, w);
    }
    for (int i = 0; i < 4; i++) skBox(1 + i * 6, 7, 0, 5 + i * 6, 9, 38, w);
    skBox(2, 9, 3, 22, 15, 33, f); skBox(4, 15, 5, 20, 20, 24, g); skBox(5, 20, 7, 19, 24, 18, b); skBox(1, 9, 12, 23, 16, 14, k); skBox(3, 15, 12, 21, 21, 14, k);
    skBox(1, 9, 25, 23, 16, 27, k); skBox(5, 9, 0, 19, 27, 2, w); skBox(3, 24, 0, 21, 27, 3, r);
    skPut(x, 0, z, yaw, 1);
}
static void iceBear(float x, float z, float yaw) {                                                  // carved out of ice, on a block of snow
    skBegin(28, 46, 22);
    int i = skInk(0x8ad0f4, 0xf0fcff, SK_ICE), l = skInk(0x9ad8f4, 0xf0fcff, SK_ICE | SK_GLOWS), s = skTint(0xe4eef8, SK_SNOW), k = skInk(0x204868, 0x204868, SK_FLAT),
        g = skTint(0xe0b050, SK_BRASS);
    skBox(0, 0, 0, 28, 5, 22, s); skBox(2, 5, 1, 26, 7, 21, s); skBox(9, 2, 21, 19, 5, 22, g);
    skBox(6, 7, 4, 12, 12, 16, i); skBox(16, 7, 4, 22, 12, 16, i); skBox(6, 12, 4, 22, 28, 15, i); skBox(8, 14, 14, 20, 26, 17, l); skBox(7, 28, 5, 21, 32, 14, i);
    skBox(3, 19, 6, 7, 30, 13, i); skBox(21, 22, 6, 25, 33, 13, i); skBox(2, 16, 9, 7, 20, 17, i); skBox(21, 32, 8, 26, 37, 15, i);
    skBox(8, 32, 5, 20, 41, 15, i); skBox(11, 32, 14, 17, 37, 19, l); skBox(12, 35, 18, 16, 37, 20, k); skBox(10, 37, 14, 12, 39, 16, k);
    skBox(16, 37, 14, 18, 39, 16, k); skBox(7, 40, 7, 10, 44, 10, i); skBox(18, 40, 7, 21, 44, 10, i); skBox(12, 33, 18, 16, 34, 20, k);
    skPut(x, 0, z, yaw, 1.05f);
}
static void iceCase(float x, float y, float z) {                                                    // a block of ice with a fish frozen in it
    skBegin(30, 13, 16);
    int i = skInk(0x68b8e4, 0xc8f0ff, SK_ICE), g = skInk(0x9adcf8, 0xe8fcff, SK_ICE | SK_GLOWS), f = skInk(0xf07848, 0xffb070, SK_CAP | SK_GLOWS),
        k = skInk(0x182030, 0x182030, SK_FLAT), w = skTint(0x8a5c38, SK_WOOD), s = skTint(0xf0f8ff, SK_SNOW);
    skBox(0, 0, 0, 30, 2, 16, w); skBox(1, 2, 1, 29, 12, 15, i); skBox(3, 3, 14, 27, 11, 15, g); skBox(9, 5, 14, 20, 9, 16, f); skBox(11, 4, 14, 18, 10, 16, f);
    skBox(5, 4, 14, 8, 6, 16, f); skBox(5, 8, 14, 8, 10, 16, f); skBox(7, 6, 14, 10, 8, 16, f); skBox(17, 7, 15, 18, 8, 16, k); skBox(2, 12, 1, 14, 13, 13, s);
    skBox(18, 12, 3, 28, 13, 14, s);
    skPut(x, y, z, 0, 0.95f);
}
static void shard(int x, int z, int h, int w, int dx, int dz, int ink) {   // a crystal in three steps, leaning by dx, dz
    skBox(x, 0, z, x + w, h * 2 / 5, z + w, ink); skBox(x + dx, h * 2 / 5, z + dz, x + dx + w, h * 4 / 5, z + dz + w, ink);
    skBox(x + dx * 2, h * 4 / 5, z + dz * 2, x + dx * 2 + w - 1, h, z + dz * 2 + w - 1, ink);
}
static void crystals(float x, float y, float z, int lo, int hi, float sc, int seed) {               // a cluster, glowing
    skBegin(17, 22, 15); int c = skInk(lo, hi, SK_CRYSTAL | SK_GLOWS), d = skTint(lo, SK_CRYSTAL), r = skTint(0x7a8494, SK_COBBLE);
    skBox(1, 0, 3, 16, 2, 13, r); shard(7, 5, 21, 4, hsh(seed) & 1, 0, c); shard(4, 6, 14, 3, -1, 0, d); shard(11, 6, 15, 3, 1, 0, c); shard(8, 9, 9, 3, 0, 1, d);
    skPut(x, y, z, hf(seed) * 1.2f - 0.6f, sc);
}
static void antlers(float x, float y, float z, float yaw) {
    skBegin(40, 24, 9); int b = skTint(0xe8dcc0, SK_WOOD), w = skTint(0x6e4628, SK_WOOD), g = skTint(0xc89038, SK_BRASS);
    skBox(14, 0, 0, 26, 12, 2, w); skBox(16, 2, 2, 24, 10, 3, g); skBox(17, 6, 2, 23, 11, 5, b);
    for (int s = 0; s < 2; s++) {
#define AX(v) (s ? 39 - (v) : (v))
        skLine(AX(17), 9, 4, AX(10), 11, 6, 1.0f, b); skLine(AX(10), 11, 6, AX(3), 21, 7, 1.0f, b); skLine(AX(10), 11, 6, AX(11), 20, 7, 0.9f, b);
        skLine(AX(6), 16, 7, AX(1), 15, 8, 0.9f, b); skLine(AX(13), 10, 5, AX(15), 17, 6, 0.8f, b);
#undef AX
    }
    skPut(x, y, z, yaw, 1);
}
static void wreath(float x, float y, float z) {
    skBegin(18, 18, 4); int l = skTint(0x3a8050, SK_LEAF), r = skInk(0xd83038, 0xff6060, SK_FLAT), g = skInk(0xffe070, 0xffe070, SK_FLAT | SK_GLOWS);
    skTubeZ(9, 9, 8.4f, 8.4f, 0, 3, l); skBox(6, 6, 0, 12, 12, 4, 0); skBox(6, 0, 2, 9, 4, 4, r); skBox(9, 0, 2, 12, 4, 4, r); skBox(8, 2, 3, 10, 4, 4, g);
    for (int i = 0; i < 6; i++) {
        float a = i * 1.047f + 0.5f; int fx = (int)(9 + cosf(a) * 6), fy = (int)(9 + sinf(a) * 6); skBox(fx, fy, 2, fx + 2, fy + 2, 4, i & 1 ? r : g);
    }
    skPut(x, y, z, PI_, 1.1f);
}
static void snowView(float a, float b) {                 // pines on a snowy hill, behind the panes
    skBegin(36, 18, 2); int h = skInk(0xb8cce4, 0xe8f2ff, SK_SNOW), t = skInk(0x2a5a50, 0x3a7a68, SK_FLAT), w = skInk(0xf0f8ff, 0xf0f8ff, SK_FLAT);
    skBox(0, 0, 0, 36, 4, 1, h); skBox(6, 4, 0, 26, 6, 1, h);
    for (int k = 0; k < 4; k++) {
        int x = 1 + k * 9 + (k & 1), y = k & 1 ? 6 : 4, n = k == 2 ? 4 : 3; for (int i = 0; i < n; i++) skBox(x + i, y + i * 3, 0, x + 7 - i, y + i * 3 + 3, 1, t);
        skBox(x + n - 1, y + n * 3 - 1, 0, x + 8 - n, y + n * 3, 1, w);
    }
    skPut((a + b) * 0.5f, 1.6f, Z1 - 0.085f, PI_, 1);
}
static void iceLantern(float x, float y, float z) { lamp(x, y, z, H - 0.05f, 0x8a94a4, 0xffd890, true); }
static const float FL[4][3] = { { -2.6f, 2.72f, 298.6f }, { 2.6f, 2.72f, 298.6f }, { -2.4f, 2.62f, 296.7f }, { 2.4f, 2.62f, 296.7f } };
static void frostPanel(int k) {
    skBegin(40, 28, 5);
    int fr = skTint(0xb89468, SK_BARK), kn = skInk(0xb8ecff, 0xd8f8ff, SK_ICE), bk = k & 1 ? skInk(0x1c4a5c, 0x2c6c84, SK_KNIT) : skInk(0x1c2850, 0x2c3e78, SK_CLOTH);
    int ice = skInk(0xa0e4ff, 0xe0faff, SK_ICE | SK_GLOWS), sn = skInk(0xe8f4ff, 0xffffff, SK_SNOW), wd = skInk(0x5a3a26, 0x8a5c3c, SK_WOOD), bone = skInk(0xc8a878, 0xf0e0c0, SK_WOOD);
    int dk = skInk(0x181820, 0x181820, SK_FLAT), gl = skInk(0xfff0b0, 0xfff0b0, SK_FLAT | SK_GLOWS);
    panelBegin(bk, fr, kn);
    if (k == 0) {                                                       // a snowflake
        for (int i = 0; i < 6; i++) {
            float a = i * 1.0472f + 0.5236f, c = cosf(a), d = sinf(a);
            skLine(20, 14, 2, 20 + c * 10.5f, 14 + d * 10.5f, 2, 0.8f, ice);
            for (int t = 0; t < 2; t++) for (int e = -1; e <= 1; e += 2) {
                float q = t ? 7.5f : 4.5f, l = t ? 3.0f : 3.4f, b = a + e * 0.95f;
                skLine(20 + c * q, 14 + d * q, 2, 20 + c * q + cosf(b) * l, 14 + d * q + sinf(b) * l, 2, 0.5f, ice);
            }
        }
        oval(20.5f, 14.5f, 2.6f, 2.6f, 2, 4, sn);
        star(6, 20, 1, 3, sn); star(33, 21, 1, 3, sn); star(7, 7, 1, 3, sn); star(33, 6, 1, 3, sn);
    } else if (k == 1) {                                                // mountains, pines and the moon
        int r1 = skInk(0x40587c, 0x7890b4, SK_BLOCK), r2 = skInk(0x587498, 0xa0b8d4, SK_BLOCK), pi = skInk(0x1c5040, 0x348468, SK_LEAF);
        oval(9, 20.5f, 3.6f, 3.6f, 2, 3, gl); star(17, 23, 1, 3, gl); star(34, 22, 1, 3, gl);
        peak(15, 4, 14, 11, 2, 3, r1); peak(15, 14, 4, 3, 2, 4, sn); skBox(13, 13, 2, 15, 14, 4, sn); skBox(16, 12, 2, 18, 14, 4, sn);
        peak(26, 4, 19, 11, 2, 4, r2); peak(26, 17, 6, 3.4f, 3, 5, sn); skBox(23, 15, 3, 25, 17, 5, sn); skBox(26, 14, 3, 28, 17, 5, sn); skBox(29, 16, 3, 30, 17, 5, sn);
        for (int i = 0; i < 3; i++) {
            int x = i == 0 ? 6 : i == 1 ? 14 : 34; skBox(x, 3, 3, x + 1, 6, 5, wd);
            for (int t = 0; t < 3; t++) peak(x, 5 + t * 3, 3, 3.0f - t * 0.6f, 3, 5, pi);
            skBox(x, 13, 3, x + 1, 15, 5, sn); skBox(x - 2, 9, 4, x, 10, 5, sn); skBox(x + 1, 6, 4, x + 3, 7, 5, sn);
        }
        skBox(2, 2, 2, 38, 4, 5, sn);
    } else if (k == 2) {                                                // a stag
        int fu = skInk(0x7a4a2c, 0xb47848, SK_FUR), mu = skInk(0xd8b890, 0xe8d0a8, SK_FUR), cl = skInk(0xa82c38, 0xd84850, SK_KNIT);
        for (int e = -1; e <= 1; e += 2) {
            float x = 20 + e * 2.2f;
            skLine(x, 16, 2, x + e * 5, 19, 2, 0.8f, bone); skLine(x + e * 5, 19, 2, x + e * 8.5f, 24, 2, 0.8f, bone);
            skLine(x + e * 3, 18, 2, x + e * 2.6f, 23.5f, 2, 0.6f, bone); skLine(x + e * 5.5f, 20, 2, x + e * 5.4f, 24.5f, 2, 0.6f, bone);
            skLine(x + e * 6.5f, 21, 2, x + e * 12, 21.5f, 2, 0.6f, bone); skLine(x + e * 4.5f, 18.6f, 2, x + e * 10.5f, 17, 2, 0.6f, bone);
            oval(20.5f + e * 6.2f, 14, 2.8f, 1.5f, 2, 3, fu);
        }
        oval(20.5f, 6, 6.5f, 3.6f, 2, 3, fu); skBox(15, 3, 2, 26, 6, 4, cl); oval(20.5f, 13, 4.3f, 4.6f, 2, 4, fu); oval(20.5f, 9, 3, 3.6f, 2, 5, mu);
        skBox(19, 8, 4, 22, 10, 5, dk); skBox(17, 13, 3, 18, 15, 4, dk); skBox(23, 13, 3, 24, 15, 4, dk); skBox(20, 3, 3, 21, 5, 5, gl);
    } else if (k == 3) {                                                // the one on the hook
        int f = skInk(0xd86838, 0xffa058, SK_CAP), be = skInk(0xffd8a0, 0xffe8c0, SK_FLAT), wa = skInk(0x3080b0, 0x60c0e0, SK_ICE);
        for (int i = 0; i < 9; i++) skBox(2 + i * 4, 2, 2, 6 + i * 4, 4 + (i & 1) * 2, 3 + (i & 1), wa);
        oval(19, 13, 9.5f, 5.2f, 2, 4, f); oval(18, 10.6f, 7, 2.6f, 3, 5, be);
        for (int i = 0; i < 5; i++) { skBox(8 - i, 13, 2, 9 - i, 15 + i, 3, f); skBox(8 - i, 12 - i, 2, 9 - i, 13, 3, f); }
        peak(18, 17, 4, 4, 2, 3, f); skBox(15, 6, 2, 19, 9, 3, f);
        for (int i = 0; i < 3; i++) skBox(12 + i * 4, 12 + (i & 1), 4, 14 + i * 4, 15 + (i & 1), 5, f);
        skBox(24, 14, 4, 26, 16, 5, sn); skBox(25, 14, 4, 26, 15, 5, dk);
        skBox(32, 14, 2, 33, 26, 3, bone); skLine(32.5f, 13.5f, 2, 30.5f, 11, 2, 0.6f, kn); skBox(28, 11, 2, 31, 12, 4, kn); skBox(28, 12, 2, 29, 14, 4, kn);
        star(7, 21, 1, 3, wa); star(28, 21, 1, 3, wa);
    } else {                                                            // a snow owl on its branch
        int gr = skInk(0x98a8c0, 0xc0d0e4, SK_FUR), ye = skInk(0xffc830, 0xffd850, SK_FLAT | SK_GLOWS), be = skInk(0xe08828, 0xe08828, SK_FLAT);
        oval(29, 18, 5.4f, 5.4f, 2, 3, gl); oval(27.4f, 19, 1.2f, 1.2f, 2, 3, bone); oval(31, 16, 1.4f, 1.0f, 2, 3, bone);
        skBox(5, 5, 2, 35, 7, 4, wd); skLine(29, 6, 2, 33, 10, 2, 0.6f, wd); skBox(6, 7, 2, 14, 8, 4, sn); skBox(24, 7, 2, 34, 8, 3, sn);
        oval(18.5f, 12, 5.6f, 6, 2, 4, sn); oval(14, 11.5f, 1.8f, 4.6f, 3, 5, gr); oval(23, 11.5f, 1.8f, 4.6f, 3, 5, gr);
        oval(18.5f, 19, 5.0f, 4.4f, 2, 5, sn); skBox(14, 22, 2, 16, 24, 4, gr); skBox(21, 22, 2, 23, 24, 4, gr);
        for (int e = 0; e < 2; e++) { int x = 15 + e * 4; skBox(x, 18, 4, x + 3, 21, 5, ye); skBox(x + 1, 19, 4, x + 2, 20, 5, dk); }
        skBox(18, 16, 4, 19, 18, 5, be); skBox(16, 6, 3, 18, 8, 5, be); skBox(19, 6, 3, 21, 8, 5, be);
        for (int i = 0; i < 4; i++) skBox(16 + (i & 1) * 2 + i / 2, 10 + i / 2 * 3, 3, 17 + (i & 1) * 2 + i / 2, 11 + i / 2 * 3, 4, gr);
    }
    panelPut(k);
}
static void roomFrost(void) {
    static const Stuff PLK = { SK_PLANK, 0x9a7050, 0xc09470 };
    floorShades();
    skFloor(X0, Z0, X1, Z1, 0, SK_PLANK, 0x9c7c62, 1.0f); skCeil(X0, Z0, X1, Z1, H, SK_PLANK, 0x80604a, 1.0f);
    logCabin();
    for (int s = -1; s <= 1; s += 2) for (int e = 0; e < 2; e++) BEAM(s * 4.88f - 0.13f, 0, (e ? 301.87f : 294.13f) - 0.13f, s * 4.88f + 0.13f, H,
        (e ? 301.87f : 294.13f) + 0.13f, LOGS, 0.8f);
    frieze(SKD_FRIEZE2, 1.24f, 1.46f, 0.065f, 1.6f); frieze(SKD_FRIEZE, 3.1f, 3.34f, 0.07f, 1.6f);
    for (int i = 1; i < 4; i++) {
        float z = 294.4f + i * 1.95f; BEAM(X0, H - 0.24f, z - 0.12f, X1, H, z + 0.12f, LOGS, 0.8f); BEAM(X0, H - 0.29f, z - 0.05f, X1, H - 0.24f, z + 0.05f, SNOWY, 1.2f);
    }
    skRug(SKD_RUG, -1.75f, 297.25f, 1.75f, 299.87f);
    doorway(PINED, PLK, 0x5a6070, 0xe0b050);
    counter(LOGS, PINE, PINE, PINED, 0.02f);
    BEAM(-3.13f, 1.0f, COUNTER_Z1 + 0.06f, 3.13f, 1.115f, COUNTER_Z1 + 0.115f, SNOWY, 0.8f);                       // frost on the edge, icicles under it
    skBegin(48, 6, 2);
    {
        int c = skInk(0xc8f0ff, 0x8accec, SK_ICE);
        for (int k = 0; k < 12; k++) {
            int l = 2 + (int)(hsh(k * 7) % 4); skBox(k * 4, 6 - l, 0, k * 4 + 2, 6, 2, c); if (k & 1) skBox(k * 4 + 2, 5, 0, k * 4 + 4, 6, 2, c);
        }
    }
    skPut(-2.1f, 0.79f, COUNTER_Z1 + 0.085f, 0, 1); skPut(0.02f, 0.79f, COUNTER_Z1 + 0.085f, 0, 1); skPut(2.1f, 0.79f, COUNTER_Z1 + 0.085f, 0, 1);
    for (int k = 0; k < 5; k++) frostPanel(k);
    shelves(PINE, PINED, PLK, 0x6a7080);

    iceCase(-2.35f, CT, CZ - 0.02f); furHat(-1.55f, CT, CZ, 0.2f, 0xa83038, 0xe8e0d0); bell(-1.05f, CT, CZ + 0.2f, 0xe0b050);
    blankets(1.7f, CT, CZ - 0.03f, 0.1f, 4, 2, 0.95f); openBook(2.45f, CT, CZ + 0.05f, -0.15f, 0x2f5f9e); quill(2.88f, CT, CZ - 0.16f, 0x2a4a90, 0xf0f8ff);

    // the shelves: blankets, hats, boots; jars, crystals, lanterns; fur rolls and rope
    for (int k = 0; k < 2; k++) { blankets(-3.2f + k * 0.72f, SH[0], SZ, 0, 3 + k, k * 2, 0.95f); blankets(3.2f - k * 0.72f, SH[0], SZ, 0, 4 - k, k * 2 + 1, 0.95f); }
    boots(-1.8f, SH[0], SZ, 0, 0x8a5230, 0xf0e8dc); boots(-1.15f, SH[0], SZ, 0, 0x4a5a78, 0xe8e0d0); boots(1.15f, SH[0], SZ, 0, 0xa83a3a, 0xf0e8dc);
    boots(1.8f, SH[0], SZ, 0, 0x5a3a26, 0xd8c0a0);
    static const int FH[6] = { 0xa83038, 0x3a78b0, 0x4a9060, 0xe0a840, 0x7a5aa0, 0x3a78b0 };
    for (int k = 0; k < 3; k++) { furHat(-3.25f + k * 0.62f, SH[1], SZ, 0.12f, FH[k], 0xf0e8dc); furHat(3.25f - k * 0.62f, SH[1], SZ, -0.12f, FH[k + 3], 0xc8a888); }
    for (int s = -1; s <= 1; s += 2) {
        crystals(s * 1.42f, SH[1], SZ, 0x3a98e0, 0xc0f4ff, 0.8f, s + 4); jar(s * 1.05f, SH[1], SZ, s < 0 ? 0x4a60c0 : 0xc83048, SK_GRIT, 0xc83a40, s + 9);
        jar(s * 0.72f, SH[1], SZ, s < 0 ? 0xf0b840 : 0x9a50b0, SK_GRIT, 0x3a6ab0, s + 5);
    }
    for (int k = 0; k < 2; k++) {
        furRoll(-3.0f + k * 0.95f, SH[2], SZ, 0, k ? 0x9a7458 : 0xf0e8dc, 0x6a4024); furRoll(3.0f - k * 0.95f, SH[2], SZ, 0, k ? 0xd8d0c8 : 0x7a5a44, 0x6a4024);
    }
    furRoll(-2.5f, SH[2] + 0.28f, SZ, 0, 0xc8a07a, 0x6a4024); furRoll(2.5f, SH[2] + 0.28f, SZ, 0, 0xf0e8dc, 0x6a4024); coil(-1.35f, SH[2], SZ, 0.66f, 0xc09a5c);
    coil(1.35f, SH[2], SZ, 0.66f, 0xc85050); crystals(-0.6f, SH[2], SZ, 0x7a70e0, 0xe0d8ff, 0.54f, 3); crystals(0.6f, SH[2], SZ, 0x3a98e0, 0xc0f4ff, 0.54f, 8);

    // west: firewood and the axe, the stove, parkas on their rack
    firewood(-4.6f, 295.05f, P2, 5); axeStump(-4.5f, 296.05f); snowshoes(X0 + 0.13f, 2.1f, 295.2f, P2);
    stove();
    BEAM(X0, 2.0f, 300.5f, X0 + 0.1f, 2.12f, 301.9f, PINED, 0.6f); BEAM(-4.95f, 2.02f, 300.55f, -4.5f, 2.08f, 300.61f, PINE, 0.5f);
    BEAM(-4.95f, 2.02f, 301.75f, -4.5f, 2.08f, 301.81f, PINE, 0.5f); BEAM(-4.56f, 2.02f, 300.5f, -4.5f, 2.08f, 301.88f, PINE, 0.5f);
    static const int PK[3] = { 0xc03a3a, 0x3a78a8, 0xe0a840 };
    for (int k = 0; k < 3; k++) parka(-4.53f, 0.92f, 300.78f + k * 0.41f, P2 + 0.9f, PK[k], 0xf0e8dc);
    for (int k = 0; k < 2; k++) boots(-4.5f, 0, 300.85f + k * 0.62f, P2, k ? 0x5a3a26 : 0x4a5a78, 0xe8e0d0);

    // east: the ice bear, sheepskins and boots under the rack, the sled
    iceBear(4.46f, 294.7f, -0.35f);
    BEAM(X1 - 0.34f, 0, 295.95f, X1, 0.46f, 300.05f, LOGS, 0.8f); BEAM(X1 - 0.37f, 0.46f, 295.9f, X1, 0.54f, 300.1f, PINE, 0.8f);
    for (int k = 0; k < 3; k++) boots(X1 - 0.19f, 0.54f, 296.3f + k * 0.62f, -P2, k == 1 ? 0xa83a3a : 0x8a5230, 0xf0e8dc);
    blankets(X1 - 0.21f, 0.54f, 298.3f, -P2, 3, 3, 0.75f); furRoll(X1 - 0.18f, 0.54f, 299.05f, P2, 0xf0e8dc, 0x6a4024); coil(X1 - 0.2f, 0.54f, 299.75f, 0.62f, 0xc85050);
    rack(PINED, ((Stuff){ SK_FUR, 0x8a94a8, 0xb8c4d8 }), 0xc8d0dc);
    sled(4.4f, 301.3f, -0.12f + PI_); skis(X1 - 0.1f, 2.0f, 301.15f, -P2, 0.24f, 0x3a78b0, 0xf0e8dc);

    // the door wall: two snowy windows, a wreath, moose antlers and the bear's portrait
    for (int s = -1; s <= 1; s += 2) {
        float a = s < 0 ? -2.85f : 1.55f, b = s < 0 ? -1.55f : 2.85f; window(SK_FRONT, a, b, 1.55f, 2.6f, PINE);
        curtains(SK_FRONT, a - 0.1f, b + 0.1f, 1.5f, 2.72f, 0xc03a42, 0xf0e8dc); BEAM(a, 1.55f, Z1 - 0.2f, b, 1.62f, Z1 - 0.02f, SNOWY, 0.8f);
        potPlant((a + b) * 0.5f, 1.6f, Z1 - 0.16f, 0x5a78a0, 0x4a9060, 0xffffff, 3 + s); snowView(a, b);
    }
    wreath(0, 1.42f, Z1 - 0.2f); picture(SKD_PIC1, SK_FRONT, -3.65f, 2.1f, 0.8f, 0.8f, PINED); picture(SKD_PIC2, SK_FRONT, 3.7f, 2.1f, 0.8f, 0.8f, PINED);
    skis(-1.15f, 0.85f, Z1 - 0.18f, PI_, 0.05f, 0xc03a3a, 0xf0e8dc); firewood(2.2f, 301.62f, PI_, 3); crate(-2.2f, 0, 301.62f, PI_, 28, 18, 18, 0xa87a50, 0x3a78b0);
    furRoll(-2.2f, 18 * SK_V, 301.62f, 0.1f, 0xd8d0c8, 0x6a4024);
    antlers(0, 3.02f, Z1 - 0.14f, PI_);
    picture(SKD_PIC3, SK_WEST, 296.95f, 2.2f, 0.7f, 0.7f, PINED);
    for (int k = 0; k < 4; k++) iceLantern(FL[k][0], FL[k][1], FL[k][2]);
    for (int k = 0; k < 9; k++) {
        skBegin(5, 12, 5); int c = skInk(0xe0f8ff, 0x8accec, SK_ICE); int l = 4 + (int)(hsh(k * 13) % 7); skBox(0, 10, 0, 5, 12, 5, c); skBox(1, 12 - l, 1, 4, 10, 4, c);
        skBox(2, 11 - l, 2, 3, 12 - l, 3, c); skPutAt(-4.0f + k * 1.0f, H - 0.28f, 296.35f, 0, 1, 2.5f, 12, 2.5f);
    }
}
static void liveFrost(void) {
    for (int k = 0; k < 4; k++) lampGlow(FL[k][0], FL[k][1], FL[k][2], 0.40f, 0.28f, 0.12f);
    skyPane(SK_FRONT, -2.85f, -1.55f, 1.55f, 2.6f, 0.07f); skyPane(SK_FRONT, 1.55f, 2.85f, 1.55f, 2.6f, 0.07f);
    flame(-3.96f, 0.56f, 298.5f, 0.09f, 3); steam(-4.0f, 1.62f, 298.55f, 0.7f, 0.12f, 5);
    static const float BC[5][3] = { { 1, 0.32f, 0.3f }, { 1, 0.85f, 0.3f }, { 0.35f, 0.65f, 1 }, { 0.4f, 1, 0.45f }, { 1, 0.5f, 0.9f } };
    for (int k = 0; k < 14; k++) {                                                                  // a string of lights over the counter, taking turns
        float t = k / 13.0f, x = -3.6f + 7.2f * t, y = 2.98f - 0.22f * sinf(t * 3 * (float)M_PI) * sinf(t * 3 * (float)M_PI), on = (FR / 24 + k) % 5 ? 1.0f : 0.45f;
        const float* c = BC[k % 5]; ember(x, y, Z0 + 0.62f, 0.032f, c[0] * on, c[1] * on, c[2] * on);
    }
    for (int k = 0; k < 6; k++) {
        float t = fmodf(FR * 0.0035f + hf(k * 3), 1); float c[3] = { 0.9f, 0.95f, 1.0f };
        c3pSprite(MT_FLAKE, -4 + 8 * hf(k * 7 + 1) + 0.2f * sinf(FR * 0.02f + k), 3.3f - 3.2f * t, 300.6f + 1.2f * hf(k * 5), 0.09f, c);
    }
}

// ===================================================================
//  3  FUNGAL: Spore & Sprout. A mossy grotto under one enormous mushroom
// ===================================================================
static const Stuff FBARK = { SK_BARK, 0x4e3a34, 0x7a5c4a }, FWOOD = { SK_WOOD, 0x7a5840, 0xa88058 }, FROOT = { SK_BARK, 0x5a4238, 0x7e6250 },
    MOSS = { SK_MOSS, 0x3a6a38, 0x6aa850 }, LEAFY = { SK_LEAF, 0x3a7a40, 0x70c058 };

// A toadstool: stem, gills under a domed cap, spots. glows = its gills and spots light up
static void toadstool(float x, float y, float z, float sc, int h, int cap, int spot, bool glows, int seed) {
    int r = 7;
    skBegin(r * 2 + 2, h + 8, r * 2 + 2);
    int g = glows ? SK_GLOWS : 0, s = skTint(0xe8dcc8, SK_GILL), c = skTint(cap, SK_CAP), u = skInk(spot, spot, SK_GILL | g), p = skInk(spot, spot, SK_FLAT | g);
    skBox(6, 0, 6, 10, h, 10, s); skBox(5, 0, 5, 11, 2, 11, s); skTubeY(8, 8, 6.6f, 6.6f, h, h + 1, u); skTubeY(8, 8, 7.8f, 7.8f, h + 1, h + 4, c);
    skTubeY(8, 8, 6, 6, h + 4, h + 6, c); skBox(5, h + 6, 5, 11, h + 7, 11, c);
    skBox(3, h + 2, 15, 6, h + 4, 16, p); skBox(10, h + 1, 15, 12, h + 3, 16, p); skBox(15, h + 2, 5, 16, h + 4, 8, p); skBox(0, h + 1, 7, 1, h + 3, 10, p);
    skBox(4, h + 6, 9, 7, h + 7, 12, p); skBox(9, h + 6, 4, 12, h + 7, 7, p);
    skPut(x, y, z, hf(seed) * 1.2f - 0.6f, sc);
}
static void button(float x, float y, float z, int cap, int seed) {                                  // a cluster of tiny glowing ones
    skBegin(12, 9, 9); int s = skInk(0xd8e8d8, 0xf0fff0, SK_FLAT), c = skInk(cap, cap, SK_CAP | SK_GLOWS);
    static const unsigned char M[3][4] = { { 2, 3, 5, 5 }, { 7, 5, 3, 3 }, { 9, 2, 2, 7 } };
    for (int k = 0; k < 3; k++) {
        int a = M[k][0], h = M[k][2] - (int)(hsh(seed + k) & 1), b = M[k][3]; skBox(a, 0, b, a + 1, h, b + 1, s); skBox(a - 1, h, b - 1, a + 2, h + 1, b + 2, c);
        skBox(a, h + 1, b, a + 1, h + 2, b + 1, c);
    }
    skPut(x, y, z, hf(seed) * 3, 1);
}
static void sporeTank(float x, float z, int lo, int hi, float yaw) {
    skBegin(24, 42, 24);
    int b = skTint(0xb08848, SK_BRASS), d = skTint(0x5a4238, SK_WOOD), g = skInk(lo, hi, SK_GLASS | SK_GLOWS), s = skInk(0xf0fff0, 0xf0fff0, SK_CAP | SK_GLOWS),
        t = skTint(0x3a5a40, SK_MOSS), a = skInk(0xd0e8e0, 0xf0fffa, SK_GLASS);
    skTubeY(12, 12, 11, 11, 0, 4, d); skTubeY(12, 12, 10, 10, 4, 7, b); skTubeY(12, 12, 8.6f, 8.6f, 7, 28, g); skTubeY(12, 12, 8.6f, 8.6f, 28, 33, a);
    skTubeY(12, 12, 10, 10, 33, 36, b); skBox(8, 36, 8, 16, 39, 16, b); skBox(10, 39, 10, 14, 42, 14, b);
    for (int k = 0; k < 4; k++) { int xx = k & 1 ? 20 : 2, zz = k & 2 ? 20 : 2; skBox(xx, 5, zz, xx + 2, 34, zz + 2, b); }
    skBox(8, 10, 20, 12, 13, 21, s); skBox(9, 7, 20, 11, 10, 21, t); skBox(13, 16, 20, 16, 18, 21, s); skBox(9, 22, 20, 10, 23, 21, s); skBox(14, 25, 20, 15, 26, 21, s);
    skPut(x, 0, z, yaw, 1);
}
static void giantMushroom(void) {                        // somebody lives in there: a door, round windows, a chimney
    skBegin(34, 48, 32);
    int s = skTint(0xe0d0bc, SK_GILL), d = skTint(0x8a5a38, SK_PLANK | SK_ROT), f = skTint(0x6a4430, SK_WOOD), l = skInk(0xffd070, 0xfff0b0, SK_GLASS | SK_GLOWS),
        k = skTint(0xe0b050, SK_BRASS), m = skTint(0x5a9a48, SK_MOSS), v = skTint(0x4a9a50, SK_LEAF);
    skBox(3, 0, 0, 31, 5, 28, s); skBox(6, 5, 0, 28, 48, 25, s); skBox(8, 5, 25, 26, 44, 27, s); skBox(4, 5, 3, 6, 40, 22, s); skBox(28, 5, 3, 30, 40, 22, s);
    skBox(10, 0, 27, 22, 20, 29, f); skBox(11, 0, 28, 21, 18, 30, d); skBox(12, 18, 28, 20, 19, 30, d); skBox(18, 8, 30, 20, 10, 31, k); skBox(12, 12, 29, 15, 16, 31, l);
    skBox(11, 27, 26, 21, 37, 28, f); skBox(12, 28, 27, 20, 36, 29, l); skBox(15, 28, 28, 17, 36, 30, f); skBox(12, 31, 28, 20, 33, 30, f);
    skBox(9, 25, 26, 23, 27, 30, f); skBox(10, 27, 28, 13, 29, 30, v); skBox(17, 27, 28, 22, 29, 30, v);
    skBox(1, 0, 22, 9, 2, 30, m); skBox(23, 0, 20, 33, 3, 28, m); skBox(24, 3, 25, 27, 14, 26, v); skBox(26, 12, 25, 28, 25, 26, v);
    skPut(X0 + 0.56f, 0, 298.5f, P2, 1);
    for (int half = 0; half < 2; half++) {               // the cap, in two halves (it's wider than a grid)
        skBegin(32, 26, 40); int c = skTint(0xc83a40, SK_CAP), g = skInk(0xffb090, 0xffd8b0, SK_GILL | SK_GLOWS), w = skInk(0xf4e8d8, 0xfffaf0, SK_CAP);
        float cx = half ? 0 : 32;
        skTubeY(cx, 14, 27, 27, 0, 2, g); skTubeY(cx, 14, 30, 30, 2, 8, c); skTubeY(cx, 14, 27, 27, 8, 13, c); skTubeY(cx, 14, 21, 21, 13, 17, c);
        skTubeY(cx, 14, 13, 13, 17, 20, c);
        if (half) {
            skBox(3, 9, 36, 12, 13, 41, w); skBox(3, 9, 39, 12, 13, 48, 0); skBox(17, 3, 36, 24, 7, 40, w); skBox(24, 9, 18, 29, 12, 26, w);
            skBox(5, 17, 18, 10, 21, 24, w);
        }
        else { skBox(20, 3, 38, 28, 7, 40, w); skBox(8, 9, 30, 14, 13, 37, w); skBox(22, 13, 28, 28, 18, 35, w); }
        skPutAt(X0 - 0.02f, 1.68f, 298.5f, P2, 1, half ? 0 : 32, 0, 0);
    }
}
static void herbs(float x, float y, float z, float yaw, int leaf, int flower) {                     // a bunch hung up to dry, y = the hook
    skBegin(9, 18, 6); int l = skTint(leaf, SK_LEAF), t = skTint(0xc09a5c, SK_ROPE), f = skTint(flower, SK_FLAT), s = skTint(0x6a7a40, SK_FLAT);
    skBox(4, 12, 2, 5, 18, 3, t); skBox(3, 10, 1, 6, 13, 4, s); skBox(3, 11, 1, 6, 12, 5, t); skBox(1, 3, 0, 8, 10, 5, l); skBox(0, 0, 1, 4, 4, 5, f);
    skBox(5, 1, 0, 9, 4, 4, f);
    skPutAt(x, y, z, yaw, 1, 4.5f, 18, 2.5f);
}
static void vine(float x, float y, float z, int len, int seed, int flower) {                        // hangs from y
    skBegin(8, len, 7); int l = skTint(0x4a9a48, SK_LEAF), s = skTint(0x4a6a38, SK_FLAT), f = skInk(flower, flower, SK_FLAT | SK_GLOWS);
    skBox(3, 0, 3, 5, len, 4, s);
    for (int k = 1; k < len - 3; k += 5) {
        int o = hsh(seed + k) & 1; skBox(o ? 4 : 0, k, 2, o ? 8 : 4, k + 3, 5, l); if (hsh(seed + k * 3) % 3 == 0) skBox(o ? 1 : 5, k + 2, 3, o ? 3 : 7, k + 4, 5, f);
    }
    skPutAt(x, y, z, hf(seed) * 3, 1, 4, len, 3.5f);
}
static void bracketFungus(float x, float y, float z, float yaw, int rgb, int n) {                   // shelves of it up a wall
    for (int k = 0; k < n; k++) {
        int r = 9 - k * 2 + (k & 1); skBegin(22, 4, 11); int c = skTint(rgb, SK_WOOD), g = skInk(0xfff0c8, 0xfff0c8, SK_GILL | SK_GLOWS); skTubeY(11, 0, r, r, 1, 4, c);
        skTubeY(11, 0, r - 1, r - 1, 0, 1, g);
        skPut(x + (yaw == P2 || yaw == -P2 ? 0 : (k & 1 ? 0.12f : -0.1f)), y + k * 0.24f, z + (yaw == P2 || yaw == -P2 ? (k & 1 ? 0.12f : -0.1f) : 0), yaw, 1);
    }
}
static void cauldron(float x, float z) {
    skBegin(32, 34, 32);
    int m = skTint(0x4a4a58, SK_IRON), d = skTint(0x383644, SK_IRON), g = skInk(0x58d048, 0xb0ff78, SK_CAP | SK_GLOWS),
        b = skInk(0xd0ff98, 0xf0ffc0, SK_FLAT | SK_GLOWS), s = skTint(0x7a7484, SK_COBBLE), f = skInk(0xffffff, 0xffffff, SK_COALS | SK_GLOWS),
        w = skTint(0xa87440, SK_WOOD);
    for (int k = 0; k < 6; k++) {
        float a = k * 1.047f + 0.3f; int xx = (int)(16 + cosf(a) * 12), zz = (int)(16 + sinf(a) * 12); skBox(xx - 3, 0, zz - 3, xx + 3, 4 + (k & 1), zz + 3, s);
    }
    skBox(9, 0, 9, 23, 3, 23, f); skTubeY(16, 16, 9, 9, 5, 8, d); skTubeY(16, 16, 13, 13, 8, 20, m); skTubeY(16, 16, 11, 11, 20, 23, m);
    skTubeY(16, 16, 13, 13, 23, 26, d); skTubeY(16, 16, 10.4f, 10.4f, 24, 26, 0); skTubeY(16, 16, 10.4f, 10.4f, 23, 24, g);
    skBox(11, 24, 18, 15, 26, 22, b); skBox(18, 24, 10, 20, 25, 12, b); skBox(20, 24, 17, 23, 25, 20, b); skLine(13, 24, 12, 5, 33, 8, 0.9f, w);
    skBox(1, 14, 13, 4, 20, 19, d); skBox(28, 14, 13, 31, 20, 19, d);
    skPut(x, 0, z, -P2 - 0.4f, 0.95f);
}
static void mushLamp(float x, float y, float z, int cap, int light) {                               // hangs upside up from a root, y = under its cap
    skBegin(20, 20, 20);
    int c = skTint(cap, SK_CAP), g = skInk(light, light, SK_GILL | SK_GLOWS), s = skInk(0xfffce0, 0xffffff, SK_FLAT | SK_GLOWS), r = skTint(0x6a5040, SK_BARK),
        p = skInk(0xfff0e0, 0xfff0e0, SK_FLAT);
    skTubeY(10, 10, 5.4f, 5.4f, 0, 5, s); skTubeY(10, 10, 8.6f, 8.6f, 5, 6, g); skTubeY(10, 10, 9.6f, 9.6f, 6, 10, c); skTubeY(10, 10, 7.4f, 7.4f, 10, 13, c);
    skBox(6, 13, 6, 14, 15, 14, c); skBox(9, 15, 9, 11, 20, 11, r);
    skBox(4, 7, 19, 8, 9, 20, p); skBox(12, 8, 19, 15, 10, 20, p); skBox(0, 7, 8, 1, 9, 12, p); skBox(19, 7, 5, 20, 9, 9, p);
    skPut(x, y, z, 0.3f, 1); BEAM(x - 0.03f, y + 0.68f, z - 0.03f, x + 0.03f, H, z + 0.03f, FROOT, 0.5f);
}
static void bellJar(float x, float y, float z, int cap, float sc) {                                 // a rare one under glass
    skBegin(18, 24, 18);
    int w = skTint(0x7a5840, SK_WOOD), b = skTint(0xd8a848, SK_BRASS), c = skInk(cap, cap, SK_CAP | SK_GLOWS), s = skInk(0xf0fff4, 0xf0fff4, SK_FLAT | SK_GLOWS),
        m = skTint(0x5a9a48, SK_MOSS), g = skInk(0xc0e8e0, 0xe8fff8, SK_GLASS);
    skTubeY(9, 9, 8.4f, 8.4f, 0, 2, w); skTubeY(9, 9, 6.4f, 6.4f, 2, 4, m); skBox(8, 4, 8, 10, 11, 10, s); skBox(5, 11, 5, 13, 14, 13, c); skBox(6, 14, 6, 12, 16, 12, c);
    skBox(7, 12, 12, 9, 13, 14, s);
    for (int k = 0; k < 4; k++) { int xx = k & 1 ? 15 : 2, zz = k & 2 ? 15 : 2; skBox(xx, 2, zz, xx + 1, 20, zz + 1, g); }
    skBox(2, 19, 2, 16, 20, 16, g); skBox(4, 20, 4, 14, 21, 14, g); skBox(8, 21, 8, 10, 24, 10, b);
    skPut(x, y, z, 0.2f, sc);
}
static void mortar(float x, float y, float z) {
    skBegin(12, 13, 12); int s = skTint(0x9a94a8, SK_MARBLE), g = skTint(0x7ac850, SK_GRIT), w = skTint(0xb8946a, SK_WOOD); skBox(3, 0, 3, 9, 2, 9, s);
    skTubeY(6, 6, 4.6f, 4.6f, 2, 8, s); skBox(3, 6, 3, 9, 8, 9, 0); skBox(3, 5, 3, 9, 7, 9, g); skLine(6, 6, 6, 10, 12, 7, 0.9f, w); skPut(x, y, z, 0.3f, 1);
}
static void sprouts(float x, float y, float z, float yaw, int w, int pot, int seed) {                // a tray of seedlings
    skBegin(w, 12, 9); int p = skTint(pot, SK_WOOD), e = skTint(0x4a3428, SK_GRIT), l = skTint(0x70c850, SK_LEAF), s = skTint(0x8ad068, SK_FLAT);
    skBox(0, 0, 0, w, 5, 9, p); skBox(1, 4, 1, w - 1, 5, 8, e);
    for (int k = 0; k * 5 + 4 < w; k++) {
        int xx = k * 5 + 2, zz = 3 + (hsh(seed + k) & 1) * 2, h = 7 + (int)(hsh(seed + k * 3) % 3); skBox(xx, 5, zz, xx + 1, h, zz + 1, s);
        skBox(xx - 1, h, zz - 1, xx + 2, h + 2, zz + 2, l);
    }
    skPut(x, y, z, yaw, 1);
}
static void terrarium(void) {                            // floor to shoulder: glass, ferns, a moth asleep on the bark
    BEAM(4.06f, 0, Z0, X1, 0.5f, 295.3f, FBARK, 0.8f); BEAM(4.02f, 0.5f, Z0, X1, 0.58f, 295.34f, FWOOD, 0.8f); BEAM(4.02f, 2.3f, Z0, X1, 2.42f, 295.34f, FWOOD, 0.8f);
    WALL(SK_EAST, 294.0f, 295.3f, 0.58f, 2.3f, 0.06f, ((Stuff){ SK_MOSS, 0x2a5a4a, 0x4a9a80 }), 0.8f);
    WALL(SK_BACK, 4.06f, X1, 0.58f, 2.3f, 0.06f, ((Stuff){ SK_MOSS, 0x2a5a4a, 0x4a9a80 }), 0.8f);
    BEAM(4.06f, 0.58f, 295.24f, 4.11f, 2.3f, 295.3f, FWOOD, 0.6f); BEAM(4.94f, 0.58f, 295.24f, X1, 2.3f, 295.3f, FWOOD, 0.6f);
    BEAM(4.06f, 0.58f, Z0, 4.11f, 2.3f, Z0 + 0.06f, FWOOD, 0.6f); BEAM(4.06f, 0.58f, Z0 + 0.06f, X1, 0.66f, 295.24f, MOSS, 0.8f);
    toadstool(4.72f, 0.66f, 294.75f, 0.9f, 16, 0x7a50c0, 0xe0b0ff, true, 3); toadstool(4.36f, 0.66f, 295.0f, 0.6f, 9, 0x30a0a0, 0xa0fff0, true, 5);
    button(4.75f, 0.66f, 295.12f, 0xffd060, 2); vine(4.5f, 2.3f, 294.7f, 20, 3, 0xff90d0); vine(4.82f, 2.3f, 295.05f, 26, 8, 0xffe080);
    vine(4.25f, 2.3f, 295.1f, 13, 5, 0x90e0ff);
    skWallPic(SKD_PIC2, SK_BACK, 4.55f, 1.65f, 0.5f, 0.5f, 0.09f); potPlant(4.5f, 2.42f, 294.75f, 0x6a5a8a, 0x5ab050, 0xff90d0, 4);
}
static const float ML[5][3] = { { -2.6f, 2.3f, 298.9f }, { 2.6f, 2.3f, 298.9f }, { 0, 2.5f, 300.5f }, { -2.4f, 2.32f, 296.7f }, { 2.4f, 2.32f, 296.7f } };
static void sporePanel(int k) {
    skBegin(40, 28, 5);
    int fr = skTint(0x8a6a48, SK_BARK), kn = skInk(0x68b848, 0x90e060, SK_MOSS), bk = k & 1 ? skInk(0x2c1c44, 0x4a3070, SK_GRIT) : skInk(0x14342c, 0x28584a, SK_MOSS);
    int st = skInk(0xc8bc98, 0xf4ecd0, SK_GILL), lf = skInk(0x2c7038, 0x64c050, SK_LEAF), wh = skInk(0xfff4e0, 0xfff8ec, SK_FLAT), dk = skInk(0x1c1420, 0x1c1420, SK_FLAT);
    int gc = skInk(0x40e8d0, 0x80fff0, SK_FLAT | SK_GLOWS), gp = skInk(0xe070ff, 0xf0a8ff, SK_FLAT | SK_GLOWS), gy = skInk(0xffe070, 0xfff0a0, SK_FLAT | SK_GLOWS);
    panelBegin(bk, fr, kn);
    if (k == 0) {                                                       // three that glow
        static const float M[3][5] = { { 11, 9, 5.4f, 4, 1.2f }, { 29.5f, 11, 5.0f, 4, 1.2f }, { 20.5f, 15, 7.6f, 6.4f, 1.9f } };   // x, cap's foot, cap, how high, stem
        for (int i = 0; i < 3; i++) {
            const float* m = M[i]; int z = i == 2 ? 5 : 4, c = i == 0 ? gp : i == 1 ? gy : gc, d = skInk(i == 0 ? 0x8838b0 : i == 1 ? 0xb87820 : 0x188878, i == 0 ? 0xb858e0 : i == 1 ? 0xe8a838 : 0x30c0b0, SK_CAP);
            skBox((int)(m[0] - m[4]), 3, 2, (int)(m[0] + m[4] + 0.5f), (int)m[1] + 1, z - 1, st); oval(m[0], m[1] + 1, m[2], m[3], 2, z, d);
            skBox((int)(m[0] - m[2]), (int)(m[1] - m[3]), 2, (int)(m[0] + m[2]) + 1, (int)m[1], z, 0);
            skBox((int)(m[0] - m[4]), 3, 2, (int)(m[0] + m[4] + 0.5f), (int)m[1], z - 1, st); skBox((int)(m[0] - m[2]) + 1, (int)m[1], 2, (int)(m[0] + m[2]), (int)m[1] + 1, z, c);
            oval(m[0] - m[2] * 0.4f, m[1] + m[3] * 0.55f, 1.2f, 1.0f, 3, z, c); oval(m[0] + m[2] * 0.35f, m[1] + m[3] * 0.65f, 1.3f, 1.0f, 3, z, c); oval(m[0] + m[2] * 0.05f, m[1] + m[3] * 1.0f, 0.9f, 0.8f, 3, z, c);
        }
        for (int i = 0; i < 7; i++) { static const unsigned char S[7][2] = { { 6, 19 }, { 9, 22 }, { 13, 18 }, { 28, 22 }, { 33, 20 }, { 31, 24 }, { 5, 14 } }; skBox(S[i][0], S[i][1], 2, S[i][0] + 1, S[i][1] + 1, 3, i & 1 ? gp : gc); }
        for (int i = 0; i < 9; i++) skBox(2 + i * 4, 2, 2, 6 + i * 4, 4 + (i * 5 & 3) / 2, 4, kn);
    } else if (k == 1) {                                                // a snail
        int sh = skInk(0xa04838, 0xe88858, SK_CAP), sw = skInk(0xffd890, 0xffe8b8, SK_FLAT), bd = skInk(0xa89868, 0xe0d0a0, SK_LEATHER);
        oval(17, 5.2f, 13, 2.6f, 2, 4, bd); skBox(24, 5, 2, 29, 13, 4, bd); oval(28, 13.5f, 3.4f, 3.0f, 2, 5, bd);
        skLine(27, 16, 2, 26, 21, 2, 0.5f, bd); skLine(29.5f, 16, 2, 32, 20.5f, 2, 0.5f, bd); oval(26, 21.5f, 1.3f, 1.3f, 2, 4, gy); oval(32.5f, 21.0f, 1.3f, 1.3f, 2, 4, gy);
        skBox(29, 14, 4, 30, 15, 5, dk);
        oval(16, 13.5f, 8.6f, 8.2f, 2, 5, sh);
        for (int i = 0; i < 40; i++) { float a = i * 0.33f, q = 6.8f - i * 0.16f; int x = (int)(16 + cosf(a) * q), y = (int)(13.5f + sinf(a) * q); skBox(x, y, 4, x + 1, y + 1, 5, sw); }
        for (int i = 0; i < 9; i++) skBox(2 + i * 4, 2, 2, 6 + i * 4, 3 + (i & 1), 4, kn);
        skLine(35, 3, 2, 35, 10, 2, 0.5f, lf); oval(34, 7.5f, 1.6f, 1, 2, 3, lf); oval(36, 9.5f, 1.4f, 1, 2, 3, lf); star(6, 22, 1, 3, gp); star(20, 23, 1, 3, gc);
    } else if (k == 2) {                                                // a toadstool someone lives in
        int cp = skInk(0xa81c28, 0xf04848, SK_CAP), wd = skInk(0x5a3820, 0x906038, SK_WOOD);
        oval(20.5f, 14, 13.5f, 10.5f, 2, 5, cp); skBox(6, 2, 2, 36, 13, 5, 0);
        skBox(9, 12, 2, 32, 13, 4, st); skBox(15, 3, 2, 26, 12, 4, st); skBox(14, 3, 2, 27, 5, 4, st);
        skBox(18, 3, 4, 23, 9, 5, wd); skBox(19, 9, 4, 22, 10, 5, wd); skBox(21, 5, 4, 22, 6, 5, gy); skBox(24, 7, 3, 26, 10, 4, gy); skBox(15, 7, 3, 17, 10, 4, gy);
        oval(13, 16.5f, 2.2f, 1.7f, 4, 5, wh); oval(21, 19.5f, 2.6f, 2.0f, 4, 5, wh); oval(28.5f, 16.5f, 2.2f, 1.7f, 4, 5, wh); oval(17.5f, 23, 1.4f, 0.9f, 4, 5, wh); oval(26, 22, 1.4f, 1, 4, 5, wh);
        for (int i = 0; i < 9; i++) if (i != 4) skBox(2 + i * 4, 2, 2, 6 + i * 4, 4 + (i & 1), 4, kn);
        skBox(18, 2, 2, 23, 3, 5, bk); oval(7, 7, 1.6f, 1.2f, 2, 4, gc); skBox(7, 4, 2, 8, 6, 3, st); oval(33, 8, 1.6f, 1.2f, 2, 4, gp); skBox(33, 4, 2, 34, 7, 3, st);
    } else if (k == 3) {                                                // a glow moth
        int w1 = skInk(0x7048c0, 0xb890f8, SK_CLOTH), w2 = skInk(0x4830a0, 0x9068e0, SK_CLOTH), bd = skInk(0x584058, 0xa890a0, SK_FUR);
        for (int e = -1; e <= 1; e += 2) {
            oval(20.5f + e * 8, 17.5f, 7.5f, 5.0f, 2, 4, w1); oval(20.5f + e * 5.5f, 9, 5.0f, 4.6f, 2, 3, w2); skLine(20.5f + e * 10, 21, 2, 20.5f + e * 14.5f, 23, 2, 0.8f, w1);
            oval(20.5f + e * 9.5f, 18, 2.8f, 2.4f, 3, 5, gc); oval(20.5f + e * 9.5f, 18, 1.3f, 1.2f, 4, 5, dk); oval(20.5f + e * 6, 8.5f, 1.8f, 1.7f, 2, 4, gp);
            skLine(20.5f + e, 21, 2, 20.5f + e * 4.5f, 24.5f, 2, 0.5f, bd); skBox(20 + e * 14, 14, 2, 21 + e * 14, 15, 3, gy); skBox(20 + e * 8, 4, 2, 21 + e * 8, 5, 3, gy);
        }
        oval(20.5f, 13, 2.2f, 7.5f, 2, 5, bd); oval(20.5f, 20.5f, 2.4f, 2.2f, 2, 5, bd); skBox(19, 21, 4, 20, 22, 5, gy); skBox(21, 21, 4, 22, 22, 5, gy);
        for (int i = 0; i < 3; i++) skBox(19, 8 + i * 3, 4, 22, 9 + i * 3, 5, gy);
    } else {                                                            // a potion on the boil
        int gs = skInk(0x7cb8b0, 0xc8f0e8, SK_GLASS), li = skInk(0x50d030, 0xa8ff60, SK_FLAT | SK_GLOWS), ck = skInk(0x8a5c38, 0xb88050, SK_WOOD);
        oval(20.5f, 11, 9, 8, 2, 4, gs); skBox(18, 18, 2, 23, 23, 4, gs); skBox(17, 22, 2, 24, 23, 5, gs); skBox(18, 23, 2, 23, 25, 4, ck);
        oval(20.5f, 11, 7.6f, 6.6f, 3, 5, li); skBox(12, 13, 4, 30, 19, 5, 0); skBox(13, 13, 3, 28, 18, 4, gs); oval(17, 9, 1.4f, 1.3f, 4, 5, wh); oval(23, 7.5f, 1, 1, 4, 5, wh); oval(21.5f, 11, 1, 1, 4, 5, wh);
        skBox(14, 14, 4, 15, 17, 5, wh); skBox(15, 17, 4, 16, 18, 5, wh);
        skBox(9, 2, 2, 32, 4, 4, ck);
        for (int e = 0; e < 2; e++) { int x = e ? 33 : 7; skLine(x, 3, 2, x + (e ? 1.5f : -1.5f), 14, 2, 0.5f, lf); for (int i = 0; i < 3; i++) oval(x + (i & 1 ? 1.8f : -1.0f), 6 + i * 3.4f, 1.9f, 1.1f, 2, 4, lf); oval(x + (e ? 1.6f : -1.4f), 15.5f, 1.6f, 1.6f, 2, 4, gp); }
        star(11, 22, 1, 3, li); star(29, 23, 1, 3, li); star(32, 20, 1, 3, gy);
    }
    panelPut(k);
}
static void roomFungal(void) {
    static const Stuff STONE = { SK_COBBLE, 0x4c4a5a, 0x767286 }, EARTH = { SK_PLASTER, 0x5a4a66, 0x7e6a88 }, LEAFD = { SK_PLANK, 0x7a6a4c, 0xa49468 };
    floorShades();
    skFloor(X0, Z0, X1, Z1, 0, SK_COBBLE, 0x6e6a70, 1.0f); skCeil(X0, Z0, X1, Z1, H, SK_LEAF, 0x40603e, 0.8f);
    walls(0, 0.95f, STONE, 0.8f); walls(0.95f, H, EARTH, 1.0f); trim(0, 0.1f, 0.1f, MOSS); trim(0.92f, 1.02f, 0.08f, MOSS); trim(H - 0.14f, H, 0.12f, LEAFY);
    frieze(SKD_FRIEZE2, 1.02f, 1.28f, 0.03f, 1.6f); frieze(SKD_FRIEZE, 3.2f, 3.46f, 0.05f, 1.6f);
    for (int i = 0; i < 4; i++) {                                                                  // living roots for posts and beams
        float z = 294.14f + i * 2.573f;
        for (int s = -1; s <= 1; s += 2) if (s < 0 || i == 0 || i == 3) {
            float x = s * 4.88f; BEAM(x - 0.13f, 0, z - 0.13f, x + 0.13f, H, z + 0.13f, FROOT, 0.7f); BEAM(x - 0.2f, 0, z - 0.2f, x + 0.2f, 0.3f, z + 0.2f, FROOT, 0.7f);
            BEAM(x - 0.18f, 0.3f, z - 0.1f, x + 0.18f, 0.5f, z + 0.1f, FROOT, 0.7f); BEAM(x - 0.2f, H - 0.45f, z - 0.17f, x + 0.2f, H, z + 0.17f, FROOT, 0.7f);
        }
        if (i) {
            BEAM(X0, H - 0.2f, z - 0.12f, -1.4f, H, z + 0.12f, FROOT, 0.7f); BEAM(-1.5f, H - 0.14f, z - 0.05f, 1.6f, H, z + 0.16f, FROOT, 0.7f);
            BEAM(1.5f, H - 0.22f, z - 0.1f, X1, H, z + 0.12f, FROOT, 0.7f);
        }
    }
    skRug(SKD_RUG, -1.75f, 297.2f, 1.75f, 299.82f);
    doorway(FROOT, LEAFD, 0x7a6a50, 0xe0b050); vine(-0.72f, 2.5f, Z1 - 0.2f, 40, 6, 0xff90d0); vine(0.74f, 2.5f, Z1 - 0.2f, 30, 9, 0xffe080);
    counter(FBARK, FWOOD, FWOOD, FROOT, 0.02f); BEAM(-3.13f, 1.06f, COUNTER_Z1 + 0.05f, 3.13f, 1.115f, COUNTER_Z1 + 0.13f, MOSS, 0.8f);
    for (int k = 0; k < 6; k++) {
        static const int BN[3] = { 0x60e8d8, 0xe890ff, 0xa8f060 };
        if (k & 1) button(-3.0f + k * 1.2f, 0, COUNTER_Z1 + 0.14f, BN[k % 3], k); else toadstool(-3.0f + k * 1.2f, 0, COUNTER_Z1 + 0.16f, 0.42f, 6,
            k == 2 ? 0xc83a40 : 0xd89040, 0xfff0e0, false, k);
    }
    for (int k = 0; k < 6; k++) vine(-3.0f + k * 1.2f, 1.02f, COUNTER_Z1 + 0.13f, 10 + (int)(hsh(k * 5) % 8), k + 20, k & 1 ? 0xff90d0 : 0xffe080);   // down the posts
    for (int k = 0; k < 5; k++) sporePanel(k);
    shelves(FWOOD, FROOT, ((Stuff){ SK_MOSS, 0x34503e, 0x527a58 }), 0x7a6a50);

    bellJar(-2.4f, CT, CZ, 0x60e8f0, 1); mortar(-1.7f, CT, CZ + 0.1f); sprouts(-1.75f, CT, CZ - 0.25f, 0, 25, 0x8a6444, 3); bell(-1.05f, CT, CZ + 0.22f, 0xd8a848);
    scales(1.65f, CT, CZ - 0.05f, 0xc8a050, 0xc870e0, SK_CAP); openBook(2.45f, CT, CZ + 0.05f, -0.15f, 0x3a7a48); quill(2.88f, CT, CZ - 0.16f, 0x5a2a80, 0xb0f0a0);

    static const int LQ[8] = { 0x50e8c0, 0xe868d8, 0xa8f048, 0x58a8f8, 0xf8c840, 0x9a70f0, 0xf87858, 0x60f0f0 },
        CP[6] = { 0xc83a40, 0xd89040, 0x8a50b0, 0x30a0a0, 0xe8d8b0, 0xc85a90 };
    for (int s = -1; s <= 1; s += 2) {
        toadstool(s * 3.25f, SH[0], SZ, 0.62f, 8, CP[s + 1], 0xfff0e0, false, 2); toadstool(s * 2.85f, SH[0], SZ + 0.05f, 0.45f, 9, CP[s + 2], 0xfff0e0, false, 7);
        toadstool(s * 2.5f, SH[0], SZ, 0.58f, 7, CP[s + 3], 0xb0fff0, true, 4);
        for (int k = 0; k < 3; k++) jar(s * (2.05f - k * 0.36f), SH[0], SZ, k == 1 ? 0x6ab850 : CP[(k + s + 6) % 6], k == 1 ? SK_LEAF : SK_CAP,
            k & 1 ? 0x8a50b0 : 0x4a9a50, k + s + 3);
        potPlant(s * 0.88f, SH[0], SZ, 0x8a6a9a, 0x5ab050, s < 0 ? 0xffe080 : 0xff90d0, s + 3);
        for (int k = 0; k < 5; k++) bottle(s * (3.32f - k * 0.34f), SH[1], SZ + (k & 1 ? 0.04f : -0.04f), (k + (s > 0)) % 4, LQ[(k + (s > 0) * 4) % 8], k + s);
        sprouts(s * 1.35f, SH[1], SZ, 0, 20, 0x8a6444, s + 11); button(s * 0.8f, SH[1], SZ, s < 0 ? 0xe890ff : 0x60e8d8, s + 5);
        bookRow(s * 3.1f, SH[2], SZ - 0.04f, 0, 24, 11, SK_BOOKS); bellJar(s * 2.35f, SH[2], SZ, s < 0 ? 0xf070c0 : 0xb8f050, 0.62f);
        sack(s * 1.8f, SH[2], SZ, 0.2f, 0.66f, 0xa88a60, s < 0 ? 0xd8b050 : 0x9a5a38, SK_GRIT); jar(s * 1.35f, SH[2], SZ, 0xe8a030, SK_GRIT, 0xc85a90, s + 8);
        for (int k = 0; k < 2; k++) herbs(s * (0.95f - k * 0.45f), 2.82f, SZ + 0.1f, 0, k ? 0x7a9a50 : 0x5a8a48, k ? 0xe8a0d0 : 0xe8d070);
    }

    // west: spore tanks, the mushroom house, crates of the day's picking
    sporeTank(-4.52f, 295.95f, 0x30c8a0, 0x90ffd8, P2 + 0.2f); sporeTank(-4.52f, 294.95f, 0xb050d8, 0xf0b0ff, P2 - 0.1f);
    BEAM(-4.6f, 1.36f, 294.95f, -4.52f, 1.44f, 295.95f, ((Stuff){ SK_BRASS, 0x9a7438, 0xc89a50 }), 0.5f);
    giantMushroom();
    crate(-4.5f, 0, 301.4f, P2 + 0.05f, 30, 16, 26, 0x8a6a48, 0x4a9a50); toadstool(-4.35f, 0.48f, 301.6f, 0.55f, 6, 0xc83a40, 0xfff0e0, false, 1);
    toadstool(-4.42f, 0.48f, 301.2f, 0.5f, 5, 0xd89040, 0xfff0e0, false, 5); toadstool(-4.7f, 0.48f, 301.4f, 0.62f, 8, 0x8a50b0, 0xe0c0ff, true, 8);
    sack(-4.5f, 0, 300.7f, 0.2f, 0.9f, 0xa88a60, 0x7ac850, SK_LEAF);
    picture(SKD_PIC1, SK_WEST, 300.8f, 2.05f, 0.9f, 0.9f, FROOT); bracketFungus(X0, 1.5f, 296.95f, P2, 0xc88850, 4); bracketFungus(X0, 1.7f, 294.9f, P2, 0xa8705a, 3);

    // east: the terrarium, a planter under the rack, the cauldron
    terrarium();
    BEAM(X1 - 0.34f, 0, 295.95f, X1, 0.42f, 300.05f, FBARK, 0.8f);
    BEAM(X1 - 0.30f, 0.42f, 295.99f, X1, 0.44f, 300.01f, ((Stuff){ SK_FLOWERS, 0xd0d0d0, 0xffffff }), 0.7f);
    BEAM(X1 - 0.38f, 0.38f, 295.9f, X1 - 0.3f, 0.48f, 300.1f, FWOOD, 0.8f);
    for (int k = 0; k < 4; k++) toadstool(X1 - 0.17f, 0.43f, 296.4f + k * 0.95f, 0.42f + 0.06f * (k & 1), 5 + (k & 1) * 3, CP[k + 1], k & 1 ? 0xb0fff0 : 0xfff0e0, k & 1,
        k * 3);
    for (int k = 0; k < 3; k++) button(X1 - 0.16f, 0.44f, 296.88f + k * 0.95f, k & 1 ? 0xe890ff : 0x60e8d8, k + 7);
    rack(FROOT, ((Stuff){ SK_MOSS, 0x2e4a3a, 0x4a7058 }), 0xd8a848);
    cauldron(4.4f, 301.35f); picture(SKD_PIC4, SK_EAST, 301.1f, 2.05f, 0.85f, 0.85f, FROOT);

    // the door wall: a leafy window each side, recipe and plant charts, pots, more fungi
    for (int s = -1; s <= 1; s += 2) {
        float a = s < 0 ? -2.85f : 1.65f, b = s < 0 ? -1.65f : 2.85f; window(SK_FRONT, a, b, 1.55f, 2.6f, FROOT);
        for (int k = 0; k < 4; k++) vine(a + (b - a) * k / 3, 2.72f, Z1 - 0.14f, k == 0 || k == 3 ? 30 : 9, k + s + 40, k & 1 ? 0xffe080 : 0xff90d0);
        sprouts((a + b) * 0.5f, 1.55f, Z1 - 0.16f, PI_, 28, 0x8a6444, s + 30);
    }
    skWallPic(SKD_BANNER2, SK_FRONT, -3.65f, 2.05f, 0.7f, 1.4f, 0.05f); skWallPic(SKD_BANNER, SK_FRONT, 3.65f, 2.05f, 0.7f, 1.4f, 0.05f);
    picture(SKD_PIC3, SK_FRONT, 1.2f, 1.6f, 0.42f, 0.42f, FROOT);
    toadstool(1.55f, 0, 301.62f, 0.85f, 14, 0x30a0a0, 0xa0fff0, true, 6); toadstool(2.1f, 0, 301.68f, 0.6f, 8, 0xd89040, 0xfff0e0, false, 3);
    potPlant(2.75f, 0, 301.65f, 0x8a6a9a, 0x5ab050, 0xff90d0, 9); barrel(-1.7f, 0, 301.55f, 0.85f, 0x7a5840, 0xb08848, 0x6ab850, SK_LEAF);
    toadstool(-2.4f, 0, 301.6f, 1.0f, 12, 0xc83a40, 0xfff0e0, false, 4); button(-2.85f, 0, 301.6f, 0xa8f060, 12);
    static const int LC[5][2] = { { 0x2f9a98, 0xb0fff0 }, { 0x9a50b8, 0xf4c0ff }, { 0x6aa840, 0xe0ffa8 }, { 0xd08838, 0xffe8b0 }, { 0xd08838, 0xffe8b0 } };
    for (int k = 0; k < 5; k++) mushLamp(ML[k][0], ML[k][1], ML[k][2], LC[k][0], LC[k][1]);
    for (int k = 0; k < 12; k++) vine(-4.2f + 8.4f * hf(k * 3 + 1), H - 0.02f, 297.2f + 4.4f * hf(k * 5 + 2), 8 + (int)(hsh(k * 11) % 12), k + 60,
        k & 1 ? 0xff90d0 : 0x90fff0);
}
static void liveFungal(void) {
    static const float LC[5][3] = { { 0.16f, 0.42f, 0.38f }, { 0.36f, 0.18f, 0.42f }, { 0.24f, 0.38f, 0.14f }, { 0.38f, 0.28f, 0.12f }, { 0.38f, 0.28f, 0.12f } };
    for (int k = 0; k < 5; k++) lampGlow(ML[k][0], ML[k][1] + 0.1f, ML[k][2], LC[k][0], LC[k][1], LC[k][2]);
    skyPane(SK_FRONT, -2.85f, -1.65f, 1.55f, 2.6f, 0.03f); skyPane(SK_FRONT, 1.65f, 2.85f, 1.55f, 2.6f, 0.03f);
    for (int k = 0; k < 14; k++) {                                                                  // spores adrift
        float t = fmodf(FR * (0.0016f + 0.0012f * hf(k)) + hf(k * 3), 1), a = k * 2.4f + FR * 0.004f, f = sinf(t * (float)M_PI);
        const float* c = LC[k % 3];
        ember(4.2f * sinf(a) * hf(k * 7 + 2), 0.2f + 2.8f * t, 299.2f + 2.4f * cosf(a * 0.8f), 0.016f * f + 0.002f, c[0] * 2.3f, c[1] * 2.3f, c[2] * 2.3f);
    }
    for (int k = 0; k < 4; k++) {
        float t = fmodf(FR * 0.012f + k * 0.25f, 1);
        ember(4.4f + 0.2f * sinf(k * 2.4f), 0.82f + 0.35f * t, 301.35f + 0.2f * cosf(k * 2.4f), 0.035f * (1 - t) + 0.008f, 0.6f, 1, 0.4f);
    }
    for (int k = 0; k < 4; k++) {
        float t = fmodf(FR * 0.006f + k * 0.25f, 1); ember(-4.21f, 0.35f + 0.6f * t, 295.95f - (k & 1) * 1.0f + 0.1f * sinf(k * 3 + t * 4), 0.014f, 0.9f, 1, 0.95f);
    }
    steam(4.4f, 0.95f, 301.3f, 0.9f, 0.16f, 7);
}

// ===================================================================
//  4  CELESTIAL: Starfall Emporium. A marble observatory under painted stars
// ===================================================================
static const Stuff MARB = { SK_MARBLE, 0x9a92c4, 0xc8c0ec }, MARBL = { SK_MARBLE, 0xc0b8e4, 0xf0ecff }, GOLD = { SK_BRASS, 0xb88838, 0xf0c868 },
    FILI = { SK_FILIGREE, 0xc09040, 0xf0c868 }, NIGHT = { SK_CLOTH, 0x2e2a78, 0x4a44a8 };

static void column(float x, float z, float y1) {         // fluted, with a gold capital and foot
    BEAM(x - 0.2f, 0, z - 0.2f, x + 0.2f, 0.16f, z + 0.2f, MARBL, 0.8f); BEAM(x - 0.17f, 0.16f, z - 0.17f, x + 0.17f, 0.22f, z + 0.17f, GOLD, 0.6f);
    BEAM(x - 0.13f, 0.22f, z - 0.13f, x + 0.13f, y1 - 0.3f, z + 0.13f, ((Stuff){ SK_GILL | SK_ROT, 0xa8a0d0, 0xe0d8fc }), 0.6f);
    BEAM(x - 0.17f, y1 - 0.3f, z - 0.17f, x + 0.17f, y1 - 0.22f, z + 0.17f, GOLD, 0.6f); BEAM(x - 0.21f, y1 - 0.22f, z - 0.21f, x + 0.21f, y1, z + 0.21f, MARBL, 0.8f);
}
static void telescope(float x, float z, float yaw) {
    skBegin(26, 30, 26); int w = skTint(0x7a5a8a, SK_WOOD), g = skTint(0xe0b450, SK_BRASS);
    skLine(3, 0, 4, 12, 26, 12, 1.1f, w); skLine(23, 0, 4, 14, 26, 12, 1.1f, w); skLine(13, 0, 25, 13, 26, 14, 1.1f, w); skBox(9, 10, 8, 17, 12, 17, g);
    skTubeY(13, 13, 3.4f, 3.4f, 25, 30, g);
    skPut(x, 0, z, yaw, 1);
    skBegin(12, 12, 46); int b = skTint(0x3a3490, SK_FLAT), l = skInk(0x90d8ff, 0xe0f8ff, SK_CRYSTAL | SK_GLOWS), f = skTint(0xe0b450, SK_FILIGREE);
    skTubeZ(6, 6, 5.4f, 5.4f, 28, 44, b); skTubeZ(6, 6, 5.4f, 5.4f, 42, 45, g = skTint(0xe0b450, SK_BRASS)); skTubeZ(6, 6, 4, 4, 14, 28, f);
    skTubeZ(6, 6, 2.8f, 2.8f, 4, 14, b); skTubeZ(6, 6, 3.4f, 3.4f, 12, 14, g); skTubeZ(6, 6, 3.4f, 3.4f, 0, 4, g); skTubeZ(6, 6, 5.4f, 5.4f, 28, 30, g);
    skTubeZ(6, 6, 3.6f, 3.6f, 44, 46, l);
    skTilt(-0.5f, 0); skPutAt(x, 1.12f, z, yaw, 1, 6, 6, 18);
}
static void starGlobe(void) {                            // a globe of the heavens in its rings, on a stepped dais, under the arched window
    BEAM(X0, 0, 297.62f, -3.86f, 0.14f, 299.38f, MARB, 0.8f); BEAM(X0, 0.14f, 297.74f, -3.98f, 0.26f, 299.26f, MARBL, 0.8f);
    BEAM(X0, 0.12f, 297.7f, -3.95f, 0.15f, 299.3f, GOLD, 0.6f);
    skBegin(38, 48, 32);
    int g = skTint(0xe8bc58, SK_BRASS), s = skInk(0xffffff, 0xffffff, SK_STARS | SK_GLOWS), m = skTint(0xc8c0ec, SK_MARBLE),
        l = skInk(0xfff4c0, 0xfff4c0, SK_FLAT | SK_GLOWS), n = skInk(0x7a70e8, 0xa8a0ff, SK_CAP | SK_GLOWS);
    skTubeY(19, 16, 9, 9, 0, 3, g); skBox(16, 3, 13, 22, 9, 19, m); skTubeY(19, 16, 7, 7, 8, 11, g);
    skTubeZ(19, 29, 17.8f, 17.8f, 15, 18, g); skTubeZ(19, 29, 15, 15, 14, 19, 0); skBox(17, 9, 14, 21, 13, 18, g); skBox(17, 44, 14, 21, 48, 18, g);
    skBall(19, 29, 16, 12.6f, 12.6f, 12.6f, s); skTubeY(19, 16, 15.4f, 15.4f, 28, 30, g); skTubeY(19, 16, 13, 13, 28, 30, 0); skTubeY(19, 16, 12, 12, 28, 30, n);
    static const signed char ST[7][2] = { { 12, 35 }, { 16, 38 }, { 21, 36 }, { 25, 33 }, { 13, 23 }, { 18, 21 }, { 24, 24 } };
    for (int k = 0; k < 7; k++) {
        float dx = ST[k][0] - 19.0f, dy = ST[k][1] - 29.0f; int zz = (int)(16 + sqrtf(fmaxf(0, 158 - dx * dx - dy * dy)));
        skBox(ST[k][0], ST[k][1], zz - 1, ST[k][0] + 2, ST[k][1] + 2, zz + 1, l);
    }
    skPut(X0 + 0.62f, 0.26f, 298.5f, P2, 0.98f);
}
static void geode(float x, float y, float z, float yaw, int rgb, float sc) {
    skBegin(18, 16, 10);
    int r = skTint(0x5a5470, SK_COBBLE), c = skInk(rgb, 0xffffff, SK_CRYSTAL | SK_GLOWS), d = skTint(rgb, SK_CRYSTAL), b = skInk(0xe8e0ff, 0xe8e0ff, SK_FLAT);
    skTubeZ(9, 7.5f, 8.4f, 8.4f, 0, 7, r); skTubeZ(9, 7.5f, 6.6f, 6.6f, 6, 8, b); skTubeZ(9, 7.5f, 5.2f, 5.2f, 4, 9, 0); skTubeZ(9, 7.5f, 5.2f, 5.2f, 3, 5, d);
    skBox(7, 5, 4, 11, 10, 8, c); skBox(5, 7, 4, 7, 9, 7, c); skBox(10, 9, 4, 13, 11, 7, c);
    skPut(x, y, z, yaw, sc);
}
static void starJar(float x, float y, float z, int star, float sc, int seed) {                      // a caught star
    skBegin(13, 18, 13);
    int g = skInk(0x5a68b0, 0xa8c0f0, SK_GLASS), b = skTint(0xe0b450, SK_BRASS), s = skInk(star, star, SK_FLAT | SK_GLOWS),
        w = skInk(0xffffff, 0xffffff, SK_FLAT | SK_GLOWS);
    skBox(2, 0, 3, 11, 12, 10, g); skBox(3, 0, 2, 10, 12, 11, g); skBox(2, 12, 2, 11, 14, 11, b); skBox(5, 14, 5, 8, 16, 8, b);
    skBox(6, 3, 11, 7, 10, 13, s); skBox(3, 6, 11, 10, 7, 13, s); skBox(5, 5, 11, 8, 8, 13, w);
    skPut(x, y, z, hf(seed) * 0.6f - 0.3f, sc);
}
static void hourglass(float x, float y, float z, float sc) {
    skBegin(13, 22, 13); int g = skTint(0xe0b450, SK_BRASS), l = skInk(0xc0d0f8, 0xe8f0ff, SK_GLASS), s = skInk(0x9ad8ff, 0xffe49a, SK_GRIT | SK_GLOWS);
    skBox(0, 0, 0, 13, 2, 13, g); skBox(0, 20, 0, 13, 22, 13, g);
    for (int k = 0; k < 4; k++) skBox(k & 1 ? 11 : 1, 2, k & 2 ? 11 : 1, k & 1 ? 12 : 2, 20, k & 2 ? 12 : 2, g);
    skBox(3, 2, 3, 10, 6, 10, s); skBox(4, 6, 4, 9, 9, 9, l); skBox(6, 9, 6, 7, 13, 7, s); skBox(4, 13, 4, 9, 15, 9, s); skBox(3, 15, 3, 10, 20, 10, l);
    skPut(x, y, z, 0.2f, sc);
}
static void astrolabe(float x, float y, float z, float yaw, float sc) {
    skBegin(17, 21, 6);
    int g = skTint(0xe8bc58, SK_BRASS), d = skInk(0x3a3490, 0x5a54c0, SK_STARS), w = skTint(0x6e5080, SK_WOOD), l = skInk(0xfff4c0, 0xffffff, SK_FLAT | SK_GLOWS);
    skBox(4, 0, 0, 13, 2, 6, w); skBox(7, 2, 2, 10, 5, 4, g); skTubeZ(8.5f, 12, 8, 8, 1, 4, g); skTubeZ(8.5f, 12, 6, 6, 3, 5, d); skLine(4, 9, 4, 13, 16, 4, 0.5f, g);
    skBox(8, 11, 4, 10, 13, 6, l);
    skPut(x, y, z, yaw, sc);
}
static void moonLamp(float x, float y, float z) {                                                   // a crystal moon in a gold crescent, on a chain
    skBegin(18, 20, 8); int g = skTint(0xe8bc58, SK_BRASS), l = skInk(0xc8d8ff, 0xffffff, SK_CRYSTAL | SK_GLOWS);
    skTubeZ(9, 9, 8.6f, 8.6f, 2, 6, g); skTubeZ(11, 10, 6.6f, 6.6f, 2, 6, 0); skBox(8, 7, 1, 14, 13, 7, l); skBox(10, 5, 2, 12, 15, 6, l); skBox(7, 17, 3, 9, 20, 5, g);
    skPut(x, y, z, 0.35f, 1.15f); chain(x - 0.03f, z, y + 0.78f, H - 0.02f, 0xe0b450);
}
static void starBasin(float x, float z) {                                                           // stardust in a marble font
    skBegin(32, 30, 32);
    int m = skTint(0xd8d0f8, SK_MARBLE), g = skTint(0xe8bc58, SK_BRASS), s = skInk(0xffffff, 0xffffff, SK_STARS | SK_GLOWS),
        w = skInk(0x90c8ff, 0xd8f0ff, SK_CAP | SK_GLOWS), l = skInk(0xfff4c0, 0xffffff, SK_FLAT | SK_GLOWS);
    skTubeY(16, 16, 10, 10, 0, 3, m); skTubeY(16, 16, 7.4f, 7.4f, 3, 5, g); skTubeY(16, 16, 5.4f, 5.4f, 5, 16, m); skTubeY(16, 16, 9, 9, 16, 19, m);
    skTubeY(16, 16, 14, 14, 19, 25, m); skTubeY(16, 16, 15, 15, 25, 28, g); skTubeY(16, 16, 12, 12, 24, 28, 0); skTubeY(16, 16, 12, 12, 24, 26, s);
    skBox(11, 26, 13, 21, 27, 20, w); skBox(14, 27, 15, 18, 28, 18, l); skBox(8, 26, 9, 10, 27, 11, l); skBox(22, 26, 20, 24, 27, 22, l); skBox(20, 26, 8, 22, 27, 10, l);
    skPut(x, 0, z, 0.2f, 1);
}
static void meteorite(float x, float y, float z, float sc) {
    skBegin(17, 14, 15); int r = skTint(0x54486a, SK_COBBLE), c = skInk(0xff9040, 0xffe080, SK_COALS | SK_GLOWS), p = skTint(0xe0b450, SK_BRASS);
    skBox(2, 0, 2, 15, 2, 13, p); skBox(1, 3, 2, 15, 11, 13, r); skBox(3, 2, 3, 13, 13, 12, r); skBox(0, 5, 4, 17, 9, 11, r); skBox(5, 5, 13, 11, 9, 14, c);
    skBox(8, 13, 4, 12, 14, 8, c); skPut(x, y, z, 0.3f, sc);
}
static const float OX = 0, OY = 2.92f, OZ = 300.35f;      // the orrery's sun
static const float CL[4][3] = { { -2.55f, 2.35f, 298.9f }, { 2.55f, 2.35f, 298.9f }, { -2.4f, 2.4f, 296.75f }, { 2.4f, 2.4f, 296.75f } };
static void skyPanel(int k) {
    skBegin(40, 28, 5);
    int fr = skInk(0xc89848, 0xf0c868, SK_FILIGREE), kn = skInk(0x80f0ff, 0xb8f8ff, SK_CRYSTAL | SK_GLOWS), bk = k & 1 ? skInk(0x3a2478, 0x5838a8, SK_CLOTH) : skInk(0x141440, 0x24246c, SK_CLOTH);
    int go = skInk(0xd89028, 0xffe078, SK_BRASS), gg = skInk(0xffc040, 0xffe888, SK_FLAT | SK_GLOWS), wh = skInk(0xfff8e0, 0xffffff, SK_FLAT | SK_GLOWS);
    int br = skInk(0x9a5010, 0xb87020, SK_FLAT), cy = skInk(0x50c0ff, 0x90e8ff, SK_FLAT | SK_GLOWS), vi = skInk(0xa060f0, 0xd0a0ff, SK_FLAT | SK_GLOWS), si = skInk(0xb0b0d8, 0xf0f0ff, SK_MARBLE);
    panelBegin(bk, fr, kn);
    static const unsigned char S[5][5][2] = { { { 5, 21 }, { 34, 22 }, { 6, 6 }, { 34, 7 }, { 7, 14 } }, { { 6, 20 }, { 33, 6 }, { 12, 24 }, { 7, 6 }, { 35, 21 } }, { { 7, 21 }, { 32, 22 }, { 35, 13 }, { 6, 8 }, { 31, 5 } },
        { { 33, 22 }, { 34, 14 }, { 7, 5 }, { 27, 5 }, { 13, 6 } }, { { 5, 23 }, { 12, 21 }, { 18, 24 }, { 34, 9 }, { 5, 12 } } };
    for (int i = 0; i < 5; i++) skBox(S[k][i][0], S[k][i][1], 2, S[k][i][0] + 1, S[k][i][1] + 1, 3, i & 1 ? cy : wh);
    if (k == 0) {                                                       // the sun
        for (int i = 0; i < 16; i++) {
            float a = i * 0.3927f, l = i & 1 ? 9.2f : 11.6f; skLine(20.5f + cosf(a) * 7, 14 + sinf(a) * 7, 2, 20.5f + cosf(a) * l, 14 + sinf(a) * l, 2, i & 1 ? 0.5f : 0.8f, i & 1 ? gg : go);
        }
        oval(20.5f, 14, 7.2f, 7.2f, 2, 4, go); oval(20.5f, 14, 5.8f, 5.8f, 4, 5, gg);
        for (int e = 0; e < 2; e++) { int x = 17 + e * 5; skBox(x, 15, 4, x + 2, 17, 5, br); }
        skBox(18, 11, 4, 23, 12, 5, br); skBox(17, 12, 4, 18, 13, 5, br); skBox(23, 12, 4, 24, 13, 5, br);
    } else if (k == 1) {                                                // a planet with rings
        int p1 = skInk(0xd05890, 0xffa8b0, SK_GRIT), p2 = skInk(0x6c2898, 0xa848c0, SK_GRIT);
        for (int i = 0; i < 64; i++) {                                  // (the ring's far half first)
            float a = i * 0.09817f, c = cosf(a), d = sinf(a); if (d < 0) continue;
            for (int q = 0; q < 2; q++) { float x = 20.5f + c * (14.5f - q * 2) + d * 1.0f, y = 14 + c * 4.4f + d * (3.6f - q * 0.7f); skBox((int)x, (int)y, 2, (int)x + 1, (int)y + 1, 3, q ? cy : go); }
        }
        oval(20.5f, 14, 7.8f, 7.8f, 2, 4, p1);
        for (int i = 0; i < 3; i++) for (int x = 13; x < 28; x++) { int y = 9 + i * 4 + (x - 20) / 4; float dx = x + 0.5f - 20.5f, dy = y + 0.5f - 14; if (dx * dx + dy * dy < 56) skBox(x, y, 3, x + 1, y + 1 + (i == 1), 4, p2); }
        for (int i = 0; i < 64; i++) {
            float a = i * 0.09817f, c = cosf(a), d = sinf(a); if (d >= 0) continue;
            for (int q = 0; q < 2; q++) { float x = 20.5f + c * (14.5f - q * 2) + d * 1.0f, y = 14 + c * 4.4f + d * (3.6f - q * 0.7f); skBox((int)x, (int)y, 3, (int)x + 1, (int)y + 1, 5, q ? cy : go); }
        }
        oval(33, 22, 1.8f, 1.8f, 2, 4, si);
    } else if (k == 2) {                                                // the moon and its star
        oval(18.5f, 14, 10.4f, 10.4f, 2, 4, si); oval(23, 16, 8.8f, 8.8f, 2, 4, 0);
        oval(11.5f, 13, 1.4f, 1.5f, 3, 4, vi); oval(15, 7, 1.2f, 1, 3, 4, vi); oval(13, 19, 1, 1, 3, 4, vi);
        star(24, 16, 5, 4, gg); skBox(22, 14, 2, 27, 19, 4, gg); skBox(23, 15, 4, 26, 18, 5, wh); star(31, 10, 2, 3, cy); star(32, 18, 1, 3, wh);
    } else if (k == 3) {                                                // a comet
        for (int i = 0; i < 5; i++) {
            float o = (i - 2) * 1.7f, l = 21 - (i - 2 < 0 ? 2 - i : i - 2) * 4.0f; int c = i == 2 ? wh : i & 1 ? cy : vi;
            skLine(26 + o * 0.45f, 10 + o * 0.9f, 2, 26 + o * 0.45f - l * 0.9f, 10 + o * 0.9f + l * 0.52f, 2, i == 2 ? 0.9f : 0.7f, c);
        }
        oval(27, 10, 5, 5, 2, 4, cy); oval(27.5f, 9.6f, 3.6f, 3.6f, 4, 5, wh); star(12, 10, 2, 3, gg); star(31, 19, 2, 3, gg);
    } else {                                                            // a telescope
        int bl = skInk(0x2c3c98, 0x6078e0, SK_IRON);
        for (int e = -1; e <= 1; e++) skLine(18.5f, 11, 2, 18.5f + e * 6.5f, 2.6f, 2, 0.7f, go);
        bar(8, 7.4f, 15, 11, 2.6f, 2.6f, 2, 4, si); bar(6.8f, 6.8f, 8.8f, 7.8f, 4, 4, 2, 5, go);                       // eyepiece, two tubes, rings, the lens
        bar(14.5f, 10.8f, 23, 15.2f, 4.2f, 4.6f, 2, 5, bl); bar(22, 14.7f, 30, 18.8f, 6.2f, 7, 2, 5, bl);
        bar(13.8f, 10.4f, 15.2f, 11.1f, 5, 5, 2, 5, go); bar(21.6f, 14.5f, 23, 15.2f, 7.2f, 7.2f, 2, 5, go); bar(29.4f, 18.5f, 31, 19.3f, 8.4f, 8.4f, 2, 5, go); bar(31, 19.3f, 31.9f, 19.8f, 6, 6, 2, 4, cy);
        oval(18.5f, 11.4f, 1.8f, 1.8f, 2, 5, go);
        star(35, 23, 1, 4, wh); star(9, 19, 2, 3, gg); star(33, 10, 1, 3, cy); star(21, 22, 1, 3, gg);
    }
    panelPut(k);
}
static void roomCelestial(void) {
    static const Stuff SKYW = { SK_STARS, 0xd8d0f0, 0xffffff }, DOORW = { SK_PLANK, 0x4a4490, 0x6e68c0 }, SHLF = { SK_WOOD, 0x6a5088, 0x9a7cb8 };
    floorShades();
    skFloor(X0, Z0, X1, Z1, 0, SK_CHECK, 0xa098cc, 2.0f); skCeil(X0, Z0, X1, Z1, H, SK_STARS, 0xffffff, 1.6f);
    walls(0, 1.05f, MARB, 1.0f); walls(1.05f, H, SKYW, 1.2f); trim(0, 0.16f, 0.06f, MARBL); trim(0.16f, 0.2f, 0.045f, GOLD); trim(1.02f, 1.12f, 0.07f, MARBL);
    trim(H - 0.14f, H, 0.14f, MARBL); trim(H - 0.2f, H - 0.14f, 0.1f, GOLD);
    frieze(SKD_FRIEZE2, 1.12f, 1.36f, 0.03f, 1.6f); frieze(SKD_FRIEZE, 3.08f, 3.34f, 0.04f, 1.6f);
    for (int k = -4; k <= 4; k++) for (int side = 0; side < 2; side++) if (side == SK_FRONT || k == -4 || k == 4) {   // gold lines in the marble
        float x = k * 1.12f; if (side == SK_FRONT && k == 0) continue;
        BEAM(x - 0.02f, 0.2f, side == SK_FRONT ? Z1 - 0.04f : Z0, x + 0.02f, 1.02f, side == SK_FRONT ? Z1 : Z0 + 0.04f, GOLD, 0.6f);
    }
    column(-4.78f, 294.2f, H); column(4.78f, 294.2f, H); column(-4.78f, 296.96f, H); column(-4.78f, 299.88f, H); column(-4.78f, 301.78f, H); column(4.78f, 301.78f, H);
    for (int i = 1; i < 4; i++) {
        float z = 294.2f + i * 1.9f; BEAM(X0, H - 0.12f, z - 0.08f, X1, H, z + 0.08f, GOLD, 0.8f); BEAM(X0, H - 0.17f, z - 0.03f, X1, H - 0.12f, z + 0.03f, MARBL, 0.8f);
    }
    skRug(SKD_RUG, -1.75f, 297.25f, 1.75f, 299.87f);
    doorway(GOLD, DOORW, 0xe0b450, 0xfff0b0);
    counter(MARB, NIGHT, MARBL, GOLD, 0.02f);
    for (int k = 0; k < 5; k++) skyPanel(k);
    BEAM(-3.13f, 1.02f, COUNTER_Z1 + 0.09f, 3.13f, 1.08f, COUNTER_Z1 + 0.115f, FILI, 0.5f);
    shelves(SHLF, GOLD, NIGHT, 0xe0b450);

    astrolabe(-2.5f, CT, CZ, 0.2f, 1.05f); starJar(-1.85f, CT, CZ + 0.05f, 0xffe080, 1, 3); bell(-1.05f, CT, CZ + 0.22f, 0xf0d070);
    crystals(-1.4f, CT, CZ - 0.15f, 0x6a50e0, 0xe8d8ff, 0.75f, 5); hourglass(1.62f, CT, CZ, 1); openBook(2.35f, CT, CZ + 0.05f, -0.15f, 0x4a2a88);
    quill(2.84f, CT, CZ - 0.16f, 0x2a2478, 0xd8d0ff);

    static const int ST[5] = { 0xffe080, 0x90e0ff, 0xffa0e0, 0xa8ffc0, 0xd0b0ff };
    for (int s = -1; s <= 1; s += 2) {
        bookRow(s * 3.15f, SH[0], SZ - 0.04f, 0, 21, 11, SK_BOOKS2); geode(s * 2.45f, SH[0], SZ, 0, s < 0 ? 0x9a60f0 : 0x40a8f0, 0.95f);
        geode(s * 1.8f, SH[0], SZ, 0, s < 0 ? 0xf070b0 : 0x50d8a0, 0.8f); crystals(s * 1.3f, SH[0], SZ, s < 0 ? 0x3a80e0 : 0xb050d8, 0xf0f0ff, 0.7f, s + 3);
        hourglass(s * 0.85f, SH[0], SZ, 0.68f);
        for (int k = 0; k < 5; k++) starJar(s * (3.3f - k * 0.42f), SH[1], SZ, ST[(k + (s > 0) * 2) % 5], 0.85f, k + s * 3);
        astrolabe(s * 1.12f, SH[1], SZ, 0, 0.72f); starJar(s * 0.72f, SH[1], SZ, ST[s + 2], 0.7f, s);
        astrolabe(s * 3.25f, SH[2], SZ, 0, 0.62f); meteorite(s * 2.65f, SH[2], SZ, 0.72f); bookRow(s * 2.0f, SH[2], SZ - 0.04f, 0, 18, 11, SK_BOOKS);
        geode(s * 1.42f, SH[2], SZ, 0, s < 0 ? 0x40a8f0 : 0x9a60f0, 0.68f); starJar(s * 0.92f, SH[2], SZ, ST[s + 1], 0.62f, s + 9);
        books(s * 0.4f, SH[2], SZ, 0.1f, 2, s + 40);
    }

    // west: the telescope, the globe of the heavens under its window, chests of star charts
    telescope(-4.45f, 295.55f, P2 - 0.45f); starGlobe();
    window(SK_WEST, 297.75f, 299.25f, 1.7f, 2.9f, GOLD); BEAM(X0, 2.9f, 298.0f, X0 + 0.12f, 3.08f, 299.0f, GOLD, 0.6f);
    curtains(SK_WEST, 297.65f, 299.35f, 1.65f, 3.0f, 0x5a48b8, 0xe8bc58);
    openChest(-4.5f, 0, 301.3f, P2, 1.0f, 0x4a4490, 0xe8bc58); scrolls(-4.5f, 0, 300.65f, 0x7a68a8); picture(SKD_PIC3, SK_WEST, 300.83f, 2.05f, 0.95f, 0.95f, GOLD);
    picture(SKD_PIC4, SK_WEST, 295.6f, 2.35f, 0.8f, 0.8f, GOLD);

    // east: the bookcase, treasures under the rack, the font of stardust
    BEAM(4.06f, 0, Z0, 4.14f, 2.7f, 295.3f, SHLF, 0.8f); BEAM(4.0f, 2.7f, Z0, X1, 2.82f, 295.36f, GOLD, 0.8f); BEAM(4.92f, 0, 295.22f, X1, 2.7f, 295.3f, SHLF, 0.8f);
    BEAM(4.14f, 0, 295.2f, X1, 0.5f, 295.28f, ((Stuff){ SK_DRAWER, 0x6a5088, 0x9a7cb8 }), 0.5f);
    for (int k = 0; k < 5; k++) {
        float y = 0.5f + k * 0.44f; BEAM(4.1f, y, Z0, X1, y + 0.05f, 295.3f, SHLF, 0.8f);
        if (k < 4 || 1) bookRow(4.36f + (k == 1) * 0.2f, y + 0.05f, 295.12f, 0, k == 1 ? 27 : 15, 10, k & 1 ? SK_BOOKS : SK_BOOKS2);
    }
    starJar(4.75f, 0.55f, 295.1f, 0x90e0ff, 0.7f, 1); astrolabe(4.76f, 1.43f, 295.1f, 0.1f, 0.6f); geode(4.76f, 1.87f, 295.1f, 0, 0xf070b0, 0.6f);
    crystals(4.5f, 2.82f, 294.95f, 0x6a50e0, 0xe8d8ff, 0.9f, 2);
    BEAM(X1 - 0.34f, 0, 295.95f, X1, 0.46f, 300.05f, MARB, 0.8f); BEAM(X1 - 0.38f, 0.46f, 295.9f, X1, 0.54f, 300.1f, MARBL, 0.8f);
    BEAM(X1 - 0.36f, 0.4f, 295.93f, X1, 0.46f, 300.07f, GOLD, 0.6f);
    geode(X1 - 0.18f, 0.54f, 296.35f, -P2, 0x9a60f0, 0.9f); crystals(X1 - 0.19f, 0.54f, 296.95f, 0x3a80e0, 0xf0f8ff, 0.8f, 4);
    meteorite(X1 - 0.2f, 0.54f, 297.55f, 0.78f); starJar(X1 - 0.18f, 0.54f, 298.1f, 0xffe080, 0.85f, 6); starJar(X1 - 0.18f, 0.54f, 298.5f, 0xffa0e0, 0.85f, 7);
    geode(X1 - 0.18f, 0.54f, 299.05f, -P2, 0x40a8f0, 0.9f); crystals(X1 - 0.19f, 0.54f, 299.65f, 0xd050a8, 0xfff0ff, 0.8f, 8);
    rack(GOLD, ((Stuff){ SK_CLOTH, 0x2a2670, 0x453fa0 }), 0xfff0b0);
    starBasin(4.4f, 301.32f); picture(SKD_PIC2, SK_EAST, 301.0f, 2.1f, 0.9f, 0.9f, GOLD);

    // the door wall: banners and planets between gold-framed skies
    for (int s = -1; s <= 1; s += 2) {
        skWallPic(s < 0 ? SKD_BANNER : SKD_BANNER2, SK_FRONT, s * 1.5f, 2.1f, 0.75f, 1.5f, 0.05f);
        BEAM(s * 1.5f - 0.44f, 2.85f, Z1 - 0.11f, s * 1.5f + 0.44f, 2.91f, Z1 - 0.03f, GOLD, 0.5f);
        picture(s < 0 ? SKD_PIC1 : SKD_PIC2, SK_FRONT, s * 2.75f, 2.1f, 1.05f, 1.05f, GOLD);
    }
    geode(1.6f, 0, 301.6f, PI_, 0x9a60f0, 1.5f); crystals(2.35f, 0, 301.62f, 0x3a80e0, 0xf0f8ff, 1.3f, 3);
    crate(-1.75f, 0, 301.62f, PI_ + 0.08f, 26, 18, 18, 0x6e5080, 0xf0c868); starJar(-1.75f, 18 * SK_V, 301.62f, 0xffe080, 0.9f, 2); meteorite(-2.55f, 0, 301.6f, 1.3f);
    for (int k = 0; k < 4; k++) moonLamp(CL[k][0], CL[k][1], CL[k][2]);
    // the orrery's still parts: rod, sun, rings
    BEAM(OX - 0.03f, OY + 0.1f, OZ - 0.03f, OX + 0.03f, H, OZ + 0.03f, GOLD, 0.5f); BEAM(OX - 0.16f, H - 0.06f, OZ - 0.16f, OX + 0.16f, H, OZ + 0.16f, GOLD, 0.5f);
    skBegin(12, 12, 12);
    { int l = skInk(0xffc848, 0xfff4b0, SK_CAP | SK_GLOWS); skBox(2, 0, 2, 10, 12, 10, l); skBox(0, 2, 2, 12, 10, 10, l); skBox(2, 2, 0, 10, 10, 12, l); }
    skPutAt(OX, OY, OZ, 0.4f, 0.95f, 6, 6, 6);
    for (int r = 0; r < 2; r++) {
        skBegin(48, 1, 48); int g = skTint(0xe8bc58, SK_BRASS); skTubeY(24, 24, 23.4f, 23.4f, 0, 1, g); skTubeY(24, 24, 21, 21, 0, 1, 0);
        skTilt(r ? 0.12f : -0.1f, r ? -0.1f : 0.08f); skPutAt(OX, OY, OZ, 0.3f, r ? 1.15f : 0.7f, 24, 0.5f, 24);
    }
}
static void liveCelestial(void) {
    for (int k = 0; k < 4; k++) lampGlow(CL[k][0] + 0.05f, CL[k][1] + 0.38f, CL[k][2], 0.26f, 0.27f, 0.44f);
    lampGlow(OX, OY, OZ, 0.5f, 0.38f, 0.14f);
    static const float PC[5][4] = { { 0.42f, 1, 0.55f, 0.35f }, { 0.58f, 0.45f, 0.75f, 1 }, { 0.76f, 0.5f, 0.95f, 0.6f }, { 0.95f, 0.95f, 0.8f, 0.55f }, { 1.12f, 0.75f,
        0.55f, 1 } };
    for (int k = 0; k < 5; k++) {
        float a = FR * (0.022f - k * 0.0036f) + k * 1.9f, r = PC[k][0];
        ember(OX + r * cosf(a), OY + 0.08f * sinf(a + k), OZ + r * sinf(a), 0.035f + 0.012f * (k % 3), PC[k][1], PC[k][2], PC[k][3]);
        if (k == 3) ember(OX + r * cosf(a) + 0.09f * cosf(FR * 0.09f), OY + 0.08f * sinf(a + k), OZ + r * sinf(a) + 0.09f * sinf(FR * 0.09f), 0.012f, 0.9f, 0.9f, 1);
    }
    pane(SK_WEST, 297.75f, 299.25f, 1.7f, 2.9f, 0.03f, 0.10f, 0.09f, 0.26f);
    for (int k = 0; k < 9; k++) {
        float tw = 0.5f + 0.5f * sinf(FR * 0.05f + k * 1.7f);
        ember(X0 + 0.05f, 1.8f + 1.0f * hf(k * 3), 297.85f + 1.3f * hf(k * 5 + 1), 0.012f + 0.008f * (k % 3 == 0), 0.6f + 0.4f * tw, 0.65f + 0.35f * tw, 1);
    }
    float t = fmodf(FR * 0.006f, 1.6f);                                                             // a shooting star past the window
    if (t < 0.5f) for (int k = 0; k < 4; k++) ember(X0 + 0.05f, 2.8f - (t - k * 0.02f) * 1.5f, 297.9f + (t - k * 0.02f) * 2.2f, 0.016f - k * 0.003f, 1 - k * 0.2f,
        1 - k * 0.15f, 1);
    for (int k = 0; k < 8; k++) {
        float q = fmodf(FR * 0.004f + hf(k * 3), 1), a = k * 2.4f + q * 3;
        spark(4.4f + 0.3f * cosf(a) * (1 - q * 0.5f), 1.0f + 0.8f * q, 301.32f + 0.3f * sinf(a) * (1 - q * 0.5f), 0.11f * sinf(q * (float)M_PI), 0.8f, 0.85f, 1);
    }
    for (int k = 0; k < 4; k++) {
        float q = 0.5f + 0.5f * sinf(FR * 0.04f + k * 2.2f); spark(-3.0f + 6 * hf(k * 9 + 1), 1.5f + 1.0f * hf(k * 4), Z0 + 0.45f, 0.14f * q * q, 0.9f, 0.9f, 1);
    }
}

// ===================================================================
//  The room, baked once
// ===================================================================
static void (*const ROOMS[5])(void) = { roomHaven, roomCrimson, roomFrost, roomFungal, roomCelestial };
static void (*const LIVE[5])(void)  = { liveHaven, liveCrimson, liveFrost, liveFungal, liveCelestial };
#define ROOM_QUADS 16200                               // the biggest (Fungal) is 15,900
#define SLICE_QUADS 1500                               // built per frame while the screen is black
static MeshLayer LAYER;
static int  layerKey = -1;                             // what LAYER holds
static int  part;                                      // where the next slice starts, 0 = nothing begun
static bool entered;                                   // you just walked in: look if it's still right
#define ROOM_WAIT 120                                  // no memory to build it for this many frames: show the Shop without its things
static int  waited;
void shopRoomsInit(void) { skTilesInit(); meshLayerReserve(&LAYER, ROOM_QUADS); }
void shopRoomEnter(void) { entered = true; part = 0; waited = 0; }
bool shopRoomReady(void) { return !entered || waited >= ROOM_WAIT; }
void shopRoomBuild(int world, const C3State* s) {
    static int key;
    S = s; FR = s ? s->frame : 0;
    if (world < 0 || world > 4) world = 0;
    if (!entered && (layerKey < 0 || layerKey / 16 != world)) shopRoomEnter();                         // (co-op: the world changed around you)
    if (entered) {                                     // only built again if the world changed since last time, or the daylight in the windows
        if (!part) key = world * 16 + (world == 0 || world == 2 ? (int)(dayOf(s) * 5.0f + 0.5f) : 0);
        if (key == layerKey) entered = false;
        else {
            lightW = world; lightS = s; WD = world == 2 ? 0.045f : 0;
            if (!part && !skOpen(world, stillLight)) { if (waited < ROOM_WAIT) waited++; return; }   // (no memory: tries again next frame)
            meshLayerBegin(298.0f, part > 0);
            skSlice(part, SLICE_QUADS);
            ROOMS[world]();
            part = skSliceEnd();
            if (part) { meshLayerPause(); return; }
            layerKey = meshLayerEnd(&LAYER) ? key : world * 16 + 15;
            skClose();
            entered = false;
        }
    }
    meshLayerShow(&LAYER);
    LIVE[world]();
}
