// Ambient particles for the 3D town: see amb3d.h.
#include "amb3d.h"
#include "tex3d.h"
#include "scenery.h"         // worldSkyOn
#include <math.h>

static unsigned ahash(unsigned n) {
    n = (n << 13) ^ n;
    return (n * (n * n * 15731u + 789221u) + 1376312589u) & 0x7fffffffu;
}
static float af(unsigned n) { return (ahash(n) & 0xffff) / 65535.0f; }

// The particles live in the WORLD (V1.3.1, chase: "particles need to be in the air, not following
// the player"). The ground is cut into CELL x CELL squares; every square has its own slots, hashed
// from the square, so a mote stays exactly where it is while you walk round it. Only squares in
// front of the camera (and within RANGE) are made at all: turn round and the motes behind you
// stop being drawn while the ones you now face are already there, in place.
#define CELL      6.0f
#define RANGE     15.0f            // motes further than this aren't made...
#define FAR_FADE  3.5f             // ...and shrink away over the last stretch, so nothing pops
#define VIEW_COS  0.55f            // kept within ~57 degrees of where you look (the view is ~45 each side)
#define AREA      200.0f           // a layer's count is per this many square units
#define BOX   13.0f                // (weather events: older numbers, kept for their density)
#define NEAR_BOX   7.0f

typedef struct { int cx, cz; float d; } ACell;
// The squares round the eye that can hold a mote in view, nearest first
static int gatherCells(const float eye[3], float fx, float fz, float range, ACell* out, int max) {
    int x0 = (int)floorf((eye[0] - range) / CELL), x1 = (int)floorf((eye[0] + range) / CELL);
    int z0 = (int)floorf((eye[2] - range) / CELL), z1 = (int)floorf((eye[2] + range) / CELL);
    int n = 0;
    const float R = CELL * 0.75f + 2.0f;   // square's half diagonal + how far a mote drifts from its square
    for (int cz = z0; cz <= z1; cz++)
        for (int cx = x0; cx <= x1; cx++) {
            float dx = (cx + 0.5f) * CELL - eye[0], dz = (cz + 0.5f) * CELL - eye[2];
            float d = sqrtf(dx * dx + dz * dz);
            if (d - R > range) continue;
            if (d > R && dx * fx + dz * fz < VIEW_COS * d - R) continue;   // wholly outside the view
            if (n >= max) continue;
            int k = n++;
            while (k > 0 && out[k - 1].d > d) { out[k] = out[k - 1]; k--; }
            out[k].cx = cx; out[k].cz = cz; out[k].d = d;
        }
    return n;
}
// Is a mote at (x, z) in view? fade = 0..1 (far end, and a touch when it's right on top of you)
static bool seen(float x, float z, const float eye[3], float fx, float fz, float range, float* fade) {
    float dx = x - eye[0], dz = z - eye[2], d = sqrtf(dx * dx + dz * dz);
    if (d > range) return false;
    if (dx * fx + dz * fz < VIEW_COS * d - 0.7f) return false;
    float f = (range - d) / FAR_FADE;
    if (d < 0.6f) f = d / 0.6f;            // don't flash a big flake right in front of the lens
    *fade = f > 1 ? 1 : f < 0 ? 0 : f;
    return true;
}
static unsigned cellSalt(int cx, int cz) { return (unsigned)cx * 73856093u ^ (unsigned)cz * 19349663u; }
// how many of a layer's `count` (per AREA) one square holds: whole part + a hashed chance of one more
float amb3dKeep = 1.0f;
static int perCell(float count, unsigned salt) {
    float q = count * amb3dKeep * CELL * CELL / AREA;
    int n = (int)q;
    if ((ahash(salt) & 0xffff) / 65535.0f < q - n) n++;
    return n;
}

// one kind of particle in a world
enum { K_FLUFF, K_BUTTERFLY, K_LEAF, K_FIREFLY, K_EMBER, K_ASH, K_SNOW, K_GLINT, K_SPORE, K_PUFF, K_BIOMOTE,
       K_STARDUST, K_ORB, K_PETAL };
typedef struct {
    int kind, count;          // slots (at most)
    float day0, day1;         // shows while daylight is in [day0, day1] (faded in/out over 0.2)
    unsigned char c1[3], c2[3];
} AmbLayer;

static const AmbLayer HAVEN[] = {
    { K_FLUFF,     20, 0.3f, 1.0f, { 255, 252, 240 }, { 255, 246, 210 } },
    { K_BUTTERFLY,  8, 0.5f, 1.0f, { 255, 190,  70 }, { 150, 200, 255 } },
    { K_LEAF,      12, 0.0f, 1.0f, { 120, 190,  70 }, { 230, 180,  60 } },
    { K_FIREFLY,   30, 0.0f, 0.55f, { 220, 255, 110 }, { 255, 240, 120 } },
};
static const AmbLayer CRIMSON[] = {
    { K_EMBER,     44, 0.0f, 1.0f, { 255, 140,  40 }, { 255, 210,  80 } },
    { K_ASH,       22, 0.0f, 1.0f, { 110,  96,  96 }, { 170, 150, 140 } },
    { K_GLINT,      8, 0.0f, 1.0f, { 255, 110,  60 }, { 255, 180,  90 } },
};
static const AmbLayer FROST[] = {
    { K_SNOW,      80, 0.0f, 1.0f, { 255, 255, 255 }, { 190, 210, 250 } },
    { K_GLINT,     12, 0.35f, 1.0f, { 255, 255, 255 }, { 200, 235, 255 } },
};
static const AmbLayer FUNGAL[] = {
    { K_SPORE,     36, 0.0f, 1.0f, { 140, 255, 170 }, { 255, 150, 230 } },
    { K_PUFF,      10, 0.2f, 1.0f, { 215, 190, 235 }, { 200, 235, 190 } },
    { K_BIOMOTE,   26, 0.0f, 0.6f, { 110, 240, 255 }, { 190, 255, 130 } },
};
static const AmbLayer CELESTIAL[] = {
    { K_STARDUST,  40, 0.0f, 1.0f, { 255, 245, 255 }, { 150, 230, 255 } },
    { K_ORB,       14, 0.0f, 1.0f, { 255, 170, 240 }, { 170, 200, 255 } },
    { K_PETAL,     22, 0.0f, 1.0f, { 255, 200, 235 }, { 220, 200, 255 } },
};
static const AmbLayer* const LAYERS[5] = { HAVEN, CRIMSON, FROST, FUNGAL, CELESTIAL };
static const int NLAYERS[5] = { 4, 3, 2, 3, 3 };

