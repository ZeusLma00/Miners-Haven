// The town's buildings (see bldg3d.h). Every building is made in its own space: a = to the right of
// someone facing its front, y = up, d = out toward them (the front wall is at d = 0, the back at -depth).
#include "bldg3d.h"
#include "c3parts.h"
#include "mesh3d.h"
#include "tex3d.h"
#include "boards3d.h"
#include <math.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265f
#endif
#define PI ((float)M_PI)
#define PXU 32.0f                           // atlas pixels per world unit

enum { HAVEN, CRIMSON, FROST, FUNGAL, CELESTIAL };
static int W;                               // the world being built
static const BLook* L;
static bool night;

// ===================================================================
//  The kit
// ===================================================================
typedef struct { float m[9], t[3]; } Xf;     // world = m * p + t
static Xf X, stack[8];
static int sp;
static void push(void) { if (sp < 8) stack[sp] = X; sp++; }
static void pop(void)  { sp--; if (sp < 8) X = stack[sp]; }
static void apply(const float p[3], float o[3]) { for (int i = 0; i < 3; i++) o[i] = X.m[i * 3] * p[0] + X.m[i * 3 + 1] * p[1] + X.m[i * 3 + 2] * p[2] + X.t[i]; }
static void move(float a, float y, float d) { float p[3] = { a, y, d }, o[3]; apply(p, o); memcpy(X.t, o, sizeof o); }
static void turn(int axis, float ang) {
    int i = (axis + 1) % 3, j = (axis + 2) % 3;
    float c = cosf(ang), s = sinf(ang);
    for (int r = 0; r < 3; r++) { float u = X.m[r * 3 + i], v = X.m[r * 3 + j]; X.m[r * 3 + i] = u * c + v * s; X.m[r * 3 + j] = v * c - u * s; }
}
static void at(float a, float y, float d, float yaw) { push(); move(a, y, d); if (yaw != 0) turn(1, yaw); }     // ... pop()

// What the next quads look like
static float TN[3] = { 1, 1, 1 };            // tint
static float SH = 1.0f;                      // extra shade
static bool  TINY;                           // small things: left out at Low detail
static bool  GL;                             // lights itself (the tint is its color)
static bool  GROUND = true;                  // darker toward the ground
static bool  SOLID;                          // part of a closed box: not drawn while it faces away from the camera
static const float* OUTW;                   // ...and which way it looks, before X (NULL: as its corners go round)
static float LAMP;                           // > 0: under a lantern, at night it shows by that light instead
static void tint(float r, float g, float b) { TN[0] = r / 255; TN[1] = g / 255; TN[2] = b / 255; }
static void tintc(const uint8_t c[3]) { tint(c[0], c[1], c[2]); }
static void plain(void) { TN[0] = TN[1] = TN[2] = 1; SH = 1; GL = false; }
static float hf(int n) { unsigned k = (unsigned)n * 2654435761u + 977; k ^= k >> 15; k *= 2246822519u; k ^= k >> 13; return (float)(k % 10000) / 10000.0f; }

static void put(const float w[4][3], const float uv[4][2], const float c[4][3], float n[3]) {
    if (!SOLID) { meshQuadC(TEX_BLDG, w, uv, c); return; }
    if (OUTW) {                               // (a beam's corners don't always go round the same way)
        float d = 0;
        for (int i = 0; i < 3; i++) d += n[i] * (X.m[i * 3] * OUTW[0] + X.m[i * 3 + 1] * OUTW[1] + X.m[i * 3 + 2] * OUTW[2]);
        if (d < 0) for (int i = 0; i < 3; i++) n[i] = -n[i];
    }
    meshQuadOut(TEX_BLDG, w, uv, c, n);
}
// Four corners (top left, top right, bottom right, bottom left, seen from outside) + where each is in the atlas (pixels)
static void quadUV(const float p[4][3], const float px[4][2]) {
    float w[4][3], uv[4][2], c[4][3], n[3], e1[3], e2[3];
    if (TINY && c3Detail == C3_DETAIL_LOW) return;
    for (int i = 0; i < 4; i++) {
        apply(p[i], w[i]);
        uv[i][0] = px[i][0] / BLDG_ATLAS; uv[i][1] = 1.0f - px[i][1] / BLDG_ATLAS;
    }
    if (GL) { for (int i = 0; i < 4; i++) memcpy(c[i], TN, sizeof TN); meshQuadC(TEX_BLDG, w, uv, c); return; }
    for (int k = 0; k < 3; k++) { e1[k] = w[2][k] - w[0][k]; e2[k] = w[3][k] - w[1][k]; }                      // (diagonals: triangles work too)
    n[0] = e2[1] * e1[2] - e2[2] * e1[1]; n[1] = e2[2] * e1[0] - e2[0] * e1[2]; n[2] = e2[0] * e1[1] - e2[1] * e1[0];
    float len = n[0] * n[0] + n[1] * n[1] + n[2] * n[2];
    if (len < 1e-12f) return;
    len = 1.0f / len;
    float x2 = n[0] * n[0] * len, y2 = n[1] * n[1] * len, z2 = n[2] * n[2] * len;
    float s = x2 * (n[0] > 0 ? 0.96f : 0.78f) + y2 * (n[1] > 0 ? 1.06f : 0.52f) + z2 * (n[2] > 0 ? 0.80f : 0.93f);
    s *= SH;
    if (LAMP > 0 && night) {
        for (int k = 0; k < 3; k++) c[0][k] = TN[k] * s * LAMP * (0.42f + 0.58f * L->glow[k] / 255.0f);
        for (int i = 1; i < 4; i++) memcpy(c[i], c[0], sizeof c[0]);
        put(w, uv, c, n);
        return;
    }
    for (int i = 0; i < 4; i++) {
        float g = !GROUND || w[i][1] > 0.9f ? 1.0f : 0.70f + 0.333f * (w[i][1] > 0 ? w[i][1] : 0);
        c3pLight(w[i][0], w[i][1], w[i][2], s * g, c[i]);
        for (int k = 0; k < 3; k++) c[i][k] *= TN[k];
    }
    put(w, uv, c, n);
}
#define IN 0.03f                             // stay off the neighbouring tile
static void quadT(int t, const float p[4][3], float x0, float y0, float x1, float y1) {      // pixels inside tile t
    const BTile* T = &BLDG_TILE[t];
    float a = T->x + x0 + IN, b = T->y + y0 + IN, c = T->x + x1 - IN, d = T->y + y1 - IN;
    float px[4][2] = { { a, b }, { c, b }, { c, d }, { a, d } };
    quadUV(p, px);
}
static void whole(int t, const float p[4][3]) { quadT(t, p, 0, 0, BLDG_TILE[t].w, BLDG_TILE[t].h); }

// A flat surface covered with a repeating tile: from o along U (length lu) and down V (length lv), both unit
// vectors. (uo, vo): where in the tile it starts, in units. Cut wherever the tile repeats.
static void surf(int t, const float o[3], const float U[3], const float V[3], float lu, float lv, float uo, float vo) {
    float tw = BLDG_TILE[t].w / PXU, th = BLDG_TILE[t].h / PXU;
    uo -= floorf(uo / tw) * tw; vo -= floorf(vo / th) * th;
    if (uo > tw - 0.02f) uo = 0;
    if (vo > th - 0.02f) vo = 0;
    float v = 0, vv = vo;
    while (v < lv - 0.001f) {
        float dv = th - vv < lv - v ? th - vv : lv - v, u = 0, uu = uo;
        while (u < lu - 0.001f) {
            float du = tw - uu < lu - u ? tw - uu : lu - u, p[4][3];
            for (int k = 0; k < 3; k++) {
                p[0][k] = o[k] + U[k] * u + V[k] * v; p[1][k] = p[0][k] + U[k] * du;
                p[2][k] = p[1][k] + V[k] * dv; p[3][k] = p[0][k] + V[k] * dv;
            }
            quadT(t, p, uu * PXU, vv * PXU, (uu + du) * PXU, (vv + dv) * PXU);
            u += du; uu = 0;
        }
        v += dv; vv = 0;
    }
}
enum { FF = 1, FB = 2, FR = 4, FL = 8, FT = 16, FD = 32, SIDES = FF | FB | FR | FL, NOBACK = FF | FR | FL | FT, STD = SIDES | FT, ALLF = 63 };
static void beamU(int t, const float p[3], const float q[3], float w, float h, const float up[3], int faces);
// A box with a repeating tile, lined up with the wall behind it (the tile's place follows a and y)
static void boxM(int t, float a0, float y0, float d0, float a1, float y1, float d1, int faces) {
    static const float R[3] = { 1, 0, 0 }, L_[3] = { -1, 0, 0 }, D[3] = { 0, -1, 0 }, O[3] = { 0, 0, 1 }, B[3] = { 0, 0, -1 };
    float w = a1 - a0, h = y1 - y0, dd = d1 - d0, vo = -y1;
    if (t >= BT_BEAM && t <= BT_FRIEZE && h > 0.6f && w < 0.55f && dd < 0.55f) {             // a post: the grain runs up it (and far fewer quads)
        float p[3] = { (a0 + a1) * 0.5f, y0, (d0 + d1) * 0.5f }, q[3] = { p[0], y1, p[2] }, up[3] = { 0, 0, 1 };
        beamU(t, p, q, w, dd, up, (faces & FR ? 1 : 0) | (faces & FL ? 2 : 0) | (faces & FF ? 4 : 0) | (faces & FB ? 8 : 0) | (faces & FD ? 16 : 0) | (faces & FT ? 32 : 0));
        return;
    }
    SOLID = true;
    if (faces & FF) { float o[3] = { a0, y1, d1 }; surf(t, o, R, D, w, h, a0, vo); }
    if (faces & FB) { float o[3] = { a1, y1, d0 }; surf(t, o, L_, D, w, h, -a1, vo); }
    if (faces & FR) { float o[3] = { a1, y1, d1 }; surf(t, o, B, D, dd, h, -d1, vo); }
    if (faces & FL) { float o[3] = { a0, y1, d0 }; surf(t, o, O, D, dd, h, d0, vo); }
    if (faces & FT) { float o[3] = { a0, y1, d0 }; surf(t, o, R, O, w, dd, a0, d0); }
    if (faces & FD) { float o[3] = { a0, y0, d1 }; surf(t, o, R, B, w, dd, a0, d1); }
    SOLID = false;
}
// A box where every face shows the whole tile (crates, color boxes...)
static void boxW(int t, float a0, float y0, float d0, float a1, float y1, float d1, int faces) {
    const float P[6][4][3] = {
        { { a0, y1, d1 }, { a1, y1, d1 }, { a1, y0, d1 }, { a0, y0, d1 } }, { { a1, y1, d0 }, { a0, y1, d0 }, { a0, y0, d0 }, { a1, y0, d0 } },
        { { a1, y1, d1 }, { a1, y1, d0 }, { a1, y0, d0 }, { a1, y0, d1 } }, { { a0, y1, d0 }, { a0, y1, d1 }, { a0, y0, d1 }, { a0, y0, d0 } },
        { { a0, y1, d0 }, { a1, y1, d0 }, { a1, y1, d1 }, { a0, y1, d1 } }, { { a0, y0, d1 }, { a1, y0, d1 }, { a1, y0, d0 }, { a0, y0, d0 } } };
    SOLID = true;
    for (int f = 0; f < 6; f++) if (faces & (1 << f)) whole(t, P[f]);
    SOLID = false;
}
static void cbox(const uint8_t c[3], float a0, float y0, float d0, float a1, float y1, float d1, int faces) { tintc(c); boxW(BT_PLAIN, a0, y0, d0, a1, y1, d1, faces); plain(); }
static void cboxRGB(int r, int g, int b, float a0, float y0, float d0, float a1, float y1, float d1, int faces) { tint(r, g, b); boxW(BT_PLAIN, a0, y0, d0, a1, y1, d1, faces); plain(); }
// Something that shines on its own: always (day too) or only at night (a dull version of itself by day)
static void gboxc(const uint8_t c[3], float k, bool always, float a0, float y0, float d0, float a1, float y1, float d1, int faces) {
    if (always || night) { tintc(c); for (int i = 0; i < 3; i++) TN[i] *= k; GL = true; boxW(BT_WHITE, a0, y0, d0, a1, y1, d1, faces); }
    else { tint(110 + c[0] * 0.5f, 110 + c[1] * 0.5f, 110 + c[2] * 0.5f); boxW(BT_PLAIN, a0, y0, d0, a1, y1, d1, faces); }
    plain();
}
// A beam from p to q, w wide and h high, the grain running along it. up = which way its top looks (roughly)
static void beamU(int t, const float p[3], const float q[3], float w, float h, const float up[3], int faces) {
    float D[3], S[3], U[3], len = 0;
    for (int k = 0; k < 3; k++) { D[k] = q[k] - p[k]; len += D[k] * D[k]; }
    len = sqrtf(len);
    if (len < 0.001f) return;
    for (int k = 0; k < 3; k++) D[k] /= len;
    S[0] = D[1] * up[2] - D[2] * up[1]; S[1] = D[2] * up[0] - D[0] * up[2]; S[2] = D[0] * up[1] - D[1] * up[0];
    float sl = sqrtf(S[0] * S[0] + S[1] * S[1] + S[2] * S[2]);
    for (int k = 0; k < 3; k++) S[k] /= sl;
    U[0] = S[1] * D[2] - S[2] * D[1]; U[1] = S[2] * D[0] - S[0] * D[2]; U[2] = S[0] * D[1] - S[1] * D[0];
    float hw = w * 0.5f, hh = h * 0.5f, th = BLDG_TILE[t].h, tw = BLDG_TILE[t].w, off = hf((int)(p[0] * 91 + p[1] * 57 + p[2] * 33)) * tw * 0.5f;
    float hpx = h * PXU < th ? h * PXU : th, wpx = w * PXU < th ? w * PXU : th;
    if (t == BT_TRIM || t == BT_FRIEZE) hpx = wpx = th;
    SOLID = true;
    for (float s = 0; s < len - 0.001f;) {
        float e = s + (tw - off) / PXU;
        if (e > len) e = len;
        float x0 = off, x1 = off + (e - s) * PXU;
        for (int f = 0; f < 4; f++) {                          // right side, left side, top, bottom
            if (!(faces & (1 << f))) continue;
            float o1[3], o2[3];                                // the face's upper and lower edge, off the axis
            for (int k = 0; k < 3; k++) {
                float a = f == 0 ? S[k] * hw : f == 1 ? -S[k] * hw : f == 2 ? U[k] * hh : -U[k] * hh;
                float b = f < 2 ? U[k] * hh : S[k] * hw;
                float sg = f == 0 ? 1 : f == 1 ? 1 : f == 2 ? -1 : 1;
                o1[k] = a + b * sg; o2[k] = a - b * sg;
            }
            float P[4][3], bpx = f < 2 ? hpx : wpx;
            bool flip = f == 0 || f == 2 ? false : true;       // keep the corners' order right for the shading
            for (int k = 0; k < 3; k++) {
                float A = p[k] + D[k] * s, Bk = p[k] + D[k] * e;
                if (flip) { float tt = A; A = Bk; Bk = tt; }
                P[0][k] = A + o1[k]; P[1][k] = Bk + o1[k]; P[2][k] = Bk + o2[k]; P[3][k] = A + o2[k];
            }
            float out[3];
            for (int k = 0; k < 3; k++) out[k] = f == 0 ? S[k] : f == 1 ? -S[k] : f == 2 ? U[k] : -U[k];
            OUTW = out;
            quadT(t, P, x0, 0, x1, bpx);
            OUTW = NULL;
        }
        off = 0; s = e;
    }
    for (int f = 0; f < 2; f++) {                              // the ends
        if (!(faces & (16 << f))) continue;
        float P[4][3], sg = f ? 1.0f : -1.0f;
        const float* c = f ? q : p;
        for (int k = 0; k < 3; k++) {
            P[0][k] = c[k] - S[k] * hw * sg + U[k] * hh; P[1][k] = c[k] + S[k] * hw * sg + U[k] * hh;
            P[2][k] = c[k] + S[k] * hw * sg - U[k] * hh; P[3][k] = c[k] - S[k] * hw * sg - U[k] * hh;
        }
        float out[3] = { D[0] * sg, D[1] * sg, D[2] * sg };
        OUTW = out;
        quadT(t, P, 0, 0, wpx < 8 ? wpx : 8, hpx < 8 ? hpx : 8);
        OUTW = NULL;
    }
    SOLID = false;
}
static void beam(int t, float a0, float y0, float d0, float a1, float y1, float d1, float w, float h) {
    float p[3] = { a0, y0, d0 }, q[3] = { a1, y1, d1 }, up[3] = { 0, 1, 0 };
    if (fabsf(a1 - a0) + fabsf(d1 - d0) < 0.01f) { up[1] = 0; up[2] = 1; }         // upright: its "top" looks forward
    beamU(t, p, q, w, h, up, 63);
}
static void beamF(int t, float a0, float y0, float a1, float y1, float d, float w, float h) {   // flat against the front wall at d: w across it, h out of it
    float p[3] = { a0, y0, d + h * 0.5f }, q[3] = { a1, y1, d + h * 0.5f }, up[3] = { 0, 0, 1 };
    beamU(t, p, q, w, h, up, 1 | 2 | 4);
}

// Turned things (towers, domes, barrels, columns): the outline r(y) swept round, n flat sides.
// The tile goes round rep times; its height is spread over the outline.
typedef struct { float r, y; } RY;
static void lathe(int t, float a, float y, float d, const RY* o, int k, int n, float rep, float sq, float turn0) {
    const BTile* T = &BLDG_TILE[t];
    float len = 0, run = 0;
    for (int i = 1; i < k; i++) len += sqrtf((o[i].r - o[i - 1].r) * (o[i].r - o[i - 1].r) + (o[i].y - o[i - 1].y) * (o[i].y - o[i - 1].y));
    float sy = len * PXU <= T->h ? PXU : T->h / len;           // short: true size; long: stretched over the whole tile
    if (t < BT_DOOR) sy = PXU;                                 // 64 x 64 tiles repeat instead
    for (int i = 1; i < k; i++) {
        float l = sqrtf((o[i].r - o[i - 1].r) * (o[i].r - o[i - 1].r) + (o[i].y - o[i - 1].y) * (o[i].y - o[i - 1].y));
        float v0 = run * sy, v1 = (run + l) * sy;
        if (t < BT_DOOR) { v0 = fmodf(v0, T->h); v1 = v0 + l * sy; if (v1 > T->h) { v0 = v1 > T->h + 8 ? 0 : T->h - l * sy; v1 = v0 + l * sy; } }
        if (v0 < 0) v0 = 0;
        if (v1 > T->h) v1 = T->h;
        run += l;
        for (int s = 0; s < n; s++) {                          // seen from outside, the side goes left to right
            float g0 = turn0 + s * 2 * PI / n, g1 = turn0 + (s + 1) * 2 * PI / n;
            float c0 = sinf(g0), z0 = cosf(g0) * sq, c1 = sinf(g1), z1 = cosf(g1) * sq;
            float u0 = fmodf(s * rep / n, 1.0f) * T->w, u1 = u0 + rep / n * T->w;
            if (u1 > T->w) { u0 -= u1 - T->w; u1 = T->w; if (u0 < 0) u0 = 0; }
            float p[4][3] = { { a + c0 * o[i - 1].r, y + o[i - 1].y, d + z0 * o[i - 1].r }, { a + c1 * o[i - 1].r, y + o[i - 1].y, d + z1 * o[i - 1].r },
                              { a + c1 * o[i].r, y + o[i].y, d + z1 * o[i].r }, { a + c0 * o[i].r, y + o[i].y, d + z0 * o[i].r } };
            quadT(t, p, u0, v0, u1, v1);
        }
    }
}
static void disc(int t, float a, float y, float d, float r, int n, float sq, bool up) {     // a flat lid
    const BTile* T = &BLDG_TILE[t];
    float h = (T->w < T->h ? T->w : T->h) * 0.5f, k = r * PXU < h ? r * PXU : h;
    for (int s = 0; s < n; s += 2) {
        float g[3], p[4][3] = { { a, y, d } }, px[4][2] = { { T->x + h, T->y + h } };
        for (int i = 0; i < 3; i++) {
            g[i] = (up ? s + i : s + 2 - i) * 2 * PI / n;
            p[i + 1][0] = a + sinf(g[i]) * r; p[i + 1][1] = y; p[i + 1][2] = d + cosf(g[i]) * r * sq;
            px[i + 1][0] = T->x + h + sinf(g[i]) * (k - 0.1f); px[i + 1][1] = T->y + h + cosf(g[i]) * (k - 0.1f);
        }
        quadUV(p, px);
    }
}
static void nearOnly(bool on) { TINY = on; meshStaticLod(on ? MESH_ST_NEAR : MESH_ST_ALL); }          // too small to see from across the plaza

