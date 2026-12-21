// 3D fishing geometry (3D beta). Plain C, no 3DS headers, so the PC preview
// tool (tools/fish3d_preview.c) builds exactly the same scene.
//
// The fish are fishart.c's voxel models (one per species, the same model as its
// Fish Log icon), meshed once, then bent as they swim. Drip fish get shades, a
// gold chain with a diamond, rainbow-shimmer scales and sparkles.
#include "fish3d_types.h"
#include "fishart.h"
#include <math.h>
#include <string.h>

#ifndef M_PI
#define M_PI 3.14159265358979f
#endif

typedef struct { float x, y, z; } V3;
typedef struct { float r, g, b, a; } Col;

static V3   v3(float x, float y, float z) { V3 r = { x, y, z }; return r; }
static V3   add(V3 a, V3 b)     { return v3(a.x + b.x, a.y + b.y, a.z + b.z); }
static V3   sub(V3 a, V3 b)     { return v3(a.x - b.x, a.y - b.y, a.z - b.z); }
static V3   mul(V3 a, float s)  { return v3(a.x * s, a.y * s, a.z * s); }
static float dot(V3 a, V3 b)    { return a.x * b.x + a.y * b.y + a.z * b.z; }
static V3   cross(V3 a, V3 b)   { return v3(a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x); }
static V3   norm(V3 a)          { float l = sqrtf(dot(a, a)); return l > 1e-6f ? mul(a, 1.0f / l) : v3(1, 0, 0); }
static V3   lerp3(V3 a, V3 b, float t) { return add(a, mul(sub(b, a), t)); }
static V3   rotAround(V3 v, V3 k, float ang) {          // Rodrigues: rotate v around unit axis k
    float c = cosf(ang), s = sinf(ang);
    return add(add(mul(v, c), mul(cross(k, v), s)), mul(k, dot(k, v) * (1 - c)));
}
static Col  col(float r, float g, float b, float a) { Col c = { r / 255.0f, g / 255.0f, b / 255.0f, a }; return c; }
static float clampf(float v, float lo, float hi) { return v < lo ? lo : v > hi ? hi : v; }
static uint32_t hash32(uint32_t n) {
    n ^= n >> 16; n *= 0x7feb352du; n ^= n >> 15; n *= 0x846ca68bu; n ^= n >> 16;
    return n;
}
static float frand(uint32_t* s) { *s = hash32(*s + 0x9e3779b9u); return (*s & 0xFFFF) / 65535.0f; }
static Col hue(float h, float a) {                       // h in turns, pastel rainbow
    h -= floorf(h);
    float r = clampf(fabsf(h * 6 - 3) - 1, 0, 1), g = clampf(2 - fabsf(h * 6 - 2), 0, 1), b = clampf(2 - fabsf(h * 6 - 4), 0, 1);
    Col c = { 0.45f + 0.55f * r, 0.45f + 0.55f * g, 0.45f + 0.55f * b, a };
    return c;
}

// ---------------------------------------------------------------------
//  Vertex output
// ---------------------------------------------------------------------
static F3Vtx* B;
static int    N, CAP;
static float  LIGHT[3] = { 1, 1, 1 };

static void put(V3 p, Col c) {
    F3Vtx* o = &B[N++];
    o->x = p.x; o->y = p.y; o->z = p.z;
    o->r = c.r; o->g = c.g; o->b = c.b; o->a = c.a;
}
static Col shadeCol(Col c, float shade, bool glow) {
    if (glow) return c;
    Col o = { c.r * shade * LIGHT[0], c.g * shade * LIGHT[1], c.b * shade * LIGHT[2], c.a };
    return o;
}
static void quad(V3 a, V3 b, V3 c, V3 d, Col k) {
    if (N + 6 > CAP) return;
    put(a, k); put(b, k); put(c, k);
    put(a, k); put(c, k); put(d, k);
}
// A box: center c, half-extent vectors ax (side), ay (up), az (depth)
static void box(V3 c, V3 ax, V3 ay, V3 az, Col k, bool glow) {
    V3 p[8];
    for (int i = 0; i < 8; i++)
        p[i] = add(add(add(c, mul(ax, (i & 1) ? 1.f : -1.f)), mul(ay, (i & 2) ? 1.f : -1.f)), mul(az, (i & 4) ? 1.f : -1.f));
    quad(p[2], p[3], p[7], p[6], shadeCol(k, 1.00f, glow));   // +ay (top)
    quad(p[0], p[4], p[5], p[1], shadeCol(k, 0.55f, glow));   // -ay
    quad(p[1], p[5], p[7], p[3], shadeCol(k, 0.82f, glow));   // +ax
    quad(p[0], p[2], p[6], p[4], shadeCol(k, 0.82f, glow));   // -ax
    quad(p[4], p[6], p[7], p[5], shadeCol(k, 0.68f, glow));   // +az
    quad(p[0], p[1], p[3], p[2], shadeCol(k, 0.68f, glow));   // -az
}
// A thin bar from a to b (rod, fishing line)
static void beam(V3 a, V3 b, float hw, Col k, bool glow) {
    V3 d = sub(b, a);
    V3 s = cross(d, v3(0, 1, 0));
    if (dot(s, s) < 1e-8f) s = v3(1, 0, 0);
    s = norm(s);
    V3 u = norm(cross(s, d));
    box(mul(add(a, b), 0.5f), mul(d, 0.5f), mul(u, hw), mul(s, hw), k, glow);
}
static V3 CAM_R = { 1, 0, 0 }, CAM_U = { 0, 1, 0 };
// A 4-point twinkle that faces the camera
static void sparkle(V3 p, float size, Col k) {
    V3 r = mul(CAM_R, size), u = mul(CAM_U, size), r2 = mul(CAM_R, size * 0.18f), u2 = mul(CAM_U, size * 0.18f);
    quad(sub(sub(p, r), u2), add(sub(p, u2), r), add(add(p, r), u2), sub(add(p, u2), r), k);   // horizontal arm
    quad(sub(sub(p, u), r2), add(sub(p, u), r2), add(add(p, u), r2), sub(add(p, u), r2), k);   // vertical arm
}
// A flat ring on the water
static void ring(V3 c, float rad, float thick, Col k) {
    const int S = 20;
    for (int i = 0; i < S; i++) {
        float a0 = i * 2 * M_PI / S, a1 = (i + 1) * 2 * M_PI / S;
        V3 d0 = v3(cosf(a0), 0, sinf(a0)), d1 = v3(cosf(a1), 0, sinf(a1));
        quad(add(c, mul(d0, rad - thick)), add(c, mul(d1, rad - thick)), add(c, mul(d1, rad + thick)), add(c, mul(d0, rad + thick)), k);
    }
}