static float fadeIn(float d, float a, float b) {          // 1 inside [a, b], 0.2-wide ramps outside
    float k = 1.0f;
    if (d < a) k = 1.0f - (a - d) / 0.2f;
    if (d > b) k = 1.0f - (d - b) / 0.2f;
    return k < 0 ? 0 : k > 1 ? 1 : k;
}

int amb3dMotes(int world, int frame, float daylight, const float light[3],
               const float eye[3], float fwdX, float fwdZ, float minZ, AmbMote* out) {
    if (world < 0 || world > 4) return 0;
    float fl = sqrtf(fwdX * fwdX + fwdZ * fwdZ);
    if (fl < 1e-4f) return 0;
    fwdX /= fl; fwdZ /= fl;
    ACell cells[64];
    int nc = gatherCells(eye, fwdX, fwdZ, RANGE, cells, 64);
    int n = 0;
    const AmbLayer* L = LAYERS[world];
    for (int ci = 0; ci < nc && n < AMB3D_MAX; ci++) {
        const ACell* ce = &cells[ci];
        float ox = ce->cx * CELL, oz = ce->cz * CELL;
        if (oz + CELL + 2.0f < minZ) continue;                 // the cliff / cave side of town
        unsigned cs = cellSalt(ce->cx, ce->cz);
        for (int li = 0; li < NLAYERS[world] && n < AMB3D_MAX; li++) {
            const AmbLayer* l = &L[li];
            if (worldSkyOn && l->kind != K_BUTTERFLY && l->kind != K_LEAF && l->kind != K_PETAL) continue;      // (skythings.c has ten times as many, moved by the graphics chip)
            float vis = fadeIn(daylight, l->day0, l->day1);
            if (vis <= 0.01f) continue;
            int cnt = perCell(l->count * vis, cs + (unsigned)li * 7717u);
            for (int i = 0; i < cnt && n < AMB3D_MAX; i++) {
                unsigned salt = cs * 31u + (unsigned)(world * 7919 + li * 1031 + i * 97);
                // each slot lives for a while, then comes back somewhere else in its square
                int per = 300 + (int)(ahash(salt) % 360u);
                if (l->kind == K_GLINT || l->kind == K_STARDUST) per = 90 + (int)(ahash(salt) % 90u);
                if (l->kind == K_EMBER) per = 200 + (int)(ahash(salt) % 120u);
                int tt = frame + (int)(ahash(salt + 1) % (unsigned)per);
                unsigned cyc = (unsigned)(tt / per);
                float age = (float)(tt % per) / per, T = (float)frame;
                unsigned h = ahash(salt * 31u + cyc * 2654435u + 5u);
                float r1 = af(h), r2 = af(h + 1), r3 = af(h + 2), r4 = af(h + 3);
                float x = ox + r1 * CELL, z = oz + r2 * CELL, y = 0, w = 0.1f, hh = 0.1f, rot = 0;
                // drifters (fluff, puffs) travel a few units over their life: start them back a bit
                if (l->kind == K_FLUFF) { x -= 3.0f; z -= 0.75f; }
                if (l->kind == K_PUFF) x -= 2.0f;
                float life = sinf(age * 3.14159f);              // 0 -> 1 -> 0 over the cycle
                float env = life * 3.0f; if (env > 1) env = 1;  // quick grow in, quick shrink out
                int tile = MT_DOT;
                bool glows = false;
                const unsigned char* c = (h & 256) ? l->c1 : l->c2;
                float bright = 1.0f;
                switch (l->kind) {
                case K_FLUFF:                                   // drifts on the breeze, bobbing
                    x += age * 6.0f; z += age * 1.5f;
                    y = 0.6f + r3 * 2.6f + 0.35f * sinf(T * 0.03f + r4 * 6.3f);
                    w = hh = 0.17f; tile = MT_FLUFF; rot = 0.3f * sinf(T * 0.02f + r4 * 6.3f);
                    break;
                case K_BUTTERFLY: {                             // flutters in loops near the ground
                    float a = T * (0.012f + r4 * 0.006f) + r3 * 6.3f;
                    x += 1.6f * sinf(a) + 0.5f * sinf(a * 2.7f); z += 1.6f * cosf(a * 0.8f);
                    y = 0.5f + r3 * 1.4f + 0.3f * sinf(T * 0.05f + r4 * 6.3f);
                    float flap = fabsf(sinf(T * 0.35f + r4 * 6.3f));
                    w = 0.3f * (0.25f + 0.75f * flap); hh = 0.24f; tile = MT_WING;
                    rot = 0.25f * sinf(a * 2.0f);
                    break;
                }
                case K_LEAF:                                    // falls slowly, swinging and turning
                    y = 4.5f - age * 4.6f;
                    x += 0.7f * sinf(age * 9.0f + r3 * 6.3f) + age * 2.0f;
                    rot = age * 14.0f * (r4 < 0.5f ? 1 : -1) + r3 * 6.3f;
                    w = 0.22f; hh = 0.22f * (0.55f + 0.45f * fabsf(sinf(age * 11.0f + r4 * 6.3f)));   // tumbling
                    tile = MT_LEAF;
                    break;
                case K_FIREFLY: {                               // wanders low and blinks
                    float a = T * 0.008f + r3 * 6.3f;
                    x += 1.2f * sinf(a * 1.3f + r4 * 4.0f); z += 1.2f * cosf(a + r4 * 2.0f);
                    y = 0.25f + r3 * 1.8f + 0.4f * sinf(a * 2.1f);
                    float b = sinf(T * (0.05f + r4 * 0.04f) + r1 * 6.3f);
                    b = b > 0 ? b : 0;
                    w = hh = 0.08f + 0.1f * b; tile = MT_GLOW; glows = true; bright = 1.0f + 0.6f * b;
                    break;
                }
                case K_EMBER:                                   // rises, flickering, drifting sideways
                    y = 0.1f + age * 6.5f;
                    x += 0.6f * sinf(age * 7.0f + r3 * 6.3f) + age * 1.2f;
                    w = hh = 0.15f * (0.7f + 0.3f * sinf(T * 0.4f + r4 * 6.3f)) * (1.2f - age);
                    tile = (h & 512) ? MT_SPARK : MT_DOT; glows = true; bright = 1.4f - age * 0.5f;
                    break;
                case K_ASH:                                     // grey flakes tumbling down
                    y = 5.0f - age * 5.1f;
                    x += 0.5f * sinf(age * 7.0f + r3 * 6.3f) + age * 1.5f;
                    rot = age * 10.0f + r4 * 6.3f;
                    w = 0.14f; hh = 0.14f * (0.4f + 0.6f * fabsf(sinf(age * 13.0f + r4 * 6.3f)));
                    tile = MT_LEAF;
                    break;
                case K_SNOW: {                                  // falls with a sway; near ones big, far ones small
                    float sz = 0.08f + r4 * r4 * 0.2f;
                    y = 5.5f - age * 5.6f;
                    x += 0.4f * sinf(age * 6.0f + r3 * 6.3f) + age * 0.8f;
                    z += 0.3f * sinf(age * 4.0f + r4 * 6.3f);
                    w = hh = sz; rot = age * 3.0f + r3 * 6.3f;
                    tile = sz > 0.14f ? MT_FLAKE : MT_DOT; bright = 1.15f;
                    break;
                }
                case K_GLINT:                                   // a quick twinkle hanging in the air
                    y = 0.3f + r3 * 3.0f;
                    w = hh = 0.24f * life * life * life; tile = MT_SPARK; glows = true; bright = 1.5f;
                    break;
                case K_SPORE: {                                 // glowing spores drifting up, pulsing
                    y = 0.1f + age * 4.0f;
                    x += 0.6f * sinf(age * 5.0f + r3 * 6.3f); z += 0.5f * sinf(age * 3.7f + r4 * 6.3f);
                    float p = 0.6f + 0.4f * sinf(T * 0.07f + r4 * 6.3f);
                    w = hh = 0.15f * p; tile = MT_GLOW; glows = true; bright = 0.9f + 0.6f * (1.0f - daylight) + 0.3f * p;
                    break;
                }
                case K_PUFF:                                    // soft puff seeds floating across
                    x += age * 4.0f;
                    y = 0.8f + r3 * 2.5f + 0.4f * sinf(T * 0.025f + r4 * 6.3f);
                    w = hh = 0.18f; tile = MT_FLUFF; rot = T * 0.01f + r4 * 6.3f;
                    break;
                case K_BIOMOTE: {                               // tiny lights circling slowly near the ground
                    float a = T * 0.01f + r3 * 6.3f;
                    x += 0.9f * sinf(a); z += 0.9f * cosf(a * 1.1f);
                    y = 0.2f + r4 * 1.2f + 0.2f * sinf(a * 2.0f);
                    float b = 0.5f + 0.5f * sinf(T * 0.09f + r1 * 6.3f);
                    w = hh = 0.05f + 0.06f * b; tile = MT_GLOW; glows = true; bright = 1.2f + 0.5f * b;
                    break;
                }
                case K_STARDUST:                                // sparkles twinkling all round
                    y = 0.3f + r3 * 4.0f + age * 0.4f;
                    w = hh = 0.22f * life * life; rot = age * 1.5f; tile = MT_SPARK; glows = true; bright = 1.6f;
                    break;
                case K_ORB:                                     // little light orbs rising very slowly
                    y = 0.3f + age * 3.5f;
                    x += 0.4f * sinf(age * 4.0f + r3 * 6.3f);
                    w = hh = 0.15f + 0.04f * sinf(T * 0.06f + r4 * 6.3f); tile = MT_ORB; glows = true; bright = 1.25f;
                    break;
                default:                                        // K_PETAL: falls slowly, spinning
                    y = 4.5f - age * 4.6f;
                    x += 0.8f * sinf(age * 6.0f + r3 * 6.3f) + age * 1.6f;
                    rot = age * 9.0f + r4 * 6.3f;
                    w = 0.18f; hh = 0.18f * (0.5f + 0.5f * fabsf(sinf(age * 8.0f + r4 * 6.3f)));
                    tile = MT_PETAL;
                    break;
                }
                if (y < 0.05f) continue;
                float edge;
                if (!seen(x, z, eye, fwdX, fwdZ, RANGE, &edge)) continue;
                if (z < minZ) continue;
                float k = env * edge;
                if (l->kind == K_FIREFLY || l->kind == K_GLINT || l->kind == K_STARDUST) k = edge * (env > 0.2f ? 1 : env * 5);
                if (k < 0.15f) continue;
                AmbMote* m = &out[n++];
                m->x = x; m->y = y; m->z = z;
                m->w = w * k; m->h = hh * k; m->rot = rot; m->tile = tile; m->flat = 0;
                for (int q = 0; q < 3; q++) {
                    float base = c[q] / 255.0f * bright;
                    m->col[q] = glows ? base : base * (0.25f + 0.85f * light[q]);
                }
            }
        }
    }
    return n;
}

