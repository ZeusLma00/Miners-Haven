// Miner's Haven - synthesized sound effects and music (no sound files needed).
// Everything here is plain C so it can be built on a PC to preview (see tools/preview.c).
#include "sound.h"

#include <math.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#define TWO_PI 6.2831853f
#define SR     ((float)SND_RATE)

// ===================================================================
//  Small helpers
// ===================================================================
static uint32_t rngState = 0x2545F491u;
static float noise(void) {                        // white noise in -1..1
    rngState = rngState * 1664525u + 1013904223u;
    return (float)(int32_t)rngState / 2147483648.0f;
}

static float midiFreq(int n) { return 440.0f * powf(2.0f, (n - 69) / 12.0f); }

static int16_t toS16(float s) {
    if (s > 1.0f)  s = 1.0f;
    if (s < -1.0f) s = -1.0f;
    return (int16_t)(s * 30000.0f);
}

// Waveforms take a phase in 0..1
enum { W_SQUARE, W_TRI, W_SINE, W_SAW };
static float wave(int w, float ph, float duty) {
    switch (w) {
    case W_SQUARE: return ph < duty ? 1.0f : -1.0f;
    case W_TRI:    return ph < 0.5f ? 4.0f * ph - 1.0f : 3.0f - 4.0f * ph;
    case W_SAW:    return 2.0f * ph - 1.0f;
    default:       return sinf(TWO_PI * ph);
    }
}

// ===================================================================
//  Sound effects
// ===================================================================
static const float SFX_SECONDS[NUM_SFX] = {
    0.09f, 0.09f, 0.09f,   // mine hits
    0.22f,                 // break
    0.75f,                 // sell
    1.25f,                 // potion
    1.40f,                 // portal
    0.70f,                 // shop door bell
    1.10f,                 // alchemist chime
    0.05f,                 // cursor blip
    0.10f,                 // tab blip
    0.42f,                 // buy
    0.22f,                 // deny
    0.80f,                 // intro strike
    1.70f,                 // intro shatter
    0.20f,                 // intro letter clink
    2.20f,                 // intro logo slam + chord
    0.95f,                 // intro shine
    1.10f,                 // title start
    0.24f, 0.26f,          // break: stone 2-3
    0.30f, 0.30f, 0.30f,   // break: metal
    0.34f, 0.34f, 0.34f,   // break: gem
    0.32f, 0.32f, 0.32f,   // break: ice
    0.26f, 0.26f, 0.26f,   // break: fungal
    0.40f, 0.40f, 0.40f,   // break: cosmic
    1.90f,                 // intro 3D: zoom + slam + crystal chord
    1.30f,                 // boss start
    0.12f,                 // boss clock tick
    1.70f,                 // boss time's up
    2.60f,                 // Boss Gong
    0.45f,                 // gem: wheel spins up
    0.42f, 0.42f, 0.42f,   // gem: clean strokes
    0.30f,                 // gem: slip
    1.30f,                 // gem: Perfect
    3.30f,                 // intro: cave air
    2.75f,                 // intro: the ride
    1.40f,                 // intro: the crash
    0.45f,                 // intro: landing
    3.40f,                 // rebirth: the star
};

// Loudness of each effect (1.0 = full scale)
static const float SFX_PEAK[NUM_SFX] = {
    0.55f, 0.55f, 0.55f,   // mine hits: frequent, so a bit quieter
    0.70f,                 // break
    0.68f,                 // sell (was 0.80: a little quieter)
    0.75f,                 // potion
    0.80f,                 // portal
    0.62f,                 // shop door bell
    0.60f,                 // alchemist chime
    0.30f,                 // cursor blip: heard constantly, so soft
    0.34f,                 // tab blip
    0.58f,                 // buy: spammed a lot, kept below the sell sound
    0.45f,                 // deny
    0.78f,                 // intro strike
    0.85f,                 // intro shatter
    0.36f,                 // intro letter: seven in a row, so soft
    0.85f,                 // intro logo slam
    0.45f,                 // intro shine (plays over the title song)
    0.70f,                 // title start
    0.70f, 0.70f,          // break: stone 2-3 (same as SFX_BREAK)
    0.62f, 0.62f, 0.62f,   // break: metal
    0.58f, 0.58f, 0.58f,   // break: gem (bright, so a bit lower)
    0.58f, 0.58f, 0.58f,   // break: ice
    0.66f, 0.66f, 0.66f,   // break: fungal
    0.60f, 0.60f, 0.60f,   // break: cosmic
    0.85f,                 // intro 3D
    0.80f,                 // boss start
    0.40f,                 // boss clock tick (every second for 10 s)
    0.82f,                 // boss time's up
    0.80f,                 // Boss Gong
    0.38f,                 // gem: wheel spins up
    0.55f, 0.55f, 0.55f,   // gem: clean strokes
    0.58f,                 // gem: slip
    0.62f,                 // gem: Perfect
    0.30f,                 // intro: cave air
    0.72f,                 // intro: the ride
    0.72f,                 // intro: the crash
    0.62f,                 // intro: landing
    0.60f,                 // rebirth: the star
};

int sfx_length(int id) { return (int)(SFX_SECONDS[id] * SR); }

// A pickaxe "tink": a short burst of grit plus a metallic ring.
static void renderMine(float* out, int n, float f) {
    float hp = 0.0f;
    for (int i = 0; i < n; i++) {
        float t = i / SR;
        float ring = sinf(TWO_PI * f * t) * 0.55f
                   + sinf(TWO_PI * f * 2.76f * t) * 0.25f
                   + sinf(TWO_PI * f * 5.40f * t) * 0.12f;
        ring *= expf(-t * 55.0f);
        float nz = noise();
        hp += (nz - hp) * 0.5f;
        float grit = (nz - hp) * expf(-t * 160.0f) * 0.9f;   // bright click at the start
        float thud = sinf(TWO_PI * 140.0f * t) * expf(-t * 70.0f) * 0.5f;
        out[i] = ((ring + grit + thud) * 0.75f);
    }
}

// The block crumbling: low thump plus rocky crunch.
static void renderBreak(float* out, int n) {
    float lp = 0.0f, ph = 0.0f;
    for (int i = 0; i < n; i++) {
        float t = i / SR;
        float f = 55.0f + 120.0f * expf(-t * 30.0f);
        ph += f / SR;
        float thump = sinf(TWO_PI * ph) * expf(-t * 22.0f);
        lp += (noise() - lp) * 0.28f;
        // crunchy: noise chopped into little grains
        float grain = (((int)(t * 140.0f)) % 3 == 0) ? 1.0f : 0.45f;
        float crunch = lp * grain * expf(-t * 16.0f) * 1.8f;
        out[i] = ((thump * 0.8f + crunch) * 0.8f);
    }
}

// ---- Block-break variants. v = 0..2 picks a variation (pitch, timing, grit). ----

// Repeatable random numbers so each variant sounds the same every time.
static float vrand(void) { return noise() * 0.5f + 0.5f; }   // 0..1
static uint32_t seedVariant(uint32_t seed) { uint32_t s = rngState; rngState = seed; return s; }

// A tiny pebble/shard tick: a decaying sine at f starting at t0.
static float ping(float t, float t0, float f, float decay) {
    if (t < t0) return 0.0f;
    float u = t - t0;
    return sinf(TWO_PI * f * u) * expf(-u * decay);
}

// Stone 2/3: same crumble idea as SFX_BREAK, but different body pitch,
// grain speed, and a few pebbles skittering away afterwards.
static void renderBreakStone(float* out, int n, int v) {
    uint32_t saved = seedVariant(0x5170u + v * 977u);
    float pt[5], pf[5];
    for (int k = 0; k < 5; k++) { pt[k] = 0.05f + k * 0.03f + vrand() * 0.02f; pf[k] = 700.0f + vrand() * 900.0f; }
    float base = v == 1 ? 70.0f : 48.0f, grainHz = v == 1 ? 180.0f : 110.0f;
    float lp = 0.0f, ph = 0.0f;
    for (int i = 0; i < n; i++) {
        float t = i / SR;
        float f = base + 140.0f * expf(-t * 28.0f);
        ph += f / SR;
        float thump = sinf(TWO_PI * ph) * expf(-t * 20.0f);
        lp += (noise() - lp) * (v == 1 ? 0.35f : 0.22f);
        float grain = (((int)(t * grainHz)) % 3 == 0) ? 1.0f : 0.4f;
        float crunch = lp * grain * expf(-t * 14.0f) * 1.8f;
        float pebbles = 0.0f;
        for (int k = 0; k < 5; k++) pebbles += ping(t, pt[k], pf[k], 90.0f) * 0.25f;
        out[i] = thump * 0.8f + crunch * 0.8f + pebbles;
    }
    rngState = saved;
}

// Metal ore: the rock crunches and a heavy chunk of ore clanks free
// (inharmonic partials like a struck bar).
static void renderBreakMetal(float* out, int n, int v) {
    static const float pitch[3] = { 520.0f, 610.0f, 455.0f };
    float f0 = pitch[v];
    float lp = 0.0f, ph = 0.0f;
    float t2 = 0.07f + v * 0.015f;            // second, smaller clank as it lands
    for (int i = 0; i < n; i++) {
        float t = i / SR;
        float fb = 60.0f + 110.0f * expf(-t * 30.0f);
        ph += fb / SR;
        float thump = sinf(TWO_PI * ph) * expf(-t * 24.0f) * 0.7f;
        lp += (noise() - lp) * 0.3f;
        float crunch = lp * expf(-t * 22.0f) * 1.2f;
        float clank = (sinf(TWO_PI * f0 * t) * 0.5f + sinf(TWO_PI * f0 * 2.41f * t) * 0.35f
                     + sinf(TWO_PI * f0 * 3.93f * t) * 0.2f + sinf(TWO_PI * f0 * 5.27f * t) * 0.1f)
                     * expf(-t * 13.0f);
        float clank2 = 0.0f;
        if (t > t2) {
            float u = t - t2, f1 = f0 * 1.19f;
            clank2 = (sinf(TWO_PI * f1 * u) * 0.5f + sinf(TWO_PI * f1 * 2.41f * u) * 0.3f) * expf(-u * 20.0f) * 0.5f;
        }
        out[i] = thump + crunch + clank * 0.55f + clank2;
    }
}

// Gem / crystal: a sharp crack, then glassy shards tinkling down.
static void renderBreakGem(float* out, int n, int v) {
    uint32_t saved = seedVariant(0x6E3u + v * 1301u);
    float st[8], sf[8];
    for (int k = 0; k < 8; k++) { st[k] = 0.015f + k * 0.028f + vrand() * 0.015f; sf[k] = 2200.0f + vrand() * 2600.0f; }
    float hp = 0.0f;
    for (int i = 0; i < n; i++) {
        float t = i / SR;
        float nz = noise();
        hp += (nz - hp) * 0.6f;
        float crack = (nz - hp) * expf(-t * 90.0f) * 1.3f;
        float body = sinf(TWO_PI * (90.0f + 80.0f * expf(-t * 40.0f)) * t) * expf(-t * 30.0f) * 0.45f;
        float shards = 0.0f;
        for (int k = 0; k < 8; k++) {
            float a = 0.32f * (1.0f - k * 0.08f);
            shards += ping(t, st[k], sf[k], 28.0f) * a + ping(t, st[k], sf[k] * 2.01f, 40.0f) * a * 0.3f;
        }
        out[i] = crack + body + shards;
    }
    rngState = saved;
}

// Ice: a crisp snap, a slushy slide, and a low icy tinkle.
static void renderBreakIce(float* out, int n, int v) {
    uint32_t saved = seedVariant(0x1CE5u + v * 733u);
    float st[6], sf[6];
    for (int k = 0; k < 6; k++) { st[k] = 0.04f + k * 0.035f + vrand() * 0.02f; sf[k] = 1300.0f + vrand() * 1500.0f; }
    float hp = 0.0f, band = 0.0f, low = 0.0f;
    for (int i = 0; i < n; i++) {
        float t = i / SR;
        float nz = noise();
        hp += (nz - hp) * 0.7f;
        float snap = (nz - hp) * (t < 0.012f ? 1.0f : expf(-(t - 0.012f) * 140.0f)) * 1.4f;
        // slushy hiss: band-pass noise sliding down
        float fc = 3200.0f - 2200.0f * (t / 0.32f);
        float f = 2.0f * sinf(3.14159f * fc / SR);
        float h = nz - low - 0.4f * band;
        band += f * h;
        low  += f * band;
        float slush = band * expf(-t * 9.0f) * 0.5f;
        float tink = 0.0f;
        for (int k = 0; k < 6; k++) tink += ping(t, st[k], sf[k], 22.0f) * 0.22f;
        out[i] = snap + slush + tink;
    }
    rngState = saved;
}

// Fungal: a squishy, rubbery "plop" with a wet squelch and a little spore puff.
static void renderBreakFungal(float* out, int n, int v) {
    static const float popF[3] = { 330.0f, 260.0f, 400.0f };
    float ph = 0.0f, lp = 0.0f, band = 0.0f, low = 0.0f;
    for (int i = 0; i < n; i++) {
        float t = i / SR;
        // pop: pitch drops fast, like a cork
        float f = popF[v] * (0.45f + 0.55f * expf(-t * 25.0f));
        ph += f / SR;
        float pop = sinf(TWO_PI * ph) * expf(-t * 18.0f) * 0.8f;
        // squelch: band-pass noise wobbling down
        float fc = 900.0f + 600.0f * sinf(TWO_PI * (14.0f + v * 3.0f) * t) * expf(-t * 6.0f);
        float g = 2.0f * sinf(3.14159f * fc / SR);
        float h = noise() - low - 0.3f * band;
        band += g * h;
        low  += g * band;
        float squelch = band * expf(-t * 14.0f) * 0.7f;
        lp += (noise() - lp) * 0.08f;           // soft puff of spores
        float puff = lp * (t > 0.05f ? expf(-(t - 0.05f) * 10.0f) : t / 0.05f) * 0.6f;
        out[i] = pop + squelch + puff;
    }
}