// ---------------------------------------------------------------------
//  The fish: fishart.c's models, meshed once and kept (the last few species)
// ---------------------------------------------------------------------
// Quad corners are whole voxels, so a corner is three table lookups and two
// adds. The body bends at the KNOTs: quads are cut there, so nothing tears.
typedef struct { uint8_t x[4], y[4], z[4], col, dir; } FQuad;
#define FQ_MAX   1700
#define FM_SLOTS (F3_MAX_OTHERS + 2)      // everyone's catch at once, plus the Fish Log's
#define KNOT_X   6
#define KNOT_Z   5
typedef struct { int species, n, used; FishArt art; FQuad q[FQ_MAX]; } FishMesh;
static FishMesh fmesh[FM_SLOTS];
static int      fmeshClock;

static void fqCut(FishMesh* m, const FQuad* q, bool ray) {    // cut a quad at the knots it crosses
    const uint8_t* v = ray ? q->z : q->x;
    int step = ray ? KNOT_Z : KNOT_X, lo = 255, hi = 0;
    for (int i = 0; i < 4; i++) { if (v[i] < lo) lo = v[i]; if (v[i] > hi) hi = v[i]; }
    for (int a = lo;; ) {
        int b = (a / step + 1) * step;
        if (b > hi) b = hi;
        if (m->n >= FQ_MAX) return;
        FQuad* o = &m->q[m->n++];
        *o = *q;
        uint8_t* w = ray ? o->z : o->x;
        for (int i = 0; i < 4; i++) w[i] = (uint8_t)(w[i] < a ? a : w[i] > b ? b : w[i]);
        if (b >= hi) return;
        a = b;
    }
}
static const FishMesh* fishMesh(int species) {
    static VoxQuad raw[1400];
    if (species < 0 || species >= FISHART_COUNT) species = 0;
    FishMesh* m = NULL;
    fmeshClock++;
    for (int i = 0; i < FM_SLOTS; i++) if (fmesh[i].used && fmesh[i].species == species) { fmesh[i].used = fmeshClock; return &fmesh[i]; }
    for (int i = 0; i < FM_SLOTS; i++) if (!m || fmesh[i].used < m->used) m = &fmesh[i];      // the one not drawn for longest
    VoxMesh vm = { raw, 0, (int)(sizeof raw / sizeof *raw) };
    m->art = *fishArtBuild(species);
    voxMesh(&vm, 0, 0, 0, 1);
    m->species = species; m->n = 0; m->used = fmeshClock;
    for (int i = 0; i < vm.n; i++) {
        FQuad q;
        float p[4][3];
        voxCorners(&raw[i], p);
        for (int k = 0; k < 4; k++) { q.x[k] = (uint8_t)p[k][0]; q.y[k] = (uint8_t)p[k][1]; q.z[k] = (uint8_t)p[k][2]; }
        q.col = raw[i].col; q.dir = raw[i].dir;
        fqCut(m, &q, m->art.wag == FW_RAY);
    }
    return m;
}

static float knotted(float at, float step, float (*f)(float, float), float phase) {   // f, straight between the knots
    float k = floorf(at / step) * step, t = (at - k) / step;
    return f(k, phase) * (1 - t) + f(k + step, phase) * t;
}
static float swimTail(float x, float ph) { float t = clampf((24 - x) / 24, 0, 1); return 2.6f * t * t * sinf(ph + x * 0.10f); }
static float swimEel(float x, float ph)  { float t = clampf((34 - x) / 34, 0, 1); return 2.4f * (0.25f + 0.75f * t) * sinf(ph + x * 0.26f); }
static float swimRay(float z, float ph)  { float d = fabsf(z - 10) / 10; return 3.4f * d * d * sinf(ph - d * 1.1f); }

