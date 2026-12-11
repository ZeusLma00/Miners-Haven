// Ambient particles for the 3D town: see amb3d.h.
#include "amb3d.h"
#include "tex3d.h"
#include <math.h>

static unsigned ahash(unsigned n) {
    n = (n << 13) ^ n;
    return (n * (n * n * 15731u + 789221u) + 1376312589u) & 0x7fffffffu;
}
static float af(unsigned n) { return (ahash(n) & 0xffff) / 65535.0f; }

#define BOX   13.0f            // particles wrap in a 13 x 13 box round the camera...
#define AHEAD 4.0f             // ...pushed this far ahead of you, so most are in view
#define NEAR_BOX   7.0f       // and a small one close in front (half the snow, embers, spores...)
#define NEAR_AHEAD 3.0f
#define EDGE  1.2f             // shrink to nothing within this of the box edge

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
static float wrapTo(float v, float c, float box) {        // v moved into [c - box/2, c + box/2)
    float t = fmodf(v - c + box * 0.5f, box);
    if (t < 0) t += box;
    return t + c - box * 0.5f;
}

int amb3dMotes(int world, int frame, float daylight, const float light[3],
               const float eye[3], float fwdX, float fwdZ, float minZ, AmbMote* out) {
    if (world < 0 || world > 4) return 0;
    int n = 0;
    float cx0 = eye[0] + fwdX * AHEAD, cz0 = eye[2] + fwdZ * AHEAD;          // the box's center
    float cx1 = eye[0] + fwdX * NEAR_AHEAD, cz1 = eye[2] + fwdZ * NEAR_AHEAD;  // the near box's
    const AmbLayer* L = LAYERS[world];
    for (int li = 0; li < NLAYERS[world]; li++) {
        const AmbLayer* l = &L[li];
        float vis = fadeIn(daylight, l->day0, l->day1);
        int cnt = (int)(l->count * vis + 0.5f);
        for (int i = 0; i < cnt && n < AMB3D_MAX; i++) {
            unsigned salt = (unsigned)(world * 7919 + li * 1031 + i * 97);
            // each slot lives for a while, then comes back somewhere else (new cycle = new spot)
            int per = 300 + (int)(ahash(salt) % 360u);
            if (l->kind == K_GLINT || l->kind == K_STARDUST) per = 90 + (int)(ahash(salt) % 90u);
            if (l->kind == K_EMBER) per = 200 + (int)(ahash(salt) % 120u);
            int tt = frame + (int)(ahash(salt + 1) % (unsigned)per);
            unsigned cyc = (unsigned)(tt / per);
            float age = (float)(tt % per) / per, T = (float)frame;
            unsigned h = ahash(salt * 31u + cyc * 2654435u + 5u);
            float r1 = af(h), r2 = af(h + 1), r3 = af(h + 2), r4 = af(h + 3);
            // weather-like kinds put every other slot in a small box close in front of you,
            // so the air right around you is busy too
            bool nearBox = (i & 1) && (l->kind == K_SNOW || l->kind == K_EMBER || l->kind == K_SPORE ||
                                       l->kind == K_STARDUST || l->kind == K_FIREFLY || l->kind == K_ASH);
            float box = nearBox ? NEAR_BOX : BOX, cx = nearBox ? cx1 : cx0, cz = nearBox ? cz1 : cz0;
            float x = r1 * box, z = r2 * box, y = 0, w = 0.1f, hh = 0.1f, rot = 0;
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
            // into the box round the camera; shrink near its edges so nothing pops
            // x/z are WORLD positions (the pattern tiles the world every `box` units), so a mote stays
            // put as you walk and only wraps when it leaves the box round the camera
            float wx = wrapTo(x, cx, box), wz = wrapTo(z, cz, box);
            float ex = box * 0.5f - fabsf(wx - cx), ez = box * 0.5f - fabsf(wz - cz);
            float edge = (ex < ez ? ex : ez) / EDGE;
            if (edge > 1) edge = 1;
            if (wz < minZ) continue;
            float k = env * edge;
            if (l->kind == K_FIREFLY || l->kind == K_GLINT || l->kind == K_STARDUST) k = edge * (env > 0.2f ? 1 : env * 5);
            if (k < 0.15f) continue;
            AmbMote* m = &out[n++];
            m->x = wx; m->y = y; m->z = wz;
            m->w = w * k; m->h = hh * k; m->rot = rot; m->tile = tile;
            for (int q = 0; q < 3; q++) {
                float base = c[q] / 255.0f * bright;
                m->col[q] = glows ? base : base * (0.25f + 0.85f * light[q]);
            }
        }
    }
    return n;
}