// ===================================================================
//  Town weather events (V1.1.2)
// ===================================================================
static AmbMote* evOut;
static int evN;
static float evLight[3];
// lit = take the outdoor light (coins, rocks, smoke); otherwise it glows on its own
static void evPut(int tile, float x, float y, float z, float w, float h, float rot,
                  float r, float g, float b, bool lit, int flat) {
    if (evN >= AMB3D_EV_MAX || w < 0.01f) return;
    AmbMote* m = &evOut[evN++];
    m->x = x; m->y = y; m->z = z; m->w = w; m->h = h; m->rot = rot; m->tile = tile; m->flat = flat;
    float c[3] = { r, g, b };
    for (int q = 0; q < 3; q++) m->col[q] = lit ? c[q] * (0.3f + 0.8f * evLight[q]) : c[q];
}

// world-anchored slots for the weather events: the same squares as the motes
static ACell evCells[64];
static int   evNC;
static float evEye[3], evFx, evFz;
// slot i of square ci: its spot (x, z) for this cycle's hash h; false = not in view. e = edge fade.
static bool evSpot(int ci, unsigned h, float range, float* x, float* z, float* e) {
    const ACell* c = &evCells[ci];
    *x = c->cx * CELL + af(h) * CELL; *z = c->cz * CELL + af(h + 1) * CELL;
    return seen(*x, *z, evEye, evFx, evFz, range, e);
}
#define EV_PER_CELL(count, ci, k) perCell((count) * AREA / (BOX * BOX * 0.75f), cellSalt(evCells[ci].cx, evCells[ci].cz) + (k))