// center c, F = head direction, U = up, scale = 1 for its real size, wagSpeed = how hard it swims.
// dark: a silhouette (a fish the Fish Log hasn't seen yet)
static void drawFish(int species, V3 c, V3 F, V3 U, float scale, bool drip, int frame, float wagSpeed, bool dark) {
    const FishMesh* m = fishMesh(species);
    const FishArt* a = &m->art;
    float s = a->size * scale, ph = frame * 0.17f * wagSpeed;
    if (a->wag == FW_PUFF) s *= 1 + 0.05f * sinf(frame * 0.09f);                    // it puffs itself up
    F = norm(F);
    V3 S = norm(cross(F, U));
    U = norm(cross(S, F));
    V3 X[FA_W + 1], Y[FA_H + 1], Z[FA_D + 1];
    for (int i = 0; i <= FA_W; i++) {
        float w = a->wag == FW_RAY ? 0 : a->wag == FW_EEL ? knotted(i, KNOT_X, swimEel, ph) : knotted(i, KNOT_X, swimTail, ph);
        X[i] = add(add(c, mul(F, (i - FA_W * 0.5f) * s)), mul(S, w * s));
    }
    for (int i = 0; i <= FA_H; i++) Y[i] = mul(U, (i - 11.5f) * s);
    for (int i = 0; i <= FA_D; i++) Z[i] = add(mul(S, (i - FA_D * 0.5f) * s), mul(U, a->wag == FW_RAY ? knotted(i, KNOT_Z, swimRay, ph) * s : 0));

    // faces that point well away from the camera are skipped (a margin for perspective and the bend)
    static const float SH[6] = { 0.84f, 0.76f, 1.0f, 0.55f, 0.88f, 0.88f };
    V3 back = cross(CAM_R, CAM_U);
    float d[3] = { dot(F, back), dot(U, back), dot(S, back) };
    Col k[6][FA_PAL];
    bool show[6];
    for (int e = 0; e < 6; e++) {
        show[e] = ((e & 1) ? -d[e >> 1] : d[e >> 1]) > -0.5f;
        for (int i = 1; i < FA_PAL; i++) {
            const VoxCol* p = &a->pal[i];
            if (dark) { float g = 0.55f + 0.45f * SH[e]; k[e][i] = (Col){ 0.07f * g, 0.10f * g, 0.19f * g, 1 }; }
            else k[e][i] = shadeCol(col(p->r, p->g, p->b, 1), SH[e], p->glow);
        }
    }
    for (int i = 0; i < m->n; i++) {
        const FQuad* q = &m->q[i];
        if (!show[q->dir]) continue;
        V3 p[4];
        for (int j = 0; j < 4; j++) {
            const V3 *px = &X[q->x[j]], *py = &Y[q->y[j]], *pz = &Z[q->z[j]];
            p[j] = v3(px->x + py->x + pz->x, px->y + py->y + pz->y, px->z + py->z + pz->z);
        }
        Col kc = k[q->dir][q->col];
        if (drip && !dark && q->y[0] > 9) {                                       // Drip: a rainbow runs down the scales
            Col h = hue(frame * 0.012f - q->x[0] * 0.03f, 1);
            float sh = SH[q->dir] * 0.42f;
            kc.r = kc.r * 0.58f + h.r * sh; kc.g = kc.g * 0.58f + h.g * sh; kc.b = kc.b * 0.58f + h.b * sh;
        }
        quad(p[0], p[1], p[2], p[3], kc);
    }
    if (!drip || dark) return;

    #define AT(px, py) add(X[(int)clampf(px, 0, FA_W)], Y[(int)clampf(py, 0, FA_H)])
    // shades: two black lenses, a bar over the top, a glint that slides across
    V3 e = AT(a->eyeX, a->eyeY + 0.5f);
    float ez = (a->eyeZ + 0.45f) * s, gl = (float)((frame / 3) % 40) / 40 * 3.2f - 1.6f;
    for (int g = -1; g <= 1; g += 2) {
        V3 l = add(e, mul(S, ez * g));
        box(l, mul(F, 2.3f * s), mul(U, 1.45f * s), mul(S, 0.45f * s), col(20, 18, 30, 1), false);
        box(add(add(l, mul(F, clampf(gl, -1.4f, 1.4f) * s)), add(mul(U, 0.5f * s), mul(S, 0.5f * s * g))), mul(F, 0.55f * s), mul(U, 0.45f * s), mul(S, 0.08f * s), col(255, 255, 255, 1), true);
        box(add(add(l, mul(F, -3.6f * s)), mul(U, 0.9f * s)), mul(F, 1.4f * s), mul(U, 0.35f * s), mul(S, 0.35f * s), col(20, 18, 30, 1), false);   // the arms
    }
    box(add(e, mul(U, 1.1f * s)), mul(F, 0.7f * s), mul(U, 0.4f * s), mul(S, ez), col(32, 28, 46, 1), false);
    // a gold chain, link by link, with a diamond that swings
    V3 n = AT(a->neckX, a->neckY);
    float up = (a->neckUp + 0.55f) * s, out = (a->neckZ + 0.55f) * s;
    for (int i = 0; i < 14; i++) {
        float an = i * 2 * (float)M_PI / 14 + 0.22f, cs = cosf(an), sn = sinf(an);
        V3 t = add(mul(U, cs), mul(S, -sn)), r = add(mul(U, sn), mul(S, cs));
        box(add(add(n, mul(U, sn * up)), mul(S, cs * out)), mul(F, (i & 1 ? 0.75f : 0.5f) * s), mul(t, 0.95f * s), mul(r, 0.5f * s),
            i & 1 ? col(255, 214, 70, 1) : col(226, 166, 36, 1), false);
    }
    float sw = sinf(frame * 0.15f) * 0.9f * s;
    V3 dm = add(add(n, mul(U, -up - 1.7f * s)), mul(F, sw));
    box(dm, mul(add(F, U), 0.9f * s), mul(sub(U, F), 0.9f * s), mul(S, 0.8f * s), col(150, 236, 255, 1), true);
    box(dm, mul(add(F, U), 0.45f * s), mul(sub(U, F), 0.45f * s), mul(S, 0.95f * s), col(240, 255, 255, 1), true);
    #undef AT
}
static const char* const SHADOW[5] = {
    "..###...",
    "#######.",
    ".######o",
    "#######.",
    "..###...",
};
// A flat dark fish shape (a shadow seen from above, under the water)
static void fishShadow(V3 c, V3 F, float s, Col k) {
    F = norm(v3(F.x, 0, F.z));
    V3 S = norm(cross(F, v3(0, 1, 0)));
    for (int ry = 0; ry < 5; ry++)
        for (int cx = 0; cx < 8; cx++) {
            if (SHADOW[ry][cx] == '.') continue;
            V3 p = add(add(c, mul(F, (cx - 3.5f) * s)), mul(S, (ry - 2) * s));
            V3 a = mul(F, s * 0.5f), b = mul(S, s * 0.5f);
            quad(sub(sub(p, a), b), add(sub(p, b), a), add(add(p, a), b), sub(add(p, b), a), k);
        }
}

