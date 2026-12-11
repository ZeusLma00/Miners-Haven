// Living cave walls (3D beta). See wall3d.h.
#include "wall3d.h"
#include "blockart.h"
#include "tex3d.h"
#include <math.h>

// ---------------------------------------------------------------------------
//  Cheap sine: sin(2 pi * turns) from a 256-step table (called for every wall corner)
// ---------------------------------------------------------------------------
static float SIN_T[257];
static bool  sinReady;
static float tsin(float turns) {
    if (!sinReady) {
        for (int i = 0; i <= 256; i++) SIN_T[i] = sinf(i * (6.28318531f / 256.0f));
        sinReady = true;
    }
    float f = turns - floorf(turns);
    float p = f * 256.0f;
    int i = (int)p;
    if (i > 255) i = 255;
    return SIN_T[i] + (SIN_T[i + 1] - SIN_T[i]) * (p - (float)i);
}
static unsigned hash32(unsigned n) {
    n = (n << 13) ^ n;
    return (n * (n * n * 15731u + 789221u) + 1376312589u) & 0x7fffffffu;
}
static float hashf(unsigned n) { return (float)(hash32(n) % 10000u) / 10000.0f; }

// ---------------------------------------------------------------------------
//  Per-section look
// ---------------------------------------------------------------------------
enum { W_NONE, W_BREATHE, W_FLOW, W_HEART, W_SHIMMER };          // how the glow moves
enum { P_NONE, P_DUST, P_DRIP, P_EMBER, P_SPORE, P_SNOW, P_BUBBLE };   // what floats in the air

typedef struct {
    unsigned char wave;
    float period;              // seconds per cycle
    float wavelen;             // units (flow / shimmer / heartbeat ripple)
    float mul;                 // light swing (x the normal light)
    float emit[3];             // glow added at the wave's peak (shows even in the dark)
    float emit2[3];            // glow added at the wave's low (hue drift); 0 = none
    int   glints; float glintCol[3], glintCol2[3]; float glintSize;
    unsigned char part; int parts; float partCol[3], partCol2[3]; float partSize;
} WallAnim;

