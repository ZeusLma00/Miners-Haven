// Miner's Haven - HOME Menu banner tune (plays when the CIA is highlighted).
// Three pickaxe strikes climb C-E-G, the rock breaks, and the title song's hook
// rings out over the Mine Cart's bell and a tumble of gems. Synthesized the same
// way as source/sound.c: soft square lead, triangle bass, marimba, sine bells.
// No noise bursts, no harsh raw squares.
//
// Build + run on a PC:   gcc -O2 -o banner_jingle banner_jingle.c -lm
//                        ./banner_jingle banner_jingle.wav
// Output: 2.85 s, 44100 Hz, 16-bit STEREO PCM. Stereo 16-bit is what other
// working 3DS banners use; bannertool copies the WAV's format straight into
// the banner's CWAV, and the HOME Menu banner limit is 3 seconds.
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#define RATE    44100
#define SECONDS 2.85f
#define TWO_PI  6.2831853f

static float midiFreq(int n) { return 440.0f * powf(2.0f, (n - 69) / 12.0f); }

enum { W_SQUARE, W_TRI, W_SINE };
static float wave(int w, float ph, float duty) {
    switch (w) {
    case W_SQUARE: return ph < duty ? 1.0f : -1.0f;
    case W_TRI:    return ph < 0.5f ? 4.0f * ph - 1.0f : 3.0f - 4.0f * ph;
    default:       return sinf(TWO_PI * ph);
    }
}

// Band-limited pulse (sum of harmonics up to ~7 kHz): the same 25% square
// timbre as the game's lead, but without the aliasing fizz of a raw square.
static float pulseBL(float ph, float duty, float f) {
    int kmax = (int)(7000.0f / f);
    float s = 0;
    for (int k = 1; k <= kmax; k++)
        s += (2.0f / (k * 3.14159265f)) * sinf(3.14159265f * k * duty) * cosf(TWO_PI * k * (ph - duty * 0.5f));
    return s * 1.6f;
}

static float *L, *R;
static int total;

// One voice. soft (0..1) low-passes it like the game's leadSoft;
// pan -1 left .. +1 right; decay is how fast it fades (per second).
static void note(float t0, float dur, int midi, int w, float duty, float vol,
                 float decay, float soft, float vibrato, float pan) {
    int s0 = (int)(t0 * RATE), n = (int)(dur * RATE);
    float f = midiFreq(midi), ph = 0, lp = 0;
    float k = 1.0f - soft * 0.9f;                    // filter coefficient
    float gl = sqrtf(0.5f * (1.0f - pan)), gr = sqrtf(0.5f * (1.0f + pan));
    for (int i = 0; i < n && s0 + i < total; i++) {
        float t = (float)i / RATE;
        float env = (t < 0.008f ? t / 0.008f : 1.0f) * expf(-decay * t);
        float rel = (float)(n - i) / (0.04f * RATE);
        if (rel < 1) env *= rel;
        float fm = f * (1.0f + vibrato * sinf(TWO_PI * 5.0f * t) * (t > 0.15f));
        ph += fm / RATE; ph -= (int)ph;
        float s = w == W_SQUARE ? pulseBL(ph, duty, fm) : wave(w, ph, duty);
        lp += (s - lp) * k;
        float v = lp * env * vol;
        L[s0 + i] += v * gl;
        R[s0 + i] += v * gr;
    }
}

// Pickaxe "ting": a clean bell (sine + soft upper partials), no noise.
static void ting(float t0, int midi, float vol, float pan) {
    note(t0, 0.9f, midi, W_SINE, 0, vol, 5.0f, 0, 0, pan);
    note(t0, 0.5f, midi + 19, W_SINE, 0, vol * 0.25f, 9.0f, 0, 0, pan);   // 12th above
    note(t0, 0.3f, midi + 28, W_SINE, 0, vol * 0.10f, 14.0f, 0, 0, pan);
}