// ---------------------------------------------------------------------
//  Particles: splash droplets and Drip sparkles
// ---------------------------------------------------------------------
#define MAX_PART 96
typedef struct { V3 p, v; int life, max; bool spark; Col c; } Part;
static Part parts[MAX_PART];
static uint32_t rng = 12345;

static void spawn(V3 p, V3 v, int life, bool spark, Col c) {
    for (int i = 0; i < MAX_PART; i++)
        if (parts[i].life <= 0) { parts[i].p = p; parts[i].v = v; parts[i].life = parts[i].max = life; parts[i].spark = spark; parts[i].c = c; return; }
}
static void splash(V3 p, int n, float power) {
    for (int i = 0; i < n; i++) {
        float a = frand(&rng) * 2 * M_PI, sp = (0.015f + frand(&rng) * 0.03f) * power;
        spawn(p, v3(cosf(a) * sp, (0.05f + frand(&rng) * 0.06f) * power, sinf(a) * sp), 40, false, col(225, 240, 255, 0.9f));
    }
}
static void sparkBurst(V3 p, int n, float power) {
    for (int i = 0; i < n; i++) {
        float a = frand(&rng) * 2 * M_PI, b = frand(&rng) * M_PI - M_PI / 2, sp = (0.02f + frand(&rng) * 0.03f) * power;
        Col c = (i % 3 == 0) ? col(255, 215, 80, 1) : hue(frand(&rng), 1);
        spawn(p, v3(cosf(a) * cosf(b) * sp, sinf(b) * sp + 0.01f, sinf(a) * cosf(b) * sp), 50 + (int)(frand(&rng) * 30), true, c);
    }
}

// ---------------------------------------------------------------------
//  Animation state: one per angler (you + up to 3 co-op teammates)
// ---------------------------------------------------------------------
typedef struct {
    bool  inited;
    int   seenLanded, seenLost;
    V3    bobPos, bobTarget;
    int   leapT;                 // frames since the catch leap started, -1 = none
    V3    leapFrom;
    int   leapSp;
    bool  leapDrip;
    int   lostT;                 // the shadow of a fish that got away darting off
    V3    lostPos, lostDir;
    int   stateT, lastState;     // frames in the current state
} Anim;
static Anim  anims[1 + F3_MAX_OTHERS];       // 0 = you, 1.. = teammates by slot
static Anim* A = &anims[0];                  // the angler being stepped / drawn
static int   lastFrame = -1;
static V3    SPOT, FWD, RIGHT, UP = { 0, 1, 0 };

// Pick the angler: their spot on the dock and which way they face
static void useAngler(int i, float x, float y, float z, float yaw) {
    A = &anims[i];
    SPOT = v3(x, y, z);
    FWD = v3(-sinf(yaw), 0, -cosf(yaw));
    RIGHT = norm(cross(FWD, UP));
}
static void basis(const Fish3DView* v) { useAngler(0, v->dockX, v->dockY, v->dockZ, v->yaw); }
static V3 castPoint(const Fish3DView* v, const Fish3DState* s) {
    V3 p = add(add(SPOT, mul(FWD, s->castDist)), mul(RIGHT, s->castSide));
    p.y = v->waterY + 0.02f;
    return p;
}
static V3 handPos(void) { return add(add(add(SPOT, mul(UP, F3_HAND_UP)), mul(RIGHT, F3_HAND_RIGHT)), mul(FWD, F3_HAND_FWD)); }
static V3 rodTip(const Fish3DView* v, const Fish3DState* s) {
    V3 tip = add(add(handPos(), mul(FWD, 1.25f)), mul(UP, 1.05f));
    if (!s->active) return tip;
    if (s->state == F3_BITE) tip = add(tip, mul(UP, -0.12f + 0.05f * sinf(v->frame * 1.3f)));
    if (s->state == F3_REEL) {
        tip = add(add(add(handPos(), mul(FWD, 1.15f)), mul(UP, 0.72f)), mul(RIGHT, (s->fishPos - 0.5f) * 0.45f));
        tip = add(tip, mul(UP, 0.05f * sinf(v->frame * 0.5f)));
    }
    return tip;
}
static V3 leapPos(const Fish3DView* v, int t, float* spin) {
    V3 to = add(add(add(SPOT, mul(FWD, 1.3f)), mul(UP, 1.45f)), mul(RIGHT, 0.55f));
    if (t < 45) {
        float u = t / 45.0f, e = u * u * (3 - 2 * u);
        *spin = u * 4 * M_PI;
        return add(lerp3(A->leapFrom, to, e), mul(UP, sinf(u * M_PI) * 1.6f));
    }
    *spin = 4 * M_PI + 0.45f * sinf((t - 45) * 0.05f);      // shows off its side, swaying
    return add(to, mul(UP, 0.06f * sinf(v->frame * 0.08f)));
}

