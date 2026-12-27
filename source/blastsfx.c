// The rebirth blast's sound. See blastsfx.h.
#include "blastsfx.h"
#include "sound.h"
#include <math.h>
#include <stdbool.h>
#include <stdlib.h>
#include <string.h>

#define SR ((float)SND_RATE)
#define PI2 6.2831853f

static uint32_t seed;
static float rnd(void) {                                        // -1..1
    seed = seed * 1664525u + 1013904223u;
    return (float)(int32_t)seed / 2147483648.0f;
}
static float rnd01(void) { return rnd() * 0.5f + 0.5f; }

// A filter whose cutoff can slide without clicking (state variable, trapezoidal)
typedef struct { float s1, s2, a1, a2, a3; } Filter;
static void tune(Filter* f, float hz, float q) {
    float g = tanf(3.14159265f * hz / SR);
    f->a1 = 1 / (1 + g * (g + 1 / q)); f->a2 = g * f->a1; f->a3 = g * f->a2;
}
static float run(Filter* f, float in, float* band) {            // returns the lows; *band = the band around hz
    float v3 = in - f->s2, v1 = f->a1 * f->s1 + f->a2 * v3, v2 = f->s2 + f->a2 * f->s1 + f->a3 * v3;
    f->s1 = 2 * v1 - f->s1; f->s2 = 2 * v2 - f->s2;
    if (band) *band = v1;
    return v2;
}
static float fall(float seconds) { return expf(-1 / (seconds * SR)); }   // per sample: down to 37% in that time
static float drive(float x) { return x / (1 + fabsf(x)); }               // soft clip that keeps adding overtones

// Torn noise: it holds each value for a while (hz = how often it changes). Slower = coarser, more like
// breaking rock than hiss.
typedef struct { float at, val; } Torn;
static float torn(Torn* n, float hz) {
    n->at += hz / SR;
    if (n->at >= 1) { n->at -= (int)n->at; n->val = rnd(); }
    return n->val;
}

// ---- the stone hall ------------------------------------------------
// Four delay lines feeding each other, darker with every trip, then two that smear the echoes together
#define LINES 4
static const short LINE[LINES] = { 1327, 1619, 1931, 2251 }, SMEAR[2] = { 241, 577 };
typedef struct { float *line[LINES], *smear[2], damp[LINES], *mem; int at[LINES], sat[2]; } Hall;
static bool hallOpen(Hall* h) {
    int n = 0;
    memset(h, 0, sizeof *h);
    for (int i = 0; i < LINES; i++) n += LINE[i];
    for (int i = 0; i < 2; i++) n += SMEAR[i];
    float* p = h->mem = (float*)calloc((size_t)n, sizeof(float));
    if (!p) return false;
    for (int i = 0; i < LINES; i++) { h->line[i] = p; p += LINE[i]; }
    for (int i = 0; i < 2; i++) { h->smear[i] = p; p += SMEAR[i]; }
    return true;
}
static float hall(Hall* h, float in) {
    float o[LINES], sum = 0;
    for (int i = 0; i < LINES; i++) {
        h->damp[i] += (h->line[i][h->at[i]] - h->damp[i]) * 0.55f;
        o[i] = h->damp[i]; sum += o[i];
    }
    for (int i = 0; i < LINES; i++) {
        h->line[i][h->at[i]] = in + (o[i] - sum * 0.5f) * 0.86f;
        if (++h->at[i] >= LINE[i]) h->at[i] = 0;
    }
    float out = (o[0] - o[1] + o[2] - o[3]) * 0.5f;
    for (int i = 0; i < 2; i++) {
        float* b = &h->smear[i][h->sat[i]];
        float d = *b;
        *b = out + d * 0.6f; out = d - *b * 0.6f;
        if (++h->sat[i] >= SMEAR[i]) h->sat[i] = 0;
    }
    return out;
}

// ---- one bang: a thump you feel and the burst of torn air around it ----
typedef struct {
    float t0, vol, top, low, thump;                             // when, how loud, where the burst's cutoff starts and ends, the thump's start pitch
    float ph, eq, es, et, env2; int k0;
    Filter f1, f2; Torn n;
} Bang;