// A marimba bar: round tone, a quick high partial, no click.
static void marimba(float t0, int midi, float vol, float pan) {
    note(t0, 0.7f, midi, W_SINE, 0, vol, 6.0f, 0, 0, pan);
    note(t0, 0.12f, midi + 24, W_SINE, 0, vol * 0.22f, 26.0f, 0, 0, pan);
}

// The pickaxe on rock, made only of tones (chase: the old noise clinks sounded broken on the
// HOME Menu): a thud that drops in pitch and the game's own steel ring, kept short and soft.
static void strike(float t0, float vol, float pan) {
    static const float RING[3] = { 1240.0f, 3422.0f, 5084.0f }, RV[3] = { 0.20f, 0.09f, 0.04f };   // sound.c renderIntroStrike
    float gl = sqrtf(0.5f * (1.0f - pan)), gr = sqrtf(0.5f * (1.0f + pan)), ph = 0;
    int s0 = (int)(t0 * RATE);
    for (int i = 0; i < (int)(0.45f * RATE) && s0 + i < total; i++) {
        float t = (float)i / RATE, a = t < 0.002f ? t / 0.002f : 1.0f;
        ph += (98.0f + 170.0f * expf(-t * 32.0f)) / RATE;           // (the 3DS speakers lose anything much lower)
        float v = (sinf(TWO_PI * ph) + 0.45f * sinf(2 * TWO_PI * ph)) * expf(-t * 13.0f) * 0.55f;
        for (int k = 0; k < 3; k++) v += sinf(TWO_PI * RING[k] * t) * expf(-t * (15.0f + 7.0f * k)) * RV[k];
        L[s0 + i] += v * a * vol * gl * 1.2f;
        R[s0 + i] += v * a * vol * gr * 1.2f;
    }
}

// The block breaking: a deep round boom with a few pebbles (low wooden knocks) after it.
static void boom(float t0, float vol) {
    int s0 = (int)(t0 * RATE);
    float ph = 0;
    for (int i = 0; i < (int)(0.8f * RATE) && s0 + i < total; i++) {
        float t = (float)i / RATE, a = t < 0.003f ? t / 0.003f : 1.0f;
        ph += (62.0f + 130.0f * expf(-t * 14.0f)) / RATE;
        float v = (sinf(TWO_PI * ph) + 0.5f * sinf(2 * TWO_PI * ph) + 0.2f * sinf(3 * TWO_PI * ph)) * expf(-t * 5.5f) * vol * a * 0.8f;
        L[s0 + i] += v * 0.75f; R[s0 + i] += v * 0.75f;
    }
    static const int PEB[6] = { 62, 57, 65, 55, 60, 53 };
    for (int k = 0; k < 6; k++) note(t0 + 0.05f + k * 0.055f, 0.07f, PEB[k], W_SINE, 0, 0.16f - 0.018f * k, 45.0f, 0, 0, (k & 1) ? 0.6f : -0.6f);
}

static void put16(FILE* f, uint16_t v) { fputc(v & 255, f); fputc(v >> 8, f); }
static void put32(FILE* f, uint32_t v) { put16(f, v & 0xFFFF); put16(f, v >> 16); }
static int16_t s16(float s) {
    if (s > 1) s = 1;
    if (s < -1) s = -1;
    return (int16_t)(s * 30000.0f);
}