static const WallAnim ANIM[NUM_SECTIONS] = {
    // Topsoil: lantern-warm breathing, dust sifting down from the roots
    [SEC_TOPSOIL]   = { W_BREATHE, 5.0f, 0, 0.10f, { 0.05f, 0.03f, 0.0f }, { 0 },
                        2, { 1.3f, 1.2f, 0.9f }, { 1.3f, 1.2f, 0.9f }, 0.16f,
                        P_DUST, 8, { 0.75f, 0.62f, 0.45f }, { 0.6f, 0.5f, 0.38f }, 0.05f },
    // Stone: wet rock, water drips from the ceiling, mica glints
    [SEC_STONE]     = { W_BREATHE, 6.0f, 0, 0.08f, { 0.0f, 0.02f, 0.05f }, { 0 },
                        5, { 1.4f, 1.4f, 1.5f }, { 1.1f, 1.25f, 1.5f }, 0.18f,
                        P_DRIP, 6, { 0.7f, 0.85f, 1.2f }, { 0.8f, 0.95f, 1.3f }, 0.05f },
    // Crystal Caverns: the crystals glint, a cool glow breathes
    [SEC_CRYSTAL]   = { W_BREATHE, 4.0f, 0, 0.16f, { 0.04f, 0.07f, 0.16f }, { 0.08f, 0.02f, 0.12f },
                        14, { 0.9f, 1.6f, 1.9f }, { 1.6f, 1.0f, 1.9f }, 0.30f,
                        P_NONE, 0, { 0 }, { 0 }, 0 },
    // Magma Depths: glowing magma flows out along the tunnel, embers rise
    [SEC_MAGMA]     = { W_FLOW, 3.2f, 9.0f, 0.34f, { 0.26f, 0.09f, 0.0f }, { 0 },
                        0, { 0 }, { 0 }, 0,
                        P_EMBER, 12, { 1.8f, 0.8f, 0.2f }, { 1.9f, 1.2f, 0.3f }, 0.075f },
    // Crimson Depths: the red veins beat like a heart, a few red embers
    [SEC_CRIMSON]   = { W_HEART, 1.45f, 30.0f, 0.30f, { 0.22f, 0.02f, 0.03f }, { 0 },
                        0, { 0 }, { 0 }, 0,
                        P_EMBER, 7, { 1.9f, 0.35f, 0.3f }, { 1.6f, 0.2f, 0.25f }, 0.06f },
    // The Void: the stars in the rock twinkle, a violet glow breathes
    [SEC_VOID]      = { W_BREATHE, 5.5f, 0, 0.14f, { 0.10f, 0.02f, 0.16f }, { 0.02f, 0.02f, 0.08f },
                        16, { 1.7f, 1.7f, 1.9f }, { 1.5f, 1.0f, 1.9f }, 0.22f,
                        P_NONE, 0, { 0 }, { 0 }, 0 },
    // Frozen Deep: a frosty shimmer sweeps the ice, snow drifts down
    [SEC_FROST]     = { W_SHIMMER, 3.5f, 11.0f, 0.30f, { 0.06f, 0.12f, 0.18f }, { 0 },
                        5, { 1.4f, 1.7f, 1.9f }, { 1.6f, 1.8f, 1.9f }, 0.2f,
                        P_SNOW, 10, { 1.25f, 1.3f, 1.4f }, { 1.05f, 1.15f, 1.35f }, 0.055f },
    // Glacier Heart: a brighter shimmer through the deep ice, ice glints
    [SEC_GLACIER]   = { W_SHIMMER, 2.8f, 9.0f, 0.42f, { 0.05f, 0.16f, 0.20f }, { 0 },
                        10, { 1.0f, 1.8f, 1.9f }, { 1.5f, 1.9f, 1.9f }, 0.26f,
                        P_NONE, 0, { 0 }, { 0 }, 0 },
    // Fungal Hollows: bioluminescent breathing, glowing spores drift up
    [SEC_FUNGAL]    = { W_BREATHE, 4.5f, 0, 0.16f, { 0.05f, 0.15f, 0.06f }, { 0.12f, 0.04f, 0.10f },
                        0, { 0 }, { 0 }, 0,
                        P_SPORE, 12, { 0.8f, 1.8f, 0.7f }, { 1.8f, 0.9f, 1.6f }, 0.07f },
    // Toxic Bloom: toxic green ooze flows, bubbles rise and pop
    [SEC_TOXIC]     = { W_FLOW, 4.5f, 12.0f, 0.24f, { 0.07f, 0.22f, 0.02f }, { 0 },
                        0, { 0 }, { 0 }, 0,
                        P_BUBBLE, 10, { 0.9f, 1.9f, 0.5f }, { 1.2f, 1.9f, 0.4f }, 0.08f },
    // Celestial Rift: the starfield twinkles, the nebula drifts blue <-> violet
    [SEC_RIFT]      = { W_BREATHE, 6.0f, 0, 0.12f, { 0.03f, 0.06f, 0.16f }, { 0.10f, 0.03f, 0.14f },
                        16, { 1.8f, 1.8f, 1.9f }, { 1.3f, 1.5f, 1.9f }, 0.22f,
                        P_NONE, 0, { 0 }, { 0 }, 0 },
    // Starforge: a golden forge shimmer runs over the walls, golden sparks glint
    [SEC_STARFORGE] = { W_SHIMMER, 2.6f, 10.0f, 0.36f, { 0.22f, 0.15f, 0.04f }, { 0 },
                        12, { 1.9f, 1.6f, 0.8f }, { 1.6f, 1.2f, 1.9f }, 0.24f,
                        P_NONE, 0, { 0 }, { 0 }, 0 },
};

// ---------------------------------------------------------------------------
//  The glow on the wall
// ---------------------------------------------------------------------------
#define GLOW_GAIN 1.3f                             // one knob for how strong every wall glow is