static void goldRush(int frame, float str, float minZ, bool (*blocked)(float, float)) {
    float T = (float)frame;
    // coins: fall spinning, bounce once, then lie flat and glint until they fade
    for (int ci = 0; ci < evNC; ci++)
    for (int i = 0, coins = EV_PER_CELL(40 * str, ci, 11u); i < coins; i++) {
        unsigned salt = 51001u + (unsigned)i * 97u + cellSalt(evCells[ci].cx, evCells[ci].cz) * 7u;
        int per = 260 + (int)(ahash(salt) % 160u);
        int tt = frame + (int)(ahash(salt + 1) % (unsigned)per), t = tt % per;
        unsigned h = ahash(salt * 31u + (unsigned)(tt / per) * 2654435u);
        float x, z, e;
        if (!evSpot(ci, h, RANGE, &x, &z, &e)) continue;
        if (e < 0.2f || z < minZ || (blocked && blocked(x, z))) continue;
        float spin = T * (0.16f + af(h + 2) * 0.08f) + af(h + 3) * 6.3f;
        float sz = 0.27f * e;
        const int FALL = 120;
        float y0 = 5.4f + af(h + 4) * 1.5f;
        if (t < FALL) {                                       // falling, turning over and over
            float y = y0 - (y0 - 0.1f) * t / (float)FALL;
            float wv = fabsf(cosf(spin));
            evPut(MT_COIN, x, y + sz * 0.5f, z, sz * (0.12f + 0.88f * wv), sz, 0.35f * sinf(spin * 0.5f), 1.15f, 1.1f, 1.0f, true, 0);
            if (wv > 0.97f) evPut(MT_SPARK, x, y + sz * 0.5f, z, sz * 0.9f, sz * 0.9f, 0, 1.4f, 1.15f, 0.5f, false, 0);   // catches the light
        } else if (t < FALL + 16) {                           // a little bounce, still spinning
            float b = (t - FALL) / 16.0f;
            float y = 0.02f + 0.22f * sinf(b * 3.14159f);
            evPut(MT_COIN, x, y + sz * 0.5f, z, sz * (0.12f + 0.88f * fabsf(cosf(spin * 0.6f))), sz, 0, 1.15f, 1.1f, 1.0f, true, 0);
            if (t < FALL + 6) evPut(MT_SPARK, x, 0.12f, z, 0.35f * e, 0.35f * e, 0, 1.5f, 1.2f, 0.5f, false, 0);   // clink!
        } else {                                              // lying on the cobbles, glinting now and then
            float left = (per - t) / 40.0f; if (left > 1) left = 1;
            float lsz = sz * left;
            evPut(MT_COIN, x, 0.025f, z, lsz, lsz, af(h + 5) * 6.3f, 1.1f, 1.05f, 0.95f, true, 1);
            int g = (t + (int)(h % 64u)) % 64;
            if (g < 10) {
                float k = g < 5 ? g / 5.0f : (10 - g) / 5.0f;
                evPut(MT_SPARK, x, 0.1f, z, 0.3f * k * left * e, 0.3f * k * left * e, g * 0.08f, 1.5f, 1.2f, 0.5f, false, 0);
            }
        }
    }
    // golden shimmer: little lights rising slowly from the ground
    for (int ci = 0; ci < evNC; ci++)
    for (int i = 0, motes = EV_PER_CELL(18 * str, ci, 12u); i < motes; i++) {
        unsigned salt = 52001u + (unsigned)i * 89u + cellSalt(evCells[ci].cx, evCells[ci].cz) * 7u;
        int per = 220 + (int)(ahash(salt) % 140u);
        int tt = frame + (int)(ahash(salt + 1) % (unsigned)per);
        float age = (float)(tt % per) / per;
        unsigned h = ahash(salt * 31u + (unsigned)(tt / per) * 2654435u);
        float x, z, e;
        if (!evSpot(ci, h, RANGE, &x, &z, &e)) continue;
        if (z < minZ) continue;
        float life = sinf(age * 3.14159f), k = e * (life * 3 > 1 ? 1 : life * 3);
        if (k < 0.15f) continue;
        x += 0.3f * sinf(age * 6.0f + af(h + 2) * 6.3f);
        float s = 0.1f * k * (0.8f + 0.2f * sinf(T * 0.2f + i));
        evPut(MT_GLOW, x, 0.1f + age * 3.2f, z, s, s, 0, 1.3f, 1.05f, 0.45f, false, 0);
    }
}