// ===================================================================
//  Roofs
// ===================================================================
// The outline of a pitched roof, from the ridge (t = 0) to the eave (t = 1): bell > 1 sweeps out at the bottom
typedef struct { float hw, ye, yr, bell; } Pitch;
static float pitchY(const Pitch* p, float t) { return p->yr - (p->yr - p->ye) * (1 - powf(1 - t, p->bell)); }
// Two slopes of shingles, the ridge along d from db to df over a = ac. Every course is a real step.
static void roofPitch(int t, const Pitch* P, float ac, float db, float df, int rows) {
    float len = df - db;
    for (int side = 0; side < 2; side++) {
        float sg = side ? -1.0f : 1.0f;
        for (int i = 0; i < rows; i++) {
            float t0 = (float)i / rows, t1 = (float)(i + 1) / rows, a0 = P->hw * t0, a1 = P->hw * t1, y0 = pitchY(P, t0), y1 = pitchY(P, t1);
            float sl = sqrtf((a1 - a0) * (a1 - a0) + (y1 - y0) * (y1 - y0)), na = (y0 - y1) / sl, ny = (a1 - a0) / sl, lift = 0.07f;
            float at0 = ac + sg * a0, at1 = ac + sg * (a1 + na * lift), yt1 = y1 + ny * lift, vpx = (i % 4) * 16.0f, uo = hf(i * 7 + side) * 1.0f;
            for (float u = 0; u < len - 0.001f;) {
                float uu = fmodf(uo + u, 2.0f), du = 2.0f - uu < len - u ? 2.0f - uu : len - u;
                if (du < 0.01f) { u += du + 0.001f; continue; }
                float s0 = side ? db + u : df - u, s1 = side ? db + u + du : df - u - du;
                float p[4][3] = { { at0, y0, s0 }, { at0, y0, s1 }, { at1, yt1, s1 }, { at1, yt1, s0 } };
                quadT(t, p, uu * PXU, vpx, (uu + du) * PXU, vpx + 16);
                u += du;
            }
            float q[4][3] = { { at1, yt1, side ? db : df }, { at1, yt1, side ? df : db }, { ac + sg * a1, y1 - 0.02f, side ? df : db }, { ac + sg * a1, y1 - 0.02f, side ? db : df } };
            SH = 0.5f; quadT(t, q, 2, vpx + 12, 62, vpx + 14); SH = 1;                       // the course's thickness
        }
        // boards under the eaves
        float ta = 0.72f, ya = pitchY(P, ta) - 0.1f, aa = P->hw * ta;
        float p[4][3] = { { ac + sg * P->hw, P->ye - 0.06f, side ? df : db }, { ac + sg * P->hw, P->ye - 0.06f, side ? db : df }, { ac + sg * aa, ya, side ? db : df }, { ac + sg * aa, ya, side ? df : db } };
        SH = 0.8f; quadT(BT_INNER, p, 0, 0, 64, 24); SH = 1;
    }
}
// The wall in the gable, under the roof line, as wide as hw at the bottom (facing +d at front, else -d)
static void gable(int t, const Pitch* P, float ac, float hw, float d, int rows, bool front) {
    float te = hw / P->hw;
    for (int i = 0; i < rows; i++) {
        float t0 = te * i / rows, t1 = te * (i + 1) / rows, w0 = P->hw * t0, w1 = P->hw * t1, y0 = pitchY(P, t0) - 0.03f, y1 = pitchY(P, t1) - 0.03f, h = y0 - y1;
        float sg = front ? 1.0f : -1.0f, vv = -y0 - floorf(-y0 / 2) * 2;
        if (vv + h > 2) vv = 2 - h;
        for (float u = -w0; u < w0 - 0.001f;) {                // the middle, cut into tiles
            float uu = u - floorf(u / 2) * 2, du = 2 - uu < w0 - u ? 2 - uu : w0 - u;
            if (du < 0.01f) { u += 0.01f; continue; }
            float p[4][3] = { { ac + sg * u, y0, d }, { ac + sg * (u + du), y0, d }, { ac + sg * (u + du), y1, d }, { ac + sg * u, y1, d } };
            quadT(t, p, uu * PXU, vv * PXU, (uu + du) * PXU, (vv + h) * PXU);
            u += du;
        }
        for (int s = 0; s < 2; s++) {                          // the two slanted ends
            float w = w1 - w0, u0 = hf(i + s * 13) * (2 - w);
            float p[4][3];
            const BTile* T = &BLDG_TILE[t];
            float px[4][2] = { { T->x + u0 * PXU, T->y + vv * PXU }, { T->x + u0 * PXU, T->y + vv * PXU }, { T->x + (u0 + w) * PXU, T->y + (vv + h) * PXU - IN }, { T->x + u0 * PXU, T->y + (vv + h) * PXU - IN } };
            float in = sg * w0, out = sg * w1;
            if (s) { in = -in; out = -out; }
            float A[3] = { ac + in, y0, d }, B[3] = { ac + out, y1, d }, C[3] = { ac + in, y1, d };
            if (s == 0) { memcpy(p[0], A, 12); memcpy(p[1], A, 12); memcpy(p[2], B, 12); memcpy(p[3], C, 12); }
            else { memcpy(p[0], A, 12); memcpy(p[1], A, 12); memcpy(p[2], C, 12); memcpy(p[3], B, 12); float tx = px[2][0]; px[2][0] = px[3][0]; px[3][0] = tx; }
            quadUV(p, px);
        }
    }
}
// Carved boards along the gable's edge, with a finial
static void barge(int t, const Pitch* P, float ac, float d, int n, float w) {
    for (int s = 0; s < 2; s++)
        for (int i = 0; i < n; i++) {
            float t0 = (float)i / n, t1 = (float)(i + 1) / n, sg = s ? -1.0f : 1.0f;
            beamF(t, ac + sg * P->hw * t0, pitchY(P, t0) + 0.02f, ac + sg * (P->hw * t1 + 0.04f), pitchY(P, t1) + 0.0f, d, w, 0.1f);
        }
}
static void ridge(int t, float ac, float y, float db, float df, float w) { beam(t, ac, y, db, ac, y, df, w, w * 0.8f); }

// A hipped roof (four slopes) over a rectangle hw x hd round (ac, dc), up to a smaller rectangle
static void roofHip(int t, float ac, float dc, float hw, float hd, float y0, float tw, float td, float y1, int rows, float bell) {
    for (int side = 0; side < 4; side++) {
        push(); move(ac, 0, dc); turn(1, side * PI * 0.5f);
        float w0 = side & 1 ? hd : hw, e0 = side & 1 ? hw : hd, w1 = side & 1 ? td : tw, e1 = side & 1 ? tw : td;
        for (int i = 0; i < rows; i++) {
            float t0 = (float)i / rows, t1 = (float)(i + 1) / rows;                              // 0 = top
            float f0 = 1 - powf(1 - t0, bell), f1 = 1 - powf(1 - t1, bell);
            float a0 = w1 + (w0 - w1) * t0, a1 = w1 + (w0 - w1) * t1, o0 = e1 + (e0 - e1) * t0, o1 = e1 + (e0 - e1) * t1;
            float ya = y1 + (y0 - y1) * f0, yb = y1 + (y0 - y1) * f1 + 0.05f, v = (i % 4) * 16.0f;
            int n = (int)ceilf(a1 * 2 / 1.9f);
            for (int k = 0; k < n; k++) {
                float k0 = -1 + 2.0f * k / n, k1 = -1 + 2.0f * (k + 1) / n, px = a1 * 2 / n * PXU;
                float p[4][3] = { { a0 * k0, ya, o0 }, { a0 * k1, ya, o0 }, { a1 * k1, yb, o1 + 0.03f }, { a1 * k0, yb, o1 + 0.03f } };
                if (px > 64) px = 64;
                quadT(t, p, 0, v, px, v + 16);
            }
            float q[4][3] = { { -a1, yb, o1 + 0.03f }, { a1, yb, o1 + 0.03f }, { a1, yb - 0.08f, o1 }, { -a1, yb - 0.08f, o1 } };
            SH = 0.5f; quadT(t, q, 2, v + 12, 62, v + 14); SH = 1;
        }
        pop();
    }
}
// A mushroom cap: a glossy dome with gills underneath and white spots
static void cap(int t, float a, float y, float d, float ra, float h, float sq, int n, int spots, int seed, bool lit) {
    RY o[7];
    int R = n >= 14 ? 5 : 3, G = n >= 14 ? n * 2 : n;           // (small ones have fewer rings and gills)
    for (int i = 0; i <= R; i++) { float g = (float)i / R * PI * 0.5f; o[i].r = ra * sinf(g); o[i].y = h * (0.12f + 0.88f * cosf(g)); }
    o[R + 1].r = ra * 0.97f; o[R + 1].y = -0.04f * ra;                                           // the rim curls under
    lathe(t, a, y, d, o, R + 2, n, n / 4 > 0 ? n / 4.0f : 1, sq, 0);
    // gills: a shallow cone, alternating light and dark
    for (int s = 0; s < G; s++) {
        float g0 = s * 2 * PI / G, g1 = (s + 1) * 2 * PI / G, r0 = ra * 0.96f, r1 = ra * 0.25f;
        float p[4][3] = { { a + sinf(g1) * r0, y + o[R + 1].y, d + cosf(g1) * r0 * sq }, { a + sinf(g0) * r0, y + o[R + 1].y, d + cosf(g0) * r0 * sq },
                          { a + sinf(g0) * r1, y + h * 0.16f, d + cosf(g0) * r1 * sq }, { a + sinf(g1) * r1, y + h * 0.16f, d + cosf(g1) * r1 * sq } };
        if (lit && night) { tint(L->glow[0] * (s & 1 ? 0.8f : 0.55f), L->glow[1] * (s & 1 ? 0.8f : 0.55f), L->glow[2] * (s & 1 ? 0.8f : 0.55f)); GL = true; whole(BT_WHITE, p); }
        else { tintc(L->plaster); SH = s & 1 ? 1.7f : 1.15f; whole(BT_PLAIN, p); }
        plain();
    }
    for (int i = 0; i < spots; i++) {                          // spots: little raised pads that follow the dome
        float g = (0.16f + 0.72f * hf(seed + i * 3)) * PI * 0.5f, b = (i + 0.6f * hf(seed + i * 3 + 1)) * 2 * PI / spots * (i & 1 ? 1 : 1) + (i % 3) * 0.4f;
        float r = ra * (0.07f + 0.075f * hf(seed + i * 3 + 2)), sg = sinf(g), cg = cosf(g);
        float c[3] = { a + ra * sg * sinf(b), y + h * (0.12f + 0.88f * cg), d + ra * sg * cosf(b) * sq };
        float nn[3] = { sg * sinf(b) / ra, cg / h, sg * cosf(b) / (ra * sq) };
        push(); move(c[0], c[1], c[2]);
        turn(1, atan2f(nn[0], nn[2])); turn(0, atan2f(sqrtf(nn[0] * nn[0] + nn[2] * nn[2]), nn[1]));
        tint(252, 244, 228); GROUND = false;
        RY s[2] = { { r * 0.72f, 0.07f }, { r * 1.04f, -0.03f } };
        lathe(BT_PLAIN, 0, 0, 0, s, 2, 6, 1, 1, 0); disc(BT_WHITE, 0, 0.07f, 0, r * 0.72f, 6, 1, true);
        plain(); GROUND = true;
        pop();
    }
}
static void cone(int t, float a, float y, float d, float r, float h, float bell, int n, float lean) {   // witch-hat roof, courses of tiles; its tip leans
    const int K = 7;
    for (int i = 0; i < K; i++) {
        float t0 = (float)i / K, t1 = (float)(i + 1) / K, r0 = r * powf(t0, bell), r1 = r * powf(t1, bell) + 0.05f, y0 = y + h * (1 - t0), y1 = y + h * (1 - t1);
        float l0 = lean * (1 - t0) * (1 - t0), l1 = lean * (1 - t1) * (1 - t1), v = (i % 4) * 16.0f;
        for (int s = 0; s < n; s++) {
            float g0 = s * 2 * PI / n, g1 = (s + 1) * 2 * PI / n, wpx = 2 * r1 * sinf(PI / n) * PXU;
            if (wpx > 64) wpx = 64;
            float u = (float)((s * 24) % 64);
            if (u + wpx > 64) u = 64 - wpx;
            float p[4][3] = { { a + sinf(g0) * r0 + l0, y0, d + cosf(g0) * r0 }, { a + sinf(g1) * r0 + l0, y0, d + cosf(g1) * r0 },
                              { a + sinf(g1) * r1 + l1, y1, d + cosf(g1) * r1 }, { a + sinf(g0) * r1 + l1, y1, d + cosf(g0) * r1 } };
            quadT(t, p, u, v, u + wpx, v + 16);
            float q[4][3]; memcpy(q[0], p[3], 12); memcpy(q[1], p[2], 12);
            for (int k = 0; k < 2; k++) { float g = k ? g0 : g1; q[2 + k][0] = a + sinf(g) * (r1 - 0.06f) + l1; q[2 + k][1] = y1 - 0.05f; q[2 + k][2] = d + cosf(g) * (r1 - 0.06f); }
            SH = 0.5f; quadT(t, q, u, v + 12, u + wpx, v + 14); SH = 1;
        }
    }
}

// ===================================================================
//  Fittings
// ===================================================================
static void icicle(float a, float y, float d, float len) {
    float w = 0.05f + len * 0.06f;
    static const float K[4][2] = { { -1, 0.7f }, { 1, 0.7f }, { 0, -1 }, { -1, 0.7f } };          // three sides
    tint(206, 232, 255); SH = 1.05f;
    for (int i = 0; i < 3; i++) {
        float p[4][3] = { { a + w * K[i][0], y, d + w * K[i][1] }, { a + w * K[i + 1][0], y, d + w * K[i + 1][1] }, { a, y - len, d }, { a, y - len, d } };
        quadT(BT_PLAIN, p, 1, 1, 14, 13);
    }
    plain();
}
static void icicles(float a0, float a1, float y, float d, int n, float max, int seed) {
    for (int i = 0; i < n; i++) icicle(a0 + (a1 - a0) * (i + 0.2f + 0.6f * hf(seed + i)) / n, y, d, max * (0.3f + 0.7f * hf(seed + i + 50)));
}
// Thick snow lying on a pitched roof, its lower edge uneven (Frost)
static void snowPitch(const Pitch* P, float ac, float db, float df, int cols, float reach, int seed) {
    const int R = 4;
    for (int side = 0; side < 2; side++) {
        float sg = side ? -1.0f : 1.0f;
        for (int c = 0; c < cols; c++) {
            float d0 = db + (df - db) * c / cols, d1 = db + (df - db) * (c + 1) / cols, te = reach * (0.74f + 0.36f * hf(seed + c + side * 31)), th = 0.13f + 0.07f * hf(seed + c * 5 + side);
            if (te > 1.0f) te = 1.0f;
            float pa = ac, py = P->yr + th, l0 = side ? d0 : d1, l1 = side ? d1 : d0;
            for (int i = 1; i <= R; i++) {
                float t = te * i / R, a = ac + sg * (P->hw * t + th * 0.7f), y = pitchY(P, t) + th * 0.8f;
                float p[4][3] = { { pa, py, l0 }, { pa, py, l1 }, { a, y, l1 }, { a, y, l0 } };
                quadT(BT_COVER, p, (c * 17) % 40, (i - 1) * 16, (c * 17) % 40 + 24, i * 16);
                pa = a; py = y;
            }
            float ea = ac + sg * P->hw * te, ey = pitchY(P, te) + 0.02f;
            float q[4][3] = { { pa, py, l0 }, { pa, py, l1 }, { ea, ey, l1 }, { ea, ey, l0 } };                          // the snow's edge
            SH = 0.84f; quadT(BT_COVER, q, 0, 0, 24, 5); SH = 1;
            for (int e = 0; e < 2; e++) {                      // its sides, where it's higher than its neighbour (or at the gable)
                float dd = e ? d1 : d0, t0 = e ? te * 0.55f : te * 0.6f;
                if (c == (e ? cols - 1 : 0)) t0 = 0;
                float a0 = ac + sg * P->hw * t0, y0 = pitchY(P, t0);
                float s[4][3] = { { a0 + sg * th * 0.7f, y0 + th, dd }, { pa, py, dd }, { ea, ey, dd }, { a0, y0, dd } };
                if ((e == 1) != (sg > 0)) { float tmp[3]; memcpy(tmp, s[0], 12); memcpy(s[0], s[1], 12); memcpy(s[1], tmp, 12); memcpy(tmp, s[2], 12); memcpy(s[2], s[3], 12); memcpy(s[3], tmp, 12); }
                SH = 0.9f; quadT(BT_COVER, s, 0, 0, 30, 5); SH = 1;
            }
        }
    }
}
static void snowOn(float a0, float y, float d0, float a1, float d1, float th) {                 // a pillow of snow on a flat top
    boxW(BT_COVER, a0 - 0.03f, y, d0 - 0.03f, a1 + 0.03f, y + th * 0.6f, d1 + 0.03f, STD);
    boxW(BT_COVER, a0 + 0.05f, y + th * 0.6f, d0 + 0.05f, a1 - 0.05f, y + th, d1 - 0.05f, STD);
}
static void topping(float a0, float y, float d0, float a1, float d1) {                          // what this world leaves on ledges
    if (W == FROST) snowOn(a0, y, d0, a1, d1, 0.13f);
    else if (W == FUNGAL) boxM(BT_COVER, a0 - 0.02f, y - 0.03f, d0, a1 + 0.02f, y + 0.045f, d1 + 0.02f, STD);
    else if (W == CELESTIAL) boxW(BT_TRIM, a0, y, d0, a1, y + 0.04f, d1 + 0.02f, STD);
}
static void lantern(float a, float y, float d, bool alch) {    // hangs from (a, y)
    const uint8_t* g = alch ? L->glowA : L->glow;
    static const uint8_t IRON[3] = { 58, 54, 62 };
    const uint8_t* fr = W == HAVEN || W == FROST ? IRON : L->trim;
    cbox(fr, a - 0.015f, y - 0.14f, d - 0.015f, a + 0.015f, y, d + 0.015f, FF | FR | FL);
    cbox(fr, a - 0.11f, y - 0.2f, d - 0.11f, a + 0.11f, y - 0.14f, d + 0.11f, ALLF);
    gboxc(g, 1.0f, false, a - 0.075f, y - 0.42f, d - 0.075f, a + 0.075f, y - 0.2f, d + 0.075f, SIDES);
    nearOnly(true);
    for (int k = 0; k < 4; k++) { float x = k & 1 ? 0.08f : -0.08f, z = k & 2 ? 0.08f : -0.08f; cbox(fr, a + x - 0.014f, y - 0.42f, d + z - 0.014f, a + x + 0.014f, y - 0.2f, d + z + 0.014f, k & 1 ? FF | FR : FF | FL); }
    nearOnly(false);
    cbox(fr, a - 0.1f, y - 0.47f, d - 0.1f, a + 0.1f, y - 0.42f, d + 0.1f, SIDES | FD);
}
static void bracketLantern(float a, float y, float d, float out, bool alch) {                  // on an iron arm out of the front wall
    static const uint8_t IRON[3] = { 58, 54, 62 };
    cbox(IRON, a - 0.02f, y, d, a + 0.02f, y + 0.04f, d + out + 0.03f, ALLF);
    beam(BT_TRIM, a, y - 0.22f, d, a, y, d + out * 0.6f, 0.03f, 0.03f);
    lantern(a, y, d + out, alch);
}
static void sign(int t, float a, float y, float d, float r, bool twoSided) {                   // a round plaque facing out
    float p[4][3] = { { a - r, y + r, d }, { a + r, y + r, d }, { a + r, y - r, d }, { a - r, y - r, d } };
    SH = 1.06f; whole(t, p);
    if (twoSided) { float q[4][3] = { { a + r, y + r, d - 0.06f }, { a - r, y + r, d - 0.06f }, { a - r, y - r, d - 0.06f }, { a + r, y - r, d - 0.06f } }; whole(t, q); }
    SH = 1;
    RY o[2] = { { r * 0.99f, 0.03f }, { r * 0.99f, -0.03f } };
    push(); move(a, y, d - 0.03f); turn(0, PI * 0.5f); tintc(L->trim); SH = 0.8f; lathe(BT_PLAIN, 0, 0, 0, o, 2, 12, 1, 1, 0); plain(); pop();
}
static void hangingSign(int t, float a, float y, float d, float r) {                           // sticks out of the wall, seen along the street
    beam(BT_TRIM, a, y, d - 0.05f, a, y, d + r * 2 + 0.25f, 0.05f, 0.05f);
    beam(BT_TRIM, a, y - 0.4f, d, a, y - 0.02f, d + 0.42f, 0.04f, 0.04f);
    for (int k = 0; k < 2; k++) cbox(L->trim, a - 0.012f, y - 0.16f, d + 0.2f + r * (0.5f + k), a + 0.012f, y, d + 0.224f + r * (0.5f + k), SIDES);
    push(); move(a, y - 0.1f - r, d + 0.2f + r); turn(1, PI * 0.5f); sign(t, 0, 0, 0.03f, r, true); pop();
}
// A framed window on the front wall. kind 0 house, 1 alchemist; extra: 1 shutters, 2 a flower box
static void window(float a, float y, float d, float w, float h, int kind, int extra) {
    int t = kind ? (night ? BT_WIN_A_LIT : BT_WIN_A) : (night ? BT_WIN_LIT : BT_WIN);
    float hw = w * 0.5f, hh = h * 0.5f, f = 0.09f;
    float p[4][3] = { { a - hw, y + hh, d + 0.015f }, { a + hw, y + hh, d + 0.015f }, { a + hw, y - hh, d + 0.015f }, { a - hw, y - hh, d + 0.015f } };
    if (night) { GL = true; TN[0] = TN[1] = TN[2] = 1; }
    whole(t, p); plain();
    int b = W == CELESTIAL ? BT_TRIM : BT_BEAM;
    boxM(b, a - hw - f, y - hh, d, a - hw, y + hh, d + 0.09f, FF | FR | FL);
    boxM(b, a + hw, y - hh, d, a + hw + f, y + hh, d + 0.09f, FF | FR | FL);
    boxM(b, a - hw - f - 0.03f, y + hh, d, a + hw + f + 0.03f, y + hh + 0.12f, d + 0.12f, NOBACK | FD);
    boxM(BT_BEAM2, a - hw - f - 0.06f, y - hh - 0.1f, d, a + hw + f + 0.06f, y - hh, d + 0.18f, NOBACK | FD);
    if (W == FROST || W == FUNGAL) { topping(a - hw - f, y + hh + 0.12f, d, a + hw + f, d + 0.12f); }
    if (W == FROST) { nearOnly(true); icicles(a - hw, a + hw, y + hh, d + 0.1f, 4, 0.2f, (int)(a * 31 + y * 7)); nearOnly(false); }
    if (extra & 1) for (int s = 0; s < 2; s++) {
        float x0 = s ? a + hw + f + 0.02f : a - hw - f - 0.02f - hw * 0.8f, x1 = x0 + hw * 0.8f;
        tintc(L->clothA); SH = 1.15f; boxW(BT_PLAIN, x0, y - hh, d, x1, y + hh, d + 0.06f, NOBACK); plain();
        nearOnly(true);
        for (int k = 0; k < 4; k++) { tintc(L->clothA); SH = 0.8f; float yy = y - hh + h * (k + 0.5f) / 4; boxW(BT_PLAIN, x0 + 0.05f, yy - h * 0.07f, d + 0.06f, x1 - 0.05f, yy + h * 0.07f, d + 0.075f, FF | FT | FD); plain(); }
        nearOnly(false);
    }
    if (extra & 2) {
        float y0 = y - hh - 0.34f;
        boxM(BT_BEAM2, a - hw - 0.05f, y0, d, a + hw + 0.05f, y0 + 0.2f, d + 0.26f, NOBACK | FD);
        boxM(BT_COVER, a - hw, y0 + 0.2f, d + 0.02f, a + hw, y0 + 0.26f, d + 0.24f, NOBACK);
        static const uint8_t FL_[5][4][3] = { { { 240, 90, 120 }, { 255, 222, 90 }, { 250, 250, 250 }, { 210, 110, 220 } }, { { 255, 130, 40 }, { 255, 90, 40 }, { 255, 190, 60 }, { 200, 50, 40 } },
            { { 200, 40, 50 }, { 220, 60, 60 }, { 236, 246, 255 }, { 200, 40, 50 } }, { { 130, 255, 220 }, { 220, 70, 80 }, { 240, 170, 80 }, { 190, 130, 240 } }, { { 255, 230, 130 }, { 180, 230, 255 }, { 255, 180, 240 }, { 250, 250, 255 } } };
        nearOnly(true);
        int n = (int)(w / 0.15f);
        for (int i = 0; i < n; i++) {
            float x = a - hw + 0.07f + (w - 0.14f) * i / (n - 1), yy = y0 + 0.3f + 0.09f * hf(i + 700), z = d + 0.08f + 0.1f * (i & 1), r = 0.05f;
            const uint8_t* c = FL_[W][(i * 7) % 4];
            cbox(L->leaf, x - 0.03f, y0 + 0.22f, z - 0.03f, x + 0.03f, yy, z + 0.03f, SIDES);
            if (W == CRIMSON || W == CELESTIAL || W == FUNGAL) gboxc(c, 0.95f, false, x - r, yy, z - r, x + r, yy + r * 1.7f, z + r, STD); else cbox(c, x - r, yy, z - r, x + r, yy + r * 1.7f, z + r, STD);
        }
        nearOnly(false);
    }
}
static void door(int t, float a, float y, float d, float w, float h) {                         // arched, in a stone / timber surround, with a step
    float hw = w * 0.5f;
    float p[4][3] = { { a - hw, y + h, d + 0.03f }, { a + hw, y + h, d + 0.03f }, { a + hw, y, d + 0.03f }, { a - hw, y, d + 0.03f } };
    whole(t, p);
    float f = 0.13f, ys = y + h - hw;                          // where the arch starts
    int b = W == CELESTIAL ? BT_TRIM : W == HAVEN || W == FUNGAL ? BT_STONE : BT_BEAM;
    boxM(b, a - hw - f, y, d, a - hw + 0.02f, ys, d + 0.13f, FF | FR | FL);
    boxM(b, a + hw - 0.02f, y, d, a + hw + f, ys, d + 0.13f, FF | FR | FL);
    const int N = 6;
    for (int i = 0; i < N; i++) {                              // the arch, stone by stone
        float g0 = PI - i * PI / N, g1 = PI - (i + 1) * PI / N, r0 = hw - 0.02f, r1 = hw + f, sh = i & 1 ? 1.06f : 0.94f;
        float c0 = cosf(g0), s0 = sinf(g0), c1 = cosf(g1), s1 = sinf(g1), z = d + 0.13f;
        float q[4][3] = { { a + c0 * r1, ys + s0 * r1, z }, { a + c1 * r1, ys + s1 * r1, z }, { a + c1 * r0, ys + s1 * r0, z }, { a + c0 * r0, ys + s0 * r0, z } };
        SH = sh; quadT(b, q, 2, 2, 18, 8);
        float o[4][3] = { { a + c0 * r1, ys + s0 * r1, d }, { a + c1 * r1, ys + s1 * r1, d }, { a + c1 * r1, ys + s1 * r1, z }, { a + c0 * r1, ys + s0 * r1, z } };
        quadT(b, o, 2, 2, 18, 6);
        float n[4][3] = { { a + c0 * r0, ys + s0 * r0, z }, { a + c1 * r0, ys + s1 * r0, z }, { a + c1 * r0, ys + s1 * r0, d }, { a + c0 * r0, ys + s0 * r0, d } };
        SH = 0.8f; quadT(b, n, 2, 2, 18, 6); SH = 1;
    }
    cbox(L->trim, a - 0.09f, ys + hw - 0.02f, d + 0.1f, a + 0.09f, ys + hw + f + 0.07f, d + 0.17f, NOBACK | FD);                 // keystone
    boxM(BT_STONE, a - hw - 0.2f, 0, d, a + hw + 0.2f, y, d + 0.24f, NOBACK);
}
static const RY BARREL[4] = { { 0.21f, 0.62f }, { 0.27f, 0.42f }, { 0.27f, 0.2f }, { 0.21f, 0 } };
static void barrel(float a, float d, float s) {
    push(); move(a, 0, d);
    RY o[4]; for (int i = 0; i < 4; i++) { o[i].r = BARREL[i].r * s; o[i].y = BARREL[i].y * s; }
    lathe(BT_BARREL, 0, 0, 0, o, 4, 8, 1, 1, 0.2f);
    tintc(L->beam2); disc(BT_PLAIN, 0, o[0].y - 0.03f, 0, o[0].r, 8, 1, true); plain();
    pop();
}
static void crate(float a, float y, float d, float s, float yaw) { at(a, y, d, yaw); boxW(BT_CRATE, -s / 2, 0, -s / 2, s / 2, s, s / 2, STD); pop(); }
static void nugget(float a, float y, float d, float s, const uint8_t c[3], int seed) {
    push(); move(a, y, d); turn(1, hf(seed) * 3); turn(0, 0.5f * hf(seed + 1)); turn(2, 0.5f * hf(seed + 2));
    tintc(c); SH = 1.12f; boxW(BT_GEM, -s / 2, -s * 0.35f, -s / 2, s / 2, s * 0.5f, s / 2, STD); plain(); pop();
}
static const uint8_t ORE[5][5][3] = {
    { { 226, 130, 60 }, { 244, 204, 60 }, { 96, 228, 238 }, { 130, 130, 140 }, { 226, 40, 50 } }, { { 255, 120, 40 }, { 200, 40, 50 }, { 90, 80, 96 }, { 255, 200, 70 }, { 180, 60, 90 } },
    { { 150, 226, 255 }, { 220, 240, 255 }, { 90, 150, 240 }, { 180, 200, 230 }, { 120, 240, 230 } }, { { 130, 230, 110 }, { 200, 110, 230 }, { 240, 200, 80 }, { 90, 220, 200 }, { 230, 90, 120 } },
    { { 255, 226, 120 }, { 170, 150, 255 }, { 120, 230, 255 }, { 255, 160, 230 }, { 240, 240, 255 } } };
