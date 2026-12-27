// The miner, the co-op partner and the pets as 3D voxel models. See actors3d.h.
//
// The models themselves are built elsewhere (wardrobe3d.c: the miners,
// pets3d.c: the pets, both 1 voxel = 1/28 block); this file caches and
// animates the miners, runs the pets' AI (follow you, dig with you) and
// places everyone in the world each frame.
// Model space: x = the model's right, y = up, -z = the way it faces.
#include "actors3d.h"
#include "laglog.h"
#include "places3d.h"       // a just-adopted pet walks out of the pen first
#include "vox3d.h"
#include "mesh3d.h"
#include "c3parts.h"
#include "cart3d.h"
#include "wardrobe3d.h"
#include "fish3d_types.h"
#include "pets3d.h"
#include "tex3d.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>

#ifndef M_PI
#define M_PI 3.14159265358979f
#endif

static float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static float smooth01(float t) { t = clampf(t, 0, 1); return t * t * (3 - 2 * t); }
static float lerpf(float a, float b, float t) { return a + (b - a) * t; }
static float wrapA(float a) { while (a > M_PI) a -= 2 * M_PI; while (a < -M_PI) a += 2 * M_PI; return a; }
static float approachA(float a, float b, float k) { return wrapA(a + wrapA(b - a) * k); }

// ===================================================================
//  The miner: Wardrobe models are built by wardrobe3d.c (1 voxel = 1/28
//  block), cached here per look and animated part by part.
// ===================================================================
typedef struct {
    int look[4];
    bool used;
    unsigned stamp;
    VoxQuad quads[W3_MAX_QUADS];
    VoxMesh mesh;
    W3Model w;
    signed char far;            // the half-resolution copy: 0 = not needed yet, 1 = built (into the same quads), -1 = no room
    W3Part farPart[NUM_MP];
    float sweepLo, sweepHi;     // the tool along its glint's path (model voxels): where the glint starts and ends
} MinerModel;
#define MINER_CACHE 6
static MinerModel minerCache[MINER_CACHE];
static unsigned cacheClock;

// the way a tool's glint runs (model space): pickaxes from the grip up through the head, drills to the tip
static const float SWEEP_PICK[3] = { 0.0f, 0.55f, -0.83f }, SWEEP_DRILL[3] = { 0.0f, 0.25f, -0.97f };
static void buildMiner(MinerModel* M, const int look[4]) {
    memcpy(M->look, look, sizeof M->look);
    M->mesh.q = M->quads; M->mesh.n = 0; M->mesh.cap = W3_MAX_QUADS;
    wardrobe3dBuild(&M->mesh, &M->w, look);
    M->used = true; M->far = 0;
    const float* d = M->w.drill ? SWEEP_DRILL : SWEEP_PICK;
    M->sweepLo = 1e9f; M->sweepHi = -1e9f;
    static const int PARTS[3] = { MP_PICK, MP_BIT, MP_ROTOR };
    for (int k = 0; k < 3; k++)
        for (int q = M->w.part[PARTS[k]].q0; q < M->w.part[PARTS[k]].q1; q++) {
            float p[4][3];
            voxCorners(&M->quads[q], p);
            for (int c = 0; c < 4; c++) {
                const float* v = p[c];
                float t = v[0] * d[0] + v[1] * d[1] + v[2] * d[2];
                if (t < M->sweepLo) M->sweepLo = t;
                if (t > M->sweepHi) M->sweepHi = t;
            }
        }
    if (M->sweepLo > M->sweepHi) M->sweepLo = M->sweepHi = 0;
}