static void meteorShower(int frame, float str, const float eye[3], float minZ, bool (*blocked)(float, float)) {
    float T = (float)frame;
    // meteorites landing in town: a 24-unit world-fixed box ahead of you, a few at a time
    const float IBOX = 20.0f;
    for (int ci = 0; ci < evNC; ci++)
    for (int i = 0, impacts = perCell(5 * str * AREA / (IBOX * IBOX), cellSalt(evCells[ci].cx, evCells[ci].cz) + 13u); i < impacts; i++) {
        unsigned salt = 61001u + (unsigned)i * 131u + cellSalt(evCells[ci].cx, evCells[ci].cz) * 7u;
        int per = 300 + (int)(ahash(salt) % 200u);
        int tt = frame + (int)(ahash(salt + 1) % (unsigned)per), t = tt % per;
        unsigned h = ahash(salt * 31u + (unsigned)(tt / per) * 2654435u);
        float x, z, e;
        if (!evSpot(ci, h, RANGE, &x, &z, &e)) continue;
        if (e < 0.3f || z < minZ + 1.0f || (blocked && blocked(x, z))) continue;
        // incoming from beyond the impact (so you see it streak down), angled a bit to one side
        float ax = x - eye[0], az = z - eye[2], al = sqrtf(ax * ax + az * az) + 0.001f;
        ax /= al; az /= al;
        float side = (af(h + 2) - 0.5f) * 1.2f;
        float dx = ax * 0.75f - az * side, dz = az * 0.75f + ax * side, dy = 1.1f + af(h + 3) * 0.5f;
        float dl = sqrtf(dx * dx + dy * dy + dz * dz); dx /= dl; dy /= dl; dz /= dl;
        const int FALL = 46;
        if (t < FALL) {                                       // the streak: a fiery head with a long tail
            float L = 34.0f * (1.0f - t / (float)FALL);
            float hx = x + dx * L, hy = 0.15f + dy * L, hz = z + dz * L;
            float ex = eye[0] - hx, ey = eye[1] - hy, ez = eye[2] - hz;
            float el = sqrtf(ex * ex + ey * ey + ez * ez) + 0.001f, nudge = 0.15f / el;   // white core just in front
            evPut(MT_GLOW, hx, hy, hz, 0.6f, 0.6f, 0, 1.6f, 0.95f, 0.45f, false, 0);
            evPut(MT_ORB, hx + ex * nudge, hy + ey * nudge, hz + ez * nudge, 0.3f, 0.3f, 0, 1.6f, 1.55f, 1.4f, false, 0);
            for (int j = 1; j <= 18; j++) {
                float d = j * 0.42f, f = j / 18.0f;
                float s = 0.5f * (1.0f - f * 0.7f);
                evPut(j < 5 ? MT_GLOW : (j & 1) ? MT_DOT : MT_SPARK, hx + dx * d, hy + dy * d, hz + dz * d, s, s, j * 0.7f,
                      1.5f, 0.95f - f * 0.5f, 0.45f + f * 0.4f, false, 0);
            }
            continue;
        }
        int a = t - FALL;                                     // frames since it hit
        if (a < 16) {                                         // the flash: a burst of light, then a glowing ring
            float b = a < 3 ? a / 3.0f : 1.0f - (a - 3) / 13.0f;
            evPut(MT_SPARK, x, 0.7f, z, 4.2f * b, 4.2f * b, a * 0.05f, 1.6f, 1.4f, 1.0f, false, 0);   // star-shaped flare
            evPut(MT_GLOW, x, 0.4f, z, 0.5f * b, 0.5f * b, 0, 1.6f, 1.3f, 0.8f, false, 0);
            float ring = 0.6f + a * 0.28f;
            evPut(MT_GLOW, x, 0.04f, z, ring, ring, 0, 1.5f, 0.75f * (1 - a / 20.0f), 0.3f, false, 1);
        }
        if (a < 44) {                                         // sparks thrown out, falling back down
            for (int q = 0; q < 10; q++) {
                float ang = q * 0.628f + af(h + 10 + q) * 0.5f, sp = 0.05f + af(h + 30 + q) * 0.05f;
                float vy = 0.09f + af(h + 50 + q) * 0.08f;
                float px = x + cosf(ang) * sp * a, pz = z + sinf(ang) * sp * a;
                float py = 0.2f + vy * a - 0.0045f * a * a;
                if (py < 0.03f) continue;
                float s = 0.2f * (1.0f - a / 50.0f);
                evPut(MT_SPARK, px, py, pz, s, s, a * 0.3f, 1.6f, 1.15f - q * 0.04f, 0.5f, false, 0);
            }
        }
        int rest = per - FALL;                                // the rock: glows, cools down, then fades away
        float cool = a / (float)rest;                         // 0 just landed .. 1 gone
        float fadeOut = cool > 0.85f ? (1.0f - cool) / 0.15f : 1.0f;
        evPut(MT_GLOW, x, 0.02f, z, 1.5f * fadeOut, 1.5f * fadeOut, af(h + 6) * 6.3f, 0.12f, 0.09f, 0.08f, true, 1);   // scorch mark
        float heat = 1.0f - cool * 1.6f; if (heat < 0) heat = 0;
        float pulse = 0.85f + 0.15f * sinf(T * 0.25f + i);
        float rs = 0.5f * fadeOut;
        evPut(MT_ORB, x, 0.15f, z, rs, rs * 0.8f, af(h + 7) * 0.6f,
              0.35f + 1.25f * heat * pulse, 0.22f + 0.7f * heat * heat * pulse, 0.2f + 0.2f * heat * heat, heat < 0.3f, 0);
        if (heat > 0.05f) {                                   // the ground round it glows hot
            float g = 1.3f * heat * pulse * fadeOut;
            evPut(MT_GLOW, x, 0.035f, z, g, g, 0, 1.5f, 0.6f, 0.2f, false, 1);
        }
        for (int q = 0; q < 4; q++) {                         // smoke curling up
            int sp = 70 + q * 9, sa = (a + q * 18) % sp;
            float sAge = sa / (float)sp;
            float k = sinf(sAge * 3.14159f) * fadeOut * (1.0f - cool * 0.6f);
            if (k < 0.15f || a < 8) continue;
            float s = (0.25f + sAge * 0.55f) * k;
            float g = 0.42f + 0.1f * q;
            evPut(MT_ORB, x + 0.3f * sinf(sAge * 4 + q), 0.25f + sAge * 2.6f, z + 0.2f * cosf(sAge * 3 + q), s, s, 0, g, g, g * 1.05f, true, 0);
        }
    }
    // stardust drizzle: violet, white and pale-blue sparkles drifting down around you
    static const float SC[3][3] = { { 1.3f, 0.9f, 1.6f }, { 1.5f, 1.5f, 1.5f }, { 0.9f, 1.2f, 1.6f } };
    for (int ci = 0; ci < evNC; ci++)
    for (int i = 0, dust = EV_PER_CELL(30 * str, ci, 14u); i < dust; i++) {
        unsigned salt = 62001u + (unsigned)i * 83u + cellSalt(evCells[ci].cx, evCells[ci].cz) * 7u;
        int per = 200 + (int)(ahash(salt) % 160u);
        int tt = frame + (int)(ahash(salt + 1) % (unsigned)per);
        float age = (float)(tt % per) / per;
        unsigned h = ahash(salt * 31u + (unsigned)(tt / per) * 2654435u);
        bool nearBox = i & 1;
        float x, z, e;
        if (!evSpot(ci, h, RANGE, &x, &z, &e)) continue;
        if (z < minZ) continue;
        float life = sinf(age * 3.14159f), k = e * (life * 3 > 1 ? 1 : life * 3);
        float tw = 0.6f + 0.4f * sinf(T * 0.3f + i * 1.7f);
        float s = (nearBox ? 0.11f : 0.17f) * k * tw;
        if (s < 0.03f) continue;
        const float* c = SC[h % 3u];
        evPut(MT_SPARK, x + 0.3f * sinf(age * 5 + i), 5.0f - age * 5.0f, z, s, s, age * 4.0f, c[0], c[1], c[2], false, 0);
    }
}