int main(int argc, char** argv) {
    const char* out = argc > 1 ? argv[1] : "banner_jingle.wav";
    total = (int)(SECONDS * RATE);
    L = calloc(total, sizeof(float));
    R = calloc(total, sizeof(float));

    // Three pickaxe strikes in time, climbing: C, E, G ...
    const float beat = 0.36f, t1 = 0.06f, hit = t1 + 3 * beat;       // ... and the rock breaks at 1.14 s
    const int up[3] = { 72, 76, 79 };
    for (int i = 0; i < 3; i++) {
        float t = t1 + i * beat, v = 0.85f + 0.08f * i;
        strike(t, v, -0.35f + 0.2f * i);
        marimba(t, up[i], 0.42f, 0.1f);
        marimba(t, up[i] - 12, 0.26f, -0.1f);
        marimba(t + beat * 0.5f, up[i] + (i == 2 ? 4 : 0), 0.24f, 0.35f);   // the little answer between strikes
        note(t, beat * 0.9f, i == 2 ? 43 : 48, W_TRI, 0, 0.36f, 5.0f, 0, 0, 0);
    }
    // It breaks open: a round boom, then the Haven hook (G C E G C) as a bright fanfare
    boom(hit, 0.75f);
    const int   hook[5] = { 79, 84, 88, 91, 96 };
    const float at[5]   = { 0.0f, 0.12f, 0.24f, 0.36f, 0.54f };
    for (int i = 0; i < 5; i++) {
        float len = i == 4 ? 1.15f : 0.22f;
        note(hit + at[i], len, hook[i], W_SQUARE, 0.25f, 0.21f, i == 4 ? 1.6f : 4.0f, 0.5f, i == 4 ? 0.004f : 0, 0);
        marimba(hit + at[i], hook[i], 0.40f, (i & 1) ? 0.25f : -0.25f);
    }
    float land = hit + at[4];
    const int chord[4] = { 60, 67, 72, 76 };                          // C major, wide
    for (int i = 0; i < 4; i++) {
        note(hit, 0.54f, chord[i] + (i == 1 ? -2 : i == 2 ? -3 : i == 3 ? -7 : -7), W_TRI, 0, 0.10f, 2.0f, 0.3f, 0, -0.5f + 0.33f * i);
        note(land, 1.15f, chord[i], W_TRI, 0, 0.14f, 1.5f, 0.3f, 0, -0.5f + 0.33f * i);
    }
    note(hit, 0.5f, 41, W_TRI, 0, 0.36f, 2.5f, 0, 0, 0);
    note(land, 1.15f, 36, W_TRI, 0, 0.46f, 1.6f, 0, 0, 0);
    // The Mine Cart's bell, ding-ding, and gems tumbling into it
    ting(land + 0.02f, 91, 0.13f, 0.45f);
    ting(land + 0.18f, 91, 0.13f, 0.45f);
    const int gems[7] = { 103, 100, 96, 108, 103, 100, 112 };
    for (int i = 0; i < 7; i++) ting(land + 0.30f + i * 0.065f, gems[i], 0.045f, (i & 1) ? 0.6f : -0.6f);

    // fade-out over the last 0.4 s, then normalize with headroom
    float peak = 0;
    for (int i = 0; i < total; i++) {
        float t = (float)i / RATE, g = 1;
        if (t > SECONDS - 0.5f) g = (SECONDS - t) / 0.5f;
        L[i] *= g; R[i] *= g;
        if (fabsf(L[i]) > peak) peak = fabsf(L[i]);
        if (fabsf(R[i]) > peak) peak = fabsf(R[i]);
    }
    float gain = peak > 0 ? 0.70f / peak : 1;

    FILE* f = fopen(out, "wb");
    if (!f) { perror(out); return 1; }
    uint32_t dataBytes = (uint32_t)total * 4;
    fwrite("RIFF", 1, 4, f); put32(f, 36 + dataBytes);
    fwrite("WAVEfmt ", 1, 8, f); put32(f, 16);
    put16(f, 1);              // PCM
    put16(f, 2);              // stereo
    put32(f, RATE); put32(f, RATE * 4); put16(f, 4); put16(f, 16);
    fwrite("data", 1, 4, f); put32(f, dataBytes);
    for (int i = 0; i < total; i++) {
        put16(f, (uint16_t)s16(L[i] * gain));
        put16(f, (uint16_t)s16(R[i] * gain));
    }
    fclose(f);
    free(L); free(R);
    printf("wrote %s (%.2f s, %d Hz, 16-bit stereo)\n", out, SECONDS, RATE);
    return 0;
}