// Figures farther than this from the camera (co-op partners across the plaza, the title's crowd) are
// drawn from the half-resolution copy, made the first time one is that far. So are closer ones when
// the frame's batches are nearly full (four heavy outfits side by side), or parts would be missing
#define MINER_FAR 5.5f
static bool drawFar;
static void farMiner(MinerModel* M) {
    if (M->far == 0) {
        M->far = wardrobe3dBuildFar(&M->mesh, M->farPart, M->look) ? 1 : -1;
        for (int k = MP_PICK; k < NUM_MP; k++) if (k == MP_PICK || k == MP_BIT || k == MP_ROTOR) M->farPart[k] = M->w.part[k];
    }
    drawFar = M->far == 1;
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

// ===================================================================
//  The pickaxe swing: a short wind-up, a strike that lands on the block
//  3 frames after the tap that hit it, a bounce off it with the head
//  ringing, and back. While mining, the pick waits raised over the
//  shoulder; a tap that comes before the swing is over starts the next
//  one from wherever the arm has got to, so fast mining never jumps.
// ===================================================================
#define SW_STEP     (1.0f / 11.0f)   // walkerStep moves a swing on this much a frame
#define PICK_HIT    0.36f            // where in the swing the head lands
#define PICK_STRIKE 0.16f            // the strike itself, up to the hit: under 2 frames
#define PICK_BOUNCE 0.14f            // the head bouncing off the rock
#define PICK_READY  1.80f            // the arm while mining, between swings: raised, the pick over the shoulder
#define TRAIL_FADE  0.22f            // the swing trail fades for this long after the hit
#define DRILL_PEAK  0.55f            // drills: where a push is all the way in

// One swing's key angles: the arm (radians, + raises it forward) and the wrist (+ cocks the head back)
typedef struct { float ready, up, hit, w0, a0, wr0; } PickArc;
static void pickAt(const PickArc* k, float sw, float* arm, float* wrist) {
    const float tu = PICK_HIT - PICK_STRIKE, tb = PICK_HIT + PICK_BOUNCE;
    if (sw < tu) { float t = smooth01(sw / tu); *arm = lerpf(k->a0, k->up, t); *wrist = lerpf(k->wr0, 0.55f, t); }
    else if (sw < PICK_HIT) { float t = (sw - tu) / PICK_STRIKE; t *= t; *arm = lerpf(k->up, k->hit, t); *wrist = lerpf(0.55f, -0.25f, t); }
    else if (sw < tb) {                                            // the bounce, the head ringing
        float t = (sw - PICK_HIT) / PICK_BOUNCE;
        *arm = k->hit + 0.22f * sinf(t * (float)M_PI);
        *wrist = -0.25f + 0.35f * t + 0.12f * sinf(t * (float)M_PI * 3.0f) * (1.0f - t);
    } else { float t = smooth01((sw - tb) / (1.0f - tb)); *arm = lerpf(k->hit, k->ready, t); *wrist = lerpf(0.10f, k->w0, t); }
}
// ready = the arm between swings, up / hit = wound up / on the block, w0 = the wrist between
// swings, from = the swing phase that this one cut short (0 = none: it starts from ready)
static void pickArc(PickArc* k, float ready, float up, float hit, float w0, float from) {
    k->ready = ready; k->up = up; k->hit = hit; k->w0 = w0;
    k->a0 = ready; k->wr0 = w0;
    if (from > 0) { PickArc p = *k; pickAt(&p, from, &k->a0, &k->wr0); }
}
// The body behind a swing: -1 wound up .. +1 thrown into the strike (from: as pickArc)
static float pickBodyAt(float sw) {
    const float tu = PICK_HIT - PICK_STRIKE;
    if (sw <= 0) return 0;
    if (sw < tu) return -smooth01(sw / tu);
    if (sw < PICK_HIT) return lerpf(-1.0f, 1.0f, (sw - tu) / PICK_STRIKE);
    return 1.0f - smooth01((sw - PICK_HIT) / 0.45f);
}
static float pickBody(float sw, float from) {
    const float tu = PICK_HIT - PICK_STRIKE;
    float w = pickBodyAt(sw);
    if (from > 0 && sw < tu) w += pickBodyAt(from) * (1.0f - smooth01(sw / tu));   // eases out of the last one
    return w;
}

// First person: where the right shoulder sits in front of the camera (x right, y up, -z ahead),
// how the arm is turned (yaw: round to show the tool's side) and the model's size. A pickaxe rests
// upright at the right, winds up over the shoulder and strikes down at the crosshair, the hand
// reaching in as it comes down (FP_R*, model voxels) and drawing back as it winds up (FP_P*);
// it sinks FP_DROP voxels when you're not mining.
#define FP_X       0.64f
#define FP_Y      -0.22f
#define FP_Z      -0.62f
#define FP_YAW     1.25f
#define FP_SCALE   0.60f
#define FP_REST    1.45f
#define FP_READY   1.55f
#define FP_UP      2.05f
#define FP_HIT     1.10f
#define FP_RY      2.0f
#define FP_RZ      8.0f
#define FP_PY      2.0f
#define FP_PZ      1.0f
#define FP_DROP    4.0f
#define FPD_X      0.30f    // drills: held low on the right, the bit just under the crosshair
#define FPD_Y     -0.30f
#define FPD_Z     -0.50f
#define FPD_YAW    0.35f
#define FPD_SCALE  0.72f
#define FPD_AIM    0.20f    // (pitched up this much while digging)

// A pickaxe swing as drawn: its angles, the arm's spread, and first person's reach (fp)
typedef struct { PickArc k; float spread; bool fp; float drop; } PickRig;
static void pickArmXf(VoxXf* x, const VoxXf* shoulder, const PickRig* g, float arm) {
    *x = *shoulder;
    if (g->fp) {
        float r = smooth01((FP_READY - arm) / (FP_READY - FP_HIT)), u = arm > FP_READY ? smooth01((arm - FP_READY) / (FP_UP - FP_READY)) : 0.0f;
        voxXfTrans(x, 0, r * FP_RY + u * FP_PY - g->drop, -r * FP_RZ + u * FP_PZ);
    }
    voxXfRotX(x, arm); voxXfRotZ(x, g->spread);
}

// Fishing pose: the rotations (forward = rotX, out to the side = rotZ) that point an arm
// from its shoulder at a spot given in blocks from the feet (x right, y up, -z forward)
static void armAt(const MinerModel* M, int part, float tx, float ty, float tz, float* fwd, float* side) {
    const float* pv = M->w.part[part].pv;
    float dx = tx / W3_PX - pv[0], dy = ty / W3_PX - pv[1], dz = tz / W3_PX - pv[2];
    float len = pv[1] - (M->w.hipY + 1.0f);                       // shoulder to the middle of the hand
    if (len < 4.0f) len = 4.0f;
    float d = sqrtf(dx * dx + dy * dy + dz * dz);
    if (d > len) { dx *= len / d; dy *= len / d; dz *= len / d; } // out of reach: point straight at it
    *side = asinf(clampf(dx / len, -1, 1));
    *fwd = atan2f(-dz, -dy);
}

static void minerPart(MinerModel* M, int part, const VoxXf* xf, const float L[3]) {
    const W3Part* p = drawFar ? &M->farPart[part] : &M->w.part[part];
    voxDraw(&M->mesh, p->q0, p->q1, xf, M->w.pal, L);
}
static void minerAt(VoxXf* out, const VoxXf* parent, const MinerModel* M, int part) {
    *out = *parent; voxXfTrans(out, M->w.part[part].pv[0], M->w.part[part].pv[1], M->w.part[part].pv[2]);
}

static float sparkEye[3];                  // the camera, for the sparks that face it
static void addSpark(const float p[3], const float v[3], int life, float size, float grav, float r, float g, float b);
static void addStreak(const float p[3], const float v[3], int life, float size, float grav, float r, float g, float b, float streak);
static unsigned drillRng = 12345u;
static float drnd(void) { drillRng = drillRng * 1664525u + 1013904223u; return (float)(drillRng >> 8) / 16777216.0f; }   // 0..1

// ===================================================================
//  Tools in hand: the materials' animation, the wrist, the swing trail
//  and the sparks where the head lands
// ===================================================================
// The tool's materials (vox3d.h VoxMatFx): glows breathe with the frame, and every few seconds a
// glint runs along the tool. Low graphics detail: softer tiles, shine worked out per face.
static void toolFx(const MinerModel* M, int frame) {
    VoxMatFx fx;
    memset(&fx, 0, sizeof fx);
    fx.time = (float)frame;
    memcpy(fx.sweepDir, M->w.drill ? SWEEP_DRILL : SWEEP_PICK, sizeof fx.sweepDir);
    int ph = frame % 170;
    if (ph < 30) {
        fx.sweepW = 4.0f;
        fx.sweepPos = M->sweepLo - 4.0f + (M->sweepHi - M->sweepLo + 8.0f) * (ph / 30.0f);
    }
    fx.detail = c3Detail == C3_DETAIL_LOW ? 1 : 2;
    voxMatFx(&fx);
}
// the tool turned at the wrist (round the grip)
static void wristXf(VoxXf* x, const MinerModel* M, float wrist) {
    if (wrist == 0.0f) return;
    voxXfTrans(x, 0, M->w.handY, 0); voxXfRotX(x, wrist); voxXfTrans(x, 0, -M->w.handY, 0);
}
// The swing trail: the striking tip of the head traced back along the strike, a see-through
// ribbon in the tool's color that fades after the hit. shoulder = the arm's pivot, before it turns.
static void pickTrail(const MinerModel* M, const VoxXf* shoulder, const PickRig* g, float sw) {
    const float tu = PICK_HIT - PICK_STRIKE;
    if (sw < tu + 0.03f || sw > PICK_HIT + TRAIL_FADE) return;
    float t1 = sw < PICK_HIT ? sw : PICK_HIT, t0 = tu - 0.06f;
    float age = sw > PICK_HIT ? (sw - PICK_HIT) / TRAIL_FADE : 0.0f;
    enum { N = 6 };
    float A[N + 1][3], B[N + 1][3], in[3], wd = 0.38f * (1.0f - 0.6f * age);   // (it thins as it fades)
    for (int i = 0; i < 3; i++) in[i] = M->w.headB[i] + (M->w.headA[i] - M->w.headB[i]) * wd;   // the ribbon's inner edge
    for (int i = 0; i <= N; i++) {
        float arm, wr;
        pickAt(&g->k, t1 + (t0 - t1) * i / N, &arm, &wr);           // i = 0: where the head is now
        VoxXf x;
        pickArmXf(&x, shoulder, g, arm); wristXf(&x, M, wr);
        voxXfApply(&x, in, A[i]); voxXfApply(&x, M->w.headB, B[i]);
    }
    float u0, v0, u1, v1;
    tex3dMiscUV(MT_TRAIL, &u0, &v0, &u1, &v1);
    float col[3] = { M->w.trailRgb[0] * (1.1f / 255.0f), M->w.trailRgb[1] * (1.1f / 255.0f), M->w.trailRgb[2] * (1.1f / 255.0f) };
    for (int i = 0; i < N; i++) {
        float ua = u0 + (u1 - u0) * (age + (1.0f - age) * i / N), ub = u0 + (u1 - u0) * (age + (1.0f - age) * (i + 1) / N);
        float q[4][3], uv[4][2] = { { ua, v0 }, { ua, v1 }, { ub, v1 }, { ub, v0 } };
        memcpy(q[0], A[i], sizeof q[0]); memcpy(q[1], B[i], sizeof q[1]); memcpy(q[2], B[i + 1], sizeof q[2]); memcpy(q[3], A[i + 1], sizeof q[3]);
        meshQuad(TEX_MISC, q, uv, col);
    }
}
// What flies off where a pickaxe lands, per crafted pickaxe
enum { IK_SPARK, IK_CHIP, IK_MOTE, IK_GLINT, IK_SHARD };
typedef struct { unsigned char a[3], b[3]; signed char grav; unsigned char n, life, kind; } ImpactFx;
static const ImpactFx IMPACT[W3_FIRST_DRILL] = {
    { { 150, 105, 62 },  { 214, 170, 112 }, 25, 5, 16, IK_CHIP },    // Wooden: wood chips
    { { 255, 165, 70 },  { 255, 228, 150 }, 18, 6, 12, IK_SPARK },   // Copper: orange sparks
    { { 255, 92, 44 },   { 255, 206, 110 }, 18, 7, 12, IK_SPARK },   // Ardite: red-hot sparks
    { { 140, 240, 255 }, { 255, 255, 255 }, 4, 6, 16, IK_GLINT },    // Diamond: cyan glints
    { { 255, 80, 200 },  { 255, 196, 90 },  -6, 6, 22, IK_MOTE },    // Draconium: embers, rising
    { { 160, 205, 255 }, { 255, 255, 255 }, 6, 6, 14, IK_GLINT },    // Mithril: blue-white sparkles
    { { 176, 84, 255 },  { 255, 200, 255 }, -3, 7, 22, IK_MOTE },    // Voidsteel: violet motes
    { { 170, 245, 255 }, { 255, 255, 255 }, 4, 7, 16, IK_GLINT },    // Eternium: rainbow sparkles
    { { 210, 245, 255 }, { 120, 200, 255 }, 22, 6, 18, IK_SHARD },   // Frostite: ice shards
    { { 210, 240, 255 }, { 110, 255, 190 }, 8, 6, 18, IK_SHARD },    // Rimesteel: rime and aurora
    { { 120, 170, 255 }, { 225, 242, 255 }, 6, 7, 16, IK_SPARK },    // Everfrost: frost-rune sparks
};
static void pickImpactFx(const MinerModel* M, const float at[3], const float back[3], int frame, float scale) {
    int t = M->w.tool;
    ImpactFx f;
    if (t >= 0 && t < W3_FIRST_DRILL) f = IMPACT[t];
    else {                                                         // (anything else: sparks in the trail color)
        memcpy(f.a, M->w.trailRgb, 3); f.b[0] = f.b[1] = f.b[2] = 255; f.grav = 18; f.n = 5; f.life = 12; f.kind = IK_SPARK;
    }
    int n = f.n;
    if (c3Detail == C3_DETAIL_LOW) n = (n + 1) / 2;
    for (int i = 0; i < n; i++) {
        float v[3], spd = f.kind == IK_MOTE ? 0.010f : f.kind == IK_SPARK || f.kind == IK_GLINT ? 0.038f : 0.026f;
        for (int k = 0; k < 3; k++) v[k] = (drnd() - 0.5f) * 2.0f * spd + back[k] * spd * 0.8f;
        v[1] += f.kind == IK_MOTE ? 0.004f : 0.018f;
        for (int k = 0; k < 3; k++) v[k] *= scale;
        float m = drnd();
        float c[3] = { (f.a[0] + (f.b[0] - f.a[0]) * m) / 255.0f, (f.a[1] + (f.b[1] - f.a[1]) * m) / 255.0f, (f.a[2] + (f.b[2] - f.a[2]) * m) / 255.0f };
        if (t == 7) {                                              // Eternium: every color
            float h = (frame * 0.05f + i * 0.9f) - floorf((frame * 0.05f + i * 0.9f) / 6.0f) * 6.0f;
            c[0] = 0.55f + 0.45f * clampf(fabsf(h - 3) - 1, 0, 1); c[1] = 0.55f + 0.45f * clampf(2 - fabsf(h - 2), 0, 1); c[2] = 0.55f + 0.45f * clampf(2 - fabsf(h - 4), 0, 1);
        }
        int life = f.life - 3 + (int)(drnd() * 7);
        float g = f.grav * 0.0001f * scale;
        switch (f.kind) {
        case IK_SPARK: addStreak(at, v, life, 0.016f * scale, g, c[0], c[1], c[2], 2.2f); break;
        case IK_GLINT: addStreak(at, v, life, 0.055f * scale, g, c[0], c[1], c[2], -1.0f); break;   // a twinkling star
        case IK_MOTE:  addStreak(at, v, life, 0.030f * scale, g, c[0], c[1], c[2], 0.0f); break;    // a glowing mote
        case IK_CHIP:  addSpark(at, v, life, 0.018f * scale, g, c[0] * 0.8f, c[1] * 0.8f, c[2] * 0.8f); break;
        default:       addSpark(at, v, life, 0.015f * scale, g, c[0], c[1], c[2]); break;        // ice shards
        }
    }
}
// A pickaxe in the right hand (shoulder = the arm's pivot before it turns, arm / wrist = the
// swing's angles now): the tool, the Eternium ring orbiting its head, the trail while it strikes
// and the sparks when it lands (fx: particles and the trail, scale: their size)
static void drawPick(MinerModel* M, const VoxXf* shoulder, const PickRig* g, const Miner3dPose* p,
                     float arm, float wrist, bool fx, float scale, const float L[3]) {
    VoxXf t;
    pickArmXf(&t, shoulder, g, arm);
    wristXf(&t, M, wrist);
    toolFx(M, p->frame);
    minerPart(M, MP_PICK, &t, L);
    if (M->w.part[MP_ROTOR].q1 > M->w.part[MP_ROTOR].q0) {        // Eternium: the ring turns round the head and tilts
        VoxXf r = t;
        voxXfTrans(&r, 0, M->w.handY, M->w.rotorZ);
        voxXfRotY(&r, p->frame * 0.045f); voxXfRotX(&r, 0.35f * sinf(p->frame * 0.021f));
        voxXfTrans(&r, 0, -M->w.handY, -M->w.rotorZ);
        minerPart(M, MP_ROTOR, &r, L);
    }
    voxMatFx(NULL);
    float sw = p->swing;
    if (!fx || sw <= 0) return;
    pickTrail(M, shoulder, g, sw);
    if (sw >= PICK_HIT && sw - SW_STEP < PICK_HIT) {                // it just landed: on the striking tip
        float at[3], sh[3];
        voxXfApply(&t, M->w.headB, at);
        voxXfApply(shoulder, (const float[3]){ 0, 0, 0 }, sh);
        float back[3] = { sh[0] - at[0], 0.0f, sh[2] - at[2] }, bl = sqrtf(back[0] * back[0] + back[2] * back[2]);
        if (bl > 1e-5f) { back[0] /= bl; back[2] /= bl; }
        pickImpactFx(M, at, back, p->frame, scale);
    }
}

// A drill in the right hand (arm = the arm's transform): pitched at the grip, pushed along its
// own axis, shaken, the bit turned round its axis and the rotor ring with it (each style turns its
// own way). The glow breathes at rest and revs bright while it digs; the bit throws sparks /
// chips on every push, and each style gives off its own particles (exhaust, spores, petals...).
// busy 0..1 = how raised / revved it is, push = 0..1 of the thrust, fx = add particles
static void drawDrill(MinerModel* M, const VoxXf* arm, float pitch, float thrust, float jx, float jy, float spin,
                      float busy, float push, int frame, bool fx, float fxScale, const float L[3]) {
    VoxXf t = *arm, b, r;
    voxXfTrans(&t, jx, M->w.handY + jy, 0);
    voxXfRotX(&t, pitch);
    voxXfTrans(&t, 0, -M->w.handY, -thrust);
    int st = M->w.drillStyle;
    if (M->w.glowKey) {                                          // the glow (its material breathes): revs up while digging
        float k = lerpf(0.90f, 1.04f + 0.10f * sinf(frame * 0.9f), busy);
        if (st == W3_DS_ASTRAL || st == W3_DS_CELESTIUM) k += 0.12f * sinf(frame * 0.23f) * sinf(frame * 0.037f);   // twinkle
        VoxCol* c = &M->w.pal[M->w.glowKey];
        int add = (int)(60 * busy * push);                       // white-hot on each push
        for (int i = 0; i < 3; i++) { int v = (int)(M->w.glowRgb[i] * k) + add; (&c->r)[i] = (unsigned char)(v > 255 ? 255 : v < 0 ? 0 : v); }
    }
    toolFx(M, frame);
    minerPart(M, MP_PICK, &t, L);
    float ay = M->w.bitAxisY;
    b = t;
    voxXfTrans(&b, 0, ay, 0); voxXfRotZ(&b, spin); voxXfTrans(&b, 0, -ay, 0);
    minerPart(M, MP_BIT, &b, L);
    // the rotor: the gear counter-turns, the halo and orbit ring drift slowly, petals pinwheel
    float ra = st == W3_DS_STARFORGE ? -spin * 0.5f : st == W3_DS_CELESTIUM ? frame * 0.02f + spin * 0.15f
             : st == W3_DS_NEBULA || st == W3_DS_ASTRAL ? frame * 0.035f + spin * 0.3f : st == W3_DS_BLOOM ? spin * 0.45f + frame * 0.01f
             : spin * 0.6f;
    r = t;
    voxXfTrans(&r, 0, ay, M->w.rotorZ); voxXfRotZ(&r, ra);
    if (st == W3_DS_NEBULA) { voxXfRotX(&r, 0.22f * sinf(frame * 0.05f)); voxXfRotY(&r, 0.22f * cosf(frame * 0.05f)); }   // the ring wobbles
    if (st == W3_DS_CELESTIUM) voxXfScale(&r, 1.0f + 0.04f * sinf(frame * 0.08f));                                    // the halo breathes
    voxXfTrans(&r, 0, -ay, -M->w.rotorZ);
    minerPart(M, MP_ROTOR, &r, L);
    voxMatFx(NULL);
    if (!fx || st < 0) return;
    // ---- particles (world space) ----
    float tip[3], back[3], tb[3] = { M->w.tip[0], M->w.tip[1], M->w.tip[2] + 6.0f };
    voxXfApply(&t, M->w.tip, tip); voxXfApply(&t, tb, back);
    float ax[3] = { tip[0] - back[0], tip[1] - back[1], tip[2] - back[2] };
    float al = sqrtf(ax[0] * ax[0] + ax[1] * ax[1] + ax[2] * ax[2]); if (al < 1e-5f) al = 1;
    for (int i = 0; i < 3; i++) ax[i] /= al;
    static const float CHIP[7][3] = { { 0.95f, 0.82f, 0.62f }, { 0.65f, 1.0f, 0.3f }, { 1.0f, 0.55f, 0.85f }, { 0.8f, 0.75f, 1.0f },
                                      { 1.0f, 0.5f, 0.95f }, { 1.0f, 0.95f, 0.65f }, { 1.0f, 0.62f, 0.2f } };
    const float* cc = CHIP[st];
    if (push > 0.05f && busy > 0.4f) {                           // sparks + chips spraying back off the bit
        float v[3];
        for (int i = 0; i < 3; i++) v[i] = -ax[i] * 0.02f + (drnd() - 0.5f) * 0.028f;
        v[1] += 0.012f;
        bool hot = frame & 1;                                    // a hot spark, then a chip of the drill's color
        addSpark(tip, v, 6 + (int)(drnd() * 7), (hot ? 0.014f : 0.02f) * fxScale, 0.0018f,
                 hot ? 1.0f : cc[0] * 0.85f, hot ? 0.92f : cc[1] * 0.85f, hot ? 0.6f : cc[2] * 0.85f);
    }
    int every = busy > 0.5f ? 4 : 10;                            // the style's own particles
    if (frame % every) return;
    float e[3] = { M->w.emit[0], M->w.emit[1], M->w.emit[2] };
    float v[3] = { 0, 0, 0 }, g = 0, sz = 0.02f, col[3] = { cc[0], cc[1], cc[2] };
    int life = 30;
    switch (st) {
    case W3_DS_MYCELITE:                                         // spores drifting up from the caps
        e[0] += drnd() < 0.5f ? 0 : 3.5f; e[2] += drnd() < 0.5f ? 0 : 6.0f;
        v[0] = (drnd() - 0.5f) * 0.004f; v[1] = 0.004f; v[2] = (drnd() - 0.5f) * 0.004f; g = -0.0001f; life = 50;
        col[0] = 1.0f; col[1] = 0.86f; col[2] = 0.55f; sz = 0.016f; break;
    case W3_DS_VENOM:                                            // bubbles from the tank, a drip off the bit
        if (drnd() < 0.5f) { e[0] = M->w.tip[0]; e[1] = M->w.tip[1] - 2.0f; e[2] = M->w.tip[2] + 3.0f; g = 0.0025f; life = 24; }
        else { e[0] += (drnd() - 0.5f) * 4.0f; v[1] = 0.006f; g = -0.0001f; life = 26; }
        col[0] = 0.5f; col[1] = 1.0f; col[2] = 0.3f; break;
    case W3_DS_BLOOM:                                            // petals tumbling off the flower
        v[0] = (drnd() - 0.5f) * 0.012f; v[1] = 0.006f; v[2] = (drnd() - 0.5f) * 0.012f; g = 0.0004f; life = 55;
        col[0] = 1.0f; col[1] = 0.55f + drnd() * 0.3f; col[2] = 0.82f; sz = 0.02f; break;
    case W3_DS_ASTRAL: case W3_DS_NEBULA: case W3_DS_CELESTIUM:  // stardust twinkling round the housing
        e[0] += (drnd() - 0.5f) * 14.0f; e[1] += (drnd() - 0.5f) * 9.0f; e[2] += (drnd() - 0.5f) * 16.0f;
        v[1] = 0.0015f; life = 22; sz = 0.014f;
        if (st == W3_DS_NEBULA && drnd() < 0.5f) { col[0] = 0.45f; col[1] = 0.85f; col[2] = 1.0f; }
        else if (st != W3_DS_NEBULA) { col[0] = 1.0f; col[1] = 1.0f; col[2] = st == W3_DS_CELESTIUM ? 0.75f : 1.0f; }
        break;
    case W3_DS_STARFORGE:                                        // embers and smoke out of the stacks
        e[0] += drnd() < 0.5f ? -2.0f : 2.0f;
        v[0] = (drnd() - 0.5f) * 0.004f; v[1] = 0.012f + busy * 0.008f; v[2] = (drnd() - 0.5f) * 0.004f; g = 0.0002f; life = 28;
        if (drnd() < 0.4f) { col[0] = 0.42f; col[1] = 0.4f; col[2] = 0.4f; sz = 0.03f; g = -0.0001f; }
        else { col[0] = 1.0f; col[1] = 0.55f + drnd() * 0.3f; col[2] = 0.15f; sz = 0.016f; }
        break;
    }
    float w[3], wv[3];
    voxXfApply(&t, e, w);
    // velocities are in world units (up = +y), so smoke rises whichever way the drill points
    for (int i = 0; i < 3; i++) wv[i] = v[i] * fxScale;
    addSpark(w, wv, life, sz * fxScale, g * fxScale, col[0], col[1], col[2]);
}

// How far a drill push is in (0..1); from = the push that this one cut short
static float drillPushAt(float sw) {
    if (sw <= 0) return 0;
    if (sw < DRILL_PEAK) return sinf(sw / DRILL_PEAK * (float)M_PI * 0.5f);
    return 1.0f - smooth01((sw - DRILL_PEAK) / (1.0f - DRILL_PEAK));
}
static float drillPush(float sw, float from) {
    float k = drillPushAt(sw);
    if (from > 0 && sw < DRILL_PEAK) { float k0 = drillPushAt(from); k = k0 + (1.0f - k0) * k; }
    return k;
}

// The hat's moving pieces (wardrobe3d.h W3_HFX_*). head = the head's transform, ph / st = the
// walk's phase and strength
static void hatPieces(MinerModel* M, const VoxXf* head, const Miner3dPose* p, float ph, float st, const float L[3]) {
    const float t = (float)p->frame;
    for (int i = 0; i < 2; i++) {
        int k = M->w.hatFx[i].kind;
        if (k == W3_HFX_NONE) continue;
        const float *pv = M->w.part[MP_HFX0 + i].pv, *hp = M->w.part[MP_HEAD].pv;
        VoxXf x = *head;
        voxXfTrans(&x, pv[0] - hp[0], pv[1] - hp[1], pv[2] - hp[2]);
        float air = p->air ? 0.35f : 0.0f;
        switch (k) {
        case W3_HFX_SWAY:                                        // the wind, and streaming back as you go (+ rotX tips the top forward, the bottom back)
            voxXfRotX(&x, pv[2] > 8.0f ? -(0.12f + 0.55f * st + air) + 0.10f * sinf(t * 0.21f + ph) * (0.6f + st) : 0.18f * st + 0.05f * sinf(t * 0.05f) + 0.05f * st * sinf(t * 0.4f));
            voxXfRotZ(&x, 0.05f * sinf(t * 0.043f) + 0.05f * st * sinf(t * 0.33f));
            break;
        case W3_HFX_WOBBLE:
            voxXfRotX(&x, 0.05f * sinf(t * 0.07f) + 0.20f * st * sinf(ph * 2.0f)); voxXfRotZ(&x, 0.06f * sinf(t * 0.052f) + 0.16f * st * sinf(ph));
            break;
        case W3_HFX_SWING:
            voxXfRotX(&x, 0.10f * sinf(t * 0.055f + i * 1.7f) - 0.35f * st + 0.20f * st * sinf(ph + i)); voxXfRotZ(&x, 0.06f * sinf(t * 0.041f + i));
            break;
        case W3_HFX_EAR_L: case W3_HFX_EAR_R: {
            int f = (p->frame + (k == W3_HFX_EAR_R ? 97 : 0)) % 211;   // a double flick, each in its own time
            float a = f < 24 ? 0.30f * fabsf(sinf(f * (float)M_PI / 12.0f)) : 0.0f;
            voxXfRotZ(&x, k == W3_HFX_EAR_L ? a : -a); voxXfRotX(&x, -0.12f * st);
            break; }
        case W3_HFX_ORBIT:
            voxXfTrans(&x, 0, 0.9f * sinf(t * 0.045f), 0); voxXfRotY(&x, t * 0.022f);
            break;
        case W3_HFX_HALO:
            voxXfTrans(&x, 0, 1.2f * sinf(t * 0.06f), 0); voxXfRotY(&x, -t * 0.018f);
            break;
        case W3_HFX_FLAME:                                       // licks and leans, taller and shorter
            voxXfRotX(&x, -0.05f - 0.10f * st + 0.04f * sinf(t * 0.31f)); voxXfScale(&x, 1.0f + 0.05f * sinf(t * 0.37f) + 0.03f * sinf(t * 0.83f));
            break;
        case W3_HFX_DRIP: {
            float f = (float)(p->frame % 130) - 90.0f;             // swells, then falls out of sight
            if (f > 0.0f) { if (f > 22.0f) continue; voxXfTrans(&x, 0, -0.06f * f * f, 0); }
            break; }
        }
        minerPart(M, MP_HFX0 + i, &x, L);
    }
}

// What clothes and hats are made of (toolmat3d.h CM_*) breathes and twinkles with the frame; every
// few seconds a glint runs across. Low detail: softer tiles, one shade per face
static void clothFx(int frame) {
    VoxMatFx fx;
    memset(&fx, 0, sizeof fx);
    fx.time = (float)frame;
    int ph = (frame + 60) % 240;
    if (ph < 40 && c3Detail != C3_DETAIL_LOW) {
        fx.sweepDir[0] = 0.8f; fx.sweepDir[1] = 0.6f;
        fx.sweepW = 3.5f; fx.sweepPos = -16.0f + 48.0f * (ph / 40.0f);
    }
    fx.detail = c3Detail == C3_DETAIL_LOW ? 1 : 2;
    fx.faceShine = true;
    voxMatFx(&fx);
}

// One figure. armOnly: just the right arm + its tool (first-person view), with base = camera space
static void minerDraw(MinerModel* M, const Miner3dPose* p, const VoxXf* base, bool armOnly) {
    float st = clampf(p->stride, 0, 1);
    float ph = p->walk * 6.9f;
    float legA = sinf(ph) * 0.65f * st;
    bool hasPick = M->look[3] != -1;
    bool drill = M->w.drill;
    float restR = hasPick ? (drill ? 0.25f : 0.55f) : 0.0f;
    float toolP = 0, thrust = 0, jx = 0, jy = 0, dBusy = 0, push = 0;   // drills: tool pitch at the grip, push, shake, rev
    float armR = restR + legA * 0.35f, armL = -legA * 0.8f, spreadL = -0.08f, spreadR = 0.08f;
    float bob = 2.0f * (fabsf(sinf(ph)) * 0.7f * st + sinf(p->frame * 0.05f) * 0.25f * (1 - st));
    float twist = 0, lean = 0, wrist = 0;
    float legL = legA, legR = -legA;
    PickRig rig;
    memset(&rig, 0, sizeof rig);
    if (p->air) { legL = 0.55f; legR = -0.35f; armL = 0.9f; armR = restR + 0.6f; spreadL = -0.35f; spreadR = 0.35f; }
    if (p->fishing) {                                            // both hands on the rod, standing still
        hasPick = false;
        legL = legR = 0; bob = 2.0f * sinf(p->frame * 0.05f) * 0.25f;
        float sway = 0.15f * sinf(p->frame * 0.031f);              // a slow, patient sway
        armAt(M, MP_ARM_R, F3_HAND_RIGHT + 0.03f, F3_HAND_UP, -F3_HAND_FWD, &armR, &spreadR);
        armAt(M, MP_ARM_L, F3_HAND_RIGHT - 0.12f, F3_HAND_UP + 0.05f, -F3_HAND_FWD - 0.10f, &armL, &spreadL);
        armR += sway * 0.2f; armL += sway * 0.2f;
    } else if (drill && hasPick) {
        // a drill: held level at the hip; mining, it's raised to point where you look, shakes,
        // pushes in on every tap and the bit spins (the left hand comes up to steady it)
        float b = smooth01(p->busy);
        float up = 1.2f, aim = armOnly ? FPD_AIM : clampf(p->headPitch * 2.0f, -0.55f, 0.8f);
        armR = lerpf(armR, up, b);
        toolP = lerpf(-restR - 0.12f, aim - up, b);
        push = drillPush(p->swing, p->swingFrom);
        thrust = 3.2f * push;
        float buzz = b * (0.6f + 0.4f * push);                     // it shakes harder as it bites
        jx = buzz * 0.35f * sinf(p->frame * 2.7f); jy = buzz * 0.3f * sinf(p->frame * 3.9f + 1.0f);
        armR -= 0.10f * push * b;                                  // the arm takes the kick
        dBusy = b;
        armL = lerpf(armL, 0.95f, b); spreadL = lerpf(spreadL, 0.35f, b);
        twist = -0.12f * b; lean = 0.06f * b + 0.03f * push;
    } else if (hasPick) {
        // a pickaxe: raised over the shoulder while mining (ready), wound up, struck down where you look
        float b = smooth01(p->busy), w0 = 0.25f * b;
        pickArc(&rig.k, lerpf(armR, PICK_READY, b), lerpf(2.75f, 2.55f, b), 0.12f + clampf(p->headPitch * 2.0f, -0.3f, 0.9f), w0, p->swingFrom);
        if (p->swing > 0) pickAt(&rig.k, p->swing, &armR, &wrist); else { armR = rig.k.ready; wrist = w0; }
        float w = pickBody(p->swing, p->swingFrom), wound = w < 0 ? -w : 0, thrown = w > 0 ? w : 0;
        twist = -0.06f * b - 0.24f * wound + 0.20f * thrown;      // the shoulders turn back, then throw into it
        lean = 0.03f * b - 0.04f * wound + 0.16f * thrown;
        armL = lerpf(armL, 0.45f, b) + 0.25f * wound - 0.15f * thrown;
    }
    const float* L = p->light;
    VoxXf xf, upper, sh;
    clothFx(p->frame);
    if (armOnly) {
        minerAt(&sh, base, M, MP_ARM_R);
        if (hasPick && !drill) {                                   // first person: its own swing, aimed at the crosshair
            float b = smooth01(p->busy), w0 = 0.15f * b;
            pickArc(&rig.k, lerpf(FP_REST, FP_READY, b) + 0.02f * sinf(p->frame * 0.05f), FP_UP, FP_HIT, w0, p->swingFrom);
            if (p->swing > 0) pickAt(&rig.k, p->swing, &armR, &wrist); else { armR = rig.k.ready; wrist = w0; }
            rig.fp = true; rig.drop = (1.0f - b) * FP_DROP;
            spreadR = 0;
        }
        rig.spread = spreadR;
        pickArmXf(&xf, &sh, &rig, armR);
        minerPart(M, MP_ARM_R, &xf, L);
        if (drill) drawDrill(M, &xf, toolP, thrust, jx, jy, p->spin, dBusy, push, p->frame, true, 0.45f, L);
        else if (hasPick) drawPick(M, &sh, &rig, p, armR, wrist, true, 0.45f, L);
        voxMatFx(NULL);
        return;
    }
    // legs
    minerAt(&xf, base, M, MP_LEG_L); voxXfRotX(&xf, legL); minerPart(M, MP_LEG_L, &xf, L);
    minerAt(&xf, base, M, MP_LEG_R); voxXfRotX(&xf, legR); minerPart(M, MP_LEG_R, &xf, L);
    // upper body: bob, twist and lean around the hips
    float hip = M->w.hipY;
    upper = *base;
    voxXfTrans(&upper, 0, hip + bob, 0); voxXfRotY(&upper, twist); voxXfRotX(&upper, -lean); voxXfTrans(&upper, 0, -hip, 0);
    minerAt(&xf, &upper, M, MP_TORSO); minerPart(M, MP_TORSO, &xf, L);
    // cape / cloak / scarf / tail
    if (M->w.back != W3_BACK_NONE) {
        minerAt(&xf, &upper, M, MP_BACK);
        float t = p->frame * 0.1f;
        if (M->w.back == W3_BACK_TAIL) { voxXfRotY(&xf, sinf(t * 0.6f + ph * 0.5f) * (0.25f + 0.2f * st)); voxXfRotX(&xf, -0.05f * sinf(t * 0.4f)); }
        else if (M->w.back == W3_BACK_SCARF) voxXfRotX(&xf, -(0.1f + 0.45f * st) + sinf(t * 3.0f) * 0.08f * (0.3f + st));
        else voxXfRotX(&xf, -(0.04f + 0.3f * st + (p->air ? 0.35f : 0)) - sinf(t * 0.8f + ph) * 0.03f * (0.5f + st));
        minerPart(M, MP_BACK, &xf, L);
    }
    minerAt(&xf, &upper, M, MP_HEAD); voxXfRotX(&xf, clampf(p->headPitch, -0.45f, 0.45f));
    minerPart(M, MP_HEAD, &xf, L);
    minerPart(M, MP_HAT, &xf, L);
    hatPieces(M, &xf, p, ph, st, L);
    minerAt(&xf, &upper, M, MP_ARM_L); voxXfRotX(&xf, armL); voxXfRotZ(&xf, spreadL);
    minerPart(M, MP_ARM_L, &xf, L);
    minerAt(&sh, &upper, M, MP_ARM_R);
    rig.spread = spreadR;
    pickArmXf(&xf, &sh, &rig, armR);
    minerPart(M, MP_ARM_R, &xf, L);
    if (hasPick && drill) drawDrill(M, &xf, toolP, thrust, jx, jy, p->spin, dBusy, push, p->frame, true, 1.0f, L);
    else if (hasPick) drawPick(M, &sh, &rig, p, armR, wrist, true, 1.0f, L);   // (put away while fishing)
    voxMatFx(NULL);
}

// First person: the right arm and its tool in the corner of the screen (bob = up/down sway while walking)
void actors3dDrawArm(const Miner3dPose* p, const float eye[3], float yaw, float pitch, float bob) {
    voxFrame(eye);
    memcpy(sparkEye, eye, sizeof sparkEye);
    MinerModel* M = minerFor(p->look);
    VoxXf base; voxXfIdent(&base);
    voxXfTrans(&base, eye[0], eye[1] + bob, eye[2]);
    voxXfRotY(&base, yaw); voxXfRotX(&base, pitch);
    if (M->w.drill) {                             // a drill points at the crosshair, a pickaxe stands at the side
        voxXfTrans(&base, FPD_X, FPD_Y, FPD_Z); voxXfRotY(&base, FPD_YAW); voxXfScale(&base, W3_PX * FPD_SCALE);
    } else {
        voxXfTrans(&base, FP_X, FP_Y, FP_Z); voxXfRotY(&base, FP_YAW); voxXfScale(&base, W3_PX * FP_SCALE);
    }
    voxXfTrans(&base, -M->w.part[MP_ARM_R].pv[0], -M->w.part[MP_ARM_R].pv[1], -M->w.part[MP_ARM_R].pv[2]);
    Miner3dPose vp = *p;
    vp.stride = 0;
    vp.headPitch = 0;
    if (M->w.drill && vp.busy < 0.6f) vp.busy = 0.6f;   // a drill stays up in view, half raised, between digs
    minerDraw(M, &vp, &base, true);
}

void actors3dDrawMiner(const Miner3dPose* p, const float camEye[3]) {
    if (!meshBoxView(p->x - 1.5f, p->y - 0.3f, p->z - 1.5f, p->x + 1.5f, p->y + 2.6f, p->z + 1.5f)) return;   // off screen
    voxFrame(camEye);
    memcpy(sparkEye, camEye, sizeof sparkEye);
    MinerModel* M = minerFor(p->look);
    float dx = p->x - camEye[0], dy = p->y + 1.0f - camEye[1], dz = p->z - camEye[2];
    const int need = M->mesh.n * 6 / 10, spare = 1000;                          // (about half its faces look at you; pets, portals, sparks come after it)
    bool tight = meshQuadCount(TEX_MISC) + need + spare > MESH_CAP[TEX_MISC];
    if (tight && meshQuadCount(TEX_VOXW) + need + spare <= MESH_CAP[TEX_VOXW]) { voxSetBatch(TEX_VOXW); tight = false; }   // (a full shop: the town's batch, same texture)
    if (tight || dx * dx + dy * dy + dz * dz > MINER_FAR * MINER_FAR) farMiner(M);
    VoxXf base; voxXfIdent(&base);
    voxXfTrans(&base, p->x, p->y, p->z); voxXfRotY(&base, p->yaw);
    if (p->flip != 0) { voxXfTrans(&base, 0, 0.85f, 0); voxXfRotX(&base, p->flip); voxXfTrans(&base, 0, -0.85f, 0); }
    voxXfScale(&base, W3_PX);
    minerDraw(M, p, &base, false);
    drawFar = false;
    voxSetBatch(TEX_MISC);
}

// ===================================================================
//  Pets: the models and their animation live in pets3d.c
// ===================================================================
#define N_PETS PETS3D_N
static bool petFlies(int pet) { return pets3dFlies(pet); }
bool actors3dPetFlies(int pet) { return pets3dFlies(pet); }

void actors3dDrawPet(int pet, float x, float y, float z, float yaw, float walk, int strike, int frame,
                     int acc, int trick, int trickT, const float light[3], const float camEye[3]) {
    if (pet < 0 || pet >= N_PETS) return;
    if (!meshBoxView(x - 1.6f, y - 0.4f, z - 1.6f, x + 1.6f, y + 2.0f, z + 1.6f)) return;   // off screen: skip the whole model
    voxFrame(camEye);
    pets3dDraw(pet, x, y, z, yaw, walk, strike, frame, acc, trick, trickT, light, camEye);
}

// ===================================================================
//  Sparks (pet poofs, dragon fire, golem dust, tool sparks and glints)
// ===================================================================
#define MAX_SPARK 128
enum { SK_CUBE, SK_STREAK, SK_STAR, SK_DOT };
typedef struct { float p[3], v[3]; int life, max; float size, grav, streak; float rgb[3]; unsigned char kind; } Spark;
static Spark spk[MAX_SPARK];
static int spkNext;
static Spark* newSpark(const float p[3], const float v[3], int life, float size, float grav, float r, float g, float b) {
    Spark* s = &spk[spkNext]; spkNext = (spkNext + 1) % MAX_SPARK;
    memcpy(s->p, p, sizeof s->p); memcpy(s->v, v, sizeof s->v);
    s->life = s->max = life; s->size = size; s->grav = grav; s->rgb[0] = r; s->rgb[1] = g; s->rgb[2] = b;
    s->kind = SK_CUBE; s->streak = 0;
    return s;
}
static void addSpark(const float p[3], const float v[3], int life, float size, float grav, float r, float g, float b) {
    newSpark(p, v, life, size, grav, r, g, b);
}
// streak > 0: a glowing streak, streak frames of movement long; < 0: a twinkling star; 0: a soft glowing dot
static void addStreak(const float p[3], const float v[3], int life, float size, float grav, float r, float g, float b, float streak) {
    Spark* s = newSpark(p, v, life, size, grav, r, g, b);
    s->kind = streak > 0 ? SK_STREAK : streak < 0 ? SK_STAR : SK_DOT; s->streak = fabsf(streak);
}
static void poof(const float p[3], float r, float g, float b) {
    for (int i = 0; i < 8; i++) {
        float a = i * 0.785f, c[3] = { p[0], p[1] + 0.35f, p[2] }, v[3] = { cosf(a) * 0.03f, 0.02f + (i & 1) * 0.015f, sinf(a) * 0.03f };
        addSpark(c, v, 24, 0.06f, 0.0f, r, g, b);
    }
}
static void cross3(const float a[3], const float b[3], float o[3]) {
    o[0] = a[1] * b[2] - a[2] * b[1]; o[1] = a[2] * b[0] - a[0] * b[2]; o[2] = a[0] * b[1] - a[1] * b[0];
}
// A camera-facing glow: a streak from its tail to its head, a turning star (MT_SPARK) or a dot (MT_GLOW)
static void sparkSprite(const Spark* s, float k) {
    float e[3] = { s->p[0] - sparkEye[0], s->p[1] - sparkEye[1], s->p[2] - sparkEye[2] };
    float u0, v0, u1, v1, q[4][3];
    float col[3] = { s->rgb[0] * 1.6f, s->rgb[1] * 1.6f, s->rgb[2] * 1.6f };   // (glows: up to 2x)
    if (s->kind == SK_STREAK) {
        float d[3] = { s->v[0] * s->streak, s->v[1] * s->streak, s->v[2] * s->streak }, x[3];
        cross3(d, e, x);
        float xl = sqrtf(x[0] * x[0] + x[1] * x[1] + x[2] * x[2]);
        if (xl < 1e-7f) return;
        float w = s->size * k / xl;
        for (int i = 0; i < 3; i++) { x[i] *= w; d[i] += d[i] > 0 ? s->size * 0.5f : -s->size * 0.5f; }
        tex3dMiscUV(MT_GLOW, &u0, &v0, &u1, &v1);
        for (int i = 0; i < 3; i++) {
            float h = s->p[i] + d[i] * 0.15f, t = s->p[i] - d[i];  // head a little ahead, tail behind
            q[0][i] = t - x[i]; q[1][i] = h - x[i]; q[2][i] = h + x[i]; q[3][i] = t + x[i];
        }
    } else {
        float up[3] = { 0, 1, 0 }, r[3], u[3];
        cross3(e, up, r);
        float rl = sqrtf(r[0] * r[0] + r[1] * r[1] + r[2] * r[2]);
        if (rl < 1e-7f) return;
        for (int i = 0; i < 3; i++) r[i] /= rl;
        cross3(r, e, u);
        float ul = sqrtf(u[0] * u[0] + u[1] * u[1] + u[2] * u[2]);
        for (int i = 0; i < 3; i++) u[i] /= ul;
        float z = s->size * k, ca = 1.0f, sa = 0.0f;
        if (s->kind == SK_STAR) {                                  // it twinkles as it turns
            float a = s->life * 0.35f;
            ca = cosf(a); sa = sinf(a); z *= 0.75f + 0.25f * sinf(s->life * 1.9f);
        }
        float ax[3], ay[3];
        for (int i = 0; i < 3; i++) { ax[i] = (r[i] * ca + u[i] * sa) * z; ay[i] = (u[i] * ca - r[i] * sa) * z; }
        tex3dMiscUV(s->kind == SK_STAR ? MT_SPARK : MT_GLOW, &u0, &v0, &u1, &v1);
        for (int i = 0; i < 3; i++) {
            q[0][i] = s->p[i] - ax[i] - ay[i]; q[1][i] = s->p[i] + ax[i] - ay[i];
            q[2][i] = s->p[i] + ax[i] + ay[i]; q[3][i] = s->p[i] - ax[i] + ay[i];
        }
    }
    float uv[4][2] = { { u0, v0 }, { u1, v0 }, { u1, v1 }, { u0, v1 } };
    meshQuad(TEX_MISC, q, uv, col);
}
static void sparksTickDraw(void) {
    for (int i = 0; i < MAX_SPARK; i++) {
        Spark* s = &spk[i];
        if (s->life <= 0) continue;
        s->life--;
        for (int k = 0; k < 3; k++) s->p[k] += s->v[k];
        s->v[1] -= s->grav;
        float k = 0.4f + 0.6f * s->life / (float)s->max;
        if (s->kind == SK_CUBE) voxGlowCube(s->p, s->size * k, s->rgb);
        else sparkSprite(s, k);
    }
}

void actors3dTickSparks(void) { sparksTickDraw(); }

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

typedef struct { float yaw, stride, swing, busy, lastX, lastZ, from, spin; int lastSwing, sinceSwing; bool init; } Walker;
static Walker you, mate[C3_MATES];
static bool lookDrill(const int look[4]) { int t = wardrobe3dPickModel(look[3]); return t >= W3_FIRST_DRILL; }

// faceCam: first-person view, the body always turns with the camera (chase: the
// player model must follow the character in FPV, for you and for teammates)
// A tap starts a swing; one that comes after the last swing landed (a drill: pushed all the way
// in) starts the next from wherever it had got to. drill: look's tool is a drill
static void walkerStep(Walker* w, float x, float z, float camYaw, bool newSwing, bool faceCam, bool drill, float* moved) {
    float dx = x - w->lastX, dz = z - w->lastZ, d = sqrtf(dx * dx + dz * dz);
    if (!w->init || d > 1.2f) { w->init = true; w->yaw = camYaw; d = 0; }
    w->lastX = x; w->lastZ = z;
    if (newSwing) {
        if (w->swing <= 0) { w->swing = 0.001f; w->from = 0; }
        else if (w->swing >= (drill ? DRILL_PEAK : PICK_HIT)) { w->from = w->swing; w->swing = 0.001f; }
    }
    if (w->swing > 0) { w->swing += SW_STEP; if (w->swing >= 1.0f) { w->swing = 0; w->from = 0; } }
    if (newSwing) w->sinceSwing = 0; else if (w->sinceSwing < 999) w->sinceSwing++;
    w->busy += ((w->sinceSwing < 30 ? 1.0f : 0.0f) - w->busy) * (w->sinceSwing < 30 ? 0.3f : 0.08f);
    // a drill's bit: idles slowly, revs up while mining and winds down after (turned on, never reset,
    // so it never jumps; 40 pi = whole turns of the bit and of every rotor, which turn at 0.15..0.6x)
    w->spin += 0.05f + 0.75f * smooth01(w->busy);
    if (w->spin > 40.0f * (float)M_PI) w->spin -= 40.0f * (float)M_PI;
    float want = w->yaw;
    if (faceCam || w->sinceSwing < 40) want = camYaw;           // FPV / mining: face where you look
    else if (d > 0.004f) want = atan2f(-dx, -dz);               // walking: face the way you go
    w->yaw = approachA(w->yaw, want, faceCam ? 0.6f : w->sinceSwing < 40 ? 0.45f : 0.28f);
    w->stride += ((d > 0.004f ? 1.0f : 0.0f) - w->stride) * 0.25f;
    *moved = d;
}

// ---- pets ----
// Pets follow you everywhere (town, Riverside, the cave, rooms) and only go to a
// block while main.c keeps handing them one (actors3dPetReady every frame: it does
// that while you're digging and the Pets tab is on Mining). Blocks, buildings and
// walls are solid for them; boxed in for a while, they pop over with a poof.
typedef struct {
    int pet;
    float x, y, z, yaw, walk;
    int tx, ty, targetAge, goalTx, goalTy;
    bool arrived, placed;
    int strike;
    float jump;                // how high a ground pet hops to reach its block
    int stuck;                 // frames it couldn't get on (blocks in the way)
    int call;                  // frames left of "come here!" (Pets tab Call): hurries to you
    int hop;                   // frames left of a happy hop (it reached you after a call)
    int idleT;                 // frames it has stood around: time for a trick?
    int trick, trickT;         // >= 0: doing TRICK_*, trickT frames left
    int trickWant;             // the trick you asked for, as soon as it stands still (-1 = none)
} Pet3;
static Pet3 pets3[2];

static bool cellSolid(const C3State* s, int x, int y3, int z3) {
    if (x < 0 || x >= CHUNK_W || y3 < 0 || y3 >= CHUNK_H || z3 < 0 || z3 >= c3FloorD(s->cave, s->floor)) return false;
    int row = c3Row(y3, z3);
    if (s->bossActive && x >= s->bossX0 && x < s->bossX0 + s->bossCells && row >= s->bossY0 && row < s->bossY0 + s->bossCells) return true;
    return s->grid[row * C3_COLS + x] != 0;
}

// Is this point inside a block of the floor being dug? (pets: x, z on the ground plan, y = height)
static bool petPointSolid(const C3State* s, float x, float y, float z) {
    if (s->room != 0) return false;                                // (rooms: no blocks)
    float zt = c3FloorFrontZ(s);
    if (z > zt) return false;                                      // the dug-out tunnel in front of the floor
    int x3 = (int)floorf(x + CHUNK_W * 0.5f), y3 = (int)floorf(y), z3 = (int)floorf(zt - z);
    if (z3 >= c3FloorD(s->cave, s->floor)) return true;            // rock beyond the floor
    if (y3 < 0) y3 = 0;
    return cellSolid(s, x3, y3, z3);
}
// Does a pet's body (a box of half-size r round x, z, from y to y + 0.5) touch a block, a wall
// or a building? Town, the entrance tunnel and rooms use the player's own feet test.
static bool petBodySolid(const C3State* s, float x, float y, float z, float r) {
    bool outside = s->room != 0 || z > -ENTRY_LEN;
    for (int c = 0; c < 4; c++) {
        float px = x + ((c & 1) ? r : -r), pz = z + ((c & 2) ? r : -r);
        if (outside) { if (c3pFeetSolid(s, px, pz)) return true; continue; }
        if (fabsf(px) > CHUNK_W * 0.5f - 0.02f) return true;       // the floor's side walls
        if (petPointSolid(s, px, y + 0.05f, pz) || petPointSolid(s, px, y + 0.5f, pz)) return true;
    }
    return false;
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
        if (nx < 0 || nx >= CHUNK_W || ny < 0 || ny >= CHUNK_H || nz >= c3FloorD(s->cave, s->floor)) open = false;
        else if (nz < 0) open = true;                              // the dug-out space in front of the floor
        else open = !cellSolid(s, nx, ny, nz);
        if (!open) continue;
        float p[3] = { c[0] + D[i][0], c[1] + D[i][1], c[2] - D[i][2] };
        float dx = p[0] - c3p.x, dz = p[2] - c3p.z;
        float score = dx * dx + dz * dz + (D[i][1] > 0 && !petFlies(pet) ? 6.0f : 0.0f);
        if (score < best) { best = score; memcpy(n, p, sizeof n); bx = nx; by = ny; bz = nz; }
    }
    bool fly = petFlies(pet);
    // stand off the face by the model's reach (snout, claws, half its lunge: pets3dReach), so
    // nothing sinks into the block; if that spot is rock, back off to the middle of the open cell
    float dist = 0.5f + pets3dReach(pet) + 0.04f;
    for (int k = 0; k < 3; k++) g[k] = c[k] + (n[k] - c[k]) * dist;
    if (petPointSolid(s, g[0], fly ? c[1] - 0.25f : (float)by + 0.1f, g[2])) {
        dist = 1.0f;
        for (int k = 0; k < 3; k++) g[k] = n[k];
    }
    if (fly) g[1] = c[1] - 0.25f;
    else {
        int gy = 0;
        for (int yy = by - 1; yy >= 0; yy--) if (bz >= 0 && cellSolid(s, bx, yy, bz)) { gy = yy + 1; break; }
        g[1] = (float)gy;
    }
    *jump = fly ? 0 : clampf(c[1] - 0.45f - g[1], 0, 2.2f);
    *faceYaw = atan2f(-(c[0] - g[0]), -(c[2] - g[2]));
}