static void orePile(float a, float y, float d, float w, float dp, int ore, int n, int seed) {
    const uint8_t* c = ORE[W][ore % 5];
    tintc(c); SH = 0.72f; boxW(BT_PLAIN, a - w * 0.42f, y, d - dp * 0.4f, a + w * 0.42f, y + 0.05f, d + dp * 0.4f, STD); plain();
    nearOnly(true);
    for (int i = 0; i < n; i++) nugget(a + (hf(seed + i * 5) - 0.5f) * w * 0.72f, y + 0.07f + 0.07f * hf(seed + i * 5 + 1), d + (hf(seed + i * 5 + 2) - 0.5f) * dp * 0.7f, 0.12f + 0.07f * hf(seed + i * 5 + 3), c, seed + i);
    nearOnly(false);
}
static void bottle(float a, float y, float d, float s, int k) {
    static const uint8_t C[5][3] = { { 240, 90, 130 }, { 110, 230, 130 }, { 110, 150, 255 }, { 255, 200, 80 }, { 210, 120, 255 } };
    gboxc(C[k % 5], 0.95f, false, a - 0.07f * s, y, d - 0.07f * s, a + 0.07f * s, y + 0.15f * s, d + 0.07f * s, NOBACK);
    cboxRGB(226, 232, 240, a - 0.03f * s, y + 0.15f * s, d - 0.03f * s, a + 0.03f * s, y + 0.23f * s, d + 0.03f * s, FF | FR | FL);
    cboxRGB(150, 104, 62, a - 0.035f * s, y + 0.23f * s, d - 0.035f * s, a + 0.035f * s, y + 0.27f * s, d + 0.035f * s, FF | FT);
}
static void column(float a, float d, float y0, float y1, float r) {                            // classical: base, fluted shaft, capital
    boxM(BT_MARBLE, a - r * 1.35f, y0, d - r * 1.35f, a + r * 1.35f, y0 + 0.12f, d + r * 1.35f, STD);
    RY o[3] = { { r * 0.86f, y1 - y0 - 0.2f }, { r * 0.95f, (y1 - y0) * 0.4f }, { r, 0.12f } };
    lathe(BT_COLUMN, a, y0, d, o, 3, 8, 1, 1, PI / 8);
    cbox(L->trim, a - r * 1.05f, y1 - 0.22f, d - r * 1.05f, a + r * 1.05f, y1 - 0.15f, d + r * 1.05f, SIDES | FD);
    boxM(BT_MARBLE, a - r * 1.4f, y1 - 0.15f, d - r * 1.4f, a + r * 1.4f, y1, d + r * 1.4f, SIDES | FD);
}
static void chimney(float a, float d, float y0, float y1, float w) {
    int t = W == CRIMSON ? BT_PLASTER : BT_STONE;
    boxM(t, a - w, y0, d - w, a + w, y1, d + w, SIDES);
    boxM(t, a - w - 0.08f, y1, d - w - 0.08f, a + w + 0.08f, y1 + 0.16f, d + w + 0.08f, ALLF);
    cboxRGB(40, 34, 38, a - w * 0.6f, y1 + 0.16f, d - w * 0.6f, a + w * 0.6f, y1 + 0.17f, d + w * 0.6f, FT);
    for (int k = 0; k < 2; k++) { tintc(W == CRIMSON ? L->plank : L->roofM); boxW(BT_PLAIN, a - w * 0.75f + k * w * 0.85f, y1 + 0.16f, d - 0.1f, a - w * 0.75f + k * w * 0.85f + w * 0.6f, y1 + 0.4f, d + 0.1f, STD); plain(); }
    if (W == CRIMSON) { static const uint8_t E[3] = { 255, 130, 40 }; for (int k = 0; k < 2; k++) gboxc(E, 1, true, a - w * 0.65f + k * w * 0.85f, y1 + 0.4f, d - 0.07f, a - w * 0.65f + k * w * 0.85f + w * 0.4f, y1 + 0.43f, d + 0.07f, FT); }
    if (W == FROST) snowOn(a - w - 0.08f, y1 + 0.16f, d - w - 0.08f, a + w + 0.08f, d + w + 0.08f, 0.1f);
}
static void banner(float a, float y, float d, float w) {
    float h = w * 2;
    float p[4][3] = { { a - w / 2, y, d }, { a + w / 2, y, d }, { a + w / 2, y - h, d + 0.05f }, { a - w / 2, y - h, d + 0.05f } };
    whole(BT_BANNER, p);
    beam(BT_BEAM2, a - w / 2 - 0.06f, y, d, a + w / 2 + 0.06f, y, d, 0.05f, 0.05f);
}
static void strands(float a0, float a1, float y, float d, float len) {                          // vines, chains, icicles: a see-through strip
    int n = (int)ceilf((a1 - a0) / 1.0f);
    for (int i = 0; i < n; i++) {
        float x0 = a0 + (a1 - a0) * i / n, x1 = a0 + (a1 - a0) * (i + 1) / n;
        float p[4][3] = { { x0, y, d }, { x1, y, d }, { x1, y - len, d }, { x0, y - len, d } };
        whole(BT_LEAVES, p);
    }
}
static void spike(float a, float y, float d, float r, float h, const uint8_t c[3], bool glow) {     // a crystal / horn / finial point
    float base = y - (glow ? h * 0.25f : 0);
    for (int i = 0; i < 4; i++) {
        float g0 = i * PI / 2 + 0.785f, g1 = g0 + PI / 2, m = y + h * 0.3f;
        float A[3] = { a + sinf(g0) * r, m, d + cosf(g0) * r }, B[3] = { a + sinf(g1) * r, m, d + cosf(g1) * r }, T[3] = { a, y + h, d }, Bt[3] = { a, base, d };
        float p[4][3], q[4][3];
        memcpy(p[0], T, 12); memcpy(p[1], T, 12); memcpy(p[2], B, 12); memcpy(p[3], A, 12);
        memcpy(q[0], A, 12); memcpy(q[1], B, 12); memcpy(q[2], Bt, 12); memcpy(q[3], Bt, 12);
        for (int k = 0; k < 2; k++) {
            float f = k ? 0.75f : 1.0f - 0.16f * (i & 1);
            tint(c[0] * f, c[1] * f, c[2] * f);
            if (glow && night) GL = true;
            whole(GL ? BT_WHITE : BT_PLAIN, k ? q : p); plain();
        }
    }
}
static void starFinial(float a, float y, float d, float r) {                                   // a gold four-pointed star on a rod
    cbox(L->trim, a - 0.025f, y, d - 0.025f, a + 0.025f, y + r * 1.2f, d + 0.025f, SIDES);
    push(); move(a, y + r * 2.1f, d);
    static const uint8_t G[3] = { 255, 226, 130 };
    for (int k = 0; k < 4; k++) { push(); turn(2, k * PI / 2); spike(0, 0, 0, r * 0.26f, k == 1 || k == 3 ? r * 0.8f : r * 1.1f, G, true); pop(); }
    pop();
}
// The writing on a sign comes from the boards' own texture (boards3d.c)
static void boardSign(int area, float a, float y, float d, float w, float h) {
    float u0, v0, u1, v1, p[4][3] = { { a - w / 2, y + h / 2, d }, { a + w / 2, y + h / 2, d }, { a + w / 2, y - h / 2, d }, { a - w / 2, y - h / 2, d } }, q[4][3], c[4][3];
    boardsUV(area, &u0, &v0, &u1, &v1);
    float uv[4][2] = { { u0, v0 }, { u1, v0 }, { u1, v1 }, { u0, v1 } };
    for (int i = 0; i < 4; i++) {
        apply(p[i], q[i]);
        if (night) c[i][0] = c[i][1] = c[i][2] = 0.82f; else c3pLight(q[i][0], q[i][1], q[i][2], 1.0f, c[i]);
    }
    meshQuadC(TEX_BOARD, q, uv, c);
}
// Striped cloth on a slope, with a scalloped edge hanging down
static void awning(float a0, float a1, float y0, float d0, float y1, float d1) {
    int n = (int)floorf(a1 - a0 + 0.5f);
    float w = (a1 - a0) / n;
    for (int i = 0; i < n; i++) {
        float x0 = a0 + w * i, x1 = x0 + w;
        float p[4][3] = { { x0, y0, d0 }, { x1, y0, d0 }, { x1, y1, d1 }, { x0, y1, d1 } }, q[4][3] = { { x0, y1, d1 }, { x1, y1, d1 }, { x1, y1 - 0.27f, d1 + 0.02f }, { x0, y1 - 0.27f, d1 + 0.02f } };
        SH = 1.04f; quadT(BT_AWNING, p, 0, 0, 32, 24); quadT(BT_AWNING, q, 0, 24, 32, 32); SH = 1;
    }
    for (int k = 0; k < 2; k++) {                              // its sides + the poles that hold it out
        float x = k ? a1 : a0;
        float p[4][3] = { { x, y0, d0 }, { x, y0, d0 }, { x, y1, d1 }, { x, y1, d0 } };
        SH = 0.9f; quadT(BT_AWNING, p, 1, 0, 7, 22); SH = 1;
        beam(BT_BEAM, x, y1 - 0.35f, d0, x, y1 + 0.02f, d1 - 0.04f, 0.05f, 0.05f);
    }
    if (W == FROST) {
        for (int i = 0; i < n; i++) { float th = 0.09f + 0.06f * hf(i + 60), x0 = a0 + w * i, x1 = x0 + w; float p[4][3] = { { x0, y0 + th, d0 }, { x1, y0 + th, d0 }, { x1, y1 + th, d1 - 0.12f }, { x0, y1 + th, d1 - 0.12f } }, q[4][3] = { { x0, y1 + th, d1 - 0.12f }, { x1, y1 + th, d1 - 0.12f }, { x1, y1 + 0.01f, d1 - 0.08f }, { x0, y1 + 0.01f, d1 - 0.08f } };
            quadT(BT_COVER, p, 0, 0, 32, 28); quadT(BT_COVER, q, 0, 0, 32, 5); }
        nearOnly(true); icicles(a0, a1, y1 - 0.02f, d1 + 0.03f, n * 3, 0.36f, 300); nearOnly(false);
    }
}
static void joists(float a0, float a1, float y, float d, int n) {                              // beam ends under an overhang
    for (int i = 0; i < n; i++) { float a = a0 + (a1 - a0) * i / (n - 1); cbox(L->beam, a - 0.07f, y - 0.14f, d - 0.3f, a + 0.07f, y, d + 0.05f, FF | FR | FL | FD); }
}
static void logEnds(float a, float y0, float y1, float d) {                                    // Frost: the logs cross at the corners
    for (float y = y0; y < y1 - 0.3f; y += 0.5f) {
        tintc(L->beam2); SH = 1.05f;
        RY o[2] = { { 0.2f, 0.14f }, { 0.2f, -0.14f } };
        push(); move(a, y + 0.25f, d); turn(0, PI * 0.5f); lathe(BT_PLAIN, 0, 0, 0, o, 2, 6, 1, 1, PI / 6); disc(BT_PLAIN, 0, 0.14f, 0, 0.2f, 6, 1, true); pop();
        tintc(L->beam); push(); move(a, y + 0.25f, d + 0.145f); turn(0, PI * 0.5f); disc(BT_PLAIN, 0, 0, 0, 0.09f, 4, 1, true); pop();
        plain();
    }
}
// A pick (or a drill in the last worlds) standing upright
static void toolProp(float a, float y, float d, float s, const uint8_t c[3]) {
    cbox(L->beam2, a - 0.03f * s, y, d - 0.03f * s, a + 0.03f * s, y + 0.8f * s, d + 0.03f * s, SIDES);
    if (W >= FUNGAL) { cbox(c, a - 0.13f * s, y + 0.5f * s, d - 0.1f * s, a + 0.13f * s, y + 0.74f * s, d + 0.1f * s, STD); push(); move(a, y + 0.7f * s, d); spike(0, 0, 0, 0.12f * s, 0.36f * s, c, false); pop(); return; }
    cbox(c, a - 0.16f * s, y + 0.72f * s, d - 0.05f * s, a + 0.16f * s, y + 0.86f * s, d + 0.05f * s, STD | FD);
    for (int k = -1; k <= 1; k += 2) cbox(c, a + (k > 0 ? 0.16f : -0.32f) * s, y + 0.64f * s, d - 0.035f * s, a + (k > 0 ? 0.32f : -0.16f) * s, y + 0.78f * s, d + 0.035f * s, STD | FD);
}
static void postAt(float a, float d, float y0, float y1) {                                     // a load-bearing post in the world's own way
    if (W == CELESTIAL) { column(a, d, y0, y1, 0.13f); return; }
    if (W == FUNGAL) { RY o[4] = { { 0.13f, y1 - y0 }, { 0.12f, (y1 - y0) * 0.6f }, { 0.15f, (y1 - y0) * 0.2f }, { 0.22f, 0 } }; lathe(BT_STEM, a, y0, d, o, 4, 8, 1, 1, 0); return; }
    if (W == FROST) { RY o[2] = { { 0.15f, y1 - y0 }, { 0.16f, 0 } }; lathe(BT_STEM, a, y0, d, o, 2, 8, 1, 1, PI / 8); boxM(BT_STONE, a - 0.21f, y0, d - 0.21f, a + 0.21f, y0 + 0.25f, d + 0.21f, STD); return; }
    boxM(BT_BEAM, a - 0.11f, y0, d - 0.11f, a + 0.11f, y1, d + 0.11f, SIDES);
    boxM(BT_STONE, a - 0.17f, y0, d - 0.17f, a + 0.17f, y0 + 0.22f, d + 0.17f, STD);
    cbox(L->trim, a - 0.13f, y1 - 0.4f, d - 0.13f, a + 0.13f, y1 - 0.33f, d + 0.13f, SIDES);
    for (int s = -1; s <= 1; s += 2) beam(BT_BEAM, a + s * 0.05f, y1 - 0.55f, d, a + s * 0.5f, y1 - 0.05f, d, 0.09f, 0.09f);      // braces
}