static void step(const Fish3DView* v, const Fish3DState* s) {
    if (!A->inited) {
        A->inited = true; A->seenLanded = s->landed; A->seenLost = s->lost; A->bobPos = castPoint(v, s);
        A->leapT = A->lostT = -1; A->lastState = -1;
    }
    if (s->state != A->lastState) { A->lastState = s->state; A->stateT = 0; } else A->stateT++;

    // where the bobber should be
    V3 cp = castPoint(v, s);
    if (s->state == F3_REEL) {
        float d = s->castDist * (1 - 0.55f * clampf(s->progress, 0, 1));
        cp = add(add(SPOT, mul(FWD, d)), mul(RIGHT, s->castSide + (s->fishPos - 0.5f) * 2.4f));
        cp.y = v->waterY + 0.02f;
    }
    A->bobTarget = cp;
    if ((s->state == F3_WAIT && A->stateT == 0) || !s->active) A->bobPos = cp;    // a fresh cast lands right there
    else A->bobPos = lerp3(A->bobPos, A->bobTarget, 0.2f);

    if (s->active && s->state == F3_WAIT && A->stateT == 0) splash(A->bobPos, 6, 0.6f);            // plop
    if (s->active && s->state == F3_BITE && A->stateT % 6 == 0) splash(A->bobPos, 3, 0.7f);       // it's biting!
    if (s->active && s->state == F3_REEL) {
        bool inside = s->fishPos >= s->zonePos && s->fishPos <= s->zonePos + s->zoneW;
        if (A->stateT % (inside ? 9 : 3) == 0) splash(A->bobPos, inside ? 1 : 3, inside ? 0.5f : 0.9f);   // fights harder when it's free
        if (s->drip && A->stateT % 5 == 0) sparkBurst(add(A->bobPos, mul(UP, 0.1f)), 1, 0.6f);
    }

    // a fish was landed: it leaps out of the water and up to you
    if (s->landed != A->seenLanded) {
        A->seenLanded = s->landed;
        if (s->species >= 0) {
            A->leapT = 0; A->leapFrom = A->bobPos;
            A->leapSp = s->species;
            A->leapDrip = s->drip;
            splash(A->bobPos, 18, 1.2f);
            if (A->leapDrip) sparkBurst(A->bobPos, 28, 1.2f);
        }
    }
    if (A->leapT >= 0) {
        A->leapT++;
        if (!s->active || s->state != F3_DONE) A->leapT = -1;
        else if (A->leapDrip && A->leapT % 4 == 0) {
            float sp; V3 p = leapPos(v, A->leapT, &sp);
            sparkBurst(p, 1, 0.5f);
        }
        if (A->leapT == 45 && A->leapDrip) { float sp; sparkBurst(leapPos(v, 45, &sp), 20, 0.9f); }
    }
    // a fish got away: splash, and its shadow darts off
    if (s->lost != A->seenLost) {
        A->seenLost = s->lost;
        A->lostT = 0; A->lostPos = A->bobPos; A->lostPos.y = v->waterY - 0.5f;
        float a = frand(&rng) * 2 * M_PI;
        A->lostDir = v3(cosf(a), 0, sinf(a));
        if (dot(A->lostDir, FWD) < 0) A->lostDir = mul(A->lostDir, -1);     // away from the dock
        splash(A->bobPos, 10, 1.0f);
    }
    if (A->lostT >= 0 && ++A->lostT > 50) A->lostT = -1;
}

// Splash droplets and sparkles (shared by every angler), once per frame
static void stepParts(const Fish3DView* v) {
    for (int i = 0; i < MAX_PART; i++) {
        Part* p = &parts[i];
        if (p->life <= 0) continue;
        p->life--;
        p->p = add(p->p, p->v);
        if (p->spark) { p->v = mul(p->v, 0.95f); p->v.y += 0.0004f; }
        else {
            p->v.y -= 0.006f;
            if (p->p.y < v->waterY && p->v.y < 0) p->life = 0;
        }
    }
}

// ---------------------------------------------------------------------
//  The scene
// ---------------------------------------------------------------------
static void lightFrom(const Fish3DView* v) { for (int i = 0; i < 3; i++) LIGHT[i] = clampf(v->light[i], 0.15f, 1.0f); }
static void beginRange(F3Range* r) { r->start = N; }
static void endRange(F3Range* r)   { r->count = N - r->start; }

static void drawAmbientFish(const Fish3DView* v) {
    // six fish shadows lazily swimming loops up and down the river
    float deep = v->waterY - 0.85f;
    for (int i = 0; i < 6; i++) {
        uint32_t h = hash32(i * 977u + 31u);
        float rx = 1.6f + (h % 100) / 100.0f * 2.2f, rz = 3.0f + ((h >> 8) % 100) / 100.0f * 4.0f;
        float zc = 5.0f + i * 5.6f + ((h >> 16) % 100) / 100.0f * 2.0f;
        float sp = (0.004f + ((h >> 4) % 100) / 100.0f * 0.004f) * ((h & 1) ? 1 : -1);
        float a = v->frame * sp + i * 1.7f;
        V3 p = v3(27.6f + rx * cosf(a), deep - 0.15f * (i % 3), zc + rz * sinf(a));
        V3 dir = v3(-rx * sinf(a) * sp, 0, rz * cosf(a) * sp);
        dir = rotAround(norm(dir), UP, 0.25f * sinf(v->frame * 0.2f + i));     // tail wag
        fishShadow(p, dir, 0.075f, col(0, 0, 0, 0.32f));
    }
}

static void drawRod(const Fish3DView* v, const Fish3DState* s) {
    V3 h = handPos(), tip = rodTip(v, s);
    V3 ctrl = add(add(h, mul(FWD, 0.7f)), mul(UP, 0.8f));      // a straight rod bends toward its tip when a fish pulls
    const int SEG = 8;
    // the butt of the rod sticks out behind the hands, and a little reel sits under it
    V3 dir = norm(sub(ctrl, h));
    V3 side = norm(cross(dir, UP)), under = norm(cross(side, dir));    // under: away from the sky, across the rod
    under = mul(under, -1.0f);
    beam(sub(h, mul(dir, 0.17f)), h, 0.04f, col(48, 32, 24, 1), false);
    box(sub(h, mul(dir, 0.18f)), mul(dir, 0.02f), mul(side, 0.045f), mul(under, 0.045f), col(30, 22, 18, 1), false);   // end cap
    V3 reel = add(add(h, mul(dir, 0.09f)), mul(under, 0.075f));
    box(reel, mul(dir, 0.035f), mul(side, 0.055f), mul(under, 0.05f), s->goldRod || s->dripRod ? col(255, 215, 90, 1) : col(150, 155, 165, 1), false);
    box(add(reel, mul(side, 0.075f)), mul(dir, 0.012f), mul(side, 0.02f), mul(under, 0.012f), col(60, 60, 66, 1), false);   // the crank
    box(add(add(reel, mul(side, 0.095f)), mul(under, 0.025f * sinf(v->frame * (s->state == F3_REEL ? 0.6f : 0.0f)))),
        mul(dir, 0.015f), mul(side, 0.012f), mul(under, 0.022f), col(235, 225, 200, 1), false);                           // its knob spins while reeling
    V3 prev = h;
    for (int i = 1; i <= SEG; i++) {
        float t = i / (float)SEG, u = 1 - t;
        V3 p = add(add(mul(h, u * u), mul(ctrl, 2 * u * t)), mul(tip, t * t));
        Col k; bool glow = false;
        if (i <= 3)          k = col(60, 40, 30, 1);                               // grip
        else if (s->dripRod) { k = hue(v->frame * 0.01f + t * 0.6f, 1); glow = true; }   // Drip Lord: rainbow rod
        else if (s->goldRod) k = col(255, 205, 70, 1);                             // Master Angler: gold rod
        else                 k = col(130, 90, 50, 1);
        beam(prev, p, i <= 3 ? 0.035f : 0.022f, k, glow);
        prev = p;
    }
    if (s->dripRod && v->frame % 20 == 0) sparkBurst(tip, 1, 0.4f);
}