static float bump(float d) {                       // a short pulse around d = 0
    if (d < 0) d = -d;
    float b = 1.0f - d * 7.0f;
    return b > 0 ? b * b : 0;
}
void wall3dTint(int section, float x, float y, float z, int frame, float c[3]) {
    if (section < 0 || section >= NUM_SECTIONS) return;
    const WallAnim* a = &ANIM[section];
    if (a->wave == W_NONE) return;
    float t = frame * (1.0f / 60.0f);
    float w, swing;                                // w = 0..1 glow, swing = the light change around 1
    switch (a->wave) {
    case W_FLOW: {                                 // a wave running out of the mine (toward +z)
        float s = 0.5f + 0.5f * tsin((z + y * 0.6f + x * 0.12f) / a->wavelen - t / a->period);
        w = s * s;
        swing = (w - 0.33f) * 1.5f;                // ~0 on average: the wall isn't brighter overall
        break;
    }
    case W_HEART: {                                // lub-dub, rippling down the tunnel
        float p = t / a->period - z / a->wavelen;
        p -= floorf(p);
        float d2 = p - 0.2f;
        w = bump(p) + bump(p - 1.0f) + 0.6f * (bump(d2) + bump(d2 - 1.0f));
        if (w > 1) w = 1;
        swing = w - 0.1f;
        break;
    }
    case W_SHIMMER: {                              // a bright band sweeping across
        float s = tsin((z + x * 0.55f + y * 0.45f) / a->wavelen - t / a->period);
        w = s > 0 ? s * s : 0;
        w = w * w * w;                             // s^6: narrow
        swing = w - 0.08f;
        break;
    }
    default: {                                     // breathing, slightly out of step along the wall
        w = 0.5f + 0.5f * tsin(t / a->period + x * 0.02f + y * 0.04f + z * 0.023f);
        swing = (w - 0.5f) * 2.0f;
        break;
    }
    }
    float m = 1.0f + a->mul * GLOW_GAIN * swing;
    for (int i = 0; i < 3; i++) {
        float v = c[i] * m + (a->emit[i] * w + a->emit2[i] * (1.0f - w)) * GLOW_GAIN;
        c[i] = v < 0 ? 0 : v > 1.5f ? 1.5f : v;
    }
}

// ---------------------------------------------------------------------------
//  Sprites near the camera
// ---------------------------------------------------------------------------
// The roof: the 4-block-tall floors (half width 7), the 3-tall entrance tunnel (half width 2)
#define CEIL_Y (hw > 2.5f ? 4.0f : 3.0f)

static void put(WallMote* m, float x, float y, float z, float size, const float col[3], float k, int tile) {
    m->x = x; m->y = y; m->z = z; m->size = size; m->tile = tile;
    for (int i = 0; i < 3; i++) m->col[i] = col[i] * k;
}