static void petPoof(const Pet3* p, float r, float g, float b) { float a[3] = { p->x, p->y, p->z }; poof(a, r, g, b); }

// Where pet slot k trails you: a little behind, one on each side; in a narrow dig or
// next to a wall, right behind you, else at your feet
static void petFollowSpot(const C3State* s, int k, int id, float out[3]) {
    float sy = sinf(you.yaw), cy = cosf(you.yaw), side = k ? 1.0f : -1.0f, r = pets3dHalf(id) * 0.5f;
    out[0] = c3p.x + cy * side * 0.85f + sy * 0.6f; out[1] = c3p.y; out[2] = c3p.z - sy * side * 0.85f + cy * 0.6f;
    if (petFlies(id)) out[1] = c3p.y + pets3dHover(id);
    if (petBodySolid(s, out[0], out[1], out[2], r)) {
        out[0] = c3p.x + sy * (0.7f + 0.35f * k); out[2] = c3p.z + cy * (0.7f + 0.35f * k);
        if (petBodySolid(s, out[0], out[1], out[2], r)) { out[0] = c3p.x; out[2] = c3p.z; }
    }
}

static void petsUpdate(const C3State* s, const C3Camera* cam) {
    // the first pet went to rest and the second moved up to slot 1: it keeps walking where it was
    if (s->pets[0] >= 0 && s->pets[0] != pets3[0].pet && pets3[1].placed && pets3[1].pet == s->pets[0]) {
        if (pets3[0].placed && pets3[0].pet >= 0) petPoof(&pets3[0], 0.9f, 0.85f, 1.0f);
        pets3[0] = pets3[1];
        pets3[1].placed = false; pets3[1].pet = -1;
    }
    for (int k = 0; k < 2; k++) {
        Pet3* p = &pets3[k];
        int id = s->pets[k];
        if (id < 0 || id >= N_PETS) {
            if (p->placed && p->pet >= 0) petPoof(p, 0.9f, 0.85f, 1.0f);   // sent to rest: off it goes
            p->pet = -1; p->placed = false; p->call = 0; continue;
        }
        float follow[3];
        petFollowSpot(s, k, id, follow);
        {   // just adopted at the Pet Corner: it's still walking out of the pen (places3d.c draws it)
            float ax, ay, az, ayaw;
            int ad = places3dAdoptState(id, &ax, &ay, &az, &ayaw);
            if (ad == 1) { p->pet = -1; p->placed = false; continue; }
            if (ad == 2) {                                         // it reached you: from here on it follows you
                p->pet = id; p->placed = true; p->x = ax; p->y = ay; p->z = az; p->yaw = ayaw;
                p->tx = -1; p->arrived = false; p->strike = 0; p->stuck = 0; p->trick = p->trickWant = -1; p->idleT = 0; p->call = 0; p->hop = 0;
                places3dAdoptDone();
            }
        }
        if (id != p->pet || !p->placed) {                          // just called out: pops in beside you
            p->pet = id; p->placed = true; p->x = follow[0]; p->y = follow[1]; p->z = follow[2]; p->yaw = you.yaw;
            p->tx = -1; p->arrived = false; p->strike = 0; p->stuck = 0; p->trick = p->trickWant = -1; p->idleT = 0;
            petPoof(p, 1.0f, 0.95f, 0.7f);
        }
        if (p->targetAge < 1000) p->targetAge++;
        float g[3], faceYaw = you.yaw;
        bool working = p->call <= 0 && p->tx >= 0 && p->targetAge < 6 && !s->cleared && s->room == 0 &&
                       p->tx < C3_COLS && p->ty < C3_ROWS && s->grid[p->ty * C3_COLS + p->tx] != 0;
        if (s->bossActive && p->call <= 0 && p->tx >= 0 && p->targetAge < 6 && !s->cleared && s->room == 0) working = true;
        if (working) petGoal(s, id, p->tx, p->ty, g, &faceYaw, &p->jump);
        else {
            memcpy(g, follow, sizeof g); p->jump = 0;
            float lx = c3p.x - p->x, lz = c3p.z - p->z;            // waiting by you: look at you
            if (lx * lx + lz * lz > 0.01f) faceYaw = atan2f(-lx, -lz);
        }
        float dx = g[0] - p->x, dy = g[1] - p->y, dz = g[2] - p->z, d = sqrtf(dx * dx + dz * dz);
        float moved = 0, r = pets3dHalf(id);
        bool farCall = p->call > 0 && d > 5.0f;
        if (d > 14.0f || fabsf(dy) > 6.0f || farCall) {           // too far to walk (town <-> deep floor, a room) or called: pop over
            petPoof(p, 1, 1, 0.9f);
            p->x = g[0]; p->y = g[1]; p->z = g[2]; p->stuck = 0;
            petPoof(p, 1.0f, farCall ? 0.6f : 1.0f, farCall ? 0.8f : 0.9f);   // (called: a pink one)
            if (farCall) p->hop = 22;
        } else if (d > 0.02f) {
            float sp = pets3dSpeed(id) * (d > 3.0f ? 2.2f : 1.0f) * (p->call > 0 ? 2.0f : 1.0f);
            if (!working && s->walkMul > 1.0f && s->walkMul <= 4.0f) sp *= s->walkMul;   // keep up with a Walk Speed upgrade
            if (!working && c3p.riding) sp *= 2.5f;                                       // and with the Mine Cart
            float step = sp < d ? sp : d;
            float nx = p->x + dx / d * step, nz = p->z + dz / d * step;
            // solid things slide it along; boxed in a while (or already stuck inside one): pop over
            bool inRock = petBodySolid(s, p->x, p->y, p->z, r);         // (already in one: just walk out)
            if (!inRock && petBodySolid(s, nx, p->y, nz, r)) {
                if (!petBodySolid(s, nx, p->y, p->z, r)) nz = p->z;
                else if (!petBodySolid(s, p->x, p->y, nz, r)) nx = p->x;
                else { nx = p->x; nz = p->z; }
            }
            float mx = nx - p->x, mz = nz - p->z, got = sqrtf(mx * mx + mz * mz);
            if (got < step * 0.3f) p->stuck++; else p->stuck = 0;
            if (p->stuck > 25 && !petBodySolid(s, g[0], g[1], g[2], r * 0.5f)) {
                petPoof(p, 1, 1, 0.9f);
                nx = g[0]; nz = g[2]; p->y = g[1]; got = 0; p->stuck = 0;
                p->x = nx; p->z = nz;
                petPoof(p, 1, 1, 0.9f);
            }
            p->x = nx; p->z = nz;
            moved = got;
            if (got > 0.004f) p->yaw = approachA(p->yaw, atan2f(-mx, -mz), 0.3f);
        }
        p->y += dy * (petFlies(id) ? 0.12f : 0.25f);
        if (moved < 0.004f) p->yaw = approachA(p->yaw, faceYaw, 0.2f);
        p->walk += moved;
        p->arrived = working && d < 0.15f && fabsf(dy) < 0.3f;
        p->goalTx = p->tx; p->goalTy = p->ty;
        if (p->strike > 0) p->strike--;
        if (p->call > 0) {
            p->call--;
            if (d < 0.3f && p->hop == 0) { p->hop = 22; p->call = 0; }    // made it: a happy hop
        }
        if (p->hop > 0) p->hop--;

        // tricks (pets3d.c): the one you asked for as soon as it stands still, else now and then one it
        // knows, while nothing's going on in town
        bool calm = moved < 0.004f && !working && p->strike == 0 && p->hop == 0;
        if (p->trick >= 0) {
            if (--p->trickT <= 0 || !calm) { p->trick = -1; p->idleT = 0; }          // done, or off after you
        } else if (p->trickWant >= 0) {
            if (calm) { p->trick = p->trickWant; p->trickT = pets3dTrickLen(p->trick); p->trickWant = -1; p->call = 0; }
            else if (++p->idleT > 300) p->trickWant = -1;                              // never got to it
        } else if (calm && p->call == 0 && s->room == 0 && !c3InCave() && s->petTricks[k]) {
            if (++p->idleT >= 420 + k * 170) {                                         // every 7-10 seconds, never both at once
                int know = s->petTricks[k], n = 0, pick;
                for (int q = 0; q < TRICK_N; q++) n += know >> q & 1;
                pick = (int)((unsigned)(s->frame / 7 + k * 3) % (unsigned)n);
                if (know >> TRICK_STAR & 1 && (s->frame / 5 & 1)) pick = n - 1;       // its own trick more often
                for (int q = 0; q < TRICK_N; q++) if (know >> q & 1 && pick-- == 0) { p->trick = q; p->trickT = pets3dTrickLen(q); break; }
                p->idleT = 0;
            }
        } else p->idleT = 0;

        // draw (skip when it's off in the fog)
        float ex = p->x - cam->eye[0], ez = p->z - cam->eye[2];
        if (ex * ex + ez * ez > (cam->fogFar + 3) * (cam->fogFar + 3)) continue;
        float L[3];
        c3pLight(p->x, p->y + 0.4f, p->z, 1.0f, L);
        for (int i = 0; i < 3; i++) if (L[i] < 0.32f) L[i] = 0.32f;    // pets stay readable in dark tunnels
        float hop = 0;
        if (p->strike > 0 && p->jump > 0) hop = p->jump * sinf((1.0f - p->strike / 14.0f) * M_PI);
        if (p->hop > 0) hop += 0.28f * sinf((1.0f - p->hop / 22.0f) * M_PI);
        actors3dDrawPet(id, p->x, p->y + hop, p->z, p->yaw, moved > 0.004f ? p->walk : 0.0f, p->strike, s->frame + k * 37,
                        s->petAcc[k], p->trick, p->trickT, L, cam->eye);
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

void actors3dPetCall(int slot) {
    Pet3* p = &pets3[slot & 1];
    p->call = 150;
    p->tx = -1;
    p->hop = 0;
}

bool actors3dPetTrick(int slot, int trick) {
    Pet3* p = &pets3[slot & 1];
    if (!live3d() || p->pet < 0 || !p->placed || trick < 0 || trick >= TRICK_N) return false;
    p->trick = -1; p->trickWant = trick; p->idleT = 0;
    if (p->tx >= 0 && p->targetAge < 6) actors3dPetCall(slot);     // it's digging: comes to you first
    return true;
}
int actors3dPetTrickNow(int slot) {
    const Pet3* p = &pets3[slot & 1];
    return p->pet < 0 || !p->placed ? -1 : p->trick >= 0 ? p->trick : p->trickWant;
}

void actors3dPetHit(int slot) {
    Pet3* p = &pets3[slot & 1];
    p->strike = 14;
    if (!live3d() || p->pet < 0) return;
    if (p->pet >= N_PETS) return;
    // each pet's hit effect: n sparks dist blocks in front at height h; fwd = a stream that flies
    // forward (breath / thrown embers), else a burst off the block face; grav < 0 floats up (spores)
    typedef struct { int n, life; float dist, h, fwd, up, grav, size, r, g, b; } PetFx;
    static const PetFx PFX[N_PETS] = {
        { 0, 0,  0, 0, 0, 0, 0, 0, 0, 0, 0 },                                    // Mole
        { 0, 0,  0, 0, 0, 0, 0, 0, 0, 0, 0 },                                    // Bat
        { 5, 20, 0.50f, 0.30f, 0,      0.030f,  0.0020f, 0.05f, 0.75f, 0.74f, 0.70f },   // Rock Golem: dust
        { 6, 16, 0.60f, 0.62f, 0.035f, 0.006f, -0.0010f, 0.07f, 1.00f, 0.60f, 0.15f },   // Baby Dragon: fire
        { 5, 18, 0.70f, 0.30f, 0,      0.032f,  0.0022f, 0.05f, 1.00f, 0.50f, 0.12f },   // Magma Crab: lava spatter
        { 6, 18, 0.40f, 0.70f, 0.030f, 0.012f,  0.0015f, 0.05f, 1.00f, 0.70f, 0.20f },   // Cinder Imp: embers
        { 4, 18, 0.75f, 0.45f, 0,      0.025f,  0.0015f, 0.04f, 0.60f, 0.95f, 1.00f },   // Crystal Fox: glints
        { 6, 22, 0.60f, 0.50f, 0,      0.030f,  0.0020f, 0.05f, 0.95f, 0.98f, 1.00f },   // Yeti Cub: snow
        { 3, 20, 0.60f, 0.60f, 0,      0.018f,  0.0008f, 0.04f, 0.92f, 0.94f, 1.00f },   // Snow Owl: feathers
        { 6, 30, 0.60f, 0.50f, 0,      0.014f, -0.0004f, 0.045f, 0.50f, 1.00f, 0.75f },  // Shroomling: spores
        { 5, 26, 0.90f, 0.30f, 0,      0.016f, -0.0003f, 0.045f, 0.75f, 1.00f, 0.45f },  // Spore Toad: spores
        { 5, 26, 0.60f, 0.60f, 0,      0.012f, -0.0003f, 0.04f, 0.70f, 1.00f, 0.85f },   // Glow Moth: glow dust
        { 5, 20, 0.50f, 0.15f, 0,      0.030f,  0.0020f, 0.05f, 1.00f, 0.93f, 0.55f },   // Moon Rabbit: moon dust
        { 6, 22, 0.70f, 0.50f, 0,      0.025f,  0.0010f, 0.045f, 0.60f, 0.85f, 1.00f },  // Star Whale: stardust
        { 6, 18, 0.60f, 0.60f, 0.030f, 0.010f, -0.0008f, 0.065f, 1.00f, 0.75f, 0.30f },  // Astral Phoenix: flame
    };
    const PetFx* e = &PFX[p->pet];
    float fx = -sinf(p->yaw), fz = -cosf(p->yaw);
    for (int i = 0; i < e->n; i++) {
        float o[3] = { p->x + fx * e->dist, p->y + e->h, p->z + fz * e->dist }, v[3];
        if (e->fwd > 0) {
            float sp = e->fwd + i * 0.006f;
            v[0] = fx * sp + (i - e->n * 0.5f) * 0.004f; v[1] = e->up * (i & 1); v[2] = fz * sp;
        } else {
            v[0] = (i - (e->n - 1) * 0.5f) * 0.012f; v[1] = e->up; v[2] = (i & 1) * 0.01f - 0.005f;
        }
        float k = (e->fwd > 0 && (i & 1)) ? 0.75f : 1.0f;            // flames: alternate a hotter / redder spark
        addSpark(o, v, e->life + (e->fwd > 0 ? i : 0), e->size, e->grav, e->r, e->g * k, e->b);
    }
}

// ---- the frame ----
// The World Brews at work on you: a few glowing motes round the miner, each brew moving its
// own way. Embers rise, snow circles, spores bob, stardust twinkles. No state: all from the frame.
static void brewAura(int brews, float x, float y, float z, int frame) {
    int n = c3Detail == C3_DETAIL_LOW ? 3 : 5;
    for (int b = 0; b < 4; b++) {
        if (!(brews >> b & 1)) continue;
        for (int i = 0; i < n; i++) {
            float a = 6.2832f * i / n + b * 0.8f, p[3], half, rgb[3];
            if (b == 0) {                                   // Ember Tonic
                float t = ((frame + i * 97 / n) % 97) / 97.0f, r = 0.52f - 0.2f * t;
                a += frame * 0.01f + t * 1.6f;
                p[0] = x + cosf(a) * r; p[1] = y + 0.1f + 1.7f * t; p[2] = z + sinf(a) * r;
                half = 0.045f * (1 - t * t);
                rgb[0] = 1; rgb[1] = 0.75f - 0.5f * t; rgb[2] = 0.2f * (1 - t);
            } else if (b == 1) {                            // Frost Draught
                a -= frame * 0.035f;
                p[0] = x + cosf(a) * 0.6f; p[1] = y + 0.75f + 0.3f * sinf(a * 2 + frame * 0.012f); p[2] = z + sinf(a) * 0.6f;
                half = i & 1 ? 0.034f : 0.046f;
                rgb[0] = 0.6f; rgb[1] = 0.88f; rgb[2] = 1;
            } else if (b == 2) {                            // Spore Tea
                a += frame * 0.008f;
                float r = 0.55f + 0.08f * sinf(frame * 0.03f + i * 2);
                p[0] = x + cosf(a) * r; p[1] = y + 0.35f + 0.22f * i + 0.1f * sinf(frame * 0.04f + i * 1.7f); p[2] = z + sinf(a) * r;
                half = 0.03f + 0.012f * sinf(frame * 0.06f + i);
                rgb[0] = 0.6f; rgb[1] = 1; rgb[2] = 0.35f;
            } else {                                        // Stardust Elixir
                int cyc = frame + i * 44 / n, k = cyc / 44;                      // each twinkle lights up somewhere new
                float t = (cyc % 44) / 44.0f;
                a = (k * 7 + i * 3) % 13 * 0.4833f;
                p[0] = x + cosf(a) * 0.55f; p[1] = y + 0.25f + (k * 5 + i * 4) % 11 * 0.14f; p[2] = z + sinf(a) * 0.55f;
                half = 0.055f * sinf(t * 3.1416f);
                bool gold = (k + i) & 1;
                rgb[0] = gold ? 1 : 0.8f; rgb[1] = gold ? 0.85f : 0.55f; rgb[2] = gold ? 0.4f : 1;
            }
            voxGlowCube(p, half, rgb);
        }
    }
}

// Right in front of a camera that doesn't follow you (C3Camera.filming): not drawn, or they'd hide everything
static bool inLens(const C3Camera* cam, float x, float z) {
    float dx = x - cam->eye[0], dz = z - cam->eye[2];
    return cam->filming && dx * dx + dz * dz < 3.2f * 3.2f;
}
void actors3dBuild(const C3State* s, const C3Camera* cam) {
    S3 = s;
    readyCalls = 0;
    voxFrame(cam->eye);

    // you
    float moved;
    bool newSwing = c3p.swing > you.lastSwing;
    you.lastSwing = c3p.swing;
    walkerStep(&you, c3p.x, c3p.z, c3p.yaw, newSwing, !c3p.thirdPerson && !c3p.riding, lookDrill(lookYou), &moved);
    Miner3dPose pose;
    memset(&pose, 0, sizeof pose);
    pose.x = c3p.x; pose.y = c3p.y + cart3dLift(0) + c3DeckLift(s, c3p.x, c3p.z); pose.z = c3p.z; pose.yaw = you.yaw;   // riding: stands in the Mine Cart
    pose.walk = c3p.walk; pose.stride = c3p.riding ? 0 : you.stride; pose.air = !c3p.ground;
    pose.fishing = s->fishing;                                     // the rod in both hands, the pickaxe put away
    if (pose.fishing) { pose.stride = 0; pose.air = false; pose.yaw = c3p.yaw; pose.swing = 0; }
    pose.swing = you.swing; pose.swingFrom = you.from; pose.busy = you.busy; pose.spin = you.spin;
    if (s->dressing) { pose.yaw = c3p.yaw; pose.stride = 0; pose.air = false; }
    memcpy(pose.look, lookYou, sizeof pose.look);
    pose.headPitch = c3p.pitch * 0.5f;
    pose.frame = s->frame;
    c3pLight(c3p.x, c3p.y + 0.9f, c3p.z, 1.0f, pose.light);
    if (s->dressing) for (int i = 0; i < 3; i++) if (pose.light[i] < 0.9f) pose.light[i] = 0.9f;   // the wardrobe's lamp: colors read at night
    float ex = cam->eye[0] - c3p.x, ey = cam->eye[1] - (c3p.y + 1.35f), ez = cam->eye[2] - c3p.z;
    bool camAtYou = ex * ex + ey * ey + ez * ez < 0.8f * 0.8f;     // not the fishing camera
    // the whole miner when the camera is behind you, or somewhere else entirely
    // (fishing in first person moves the camera over your shoulder: you must still show)
    if (s->hideYou || inLens(cam, c3p.x, c3p.z)) { }               // the Trophy Walk's camera; the rebirth blast's
    else if (s->dressing || (c3p.thirdPerson && (c3p.camDist > 0.6f || cam->filming)) || (!c3p.thirdPerson && !camAtYou)) {
        actors3dDrawMiner(&pose, cam->eye);
        if (s->brews && !s->fishing) brewAura(s->brews, pose.x, pose.y, pose.z, s->frame);
    }
    else if (!c3p.thirdPerson && camAtYou && !c3p.riding && lookYou[3] != -1) {
        // first person: your right arm and pickaxe in the corner of the screen
        actors3dDrawArm(&pose, cam->eye, cam->yaw, cam->pitch, c3HeadBob ? sinf(c3p.walk * 6.9f) * 0.012f * you.stride : 0.0f);
    }

    // co-op teammates (up to 3), each in their own Wardrobe look
    for (int i = 0; i < C3_MATES; i++) {
        const C3Mate* m = &s->mate[i];
        Walker* w = &mate[i];
        if (!m->on) { w->init = false; continue; }
        int anim = m->anim & 3;
        bool ns = (anim == 2 && w->lastSwing != 2);
        w->lastSwing = anim;
        walkerStep(w, m->x, m->z, m->yaw, ns, (m->anim & C3_ANIM_FPV) && !m->riding, lookDrill(m->look), &moved);
        static float mateWalk[C3_MATES];
        mateWalk[i] += moved;
        float dx = m->x - cam->eye[0], dz = m->z - cam->eye[2];
        if (dx * dx + dz * dz < (cam->fogFar + 3) * (cam->fogFar + 3) && !inLens(cam, m->x, m->z)) {
            Miner3dPose mp;
            memset(&mp, 0, sizeof mp);
            mp.x = m->x; mp.y = m->riding ? cart3dLift(1) : m->y + c3DeckLift(s, m->x, m->z); mp.z = m->z; mp.yaw = w->yaw;   // riding the Mine Cart: up in it
            mp.walk = mateWalk[i]; mp.stride = m->riding ? 0 : w->stride; mp.swing = w->swing; mp.swingFrom = w->from; mp.busy = w->busy;
            mp.spin = w->spin;
            if (m->fishing) { mp.fishing = true; mp.stride = 0; mp.swing = 0; mp.busy = 0; mp.yaw = m->yaw; }   // fishing off their dock spot
            memcpy(mp.look, m->look, sizeof mp.look);
            mp.frame = s->frame + 50 + i * 23;
            c3pLight(mp.x, mp.y + 0.9f, mp.z, 1.0f, mp.light);
            actors3dDrawMiner(&mp, cam->eye);
        }
    }

    int was = lagPart(LAG_PETS);
    petsUpdate(s, cam);
    lagPart(was);
    voxFrame(cam->eye);
    memcpy(sparkEye, cam->eye, sizeof sparkEye);
    sparksTickDraw();
}