// ---- one signature event per world (V1.7): Ember Storm, Aurora Night, Spore Bloom, Starfall, Market Day ----
// One slot's particle right now: where it is, how old (0..1), its hash for this round. False = not in view.
typedef struct { unsigned h; float x, z, e, age; int t, per; } EvSlot;
static bool evSlot(int ci, int i, unsigned base, int per0, int perR, int frame, float minZ, EvSlot* o) {
    unsigned salt = base + (unsigned)i * 97u + cellSalt(evCells[ci].cx, evCells[ci].cz) * 7u;
    o->per = per0 + (int)(ahash(salt) % (unsigned)perR);
    int tt = frame + (int)(ahash(salt + 1) % (unsigned)o->per);
    o->t = tt % o->per;
    o->age = (float)o->t / o->per;
    o->h = ahash(salt * 31u + (unsigned)(tt / o->per) * 2654435u);
    return evSpot(ci, o->h, RANGE, &o->x, &o->z, &o->e) && o->z >= minZ;
}
// grows in, holds, shrinks away
static float evLife(float age) { float k = sinf(age * 3.14159f) * 3.0f; return k > 1 ? 1 : k; }

// Ember Storm (Crimson): sparks torn sideways off the ground by the wind, burning flakes tumbling
// down that leave a glowing patch where they land
static void emberStorm(int frame, float str, float minZ, bool (*blocked)(float, float)) {
    float T = (float)frame, gust = 0.75f + 0.45f * sinf(T * 0.011f) + 0.2f * sinf(T * 0.047f);
    EvSlot s;
    for (int ci = 0; ci < evNC; ci++) {
        for (int i = 0, n = EV_PER_CELL(26 * str, ci, 31u); i < n; i++) {              // wind-blown sparks
            if (!evSlot(ci, i, 71001u, 90, 80, frame, minZ, &s)) continue;
            float k = evLife(s.age) * s.e;
            if (k < 0.15f) continue;
            float lift = 0.15f + s.age * (1.6f + af(s.h + 2) * 3.4f), sway = 0.35f * sinf(s.age * 11.0f + af(s.h + 3) * 6.3f);
            float x = s.x + (s.age - 0.5f) * 5.0f * gust, y = lift + sway, z = s.z + 0.8f * sinf(s.age * 5.0f + af(s.h + 4) * 6.3f);
            float hot = 1.0f - s.age, sz = (0.09f + 0.08f * af(s.h + 5)) * k;
            evPut(MT_SPARK, x, y, z, sz, sz, T * 0.2f + i, 1.6f, 0.5f + 0.8f * hot, 0.12f + 0.3f * hot * hot, false, 0);
            if (i & 1) evPut(MT_DOT, x - 0.22f * gust, y - 0.07f, z, sz * 0.55f, sz * 0.55f, 0, 1.4f, 0.4f, 0.1f, false, 0);   // its trail
        }
        for (int i = 0, n = EV_PER_CELL(13 * str, ci, 32u); i < n; i++) {              // burning flakes coming down
            if (!evSlot(ci, i, 72001u, 230, 120, frame, minZ, &s)) continue;
            if (s.e < 0.2f || (blocked && blocked(s.x, s.z))) continue;
            const float LAND = 0.72f;
            if (s.age < LAND) {
                float f = s.age / LAND, y = 0.06f + 6.2f * (1.0f - f);
                float x = s.x - (1.0f - f) * 3.0f * gust + 0.4f * sinf(f * 9.0f + af(s.h + 2) * 6.3f) * (1.0f - f), sz = 0.2f * s.e;
                float fl = 0.8f + 0.2f * sinf(T * 0.5f + i * 2.0f);
                evPut(MT_LEAF, x, y, s.z, sz * (0.35f + 0.65f * fabsf(cosf(f * 17.0f + i))), sz, f * 12.0f, 1.5f * fl, 0.55f * fl, 0.16f, false, 0);
                evPut(MT_DOT, x + 0.05f, y + 0.16f, s.z, 0.07f * s.e, 0.07f * s.e, 0, 1.6f, 1.2f, 0.4f, false, 0);        // a lick of flame on it
                evPut(MT_DOT, x - 0.07f * gust, y + 0.3f, s.z, 0.05f * s.e, 0.05f * s.e, 0, 0.5f, 0.42f, 0.4f, false, 0);   // and a wisp of smoke
            } else {                                                                     // glows out on the cobbles
                float f = (s.age - LAND) / (1.0f - LAND), g = (0.34f + 0.5f * f) * s.e;
                evPut(MT_GLOW, s.x, 0.04f, s.z, g, g, 0, 1.5f * (1 - f), 0.5f * (1 - f) * (1 - f), 0.1f * (1 - f), false, 1);
                if (f < 0.5f) evPut(MT_SPARK, s.x, 0.08f + f * 0.5f, s.z, 0.16f * (1 - 2 * f), 0.16f * (1 - 2 * f), f * 6, 1.6f, 1.0f, 0.3f, false, 0);
            }
        }
    }
}

