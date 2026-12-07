// 3D fishing geometry (3D beta). Plain C, no 3DS headers, so the PC preview
// tool (tools/fish3d_preview.c) builds exactly the same scene.
//
// Everything is made of little boxes ("voxels"), so the fish are the original
// 8 x 5 pixel fish from riverside.c's drawFishIcon, extruded into 3D, in the
// same colors as their Fish Log icons. Drip fish get shades, a gold chain with
// a diamond, rainbow-shimmer scales and sparkles.
#include "fish3d_types.h"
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
//  The fish: riverside.c's 8 x 5 pixel fish, extruded
// ---------------------------------------------------------------------
static const char* const FISHPIX[5] = {
    "..###...",
    "#######.",
    ".######o",
    "#######.",
    "..###...",
};
// center c, F = head direction, U = up, s = size of one pixel
static void voxFish(V3 c, V3 F, V3 U, float s, Col body, bool drip, int frame, bool glowAll) {
    F = norm(F); U = norm(U);
    V3 S = norm(cross(F, U));
    for (int ry = 0; ry < 5; ry++)
        for (int cx = 0; cx < 8; cx++) {
            char ch = FISHPIX[ry][cx];
            if (ch == '.') continue;
            bool thick = cx >= 2 && cx <= 6 && ry >= 1 && ry <= 3;
            float hd = thick ? 1.5f * s : 0.5f * s;
            V3 p = add(add(c, mul(F, (cx - 3.5f) * s)), mul(U, (2 - ry) * s));
            Col k = body;
            if (ch == 'o') k = col(20, 20, 30, 1);
            else if (ry == 1) {                                   // the light stripe on the back
                k.r = (body.r + 1) * 0.5f; k.g = (body.g + 1) * 0.5f; k.b = (body.b + 1) * 0.5f;
                if (drip) {                                        // Drip: rainbow shimmer runs down the scales
                    Col h = hue(frame * 0.012f - cx * 0.11f, 1);
                    k.r = (k.r + h.r) * 0.5f; k.g = (k.g + h.g) * 0.5f; k.b = (k.b + h.b) * 0.5f;
                }
            }
            box(p, mul(F, s * 0.5f), mul(U, s * 0.5f), mul(S, hd), k, glowAll);
        }
    // eyes on both sides (2D: the dark pixel at column 5, row 1)
    V3 e = add(add(c, mul(F, 1.5f * s)), mul(U, 1 * s));
    if (!drip) box(e, mul(F, s * 0.5f), mul(U, s * 0.5f), mul(S, 1.5f * s + 0.03f), col(20, 20, 30, 1), glowAll);
    else {
        // shades: a black bar across both eyes, with a glint on each lens
        box(add(e, mul(F, 0.3f * s)), mul(F, s * 1.15f), mul(U, s * 0.5f), mul(S, 1.5f * s + 0.25f * s), col(18, 16, 26, 1), false);
        V3 g = add(add(e, mul(F, 0.8f * s)), mul(U, 0.25f * s));
        box(add(g, mul(S,  1.75f * s + 0.02f)), mul(F, s * 0.22f), mul(U, s * 0.18f), mul(S, 0.02f), col(255, 255, 255, 1), true);
        box(add(g, mul(S, -1.75f * s - 0.02f)), mul(F, s * 0.22f), mul(U, s * 0.18f), mul(S, 0.02f), col(255, 255, 255, 1), true);
        // gold chain round the neck, and a diamond hanging off it
        V3 n = add(add(c, mul(F, 0.9f * s)), mul(U, -0.35f * s));
        box(n, mul(F, s * 0.32f), mul(U, s * 1.6f), mul(S, 1.5f * s + 0.18f * s), col(250, 205, 60, 1), false);
        float sw = sinf(frame * 0.15f) * 0.3f * s;                // the diamond swings a little
        box(add(add(n, mul(U, -2.0f * s)), mul(F, sw)), mul(F, s * 0.38f), mul(U, s * 0.38f), mul(S, s * 0.38f), col(160, 240, 255, 1), true);
    }
}
// A flat dark fish shape (a shadow seen from above, under the water)
static void fishShadow(V3 c, V3 F, float s, Col k) {
    F = norm(v3(F.x, 0, F.z));
    V3 S = norm(cross(F, v3(0, 1, 0)));
    for (int ry = 0; ry < 5; ry++)
        for (int cx = 0; cx < 8; cx++) {
            if (FISHPIX[ry][cx] == '.') continue;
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
//  Animation state
// ---------------------------------------------------------------------
static int   lastFrame = -1;
static bool  inited;
static int   seenLanded, seenLost;
static V3    bobPos, bobTarget;
static int   leapT = -1;                 // frames since the catch leap started, -1 = none
static V3    leapFrom;
static Col   leapCol;
static bool  leapDrip;
static int   lostT = -1;                 // the shadow of a fish that got away darting off
static V3    lostPos, lostDir;
static int   stateT, lastState = -1;     // frames in the current state
static V3    SPOT, FWD, RIGHT, UP = { 0, 1, 0 };

static void basis(const Fish3DView* v) {
    SPOT = v3(v->dockX, v->dockY, v->dockZ);
    FWD = v3(-sinf(v->yaw), 0, -cosf(v->yaw));
    RIGHT = norm(cross(FWD, UP));
}
static V3 castPoint(const Fish3DView* v, const Fish3DState* s) {
    V3 p = add(add(SPOT, mul(FWD, s->castDist)), mul(RIGHT, s->castSide));
    p.y = v->waterY + 0.02f;
    return p;
}
static V3 handPos(void) { return add(add(add(SPOT, mul(UP, 0.72f)), mul(RIGHT, 0.22f)), mul(FWD, 0.12f)); }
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
        return add(lerp3(leapFrom, to, e), mul(UP, sinf(u * M_PI) * 1.6f));
    }
    *spin = 4 * M_PI + 0.45f * sinf((t - 45) * 0.05f);      // shows off its side, swaying
    return add(to, mul(UP, 0.06f * sinf(v->frame * 0.08f)));
}