// Cosmic: a soft boom, a shimmering falling glide, and star sparkles.
static void renderBreakCosmic(float* out, int n, int v) {
    uint32_t saved = seedVariant(0xC05Au + v * 911u);
    float st[5], sf[5];
    for (int k = 0; k < 5; k++) { st[k] = 0.06f + k * 0.05f + vrand() * 0.03f; sf[k] = 2600.0f + vrand() * 2200.0f; }
    static const float glideTop[3] = { 1400.0f, 1700.0f, 1150.0f };
    float ph1 = 0.0f, ph2 = 0.0f, phb = 0.0f;
    for (int i = 0; i < n; i++) {
        float t = i / SR;
        float fb = 50.0f + 90.0f * expf(-t * 25.0f);
        phb += fb / SR;
        float boom = sinf(TWO_PI * phb) * expf(-t * 14.0f) * 0.7f;
        float g = glideTop[v] * expf(-t * 4.5f) + 200.0f;
        ph1 += g / SR;          if (ph1 >= 1.0f) ph1 -= 1.0f;
        ph2 += g * 1.007f / SR; if (ph2 >= 1.0f) ph2 -= 1.0f;   // detuned twin = shimmer
        float glide = (sinf(TWO_PI * ph1) + sinf(TWO_PI * ph2)) * 0.25f * expf(-t * 7.0f)
                    * (0.7f + 0.3f * sinf(TWO_PI * 18.0f * t));
        float stars = 0.0f;
        for (int k = 0; k < 5; k++) stars += ping(t, st[k], sf[k], 18.0f) * 0.18f;
        out[i] = boom + glide + stars;
    }
    rngState = saved;
}

// A bell-like note that starts at time t0 (seconds).
static float bell(float t, float t0, float f, float decay) {
    if (t < t0) return 0.0f;
    float u = t - t0;
    float a = u < 0.004f ? u / 0.004f : 1.0f;
    return a * expf(-u * decay) * (sinf(TWO_PI * f * u) * 0.6f
                                 + sinf(TWO_PI * f * 2.0f * u) * 0.25f
                                 + sinf(TWO_PI * f * 3.01f * u) * 0.12f);
}

// "Cha-ching": a register rattle, then two bright bells and a coin shimmer.
static void renderSell(float* out, int n) {
    float hp = 0.0f;
    for (int i = 0; i < n; i++) {
        float t = i / SR;
        float nz = noise();
        hp += (nz - hp) * 0.35f;
        float rattle = 0.0f;
        if (t < 0.09f) rattle = (nz - hp) * 0.55f * (((int)(t * 220.0f)) % 2 ? 1.0f : 0.3f) * (1.0f - t / 0.09f);
        float s = rattle
                + bell(t, 0.07f, 1975.5f, 9.0f) * 0.55f      // B6 "cha"
                + bell(t, 0.15f, 2637.0f, 5.0f) * 0.65f;     // E7 "ching"
        // little coin sparkles
        for (int k = 0; k < 4; k++) s += bell(t, 0.20f + k * 0.06f, 3520.0f + k * 420.0f, 14.0f) * 0.12f;
        out[i] = (s * 0.85f);
    }
}

// Bubbling cauldron, then a rising magic sparkle.
static void renderPotion(float* out, int n) {
    // bubble start times and base pitches are fixed so the sound is the same every time
    float bt[18], bf[18];
    uint32_t saved = rngState;
    rngState = 0xBEEFu;
    for (int k = 0; k < 18; k++) {
        bt[k] = k * 0.042f + (noise() * 0.5f + 0.5f) * 0.02f;
        bf[k] = 320.0f + (noise() * 0.5f + 0.5f) * 520.0f;
    }
    rngState = saved;

    static const float sparkle[5] = { 1046.5f, 1318.5f, 1568.0f, 2093.0f, 2637.0f };
    float lp = 0.0f;
    for (int i = 0; i < n; i++) {
        float t = i / SR;
        float s = 0.0f;
        for (int k = 0; k < 18; k++) {                 // bubbles: quick upward "bloop"
            float u = t - bt[k];
            if (u < 0.0f || u > 0.06f) continue;
            float f = bf[k] * (1.0f + u * 22.0f);
            s += sinf(TWO_PI * f * u) * expf(-u * 55.0f) * 0.45f;
        }
        lp += (noise() - lp) * 0.05f;                  // low simmer under the bubbles
        if (t < 0.8f) s += lp * 0.5f * (1.0f - t / 0.8f);
        for (int k = 0; k < 5; k++) {                  // sparkle arpeggio
            float t0 = 0.66f + k * 0.07f;
            if (t < t0) continue;
            float u = t - t0;
            s += wave(W_TRI, fmodf(sparkle[k] * u, 1.0f), 0) * expf(-u * 7.0f) * 0.22f;
            s += sinf(TWO_PI * sparkle[k] * 2.0f * u) * expf(-u * 10.0f) * 0.08f;
        }
        out[i] = (s * 0.9f);
    }
}

// A swirling warp: a sweeping filtered whoosh with a rising, wobbling tone.
static void renderPortal(float* out, int n) {
    float low = 0.0f, band = 0.0f, ph = 0.0f, ph2 = 0.0f;
    float len = n / SR;
    for (int i = 0; i < n; i++) {
        float t = i / SR;
        float x = t / len;                                     // 0..1 through the sound
        float env = (x < 0.15f ? x / 0.15f : 1.0f) * (x > 0.6f ? (1.0f - x) / 0.4f : 1.0f);

        // state-variable band-pass sweeping up and back down
        float fc = 250.0f + 2600.0f * sinf(3.14159f * x) * (0.8f + 0.2f * sinf(TWO_PI * 6.0f * t));
        float f = 2.0f * sinf(3.14159f * fc / SR);
        float high = noise() - low - 0.25f * band;
        band += f * high;
        low  += f * band;
        float whoosh = band * 0.6f;

        float tone = 180.0f + 700.0f * x * x;                  // rising tone
        tone *= 1.0f + 0.04f * sinf(TWO_PI * 7.0f * t);        // wobble
        ph  += tone / SR;        if (ph  >= 1.0f) ph  -= 1.0f;
        ph2 += tone * 1.5f / SR; if (ph2 >= 1.0f) ph2 -= 1.0f;
        float hum = (sinf(TWO_PI * ph) * 0.5f + wave(W_TRI, ph2, 0) * 0.2f);

        out[i] = ((whoosh + hum * 0.6f) * env * 0.85f);
    }
}

// Shop: a little bell over the door jingles twice, with a wooden door knock.
static void renderShopOpen(float* out, int n) {
    for (int i = 0; i < n; i++) {
        float t = i / SR;
        float knock = sinf(TWO_PI * 170.0f * t) * expf(-t * 45.0f) * 0.5f
                    + sinf(TWO_PI * 310.0f * t) * expf(-t * 60.0f) * 0.25f;
        float s = knock;
        // shopkeeper's bell: small clapper hits, slightly detuned partials so it shimmers
        static const float hits[5] = { 0.02f, 0.09f, 0.15f, 0.26f, 0.33f };
        static const float amp[5]  = { 0.70f, 0.50f, 0.35f, 0.55f, 0.30f };
        for (int k = 0; k < 5; k++) {
            s += bell(t, hits[k], 2349.3f, 9.0f) * amp[k] * 0.55f;     // D7
            s += bell(t, hits[k] + 0.004f, 2793.8f, 11.0f) * amp[k] * 0.35f;  // F7
        }
        out[i] = s;
    }
}

// Alchemist: a mysterious swell of a minor chord with a slow wobble, a
// deep "glug", and a falling glitter of high notes.
static void renderAlchOpen(float* out, int n) {
    static const float chord[4] = { 220.0f, 261.6f, 329.6f, 415.3f };   // A C E G# (eerie)
    static const float glitter[6] = { 3136.0f, 2637.0f, 2349.3f, 2093.0f, 1760.0f, 1568.0f };
    float len = n / SR;
    for (int i = 0; i < n; i++) {
        float t = i / SR;
        float x = t / len;
        float env = (x < 0.35f ? x / 0.35f : 1.0f) * (x > 0.55f ? (1.0f - x) / 0.45f : 1.0f);
        float trem = 0.75f + 0.25f * sinf(TWO_PI * 6.5f * t);
        float pad = 0.0f;
        for (int k = 0; k < 4; k++) {
            float f = chord[k];
            pad += sinf(TWO_PI * f * t) * 0.5f + sinf(TWO_PI * f * 1.006f * t + k) * 0.35f
                 + sinf(TWO_PI * f * 2.0f * t) * 0.12f;
        }
        float s = pad * 0.22f * env * trem;
        // deep glug at the start
        if (t < 0.25f) {
            float f = 90.0f + 260.0f * t;
            s += sinf(TWO_PI * f * t) * expf(-t * 14.0f) * 0.6f;
        }
        // falling glitter
        for (int k = 0; k < 6; k++) {
            float t0 = 0.12f + k * 0.075f;
            if (t < t0) continue;
            float u = t - t0;
            s += sinf(TWO_PI * glitter[k] * u) * expf(-u * 12.0f) * 0.16f;
        }
        out[i] = s;
    }
}

// A short soft blip; f = pitch. Rounded square so it's gentle on the ears.
static void blip(float* out, int n, int start, float f, float dur) {
    float lp = 0.0f;
    int len = (int)(dur * SR);
    for (int i = 0; i < len && start + i < n; i++) {
        float t = i / SR;
        float sq = fmodf(f * t, 1.0f) < 0.5f ? 1.0f : -1.0f;
        lp += (sq - lp) * 0.35f;
        float a = t < 0.002f ? t / 0.002f : expf(-(t - 0.002f) * 90.0f);
        out[start + i] += lp * a;
    }
}

static void renderCursor(float* out, int n) { blip(out, n, 0, 1320.0f, 0.05f); }

static void renderTab(float* out, int n) {
    blip(out, n, 0, 990.0f, 0.05f);
    blip(out, n, (int)(0.045f * SR), 1480.0f, 0.055f);
}

// Buying: a coin clink, then a quick rising major arpeggio (feels like a level-up).
static void renderBuy(float* out, int n) {
    static const float notes[3] = { 1046.5f, 1318.5f, 1568.0f };   // C6 E6 G6
    for (int i = 0; i < n; i++) {
        float t = i / SR;
        float s = bell(t, 0.0f, 3951.1f, 30.0f) * 0.45f;            // clink
        for (int k = 0; k < 3; k++) {
            float t0 = 0.035f + k * 0.055f;
            if (t < t0) continue;
            float u = t - t0;
            float ph = fmodf(notes[k] * u, 1.0f);
            float sq = ph < 0.25f ? 1.0f : -1.0f;
            s += (wave(W_TRI, ph, 0) * 0.6f + sq * 0.12f) * expf(-u * (k == 2 ? 7.0f : 18.0f)) * 0.5f;
        }
        out[i] = s;
    }
}

// Can't afford: two low, dull buzzes.
static void renderDeny(float* out, int n) {
    float lp = 0.0f;
    for (int i = 0; i < n; i++) {
        float t = i / SR;
        float u = t < 0.1f ? t : t - 0.11f;
        float f = t < 0.1f ? 165.0f : 147.0f;
        float a = (t < 0.09f || (t > 0.11f && t < 0.21f)) ? expf(-u * 12.0f) : 0.0f;
        float sq = fmodf(f * t, 1.0f) < 0.5f ? 1.0f : -1.0f;
        lp += (sq - lp) * 0.2f;
        out[i] = lp * a;
    }
}

// ---- Title screen intro ----

// A heavy pickaxe blow on solid rock: bright grit, a deep stone thud, a
// metallic ring that hangs a while, and a little echo off the cave walls.
static void renderIntroStrike(float* out, int n) {
    float hp = 0.0f, lp = 0.0f;
    for (int i = 0; i < n; i++) {
        float t = i / SR;
        float nz = noise();
        hp += (nz - hp) * 0.5f;
        float grit = (nz - hp) * expf(-t * 90.0f) * 1.1f;
        lp += (nz - lp) * 0.08f;
        float rubble = lp * expf(-t * 9.0f) * 1.4f;               // pebbles trickling
        float f = 70.0f + 60.0f * expf(-t * 25.0f);
        float thud = sinf(TWO_PI * f * t) * expf(-t * 11.0f) * 0.9f;
        float ring = (sinf(TWO_PI * 1240.0f * t) * 0.5f + sinf(TWO_PI * 1240.0f * 2.76f * t) * 0.22f
                    + sinf(TWO_PI * 1240.0f * 4.1f * t) * 0.1f) * expf(-t * 13.0f);
        float s = grit + rubble + thud + ring * 0.6f;
        // echo 120 ms later, softer
        float te = t - 0.12f;
        if (te > 0) s += sinf(TWO_PI * 1240.0f * te) * expf(-te * 13.0f) * 0.12f
                       + sinf(TWO_PI * 90.0f * te) * expf(-te * 14.0f) * 0.25f;
        out[i] = s;
    }
}