void blastRender(int16_t* out, int n) {
    seed = 0x5eed1234u;
    // the blast, then its shock coming back off both ends of the hall (main.c shakes the camera on the same frames)
    Bang bang[3] = { { .t0 = 0,            .vol = 1.00f, .top = 7600, .low = 300, .thump = 250 },
                     { .t0 = 25 / 60.0f,   .vol = 0.50f, .top = 2600, .low = 260, .thump = 170 },
                     { .t0 = 63 / 60.0f,   .vol = 0.30f, .top = 1500, .low = 220, .thump = 130 } };
    // stones coming down: each a dull knock with two tones of its own, bouncing once or twice
    enum { STONES = 34 };
    struct { int at; float a, w1, w2, p1, p2, e, d; } st[STONES];
    for (int k = 0; k < STONES; k++) {
        float u = rnd01(), big = rnd01();
        if (k % 3) { st[k] = st[k - 1]; st[k].at += (int)((0.16f - 0.05f * (k % 3) + 0.03f * u) * SR); st[k].a *= 0.5f; }   // the one before, bouncing
        else {
            float hz = 260 + 1100 * (1 - big) * (1 - big);
            st[k].at = (int)((0.45f + 2.1f * u * u) * SR); st[k].a = 0.16f + 0.20f * big;
            st[k].w1 = PI2 * hz / SR; st[k].w2 = PI2 * hz * (2.3f + 0.7f * rnd01()) / SR; st[k].d = fall(0.016f + 0.022f * big);
        }
        st[k].p1 = st[k].p2 = 0; st[k].e = 1;
    }
    Hall h;
    bool echo = hallOpen(&h);
    Filter roarF = { 0 }, crackF = { 0 }, sub = { 0 };
    tune(&crackF, 2300, 1.6f); tune(&sub, 48, 0.8f);
    float hiss = 0, tear = 0, tear2 = 0, roarE = 1, roarIn = 0, crackE = 1, spit = 0, snap = 0, peak = 0;
    float dSnap = fall(0.0035f), dRoar = fall(1.15f), dCrack = fall(1.3f), dSpit = fall(0.0018f), dQ = fall(0.15f), dS = fall(0.75f), dT = fall(0.16f), rIn = 1 - fall(0.16f);
    static const float SNAP[5] = { 0, 0.010f, 0.023f, 0.041f, 0.066f }, SNAPV[5] = { 1.2f, 0.7f, 0.95f, 0.6f, 0.45f };
    int sn = 0;
    for (int i = 0; i < n; i++) {
        float t = i / SR, nz = rnd(), dry = 0;
        // the air tearing: a few cracks on top of each other, too quick to count
        if (sn < 5 && t >= SNAP[sn]) snap = SNAPV[sn++];
        hiss += (nz - hiss) * 0.45f;
        dry += (nz - hiss) * snap; snap *= dSnap;
        // unsteady air: slow noise that makes everything below flutter and churn
        tear += (nz - tear) * 0.012f; tear2 += (tear - tear2) * 0.02f;
        float churn = 0.62f + fabsf(tear) * 6.0f, swell = 1 + tear2 * 14;
        for (int b = 0; b < 3; b++) {
            Bang* B = &bang[b];
            float u = t - B->t0;
            if (u < 0) continue;
            if (!B->k0) { B->k0 = 1; B->eq = B->es = B->et = 1; }
            if (!(i & 31)) {                                    // the burst starts bright and sinks into a rumble
                float hz = B->low + B->top * expf(-u * 13.0f) + B->low * 2.4f * expf(-u * 1.6f);
                tune(&B->f1, hz, 0.75f); tune(&B->f2, hz * 1.25f, 0.65f);
                B->env2 = 600 + 9000 * expf(-u * 9.0f) + 1500 * expf(-u * 1.2f);
            }
            float air = torn(&B->n, B->env2) * 0.8f + nz * 0.35f;
            float burst = run(&B->f2, run(&B->f1, air, NULL), NULL) * churn * (0.75f * B->eq + 0.62f * B->es) * (u < 0.003f ? u / 0.003f : 1);
            // the thump: falls from a knock the small speakers can play to a bass note, driven hard so its overtones carry it there
            float hz = 47 + B->thump * expf(-u * 17.0f);
            B->ph += hz / SR; if (B->ph >= 1) B->ph -= 1;
            float thump = drive(sinf(PI2 * B->ph) * 5.0f * B->et) * 0.80f;
            B->eq *= dQ; B->es *= dS; B->et *= dT;
            dry += (drive(burst * 4.2f) * 1.25f + thump) * B->vol;
        }
        // the fire: a churning roar that swells right after, with things spitting and snapping in it
        float band;
        if (!(i & 63)) tune(&roarF, 330 + 260 * roarE + 90 * swell, 0.9f);
        run(&roarF, nz, &band);
        roarIn += (1 - roarIn) * rIn; roarE *= dRoar;
        dry += band * 1.15f * roarIn * roarE * swell;
        crackE *= dCrack;
        if (rnd01() < 70 / SR * (0.25f + crackE)) { float a = rnd01(); spit = a * a * 2.6f; }
        run(&crackF, nz * spit, &band); spit *= dSpit;
        dry += band * roarIn * (0.35f + 0.65f * crackE);
        // the stones
        for (int k = 0; k < STONES; k++) {
            if (i < st[k].at || st[k].e < 0.004f) continue;
            st[k].p1 += st[k].w1; st[k].p2 += st[k].w2;
            dry += (sinf(st[k].p1) * 0.7f + sinf(st[k].p2) * 0.45f + hiss * 1.3f) * st[k].e * st[k].a;
            st[k].e *= st[k].d;
        }
        float wet = echo ? hall(&h, dry * 0.30f) : 0;
        float s = dry * 0.80f + wet * 0.85f;
        s -= run(&sub, s, NULL);                                // no deep bass: the speakers can't play it, it would only push the rest down
        s = tanhf(s * 1.25f);
        float end = (n - i) / (0.7f * SR);
        if (end < 1) s *= end * end;
        out[i] = (int16_t)(s * 31000);
        if (fabsf(s) > peak) peak = fabsf(s);
    }
    if (echo) free(h.mem);
}