static void drawBobber(V3 p) {
    box(add(p, mul(UP, 0.06f)), v3(0.07f, 0, 0), v3(0, 0.05f, 0), v3(0, 0, 0.07f), col(235, 60, 50, 1), false);
    box(add(p, mul(UP, -0.02f)), v3(0.07f, 0, 0), v3(0, 0.03f, 0), v3(0, 0, 0.07f), col(245, 245, 245, 1), false);
    box(add(p, mul(UP, 0.15f)), v3(0.012f, 0, 0), v3(0, 0.04f, 0), v3(0, 0, 0.012f), col(245, 245, 245, 1), false);
}

static void drawLine(const Fish3DView* v, const Fish3DState* s, V3 tip, V3 end, bool taut) {
    const int SEG = 14;
    V3 prev = tip;
    float sag = taut ? 0.0f : 0.35f;
    for (int i = 1; i <= SEG; i++) {
        float t = i / (float)SEG;
        V3 p = lerp3(tip, end, t);
        p.y -= sag * 4 * t * (1 - t);
        if (taut) p = add(p, mul(RIGHT, 0.03f * sinf(v->frame * 0.9f + t * 6) * t * (1 - t) * 4));   // humming line
        beam(prev, p, 0.011f, col(235, 235, 235, 1), false);
        prev = p;
    }
    (void)s;
}