// The wall bursts: a deep boom, crunching rock grains that thin out as the
// chunks fall, and a few bright shards ringing out early on.
static void renderIntroShatter(float* out, int n) {
    float lp = 0.0f, lp2 = 0.0f, ph = 0.0f;
    uint32_t saved = rngState;
    float gt[40], gf[40];                        // debris hits: fixed times so it sounds the same every time
    for (int k = 0; k < 40; k++) {
        float u = (noise() + 1.0f) * 0.5f;
        gt[k] = 0.05f + u * u * 1.3f;            // most early, a few late
        gf[k] = 120.0f + (noise() + 1.0f) * 180.0f;
    }
    static const float shard[5] = { 2349.3f, 2793.8f, 3136.0f, 3729.3f, 4186.0f };
    rngState = saved;
    for (int i = 0; i < n; i++) {
        float t = i / SR;
        float f = 32.0f + 75.0f * expf(-t * 6.0f);
        ph += f / SR; if (ph >= 1.0f) ph -= 1.0f;
        float boom = sinf(TWO_PI * ph) * expf(-t * 3.2f) * 1.1f;
        float nz = noise();
        lp += (nz - lp) * 0.22f;
        lp2 += (nz - lp2) * 0.04f;
        float blast = lp * expf(-t * 7.0f) * 1.3f + lp2 * expf(-t * 2.5f) * 1.6f;
        float s = boom + blast;
        for (int k = 0; k < 40; k++) {           // tumbling rocks: short dull knocks
            float u = t - gt[k];
            if (u < 0 || u > 0.08f) continue;
            s += (sinf(TWO_PI * gf[k] * u) * 0.5f + lp * 1.5f) * expf(-u * 60.0f) * 0.55f;
        }
        for (int k = 0; k < 5; k++) s += bell(t, 0.02f + k * 0.035f, shard[k], 10.0f) * 0.16f;
        out[i] = s;
    }
}

// A gold letter landing: a small bright clink with a soft knock under it.
static void renderIntroLetter(float* out, int n) {
    for (int i = 0; i < n; i++) {
        float t = i / SR;
        float knock = sinf(TWO_PI * 210.0f * t) * expf(-t * 50.0f) * 0.5f;
        out[i] = knock + bell(t, 0.0f, 1568.0f, 22.0f) * 0.7f + bell(t, 0.002f, 2349.3f, 30.0f) * 0.35f;
    }
}

// HAVEN slams down: a big boom, then a bright C major chord swells and rings
// out (soft square + bells) with glitter on top.
static void renderIntroLogo(float* out, int n) {
    static const float chord[4] = { 261.6f, 329.6f, 392.0f, 523.3f };     // C4 E4 G4 C5
    static const float glit[6]  = { 2093.0f, 2637.0f, 3136.0f, 4186.0f, 3136.0f, 5274.0f };
    float lp = 0.0f, ph = 0.0f, sqLp[4] = { 0 };
    for (int i = 0; i < n; i++) {
        float t = i / SR;
        float f = 40.0f + 90.0f * expf(-t * 9.0f);
        ph += f / SR; if (ph >= 1.0f) ph -= 1.0f;
        float boom = sinf(TWO_PI * ph) * expf(-t * 4.0f);
        lp += (noise() - lp) * 0.15f;
        float dust = lp * expf(-t * 8.0f) * 1.2f;
        float env = (t < 0.03f ? t / 0.03f : 1.0f) * expf(-t * 1.6f);
        float pad = 0.0f;
        for (int k = 0; k < 4; k++) {
            float sq = fmodf(chord[k] * t * (1.0f + 0.002f * k), 1.0f) < 0.5f ? 1.0f : -1.0f;
            sqLp[k] += (sq - sqLp[k]) * 0.12f;              // band-limited-ish: soft square
            pad += sqLp[k] * 0.22f + sinf(TWO_PI * chord[k] * 2.0f * t) * 0.10f;
        }
        float s = boom * 0.9f + dust + pad * env * 0.9f;
        s += bell(t, 0.0f, 1046.5f, 3.0f) * 0.35f + bell(t, 0.0f, 1568.0f, 3.5f) * 0.25f;
        for (int k = 0; k < 6; k++) s += bell(t, 0.08f + k * 0.07f, glit[k], 9.0f) * 0.12f;
        out[i] = s;
    }
}

// The shine sweeping over the gold: a fast rising glitter arpeggio on a soft whoosh.
static void renderIntroShine(float* out, int n) {
    static const float notes[8] = { 1046.5f, 1318.5f, 1568.0f, 2093.0f, 2637.0f, 3136.0f, 4186.0f, 5274.0f };
    float low = 0.0f, band = 0.0f, len = n / SR;
    for (int i = 0; i < n; i++) {
        float t = i / SR, x = t / len;
        float fc = 1500.0f + 5000.0f * x;
        float f = 2.0f * sinf(3.14159f * fc / SR);
        float high = noise() - low - 0.4f * band;
        band += f * high; low += f * band;
        float s = band * 0.18f * sinf(3.14159f * x);
        for (int k = 0; k < 8; k++) s += bell(t, k * 0.045f, notes[k], 9.0f) * 0.22f;
        out[i] = s;
    }
}

// A / START on the title: rising whoosh, a quick arpeggio and a ringing chord.
static void renderTitleStart(float* out, int n) {
    static const float arp[5] = { 523.3f, 784.0f, 1046.5f, 1318.5f, 1568.0f };  // C5 G5 C6 E6 G6
    static const float ring[3] = { 1046.5f, 1318.5f, 1568.0f };
    float low = 0.0f, band = 0.0f;
    for (int i = 0; i < n; i++) {
        float t = i / SR;
        float fc = 400.0f + 4000.0f * (t < 0.35f ? t / 0.35f : 1.0f);
        float f = 2.0f * sinf(3.14159f * fc / SR);
        float high = noise() - low - 0.3f * band;
        band += f * high; low += f * band;
        float s = band * 0.35f * (t < 0.35f ? t / 0.35f : expf(-(t - 0.35f) * 10.0f));
        for (int k = 0; k < 5; k++) {
            float t0 = k * 0.05f;
            if (t < t0) continue;
            float u = t - t0, ph = fmodf(arp[k] * u, 1.0f);
            s += (wave(W_TRI, ph, 0) * 0.6f + (ph < 0.25f ? 0.15f : -0.15f)) * expf(-u * 14.0f) * 0.45f;
        }
        for (int k = 0; k < 3; k++) s += bell(t, 0.27f, ring[k], 3.2f) * 0.3f;
        out[i] = s;
    }
}

// The crystal "3D" on the title (3D beta): a whoosh that rushes toward you
// for 14 frames, then a punchy low slam and a bright E major crystal chord
// (each note doubled a hair apart so it shimmers), glitter falling after it.
static void renderIntro3D(float* out, int n) {
    static const float chord[5] = { 659.3f, 784.0f, 987.8f, 1318.5f, 1568.0f };   // E5 G5 B5 E6 G6: the title song's second bar
    static const float glit[7]  = { 5274.0f, 4698.6f, 3951.1f, 3136.0f, 2637.0f, 2349.3f, 1975.5f };
    const float hit = 14.0f / 60.0f;                 // lands with the intro's T_EXTRUDE
    float low = 0.0f, band = 0.0f, lp = 0.0f, ph = 0.0f, zph = 0.0f;
    for (int i = 0; i < n; i++) {
        float t = i / SR, s = 0.0f;
        if (t < hit + 0.05f) {                       // the rush: band-passed noise sweeping up, getting louder
            float x = t / hit; if (x > 1.0f) x = 1.0f;
            float fc = 300.0f + 4200.0f * x * x;
            float f = 2.0f * sinf(3.14159f * fc / SR);
            float high = noise() - low - 0.35f * band;
            band += f * high; low += f * band;
            float env = x * x * (t < hit ? 1.0f : expf(-(t - hit) * 60.0f));
            zph += (180.0f + 700.0f * x * x) / SR; if (zph >= 1.0f) zph -= 1.0f;
            s += band * 0.45f * env + sinf(TWO_PI * zph) * 0.12f * env;
        }
        float u = t - hit;
        if (u >= 0.0f) {
            float f = 45.0f + 120.0f * expf(-u * 10.0f);
            ph += f / SR; if (ph >= 1.0f) ph -= 1.0f;
            s += sinf(TWO_PI * ph) * expf(-u * 5.0f) * 1.0f;                  // slam
            lp += (noise() - lp) * 0.25f;
            s += lp * expf(-u * 14.0f) * 1.1f;                               // crunch
            for (int k = 0; k < 5; k++) {                                    // crystal chord, shimmering
                float t0 = hit + k * 0.018f;
                s += bell(t, t0, chord[k], 2.6f) * 0.16f + bell(t, t0, chord[k] * 1.004f, 2.8f) * 0.12f;
            }
            for (int k = 0; k < 7; k++) s += bell(t, hit + 0.12f + k * 0.06f, glit[k], 8.0f) * 0.10f;   // glitter falling
        }
        out[i] = s;
    }
}

// ---- Boss fights ----
// The clock starts: two war-drum hits, then a horn call rising a fifth (detuned saws, softened)
static void renderBossStart(float* out, int n) {
    float ph[3] = { 0, 0, 0 }, lp = 0.0f, dph = 0.0f;
    for (int i = 0; i < n; i++) {
        float t = i / SR, s = 0.0f;
        for (int k = 0; k < 2; k++) {                                    // drum: thump + skin noise
            float u = t - k * 0.16f;
            if (u < 0) continue;
            float f = 55.0f + 90.0f * expf(-u * 18.0f);
            dph += f / SR; if (dph >= 1.0f) dph -= 1.0f;
            s += sinf(TWO_PI * dph) * expf(-u * 9.0f) * (k ? 0.9f : 0.7f);
            s += noise() * expf(-u * 40.0f) * 0.25f;
        }
        if (t > 0.3f) {                                                  // horn: D then A, swelling
            float u = t - 0.3f;
            float f = u < 0.28f ? 146.8f : 220.0f;
            float env = (u < 0.06f ? u / 0.06f : 1.0f) * (t > 1.0f ? (1.3f - t) / 0.3f : 1.0f);
            if (env < 0) env = 0;
            float h = 0.0f;
            static const float DET[3] = { 1.0f, 1.006f, 0.995f };
            for (int k = 0; k < 3; k++) {
                ph[k] += f * DET[k] / SR; if (ph[k] >= 1.0f) ph[k] -= 1.0f;
                h += (ph[k] * 2.0f - 1.0f);                              // saw
            }
            lp += (h - lp) * 0.12f;                                      // brassy, not buzzy
            s += lp * 0.28f * env;
        }
        out[i] = s;
    }
}
// One tick of the last seconds: a short hollow wood-block knock
static void renderBossTick(float* out, int n) {
    for (int i = 0; i < n; i++) {
        float t = i / SR;
        float e = expf(-t * 60.0f);
        out[i] = (sinf(TWO_PI * 1180.0f * t) * 0.7f + sinf(TWO_PI * 1770.0f * t) * 0.3f) * e
               + noise() * expf(-t * 300.0f) * 0.3f;
    }
}
// Out of time: two heavy blows falling in pitch, a low rumble under them
static void renderBossTimeUp(float* out, int n) {
    float ph = 0.0f, lp = 0.0f;
    for (int i = 0; i < n; i++) {
        float t = i / SR, s = 0.0f;
        for (int k = 0; k < 2; k++) {
            float u = t - k * 0.32f;
            if (u < 0) continue;
            float base = k ? 98.0f : 131.0f;                             // G2 then... down a fourth
            s += sinf(TWO_PI * base * u) * expf(-u * 3.2f) * 0.55f
               + sinf(TWO_PI * base * 1.5f * u) * expf(-u * 4.0f) * 0.25f
               + sinf(TWO_PI * base * 0.5f * u) * expf(-u * 2.5f) * 0.35f;
            s += noise() * expf(-u * 30.0f) * 0.3f;
        }
        float f = 38.0f + 10.0f * sinf(t * 3.0f);                        // rumble
        ph += f / SR; if (ph >= 1.0f) ph -= 1.0f;
        lp += (noise() - lp) * 0.02f;
        float env = t < 0.1f ? t / 0.1f : expf(-(t - 0.1f) * 1.6f);
        s += (sinf(TWO_PI * ph) * 0.4f + lp * 1.4f) * env;
        out[i] = s;
    }
}
// The Boss Gong: a bronze crash with inharmonic partials that bloom and hum out, a slow beat
static void renderGong(float* out, int n) {
    static const float P[7] = { 1.0f, 1.52f, 2.31f, 2.92f, 3.61f, 4.48f, 5.37f };   // gong-like partial ratios
    static const float A[7] = { 0.55f, 0.42f, 0.35f, 0.28f, 0.22f, 0.16f, 0.12f };
    static const float D[7] = { 1.1f, 1.5f, 2.0f, 2.6f, 3.3f, 4.2f, 5.0f };
    const float f0 = 92.0f;
    float lp = 0.0f;
    for (int i = 0; i < n; i++) {
        float t = i / SR, s = 0.0f;
        float bloom = 1.0f - expf(-t * 9.0f);                            // the high partials swell in a moment late
        for (int k = 0; k < 7; k++) {
            float beat = 1.0f + 0.08f * sinf(TWO_PI * (0.7f + k * 0.37f) * t);
            float a = A[k] * expf(-t * D[k] * 0.55f) * (k < 2 ? 1.0f : bloom) * beat;
            s += sinf(TWO_PI * f0 * P[k] * t + k * 0.7f) * a;
        }
        lp += (noise() - lp) * 0.3f;                                     // the mallet strike
        s += lp * expf(-t * 25.0f) * 0.9f;
        s += sinf(TWO_PI * 46.0f * t) * expf(-t * 6.0f) * 0.4f;          // thump
        out[i] = s * (t < 0.003f ? t / 0.003f : 1.0f);
    }
}