static void step(const Fish3DView* v, const Fish3DState* s) {
    if (!inited) { inited = true; seenLanded = s->landed; seenLost = s->lost; bobPos = castPoint(v, s); }
    if (s->state != lastState) { lastState = s->state; stateT = 0; } else stateT++;

    // where the bobber should be
    V3 cp = castPoint(v, s);
    if (s->state == F3_REEL) {
        float d = s->castDist * (1 - 0.55f * clampf(s->progress, 0, 1));
        cp = add(add(SPOT, mul(FWD, d)), mul(RIGHT, s->castSide + (s->fishPos - 0.5f) * 2.4f));
        cp.y = v->waterY + 0.02f;
    }
    bobTarget = cp;
    if ((s->state == F3_WAIT && stateT == 0) || !s->active) bobPos = cp;    // a fresh cast lands right there
    else bobPos = lerp3(bobPos, bobTarget, 0.2f);

    if (s->active && s->state == F3_WAIT && stateT == 0) splash(bobPos, 6, 0.6f);            // plop
    if (s->active && s->state == F3_BITE && stateT % 6 == 0) splash(bobPos, 3, 0.7f);       // it's biting!
    if (s->active && s->state == F3_REEL) {
        bool inside = s->fishPos >= s->zonePos && s->fishPos <= s->zonePos + s->zoneW;
        if (stateT % (inside ? 9 : 3) == 0) splash(bobPos, inside ? 1 : 3, inside ? 0.5f : 0.9f);   // fights harder when it's free
        if (s->drip && stateT % 5 == 0) sparkBurst(add(bobPos, mul(UP, 0.1f)), 1, 0.6f);
    }

    // a fish was landed: it leaps out of the water and up to you
    if (s->landed != seenLanded) {
        seenLanded = s->landed;
        if (s->species >= 0) {
            leapT = 0; leapFrom = bobPos;
            leapCol = col(s->r, s->g, s->b, 1);
            leapDrip = s->drip;
            splash(bobPos, 18, 1.2f);
            if (leapDrip) sparkBurst(bobPos, 28, 1.2f);
        }
    }
    if (leapT >= 0) {
        leapT++;
        if (!s->active || s->state != F3_DONE) leapT = -1;
        else if (leapDrip && leapT % 4 == 0) {
            float sp; V3 p = leapPos(v, leapT, &sp);
            sparkBurst(p, 1, 0.5f);
        }
        if (leapT == 45 && leapDrip) { float sp; sparkBurst(leapPos(v, 45, &sp), 20, 0.9f); }
    }
    // a fish got away: splash, and its shadow darts off
    if (s->lost != seenLost) {
        seenLost = s->lost;
        lostT = 0; lostPos = bobPos; lostPos.y = v->waterY - 0.5f;
        float a = frand(&rng) * 2 * M_PI;
        lostDir = v3(cosf(a), 0, sinf(a));
        if (dot(lostDir, FWD) < 0) lostDir = mul(lostDir, -1);     // away from the dock
        splash(bobPos, 10, 1.0f);
    }
    if (lostT >= 0 && ++lostT > 50) lostT = -1;

    // particles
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

void f3Build(F3Vtx* buf, int cap, const Fish3DView* v, const Fish3DState* s,
             const float camRight[3], const float camUp[3], F3Lists* out) {
    B = buf; CAP = cap; N = 0;
    for (int i = 0; i < 3; i++) LIGHT[i] = clampf(v->light[i], 0.15f, 1.0f);
    if (camRight) CAM_R = norm(v3(camRight[0], camRight[1], camRight[2]));
    if (camUp)    CAM_U = norm(v3(camUp[0], camUp[1], camUp[2]));
    basis(v);
    if (v->frame != lastFrame) { lastFrame = v->frame; step(v, s); }

    bool act = s->active;
    float wy = v->waterY;

    // ---- under the water, solid: the fish on your line ----
    beginRange(&out->underOpaque);
    if (act && s->state == F3_REEL && s->species >= 0) {
        float dir = s->fishVel >= 0 ? 1.f : -1.f;
        V3 F = add(mul(RIGHT, dir), mul(FWD, 0.35f));
        F = rotAround(norm(F), UP, 0.35f * sinf(v->frame * 0.6f));
        V3 p = add(bobPos, v3(0, -0.3f + 0.05f * sinf(v->frame * 0.3f), 0));
        p = add(p, mul(FWD, 0.15f));
        voxFish(p, F, UP, 0.075f, col(s->r, s->g, s->b, 1), s->drip, v->frame, false);
    }
    endRange(&out->underOpaque);

    // ---- under the water, see-through: shadows ----
    beginRange(&out->underAlpha);
    drawAmbientFish(v);
    if (act && s->state == F3_WAIT) {
        // a curious shadow circles closer and closer to the bobber
        float d = clampf(s->timer / 55.0f, 0.35f, 3.2f);
        float a = v->frame * 0.03f + d;
        V3 off = add(mul(RIGHT, cosf(a) * d), mul(FWD, sinf(a) * d));
        V3 p = add(bobPos, off); p.y = wy - 0.55f;
        V3 tangent = add(mul(RIGHT, -sinf(a)), mul(FWD, cosf(a)));
        V3 F = norm(add(mul(tangent, 0.7f), mul(off, -0.3f / (d + 0.01f))));
        fishShadow(p, F, 0.085f, col(0, 0, 0, 0.38f));
    }
    if (act && s->state == F3_BITE) {
        V3 p = bobPos; p.y = wy - 0.45f;
        V3 F = rotAround(FWD, UP, 1.2f + 0.4f * sinf(v->frame * 0.9f));
        fishShadow(add(p, mul(F, -0.2f)), F, 0.09f, col(0, 0, 0, 0.45f));
    }
    if (lostT >= 0) {
        V3 p = add(lostPos, mul(lostDir, lostT * 0.09f));
        fishShadow(p, lostDir, 0.085f, col(0, 0, 0, 0.4f * (1 - lostT / 50.0f)));
    }
    if (act && s->state == F3_REEL && s->drip) {                  // a golden glow under a Drip fish
        V3 p = bobPos; p.y = wy - 0.6f;
        ring(p, 0.35f + 0.05f * sinf(v->frame * 0.2f), 0.12f, col(255, 210, 80, 0.35f));
    }
    endRange(&out->underAlpha);

    // ---- above the water, solid: rod, line, bobber, the leaping fish ----
    beginRange(&out->overOpaque);
    if (act) {
        drawRod(v, s);
        V3 tip = rodTip(v, s);
        bool cast = s->state == F3_WAIT || s->state == F3_BITE || s->state == F3_REEL;
        if (cast) {
            V3 b = bobPos;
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
    if (leapT >= 0) {
        float spin;
        V3 p = leapPos(v, leapT, &spin);
        float grow = 0.075f + 0.035f * clampf(leapT / 45.0f, 0, 1);
        V3 F = rotAround(RIGHT, UP, spin);
        if (leapT < 45) F = rotAround(F, norm(cross(F, UP)), 0.6f * sinf(leapT / 45.0f * M_PI * 2));   // flips in the air
        else F = rotAround(F, norm(cross(F, UP)), 0.15f * sinf(v->frame * 0.25f));                    // flops about
        voxFish(p, F, UP, grow, leapCol, leapDrip, v->frame, false);
    }
    endRange(&out->overOpaque);

    // ---- above the water, see-through: ripples, splashes, sparkles ----
    beginRange(&out->overAlpha);
    if (act && (s->state == F3_WAIT || s->state == F3_BITE || s->state == F3_REEL)) {
        V3 c = bobPos; c.y = wy + 0.01f;
        int period = s->state == F3_WAIT ? 70 : s->state == F3_BITE ? 16 : 22;
        for (int k = 0; k < 2; k++) {
            int t = (v->frame + k * period / 2) % period;
            float u = t / (float)period;
            ring(c, 0.12f + u * (s->state == F3_WAIT ? 0.5f : 0.7f), 0.012f, col(255, 255, 255, 0.55f * (1 - u)));
        }
        if (s->state == F3_REEL) {
            bool inside = s->fishPos >= s->zonePos && s->fishPos <= s->zonePos + s->zoneW;
            // the catch ring: green while the fish is in your zone, red while it fights free
            ring(c, 0.3f, 0.02f, inside ? col(110, 240, 120, 0.7f) : col(255, 110, 100, 0.6f));
            ring(c, 0.3f + 0.28f * s->progress, 0.015f, col(255, 205, 80, 0.75f));      // grows as you reel it in
        }
    }
    if (leapT >= 0 && leapT < 30) {                                // the splash ring where it jumped out
        V3 c = leapFrom; c.y = wy + 0.01f;
        float u = leapT / 30.0f;
        ring(c, 0.2f + u * 1.1f, 0.03f, col(255, 255, 255, 0.7f * (1 - u)));
        if (leapDrip) ring(c, 0.1f + u * 1.5f, 0.03f, col(255, 210, 80, 0.8f * (1 - u)));
    }
    if (leapT >= 45 && leapDrip) {                                 // a halo of twinkles around the Drip fish
        float sp; V3 p = leapPos(v, leapT, &sp);
        for (int k = 0; k < 5; k++) {
            float a = v->frame * 0.05f + k * 2 * M_PI / 5;
            V3 q = add(add(p, mul(RIGHT, cosf(a) * 0.55f)), mul(UP, sinf(a) * 0.35f));
            float tw = 0.5f + 0.5f * sinf(v->frame * 0.3f + k * 1.3f);
            sparkle(q, 0.05f + 0.05f * tw, col(255, 230, 120, 0.9f * tw));
        }
    }
    for (int i = 0; i < MAX_PART; i++) {
        Part* p = &parts[i];
        if (p->life <= 0) continue;
        float f = p->life / (float)p->max;
        if (p->spark) { Col c = p->c; c.a = f; sparkle(p->p, 0.025f + 0.04f * f, c); }
        else { Col c = p->c; c.a *= f; box(p->p, v3(0.022f, 0, 0), v3(0, 0.022f, 0), v3(0, 0, 0.022f), c, true); }
    }
    endRange(&out->overAlpha);
    out->total = N;
}

void f3Camera(const Fish3DView* v, const Fish3DState* s, float eye[3], float target[3]) {
    static V3 e, t;
    static int camFrame = -1;
    static bool have;
    basis(v);
    V3 eb = add(add(sub(SPOT, mul(FWD, 2.3f)), mul(UP, 2.3f)), mul(RIGHT, 1.7f));    // over the right shoulder
    V3 tb = add(add(SPOT, mul(FWD, 4.6f)), mul(UP, -0.6f));
    V3 et = eb, tt = tb;
    if (s->active) {
        if (s->state == F3_WAIT || s->state == F3_BITE) tt = lerp3(tb, bobPos, 0.5f);
        if (s->state == F3_REEL) {
            tt = lerp3(SPOT, bobPos, 0.75f); tt.y = v->waterY - 0.1f;
            et = add(add(sub(SPOT, mul(FWD, 1.6f)), mul(UP, 2.0f)), mul(RIGHT, 1.5f));
        }
        if (leapT >= 0) {
            float sp; V3 p = leapPos(v, leapT, &sp);
            tt = lerp3(tb, p, leapT < 45 ? 0.6f : 0.85f);
            if (leapT >= 45) et = add(add(sub(SPOT, mul(FWD, 0.9f)), mul(UP, 1.75f)), mul(RIGHT, 1.45f));   // close-up of your catch
        }
    }
    if (!have) { e = et; t = tt; have = true; }
    if (v->frame != camFrame) {
        camFrame = v->frame;
        e = lerp3(e, et, 0.07f);
        t = lerp3(t, tt, 0.09f);
    }
    eye[0] = e.x; eye[1] = e.y; eye[2] = e.z;
    target[0] = t.x; target[1] = t.y; target[2] = t.z;
}