int wall3dMotes(int frame, const float eye[3], float fwdX, float fwdZ,
                Wall3dSectionAt sectionAt, Wall3dOpen open, WallMote* out) {
    int n = 0;
    float hw;
    (void)fwdX;
    // which section the camera's area is in decides how many slots run (the most of any nearby section)
    int maxG = 0, maxP = 0;
    for (int i = -1; i <= 2; i++) {
        int sec = sectionAt(eye[2] + fwdZ * 4.0f * i, &hw);
        if (sec < 0 || sec >= NUM_SECTIONS) continue;
        if (ANIM[sec].glints > maxG) maxG = ANIM[sec].glints;
        if (ANIM[sec].parts > maxP) maxP = ANIM[sec].parts;
    }
    if (maxG > 16) maxG = 16;
    if (maxP > WALL3D_MAX_MOTES - maxG) maxP = WALL3D_MAX_MOTES - maxG;

    // Glints: short twinkles at random spots on the side walls and ceiling ahead of you
    for (int i = 0; i < maxG && n < WALL3D_MAX_MOTES; i++) {
        int per = 70 + (int)(hash32(i * 31u + 7u) % 60u);
        int tt = frame + (int)(hash32(i * 977u + 3u) % (unsigned)per);
        unsigned cyc = (unsigned)(tt / per);
        float age = (float)(tt % per) / per;
        unsigned h = hash32(i * 7919u + cyc * 104729u + 17u);
        float r1 = hashf(h), r2 = hashf(h + 1), r3 = hashf(h + 2), r4 = hashf(h + 3);
        float z = eye[2] + fwdZ * (1.0f + r2 * 10.0f) + (r3 - 0.5f) * 4.0f;
        int sec = sectionAt(z, &hw);
        if (sec < 0 || i >= ANIM[sec].glints) continue;
        const WallAnim* a = &ANIM[sec];
        float x, y, cx, cy;                        // (cx, cy) = a point in the air just off that spot
        if (r1 < 0.2f) { y = CEIL_Y - 0.05f; x = -hw + 0.4f + r4 * (2 * hw - 0.8f); cx = x; cy = CEIL_Y - 0.3f; }
        else { x = r1 < 0.6f ? -hw + 0.05f : hw - 0.05f; y = 0.25f + r4 * (CEIL_Y - 0.5f); cx = x < 0 ? x + 0.3f : x - 0.3f; cy = y; }
        if (!open(cx, cy, z)) continue;
        float env = tsin(age * 0.5f);              // 0 -> 1 -> 0
        env = env * env * env;
        if (env < 0.12f) continue;
        put(&out[n++], x, y, z, a->glintSize * env, (h & 64) ? a->glintCol : a->glintCol2, 0.6f + 0.5f * env, MT_SPARK);
    }

    // Particles floating in the tunnel around you
    for (int j = 0; j < maxP && n < WALL3D_MAX_MOTES; j++) {
        unsigned salt = 5000u + j * 131u;
        float r0 = hashf(salt);
        float zGuess = eye[2] + fwdZ * (0.5f + r0 * 7.0f);
        int sec0 = sectionAt(zGuess, &hw);
        if (sec0 < 0) continue;
        const WallAnim* a = &ANIM[sec0];
        if (a->part == P_NONE || j >= a->parts) continue;
        static const int LIFE[] = { 0, 260, 80, 170, 320, 280, 150 };
        int per = LIFE[a->part] + (int)(hash32(salt + 1) % 40u);
        int tt = frame + (int)(hash32(salt + 2) % (unsigned)per);
        unsigned cyc = (unsigned)(tt / per);
        float age = (float)(tt % per) / per;
        unsigned h = hash32(salt * 3u + cyc * 2654435u);
        float r1 = hashf(h), r2 = hashf(h + 1), r3 = hashf(h + 2), r4 = hashf(h + 3);
        float z = eye[2] + fwdZ * (0.5f + r2 * 7.0f) + (r3 - 0.5f) * 3.0f;
        int sec = sectionAt(z, &hw);
        if (sec != sec0) continue;
        float x = -hw + 0.3f + r1 * (2 * hw - 0.6f), y, size = a->partSize;
        float fade = tsin(age * 0.5f) * 3.0f;      // grow in, shrink out
        if (fade > 1) fade = 1;
        switch (a->part) {
        case P_DUST:   y = CEIL_Y - 0.1f - age * 2.9f; x += 0.15f * tsin(age * 1.5f + r4); break;
        case P_SNOW:   y = CEIL_Y - 0.1f - age * 2.9f; x += 0.3f * tsin(age * 2.0f + r4); z += 0.2f * tsin(age * 1.3f + r4 + 0.25f); break;
        case P_DRIP:                               // swells on the ceiling, then falls
            if (age < 0.55f) { y = CEIL_Y - 0.04f; size *= 0.4f + age; fade = 1; }
            else { float f = (age - 0.55f) / 0.45f; y = CEIL_Y - 0.04f - f * f * CEIL_Y; fade = 1; }
            break;
        case P_EMBER:  y = 0.1f + age * 2.8f; x += 0.25f * tsin(age * 1.5f + r4); size *= 0.75f + 0.25f * tsin(age * 7.0f + r4); break;
        case P_SPORE:  y = 0.3f + age * 2.4f; x += 0.4f * tsin(age * 1.2f + r4); z += 0.3f * tsin(age * 0.9f + r4 + 0.3f); break;
        default:       y = 0.05f + age * 1.6f; size *= 0.5f + age; if (age > 0.94f) size *= 1.6f; break;   // bubble (pops at the top)
        }
        if (y < 0.02f || y > CEIL_Y - 0.02f) continue;
        if (!open(x, y, z)) continue;              // not inside an ore block
        size *= fade;
        if (size < 0.012f) continue;
        put(&out[n++], x, y, z, size, (h & 128) ? a->partCol : a->partCol2, 1.0f, MT_DOT);
    }
    return n;
}