// The Gem Cutter's wheel getting up to speed: a rising whirr with a stony hiss
static void renderGemStart(float* out, int n) {
    float ph = 0.0f, hp = 0.0f;
    for (int i = 0; i < n; i++) {
        float t = i / SR, u = (float)i / n, nz = noise();
        ph += (120.0f + 420.0f * u * (2.0f - u)) / SR;
        hp += (nz - hp) * 0.55f;
        float env = (u < 0.25f ? u * 4.0f : 1.0f) * (1.0f - u * u);
        out[i] = (sinf(TWO_PI * ph) * 0.4f + sinf(TWO_PI * ph * 2.0f) * 0.2f + (nz - hp) * 0.25f * (0.7f + 0.3f * sinf(TWO_PI * 24.0f * t))) * env;
    }
}
// A clean stroke: a quick zing of the wheel, then the facet rings (C6, E6, G6 for the three)
static void renderGemCut(float* out, int n, int k) {
    static const float NOTE[3] = { 1046.5f, 1318.5f, 1568.0f };
    float hp = 0.0f;
    for (int i = 0; i < n; i++) {
        float t = i / SR, nz = noise();
        hp += (nz - hp) * 0.4f;
        float zing = (nz - hp) * expf(-t * 38.0f) * 0.8f + sinf(TWO_PI * (2600.0f + 2400.0f * t) * t) * expf(-t * 45.0f) * 0.25f;
        out[i] = zing + ping(t, 0.02f, NOTE[k], 9.0f) * 0.6f + ping(t, 0.02f, NOTE[k] * 2.76f, 16.0f) * 0.22f + ping(t, 0.05f, NOTE[k] * 2.0f, 12.0f) * 0.18f;
    }
}
// A slip: a dull crack and a crumb falling off
static void renderGemCrack(float* out, int n) {
    float lp = 0.0f;
    for (int i = 0; i < n; i++) {
        float t = i / SR, nz = noise();
        lp += (nz - lp) * 0.35f;
        out[i] = lp * expf(-t * 60.0f) * 1.5f + sinf(TWO_PI * 210.0f * t) * expf(-t * 32.0f) * 0.6f
               + ping(t, 0.09f, 640.0f, 50.0f) * 0.3f + ping(t, 0.15f, 520.0f, 60.0f) * 0.2f;
    }
}
// Perfect: the three notes together, an octave bell on top and a trail of glints
static void renderGemPerfect(float* out, int n) {
    static const float F[5] = { 1046.5f, 1318.5f, 1568.0f, 2093.0f, 2637.0f };
    for (int i = 0; i < n; i++) {
        float t = i / SR, v = 0.0f;
        for (int k = 0; k < 5; k++) v += ping(t, k * 0.07f, F[k], 3.6f) * 0.34f + ping(t, k * 0.07f, F[k] * 2.01f, 7.0f) * 0.10f;
        for (int k = 0; k < 7; k++) v += ping(t, 0.42f + k * 0.085f, 3136.0f + (k * 5 % 7) * 260.0f, 22.0f) * 0.12f;
        out[i] = v;
    }
}

// ---- The opening intro in the 3D world (intro3d.h has the timing) ----
static void renderIntroCave(float* out, int n) {
    float lp = 0, lp2 = 0;
    for (int i = 0; i < n; i++) {
        float t = i / SR, env = t < 0.8f ? t / 0.8f : 1.0f, e = n / SR - t;
        if (e < 0.8f) env *= e / 0.8f;
        lp += (noise() - lp) * 0.02f; lp2 += (lp - lp2) * 0.05f;
        float s = lp2 * 6.0f * env * (0.7f + 0.3f * sinf(t * 2.1f));
        for (int k = 0; k < 2; k++) {                // a drip and its echoes
            float t0 = k ? 0.62f : 0.12f, f = k ? 1180.0f : 1420.0f;
            for (int e2 = 0; e2 < 3; e2++) {
                float u = t - t0 - e2 * 0.19f;
                if (u > 0) s += sinf(TWO_PI * (f * u + 900.0f * u * u)) * expf(-u * 38.0f) * (e2 ? 0.16f / e2 : 0.42f);
            }
        }
        out[i] = s;
    }
}
static void renderIntroCart(float* out, int n) {
    const float len = 2.62f;                         // I3_RIDE to I3_STOP
    float lp = 0, lp2 = 0, low = 0, band = 0, dist = 0, lastJ = 0, jt = 9, jk = 0;
    for (int i = 0; i < n; i++) {
        float t = i / SR, x = t / len, nz = noise();
        if (x > 1) x = 1;
        float v = 0.35f + 1.3f * x;                  // how fast it rolls (rideZ)
        dist += v * 9.0f / SR;
        if (floorf(dist) > lastJ) { lastJ = floorf(dist); jt = 0; jk = ((int)lastJ & 1) ? 1.0f : 0.72f; }   // the rail joints
        jt += 1.0f / SR;
        lp += (nz - lp) * (0.05f + 0.05f * x); lp2 += (nz - lp2) * 0.30f;
        float s = lp * 2.3f * (0.45f + 0.55f * x);   // the rumble
        s += (sinf(TWO_PI * 128.0f * jt) * 0.8f + sinf(TWO_PI * 910.0f * jt) * 0.20f + lp2 * 0.5f) * expf(-jt * 42.0f) * jk;
        s += sinf(TWO_PI * (520.0f + 90.0f * sinf(t * 23.0f)) * t) * 0.018f * x;                             // iron singing
        float fc = 350.0f + 2600.0f * x * x, f = 2.0f * sinf(3.14159f * fc / SR), high = nz - low - 0.5f * band;   // wind, rising
        band += f * high; low += f * band;
        s += band * 0.55f * x * x;
        float env = t < 0.12f ? t / 0.12f : 1;
        if (t > len) env *= expf(-(t - len) * 60.0f);
        out[i] = s * env;
    }
}
static void renderIntroCrash(float* out, int n) {
    static const float BAR[5] = { 311.0f, 742.0f, 1187.0f, 1933.0f, 2741.0f };
    static const float COIN[6] = { 2637.0f, 3136.0f, 2093.0f, 3520.0f, 2794.0f, 3951.0f };
    float lp = 0, sw = 0, low = 0;
    for (int i = 0; i < n; i++) {
        float t = i / SR, nz = noise(), s = 0;
        lp += (nz - lp) * 0.22f;
        s += sinf(TWO_PI * (55.0f + 80.0f * expf(-t * 22.0f)) * t) * expf(-t * 9.0f) * 1.0f + lp * expf(-t * 16.0f) * 1.1f;
        for (int k = 0; k < 5; k++) s += sinf(TWO_PI * BAR[k] * t) * expf(-t * (11.0f + k * 4)) * 0.20f;
        float f = 2.0f * sinf(3.14159f * (500.0f + 1300.0f * sinf(3.14159f * (t > 0.8f ? 1 : t / 0.8f))) / SR), high = nz - low - 0.45f * sw;   // the somersault
        sw += f * high; low += f * sw;
        if (t < 0.8f) s += sw * 0.20f * sinf(3.14159f * t / 0.8f);
        for (int k = 0; k < 14; k++) s += bell(t, 0.10f + k * 0.075f + 0.02f * (k * 7 % 5), COIN[k % 6], 20.0f) * 0.11f;                     // gold on stone
        out[i] = s;
    }
}
static void renderIntroLand(float* out, int n) {
    float lp = 0;
    for (int i = 0; i < n; i++) {
        float t = i / SR; lp += (noise() - lp) * 0.16f;
        out[i] = sinf(TWO_PI * (62.0f + 70.0f * expf(-t * 40.0f)) * t) * expf(-t * 14.0f) + lp * expf(-t * 20.0f) * 1.2f;
    }
}

// The star in the rebirth blast: a chord of light climbing out of the fire with the air rushing toward it,
// brightest when the screen is all white, then bells ringing out while you're reborn.
static void renderRebirthStar(float* out, int n) {
    static const float CHORD[6] = { 329.6f, 493.9f, 659.3f, 830.6f, 987.8f, 1480.0f };   // E B E G# B F#
    static const float GLINT[6] = { 1975.5f, 2489.0f, 2960.0f, 3322.4f, 2637.0f, 3951.1f };
    const float top = (132 - REBIRTH_STAR_FRAME) / 60.0f;       // main.c FX_BLACK: fully white
    float ph[12] = { 0 }, low = 0, band = 0, up = 0, env = 0, f = 0, sine[257];
    for (int k = 0; k < 257; k++) { float w = sinf(TWO_PI * k / 256); sine[k] = w + 0.25f * w * w * w; }   // (sinf 13 times a sample would hold up the launch)
    struct { int at; float re, im, c, s; } b[14];               // bells: a circle that shrinks as it turns
    for (int k = 0; k < 14; k++) {
        bool glint = k < 9;                                     // glints, closer and closer together; then the chord rung on the white
        float t0 = glint ? 0.25f + 0.86f * sqrtf(k / 9.0f) : top + (k - 9) * 0.035f, w = TWO_PI * (glint ? GLINT[k % 6] : CHORD[k - 8] * 2) / SR;
        float d = expf(-(glint ? 9.0f : 2.4f) / SR);
        b[k].at = (int)(t0 * SR); b[k].re = glint ? 0.03f + 0.008f * k : 0.13f; b[k].im = 0; b[k].c = cosf(w) * d; b[k].s = sinf(w) * d;
    }
    for (int i = 0; i < n; i++) {
        float t = i / SR, x = t < top ? t / top : 1, u = t - top, s = 0;
        if (!(i & 15)) {
            up = (0.75f + 0.25f * x * x * (3 - 2 * x)) / SR;    // the chord slides up a fourth into place
            env = u < 0 ? x * sqrtf(x) * (0.30f + 0.70f * x) : expf(-u * 1.9f);
            f = 2 * sinf(3.14159f * (500 + 3000 * x * x) / SR);
        }
        for (int k = 0; k < 12; k++) {                          // each note twice, a hair apart: it shimmers
            float in = x * 1.8f - (k >> 1) * 0.16f;             // the high ones join later
            ph[k] += CHORD[k >> 1] * up * (k & 1 ? 1.0045f : 1); if (ph[k] >= 1) ph[k] -= 1;
            if (in <= 0) continue;
            float a = ph[k] * 256; int q = (int)a;
            s += (sine[q] + (sine[q + 1] - sine[q]) * (a - q)) * (in < 1 ? in : 1) * (0.13f - 0.006f * k);
        }
        s *= env;
        if (u < 0.25f) {                                        // the rush of air
            float high = noise() - low - 0.5f * band;
            band += f * high; low += f * band;
            s += band * 0.30f * x * x * x * (u < 0 ? 1 : expf(-u * 22));
        }
        for (int k = 0; k < 14; k++) {
            if (i < b[k].at) continue;
            float re = b[k].re * b[k].c - b[k].im * b[k].s;
            b[k].im = b[k].re * b[k].s + b[k].im * b[k].c; b[k].re = re;
            s += b[k].im;
        }
        out[i] = s;
    }
}

void sfx_render(int id, int16_t* out) {
    int n = sfx_length(id);
    float* buf = (float*)malloc(n * sizeof(float));
    if (!buf) { memset(out, 0, n * sizeof(int16_t)); return; }
    memset(buf, 0, n * sizeof(float));
    switch (id) {
    case SFX_MINE1:  renderMine(buf, n, 1650.0f); break;
    case SFX_MINE2:  renderMine(buf, n, 1850.0f); break;
    case SFX_MINE3:  renderMine(buf, n, 2080.0f); break;
    case SFX_BREAK:  renderBreak(buf, n);         break;
    case SFX_SELL:   renderSell(buf, n);          break;
    case SFX_POTION: renderPotion(buf, n);        break;
    case SFX_PORTAL: renderPortal(buf, n);        break;
    case SFX_SHOP_OPEN: renderShopOpen(buf, n);   break;
    case SFX_ALCH_OPEN: renderAlchOpen(buf, n);   break;
    case SFX_CURSOR: renderCursor(buf, n);        break;
    case SFX_TAB:    renderTab(buf, n);           break;
    case SFX_BUY:    renderBuy(buf, n);           break;
    case SFX_DENY:   renderDeny(buf, n);          break;
    case SFX_INTRO_STRIKE:  renderIntroStrike(buf, n);  break;
    case SFX_INTRO_SHATTER: renderIntroShatter(buf, n); break;
    case SFX_INTRO_LETTER:  renderIntroLetter(buf, n);  break;
    case SFX_INTRO_LOGO:    renderIntroLogo(buf, n);    break;
    case SFX_INTRO_SHINE:   renderIntroShine(buf, n);   break;
    case SFX_TITLE_START:   renderTitleStart(buf, n);   break;
    case SFX_INTRO_3D:      renderIntro3D(buf, n);      break;
    case SFX_BOSS_START:    renderBossStart(buf, n);    break;
    case SFX_BOSS_TICK:     renderBossTick(buf, n);     break;
    case SFX_BOSS_TIMEUP:   renderBossTimeUp(buf, n);   break;
    case SFX_GONG:          renderGong(buf, n);         break;
    case SFX_GEM_START:     renderGemStart(buf, n);     break;
    case SFX_GEM_CUT1: case SFX_GEM_CUT2: case SFX_GEM_CUT3:
        renderGemCut(buf, n, id - SFX_GEM_CUT1); break;
    case SFX_GEM_CRACK:     renderGemCrack(buf, n);     break;
    case SFX_GEM_PERFECT:   renderGemPerfect(buf, n);   break;
    case SFX_INTRO_CAVE:    renderIntroCave(buf, n);    break;
    case SFX_INTRO_CART:    renderIntroCart(buf, n);    break;
    case SFX_INTRO_CRASH:   renderIntroCrash(buf, n);   break;
    case SFX_INTRO_LAND:    renderIntroLand(buf, n);    break;
    case SFX_REBIRTH_STAR:  renderRebirthStar(buf, n);  break;
    case SFX_BREAK_STONE2: case SFX_BREAK_STONE3:
        renderBreakStone(buf, n, id - SFX_BREAK_STONE2 + 1); break;
    case SFX_BREAK_METAL1: case SFX_BREAK_METAL2: case SFX_BREAK_METAL3:
        renderBreakMetal(buf, n, id - SFX_BREAK_METAL1); break;
    case SFX_BREAK_GEM1: case SFX_BREAK_GEM2: case SFX_BREAK_GEM3:
        renderBreakGem(buf, n, id - SFX_BREAK_GEM1); break;
    case SFX_BREAK_ICE1: case SFX_BREAK_ICE2: case SFX_BREAK_ICE3:
        renderBreakIce(buf, n, id - SFX_BREAK_ICE1); break;
    case SFX_BREAK_FUNGAL1: case SFX_BREAK_FUNGAL2: case SFX_BREAK_FUNGAL3:
        renderBreakFungal(buf, n, id - SFX_BREAK_FUNGAL1); break;
    case SFX_BREAK_COSMIC1: case SFX_BREAK_COSMIC2: case SFX_BREAK_COSMIC3:
        renderBreakCosmic(buf, n, id - SFX_BREAK_COSMIC1); break;
    }
    // Short fade at the very end so no effect stops with a click
    int fade = (int)(0.012f * SR);
    if (fade > n / 4) fade = n / 4;
    for (int i = 0; i < fade; i++) buf[n - 1 - i] *= (float)i / fade;
    // Scale every effect to the same peak so none is too quiet or distorted
    float peak = 0.0001f;
    for (int i = 0; i < n; i++) { float a = fabsf(buf[i]); if (a > peak) peak = a; }
    float g = SFX_PEAK[id] / peak;
    for (int i = 0; i < n; i++) out[i] = toS16(buf[i] * g);
    free(buf);
}