// ===================================================================
//  The Marketplace: an open stall under a wide roof, bins of ore on the counter
// ===================================================================
static void scales(float a, float y, float d) {
    nearOnly(true);
    const uint8_t* c = L->trim;
    cbox(c, a - 0.16f, y, d - 0.12f, a + 0.16f, y + 0.05f, d + 0.12f, STD);
    cbox(c, a - 0.025f, y + 0.05f, d - 0.025f, a + 0.025f, y + 0.62f, d + 0.025f, STD);
    beam(BT_TRIM, a - 0.34f, y + 0.52f, d, a + 0.34f, y + 0.6f, d, 0.035f, 0.035f);
    for (int s = -1; s <= 1; s += 2) {
        float x = a + s * 0.33f, yy = y + 0.56f + s * 0.04f, b = yy - 0.32f;
        for (int k = -1; k <= 1; k += 2) beam(BT_TRIM, x, yy, d, x + k * 0.1f, b, d, 0.012f, 0.012f);
        RY o[2] = { { 0.13f, 0.03f }, { 0.07f, -0.04f } };
        tintc(c); lathe(BT_PLAIN, x, b, d, o, 2, 6, 1, 1, 0); disc(BT_PLAIN, x, b + 0.02f, d, 0.12f, 6, 1, true); plain();
        if (s < 0) nugget(x, b + 0.07f, d, 0.11f, ORE[W][1], 9); else cboxRGB(120, 120, 130, x - 0.05f, b + 0.02f, d - 0.05f, x + 0.05f, b + 0.12f, d + 0.05f, STD);
    }
    nearOnly(false);
}
static void market(void) {
    const float HW = 2.62f, EY = 2.92f;
    int wall = W == CELESTIAL ? BT_PLASTER : BT_PLANK;
    boxM(BT_STONE, -2.72f, 0, -3.95f, 2.72f, 0.16f, 0.2f, STD);                                // plinth
    // the store room behind
    boxM(wall, -HW, 0.16f, -3.85f, HW, EY, -1.75f, FB | FL | FR);
    LAMP = 0.62f;
    boxM(BT_INNER, -HW, 0.16f, -3.85f, HW, EY, -1.75f, FF);
    LAMP = 0;
    boxM(BT_STONE, -HW - 0.05f, 0.16f, -3.9f, HW + 0.05f, 0.62f, -1.72f, FB | FL | FR);
    for (int s = -1; s <= 1; s += 2) {
        for (int k = 0; k < 2; k++) boxM(BT_BEAM, s * HW - 0.09f, 0.16f, k ? -1.84f : -3.92f, s * HW + 0.09f, EY, k ? -1.66f : -3.74f, SIDES);
        beam(BT_BEAM, s * (HW + 0.04f), 2.1f, -3.85f, s * (HW + 0.04f), 2.1f, -1.75f, 0.08f, 0.14f);
        if (W != FROST && W != CELESTIAL) { beam(BT_BEAM, s * (HW + 0.03f), 0.65f, -3.75f, s * (HW + 0.03f), 2.05f, -1.85f, 0.07f, 0.12f); }
        else at(s * HW, 0, -2.8f, s * PI * 0.5f), window(0, 1.55f, 0, 0.7f, 0.8f, 0, 0), pop();
        boxM(wall, s > 0 ? HW - 0.1f : -HW, 0.16f, -1.7f, s > 0 ? HW : -HW + 0.1f, 1.05f, -0.1f, STD);                                // low side walls
        boxM(BT_BEAM2, s * HW - 0.12f + (s > 0 ? 0 : 0.0f), 1.05f, -1.7f, s * HW + 0.12f, 1.13f, -0.1f, STD);
    }
    // shelves at the back, stocked (lit by the lanterns)
    LAMP = 0.8f;
    for (int r = 0; r < 2; r++) {
        float y = 1.42f + r * 0.68f;
        boxM(BT_BEAM2, -2.4f, y - 0.06f, -1.74f, 2.4f, y, -1.36f, FF | FT | FD);
        for (int i = 0; i < 7; i++) {
            float a = -2.05f + i * 0.68f; int k = (i * 5 + r * 3) % 4;
            if (k == 0) crate(a, y, -1.55f, 0.32f, 0);
            else if (k == 1) { tintc(L->clothB); SH = 0.85f; RY o[4] = { { 0.05f, 0.34f }, { 0.13f, 0.26f }, { 0.17f, 0.12f }, { 0.13f, 0 } }; lathe(BT_PLAIN, a, y, -1.55f, o, 4, 6, 1, 1, 0); plain(); }   // a sack
            else if (k == 2) { orePile(a, y, -1.55f, 0.5f, 0.34f, i + r, 3, i * 40 + r * 7); }
            else { nearOnly(true); for (int b = 0; b < 3; b++) bottle(a - 0.16f + b * 0.16f, y, -1.52f, 0.9f, b + i); nearOnly(false); }
        }
    }
    LAMP = 0;
    // the counter
    boxM(W == FROST || W == CELESTIAL ? BT_STONE : BT_PLANK, -2.45f, 0.16f, -0.62f, 2.45f, 1.05f, 0.06f, SIDES);
    for (int i = 0; i < 6; i++) { float a = -2.4f + i * 0.96f; boxM(BT_BEAM, a - 0.06f, 0.16f, 0.06f, a + 0.06f, 0.86f, 0.11f, NOBACK); }
    beamF(BT_FRIEZE, -2.46f, 0.95f, 2.46f, 0.95f, 0.05f, 0.24f, 0.07f);
    LAMP = 0.9f;
    boxM(BT_BEAM2, -2.52f, 1.05f, -0.72f, 2.52f, 1.14f, 0.22f, ALLF);
    for (int i = 0; i < 4; i++) {                                                              // bins of ore, tipped toward you
        push(); move(-1.98f + i * 0.86f, 1.2f, -0.2f); turn(0, 0.32f);
        boxW(BT_CRATE, -0.38f, -0.05f, -0.27f, 0.38f, 0.02f, 0.27f, STD);
        for (int s = 0; s < 4; s++) { if (s < 2) boxM(BT_BEAM2, s ? 0.34f : -0.38f, 0.02f, -0.27f, s ? 0.38f : -0.34f, 0.13f, 0.27f, STD); else boxM(BT_BEAM2, -0.34f, 0.02f, s == 2 ? -0.27f : 0.23f, 0.34f, 0.13f, s == 2 ? -0.23f : 0.27f, STD); }
        orePile(0, 0.02f, 0, 0.8f, 0.58f, i, 6, i * 50 + 11);
        pop();
    }
    scales(1.72f, 1.14f, -0.2f);
    LAMP = 0;
    for (int s = -1; s <= 1; s += 2) postAt(s * 2.56f, 0.02f, 0.16f, EY);
    if (W != FUNGAL) boxM(BT_BEAM, -2.75f, EY - 0.05f, -0.12f, 2.75f, EY + 0.14f, 0.12f, SIDES | FD);
    awning(-2.72f, 2.72f, EY - 0.12f, 0.14f, EY - 0.62f, 1.1f);
    for (int s = -1; s <= 1; s += 2) lantern(s * 2.05f, EY - 0.42f, 0.42f, false);
    barrel(-2.2f, -1.25f, 1.0f); crate(2.2f, 0.16f, -1.3f, 0.5f, 0.3f); crate(2.24f, 0.66f, -1.34f, 0.34f, -0.2f);

    // the roof
    if (W == FUNGAL) {
        for (int s = -1; s <= 1; s += 2) postAt(s * 2.3f, -3.6f, 0.1f, EY + 0.3f);
        cap(BT_ROOF_M, 0, EY - 0.05f, -1.75f, 3.75f, 2.5f, 0.80f, 16, 9, 400, true);
        sign(BT_COIN, 0, EY + 0.42f, 1.32f, 0.5f, true);
        cbox(L->trim, -0.03f, EY + 0.1f, 1.2f, 0.03f, EY + 0.9f, 1.26f, ALLF);
        strands(-2.7f, 2.7f, EY - 0.1f, -0.2f, 0.7f);
        return;
    }
    if (W == CELESTIAL) {                                                                      // a two-tiered pagoda roof, gold on every edge
        roofHip(BT_ROOF_M, 0, -1.85f, 3.1f, 2.5f, EY, 1.5f, 1.0f, EY + 1.15f, 5, 1.7f);
        boxM(BT_PLASTER, -1.3f, EY + 0.9f, -2.65f, 1.3f, EY + 1.55f, -1.05f, SIDES);
        for (int k = -1; k <= 1; k++) { gboxc(L->glow, 0.95f, false, k * 0.8f - 0.2f, EY + 1.18f, -1.05f, k * 0.8f + 0.2f, EY + 1.45f, -1.03f, FF); }
        roofHip(BT_ROOF_M, 0, -1.85f, 1.8f, 1.3f, EY + 1.5f, 0.35f, 0.12f, EY + 2.35f, 4, 1.7f);
        for (int k = 0; k < 4; k++) {
            float sa = k & 1 ? 1 : -1, sd = k & 2 ? 1 : -1;
            for (int i = 0; i < 4; i++) {
                float t0 = i / 4.0f, t1 = (i + 1) / 4.0f;
                for (int tier = 0; tier < 2; tier++) {
                    float hw = tier ? 1.8f : 3.1f, hd = tier ? 1.3f : 2.5f, tw = tier ? 0.35f : 1.5f, td = tier ? 0.12f : 1.0f, y0 = tier ? EY + 1.5f : EY, y1 = tier ? EY + 2.35f : EY + 1.15f;
                    float ya = y1 + (y0 - y1) * (1 - powf(1 - t0, 1.7f)), yb = y1 + (y0 - y1) * (1 - powf(1 - t1, 1.7f));
                    beam(BT_TRIM, sa * (tw + (hw - tw) * t0), ya + 0.07f, -1.85f + sd * (td + (hd - td) * t0), sa * (tw + (hw - tw) * t1), yb + 0.09f, -1.85f + sd * (td + (hd - td) * t1), 0.1f, 0.08f);
                }
            }
            spike(sa * 3.12f, EY + 0.12f, -1.85f + sd * 2.52f, 0.09f, 0.42f, L->trim, false);
        }
        starFinial(0, EY + 2.35f, -1.85f, 0.32f);
        sign(BT_COIN, 0, EY + 0.55f, 0.36f, 0.46f, true);
        return;
    }
    Pitch P = { 2.4f, EY - 0.02f, 4.95f, W == FROST ? 1.0f : 1.3f };
    at(0, 0, -1.86f, PI * 0.5f);                               // the ridge runs along the front: +d here is the building's right
    roofPitch(BT_ROOF_M, &P, 0, -3.05f, 3.05f, 8);
    for (int s = 0; s < 2; s++) gable(BT_PLASTER, &P, 0, 1.98f, s ? HW : -HW, 5, s == 1);
    barge(BT_BEAM2, &P, 0, 3.0f, 5, 0.17f);
    push(); turn(1, PI); barge(BT_BEAM2, &P, 0, 3.0f, 5, 0.17f); pop();
    ridge(W == HAVEN ? BT_BEAM : BT_TRIM, 0, P.yr + 0.05f, -3.12f, 3.12f, 0.16f);
    if (W == FROST) { snowPitch(&P, 0, -3.05f, 3.05f, 9, 0.8f, 20); }
    pop();
    // a gable over the counter with the coin sign
    Pitch G = { 1.05f, 3.5f, 4.75f, 1.2f };
    boxM(BT_PLASTER, -0.82f, EY + 0.1f, -1.2f, 0.82f, pitchY(&G, 0.78f), 0.24f, FF | FL | FR);
    gable(BT_PLASTER, &G, 0, 0.82f, 0.24f, 4, true);
    roofPitch(BT_ROOF_M, &G, 0, -1.6f, 0.5f, 4);
    barge(BT_BEAM2, &G, 0, 0.48f, 3, 0.13f);
    for (int s = -1; s <= 1; s += 2) boxM(BT_BEAM, s * 0.82f - 0.06f, EY + 0.1f, 0.2f, s * 0.82f + 0.06f, 3.75f, 0.3f, FF | FL | FR);
    sign(BT_COIN, 0, 3.78f, 0.33f, 0.44f, false);
    if (W == FROST) { snowPitch(&G, 0, -1.2f, 0.48f, 3, 0.75f, 90); icicles(-2.9f, 2.9f, EY - 0.05f, 0.46f, 16, 0.4f, 200); }
    if (W == CRIMSON) {
        for (int s = -1; s <= 1; s += 2) { push(); move(s * 3.0f, P.yr, -1.86f); turn(2, -s * 0.5f); spike(0, 0, 0, 0.13f, 0.8f, L->trim, false); pop(); }
        for (int i = 0; i < 5; i++) spike(-2.0f + i * 1.0f, P.yr + 0.06f, -1.86f, 0.08f, 0.32f, L->plank, false);
        chimney(-1.7f, -3.1f, 2.8f, 5.5f, 0.32f);
        strands(-2.6f, 2.6f, EY, 0.13f, 0.55f);
        static const uint8_t HOT[3] = { 255, 150, 50 };
        gboxc(HOT, 1, true, 1.95f, 1.14f, 0.02f, 2.25f, 1.2f, 0.12f, STD);
    } else {
        spike(0, G.yr + 0.03f, 0.48f, 0.07f, 0.4f, L->trim, false);
        for (int s = -1; s <= 1; s += 2) spike(s * 3.05f, P.yr + 0.03f, -1.86f, 0.08f, 0.45f, L->trim, false);
    }
    if (W == HAVEN) { strands(-2.7f, -1.7f, EY + 0.1f, 0.15f, 0.6f); chimney(1.8f, -3.0f, 2.9f, 5.35f, 0.26f); }
}

// ===================================================================
//  The Shop: two storeys, tools in the window, the name over the door
// ===================================================================
static void shopFront(int wall) {                              // ground floor's front wall with the open display window
    const float H0 = 0.36f, H1 = 2.72f, A0 = -2.32f, A1 = 0.38f, Y0 = 0.92f, Y1 = 2.2f, IN_ = -0.42f;
    static const float R[3] = { 1, 0, 0 }, D[3] = { 0, -1, 0 };
    float p1[3] = { -2.7f, H1, 0 }, p2[3] = { -2.7f, Y1, 0 }, p3[3] = { A1, Y1, 0 }, p4[3] = { -2.7f, Y0, 0 };
    surf(wall, p1, R, D, 5.4f, H1 - Y1, -2.7f, -H1);
    surf(wall, p2, R, D, A0 + 2.7f, Y1 - Y0, -2.7f, -Y1);
    surf(wall, p3, R, D, 2.7f - A1, Y1 - H0, A1, -Y1);
    surf(wall, p4, R, D, A1 + 2.7f, Y0 - H0, -2.7f, -Y0);
    // the niche: back, sides, floor, top (lit at night)
    float q[5][4][3] = { { { A0, Y1, IN_ }, { A1, Y1, IN_ }, { A1, Y0, IN_ }, { A0, Y0, IN_ } }, { { A0, Y1, 0 }, { A0, Y1, IN_ }, { A0, Y0, IN_ }, { A0, Y0, 0 } }, { { A1, Y1, IN_ }, { A1, Y1, 0 }, { A1, Y0, 0 }, { A1, Y0, IN_ } },
                         { { A0, Y0, IN_ }, { A1, Y0, IN_ }, { A1, Y0, 0 }, { A0, Y0, 0 } }, { { A0, Y1, 0 }, { A1, Y1, 0 }, { A1, Y1, IN_ }, { A0, Y1, IN_ } } };
    for (int i = 0; i < 5; i++) {
        if (night) { GL = true; float k = i == 0 ? 1.15f : 0.85f; TN[0] = L->glow[0] / 255.0f * k; TN[1] = L->glow[1] / 255.0f * k; TN[2] = L->glow[2] / 255.0f * k; quadT(i == 0 ? BT_PLASTER : BT_BEAM2, q[i], 0, 0, i ? 40 : 62, i ? 14 : 40); }
        else { SH = i == 0 ? 0.95f : 0.8f; quadT(BT_INNER, q[i], 0, 0, i ? 40 : 62, i ? 14 : 40); }
        plain();
    }
    static const uint8_t TOOL[5][5][3] = {
        { { 178, 120, 74 }, { 176, 180, 190 }, { 206, 214, 226 }, { 250, 206, 70 }, { 110, 226, 240 } }, { { 200, 80, 60 }, { 120, 110, 130 }, { 255, 160, 60 }, { 206, 128, 70 }, { 160, 40, 50 } },
        { { 150, 220, 255 }, { 200, 230, 255 }, { 110, 170, 230 }, { 236, 246, 255 }, { 90, 130, 220 } }, { { 120, 200, 90 }, { 200, 120, 220 }, { 240, 210, 80 }, { 210, 70, 70 }, { 90, 220, 190 } },
        { { 120, 230, 255 }, { 200, 160, 255 }, { 250, 220, 120 }, { 255, 170, 230 }, { 236, 240, 255 } } };
    for (int i = 0; i < 5; i++) toolProp(A0 + 0.3f + i * 0.525f, Y0 + 0.08f, -0.2f, 1.12f, TOOL[W][i]);
    boxM(BT_BEAM2, A0, Y0, -0.36f, A1, Y0 + 0.08f, -0.04f, FF | FT);
    // its frame
    int b = W == CELESTIAL || W == CRIMSON ? BT_TRIM : BT_BEAM;
    boxM(b, A0 - 0.12f, Y0, -0.02f, A0, Y1, 0.1f, FF | FR | FL); boxM(b, A1, Y0, -0.02f, A1 + 0.12f, Y1, 0.1f, FF | FR | FL);
    boxM(b, A0 - 0.16f, Y1, -0.02f, A1 + 0.16f, Y1 + 0.13f, 0.12f, NOBACK | FD); boxM(BT_BEAM2, A0 - 0.18f, Y0 - 0.12f, -0.02f, A1 + 0.18f, Y0, 0.2f, NOBACK | FD);
    for (int k = 1; k < 3; k++) boxM(b, A0 + (A1 - A0) * k / 3 - 0.03f, Y0, -0.02f, A0 + (A1 - A0) * k / 3 + 0.03f, Y1, 0.05f, FF | FR | FL);
}
static void shopSign(float a, float y, float d) {              // the name board, on chains or brackets
    boxM(BT_BEAM, a - 1.06f, y - 0.55f, d - 0.09f, a + 1.06f, y + 0.55f, d, STD | FD);
    boardSign(SIGN_SHOPFRONT, a, y, d + 0.012f, 2.0f, 1.0f);
    for (int s = -1; s <= 1; s += 2) { cbox(L->trim, a + s * 0.75f - 0.03f, y + 0.55f, d - 0.07f, a + s * 0.75f + 0.03f, y + 0.68f, d - 0.03f, STD); bracketLantern(a + s * 1.22f, y + 0.5f, d - 0.1f, 0.16f, false); }
}
// What stands round the Shop in the rebirth worlds (the moving parts and the forge are shops3d.c's, and so
// are the solid spots: shops3dOutsideSolid)
static void shroom(float a, float d, float stem, float r, int tile, int seed) {
    RY o[4] = { { r * 0.2f, stem + r * 0.2f }, { r * 0.19f, stem * 0.6f }, { r * 0.25f, stem * 0.2f }, { r * 0.36f, 0 } };
    lathe(BT_STEM, a, 0, d, o, 4, 8, 1, 1, 0);
    cap(tile, a, stem, d, r, r * 0.72f, 1, r > 1 ? 14 : 8, r > 1 ? 7 : 4, seed, true);
}
static void ball(float a, float y, float d, float r, int n) {
    RY o[5];
    for (int i = 0; i < 5; i++) { float g = i / 4.0f * PI; o[i].r = r * sinf(g); o[i].y = r * cosf(g); }
    lathe(BT_PLAIN, a, y, d, o, 5, n, 1, 1, 0);
}
static void drift(float a, float d, float r, float h, float sq) {                              // wind-blown snow
    RY o[5] = { { 0, h }, { r * 0.45f, h * 0.86f }, { r * 0.75f, h * 0.45f }, { r * 0.92f, h * 0.15f }, { r, -0.02f } };
    lathe(BT_COVER, a, 0, d, o, 5, 10, 2, sq, 0.3f);
}
static void shopYard(void) {
    if (W == FUNGAL) {
        shroom(-4.4f, -0.3f, 3.4f, 1.5f, BT_ROOF_S, 800); shroom(-5.2f, 0.6f, 1.2f, 0.6f, BT_ROOF_A, 830);
        shroom(3.05f, 0.5f, 1.5f, 0.75f, BT_ROOF_M, 850); shroom(3.4f, 1.1f, 0.75f, 0.42f, BT_ROOF_S, 870);
    } else if (W == FROST) {
        static const uint8_t SNOW[3] = { 246, 250, 255 }, COAL[3] = { 34, 32, 40 }, SCARF[3] = { 206, 52, 58 };
        drift(-1.9f, 0.1f, 1.2f, 0.42f, 0.45f); drift(-0.5f, 0.05f, 0.8f, 0.24f, 0.4f); drift(2.75f, 0.0f, 0.75f, 0.36f, 0.5f);
        push(); move(-4.3f, 0, 1.0f); turn(1, 0.25f);          // the snowman
        tintc(SNOW); ball(0, 0.4f, 0, 0.52f, 10); ball(0, 1.05f, 0, 0.36f, 10); ball(0, 1.56f, 0, 0.26f, 10); plain();
        { RY sc[2] = { { 0.24f, 0.07f }, { 0.27f, -0.07f } }; tintc(SCARF); lathe(BT_PLAIN, 0, 1.33f, 0, sc, 2, 8, 1, 1, 0); plain(); }
        cbox(SCARF, 0.08f, 0.94f, 0.26f, 0.2f, 1.32f, 0.36f, NOBACK | FD);
        { RY b[2] = { { 0.32f, 0.03f }, { 0.32f, 0 } }, h[2] = { { 0.21f, 0.34f }, { 0.2f, 0 } }; tintc(COAL); lathe(BT_PLAIN, 0, 1.74f, 0, b, 2, 8, 1, 1, 0); disc(BT_PLAIN, 0, 1.77f, 0, 0.32f, 8, 1, true); lathe(BT_PLAIN, 0, 1.77f, 0, h, 2, 8, 1, 1, 0); disc(BT_PLAIN, 0, 2.11f, 0, 0.21f, 8, 1, true); plain(); }
        nearOnly(true);
        for (int k = -1; k <= 1; k += 2) cbox(COAL, k * 0.09f - 0.025f, 1.6f, 0.2f, k * 0.09f + 0.025f, 1.65f, 0.26f, NOBACK | FD);
        for (int k = 0; k < 3; k++) cbox(COAL, -0.03f, 0.92f + k * 0.13f, 0.3f, 0.03f, 0.98f + k * 0.13f, 0.38f, NOBACK | FD);
        { static const uint8_t CAR[3] = { 244, 140, 48 }; push(); move(0, 1.55f, 0.2f); turn(0, PI / 2); spike(0, 0, 0, 0.05f, 0.3f, CAR, false); pop(); }
        nearOnly(false);
        for (int k = -1; k <= 1; k += 2) beam(BT_BEAM, k * 0.28f, 1.12f, 0, k * 0.78f, 1.4f, 0.05f, 0.05f, 0.05f);
        push(); move(0.8f, 0.5f, 0.1f); toolProp(0, 0, 0, 1.3f, ORE[2][0]); pop();
        pop();
        push(); move(2.9f, 0, 1.1f);                           // a sled of furs and firewood
        for (int k = -1; k <= 1; k += 2) { beam(BT_TRIM, k * 0.38f, 0.05f, -0.85f, k * 0.38f, 0.05f, 0.75f, 0.06f, 0.07f); beam(BT_TRIM, k * 0.38f, 0.05f, 0.72f, k * 0.38f, 0.38f, 0.98f, 0.06f, 0.07f); }
        beam(BT_BEAM2, -0.42f, 0.38f, 0.97f, 0.42f, 0.38f, 0.97f, 0.06f, 0.06f);
        for (int k = 0; k < 4; k++) boxM(BT_BEAM2, -0.42f + k * 0.215f, 0.17f, -0.82f, -0.23f + k * 0.215f, 0.23f, 0.72f, STD);
        for (int k = 0; k < 5; k++) { push(); move(-0.24f + (k % 3) * 0.24f + (k > 2 ? 0.12f : 0), 0.35f + (k > 2 ? 0.2f : 0), -0.4f); turn(0, PI / 2); RY lg[2] = { { 0.12f, 0.36f }, { 0.12f, -0.36f } }; lathe(BT_STEM, 0, 0, 0, lg, 2, 6, 1, 1, 0); tintc(L->beam2); disc(BT_PLAIN, 0, 0.36f, 0, 0.12f, 6, 1, true); plain(); pop(); }
        for (int k = 0; k < 3; k++) { push(); move(-0.24f + k * 0.24f, 0.37f, 0.35f); turn(0, PI / 2); static const uint8_t FUR[3][3] = { { 236, 232, 226 }, { 158, 120, 88 }, { 120, 92, 74 } }; RY f[4] = { { 0.02f, 0.3f }, { 0.14f, 0.27f }, { 0.14f, -0.27f }, { 0.02f, -0.3f } }; tintc(FUR[k]); lathe(BT_PLAIN, 0, 0, 0, f, 4, 6, 1, 1, 0); plain(); pop(); }
        cbox(SCARF, -0.4f, 0.22f, 0.28f, 0.4f, 0.53f, 0.34f, STD);
        pop();
    } else if (W == CELESTIAL) {                               // a brass telescope on its tripod
        push(); move(3.05f, 0, 1.2f);
        for (int k = 0; k < 3; k++) { float g = k * 2 * PI / 3 + 0.3f; beam(BT_BEAM2, sinf(g) * 0.5f, 0, cosf(g) * 0.5f, sinf(g) * 0.06f, 1.28f, cosf(g) * 0.06f, 0.07f, 0.07f); }
        { RY hub[4] = { { 0.02f, 0.12f }, { 0.11f, 0.06f }, { 0.11f, -0.08f }, { 0.02f, -0.14f } }; tintc(L->trim); lathe(BT_PLAIN, 0, 1.32f, 0, hub, 4, 8, 1, 1, 0); plain(); }
        move(0, 1.5f, 0); turn(1, -0.5f); turn(0, 0.95f);
        { RY tb[9] = { { 0.17f, 0.95f }, { 0.17f, 0.75f }, { 0.13f, 0.73f }, { 0.13f, 0.2f }, { 0.1f, 0.18f }, { 0.1f, -0.42f }, { 0.06f, -0.44f }, { 0.06f, -0.62f }, { 0.085f, -0.66f } }; lathe(BT_TRIM, 0, 0, 0, tb, 9, 8, 1, 1, 0); }
        static const uint8_t LENS[3] = { 150, 226, 255 }; tintc(LENS); disc(BT_WHITE, 0, 0.94f, 0, 0.16f, 8, 1, true); plain();
        pop();
    }
}