// the colors sweeping through the aurora at a spot: green, teal, violet, pink
static void auroraCol(float x, float z, float t, float* c) {
    static const float K[4][3] = { { 0.45f, 1.5f, 0.8f }, { 0.4f, 1.25f, 1.45f }, { 0.95f, 0.65f, 1.6f }, { 1.5f, 0.7f, 1.2f } };
    float p = fmodf(x * 0.11f + z * 0.07f + t * 0.006f + 400.0f, 4.0f);
    int a = (int)p & 3, b = (a + 1) & 3; float f = p - (int)p;
    for (int q = 0; q < 3; q++) c[q] = K[a][q] + (K[b][q] - K[a][q]) * f;
}
// Aurora Night (Frost): the curtains' light comes down as glittering flecks that hang and turn in
// waves; frost stars flash open on the ground
static void auroraNight(int frame, float str, float minZ, bool (*blocked)(float, float)) {
    float T = (float)frame, c[3];
    EvSlot s;
    for (int ci = 0; ci < evNC; ci++) {
        for (int i = 0, n = EV_PER_CELL(44 * str, ci, 41u); i < n; i++) {
            if (!evSlot(ci, i, 73001u, 240, 160, frame, minZ, &s)) continue;
            float k = evLife(s.age) * s.e, tw = 0.55f + 0.45f * sinf(T * 0.13f + af(s.h + 2) * 40.0f);
            if (k < 0.15f) continue;
            float y = 0.3f + af(s.h + 3) * 1.2f + (1.0f - s.age) * 3.6f + 0.35f * sinf(s.x * 0.8f + T * 0.03f);     // rolls like a curtain
            float x = s.x + 0.5f * sinf(s.z * 0.6f + T * 0.02f);
            auroraCol(x, s.z, T, c);
            float sz = (i % 3 == 0 ? 0.2f : 0.12f) * k * tw;
            evPut(i % 3 == 0 ? MT_FLAKE : MT_SPARK, x, y, s.z, sz, sz, s.age * 5.0f, c[0], c[1], c[2], false, 0);
        }
        for (int i = 0, n = EV_PER_CELL(12 * str, ci, 42u); i < n; i++) {              // frost stars on the ground
            if (!evSlot(ci, i, 74001u, 170, 120, frame, minZ, &s)) continue;
            if (blocked && blocked(s.x, s.z)) continue;
            float k = sinf(s.age * 3.14159f) * s.e;
            auroraCol(s.x, s.z, T + 60, c);
            evPut(MT_FLAKE, s.x, 0.05f, s.z, 0.65f * k, 0.65f * k, af(s.h + 2) * 6.3f + s.age, c[0], c[1], c[2], false, 1);
        }
    }
}

// Spore Bloom (Fungal): fat glowing puffs swell on the ground, let go, bob upwards and burst into
// a ring of little spores
static void sporeBloom(int frame, float str, float minZ, bool (*blocked)(float, float)) {
    static const float SC[4][3] = { { 0.6f, 1.5f, 0.85f }, { 1.45f, 0.75f, 1.35f }, { 1.35f, 1.4f, 0.6f }, { 0.55f, 1.25f, 1.45f } };
    float T = (float)frame;
    EvSlot s;
    for (int ci = 0; ci < evNC; ci++) {
        for (int i = 0, n = EV_PER_CELL(17 * str, ci, 51u); i < n; i++) {
            if (!evSlot(ci, i, 75001u, 260, 140, frame, minZ, &s)) continue;
            if (s.e < 0.15f || (blocked && blocked(s.x, s.z))) continue;
            const float* c = SC[s.h % 4u];
            float top = 2.0f + af(s.h + 2) * 2.2f;
            if (s.age < 0.22f) {                                                         // swelling, with a glow round it
                float f = s.age / 0.22f, sz = (0.08f + 0.24f * f) * s.e;
                evPut(MT_GLOW, s.x, 0.04f, s.z, 0.9f * f * s.e, 0.9f * f * s.e, 0, c[0] * 0.7f, c[1] * 0.7f, c[2] * 0.7f, false, 1);
                evPut(MT_ORB, s.x, sz * 0.5f, s.z, sz * (1.0f + 0.08f * sinf(T * 0.3f)), sz, 0, c[0], c[1], c[2], false, 0);
            } else if (s.age < 0.78f) {                                                  // up it goes
                float f = (s.age - 0.22f) / 0.56f, sq = 0.05f * sinf(T * 0.12f + i);
                float x = s.x + 0.45f * sinf(f * 7.0f + af(s.h + 3) * 6.3f) * f, y = 0.16f + f * top, sz = 0.32f * s.e;
                evPut(MT_ORB, x, y, s.z, sz * (1 + sq), sz * (1 - sq), 0, c[0], c[1], c[2], false, 0);
                evPut(MT_DOT, x - sz * 0.18f, y + sz * 0.2f, s.z - 0.0f, sz * 0.24f, sz * 0.24f, 0, 1.7f, 1.7f, 1.6f, false, 0);   // a shine
                evPut(MT_DOT, x + 0.1f * sinf(T * 0.08f + i), y - 0.3f, s.z, 0.05f * s.e, 0.05f * s.e, 0, c[0], c[1], c[2], false, 0);
            } else {                                                                     // pop: a ring of spores
                float f = (s.age - 0.78f) / 0.22f, x = s.x + 0.45f * sinf(7.0f + af(s.h + 3) * 6.3f), y = 0.16f + top;
                for (int q = 0; q < 6; q++) {
                    float a = q * 1.0472f + af(s.h + 5), r = 0.15f + 0.75f * sqrtf(f), sz = 0.11f * (1.0f - f) * s.e;
                    evPut(MT_SPARK, x + cosf(a) * r, y + 0.15f * sinf(a * 2) - f * f * 0.6f, s.z + sinf(a) * r, sz, sz, a + f * 3, c[0], c[1], c[2], false, 0);
                }
            }
        }
        for (int i = 0, n = EV_PER_CELL(20 * str, ci, 52u); i < n; i++) {              // fine spores everywhere
            if (!evSlot(ci, i, 76001u, 200, 160, frame, minZ, &s)) continue;
            float k = evLife(s.age) * s.e;
            const float* c = SC[(s.h >> 3) % 4u];
            float sz = 0.07f * k * (0.75f + 0.25f * sinf(T * 0.2f + i));
            if (sz < 0.02f) continue;
            evPut(MT_GLOW, s.x + 0.6f * sinf(s.age * 5 + i), 0.2f + s.age * 3.4f, s.z, sz, sz, 0, c[0], c[1], c[2], false, 0);
        }
    }
}