// ===================================================================
//  Music
//  Each song is written as text: one chord per bar, a melody with one
//  token per eighth note ("-" holds, "." rests), and 16-step patterns
//  for bass and drums. Edit these to change the songs.
// ===================================================================
typedef struct {
    int bpm, bars;
    const char* chords;   // one per bar, e.g. "C G Am F"
    const char* melody;   // 8 tokens per bar
    const char* bass;     // 16 steps, repeats every bar: R=root F=fifth O=octave -=hold .=rest
    const char* kick;     // 16 steps: x=hit o=soft .=none
    const char* snare;
    const char* hat;

    int   leadWave;  float leadDuty, leadDecay, leadVol, leadVibrato, leadSoft; int leadOct;
    int   bassWave;  float bassDecay, bassVol;
    int   arpWave;   float arpDecay, arpVol; int arpEvery;   // arpEvery: steps between arp notes (0 = off)
    float padVol;
    float drumVol;
} Song;

static const Song SONGS[NUM_SONGS] = {
    // ---- Haven: bright and bouncy, for town and the normal cave ----
    { 112, 16,
      "C G Am F  C G F G  Am F C G  F G C C",
      "E5 - G5 - C6 - G5 E5   D5 - G5 - B5 - A5 G5   C5 - E5 - A5 - G5 E5   F5 - E5 D5 C5 - . . "
      "E5 - G5 - C6 - D6 C6   B5 - G5 - D6 - B5 G5   A5 - C6 - A5 G5 F5 E5  D5 - - - G4 - . . "
      "A5 - - G5 E5 - C5 -    F5 - A5 - C6 - A5 -    G5 - E5 - C5 - E5 G5   B5 - - A5 G5 - D5 - "
      "A5 - G5 - F5 - A5 -    B5 - A5 - G5 - B5 -    C6 - G5 - E5 - G5 -    C6 - - - . . . . ",
      "R.R.F.R.R.R.F.O.",
      "x.......x.......",
      "....x.......x...",
      "..o...o...o...o.",
      W_SQUARE, 0.25f, 1.6f, 0.20f, 0.004f, 0.30f, 0,
      W_TRI,    5.0f, 0.42f,
      W_SQUARE, 16.0f, 0.06f, 2,
      0.0f,
      0.55f },

    // ---- Rebirth Room: slow, grand and mysterious ----
    { 72, 8,
      "Dm Bb Gm A  Dm Bb C A",
      "A5 - - - F5 - D5 -    D6 - - - Bb5 - F5 -   G5 - Bb5 - D6 - C6 Bb5   A5 - - - C#6 - E6 - "
      "F6 - - - E6 - D6 -    D6 - - - F5 - Bb5 -   C6 - E5 - G5 - E6 -      C#6 - - - A5 - - - ",
      "R---------------",
      "x...............",
      "................",
      "................",
      W_SINE,   0.5f, 2.2f, 0.26f, 0.006f, 0.0f, 0,
      W_TRI,    0.5f, 0.45f,
      W_SINE,   6.0f, 0.10f, 2,
      0.11f,
      0.45f },

    // ---- Rebirth Cave 1: dark and driving ----
    { 128, 16,
      "Em Em C D  Em Em C B  Em Em C D  Em Em C B",
      "E5 - - B4 E5 - G5 -   F#5 - E5 - D5 - B4 -   C5 - E5 - G5 - E5 -     F#5 - - - D5 - A4 - "
      "E5 - - B4 E5 - G5 -   A5 - G5 - F#5 - E5 -   G5 - - F#5 E5 - C5 -    D#5 - - - B4 - . . "
      ". . E4 - G4 - B4 -    E5 - D5 - B4 - G4 -    C5 - - - E5 - G5 -      F#5 - - - A5 - F#5 - "
      "B5 - - - A5 G5 F#5 E5 G5 - - - F#5 E5 D5 B4  C5 - E5 - G5 - B5 -     D#5 - F#5 - B5 - - - ",
      "RRORRROFRRORRFOR",
      "x...x...x...x...",
      "....x.......x..o",
      "o.x.o.x.o.x.o.xo",
      W_SQUARE, 0.5f, 1.4f, 0.17f, 0.006f, 0.55f, -1,
      W_SQUARE, 9.0f, 0.30f,
      W_SAW,    20.0f, 0.045f, 1,
      0.05f,
      0.60f },

    // ---- Lantern Walk: warm and easygoing (town / normal cave rotation) ----
    { 96, 16,
      "F C Dm Bb  F C Bb C  Dm Bb F C  Bb C F F",
      "A5 - - G5 F5 - C5 -    E5 - - D5 C5 - G5 -    F5 - A5 - D6 - C6 A5   Bb5 - - A5 F5 - D5 - "
      "C5 - F5 - A5 - G5 F5   G5 - - - E5 - C5 -     D5 - F5 - Bb5 - A5 G5  G5 - - - . . . . "
      "D6 - - C6 A5 - F5 -    Bb5 - D6 - F6 - D6 Bb5 A5 - - G5 A5 - C6 -    G5 - - - E5 - G5 - "
      "F5 - D5 - F5 - Bb5 -   A5 - G5 - E5 - C5 -    F5 - A5 - C6 - A5 -    F5 - - - . . . . ",
      "R...F...R.R.F...",
      "x.......x.......",
      "....o.......o...",
      "o.o.o.o.o.o.o.o.",
      W_TRI,    0.5f, 1.2f, 0.30f, 0.005f, 0.0f, 0,
      W_TRI,    3.0f, 0.42f,
      W_SINE,   8.0f, 0.07f, 2,
      0.06f,
      0.40f },

    // ---- Deep Shaft: adventurous, minor key (town / normal cave rotation) ----
    { 120, 16,
      "Am F G Em  Am F G E  F G Am Am  F G E E",
      "A4 - C5 - E5 - A5 -    G5 - F5 - E5 - C5 -    D5 - - B4 D5 - G5 -    E5 - - - . . B4 - "
      "A4 - C5 - E5 - A5 B5   C6 - B5 - A5 - F5 -    G5 - A5 - B5 - D6 -    B5 - - - G#5 - E5 - "
      "F5 - A5 - C6 - A5 -    G5 - B5 - D6 - B5 -    C6 - B5 - A5 - E5 -    A5 - - - . . E5 - "
      "F5 - - A5 G5 - F5 -    D5 - - G5 F5 - D5 -    E5 - G#5 - B5 - D6 -   E6 - - - B5 - G#5 - ",
      "R.RR.RF.R.RR.FO.",
      "x.....x...x.....",
      "....x.......x...",
      "x.o.x.o.x.o.x.o.",
      W_SQUARE, 0.125f, 1.8f, 0.16f, 0.004f, 0.35f, 0,
      W_SQUARE, 6.0f, 0.32f,
      W_TRI,    14.0f, 0.06f, 2,
      0.0f,
      0.55f },

    // ---- Crystal Hollow: dreamy and sparkly (town / normal cave rotation) ----
    { 100, 16,
      "D F#m G A  Bm F#m G A  D F#m G A  Em A D D",
      "F#5 - A5 - D6 - A5 -   C#6 - - A5 F#5 - E5 -  D5 - G5 - B5 - D6 -    C#6 - - - E6 - - - "
      "D6 - C#6 - B5 - F#5 -  A5 - - F#5 C#6 - A5 -  B5 - A5 - G5 - D5 -    E5 - - - . . . . "
      "A5 - F#5 - A5 - D6 -   C#6 - E6 - C#6 - A5 -  B5 - D6 - G6 - D6 -    E6 - - - C#6 - - - "
      "G5 - B5 - E6 - D6 -    C#6 - - - A5 - E5 -    F#5 - A5 - D6 - - -    . . . . . . . . ",
      "R-------F-------",
      "x.........x.....",
      "........o.......",
      "..o...o...o...o.",
      W_SINE,   0.5f, 3.0f, 0.24f, 0.006f, 0.0f, 0,
      W_TRI,    1.2f, 0.40f,
      W_SINE,   10.0f, 0.08f, 1,
      0.07f,
      0.35f },

    // ---- Miner's March: cheerful march (town / normal cave rotation) ----
    { 116, 16,
      "G C D G  G C Am D  C D Em C  Am D G G",
      "D6 - B5 A5 - - G5 -   E5 - - - C5 - A4 -   F#4 - A4 B4 - - D5 -   G5 - - - - - . . "
      "D6 - B5 A5 - - G5 -   E5 - - - C5 - A4 -   E4 - F#4 G4 - - F#4 -   D5 - - - . . E5 - "
      "G5 - - A5 - - C6 -   A5 - F#5 - - A5 B5 -   G5 - - B5 - - A5 -   C6 - - - G5 - - - "
      "E5 - D5 A4 - - G4 -   D5 - - - A4 - F#4 -   G4 - A4 B4 - - D5 -   G5 - - - - - - -",
      "R.F.R.F.R.F.R.O.",
      "x.......x.......",
      "....x.......x...",
      "..o...o...o...o.",
      W_SQUARE, 0.25f, 1.5f, 0.19f, 0.004f, 0.25f, 0,
      W_TRI, 5.0f, 0.42f,
      W_SQUARE, 14.0f, 0.05f, 4,
      0.0f,
      0.55f },

    // ---- Sunny Seam: relaxed and sunny (town / normal cave rotation) ----
    { 104, 16,
      "A D E A  A D Bm E  D E F#m D  Bm E A A",
      "C#6 - B5 - - A5 F#5 -   D5 - B4 A4 - - B4 -   G#4 - F#4 - - G#4 F#4 -   A4 - B4 - C#5 - - - "
      "C#6 - B5 - - A5 F#5 -   D5 - B4 A4 - - B4 -   F#5 - G#5 - - A5 B5 -   E5 - - - - - - - "
      "F#5 - - A5 - - D6 -   G#5 - F#5 - E5 - D5 -   C#5 - - B4 - - A4 -   D5 - - - - - - - "
      "B4 - E5 - - G#5 F#5 -   E5 - F#5 G#5 - - B5 -   C#6 - B5 - - A5 F#5 -   A5 - - - E5 - - -",
      "R...F.R.R...F.O.",
      "x.......x..x....",
      "....o.......o...",
      "o.o.o.o.o.o.o.o.",
      W_TRI, 0.5f, 1.3f, 0.30f, 0.005f, 0.0f, 0,
      W_TRI, 3.0f, 0.42f,
      W_SINE, 9.0f, 0.07f, 2,
      0.05f,
      0.42f },

    // ---- Ember Descent: Rebirth Cave 1, fast and fiery ----
    { 132, 16,
      "Dm Dm Bb C  Dm Dm Bb A  Gm Bb F C  Dm Bb A A",
      "F5 - D5 - A4 - C5 -   D5 - F5 - - D5 C5 -   F5 - G5 - Bb5 - C6 -   C6 - - - . . D6 - "
      "F5 - D5 - A4 - C5 -   D5 - F5 - - D5 C5 -   F5 - G5 - Bb5 - C6 -   A5 - - - - - - - "
      "D6 C6 Bb5 - G5 Bb5 C6 -   F5 - D5 - Bb4 C5 Bb4 C5   A4 C5 D5 - F5 G5 D5 -   C5 - - - E5 - - - "
      "F5 - D5 - A4 - C5 -   D5 - F5 - - Bb5 C6 -   Db6 - E6 - Db6 - E6 -   A5 - - - - - . .",
      "RRORRROFRRORRFOR",
      "x...x...x...x...",
      "....x.......x..o",
      "o.x.o.x.o.x.o.xo",
      W_SQUARE, 0.5f, 1.4f, 0.17f, 0.006f, 0.55f, -1,
      W_SQUARE, 9.0f, 0.30f,
      W_SAW, 20.0f, 0.045f, 1,
      0.05f,
      0.60f },

    // ---- Crimson Pulse: Rebirth Cave 1, relentless pulse ----
    { 140, 16,
      "Am Am F G  Am Am Dm E  F G Em Am  Dm F E E",
      "E5 - - G5 A5 - D6 -   A5 - C6 - E6 - D6 -   C6 - - D6 C6 - D6 -   G5 - F5 - D5 - - - "
      "E5 - - G5 A5 - D6 -   A5 - C6 - E6 - D6 -   A5 - - G5 D5 - C5 -   E5 - - - . . G#5 - "
      "F5 - - - C6 - D6 -   B5 - A5 G5 - - F5 -   E5 - - - B4 - D5 -   A4 - - - C5 - - - "
      "D5 - - F5 A5 - G5 -   A5 - C6 - C6 - A5 -   E5 - - G#5 E5 - D5 -   E5 - - - - - - -",
      "R.RRR.RRF.FFR.OR",
      "x.x...x.x.x...x.",
      "....x.......x...",
      "xoxoxoxoxoxoxoxo",
      W_SQUARE, 0.25f, 1.6f, 0.15f, 0.005f, 0.45f, -1,
      W_SAW, 8.0f, 0.26f,
      W_SQUARE, 18.0f, 0.04f, 2,
      0.0f,
      0.62f },

    // ---- Bloodstone March: Rebirth Cave 1, heavy minor march ----
    { 116, 16,
      "Gm Eb F Gm  Gm Eb D D  Cm Gm Eb F  Gm Cm D D",
      "Bb5 - C6 - Bb5 - C6 -   G5 - - Bb5 - - C6 -   F5 - Eb5 - F5 - A5 -   G5 - - - . . F5 - "
      "Bb5 - C6 - Bb5 - C6 -   G5 - - Bb5 - - C6 -   A5 - Gb5 - D5 - C5 -   D5 - - - - - . . "
      "Eb5 - F5 - - C5 F5 -   G5 - - Bb5 D6 - C6 -   G5 - F5 - - G5 Bb5 -   F5 - Eb5 - F5 - - - "
      "Bb5 - C6 - Bb5 - C6 -   C6 - - Bb5 - - G5 -   Gb5 - D5 - A5 - D6 -   D6 - - - - - - -",
      "R..RR..RF..FO..R",
      "x..x..x.x..x..x.",
      "....x.......x...",
      "o.o.o.o.o.o.o.o.",
      W_SAW, 0.5f, 1.2f, 0.15f, 0.006f, 0.65f, 0,
      W_SQUARE, 7.0f, 0.32f,
      W_TRI, 12.0f, 0.06f, 4,
      0.07f,
      0.62f },

    // ---- Void Whisper: Rebirth Cave 1, slow and eerie ----
    { 84, 16,
      "Cm Ab Fm G  Cm Ab Bb G  Ab Bb Cm Cm  Fm Ab G G",
      "C6 - - - - - Bb5 -   Eb5 - - - C5 - Ab4 -   F4 - - - - - Ab4 -   G4 - - - - - . . "
      "C6 - - - - - Bb5 -   Eb5 - - - C5 - Ab4 -   F4 - - - - - G4 -   G4 - - - - - - - "
      "Ab4 - - Bb4 - - Eb5 -   Bb5 - Ab5 - D5 - C5 -   G4 - - F4 - - G4 -   C5 - - - . . F5 - "
      "Ab5 - - - - - F5 -   Eb5 - - - C5 - Ab4 -   G4 - - - - - B4 -   G4 - - - - - . .",
      "R-------F-------",
      "x.........x.....",
      "................",
      "....o.......o...",
      W_SINE, 0.5f, 2.0f, 0.27f, 0.008f, 0.0f, 0,
      W_TRI, 1.0f, 0.42f,
      W_SINE, 6.0f, 0.08f, 2,
      0.10f,
      0.40f },

    // ---- Shadow Run: Rebirth Cave 1, breakneck chase ----
    { 150, 16,
      "F#m D E F#m  F#m D E C#  D E F#m F#m  Bm D C# C#",
      "C#6 B5 A5 - F#5 - A5 B5   D6 B5 - D6 A5 - B5 -   E6 D6 C#6 - E6 - D6 B5   F#5 - E5 - C#5 - - - "
      "C#6 B5 A5 - F#5 - A5 B5   D6 B5 - D6 A5 - B5 -   E6 D6 C#6 - E6 - D6 B5   C#6 - C#6 - C#6 - - - "
      "D6 - B5 - D6 - B5 -   E6 - D6 - G#5 F#5 G#5 C#6   A5 - F#5 - C#5 - E5 -   F#5 - - - - - . . "
      "B5 D6 B5 - F#5 - E5 D5   D6 B5 - D6 A5 - B5 -   F5 C#5 F5 - G#5 - C#6 C#6   C#6 - - - . . C#6 -",
      "ROROROROFOFOROFO",
      "x...x...x...x.x.",
      "....x.......x...",
      "x.x.x.x.x.x.x.xx",
      W_SQUARE, 0.5f, 1.4f, 0.17f, 0.006f, 0.55f, -1,
      W_SQUARE, 10.0f, 0.28f,
      W_SAW, 22.0f, 0.04f, 1,
      0.0f,
      0.62f },

    // ---- Frozen Echoes: Rebirth Cave 2, cold and wistful ----
    { 92, 16,
      "Bm G D A  Bm G Em F#  G A Bm Bm  Em G F# F#",
      "F#5 - - - D5 - B4 -   D5 - G5 - B5 - D6 -   A5 - - - D6 - B5 -   A5 - - - . . B5 - "
      "F#5 - - - D5 - B4 -   D5 - G5 - B5 - D6 -   G5 - - - B5 - G5 -   F#5 - - - - - . . "
      "B4 - - G4 - - E4 -   A4 - G4 F#4 - - G4 -   F#4 - - A4 - - B4 -   B4 - - - . . D5 - "
      "G5 - - - B5 - C#6 -   D5 - G5 - B5 - D6 -   A#5 - - - C#6 - A#5 -   F#5 - - - - - - -",
      "R.......F...R...",
      "x.......x.......",
      "....o.......o...",
      "..o...o...o...o.",
      W_SINE, 0.5f, 2.4f, 0.25f, 0.007f, 0.0f, 0,
      W_TRI, 2.0f, 0.42f,
      W_SINE, 9.0f, 0.08f, 1,
      0.07f,
      0.38f },

    // ---- Glacier Heart: Rebirth Cave 2, steady and brave ----
    { 104, 16,
      "Em C G D  Em C Am B  C D Em Em  Am C B B",
      "B4 - - D5 B4 - A4 -   E4 - - G4 - - E4 -   G4 - - E4 B4 - D5 -   D5 - - - - - - - "
      "B4 - - D5 B4 - A4 -   E4 - - G4 - - E4 -   E4 - - F#4 C5 - D5 -   B4 - F#5 - B5 - - - "
      "E5 - D5 - - C5 A4 -   F#4 - - - A4 - B4 -   G4 - E4 - - G4 E4 -   E4 - - - . . A4 - "
      "C5 - - G4 C5 - D5 -   E4 - - G4 - - E4 -   B4 - - D#5 F#5 - A5 -   B5 - - - - - . .",
      "R.R.F.R.R.R.F.O.",
      "x.....x...x.....",
      "....x.......x...",
      "o.o.o.o.o.o.o.o.",
      W_TRI, 0.5f, 1.4f, 0.30f, 0.005f, 0.0f, 0,
      W_TRI, 4.0f, 0.42f,
      W_SQUARE, 16.0f, 0.04f, 1,
      0.05f,
      0.48f },

    // ---- Aurora Drift: Rebirth Cave 2, floating and bright ----
    { 88, 16,
      "D Bm G A  D Bm Em A  G A F#m Bm  G Em A A",
      "A5 - - - D6 - B5 -   F#5 - - E5 - - - -   D5 - - - B4 - A4 -   A4 - G4 - E4 - - - "
      "A5 - - - D6 - B5 -   F#5 - - E5 - - - -   G5 - - - B5 - C#6 -   A5 - - - . . G5 - "
      "B5 - D6 - - B5 A5 -   E5 - - - - - - -   A4 - F#4 - - A4 B4 -   B4 - - - - - - - "
      "D5 - - - B4 - D5 -   E5 - - G5 - - - -   C#6 - - - A5 - B5 -   A5 - - - . . G5 -",
      "R-------F-------",
      "x.........x.....",
      "........o.......",
      "................",
      W_SINE, 0.5f, 2.8f, 0.25f, 0.006f, 0.0f, 0,
      W_TRI, 1.0f, 0.40f,
      W_SINE, 7.0f, 0.09f, 1,
      0.09f,
      0.32f },

    // ---- Snowblind: Rebirth Cave 2, a rushing blizzard ----
    { 126, 16,
      "C#m A B C#m  C#m A F#m G#  A B C#m C#m  F#m A G# G#",
      "C#6 B5 G#5 - C#6 - G#5 F#5   C#5 F#5 - A5 C#6 - B5 -   F#5 D#5 F#5 - B5 - C#6 B5   C#6 - B5 - C#6 - - - "
      "C#6 B5 G#5 - C#6 - G#5 F#5   C#5 F#5 - A5 C#6 - B5 -   A5 F#5 B5 - C#6 - B5 A5   G#5 - - - D#5 - - - "
      "E5 - F#5 - - E5 F#5 -   B5 - - C#6 B5 - A5 -   E5 - B4 - - G#4 F#4 -   C#5 - - - E5 - - - "
      "A5 B5 C#6 - A5 - F#5 E5   C#5 F#5 - A5 C#6 - B5 -   G#5 F#5 G#5 - C6 - G#5 D#5   G#5 - C6 - G#5 - - -",
      "RRORRROFRRORRFOR",
      "x...x...x...x...",
      "....x.......x...",
      "ooxoooxoooxoooxo",
      W_SQUARE, 0.125f, 1.6f, 0.15f, 0.004f, 0.4f, 0,
      W_TRI, 6.0f, 0.42f,
      W_SINE, 14.0f, 0.07f, 1,
      0.04f,
      0.52f },

    // ---- Permafrost: Rebirth Cave 2, slow and still ----
    { 80, 16,
      "F#m D A E  F#m D Bm C#  D E F#m F#m  Bm D C# C#",
      "A5 - - - - - B5 -   D6 - - - - - - -   A5 - - - - - F#5 -   E5 - C#5 - E5 - - - "
      "A5 - - - - - B5 -   D6 - - - - - - -   B5 - - - - - A5 -   C#6 - - - - - - - "
      "A5 - E5 - F#5 - B5 -   G#5 - - F#5 - - E5 -   C#5 - B4 - F#4 - A4 -   F#4 - - - - - - - "
      "B4 - - - - - E5 -   D6 - - - - - - -   G#5 - - - - - B5 -   C#6 - B5 - G#5 - - -",
      "R---------------",
      "x...............",
      "................",
      "..o.......o.....",
      W_TRI, 0.5f, 2.0f, 0.30f, 0.008f, 0.0f, 0,
      W_TRI, 0.6f, 0.40f,
      W_SINE, 5.0f, 0.09f, 2,
      0.11f,
      0.35f },

    // ---- Icicle Chimes: Rebirth Cave 2, tinkling and hopeful ----
    { 110, 16,
      "E C#m A B  E C#m F#m B  A B G#m C#m  A F#m B B",
      "G#5 - B5 - B5 - C#6 -   G#5 - - F#5 - - E5 -   C#5 - E5 - A5 - F#5 -   B5 - C#6 - B5 - - - "
      "G#5 - B5 - B5 - C#6 -   G#5 - - F#5 - - E5 -   C#5 - B4 - A4 - F#4 -   B4 - - - . . C#5 - "
      "E5 - F#5 - - E5 A5 -   F#5 - D#5 C#5 - - A4 -   G#4 - B4 - - G#4 F#4 -   C#5 - - - - - . . "
      "E5 - F#5 - C#6 - B5 -   F#5 - - D#5 - - E5 -   F#5 - G#5 - B5 - A5 -   B5 - - - - - . .",
      "R..R..F.R..R..O.",
      "x.....x.x.......",
      "....o.......o...",
      "o.o.o.o.o.o.o.o.",
      W_SQUARE, 0.25f, 2.2f, 0.16f, 0.004f, 0.2f, 0,
      W_TRI, 3.5f, 0.42f,
      W_SINE, 12.0f, 0.08f, 1,
      0.05f,
      0.42f },

    // ---- Spore Bloom: Rebirth Cave 3, bouncy and odd ----
    { 118, 16,
      "G Em C D  G Em Am D  C D Bm Em  C Am D D",
      "B5 D6 B5 - G5 E5 D5 -   E5 A5 - B5 E5 - G5 -   C6 A5 E5 - C5 A4 E4 -   D5 - - - . . F#5 - "
      "B5 D6 B5 - G5 E5 D5 -   E5 A5 - B5 E5 - G5 -   A5 D6 C6 - A5 D6 C6 -   D6 - - - A5 - - - "
      "C6 - A5 G5 E5 - G5 -   D5 - - C5 F#4 - A4 -   D5 - E5 A5 D6 - A5 -   E5 - - - - - . . "
      "C5 A4 G4 - E4 G4 A4 -   E5 F#5 - G5 E5 - F#5 -   A5 B5 A5 - D5 E5 F#5 -   D5 - - - F#5 - - -",
      "R..R.FR.R..R.OF.",
      "x..x....x..x....",
      "....x.......x...",
      "..x...x...x...x.",
      W_SQUARE, 0.25f, 2.6f, 0.16f, 0.0f, 0.3f, 0,
      W_SQUARE, 8.0f, 0.30f,
      W_TRI, 16.0f, 0.06f, 2,
      0.0f,
      0.55f },

    // ---- Glowcap Groove: Rebirth Cave 3, funky ----
    { 108, 16,
      "Dm Dm Gm A  Dm Dm Bb A  Gm A Dm Dm  Bb Gm A A",
      "F5 - D5 - A4 - D5 -   A5 - C6 - - A5 G5 -   D5 - Bb4 - G4 - Bb4 -   A4 - - - E5 - - - "
      "F5 - D5 - A4 - D5 -   A5 - C6 - - A5 G5 -   D6 - C6 - Bb5 - G5 -   A5 - G5 - A5 - - - "
      "D6 - - C6 G5 - F5 -   Db5 - - E5 - - G5 -   A5 - - C6 A5 - G5 -   D5 - F5 - A5 - - - "
      "D6 - C6 - Bb5 - G5 -   D5 - C5 - - G4 Bb4 -   E5 - G5 - Db6 - G5 -   A5 - - - - - - -",
      "R.RO.R.FR.RO.ROF",
      "x..x..x...x..x..",
      "....x.......x...",
      "xoxoxoxoxoxoxoxo",
      W_SAW, 0.5f, 2.0f, 0.14f, 0.0f, 0.6f, 0,
      W_SQUARE, 10.0f, 0.30f,
      W_SQUARE, 20.0f, 0.04f, 4,
      0.0f,
      0.58f },

    // ---- Toxic Tunnels: Rebirth Cave 3, tense and bubbling ----
    { 136, 16,
      "Cm Cm Ab Bb  Cm Cm Fm G  Ab Bb Cm Cm  Fm Ab G G",
      "G5 - Bb5 C6 - Bb5 G5 -   C5 - G4 - C5 G4 F4 G4   Ab4 - Bb4 F4 - Ab4 Bb4 -   Bb4 - C5 - F5 - - - "
      "G5 - Bb5 C6 - Bb5 G5 -   C5 - G4 - C5 G4 F4 G4   Ab4 - Bb4 C5 - D5 F5 -   G5 - - - . . B5 - "
      "C6 Bb5 - Ab5 C6 - Bb5 -   F5 - - G5 Bb5 - G5 -   Eb5 Bb4 - G4 C5 - Eb5 -   C5 - - - - - - - "
      "F4 - Ab4 Bb4 - C5 D5 -   Eb5 - Ab5 - Eb5 C5 Bb4 Ab4   G4 - D5 F5 - G5 B5 -   G5 - - - - - . .",
      "RRRRFFFFRRRROOOO",
      "x...x...x...x...",
      "........x.......",
      "o.o.x.o.o.o.x.o.",
      W_SQUARE, 0.125f, 1.8f, 0.15f, 0.006f, 0.35f, 0,
      W_SAW, 9.0f, 0.24f,
      W_TRI, 18.0f, 0.06f, 1,
      0.0f,
      0.58f },

    // ---- Mushroom Grove: Rebirth Cave 3, gentle and whimsical ----
    { 100, 16,
      "F Dm Bb C  F Dm Gm C  Bb C Am Dm  Bb Gm C C",
      "A5 - C6 A5 - - C6 -   F5 - - D5 - - C5 -   Bb4 - G4 Bb4 - - C5 -   C5 - - - . . Bb4 - "
      "A5 - C6 A5 - - C6 -   F5 - - D5 - - C5 -   G4 - Bb4 D5 - - E5 -   C5 - - - - - - - "
      "F5 - G5 - Bb5 - C6 -   G5 - - - C5 - Bb4 -   E4 - G4 - A4 - C5 -   D5 - F5 - A5 - - - "
      "F5 - D5 F5 - - D5 -   G5 - - Bb5 - - C6 -   G5 - D5 C5 - - Bb4 -   C5 - - - - - - -",
      "R...F...R...F...",
      "x.......x.......",
      "....o.......o...",
      "..o...o...o...o.",
      W_TRI, 0.5f, 1.8f, 0.30f, 0.004f, 0.0f, 0,
      W_TRI, 3.0f, 0.42f,
      W_SQUARE, 12.0f, 0.04f, 2,
      0.05f,
      0.42f },

    // ---- Mycelium: Rebirth Cave 3, creeping and curious ----
    { 96, 16,
      "Am Em F G  Am Em Dm E  F G C Am  Dm F E E",
      "C6 - - - A5 - E5 -   B4 - - A4 - - E4 -   F4 - - - C5 - A4 -   G4 - - - B4 - - - "
      "C6 - - - A5 - E5 -   B4 - - A4 - - E4 -   A4 - - - F4 - G4 -   E4 - - - - - - - "
      "F4 - A4 - - C5 D5 -   G5 - A5 - B5 - D6 -   C6 - A5 - - C6 A5 -   A5 - - - E5 - - - "
      "D5 - - - A4 - G4 -   F4 - - G4 - - A4 -   B4 - - - E4 - B4 -   E5 - - - - - - -",
      "R.R...F.R.R...O.",
      "x.....x...x.....",
      "....x.........o.",
      "o...o...o...o...",
      W_SQUARE, 0.5f, 1.4f, 0.14f, 0.005f, 0.6f, 0,
      W_TRI, 4.0f, 0.42f,
      W_SINE, 10.0f, 0.08f, 2,
      0.06f,
      0.48f },

    // ---- Lichen Lullaby: Rebirth Cave 3, soft and sleepy ----
    { 76, 16,
      "C Am F G  C Am Dm G  F G Em Am  F Dm G G",
      "G5 - A5 - C6 - G5 -   A5 - - - C6 - - -   A5 - G5 - C5 - D5 -   G5 - - - - - . . "
      "G5 - A5 - C6 - G5 -   A5 - - - C6 - - -   D6 - C6 - F5 - D5 -   G5 - - - D5 - - - "
      "F5 - - D5 - - - -   B4 - A4 - - D5 E5 -   B5 - - A5 - - - -   A5 - G5 - C5 - - - "
      "F4 - G4 - C5 - D5 -   A5 - - - D6 - - -   G5 - F5 - D5 - B4 -   G4 - - - B4 - - -",
      "R-------F-------",
      "x...............",
      "................",
      "........o.......",
      W_SINE, 0.5f, 2.5f, 0.26f, 0.006f, 0.0f, 0,
      W_TRI, 1.0f, 0.40f,
      W_TRI, 6.0f, 0.07f, 2,
      0.09f,
      0.35f },

    // ---- Starfall: Rebirth Cave 4, soaring ----
    { 124, 16,
      "A F#m D E  A F#m Bm E  D E C#m F#m  D Bm E E",
      "E5 - F#5 A5 - - B5 -   C#6 - - B5 - - A5 -   D5 - A4 F#4 - - A4 -   E4 - F#4 - G#4 - - - "
      "E5 - F#5 A5 - - B5 -   C#6 - - B5 - - A5 -   D6 - B5 G#5 - - E5 -   E5 - - - - - - - "
      "A5 - - B5 D6 - B5 -   G#5 - F#5 - B5 - G#5 -   E5 - - C#5 G#5 - B5 -   F#5 - - - - - - - "
      "A5 - B5 D6 - - B5 -   F#5 - - G#5 - - F#5 -   E5 - D5 C#5 - - D5 -   E5 - - - B4 - - -",
      "R.R.F.R.R.R.F.O.",
      "x.......x.x.....",
      "....x.......x...",
      "o.o.o.o.o.o.o.o.",
      W_SQUARE, 0.25f, 1.4f, 0.18f, 0.005f, 0.3f, 0,
      W_TRI, 5.0f, 0.42f,
      W_SINE, 12.0f, 0.08f, 1,
      0.06f,
      0.55f },

    // ---- Celestial Forge: Rebirth Cave 4, mighty and driving ----
    { 132, 16,
      "Em C D Em  Em C Am B  C D G Em  Am C B B",
      "E6 D6 A5 - G5 - A5 D6   C6 - - E6 C6 - A5 -   F#5 E5 D5 - A4 - B4 C5   E5 - D5 - B4 - - - "
      "E6 D6 A5 - G5 - A5 D6   C6 - - E6 C6 - A5 -   E6 D6 C6 - A5 - C6 D6   B5 - - - - - . . "
      "C6 - G5 - E5 - D5 -   A4 - B4 - D5 E5 F#5 A5   D6 - B5 - G5 - E5 -   E5 - - - - - . . "
      "A4 D5 E5 - A4 - D5 E5   C6 - - E6 C6 - A5 -   B5 D#6 B5 - D#6 - A5 F#5   B5 - - - . . A5 -",
      "RRORRROFRRORRFOR",
      "x...x...x...x...",
      "....x.......x...",
      "o.x.o.x.o.x.o.xo",
      W_SAW, 0.5f, 1.3f, 0.15f, 0.006f, 0.6f, -1,
      W_SQUARE, 9.0f, 0.30f,
      W_TRI, 18.0f, 0.06f, 1,
      0.06f,
      0.62f },

    // ---- Comet Trail: Rebirth Cave 4, fast and triumphant ----
    { 144, 16,
      "D A Bm G  D A G A  Bm G D A  G A D D",
      "F#5 - - B5 D6 - B5 -   A5 - F#5 - - G5 E5 -   B4 - - A4 F#4 - A4 -   G4 - E4 - G4 - - - "
      "F#5 - - B5 D6 - B5 -   A5 - F#5 - - G5 E5 -   B5 - - D6 B5 - A5 -   A5 - - - - - . . "
      "D6 A5 F#5 - D5 A4 F#4 -   G4 - A4 B4 - D5 E5 -   F#5 B5 D6 - A5 F#5 E5 -   A5 - G5 - A5 - - - "
      "D6 - - B5 G5 - E5 -   A5 - F#5 - - G5 E5 -   A5 - - F#5 D5 - E5 -   D5 - - - A5 - - -",
      "ROROFOFOROROFOFO",
      "x...x...x...x...",
      "....x.......x...",
      "xoxoxoxoxoxoxoxo",
      W_SQUARE, 0.25f, 1.5f, 0.15f, 0.004f, 0.3f, 0,
      W_TRI, 7.0f, 0.42f,
      W_SQUARE, 18.0f, 0.04f, 2,
      0.0f,
      0.52f },

    // ---- Astral Gate: Rebirth Cave 4, solemn and vast ----
    { 90, 16,
      "Gm Eb Bb F  Gm Eb Cm D  Eb F Gm Gm  Cm Eb D D",
      "Bb4 - - C5 G5 - Bb5 -   Eb5 - - C5 - - - -   Bb4 - - G4 D5 - F5 -   F5 - - - - - - - "
      "Bb4 - - C5 G5 - Bb5 -   Eb5 - - C5 - - - -   Eb5 - - F5 C5 - A4 -   D5 - - - - - - - "
      "Bb4 - - - G4 - F4 -   A4 - C5 - F5 - G5 -   Bb5 - - - D6 - C6 -   G5 - - - . . Bb5 - "
      "C6 - - Bb5 G5 - F5 -   Eb5 - - C5 - - - -   A4 - - Gb4 A4 - C5 -   D5 - - - - - - -",
      "R-------R---F---",
      "x.......x.......",
      "................",
      "....o.......o...",
      W_TRI, 0.5f, 1.6f, 0.30f, 0.007f, 0.0f, 0,
      W_TRI, 1.2f, 0.42f,
      W_SINE, 8.0f, 0.08f, 1,
      0.10f,
      0.42f },

    // ---- Nebula: Rebirth Cave 4, dreamy and wide ----
    { 84, 16,
      "Eb Cm Ab Bb  Eb Cm Fm Bb  Ab Bb Gm Cm  Ab Fm Bb Bb",
      "Bb5 - - - Bb5 - C6 -   G5 - - - - - F5 -   Eb5 - - - C5 - Bb4 -   Bb4 - - - - - - - "
      "Bb5 - - - Bb5 - C6 -   G5 - - - - - F5 -   C5 - - - F5 - Ab5 -   Bb5 - - - D6 - - - "
      "C6 - - - - - - -   Bb5 - - G5 F5 - D5 -   G4 - - - - - - -   C5 - Eb5 - G5 - - - "
      "C6 - - - Ab5 - F5 -   C5 - - - - - D5 -   F5 - - - D5 - C5 -   Bb4 - - - . . D5 -",
      "R-------F-------",
      "x.........x.....",
      "................",
      "..o...o...o...o.",
      W_SINE, 0.5f, 2.6f, 0.26f, 0.006f, 0.0f, 0,
      W_TRI, 1.0f, 0.40f,
      W_SINE, 6.0f, 0.09f, 1,
      0.10f,
      0.30f },

    // ---- Final Floor: Rebirth Cave 4, epic finale ----
    { 152, 16,
      "Bm G A Bm  Bm G Em F#  G A D Bm  Em G F# F#",
      "F#5 - - A5 B5 - D6 -   B5 - A5 G5 - D5 E5 -   A4 - - B4 C#5 - F#5 -   B5 - - - - - - - "
      "F#5 - - A5 B5 - D6 -   B5 - A5 G5 - D5 E5 -   G5 - - D5 B4 - C#5 -   F#5 - - - - - - - "
      "G5 - B5 - D6 - B5 -   E5 - F#5 - - A5 B5 -   D6 - A5 - F#5 - E5 -   B4 - - - . . D5 - "
      "B4 - - D5 G5 - A5 -   B5 - A5 G5 - D5 E5 -   F#5 - - A#5 C#6 - E6 -   F#5 - - - - - . .",
      "RRORRROFRRORRFOR",
      "x...x...x...x.x.",
      "....x.......x...",
      "x.x.x.x.x.x.x.xx",
      W_SQUARE, 0.5f, 1.4f, 0.17f, 0.006f, 0.55f, -1,
      W_SQUARE, 10.0f, 0.28f,
      W_SAW, 22.0f, 0.04f, 1,
      0.05f,
      0.62f },

    // ---- Into the Haven: title screen. Grand and hopeful, opens with the
    //      Haven hook (C E G C), builds to a high finish ----
    { 104, 16,
      "C Em F G  Am Em F G  F G Em Am  F G C C",
      "C5 - E5 - G5 - C6 -    B5 - - - G5 - E5 -    A5 - - G5 F5 - A5 -    G5 - - - - - . . "
      "C6 - - B5 A5 - E5 -    G5 - - F5 E5 - B4 -   C5 - F5 - A5 - C6 -    B5 - - - D6 - . . "
      "C6 - A5 - F5 - A5 -    B5 - G5 - D5 - G5 -   E6 - D6 - B5 - G5 -    A5 - - - E5 - . . "
      "F5 - A5 - C6 - F6 -    E6 - D6 - B5 - D6 -   C6 - - - G5 - E5 -     C6 - - - - - . . ",
      "R..RF.R.R..RF.O.",
      "x.....x.x.......",
      "....x.......x...",
      "o.x.o.x.o.x.o.x.",
      W_SQUARE, 0.25f, 1.3f, 0.19f, 0.005f, 0.35f, 0,
      W_TRI,    4.0f, 0.42f,
      W_SINE,   9.0f, 0.08f, 2,
      0.07f,
      0.50f },
};