static void shop(void) {
    const float J = 0.24f;                                     // how far the upper floor juts out
    int lower = W == CRIMSON ? BT_PLASTER : W == CELESTIAL ? BT_PLASTER : BT_PLANK, upper = W == CRIMSON || W == FROST || W == CELESTIAL ? BT_PLANK : BT_PLASTER;
    boxM(BT_STONE, -2.8f, 0, -4.42f, 2.8f, 0.36f, 0.06f, STD);
    boxM(lower, -2.7f, 0.36f, -4.35f, 2.7f, 2.72f, 0, FB | FL | FR);
    shopFront(lower);
    door(BT_DOOR, 1.65f, 0.3f, 0, 1.1f, 2.05f);
    for (int s = -1; s <= 1; s += 2) {                         // corner posts, a window on each side
        if (W == FUNGAL) { postAt(s * 2.7f, 0.0f, 0, 4.3f); postAt(s * 2.7f, -4.3f, 0, 4.3f); }
        else { boxM(BT_BEAM, s * 2.7f - 0.1f, 0.36f, -0.12f, s * 2.7f + 0.1f, 2.72f, 0.08f, SIDES); boxM(BT_BEAM, s * 2.7f - 0.1f, 0.36f, -4.43f, s * 2.7f + 0.1f, 2.72f, -4.23f, SIDES); }
        at(s * 2.7f, 0, -2.2f, s * PI * 0.5f); window(-0.95f, 1.6f, 0, 0.8f, 0.9f, 0, 0); window(0.95f, 1.6f, 0, 0.8f, 0.9f, 0, 0); pop();
    }
    awning(-2.62f, 0.62f, 2.74f, 0.1f, 2.36f, 0.92f);
    if (W == FUNGAL) {                                         // a hollow stem under one enormous red cap
        boxM(BT_PLASTER, -2.62f, 2.72f, -4.28f, 2.62f, 4.5f, 0.0f, SIDES);
        beamF(BT_FRIEZE, -2.7f, 2.78f, 2.7f, 2.78f, 0.0f, 0.24f, 0.06f);
        window(-1.3f, 3.62f, 0.0f, 0.95f, 0.95f, 0, 1 | 2);
        shopSign(1.42f, 3.55f, 0.46f);
        cap(BT_ROOF_S, 0, 4.2f, -2.1f, 4.0f, 3.5f, 0.82f, 16, 10, 500, true);
        // a dormer with a cap of its own, and a chimney
        boxM(BT_PLASTER, -0.62f, 5.0f, -0.6f, 0.62f, 6.2f, 1.02f, FF | FL | FR);
        window(0, 5.62f, 1.02f, 0.72f, 0.72f, 0, 0);
        cap(BT_ROOF_S, 0, 6.1f, 0.3f, 1.05f, 0.85f, 1.0f, 10, 6, 540, false);
        chimney(1.9f, -3.0f, 5.4f, 7.7f, 0.28f);
        strands(-2.6f, 2.6f, 4.45f, 0.05f, 0.9f);
        for (int k = 0; k < 4; k++) { float x = k < 2 ? -2.75f : 2.75f, z = -0.7f - k * 0.7f; push(); move(x, 1.2f + 0.7f * (k % 3), z); cap(BT_ROOF_M, 0, 0, 0, 0.3f, 0.2f, 1, 6, 0, 560, true); pop(); }      // bracket fungus on the walls
        return;
    }
    // the upper floor
    joists(-2.6f, 2.6f, 2.72f, J, 9);
    boxM(upper, -2.85f, 2.72f, -4.45f, 2.85f, 4.66f, J, ALLF & ~FT);
    int b = W == CELESTIAL ? BT_TRIM : BT_BEAM;
    if (W != FROST) {
        beamF(b, -2.9f, 2.8f, 2.9f, 2.8f, J, 0.18f, 0.08f); beamF(b, -2.9f, 4.58f, 2.9f, 4.58f, J, 0.16f, 0.08f);
        static const float PX[4] = { -2.78f, -2.2f, 0.3f, 2.78f };
        for (int i = 0; i < 4; i++) beamF(b, PX[i], 2.86f, PX[i], 4.52f, J, 0.16f, 0.07f);
        if (W == HAVEN) { beamF(b, 0.36f, 4.5f, 1.5f, 2.9f, J, 0.13f, 0.05f); beamF(b, 2.72f, 4.5f, 1.6f, 2.9f, J, 0.13f, 0.05f); }
        for (int s = -1; s <= 1; s += 2) {                     // and its sides
            at(s * 2.85f, 0, -2.1f, s * PI * 0.5f);
            beamF(b, -2.35f, 2.8f, 2.35f, 2.8f, 0, 0.18f, 0.07f); beamF(b, -2.35f, 4.58f, 2.35f, 4.58f, 0, 0.16f, 0.07f);
            for (int i = 0; i < 4; i++) beamF(b, -2.27f + i * 1.513f, 2.86f, -2.27f + i * 1.513f, 4.52f, 0, 0.15f, 0.06f);
            if (W != CELESTIAL) { beamF(b, -2.2f, 2.9f, -0.84f, 4.5f, 0, 0.12f, 0.045f); beamF(b, 2.2f, 2.9f, 0.84f, 4.5f, 0, 0.12f, 0.045f); }
            window(0, 3.7f, 0, 0.8f, 0.9f, 0, W == HAVEN ? 1 : 0);
            pop();
        }
    } else {
        for (int s = -1; s <= 1; s += 2) { logEnds(s * 2.72f, 0.36f, 4.6f, J + 0.02f); at(s * 2.85f, 0, -2.1f, s * PI * 0.5f); window(0, 3.7f, 0, 0.9f, 0.9f, 0, 1); pop(); }
    }
    window(-0.95f, 3.74f, J, 1.05f, 0.98f, 0, W == CRIMSON ? 0 : 1 | 2);
    shopSign(1.55f, 3.56f, J + 0.3f);
    hangingSign(BT_EMBLEM, -2.62f, 4.42f, J, 0.42f);

    if (W == CELESTIAL) {                                      // a sweeping star-tiled roof that carries a dome
        roofHip(BT_ROOF_S, 0, -2.1f, 3.35f, 2.85f, 4.62f, 1.25f, 1.25f, 6.0f, 6, 1.8f);
        for (int k = 0; k < 4; k++) for (int i = 0; i < 4; i++) {
            float sa = k & 1 ? 1 : -1, sd = k & 2 ? 1 : -1, t0 = i / 4.0f, t1 = (i + 1) / 4.0f;
            beam(BT_TRIM, sa * (1.25f + 2.1f * t0), 4.62f + 1.38f * powf(1 - t0, 1.8f) + 0.07f, -2.1f + sd * (1.25f + 1.6f * t0), sa * (1.25f + 2.1f * t1), 4.62f + 1.38f * powf(1 - t1, 1.8f) + 0.1f, -2.1f + sd * (1.25f + 1.6f * t1), 0.11f, 0.08f);
        }
        RY dr[2] = { { 1.12f, 0.62f }, { 1.12f, -0.1f } }, dm[7], bd[2] = { { 1.26f, 0.12f }, { 1.26f, 0 } };
        lathe(BT_COLUMN, 0, 6.0f, -2.1f, dr, 2, 12, 3, 1, PI / 12);
        for (int i = 0; i < 6; i++) { float g = i * PI / 12; push(); move(0, 6.3f, -2.1f); turn(1, g * 4); gboxc(L->glow, 0.95f, false, -0.13f, -0.2f, 1.06f, 0.13f, 0.2f, 1.1f, FF); pop(); }
        lathe(BT_TRIM, 0, 6.58f, -2.1f, bd, 2, 12, 2, 1, PI / 12);
        for (int i = 0; i < 7; i++) { float g = i / 6.0f * PI * 0.5f; dm[i].r = 1.2f * sinf(g) * (1 + 0.12f * sinf(g * 2)); dm[i].y = 1.25f * cosf(g); }
        lathe(BT_ROOF_S, 0, 6.68f, -2.1f, dm, 7, 12, 3, 1, PI / 12);
        starFinial(0, 7.9f, -2.1f, 0.36f);
        for (int k = 0; k < 4; k++) starFinial(k & 1 ? 3.32f : -3.32f, 4.72f, k & 2 ? 0.72f : -4.92f, 0.15f);
        return;
    }
    // a steep gable roof facing the plaza
    Pitch P = { 3.38f, 4.42f, 7.55f, W == FROST ? 1.0f : 1.32f };
    roofPitch(BT_ROOF_S, &P, 0, -4.85f, 0.72f, 10);
    gable(upper, &P, 0, 2.85f, J, 7, true); gable(upper, &P, 0, 2.85f, -4.45f, 7, false);
    barge(BT_BEAM2, &P, 0, 0.68f, 7, 0.2f);
    push(); move(0, 0, -4.13f); turn(1, PI); barge(BT_BEAM2, &P, 0, 0.68f, 7, 0.2f); pop();
    ridge(W == CRIMSON ? BT_TRIM : BT_BEAM, 0, P.yr + 0.06f, -4.95f, 0.82f, 0.18f);
    window(0, 5.5f, J, 0.72f, 0.8f, 0, 0);
    if (W != FROST) { beamF(BT_BEAM, -1.5f, 4.98f, 1.5f, 4.98f, J, 0.13f, 0.06f); beamF(BT_BEAM, 0, 6.05f, 0, 7.2f, J, 0.13f, 0.06f); for (int s = -1; s <= 1; s += 2) beamF(BT_BEAM, s * 0.55f, 5.0f, s * 1.15f, 5.75f, J, 0.12f, 0.05f); }
    spike(0, P.yr + 0.1f, 0.72f, 0.1f, 0.62f, L->trim, false);
    for (int s = 0; s < 2; s++) {                              // a dormer on each slope
        float sg = s ? -1.0f : 1.0f;
        Pitch D = { 0.72f, 5.62f, 6.5f, 1.15f };
        at(sg * 1.1f, 0, -2.4f, sg * PI * 0.5f);
        boxM(upper, -0.5f, 5.0f, -0.6f, 0.5f, 5.82f, 1.0f, FF | FL | FR); gable(upper, &D, 0, 0.5f, 1.0f, 3, true);
        roofPitch(BT_ROOF_S, &D, 0, -0.7f, 1.22f, 3); barge(BT_BEAM2, &D, 0, 1.2f, 2, 0.12f);
        window(0, 5.42f, 1.0f, 0.55f, 0.6f, 0, 0);
        if (W == FROST) snowPitch(&D, 0, -0.5f, 1.2f, 3, 0.8f, 130 + s);
        pop();
    }
    if (W == CRIMSON) {
        chimney(-3.3f, -2.9f, 0, 7.4f, 0.5f);                  // the forge's stack stands beside the house (shops3d.c shops3dOutsideSolid)
        for (int k = 0; k < 4; k++) cbox(L->trim, -3.84f, 1.4f + k * 1.7f, -3.44f, -2.76f, 1.52f + k * 1.7f, -2.36f, SIDES);
        gboxc(L->glow, 1.1f, true, -3.55f, 0.5f, -2.41f, -3.05f, 1.05f, -2.38f, FF);           // its fire door
        for (int k = 0; k < 4; k++) cbox(L->beam, -3.52f + k * 0.14f, 0.48f, -2.38f, -3.48f + k * 0.14f, 1.07f, -2.35f, NOBACK);
        for (int i = 0; i < 7; i++) spike(0, P.yr + 0.12f, 0.1f - i * 0.75f, 0.08f, 0.36f, L->plank, false);
        strands(-2.7f, 2.7f, 2.7f, J + 0.03f, 0.55f);
        for (int s = -1; s <= 1; s += 2) banner(s * 2.0f, 5.45f - 0.35f, J + 0.1f, 0.0f + 0.42f);
    } else chimney(-1.75f, -3.3f, 4.6f, 7.9f, 0.34f);
    if (W == FROST) {
        snowPitch(&P, 0, -4.85f, 0.72f, 8, 0.86f, 10);
        icicles(-2.8f, 2.8f, 2.72f, J + 0.04f, 14, 0.4f, 230);
        for (int s = -1; s <= 1; s += 2) { at(s * 3.42f, 0, -2.1f, s * PI * 0.5f); icicles(-2.6f, 2.6f, 4.42f, 0, 12, 0.5f, 260 + s); pop(); }
        for (int s = -1; s <= 1; s += 2) for (int k = 0; k < 3; k++) beam(BT_BEAM2, s * (0.05f + k * 0.16f), 6.5f + k * 0.05f, J + 0.12f, s * (0.2f + k * 0.2f), 6.72f + k * 0.03f, J + 0.2f, 0.05f, 0.05f);       // antlers
    }
    if (W == HAVEN) {                                          // goods by the wall
        barrel(-3.12f, -0.55f, 1.05f); toolProp(-3.2f, 0.3f, -0.6f, 1.0f, L->trim); toolProp(-3.02f, 0.25f, -0.5f, 1.0f, L->stone);
        crate(-3.12f, 0, -1.25f, 0.55f, 0.15f); strands(1.9f, 2.9f, 4.6f, J + 0.12f, 0.9f);
    }
}