// One angler's share of each layer (A / SPOT / FWD / RIGHT already picked with useAngler)
static void drawUnderOpaque(const Fish3DView* v, const Fish3DState* s) {
    if (s->active && s->state == F3_REEL && s->species >= 0) {     // the fish on the line
        float dir = s->fishVel >= 0 ? 1.f : -1.f;
        V3 F = add(mul(RIGHT, dir), mul(FWD, 0.35f));
        F = rotAround(norm(F), UP, 0.22f * sinf(v->frame * 0.35f));
        V3 p = add(A->bobPos, v3(0, -0.3f + 0.05f * sinf(v->frame * 0.3f), 0));
        p = add(p, mul(FWD, 0.15f));
        drawFish(s->species, p, F, UP, 0.72f, s->drip, v->frame, 2.2f, false);
    }
}
static void drawUnderAlpha(const Fish3DView* v, const Fish3DState* s) {
    float wy = v->waterY;
    bool act = s->active;
    if (act && s->state == F3_WAIT) {
        // a curious shadow circles closer and closer to the bobber
        float d = clampf(s->timer / 55.0f, 0.35f, 3.2f);
        float a = v->frame * 0.03f + d;
        V3 off = add(mul(RIGHT, cosf(a) * d), mul(FWD, sinf(a) * d));
        V3 p = add(A->bobPos, off); p.y = wy - 0.55f;
        V3 tangent = add(mul(RIGHT, -sinf(a)), mul(FWD, cosf(a)));
        V3 F = norm(add(mul(tangent, 0.7f), mul(off, -0.3f / (d + 0.01f))));
        fishShadow(p, F, 0.085f, col(0, 0, 0, 0.38f));
    }
    if (act && s->state == F3_BITE) {
        V3 p = A->bobPos; p.y = wy - 0.45f;
        V3 F = rotAround(FWD, UP, 1.2f + 0.4f * sinf(v->frame * 0.9f));
        fishShadow(add(p, mul(F, -0.2f)), F, 0.09f, col(0, 0, 0, 0.45f));
    }
    if (A->lostT >= 0) {
        V3 p = add(A->lostPos, mul(A->lostDir, A->lostT * 0.09f));
        fishShadow(p, A->lostDir, 0.085f, col(0, 0, 0, 0.4f * (1 - A->lostT / 50.0f)));
    }
    if (act && s->state == F3_REEL && s->drip) {                  // a golden glow under a Drip fish
        V3 p = A->bobPos; p.y = wy - 0.6f;
        ring(p, 0.35f + 0.05f * sinf(v->frame * 0.2f), 0.12f, col(255, 210, 80, 0.35f));
    }
}
static void drawOverOpaque(const Fish3DView* v, const Fish3DState* s) {
    if (s->active && s->showSp < 0) {
        drawRod(v, s);
        V3 tip = rodTip(v, s);
        bool cast = s->state == F3_WAIT || s->state == F3_BITE || s->state == F3_REEL;
        if (cast) {
            V3 b = A->bobPos;
            if (s->state == F3_WAIT) b.y += 0.025f * sinf(v->frame * 0.1f);                   // floating
            if (s->state == F3_WAIT && s->timer < 40 && (v->frame / 6) % 3 == 0) b.y -= 0.03f;  // a nibble
            if (s->state == F3_BITE) b.y -= 0.12f + 0.05f * sinf(v->frame * 0.8f);            // pulled under!
            if (s->state == F3_REEL) b.y -= 0.08f;
            drawLine(v, s, tip, add(b, mul(UP, 0.17f)), s->state == F3_REEL);
            if (s->state != F3_REEL || (v->frame / 3) % 2) drawBobber(b);                      // flickers under the splashes
        } else {
            V3 b = add(tip, mul(UP, -0.5f));                                                  // reeled in: hanging from the tip
            beam(tip, add(b, mul(UP, 0.17f)), 0.011f, col(235, 235, 235, 1), false);
            drawBobber(b);
        }
    }
    if (A->leapT >= 0) {
        float spin;
        V3 p = leapPos(v, A->leapT, &spin);
        float grow = 0.72f + 0.28f * clampf(A->leapT / 45.0f, 0, 1);
        V3 F = rotAround(RIGHT, UP, spin);
        if (A->leapT < 45) F = rotAround(F, norm(cross(F, UP)), 0.6f * sinf(A->leapT / 45.0f * M_PI * 2));   // flips in the air
        else F = rotAround(F, norm(cross(F, UP)), 0.15f * sinf(v->frame * 0.25f));                          // flops about
        for (int i = 0; i < 3; i++) if (LIGHT[i] < 0.62f) LIGHT[i] = 0.62f;                                   // your catch shows, even at night
        drawFish(A->leapSp, p, F, UP, grow, A->leapDrip, v->frame, 1.4f, false);
        lightFrom(v);
    }
}
static void drawOverAlpha(const Fish3DView* v, const Fish3DState* s) {
    float wy = v->waterY;
    if (s->active && (s->state == F3_WAIT || s->state == F3_BITE || s->state == F3_REEL)) {
        V3 c = A->bobPos; c.y = wy + 0.01f;
        int period = s->state == F3_WAIT ? 70 : s->state == F3_BITE ? 16 : 22;
        for (int k = 0; k < 2; k++) {
            int t = (v->frame + k * period / 2) % period;
            float u = t / (float)period;
            ring(c, 0.12f + u * (s->state == F3_WAIT ? 0.5f : 0.7f), 0.012f, col(255, 255, 255, 0.55f * (1 - u)));
        }
        if (s->state == F3_REEL) {
            bool inside = s->fishPos >= s->zonePos && s->fishPos <= s->zonePos + s->zoneW;
            // the catch ring: green while the fish is in the zone, red while it fights free
            ring(c, 0.3f, 0.02f, inside ? col(110, 240, 120, 0.7f) : col(255, 110, 100, 0.6f));
            ring(c, 0.3f + 0.28f * s->progress, 0.015f, col(255, 205, 80, 0.75f));      // grows as it's reeled in
        }
    }
    if (A->leapT >= 0 && A->leapT < 30) {                          // the splash ring where it jumped out
        V3 c = A->leapFrom; c.y = wy + 0.01f;
        float u = A->leapT / 30.0f;
        ring(c, 0.2f + u * 1.1f, 0.03f, col(255, 255, 255, 0.7f * (1 - u)));
        if (A->leapDrip) ring(c, 0.1f + u * 1.5f, 0.03f, col(255, 210, 80, 0.8f * (1 - u)));
    }
    if (A->leapT >= 45 && A->leapDrip) {                           // a halo of twinkles around the Drip fish
        float sp; V3 p = leapPos(v, A->leapT, &sp);
        for (int k = 0; k < 5; k++) {
            float a = v->frame * 0.05f + k * 2 * M_PI / 5;
            V3 q = add(add(p, mul(RIGHT, cosf(a) * 0.55f)), mul(UP, sinf(a) * 0.35f));
            float tw = 0.5f + 0.5f * sinf(v->frame * 0.3f + k * 1.3f);
            sparkle(q, 0.05f + 0.05f * tw, col(255, 230, 120, 0.9f * tw));
        }
    }
}

// ---- the Fish Log's showcase: the selected fish, turning over the river ----
static V3 showPos(const Fish3DView* v) {
    V3 p = add(SPOT, mul(FWD, 2.55f));
    p.y = v->waterY + 1.42f + 0.05f * sinf(v->frame * 0.05f);
    return p;
}
static void drawShowOpaque(const Fish3DView* v, const Fish3DState* s) {
    for (int i = 0; i < 3; i++) if (LIGHT[i] < 0.85f) LIGHT[i] = 0.85f;
    float t = v->frame * 0.015f;
    V3 F = rotAround(RIGHT, UP, t - 0.38f * sinf(2 * t));             // turns, lingering on its sides
    const FishArt* a = &fishMesh(s->showSp)->art;
    drawFish(s->showSp, showPos(v), F, add(UP, mul(FWD, a->flat ? -0.75f : -0.12f)), 0.030f / a->size * (0.75f + 0.25f * a->size / 0.030f), s->showDrip, v->frame, 1, s->showDark);   // rays tip toward you
    lightFrom(v);
}
static void drawShowAlpha(const Fish3DView* v, const Fish3DState* s) {
    V3 w = showPos(v); w.y = v->waterY + 0.01f;
    for (int k = 0; k < 2; k++) {                                  // ripples under it
        float u = ((v->frame + k * 45) % 90) / 90.0f;
        ring(w, 0.25f + u * 0.9f, 0.016f, s->showDrip && !s->showDark ? col(255, 214, 90, 0.6f * (1 - u)) : col(255, 255, 255, 0.5f * (1 - u)));
    }
    if (s->showDark) return;
    V3 p = showPos(v);
    int n = s->showDrip ? 7 : 3;
    for (int k = 0; k < n; k++) {
        float a = v->frame * 0.012f + k * 2.4f, tw = 0.5f + 0.5f * sinf(v->frame * 0.09f + k * 2.1f);
        V3 q = add(add(p, mul(CAM_R, cosf(a) * (0.62f + 0.05f * k))), mul(CAM_U, sinf(a * 1.3f) * 0.42f));
        sparkle(q, 0.02f + 0.05f * tw, s->showDrip ? hue(k * 0.17f + v->frame * 0.004f, tw) : col(255, 255, 255, 0.7f * tw));
    }
}