// Which songs play in each area. Songs in a list take turns.
#define MAX_PLAYLIST 6
static const int PLAYLIST[NUM_MUSIC][MAX_PLAYLIST] = {
    { SONG_HAVEN, SONG_LANTERN, SONG_DEEP, SONG_CRYSTAL, SONG_MARCH, SONG_SUNNY },                         // MUS_HAVEN
    { SONG_ROOM, -1, -1, -1, -1, -1 },                                                                   // MUS_ROOM
    { SONG_CAVE1, SONG_C1_EMBER, SONG_C1_PULSE, SONG_C1_BLOOD, SONG_C1_WHISPER, SONG_C1_SHADOW },        // MUS_CAVE1
    { SONG_C2_ECHOES, SONG_C2_GLACIER, SONG_C2_AURORA, SONG_C2_SNOW, SONG_C2_PERMA, SONG_C2_CHIMES },    // MUS_CAVE2
    { SONG_C3_SPORE, SONG_C3_GLOWCAP, SONG_C3_TOXIC, SONG_C3_GROVE, SONG_C3_MYCEL, SONG_C3_LICHEN },     // MUS_CAVE3
    { SONG_C4_STARFALL, SONG_C4_FORGE, SONG_C4_COMET, SONG_C4_GATE, SONG_C4_NEBULA, SONG_C4_FINAL },     // MUS_CAVE4
    { SONG_TITLE, -1, -1, -1, -1, -1 },                                                                  // MUS_TITLE
};
#define ROTATE_SECONDS 100   // a song keeps playing at least this long, then moves on at the end of a loop