// Starfall (Celestial): small stars float down like feathers, turning, each with a dotted trail;
// they settle on the ground and twinkle out
static void starfall(int frame, float str, float minZ, bool (*blocked)(float, float)) {
    static const float SC[3][3] = { { 1.6f, 1.45f, 0.7f }, { 0.95f, 1.25f, 1.7f }, { 1.55f, 1.05f, 1.65f } };
    float T = (float)frame;
    EvSlot s;
    for (int ci = 0; ci < evNC; ci++)
        for (int i = 0, n = EV_PER_CELL(24 * str, ci, 61u); i < n; i++) {
            if (!evSlot(ci, i, 77001u, 300, 160, frame, minZ, &s)) continue;
            if (s.e < 0.15f || (blocked && blocked(s.x, s.z))) continue;
            const float* c = SC[s.h % 3u];
            const float LAND = 0.7f;
            if (s.age < LAND) {
                float f = s.age / LAND, grow = f * 8 > 1 ? 1 : f * 8, ph = af(s.h + 2) * 6.3f;
                float sz = (0.3f + 0.12f * af(s.h + 3)) * s.e * grow;
                for (int j = 0; j < 4; j++) {                                            // the star, then its trail
                    float g = f - j * 0.028f;
                    if (g < 0) break;
                    float x = s.x + 0.9f * sinf(g * 7.0f + ph) * (1.0f - g), y = 0.1f + 6.0f * (1.0f - g), d = sz * (j ? 0.26f - 0.05f * j : 1.0f);
                    if (j == 0) evPut(MT_SPARK, x, y, s.z, d, d, 0.5f * sinf(g * 9.0f + ph), c[0], c[1], c[2], false, 0);
                    else        evPut(MT_DOT, x, y, s.z, d, d, 0, c[0] * (1 - j * 0.2f), c[1] * (1 - j * 0.2f), c[2] * (1 - j * 0.2f), false, 0);
                }
            } else {
                float f = (s.age - LAND) / (1.0f - LAND), tw = (0.65f + 0.35f * sinf(T * 0.25f + i * 1.9f)) * (1.0f - f) * s.e;
                evPut(MT_SPARK, s.x, 0.14f, s.z, 0.42f * tw, 0.42f * tw, 0, c[0], c[1], c[2], false, 0);
                evPut(MT_GLOW, s.x, 0.04f, s.z, 0.7f * tw, 0.7f * tw, 0, c[0] * 0.6f, c[1] * 0.6f, c[2] * 0.6f, false, 1);
            }
        }
}

// Market Day (Haven): bright paper confetti tumbling over the plaza, some of it lying about
static void marketDay(int frame, float str, float minZ, bool (*blocked)(float, float)) {
    static const float SC[6][3] = { { 1.0f, 0.35f, 0.4f }, { 1.0f, 0.85f, 0.3f }, { 0.4f, 0.85f, 0.45f }, { 0.4f, 0.7f, 1.0f }, { 1.0f, 0.6f, 0.85f }, { 1.0f, 0.97f, 0.9f } };
    EvSlot s;
    for (int ci = 0; ci < evNC; ci++)
        for (int i = 0, n = EV_PER_CELL(44 * str, ci, 81u); i < n; i++) {
            if (!evSlot(ci, i, 78001u, 280, 200, frame, minZ, &s)) continue;
            if (s.e < 0.15f) continue;
            const float* c = SC[s.h % 6u];
            const float LAND = 0.68f;
            float w = (0.13f + 0.05f * af(s.h + 4)) * s.e;
            if (s.age < LAND) {
                float f = s.age / LAND, ph = af(s.h + 2) * 6.3f, turn = f * (26.0f + 14.0f * af(s.h + 5)) + ph;
                float x = s.x + 0.7f * sinf(f * 8.0f + ph) * (1.0f - f), y = 0.05f + 5.6f * (1.0f - f);
                float shade = 0.75f + 0.45f * fabsf(cosf(turn));                          // flashes as it turns over
                evPut(MT_WHITE, x, y, s.z, w * (0.2f + 0.8f * fabsf(cosf(turn))), w * 0.62f, 0.8f * sinf(turn * 0.37f), c[0] * shade, c[1] * shade, c[2] * shade, true, 0);
            } else if (!(blocked && blocked(s.x, s.z))) {
                float f = (s.age - LAND) / (1.0f - LAND), k = f > 0.8f ? (1.0f - f) / 0.2f : 1.0f;
                evPut(MT_WHITE, s.x, 0.045f, s.z, w * k, w * 0.62f * k, af(s.h + 6) * 6.3f, c[0], c[1], c[2], true, 1);
            }
        }
}

int amb3dEventMotes(int kind, float strength, int frame, const float light[3],
                    const float eye[3], float fwdX, float fwdZ, float minZ,
                    bool (*blocked)(float x, float z), AmbMote* out) {
    if (strength <= 0.01f || kind < 1 || kind > 7) return 0;
    if (strength > 1) strength = 1;
    evOut = out; evN = 0;
    for (int q = 0; q < 3; q++) evLight[q] = light[q];
    float fl = sqrtf(fwdX * fwdX + fwdZ * fwdZ);
    if (fl < 1e-4f) return 0;
    evFx = fwdX / fl; evFz = fwdZ / fl;
    evEye[0] = eye[0]; evEye[1] = eye[1]; evEye[2] = eye[2];
    evNC = gatherCells(eye, evFx, evFz, RANGE, evCells, 64);
    switch (kind) {                             // riverside.h TOWNWX_*
    case 1:  goldRush(frame, strength, minZ, blocked);          break;
    case 2:  meteorShower(frame, strength, eye, minZ, blocked); break;
    case 3:  emberStorm(frame, strength, minZ, blocked);        break;
    case 4:  auroraNight(frame, strength, minZ, blocked);       break;
    case 5:  sporeBloom(frame, strength, minZ, blocked);        break;
    case 6:  starfall(frame, strength, minZ, blocked);          break;
    default: marketDay(frame, strength, minZ, blocked);         break;
    }
    return evN;
}