// ===================================================================
//  The Alchemist: a round tower and a crooked hut, a cauldron under the porch
// ===================================================================
static void alchemist(void) {
    const float TA = -1.12f, TD = -1.5f, R = 1.28f, AP = 1.28f * 0.9239f;                      // the tower: middle, radius, to its flat front
    int tw = W == CRIMSON ? BT_PLASTER : W == FROST ? BT_MARBLE : W == CELESTIAL ? BT_MARBLE : BT_PLASTER, hut = W == HAVEN ? BT_PLASTER : W == CELESTIAL ? BT_PLASTER : BT_PLANK;
    // the hut
    boxM(BT_STONE, -0.6f, 0, -3.95f, 2.45f, 0.4f, -1.02f, STD);
    boxM(hut, -0.6f, 0.4f, -3.9f, 2.36f, 2.62f, -1.08f, SIDES);
    for (int k = 0; k < 2; k++) boxM(BT_BEAM, 2.28f, 0.4f, k ? -1.2f : -3.98f, 2.45f, 2.62f, k ? -1.0f : -3.78f, SIDES);
    if (W == HAVEN) { at(2.36f, 0, -2.5f, PI * 0.5f); beamF(BT_BEAM, -1.3f, 1.35f, 1.3f, 1.35f, 0, 0.14f, 0.07f); beamF(BT_BEAM, -1.25f, 0.45f, -0.5f, 1.3f, 0, 0.12f, 0.05f); beamF(BT_BEAM, 1.25f, 0.45f, 0.5f, 1.3f, 0, 0.12f, 0.05f); pop(); }
    at(2.36f, 0, -2.5f, PI * 0.5f); window(0, 1.85f, 0, 0.7f, 0.7f, 1, W == HAVEN ? 1 : 0); pop();
    LAMP = 0.6f;
    door(BT_DOOR_A, 0.72f, 0.3f, -1.08f, 0.98f, 1.9f);
    LAMP = 0;
    // the tower
    if (W == FUNGAL) { RY o[5] = { { 1.02f, 4.3f }, { 0.98f, 3.0f }, { 1.12f, 1.5f }, { 1.3f, 0.5f }, { 1.42f, 0 } }; lathe(BT_STEM, TA, 0, TD, o, 5, 8, 2, 1, PI / 8); }
    else {
        RY o[2] = { { R, 4.4f }, { R, 0.5f } }, s[3] = { { R + 0.02f, 0.62f }, { R + 0.1f, 0.5f }, { R + 0.1f, 0 } };
        lathe(tw, TA, 0, TD, o, 2, 8, 4, 1, PI / 8);
        lathe(BT_STONE, TA, 0, TD, s, 3, 8, 4, 1, PI / 8);
        for (int k = 0; k < 3; k++) { RY bb[4] = { { R, 0.16f }, { R + 0.07f, 0.14f }, { R + 0.07f, 0.02f }, { R, 0 } }; lathe(W == HAVEN || W == FROST ? BT_BEAM : BT_TRIM, TA, k == 0 ? 1.95f : k == 1 ? 3.35f : 4.26f, TD, bb, 4, 8, 4, 1, PI / 8); }
        if (W == HAVEN) for (int i = 0; i < 8; i++) { float g = i * PI / 4 + PI / 8; beam(BT_BEAM, TA + sinf(g) * (R + 0.02f), 0.6f, TD + cosf(g) * (R + 0.02f), TA + sinf(g) * (R + 0.02f), 4.3f, TD + cosf(g) * (R + 0.02f), 0.13f, 0.13f); }
    }
    float ap = W == FUNGAL ? 0.93f : AP;
    window(TA, 2.72f, TD + ap, 0.62f, 0.92f, 1, 0);                                            // tall window, small ones round the top
    for (int k = -1; k <= 1; k++) { if (W == FUNGAL && k) continue; push(); move(TA, 0, TD); turn(1, k * PI / 4); window(0, 3.82f, W == FUNGAL ? 0.96f : AP, 0.42f, 0.42f, 1, 0); if (k == -1) window(0, 1.35f, AP, 0.45f, 0.6f, 1, 0); pop(); }
    sign(BT_POTION, TA, 1.35f, TD + (W == FUNGAL ? 1.2f : AP) + 0.08f, 0.42f, false);

    // the hut's roof and the porch
    Pitch P = { 1.86f, 2.46f, 4.25f, W == FROST ? 1.0f : 1.35f };
    if (W == FUNGAL) { cap(BT_ROOF_A, 1.1f, 2.45f, -2.5f, 2.0f, 1.75f, 0.95f, 14, 9, 600, true); chimney(1.7f, -3.0f, 3.3f, 4.9f, 0.2f); }
    else {
        at(0, 0, -2.5f, PI * 0.5f);
        roofPitch(BT_ROOF_A, &P, 0, -0.5f, 2.72f, 7);
        gable(hut, &P, 0, 1.42f, 2.36f, 4, true);
        barge(BT_BEAM2, &P, 0, 2.68f, 5, 0.16f);
        ridge(BT_BEAM, 0, P.yr + 0.05f, -0.4f, 2.8f, 0.15f);
        if (W == FROST) snowPitch(&P, 0, 0.1f, 2.72f, 4, 0.85f, 40);
        pop();
        spike(2.75f, P.yr + 0.06f, -2.5f, 0.08f, 0.45f, L->trim, false);
        chimney(1.6f, -3.1f, 2.7f, 5.3f, 0.26f);
    }
    {
        float a0 = 0.14f, a1 = 2.62f, y0 = 2.62f, y1 = 2.2f, d0 = -1.1f, d1 = 0.2f;
        for (int i = 0; i < 3; i++) {                          // three courses of the porch roof
            float t0 = i / 3.0f, t1 = (i + 1) / 3.0f, ya = y0 + (y1 - y0) * t0, yb = y0 + (y1 - y0) * t1 + 0.05f, da = d0 + (d1 - d0) * t0, db = d0 + (d1 - d0) * t1, m = 1.4f;
            float p[4][3] = { { a0, ya, da }, { m, ya, da }, { m, yb, db }, { a0, yb, db } }, q[4][3] = { { m, ya, da }, { a1, ya, da }, { a1, yb, db }, { m, yb, db } }, e[4][3] = { { a0, yb, db }, { a1, yb, db }, { a1, yb - 0.08f, db }, { a0, yb - 0.08f, db } };
            quadT(BT_ROOF_A, p, 0, i * 16, 40, i * 16 + 16); quadT(BT_ROOF_A, q, 12, i * 16, 51, i * 16 + 16);
            SH = 0.5f; quadT(BT_ROOF_A, e, 2, i * 16 + 12, 62, i * 16 + 14); SH = 1;
        }
        boxM(BT_BEAM, a0, y1 - 0.16f, d1 - 0.18f, a1, y1 - 0.02f, d1 - 0.06f, SIDES | FD);
        postAt(2.46f, d1 - 0.12f, 0, y1 - 0.12f); postAt(0.26f, d1 - 0.12f, 0, y1 - 0.12f);
        if (W == FROST) { boxW(BT_COVER, a0, y1 + 0.02f, d1 - 0.75f, a1, y1 + 0.3f, d1 - 0.1f, STD); icicles(a0, a1, y1 - 0.02f, d1 + 0.03f, 8, 0.36f, 270); }
        if (W == FUNGAL || W == HAVEN || W == CRIMSON) strands(1.3f, 2.4f, y1 - 0.05f, d1 - 0.05f, 0.6f);
        boxM(BT_PLANK, 0.1f, 0, -1.02f, 2.55f, 0.1f, 0.2f, STD);                               // the porch floor
    }
    // the cauldron over its fire
    {
        float ca = 1.86f, cd = -0.42f;
        static const uint8_t POT[3] = { 66, 62, 74 }, FIRE[3] = { 255, 140, 40 };
        static const uint8_t BREW[5][3] = { { 150, 240, 120 }, { 255, 120, 40 }, { 120, 220, 255 }, { 200, 120, 255 }, { 255, 170, 240 } };
        RY o[5] = { { 0.34f, 0.74f }, { 0.29f, 0.66f }, { 0.39f, 0.46f }, { 0.34f, 0.26f }, { 0.14f, 0.18f } };
        tintc(POT); lathe(BT_PLAIN, ca, 0.1f, cd, o, 5, 8, 1, 1, 0); plain();
        tintc(BREW[W]); GL = true; disc(BT_WHITE, ca, 0.1f + 0.68f, cd, 0.31f, 8, 1, true); plain();
        for (int k = 0; k < 3; k++) { float g = k * 2.09f + 0.5f; beam(BT_BEAM, ca + sinf(g) * 0.42f, 0.1f, cd + cosf(g) * 0.42f, ca + sinf(g) * 0.26f, 0.4f, cd + cosf(g) * 0.26f, 0.05f, 0.05f); }
        for (int k = 0; k < 4; k++) gboxc(FIRE, 0.8f + 0.2f * (k & 1), true, ca - 0.18f + k * 0.1f, 0.12f, cd - 0.08f + 0.08f * (k & 1), ca - 0.1f + k * 0.1f, 0.22f + 0.05f * (k % 3), cd + 0.02f + 0.08f * (k & 1), STD);
        beam(BT_BEAM2, ca + 0.05f, 0.7f, cd, ca + 0.32f, 1.35f, cd - 0.15f, 0.05f, 0.05f);     // the ladle
    }
    // shelves of potions on the wall behind it
    for (int r = 0; r < 2; r++) {
        boxM(BT_BEAM2, 1.42f, 1.2f + r * 0.42f, -1.08f, 2.24f, 1.25f + r * 0.42f, -0.84f, NOBACK | FD);
        for (int i = 0; i < 4; i++) bottle(1.53f + i * 0.2f, 1.25f + r * 0.42f, -0.96f, 1.1f, i + r * 2 + W);
    }
    lantern(1.1f, 2.18f, -0.2f, true);

    // the tower's top
    switch (W) {
    case CRIMSON: {                                            // a crown of horns round a bowl of fire
        RY c[4] = { { 1.62f, 1.0f }, { 1.66f, 0.55f }, { 1.36f, 0.1f }, { 1.3f, -0.05f } }, in[2] = { { 1.3f, 0.62f }, { 1.5f, 1.0f } };
        lathe(BT_ROOF_A, TA, 4.4f, TD, c, 4, 8, 4, 1, PI / 8); lathe(BT_INNER, TA, 4.4f, TD, in, 2, 8, 2, 1, PI / 8);
        RY rim[3] = { { 1.52f, 1.08f }, { 1.72f, 1.08f }, { 1.72f, 0.94f } }; lathe(BT_TRIM, TA, 4.4f, TD, rim, 3, 8, 4, 1, PI / 8);
        static const uint8_t LAVA[3] = { 255, 130, 36 }, CORE[3] = { 255, 214, 96 };
        tintc(LAVA); GL = true; disc(BT_WHITE, TA, 5.1f, TD, 1.34f, 8, 1, true); tintc(CORE); disc(BT_WHITE, TA, 5.12f, TD, 0.75f, 8, 1, true); plain();
        for (int i = 0; i < 8; i++) { float g = i * PI / 4 + PI / 8; push(); move(TA + sinf(g) * 1.6f, 5.4f, TD + cosf(g) * 1.6f); turn(1, g); turn(0, 0.3f); spike(0, 0, 0, 0.17f, 1.05f, L->plank, false); pop(); }
        for (int i = 0; i < 4; i++) { float g = i * PI / 2; push(); move(TA, 4.92f, TD); turn(1, g); static const uint8_t E[3] = { 255, 150, 60 }; gboxc(E, 1, true, -0.12f, -0.16f, 1.46f, 0.12f, 0.16f, 1.56f, FF); pop(); }
        for (int i = 0; i < 7; i++) { float g = i * 1.047f, r = i ? 0.72f : 0; spike(TA + sinf(g) * r, 5.1f, TD + cosf(g) * r, i ? 0.32f : 0.5f, i ? 1.1f + 0.5f * hf(i + 40) : 2.3f, i ? LAVA : CORE, true); }
        break; }
    case FROST: {                                              // grown over with great ice crystals
        RY c[3] = { { 1.0f, 0.55f }, { 1.5f, 0.2f }, { 1.52f, -0.06f } };
        lathe(BT_COVER, TA, 4.4f, TD, c, 3, 8, 2, 1, PI / 8);
        static const uint8_t ICE[3][3] = { { 150, 220, 255 }, { 190, 236, 255 }, { 120, 180, 250 } };
        spike(TA, 4.8f, TD, 0.72f, 3.3f, ICE[0], true);
        for (int i = 0; i < 7; i++) { float g = i * 0.9f + 0.3f, r = 0.62f + 0.2f * (i & 1); push(); move(TA + sinf(g) * r, 4.65f, TD + cosf(g) * r); turn(1, g); turn(0, 0.28f + 0.12f * (i % 3)); spike(0, 0, 0, 0.3f + 0.08f * (i % 2), 1.3f + 0.9f * hf(i + 5), ICE[i % 3], true); pop(); }
        for (int i = 0; i < 8; i++) { float g = i * PI / 4; push(); move(TA, 0, TD); turn(1, g); icicles(-0.5f, 0.5f, 4.36f, 1.38f, 3, 0.55f, 280 + i * 4); pop(); }
        break; }
    case FUNGAL: cap(BT_ROOF_A, TA, 4.0f, TD, 1.95f, 2.9f, 1.0f, 16, 10, 640, true); break;
    case CELESTIAL: {                                          // an observatory: a dome with its shutter open, a telescope looking out
        RY c[3] = { { R + 0.16f, 0.34f }, { R + 0.2f, 0.2f }, { R + 0.02f, 0 } }, dm[7];
        lathe(BT_TRIM, TA, 4.4f, TD, c, 3, 8, 4, 1, PI / 8);
        for (int i = 0; i < 7; i++) { float g = i / 6.0f * PI * 0.5f; dm[i].r = 1.4f * sinf(g); dm[i].y = 1.55f * cosf(g); }
        lathe(BT_ROOF_A, TA, 4.7f, TD, dm, 7, 16, 4, 1, PI / 16);
        push(); move(TA, 4.7f, TD); turn(1, 0.35f);
        for (int i = 1; i < 6; i++) {                          // the slit
            float g0 = i / 6.0f * PI * 0.5f, g1 = (i + 1) / 6.0f * PI * 0.5f, k = 1.02f, w = 0.26f;
            float p[4][3] = { { -w, 1.55f * cosf(g0) * k, 1.4f * sinf(g0) * k }, { w, 1.55f * cosf(g0) * k, 1.4f * sinf(g0) * k }, { w, 1.55f * cosf(g1) * k, 1.4f * sinf(g1) * k }, { -w, 1.55f * cosf(g1) * k, 1.4f * sinf(g1) * k } };
            if (night) { tintc(L->glowA); GL = true; whole(BT_WHITE, p); } else { tint(40, 36, 78); whole(BT_WHITE, p); }
            plain();
            for (int s = -1; s <= 1; s += 2) beam(BT_TRIM, s * w, 1.55f * cosf(g0) * 1.04f, 1.4f * sinf(g0) * 1.04f, s * w, 1.55f * cosf(g1) * 1.04f, 1.4f * sinf(g1) * 1.04f, 0.07f, 0.07f);
        }
        beam(BT_TRIM, 0, 0.5f, 0.3f, 0, 1.45f, 1.75f, 0.3f, 0.3f); beam(BT_PLANK, 0, 1.4f, 1.68f, 0, 1.62f, 2.0f, 0.4f, 0.4f);
        cboxRGB(180, 230, 255, -0.1f, 1.5f, 1.98f, 0.1f, 1.7f, 2.02f, FF);
        pop();
        push(); move(TA, 5.3f, TD); turn(0, 0.35f); turn(2, 0.2f);                              // a ring round the dome, with its moons
        RY ring[2] = { { 2.05f, 0.03f }, { 2.05f, -0.03f } }; lathe(BT_TRIM, 0, 0, 0, ring, 2, 20, 4, 1, 0);
        for (int i = 0; i < 3; i++) { float g = i * 2.1f + 0.4f; tintc(ORE[4][i]); push(); move(sinf(g) * 2.05f, 0, cosf(g) * 2.05f); RY m[4] = { { 0.0f, 0.16f }, { 0.14f, 0.08f }, { 0.14f, -0.08f }, { 0, -0.16f } }; lathe(BT_PLAIN, 0, 0, 0, m, 4, 6, 1, 1, 0); pop(); plain(); }
        pop();
        starFinial(TA, 6.22f, TD, 0.3f);
        break; }
    default:                                                   // a witch's hat of a roof, the tip bent over
        cone(BT_ROOF_A, TA, 4.28f, TD, 1.75f, 3.5f, 0.86f, 10, 0.5f);
        spike(TA + 0.5f, 7.68f, TD, 0.09f, 0.4f, L->trim, false);
        { RY rim[2] = { { 1.3f, 0.02f }, { 1.72f, -0.02f } }; SH = 0.6f; lathe(BT_INNER, TA, 4.3f, TD, rim, 2, 10, 2, 1, 0); SH = 1; }
        break;
    }
}

// ===================================================================
//  The Hall of Fame: a temple with your trophies behind glass
// ===================================================================
#define MAX_CUPS 128
static bool cupDone[MAX_CUPS];
static int  nCups;
static unsigned version = 1;
unsigned bldg3dVersion(void) { return version; }
bool bldg3dSetTrophies(const bool* done, int n) {
    if (n > MAX_CUPS) n = MAX_CUPS;
    bool ch = n != nCups;
    for (int i = 0; i < n; i++) { bool d = done && done[i]; if (d != cupDone[i]) { cupDone[i] = d; ch = true; } }
    nCups = n;
    if (ch) version++;
    return ch;
}
static void hall(void) {
    const float BW = 2.92f, FD_ = -0.78f, EY = 3.02f, CW = 1.92f;
    boxM(BT_STONE, -3.25f, 0, -3.02f, 3.25f, 0.15f, 0.25f, STD); boxM(BT_MARBLE, -3.18f, 0.15f, -3.0f, 3.18f, 0.3f, 0.1f, STD); boxM(BT_MARBLE, -3.12f, 0.3f, -2.98f, 3.12f, 0.45f, -0.04f, STD);
    boxM(BT_MARBLE, -BW, 0.45f, -2.92f, BW, EY, FD_, FB | FL | FR);
    for (int s = -1; s <= 1; s += 2) {
        boxM(BT_MARBLE, s > 0 ? CW + 0.1f : -BW, 0.45f, FD_ - 0.1f, s > 0 ? BW : -CW - 0.1f, EY, FD_, FF);
        column(s * 2.88f, -0.34f, 0.45f, EY, 0.2f); column(s * 2.2f, -0.34f, 0.45f, EY, 0.2f);
        at(s * BW, 0, -1.85f, s * PI * 0.5f);                  // pilasters and a tall window on the sides
        for (int k = -1; k <= 1; k += 2) boxM(BT_MARBLE, k * 0.92f - 0.13f, 0.45f, 0, k * 0.92f + 0.13f, EY, 0.09f, FF | FL | FR);
        window(0, 1.75f, 0, 0.8f, 1.3f, 0, 0);
        pop();
        banner(s * 2.54f, 2.86f, FD_ + 0.04f, 0.5f);
    }
    at(0, 0, -2.92f, PI); sign(BT_STAR, 0, 1.9f, 0.05f, 0.6f, false); pop();
    // the glass case
    {
        float y0 = 0.62f, y1 = 2.84f, dB = FD_ - 0.34f;
        float bk[4][3] = { { -CW, y1, dB }, { CW, y1, dB }, { CW, y0, dB }, { -CW, y0, dB } };
        static const uint8_t VEL[5][3] = { { 58, 74, 128 }, { 92, 34, 42 }, { 52, 92, 148 }, { 54, 84, 66 }, { 64, 48, 128 } };
        tint(VEL[W][0] * (night ? 1.25f : 1), VEL[W][1] * (night ? 1.25f : 1), VEL[W][2] * (night ? 1.25f : 1)); GL = night;
        for (int i = 0; i < 4; i++) { float p[4][3]; for (int k = 0; k < 4; k++) { memcpy(p[k], bk[k], 12); p[k][0] = -CW + CW * 0.5f * (i + (k == 1 || k == 2)); } whole(BT_PLAIN, p); }
        plain();
        for (int s = -1; s <= 1; s += 2) { float q[4][3] = { { s * CW, y1, s > 0 ? dB : FD_ }, { s * CW, y1, s > 0 ? FD_ : dB }, { s * CW, y0, s > 0 ? FD_ : dB }, { s * CW, y0, s > 0 ? dB : FD_ } }; tintc(VEL[W]); SH = 0.8f; whole(BT_PLAIN, q); plain(); }
        boxM(BT_BEAM2, -CW, y0 - 0.17f, dB, CW, y0, FD_ + 0.1f, FF | FT);
        int rows = nCups > 45 ? 5 : nCups > 24 ? 4 : 3, per = nCups > 0 ? (nCups + rows - 1) / rows : 1;
        float pitch = (y1 - y0) / rows, cw = (CW * 2 - 0.2f) / per, sz = pitch * 0.8f < cw * 1.05f ? pitch * 0.8f : cw * 1.05f;
        if (sz > 0.5f) sz = 0.5f;
        for (int r = 0; r < rows; r++) {
            float ys = y1 - (r + 1) * pitch;
            if (r < rows - 1) boxM(BT_TRIM, -CW, ys - 0.045f, dB, CW, ys, FD_ - 0.06f, FF | FT);
            for (int i = 0; i < per; i++) {
                int id = r * per + i;
                if (id >= nCups) break;
                float a = -CW + 0.1f + cw * (i + 0.5f), d = FD_ - 0.17f;
                float p[4][3] = { { a - sz / 2, ys + sz, d }, { a + sz / 2, ys + sz, d }, { a + sz / 2, ys, d }, { a - sz / 2, ys, d } };
                if (night) { GL = true; TN[0] = TN[1] = TN[2] = cupDone[id] ? 1.05f : 0.6f; }
                nearOnly(!cupDone[id]); whole(cupDone[id] ? BT_CUP : BT_CUP_EMPTY, p); nearOnly(false);
                plain();
            }
        }
        int f = W == HAVEN || W == FROST ? BT_BEAM2 : BT_TRIM;
        boxM(f, -CW - 0.12f, y0 - 0.17f, FD_ - 0.08f, -CW, y1, FD_ + 0.08f, FF | FL | FR); boxM(f, CW, y0 - 0.17f, FD_ - 0.08f, CW + 0.12f, y1, FD_ + 0.08f, FF | FL | FR);
        boxM(f, -CW - 0.12f, y1, FD_ - 0.08f, CW + 0.12f, y1 + 0.18f, FD_ + 0.1f, FF | FT | FD);
        cbox(L->trim, -0.02f, y0, FD_ - 0.02f, 0.02f, y1, FD_ + 0.02f, SIDES);
    }
    // architrave, carved frieze, cornice
    boxM(BT_MARBLE, -3.16f, EY, -2.98f, 3.16f, EY + 0.24f, -0.02f, SIDES | FD);
    beamF(BT_FRIEZE, -3.14f, EY + 0.37f, 3.14f, EY + 0.37f, -0.08f, 0.26f, 0.06f);
    boxM(BT_MARBLE, -3.12f, EY + 0.24f, -2.95f, 3.12f, EY + 0.5f, -0.08f, SIDES);
    boxM(BT_TRIM, -3.28f, EY + 0.5f, -3.06f, 3.28f, EY + 0.61f, 0.1f, ALLF);
    float CY = EY + 0.6f;
    if (W == CELESTIAL) {                                      // a dome of midnight tiles with gold ribs
        boxM(BT_MARBLE, -3.0f, CY, -2.9f, 3.0f, CY + 0.32f, -0.12f, STD);
        for (int k = 0; k < 4; k++) starFinial(k & 1 ? 2.8f : -2.8f, CY + 0.32f, k & 2 ? -0.3f : -2.72f, 0.2f);
        RY dr[2] = { { 1.62f, 0.55f }, { 1.62f, 0 } }, bd[3] = { { 1.62f, 0.16f }, { 1.78f, 0.12f }, { 1.78f, 0 } }, dm[7];
        lathe(BT_COLUMN, 0, CY + 0.3f, -1.5f, dr, 2, 16, 4, 0.8f, PI / 16); lathe(BT_TRIM, 0, CY + 0.82f, -1.5f, bd, 3, 16, 4, 0.8f, PI / 16);
        for (int i = 0; i < 7; i++) { float g = i / 6.0f * PI * 0.5f; dm[i].r = 1.68f * sinf(g); dm[i].y = 1.5f * cosf(g); }
        lathe(BT_ROOF_S, 0, CY + 0.94f, -1.5f, dm, 7, 16, 4, 0.8f, PI / 16);
        for (int r = 0; r < 8; r++) for (int i = 0; i < 6; i++) { float g = r * PI / 4; beam(BT_TRIM, sinf(g) * dm[i].r * 1.01f, CY + 0.96f + dm[i].y, -1.5f + cosf(g) * dm[i].r * 0.81f, sinf(g) * dm[i + 1].r * 1.01f, CY + 0.96f + dm[i + 1].y, -1.5f + cosf(g) * dm[i + 1].r * 0.81f, 0.06f, 0.05f); }
        starFinial(0, CY + 2.44f, -1.5f, 0.4f);
        sign(BT_STAR, 0, CY + 0.72f, 0.02f, 0.5f, true);
        return;
    }
    Pitch P = { 3.38f, CY - 0.02f, 5.05f, 1.0f };
    roofPitch(BT_ROOF_S, &P, 0, -3.1f, 0.14f, 8);
    gable(BT_MARBLE, &P, 0, 3.2f, -0.1f, 4, true); gable(BT_MARBLE, &P, 0, 3.2f, -2.95f, 4, false);
    barge(BT_TRIM, &P, 0, 0.1f, 4, 0.2f);
    push(); move(0, 0, -3.0f); turn(1, PI); barge(BT_TRIM, &P, 0, 0.1f, 4, 0.2f); pop();
    ridge(BT_TRIM, 0, P.yr + 0.06f, -3.15f, 0.2f, 0.16f);
    sign(BT_STAR, 0, CY + 0.52f, 0.0f, 0.42f, false);
    for (int s = -1; s <= 1; s += 2) {                         // laurels beside the star, urns on the corners
        for (int k = 0; k < 4; k++) { push(); move(s * (0.62f + k * 0.26f), CY + 0.3f + 0.05f * k * (k < 2), -0.06f); turn(2, -s * 0.5f); cbox(L->trim, -0.09f, -0.04f, 0, 0.09f, 0.04f, 0.05f, NOBACK); pop(); }
        RY u[5] = { { 0.1f, 0.5f }, { 0.17f, 0.42f }, { 0.14f, 0.24f }, { 0.05f, 0.1f }, { 0.12f, 0 } };
        tintc(L->trim); lathe(BT_PLAIN, s * 3.12f, CY + 0.12f, 0.0f, u, 5, 8, 1, 1, 0); plain();
        static const uint8_t FIRE[3] = { 255, 160, 60 };
        if (W == CRIMSON) spike(s * 3.12f, CY + 0.6f, 0, 0.09f, 0.42f, FIRE, true);
    }
    {                                                          // the great gold cup on the ridge
        RY c[7] = { { 0.24f, 0.86f }, { 0.27f, 0.72f }, { 0.22f, 0.5f }, { 0.06f, 0.36f }, { 0.06f, 0.24f }, { 0.17f, 0.18f }, { 0.19f, 0 } };
        static const uint8_t G[3] = { 255, 208, 84 };
        tintc(G); lathe(BT_PLAIN, 0, P.yr + 0.12f, -0.1f, c, 7, 8, 1, 1, PI / 8); disc(BT_PLAIN, 0, P.yr + 0.9f, -0.1f, 0.23f, 8, 1, true); plain();
        for (int s = -1; s <= 1; s += 2) { cbox(G, s * 0.36f - 0.04f, P.yr + 0.62f, -0.14f, s * 0.36f + 0.04f, P.yr + 0.92f, -0.06f, ALLF); for (int k = 0; k < 2; k++) cbox(G, s > 0 ? 0.2f : -0.34f, P.yr + 0.62f + k * 0.23f, -0.14f, s > 0 ? 0.34f : -0.2f, P.yr + 0.69f + k * 0.23f, -0.06f, ALLF); }
        sign(BT_STAR, 0, P.yr + 0.76f, 0.17f, 0.12f, false);
    }
    if (W == FROST) { snowPitch(&P, 0, -3.1f, 0.14f, 5, 0.92f, 60); icicles(-3.2f, 3.2f, EY + 0.5f, 0.12f, 20, 0.42f, 320); }
    if (W == FUNGAL) {                                         // an old temple the mushrooms moved into
        push(); move(-1.9f, 3.95f, -1.6f); { RY o[3] = { { 0.2f, 1.15f }, { 0.22f, 0.5f }, { 0.3f, -0.2f } }; lathe(BT_STEM, 0, 0, 0, o, 3, 8, 1, 1, 0); } cap(BT_ROOF_S, 0, 1.05f, 0, 0.95f, 0.75f, 1, 12, 7, 700, true); pop();
        push(); move(2.1f, 3.85f, -1.0f); { RY o[2] = { { 0.13f, 0.7f }, { 0.2f, -0.2f } }; lathe(BT_STEM, 0, 0, 0, o, 2, 8, 1, 1, 0); } cap(BT_ROOF_A, 0, 0.62f, 0, 0.6f, 0.5f, 1, 10, 5, 720, true); pop();
        strands(-3.1f, -1.0f, EY + 0.05f, 0.0f, 1.0f); strands(1.2f, 3.1f, EY + 0.05f, 0.0f, 0.8f);
    }
    if (W == CRIMSON) for (int s = -1; s <= 1; s += 2) for (int i = 1; i < 4; i++) { float t = i / 4.0f; spike(s * P.hw * t, pitchY(&P, t) + 0.1f, 0.1f, 0.08f, 0.38f, L->plank, false); }
    if (W == HAVEN) strands(-3.1f, -2.0f, EY + 0.1f, 0.0f, 0.9f);
}