#define MAX_TOKENS 256
typedef struct {
    int melody[MAX_TOKENS];   // midi note, 0 = rest, -1 = hold
    int root[64];             // chord root (midi, octave 2)
    int minor[64];
} ParsedSong;
static ParsedSong parsed[NUM_SONGS];

static int parseNote(const char** p, int defOct, bool wantOct) {
    static const int semis[7] = { 9, 11, 0, 2, 4, 5, 7 };   // A B C D E F G
    const char* s = *p;
    int n = semis[*s - 'A'];
    s++;
    if (*s == '#') { n++; s++; }
    else if (*s == 'b') { n--; s++; }
    int oct = defOct;
    if (wantOct && *s >= '0' && *s <= '9') { oct = *s - '0'; s++; }
    *p = s;
    return 12 * (oct + 1) + n;
}

static void parseSong(int id) {
    const Song* sg = &SONGS[id];
    ParsedSong* ps = &parsed[id];
    memset(ps, 0, sizeof(*ps));

    const char* p = sg->melody;
    for (int i = 0; i < sg->bars * 8 && i < MAX_TOKENS; ) {
        while (*p == ' ') p++;
        if (!*p) break;
        if (*p == '-')      { ps->melody[i++] = -1; p++; }
        else if (*p == '.') { ps->melody[i++] = 0;  p++; }
        else if (*p >= 'A' && *p <= 'G') ps->melody[i++] = parseNote(&p, 5, true);
        else p++;
    }

    p = sg->chords;
    for (int b = 0; b < sg->bars && b < 64; ) {
        while (*p == ' ') p++;
        if (!*p) break;
        ps->root[b] = parseNote(&p, 2, false);
        ps->minor[b] = (*p == 'm');
        if (*p == 'm') p++;
        b++;
    }
}