// Is this angler worth stepping / drawing? (you always are; a teammate only while fishing)
static const Fish3DState* anglerAt(int i, const Fish3DView* v, const Fish3DState* s, const F3Angler* others) {
    if (i == 0) { basis(v); return s; }
    if (!others) return NULL;
    const F3Angler* o = &others[i - 1];
    if (!o->s.active) { anims[i].inited = false; return NULL; }   // starts fresh next time they fish
    useAngler(i, o->x, o->y, o->z, o->yaw);
    return &o->s;
}

void f3Build(F3Vtx* buf, int cap, const Fish3DView* v, const Fish3DState* s, const F3Angler* others,
             const float camRight[3], const float camUp[3], F3Lists* out) {
    B = buf; CAP = cap; N = 0;
    lightFrom(v);
    if (camRight) CAM_R = norm(v3(camRight[0], camRight[1], camRight[2]));
    if (camUp)    CAM_U = norm(v3(camUp[0], camUp[1], camUp[2]));
    const Fish3DState* who[1 + F3_MAX_OTHERS];
    for (int i = 0; i <= F3_MAX_OTHERS; i++) who[i] = anglerAt(i, v, s, others);
    if (v->frame != lastFrame) {
        lastFrame = v->frame;
        for (int i = 0; i <= F3_MAX_OTHERS; i++) if (who[i]) { anglerAt(i, v, s, others); step(v, who[i]); }
        stepParts(v);
    }
#define EACH_ANGLER(fn) for (int i = 0; i <= F3_MAX_OTHERS; i++) if (who[i]) { anglerAt(i, v, s, others); fn(v, who[i]); }

    // ---- under the water, solid: the fish on each line ----
    beginRange(&out->underOpaque);
    EACH_ANGLER(drawUnderOpaque);
    endRange(&out->underOpaque);

    // ---- under the water, see-through: shadows ----
    beginRange(&out->underAlpha);
    if (s->active) drawAmbientFish(v);                             // the river's fish, while you fish
    EACH_ANGLER(drawUnderAlpha);
    endRange(&out->underAlpha);

    // ---- above the water, solid: rods, lines, bobbers, the leaping fish ----
    beginRange(&out->overOpaque);
    EACH_ANGLER(drawOverOpaque);
    if (s->showSp >= 0) { basis(v); drawShowOpaque(v, s); }
    endRange(&out->overOpaque);

    // ---- above the water, see-through: ripples, splashes, sparkles ----
    beginRange(&out->overAlpha);
    EACH_ANGLER(drawOverAlpha);
    if (s->showSp >= 0) { basis(v); drawShowAlpha(v, s); }
    for (int i = 0; i < MAX_PART; i++) {
        Part* p = &parts[i];
        if (p->life <= 0) continue;
        float f = p->life / (float)p->max;
        if (p->spark) { Col c = p->c; c.a = f; sparkle(p->p, 0.025f + 0.04f * f, c); }
        else { Col c = p->c; c.a *= f; box(p->p, v3(0.022f, 0, 0), v3(0, 0.022f, 0), v3(0, 0, 0.022f), c, true); }
    }
    endRange(&out->overAlpha);
#undef EACH_ANGLER
    basis(v);                                                      // f3Camera follows you
    out->total = N;
}

void f3Camera(const Fish3DView* v, const Fish3DState* s, float eye[3], float target[3]) {
    static V3 e, t;
    static int camFrame = -1;
    static bool have;
    basis(v);
    float side = v->crowded ? 0.75f : 1.0f, lift = v->crowded ? 0.45f : 0.0f;       // co-op: don't sit behind the next angler
    V3 eb = add(add(sub(SPOT, mul(FWD, 2.3f)), mul(UP, 2.3f + lift)), mul(RIGHT, 1.7f * side));    // over the right shoulder
    V3 tb = add(add(SPOT, mul(FWD, 4.6f)), mul(UP, -0.6f));
    V3 et = eb, tt = tb;
    if (s->showSp >= 0) {                                          // the Fish Log: right up to the fish it's showing
        tt = add(SPOT, mul(FWD, 2.55f)); tt.y = v->waterY + 1.36f;
        et = add(add(SPOT, mul(FWD, 1.25f)), mul(UP, v->waterY - SPOT.y + 1.64f));
    } else if (s->active) {
        if (!A->inited) A->bobPos = tb;
        if (s->state == F3_WAIT || s->state == F3_BITE) tt = lerp3(tb, A->bobPos, 0.5f);
        if (s->state == F3_REEL) {
            tt = lerp3(SPOT, A->bobPos, 0.75f); tt.y = v->waterY - 0.1f;
            et = add(add(sub(SPOT, mul(FWD, 1.6f)), mul(UP, 2.0f + lift)), mul(RIGHT, 1.5f * side));
        }
        if (A->inited && A->leapT >= 0) {
            float sp; V3 p = leapPos(v, A->leapT, &sp);
            tt = lerp3(tb, p, A->leapT < 45 ? 0.6f : 0.85f);
            if (A->leapT >= 45) et = add(add(sub(SPOT, mul(FWD, 0.9f)), mul(UP, 1.75f + lift * 0.5f)), mul(RIGHT, 1.45f));   // close-up of your catch
        }
    }
    if (!have) { e = et; t = tt; have = true; }
    if (v->frame != camFrame) {
        bool cut = v->frame - camFrame > 30;                       // the camera was somewhere else: start right there
        camFrame = v->frame;
        if (cut) { e = et; t = tt; }
        e = lerp3(e, et, 0.07f);
        t = lerp3(t, tt, 0.09f);
    }
    eye[0] = e.x; eye[1] = e.y; eye[2] = e.z;
    target[0] = t.x; target[1] = t.y; target[2] = t.z;
}