// ===================================================================
//  The Stats Board and the Quest Board: frames for boards3d.c's writing
// ===================================================================
static const float BRD[2][4] = { { -2.3f, 2.3f, 1.4f, 3.6f }, { -2.25f, 2.25f, 1.3f, 3.5f } };   // stats, quest
void bldg3dBoardRect(int b, float r[4], float* out) { memcpy(r, BRD[b == BLDG_QUEST], sizeof BRD[0]); *out = 0.03f; }
static void board(bool quest) {
    const float* r = BRD[quest];
    float x1 = r[1], y0 = r[2], y1 = r[3], pa = x1 + 0.24f;
    boxM(BT_STONE, -pa - 0.2f, 0, -0.42f, pa + 0.2f, 0.3f, 0.12f, STD);
    boxM(BT_PLANK, -pa, 0.3f, -0.26f, pa, y0 - 0.14f, -0.02f, SIDES);                          // panel under the board
    beamF(BT_FRIEZE, -pa, 0.42f + (y0 - 0.6f) * 0.5f, pa, 0.42f + (y0 - 0.6f) * 0.5f, -0.02f, 0.3f, 0.05f);
    boxM(quest ? BT_BEAM2 : BT_BEAM, r[0] - 0.1f, y0 - 0.1f, -0.26f, x1 + 0.1f, y1 + 0.1f, 0.0f, FB | FF);
    // the frame
    int f = W == CELESTIAL || W == CRIMSON ? BT_TRIM : BT_BEAM2;
    boxM(f, r[0] - 0.14f, y1, -0.05f, x1 + 0.14f, y1 + 0.14f, 0.1f, NOBACK | FD); boxM(f, r[0] - 0.14f, y0 - 0.14f, -0.05f, x1 + 0.14f, y0, quest ? 0.1f : 0.24f, NOBACK | FD);
    boxM(f, r[0] - 0.14f, y0, -0.05f, r[0], y1, 0.1f, FF | FL | FR); boxM(f, x1, y0, -0.05f, x1 + 0.14f, y1, 0.1f, FF | FL | FR);
    for (int k = 0; k < 4; k++) { float a = k & 1 ? x1 + 0.07f : r[0] - 0.07f, y = k & 2 ? y1 + 0.07f : y0 - 0.07f; cbox(L->trim, a - 0.1f, y - 0.1f, 0.08f, a + 0.1f, y + 0.1f, 0.13f, NOBACK | FD); }
    for (int s = -1; s <= 1; s += 2) {
        if (W == FUNGAL || W == CELESTIAL || W == FROST) postAt(s * (pa + 0.03f), -0.13f, 0.3f, y1 + 0.42f);
        else { boxM(BT_BEAM, s * pa - 0.13f, 0.3f, -0.3f, s * pa + 0.13f, y1 + 0.42f, 0.05f, SIDES); for (int k = 0; k < 2; k++) cbox(L->trim, s * pa - 0.15f, 0.62f + k * 2.3f, -0.32f, s * pa + 0.15f, 0.7f + k * 2.3f, 0.07f, SIDES); }
        bracketLantern(s * pa, y1 + 0.12f, 0.05f, 0.3f, false);
    }
    boxM(BT_BEAM, -pa - 0.25f, y1 + 0.3f, -0.32f, pa + 0.25f, y1 + 0.46f, 0.06f, SIDES | FD);
    // a little roof
    float yr = y1 + 0.44f;
    int tile = quest ? BT_ROOF_M : BT_ROOF_S;
    if (W == FUNGAL) cap(tile, 0, yr - 0.02f, -0.13f, 3.05f, 0.85f, 0.3f, 16, 7, quest ? 740 : 760, true);
    else {
        Pitch P = { 0.68f, yr - 0.03f, yr + 0.72f, W == FROST ? 1.0f : 1.35f };
        at(0, 0, -0.13f, PI * 0.5f);
        roofPitch(tile, &P, 0, -pa - 0.42f, pa + 0.42f, 4);
        for (int s = 0; s < 2; s++) gable(BT_PLANK, &P, 0, 0.42f, s ? pa + 0.2f : -pa - 0.2f, 3, s == 1);
        barge(BT_BEAM2, &P, 0, pa + 0.38f, 3, 0.12f); push(); turn(1, PI); barge(BT_BEAM2, &P, 0, pa + 0.38f, 3, 0.12f); pop();
        ridge(W == HAVEN || W == FROST ? BT_BEAM : BT_TRIM, 0, P.yr + 0.04f, -pa - 0.46f, pa + 0.46f, 0.12f);
        if (W == FROST) { snowPitch(&P, 0, -pa - 0.4f, pa + 0.4f, 7, 0.9f, quest ? 75 : 95); }
        pop();
        for (int s = -1; s <= 1; s += 2) { if (W == CELESTIAL) starFinial(s * (pa + 0.4f), P.yr + 0.06f, -0.13f, 0.16f); else spike(s * (pa + 0.4f), P.yr + 0.06f, -0.13f, 0.07f, 0.4f, L->trim, false); }
        if (W == FROST) icicles(-pa, pa, yr, 0.52f, 14, 0.3f, quest ? 340 : 360);
        if (W == CRIMSON) strands(-pa, pa, yr - 0.1f, 0.12f, 0.35f);
    }
    if (quest) {                                               // a barrel of rolled-up jobs
        barrel(pa - 0.1f, 0.34f, 0.8f);
        for (int i = 0; i < 4; i++) beam(BT_PLAIN, pa - 0.1f + 0.08f * (i & 1 ? 1 : -1), 0.3f, 0.34f + 0.07f * (i & 2 ? 1 : -1), pa - 0.1f + 0.17f * (i & 1 ? 1 : -1), 0.85f + 0.06f * i, 0.34f + 0.1f * (i & 2 ? 1 : -1), 0.08f, 0.08f);
        sign(BT_EMBLEM, 0, yr + 0.3f, 0.56f, 0.34f, true);
    } else {                                                   // chalk and a sponge in the tray
        cboxRGB(250, 250, 246, 0.9f, y0, 0.12f, 1.1f, y0 + 0.04f, 0.16f, STD); cboxRGB(255, 190, 200, 1.2f, y0, 0.14f, 1.36f, y0 + 0.04f, 0.18f, STD); cboxRGB(150, 210, 255, 1.45f, y0, 0.12f, 1.6f, y0 + 0.04f, 0.16f, STD);
        cboxRGB(236, 200, 90, -1.7f, y0, 0.11f, -1.35f, y0 + 0.1f, 0.21f, STD);
        sign(BT_STAR, 0, yr + 0.3f, 0.56f, 0.34f, true);
    }
}

// ===================================================================
//  The Wardrobe's pavilion (the cabinet, the mirror and the coat stand are places3d.c's)
// ===================================================================
static void wardrobe(void) {
    const float HA = 2.12f, HD = 1.92f, Y = 3.3f, TOP = 4.45f;
    boxM(BT_STONE, -HA - 0.12f, 0, -HD - 0.12f, HA + 0.12f, 0.045f, HD + 0.12f, STD);
    for (int k = 0; k < 4; k++) postAt(k & 1 ? HA : -HA, k & 2 ? HD : -HD, 0.03f, Y);
    // the back curtain, in folds, and side drapes tied to the rear posts
    for (int i = 0; i < 12; i++) {
        float x0 = -HA + 0.1f + (HA * 2 - 0.2f) * i / 12, x1 = -HA + 0.1f + (HA * 2 - 0.2f) * (i + 1) / 12, z0 = i & 1 ? -HD + 0.1f : -HD, z1 = i & 1 ? -HD : -HD + 0.1f;
        float p[4][3] = { { x0, Y - 0.05f, z0 }, { x1, Y - 0.05f, z1 }, { x1, 0.1f, z1 }, { x0, 0.1f, z0 } };
        tintc(i % 6 == 2 ? L->clothB : L->clothA); SH = i & 1 ? 0.95f : 1.12f; whole(BT_PLAIN, p); plain();
    }
    beam(BT_TRIM, -HA, 0.5f, -HD + 0.11f, HA, 0.5f, -HD + 0.11f, 0.05f, 0.05f);
    for (int s = -1; s <= 1; s += 2) for (int i = 0; i < 4; i++) {
        float z0 = -HD + 0.1f + i * 0.2f, z1 = z0 + 0.2f, x0 = s * (HA - (i & 1) * 0.09f), x1 = s * (HA - (i & 1 ? 0 : 1) * 0.09f), sq = 0.35f;
        for (int h = 0; h < 2; h++) {                          // gathered at the waist
            float ya = h ? 1.45f : Y - 0.05f, yb = h ? 0.12f : 1.45f, ka = h ? sq : 1.0f, kb = h ? 0.7f : sq, b = -HD + 0.1f;
            float p[4][3] = { { x0, ya, b + (z0 - b) * ka }, { x1, ya, b + (z1 - b) * ka }, { x1, yb, b + (z1 - b) * kb }, { x0, yb, b + (z0 - b) * kb } };
            if (s > 0) for (int k = 0; k < 2; k++) { float t[3]; memcpy(t, p[k * 2], 12); memcpy(p[k * 2], p[k * 2 + 1], 12); memcpy(p[k * 2 + 1], t, 12); }
            tintc(L->clothB); SH = i & 1 ? 0.92f : 1.05f; whole(BT_PLAIN, p); plain();
        }
        cbox(L->trim, s * HA - 0.1f, 1.4f, -HD + 0.06f, s * HA + 0.1f, 1.5f, -HD + 0.42f, STD | FD);
    }
    // a striped canopy drawn up to a point
    if (W == FUNGAL) cap(BT_ROOF_M, 0, Y - 0.05f, 0, 3.0f, 1.5f, 0.92f, 16, 8, 780, true);
    else for (int side = 0; side < 4; side++) {
        push(); turn(1, side * PI * 0.5f);
        float w0 = side & 1 ? HD + 0.28f : HA + 0.28f, e0 = side & 1 ? HA + 0.28f : HD + 0.28f;
        const int N = 5, R = 3;
        for (int i = 0; i < N; i++) {
            float k0 = -1 + 2.0f * i / N, k1 = -1 + 2.0f * (i + 1) / N;
            for (int j = 0; j < R; j++) {
                float t0 = (float)j / R, t1 = (float)(j + 1) / R, ya = Y + (TOP - Y) * powf(1 - t0, 1.5f), yb = Y + (TOP - Y) * powf(1 - t1, 1.5f);
                float p[4][3] = { { w0 * k0 * t0, ya, e0 * t0 }, { w0 * k1 * t0, ya, e0 * t0 }, { w0 * k1 * t1, yb, e0 * t1 }, { w0 * k0 * t1, yb, e0 * t1 } };
                SH = 1.03f; quadT(BT_AWNING, p, 0, j * 8, 32, j * 8 + 8); SH = 1;
            }
            float q[4][3] = { { w0 * k0, Y, e0 }, { w0 * k1, Y, e0 }, { w0 * k1, Y - 0.27f, e0 + 0.02f }, { w0 * k0, Y - 0.27f, e0 + 0.02f } };
            quadT(BT_AWNING, q, 0, 24, 32, 32);
        }
        if (W == FROST) icicles(-w0, w0, Y - 0.05f, e0 + 0.03f, 9, 0.3f, 380 + side * 9);
        pop();
    }
    if (W != FUNGAL) { if (W == FROST) boxW(BT_COVER, -0.45f, TOP - 0.42f, -0.45f, 0.45f, TOP - 0.1f, 0.45f, STD); starFinial(0, TOP - 0.05f, 0, 0.24f); }
    for (int i = 0; i < 9; i++) {                              // a string of little lights across the front
        float t = i / 8.0f, x = -HA + HA * 2 * t, y = Y - 0.38f - 0.28f * (1 - (2 * t - 1) * (2 * t - 1));
        gboxc(i & 1 ? L->glow : L->glowA, 1, false, x - 0.045f, y - 0.05f, HD + 0.0f, x + 0.045f, y + 0.05f, HD + 0.09f, ALLF);
        if (i < 8) { float t2 = (i + 1) / 8.0f, y2 = Y - 0.38f - 0.28f * (1 - (2 * t2 - 1) * (2 * t2 - 1)); nearOnly(true); beam(BT_BEAM, x, y + 0.05f, HD + 0.045f, -HA + HA * 2 * t2, y2 + 0.05f, HD + 0.045f, 0.02f, 0.02f); nearOnly(false); }
    }
}