typedef struct {
    float ph, freq, env, decayMul, atk, vol, lp, t;
    bool  on, attacking;
} Voice;

static struct {
    int   cur, target;     // song now playing / song we're fading to (-1 = silence)
    int   area;            // area asked for by music_set
    int   listPos[NUM_MUSIC];
    bool  rotate;          // false = stay on one song (music_play_song)
    int   playedSamples;   // how long the current song has been playing
    bool  loopEnded;       // set when the song reaches its last bar
    float gain;            // fade in/out
    int   step;            // 16th-note step in the song
    int   stepSamples, stepPos;
    int   arpIdx;
    Voice lead, bass, arp, pad[3];
    float kickT, kickV, snareT, snareV, hatT, hatV;   // seconds since hit (-1 = idle), volume
    float kickPh, snLp, hatLp;
} M;

void music_init(void) {
    for (int i = 0; i < NUM_SONGS; i++) parseSong(i);
    memset(&M, 0, sizeof(M));
    M.cur = M.target = -1;
    M.area = MUS_NONE;
    M.rotate = true;
}

static int playlistLen(int area) {
    int n = 0;
    while (n < MAX_PLAYLIST && PLAYLIST[area][n] >= 0) n++;
    return n;
}

void music_set(int area) {
    if (area == M.area) return;
    M.area = area;
    M.rotate = true;
    // Coming back to an area picks up the next song in its list
    M.target = area < 0 ? -1 : PLAYLIST[area][M.listPos[area] % playlistLen(area)];
}

void music_play_song(int song) {
    M.area = MUS_NONE;
    M.rotate = false;
    M.target = song;
}

// Called at the end of each loop: after a while, fade over to the next song in the list
static void maybeRotate(void) {
    if (!M.rotate || M.area < 0 || M.target != M.cur) return;
    if (M.playedSamples < ROTATE_SECONDS * SND_RATE) return;
    int n = playlistLen(M.area);
    if (n < 2) return;
    M.listPos[M.area] = (M.listPos[M.area] + 1) % n;
    M.target = PLAYLIST[M.area][M.listPos[M.area]];
}

static void startSong(int id) {
    memset(&M.lead, 0, sizeof(M.lead));
    memset(&M.bass, 0, sizeof(M.bass));
    memset(&M.arp,  0, sizeof(M.arp));
    memset(M.pad,   0, sizeof(M.pad));
    M.cur = id;
    M.step = 0;
    M.stepPos = 0;
    M.arpIdx = 0;
    M.kickT = M.snareT = M.hatT = -1.0f;
    M.playedSamples = 0;
    M.loopEnded = false;
    if (id >= 0) M.stepSamples = (int)(SR * 60.0f / SONGS[id].bpm / 4.0f);
}

static void trigger(Voice* v, float freq, float vol, float decayPerSec, float attackSec) {
    v->freq = freq;
    v->vol = vol;
    v->decayMul = expf(-decayPerSec / SR);
    v->atk = attackSec > 0.0f ? 1.0f / (attackSec * SR) : 1.0f;
    if (!v->on) v->env = 0.0f;
    v->on = true;
    v->attacking = true;
    v->t = 0.0f;
}

static void chordTones(int id, int bar, int out[4]) {
    int r = parsed[id].root[bar];
    out[0] = r;
    out[1] = r + (parsed[id].minor[bar] ? 3 : 4);
    out[2] = r + 7;
    out[3] = r + 12;
}

static void doStep(void) {
    const Song* sg = &SONGS[M.cur];
    int total = sg->bars * 16;
    int s = M.step % total;
    int bar = s / 16, inBar = s % 16;
    int ct[4];
    chordTones(M.cur, bar, ct);

    // Melody (eighth notes)
    if ((inBar & 1) == 0) {
        int tok = parsed[M.cur].melody[s / 2];
        if (tok > 0) {
            M.lead.on = false;
            trigger(&M.lead, midiFreq(tok + 12 * sg->leadOct), sg->leadVol, sg->leadDecay, 0.006f);
        } else if (tok == 0) {
            M.lead.decayMul = expf(-30.0f / SR);    // quick release
        }
    }

    // Bass
    char b = sg->bass[inBar];
    if (b == 'R' || b == 'F' || b == 'O') {
        int note = ct[0] + (b == 'F' ? 7 : b == 'O' ? 12 : 0);
        M.bass.on = false;
        trigger(&M.bass, midiFreq(note), sg->bassVol, sg->bassDecay, 0.003f);
    } else if (b == '.') {
        M.bass.decayMul = expf(-40.0f / SR);
    }

    // Arpeggio through the chord, an octave or two above the bass
    if (sg->arpEvery > 0 && inBar % sg->arpEvery == 0) {
        static const int order[8] = { 0, 1, 2, 3, 2, 1, 2, 3 };
        int note = ct[order[M.arpIdx++ & 7]] + 36;
        M.arp.on = false;
        trigger(&M.arp, midiFreq(note), sg->arpVol, sg->arpDecay, 0.002f);
    }

    // Pad: glides to the new chord at the start of each bar
    if (sg->padVol > 0.0f && inBar == 0) {
        for (int k = 0; k < 3; k++) {
            float f = midiFreq(ct[k] + 24);
            if (!M.pad[k].on) trigger(&M.pad[k], f, sg->padVol, 0.0f, 0.8f);
            else M.pad[k].freq = f;
        }
    }

    // Drums
    char c;
    if ((c = sg->kick[inBar])  != '.') { M.kickT = 0.0f;  M.kickV  = c == 'x' ? 1.0f : 0.5f; M.kickPh = 0.0f; }
    if ((c = sg->snare[inBar]) != '.') { M.snareT = 0.0f; M.snareV = c == 'x' ? 1.0f : 0.45f; }
    if ((c = sg->hat[inBar])   != '.') { M.hatT = 0.0f;   M.hatV   = c == 'x' ? 1.0f : 0.55f; }

    M.step = (s + 1) % total;
    if (M.step == 0) M.loopEnded = true;
}

static float runVoice(Voice* v, int w, float duty, float vib, float soft) {
    if (!v->on) return 0.0f;
    if (v->attacking) {
        v->env += v->atk;
        if (v->env >= 1.0f) { v->env = 1.0f; v->attacking = false; }
    } else {
        v->env *= v->decayMul;
    }
    v->t += 1.0f / SR;
    float f = v->freq;
    if (vib > 0.0f && v->t > 0.18f) f *= 1.0f + vib * sinf(TWO_PI * 5.5f * v->t);
    v->ph += f / SR;
    if (v->ph >= 1.0f) v->ph -= 1.0f;
    float x = wave(w, v->ph, duty);
    if (soft > 0.0f) { v->lp += (x - v->lp) * (1.0f - soft); x = v->lp; }
    if (v->env < 0.0005f && v->t > 0.05f) v->on = false;
    return x * v->env * v->vol;
}

static float musicSample(void) {
    if (M.cur < 0) return 0.0f;
    const Song* sg = &SONGS[M.cur];
    if (M.stepPos == 0) {
        if (M.loopEnded) { M.loopEnded = false; maybeRotate(); }
        doStep();
    }
    if (++M.stepPos >= M.stepSamples) M.stepPos = 0;
    M.playedSamples++;

    float s = 0.0f;
    s += runVoice(&M.lead, sg->leadWave, sg->leadDuty, sg->leadVibrato, sg->leadSoft);
    s += runVoice(&M.bass, sg->bassWave, 0.5f, 0.0f, sg->bassWave == W_SQUARE ? 0.75f : 0.0f);
    s += runVoice(&M.arp,  sg->arpWave, 0.125f, 0.0f, sg->arpWave == W_SAW ? 0.6f : 0.0f);
    for (int k = 0; k < 3; k++) {
        // pad: two slightly detuned triangles per note for a soft chorus
        Voice* v = &M.pad[k];
        if (!v->on) continue;
        float a = runVoice(v, W_TRI, 0.5f, 0.0f, 0.0f);
        float ph2 = fmodf(v->ph * 1.004f + 0.37f, 1.0f);
        s += a * 0.6f + wave(W_TRI, ph2, 0) * v->env * v->vol * 0.4f;
    }

    // Drums
    float dv = sg->drumVol;
    if (M.kickT >= 0.0f) {
        float t = M.kickT;
        float f = 48.0f + 110.0f * expf(-t * 35.0f);
        M.kickPh += f / SR;
        s += sinf(TWO_PI * M.kickPh) * expf(-t * 9.0f) * M.kickV * dv;
        M.kickT += 1.0f / SR;
        if (M.kickT > 0.5f) M.kickT = -1.0f;
    }
    if (M.snareT >= 0.0f) {
        float t = M.snareT, nz = noise();
        M.snLp += (nz - M.snLp) * 0.5f;
        s += (M.snLp * expf(-t * 20.0f) * 0.55f + sinf(TWO_PI * 190.0f * t) * expf(-t * 28.0f) * 0.35f) * M.snareV * dv;
        M.snareT += 1.0f / SR;
        if (M.snareT > 0.3f) M.snareT = -1.0f;
    }
    if (M.hatT >= 0.0f) {
        float t = M.hatT, nz = noise();
        M.hatLp += (nz - M.hatLp) * 0.6f;
        s += (nz - M.hatLp) * expf(-t * 75.0f) * 0.32f * M.hatV * dv;
        M.hatT += 1.0f / SR;
        if (M.hatT > 0.1f) M.hatT = -1.0f;
    }
    return s;
}

void music_render(int16_t* out, int n) {
    for (int i = 0; i < n; i++) {
        // Fade out the old song before switching; fade in the new one
        if (M.cur != M.target) {
            M.gain -= 1.0f / (0.6f * SR);
            if (M.gain <= 0.0f || M.cur < 0) { M.gain = 0.0f; startSong(M.target); }
        } else if (M.cur >= 0 && M.gain < 1.0f) {
            M.gain += 1.0f / (0.5f * SR);
            if (M.gain > 1.0f) M.gain = 1.0f;
        }
        out[i] = toS16(musicSample() * M.gain * 0.7f);
    }
}