// ===================================================================
//  The Gem Cutter: an open workshop, the big cutting wheel on the left (it turns: bldg3dBuildDynamic),
//  Opal's counter on the right, a great lit gem over the front
// ===================================================================
static const uint8_t GEMC[5][3] = { { 96, 214, 255 }, { 255, 132, 54 }, { 128, 212, 255 }, { 112, 255, 196 }, { 206, 150, 255 } };
#define WHEEL_A (-1.22f)               // the wheel's middle, in building space
#define WHEEL_Y 1.24f
#define WHEEL_D (-0.42f)
#define WHEEL_R 0.86f
// A cut gem, table up: r wide, about 1.5 r high, its girdle at y. Lights itself
static void gemstone(float a, float y, float d, float r, const uint8_t c[3]) {
    const int N = 6;
    for (int i = 0; i < N; i++) {
        float g0 = i * 2 * PI / N, g1 = (i + 1) * 2 * PI / N, s0 = sinf(g0), c0 = cosf(g0), s1 = sinf(g1), c1 = cosf(g1);
        float up = y + r * 0.42f, dn = y - r * 0.95f, t = r * 0.58f;
        float crown[4][3] = { { a + s0 * t, up, d + c0 * t }, { a + s1 * t, up, d + c1 * t }, { a + s1 * r, y, d + c1 * r }, { a + s0 * r, y, d + c0 * r } };
        float pav[4][3] = { { a + s0 * r, y, d + c0 * r }, { a + s1 * r, y, d + c1 * r }, { a, dn, d }, { a, dn, d } };
        float top[4][3] = { { a, up, d }, { a + s1 * t, up, d + c1 * t }, { a + s0 * t, up, d + c0 * t }, { a, up, d } };
        static const float K[6] = { 1.0f, 0.74f, 0.88f, 0.66f, 0.94f, 0.80f };
        for (int k = 0; k < 3; k++) {
            float f = k == 0 ? K[i] : k == 1 ? K[(i + 2) % 6] * 0.78f : 1.0f, w = k == 0 ? 0.30f * (i % 2 == 0) : k == 2 ? 0.45f : 0;
            tint((c[0] + (255 - c[0]) * w) * f, (c[1] + (255 - c[1]) * w) * f, (c[2] + (255 - c[2]) * w) * f);
            GL = true;
            whole(BT_WHITE, k == 0 ? crown : k == 1 ? pav : top);
        }
    }
    plain();
}
static void crystals(float a, float y, float d, float s, int seed) {                           // a rough cluster, growing up
    for (int i = 0; i < 4; i++) {
        push(); move(a + (hf(seed + i) - 0.5f) * 0.34f * s, y, d + (hf(seed + i + 9) - 0.5f) * 0.28f * s);
        turn(2, (hf(seed + i + 5) - 0.5f) * 0.9f); turn(0, (hf(seed + i + 7) - 0.5f) * 0.6f);
        spike(0, 0, 0, (0.09f + 0.05f * hf(seed + i + 3)) * s, (0.34f + 0.4f * hf(seed + i + 1)) * s, GEMC[W], true);
        pop();
    }
}
static void gemCutter(void) {
    const float HW = 2.36f, EY = 2.86f;
    const uint8_t* gc = GEMC[W];
    int wall = W == CELESTIAL ? BT_MARBLE : W == HAVEN || W == CRIMSON ? BT_PLASTER : BT_PLANK, roof = W == CRIMSON ? BT_ROOF_M : BT_ROOF_S;
    boxM(BT_STONE, -2.5f, 0, -3.95f, 2.5f, 0.16f, 0.2f, STD);
    boxM(BT_PLANK, -2.3f, 0.16f, -1.9f, 2.3f, 0.19f, 0.1f, FT);
    // the back room
    boxM(wall, -HW, 0.16f, -3.85f, HW, EY, -1.9f, FB | FL | FR);
    LAMP = 0.7f;
    boxM(BT_INNER, -HW, 0.16f, -3.85f, HW, EY, -1.9f, FF);
    LAMP = 0;
    boxM(BT_STONE, -HW - 0.05f, 0.16f, -3.9f, HW + 0.05f, 0.66f, -1.87f, FB | FL | FR);
    for (int s = -1; s <= 1; s += 2) {
        for (int k = 0; k < 2; k++) boxM(BT_BEAM, s * HW - 0.09f, 0.16f, k ? -1.99f : -3.92f, s * HW + 0.09f, EY, k ? -1.81f : -3.74f, SIDES);
        at(s * HW, 0, -2.88f, s * PI * 0.5f); window(0, 1.65f, 0, 0.72f, 0.86f, 1, W == HAVEN ? 1 : 0); pop();
        boxM(wall, s > 0 ? HW - 0.1f : -HW, 0.16f, -1.85f, s > 0 ? HW : -HW + 0.1f, 1.0f, -0.1f, STD);      // low side walls
        boxM(BT_BEAM2, s * HW - 0.12f, 1.0f, -1.85f, s * HW + 0.12f, 1.08f, -0.1f, STD);
    }
    LAMP = 0.75f;
    door(BT_DOOR_A, 1.42f, 0.19f, -1.9f, 0.86f, 1.75f);
    for (int r = 0; r < 2; r++) {                              // finished gems on show behind the wheel
        float y = 1.62f + r * 0.56f;
        boxM(BT_BEAM2, -2.1f, y - 0.06f, -1.9f, 0.62f, y, -1.6f, FF | FT | FD);
        nearOnly(true);
        for (int i = 0; i < 5; i++) gemstone(-1.84f + i * 0.54f, y + 0.15f, -1.74f, 0.11f + 0.03f * hf(i + r * 5), ORE[W][(i + r * 2) % 4]);
        nearOnly(false);
    }
    // the wheel's bench: a trough of water, two uprights that hold the axle
    boxM(BT_STONE, WHEEL_A - 0.95f, 0.16f, WHEEL_D - 0.34f, WHEEL_A + 0.95f, 0.62f, WHEEL_D + 0.34f, SIDES);
    boxM(BT_BEAM2, WHEEL_A - 1.0f, 0.62f, WHEEL_D - 0.39f, WHEEL_A + 1.0f, 0.70f, WHEEL_D - 0.20f, STD);
    boxM(BT_BEAM2, WHEEL_A - 1.0f, 0.62f, WHEEL_D + 0.20f, WHEEL_A + 1.0f, 0.70f, WHEEL_D + 0.39f, STD);
    tint(gc[0] * 0.55f + 40, gc[1] * 0.55f + 50, gc[2] * 0.55f + 60); GL = night; { float p[4][3] = { { WHEEL_A - 0.93f, 0.63f, WHEEL_D - 0.2f }, { WHEEL_A + 0.93f, 0.63f, WHEEL_D - 0.2f }, { WHEEL_A + 0.93f, 0.63f, WHEEL_D + 0.2f }, { WHEEL_A - 0.93f, 0.63f, WHEEL_D + 0.2f } }; whole(BT_WHITE, p); } plain();
    for (int k = -1; k <= 1; k += 2) for (int s = -1; s <= 1; s += 2)
        beam(BT_BEAM, WHEEL_A + s * 0.42f, 0.68f, WHEEL_D + k * 0.26f, WHEEL_A + s * 0.03f, WHEEL_Y + 0.05f, WHEEL_D + k * 0.24f, 0.1f, 0.09f);
    cbox(L->trim, WHEEL_A - 0.09f, WHEEL_Y - 0.09f, WHEEL_D - 0.32f, WHEEL_A + 0.09f, WHEEL_Y + 0.09f, WHEEL_D + 0.32f, ALLF);
    // the counter
    boxM(W == FROST || W == CELESTIAL ? BT_STONE : BT_PLANK, 0.22f, 0.16f, -0.62f, 2.3f, 0.98f, 0.04f, SIDES);
    for (int i = 0; i < 3; i++) { float a = 0.28f + i * 0.98f; boxM(BT_BEAM, a - 0.06f, 0.16f, 0.04f, a + 0.06f, 0.82f, 0.09f, NOBACK); }
    beamF(BT_FRIEZE, 0.2f, 0.88f, 2.32f, 0.88f, 0.03f, 0.22f, 0.06f);
    LAMP = 0.9f;
    boxM(BT_BEAM2, 0.14f, 0.98f, -0.72f, 2.36f, 1.06f, 0.18f, ALLF);
    cbox(L->clothA, 0.34f, 1.06f, -0.42f, 1.02f, 1.12f, 0.04f, STD);                           // a cushion with three beauties
    LAMP = 0;
    for (int i = 0; i < 3; i++) gemstone(0.48f + i * 0.2f, 1.22f, -0.19f + 0.05f * (i & 1), 0.085f, i == 1 ? gc : ORE[W][i + 1]);
    LAMP = 0.9f; scales(2.0f, 1.06f, -0.28f); LAMP = 0;
    // posts and the beam across
    for (int s = -1; s <= 1; s += 2) postAt(s * 2.32f, 0.0f, 0.16f, EY);
    if (W != FUNGAL) boxM(BT_BEAM, -2.5f, EY - 0.06f, -0.12f, 2.5f, EY + 0.14f, 0.12f, SIDES | FD);
    for (int s = -1; s <= 1; s += 2) lantern(s * 1.72f, EY - 0.08f, 0.26f, true);
    nearOnly(true);                                            // rough stones waiting their turn
    crate(-2.0f, 0.19f, -1.45f, 0.46f, 0.2f); orePile(-2.0f, 0.65f, -1.45f, 0.4f, 0.4f, 2, 4, 610); barrel(0.45f, -1.5f, 0.9f);
    nearOnly(false);
    crystals(-2.75f, 0, 0.1f, 1.2f, 700 + W * 20); crystals(2.72f, 0, -0.5f, 1.0f, 710 + W * 20);

    // the roof, and the gem over the front
    switch (W) {
    case CRIMSON: {
        roofHip(roof, 0, -1.85f, 2.95f, 2.4f, EY + 0.05f, 1.35f, 0.8f, EY + 1.05f, 5, 1.3f);
        boxM(BT_PLASTER, -1.2f, EY + 0.9f, -2.5f, 1.2f, EY + 1.6f, -1.2f, STD);                 // the furnace on top
        boxM(BT_TRIM, -1.28f, EY + 1.5f, -2.58f, 1.28f, EY + 1.66f, -1.12f, STD);
        for (int k = -1; k <= 1; k++) gboxc(gc, 1, true, k * 0.72f - 0.22f, EY + 1.12f, -1.2f, k * 0.72f + 0.22f, EY + 1.38f, -1.17f, FF);
        chimney(-1.75f, -3.1f, EY, 5.5f, 0.3f);
        boxM(BT_PLASTER, -0.95f, EY + 0.1f, -0.5f, 0.95f, EY + 1.15f, 0.16f, STD);              // an iron plate with claws round the gem
        boxM(BT_TRIM, -1.03f, EY + 1.1f, -0.55f, 1.03f, EY + 1.24f, 0.22f, STD);
        for (int s = -1; s <= 1; s += 2) { beamF(BT_TRIM, s * 0.8f, EY + 0.2f, s * 0.42f, EY + 0.5f, 0.16f, 0.14f, 0.26f); beamF(BT_TRIM, s * 0.8f, EY + 1.05f, s * 0.42f, EY + 0.8f, 0.16f, 0.14f, 0.26f); }
        for (int i = 0; i < 5; i++) spike(-0.9f + i * 0.45f, EY + 1.24f, -0.16f, 0.09f, 0.4f + 0.16f * (i == 2), L->plank, false);
        for (int s = -1; s <= 1; s += 2) { push(); move(s * 2.85f, EY + 0.15f, 0.45f); turn(2, -s * 0.5f); spike(0, 0, 0, 0.12f, 0.75f, L->trim, false); pop(); }
        gemstone(0, EY + 0.76f, 0.40f, 0.50f, gc);
        break; }
    case FUNGAL:
        for (int s = -1; s <= 1; s += 2) postAt(s * 2.1f, -3.6f, 0.1f, EY + 0.3f);
        cap(roof, 0, EY - 0.05f, -1.75f, 3.45f, 2.3f, 0.80f, 16, 9, 760, true);
        tintc(L->plaster); disc(BT_PLAIN, 0, EY + 0.32f, -1.75f, 0.88f, 16, 0.80f, false); plain();      // (no stem here: close the hole)
        crystals(-1.1f, EY + 1.62f, -1.0f, 1.7f, 780); crystals(1.2f, EY + 1.45f, -1.9f, 1.9f, 790);
        strands(-2.5f, 2.5f, EY - 0.1f, -0.2f, 0.6f);
        for (int s = -1; s <= 1; s += 2) beam(BT_BEAM2, s * 0.34f, EY + 0.95f, 0.95f, 0, EY + 0.55f, 1.2f, 0.05f, 0.05f);
        gemstone(0, EY + 0.40f, 1.20f, 0.52f, gc);
        break;
    case CELESTIAL: {
        boxM(BT_MARBLE, -2.6f, EY + 0.1f, -3.95f, 2.6f, EY + 0.46f, 0.26f, STD | FD);
        boxM(BT_TRIM, -2.68f, EY + 0.44f, -4.02f, 2.68f, EY + 0.56f, 0.34f, STD | FD);
        RY dm[7], ring[2] = { { 1.8f, 0.24f }, { 1.86f, 0 } };
        for (int i = 0; i < 7; i++) { float g = i / 6.0f * PI * 0.5f; dm[i].r = 1.7f * sinf(g); dm[i].y = 1.5f * cosf(g); }
        lathe(BT_MARBLE, 0, EY + 0.56f, -1.85f, ring, 2, 16, 4, 1, PI / 16);
        lathe(roof, 0, EY + 0.8f, -1.85f, dm, 7, 16, 4, 1, PI / 16);
        starFinial(0, EY + 2.28f, -1.85f, 0.26f);
        for (int k = 0; k < 4; k++) spike(k & 1 ? 2.5f : -2.5f, EY + 0.56f, k & 2 ? 0.16f : -3.84f, 0.1f, 0.5f, L->trim, false);
        Pitch G = { 1.15f, EY + 0.52f, EY + 1.5f, 1.0f };       // a little temple front holds the gem
        gable(BT_MARBLE, &G, 0, 1.1f, 0.3f, 3, true); roofPitch(roof, &G, 0, -1.0f, 0.42f, 3); barge(BT_TRIM, &G, 0, 0.4f, 2, 0.12f);
        gemstone(0, EY + 0.92f, 0.56f, 0.46f, gc);
        break; }
    default: {                                                 // Haven, Frost: the gable looks at the plaza
        Pitch P = { 2.92f, EY - 0.04f, 5.15f, W == FROST ? 1.0f : 1.3f };
        roofPitch(roof, &P, 0, -4.1f, 0.5f, 8);
        gable(wall, &P, 0, 2.36f, 0.1f, 5, true); gable(wall, &P, 0, 2.36f, -3.85f, 5, false);
        barge(BT_BEAM2, &P, 0, 0.48f, 5, 0.17f);
        push(); move(0, 0, -3.6f); turn(1, PI); barge(BT_BEAM2, &P, 0, 0.48f, 5, 0.17f); pop();
        ridge(W == HAVEN ? BT_BEAM : BT_TRIM, 0, P.yr + 0.05f, -4.15f, 0.58f, 0.16f);
        if (W == HAVEN) {
            beamF(BT_BEAM, -1.5f, EY + 0.18f, -0.5f, 4.0f, 0.1f, 0.13f, 0.06f); beamF(BT_BEAM, 1.5f, EY + 0.18f, 0.5f, 4.0f, 0.1f, 0.13f, 0.06f);
            chimney(1.35f, -3.1f, 3.4f, 5.6f, 0.26f); strands(-2.4f, -1.4f, EY + 0.1f, 0.15f, 0.55f);
        } else {
            snowPitch(&P, 0, -4.1f, 0.5f, 7, 0.8f, 820); icicles(-2.4f, 2.4f, EY - 0.06f, 0.14f, 12, 0.32f, 840);
            crystals(-1.3f, 4.05f, -1.2f, 1.7f, 800); crystals(1.5f, 3.9f, -2.4f, 1.8f, 806);
        }
        spike(0, P.yr + 0.06f, 0.5f, 0.08f, 0.45f, L->trim, false);
        RY hoop[4] = { { 0.84f, 0.06f }, { 0.72f, 0.06f }, { 0.72f, -0.06f }, { 0.84f, -0.06f } };                          // a ring of metal round the gem
        push(); move(0, 3.78f, 0.2f); turn(0, PI * 0.5f); tintc(L->trim); lathe(BT_PLAIN, 0, 0, 0, hoop, 4, 12, 1, 1, 0); plain(); pop();
        gemstone(0, 3.90f, 0.42f, 0.60f, gc);
        break; }
    }
}

// ===================================================================
//  Called by cave3d.c
// ===================================================================
static const float SIZE[NUM_BLDG][3] = {                       // the solid part's width, height for the camera, the name's height
    { 5.6f, 3.6f, 5.4f }, { 5.9f, 5.2f, 5.9f }, { 5.1f, 4.6f, 5.7f }, { 6.6f, 3.9f, 5.7f }, { 5.7f, 3.9f, 5.0f }, { 5.8f, 4.0f, 5.1f }, { 4.4f, 0, 4.7f }, { 5.1f, 4.4f, 6.35f },
};
void bldg3dSize(int b, float* w, float* bodyH, float* labelY) { *w = SIZE[b][0]; *bodyH = SIZE[b][1]; *labelY = SIZE[b][2]; }
void bldg3dBuild(int b, const C3State* s, float x, float z, int dir) {
    static const float NX[4] = { 0, 1, 0, -1 }, NZ[4] = { 1, 0, -1, 0 };
    W = s->cave < 0 || s->cave > 4 ? 0 : s->cave;
    L = &BLDG_LOOK[W];
    night = s->night;
    float nx = NX[dir & 3], nz = NZ[dir & 3];
    Xf w = { { nz, 0, nx, 0, 1, 0, -nx, 0, nz }, { x, 0, z } };
    X = w; sp = 0;
    plain(); GROUND = true;
    switch (b) {
    case BLDG_MARKET: market(); break;
    case BLDG_SHOP:   shop(); shopYard(); break;
    case BLDG_ALCH:   alchemist(); break;
    case BLDG_HALL:   hall(); break;
    case BLDG_QUEST:  board(true); break;
    case BLDG_STATS:  board(false); break;
    case BLDG_WARDROBE: wardrobe(); break;
    case BLDG_GEMS: gemCutter(); break;
    default: break;
    }
    meshStaticLod(MESH_ST_ALL);
}

// Every frame: chimney smoke, the cauldron's bubbles, the fire in Crimson's tower, the Quest Board's "!".
// Sprites only, and only when their building is on screen.
static void puff(float x, float y, float z, float size, float r, float g, float b) { float c[3] = { r, g, b }; c3pSprite(MT_DOT, x, y, z, size, c); }
static void smoke(const C3State* s, float x, float y, float z, int seed) {
    if (!meshBoxView(x - 1, y, z - 1, x + 1.6f, y + 2.8f, z + 1)) return;
    int n = c3Detail == C3_DETAIL_LOW ? 3 : 6;
    float l = 0.35f * s->outside[1] + 0.2f;
    for (int i = 0; i < n; i++) {
        float t = fmodf(s->frame * 0.0035f + (float)i / n, 1.0f), k = t < 0.15f ? t / 0.15f : 1.0f - (t - 0.15f) * 0.9f;
        puff(x + t * t * 0.9f + 0.12f * sinf(s->frame * 0.02f + i * 2 + seed), y + t * 2.3f, z + 0.1f * cosf(s->frame * 0.017f + i * 3 + seed), (0.45f + 0.95f * t) * k, l * 1.02f, l, l * 1.05f);
    }
}
// The Gem Cutter's wheel: turns slowly, fast with sparks while you cut. (gx, gz) = the building's front
static void gemWheel(const C3State* s, int w, float gx, float gz) {
    static float ang, speed = 0.012f;
    static int last;
    int df = s->frame - last;                                  // (drawn once per eye: it only turns once a frame)
    last = s->frame;
    if (df < 0 || df > 4) df = 1;
    speed += ((s->gemCutting ? 0.30f : 0.012f) - speed) * 0.04f * df;
    ang = fmodf(ang + speed * df, 2 * PI);
    const float cx = gx + WHEEL_D, cy = WHEEL_Y, cz = gz - WHEEL_A, R = WHEEL_R;
    if (!meshBoxView(cx - 0.3f, cy - R, cz - R, cx + 0.3f, cy + R, cz + R)) return;
    const int N = 12;
    float lit[3], u = (BLDG_TILE[BT_PLAIN].x + 8.0f) / BLDG_ATLAS, v = 1 - (BLDG_TILE[BT_PLAIN].y + 8.0f) / BLDG_ATLAS;
    float uv[4][2] = { { u, v }, { u, v }, { u, v }, { u, v } };
    c3pLight(cx + 0.5f, cy, cz, 1.0f, lit);
    for (int k = 0; k < 3; k++) if (lit[k] < 0.4f) lit[k] = 0.4f;                              // the lanterns
    for (int i = 0; i < N; i++) {
        float a0 = ang + i * 2 * PI / N, a1 = a0 + 2 * PI / N, y0 = sinf(a0), z0 = -cosf(a0), y1 = sinf(a1), z1 = -cosf(a1);
        for (int part = 0; part < 4; part++) {                 // the face's outer ring (a grit band), its middle, the back, the tread
            float r0 = part == 1 ? 0.12f : part == 2 ? 0 : 0.62f, r1 = part == 1 ? 0.62f : 1.0f, x = cx + (part == 2 ? -0.08f : 0.08f), k = part == 0 ? (i & 1 ? 0.95f : 0.70f) : part == 1 ? (i % 3 == 0 ? 0.62f : 0.84f) : 0.55f;
            float c[3];
            for (int j = 0; j < 3; j++) c[j] = lit[j] * k * (part == 0 ? (GEMC[w][j] * 0.6f + 90) / 255 : BLDG_LOOK[w].stone[j] / 255.0f * 1.12f);
            float p[4][3] = { { x, cy + y0 * r1 * R, cz + z0 * r1 * R }, { x, cy + y1 * r1 * R, cz + z1 * r1 * R }, { x, cy + y1 * r0 * R, cz + z1 * r0 * R }, { x, cy + y0 * r0 * R, cz + z0 * r0 * R } };
            if (part == 3) { p[2][0] = p[3][0] = cx - 0.08f; for (int j = 1; j < 3; j++) { p[2][j] = p[1][j]; p[3][j] = p[0][j]; } }
            meshQuad(TEX_BLDG, p, uv, c);
        }
    }
    float heat = (speed - 0.05f) / 0.25f;
    if (heat > 0.1f)
        for (int i = 0; i < 12; i++) {                         // sparks off the rim, over the trough
            float t = fmodf(s->frame * 0.045f + i * 0.0833f, 1.0f), h = hf(i * 7 + (int)(s->frame * 0.045f + i * 0.0833f));
            puff(cx + 0.15f + t * (0.2f + 0.5f * h), cy - R * 0.55f + t * (1.0f + h) - 2.0f * t * t, cz + R * 0.72f + t * (0.1f + 0.7f * h), 0.12f * (1 - t) * heat, 1.0f, 0.9f - 0.3f * t, 0.55f - 0.4f * t);
        }
}
void bldg3dBuildDynamic(const C3State* s, const float eye[3]) {
    int w = s->cave < 0 || s->cave > 4 ? 0 : s->cave;
    // (places as in the builders above, turned to the world: cave3d.c PLACED)
    float mx = 0, mz = 0, ax = 0, az = 0, sx = 0, sz = 0, qx = 0, qz = 0;
    int dir;
    if (!c3pPlaced(FAC_MARKET, &mx, &mz, &dir) || !c3pPlaced(FAC_ALCH, &ax, &az, &dir) || !c3pPlaced(FAC_SHOP, &sx, &sz, &dir) || !c3pPlaced(FAC_QUEST, &qx, &qz, &dir)) return;
    if (w == 1) smoke(s, sx - 2.9f, 7.7f, sz + 3.3f, 1); else if (w == 3) smoke(s, sx - 3.0f, 8.1f, sz - 1.9f, 1); else if (w != 4) smoke(s, sx - 3.3f, 8.3f, sz + 1.75f, 1);
    if (w == 3) smoke(s, ax - 3.0f, 5.3f, az - 1.7f, 2); else smoke(s, ax - 3.1f, 5.7f, az - 1.6f, 2);
    if (w == 1) smoke(s, mx - 3.1f, 5.9f, mz + 1.7f, 3); else if (w == 0) smoke(s, mx - 3.0f, 5.7f, mz - 1.8f, 3);
    float gx, gz;
    if (c3pPlaced(FAC_GEMS, &gx, &gz, &dir)) {
        float ex = eye[0] - gx, ez = eye[2] - gz;
        if (ex * ex + ez * ez < 26 * 26) gemWheel(s, w, gx, gz);
        if (ex * ex + ez * ez < 40 * 40) {                     // a glint on the great gem now and then
            static const float GY[5] = { 3.8f, 3.6f, 3.8f, 3.2f, 3.76f }, GD[5] = { 0.62f, 0.62f, 0.62f, 1.6f, 0.76f };
            float t = fmodf(s->frame * 0.008f, 1.0f);
            if (t < 0.25f) { float b = sinf(t * 4 * PI); puff(gx + GD[w] + 0.1f, GY[w] + 0.16f, gz + 0.14f, 0.34f * b, 1, 1, 1); }
        }
    }
    float cx = ax - 0.42f, cz = az - 1.86f, dx = eye[0] - cx, dz = eye[2] - cz;
    static const float BREW[5][3] = { { 0.59f, 0.94f, 0.47f }, { 1.0f, 0.47f, 0.16f }, { 0.47f, 0.86f, 1.0f }, { 0.78f, 0.47f, 1.0f }, { 1.0f, 0.67f, 0.94f } };
    if (dx * dx + dz * dz < 20 * 20 && meshBoxView(cx - 0.6f, 0.6f, cz - 0.6f, cx + 0.6f, 2.0f, cz + 0.6f))
        for (int i = 0; i < 7; i++) {
            float t = fmodf(s->frame * 0.008f + i * 0.143f, 1.0f), g = i * 2.4f;
            puff(cx + sinf(g) * 0.2f, 0.8f + t * t * 1.0f, cz + cosf(g) * 0.2f, 0.24f * (1 - t * 0.8f), BREW[w][0], BREW[w][1], BREW[w][2]);
        }
    if (w == 1 && meshBoxView(ax - 3.2f, 5, az - 0.6f, ax + 0.4f, 9, az + 2.8f))
        for (int i = 0; i < 10; i++) {                         // sparks off the bowl of fire
            float t = fmodf(s->frame * 0.006f + i * 0.1f, 1.0f), g = i * 2.4f + t * 2;
            puff(ax - 1.5f + sinf(g) * (0.5f + 0.5f * t), 5.6f + t * 3.0f, az + 1.12f + cosf(g) * (0.5f + 0.5f * t), 0.3f * (1 - t), 1.0f, 0.62f - 0.4f * t, 0.12f);
        }
    if (s->questReady && meshBoxView(qx - 0.6f, 4.9f, qz - 0.6f, qx + 0.6f, 6.6f, qz + 0.6f)) {           // a finished quest: "!"
        float y = 5.25f + 0.09f * sinf(s->frame * 0.09f), k = 0.88f + 0.12f * sinf(s->frame * 0.18f), a = s->frame * 0.03f, ca = cosf(a), sa = sinf(a);
        for (int part = 0; part < 2; part++) {
            float h = part ? 0.12f : 0.13f, y0 = part ? y : y + 0.36f, y1 = part ? y + 0.24f : y + 1.05f, t = part ? 0.12f : 0.19f;       // (the bar is wider at its top)
            for (int f = 0; f < 4; f++) {
                float c0 = ca, s0 = sa, sh = (f & 1 ? 0.8f : 1.0f) * k;
                for (int i = 0; i < f; i++) { float q = c0; c0 = -s0; s0 = q; }
                float p[4][3], uv[4][2], col[3] = { 1.0f * sh, 0.8f * sh, 0.2f * sh };
                const float A[4][2] = { { -1, 1 }, { 1, 1 }, { 1, 0 }, { -1, 0 } };
                for (int i = 0; i < 4; i++) {
                    float m = i < 2 ? t : h;
                    p[i][0] = qx + (c0 - s0 * A[i][0]) * m; p[i][1] = i < 2 ? y1 : y0; p[i][2] = qz + (s0 + c0 * A[i][0]) * m;
                    uv[i][0] = (BLDG_TILE[BT_WHITE].x + 8.0f) / BLDG_ATLAS; uv[i][1] = 1 - (BLDG_TILE[BT_WHITE].y + 8.0f) / BLDG_ATLAS;
                }
                meshQuad(TEX_BLDG, p, uv, col);
            }
        }
    }
}
