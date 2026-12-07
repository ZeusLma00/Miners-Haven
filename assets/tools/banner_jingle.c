// Miner's Haven - HOME Menu banner tune (plays when the CIA is highlighted).
// Synthesized the same way as source/sound.c: soft (low-passed) square lead,
// triangle bass and arp, sine bells. No noise bursts, no harsh raw squares.
// The melody is the opening hook of the town theme (SONG_HAVEN).
//
// Build + run on a PC:   gcc -O2 -o banner_jingle banner_jingle.c -lm
//                        ./banner_jingle banner_jingle.wav
// Output: 2.8 s, 44100 Hz, 16-bit STEREO PCM. Stereo 16-bit is what other
// working 3DS banners use; bannertool copies the WAV's format straight into
// the banner's CWAV, and the HOME Menu banner limit is 3 seconds.
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

#define RATE    44100
#define SECONDS 2.8f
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

    const float e = 0.20f;                 // one eighth note (150 bpm)
    // Town theme hook: E5 G5 C6 G5 E5 G5 | C6 ...
    const int hook[] = { 76, 79, 84, 79, 76, 79 };
    for (int i = 0; i < 6; i++)
        note(0.05f + i * e, e * 1.6f, hook[i], W_SQUARE, 0.25f, 0.30f, 3.0f, 0.55f, 0, 0);
    float land = 0.05f + 6 * e;            // 1.25 s: land on C6 and hold
    note(land, 1.45f, 84, W_SQUARE, 0.25f, 0.30f, 1.2f, 0.55f, 0.005f, 0);
    note(land, 1.45f, 76, W_TRI, 0, 0.16f, 1.2f, 0, 0, -0.3f);     // E5 under it
    note(land, 1.45f, 79, W_TRI, 0, 0.14f, 1.2f, 0, 0, 0.3f);      // G5 under it

    // Bass (triangle, like the songs): C on the beats, then a G pickup, then low C
    const int bass[] = { 48, 48, 55, 43 };
    for (int i = 0; i < 4; i++)
        note(0.05f + i * 2 * e, e * 1.8f, bass[i], W_TRI, 0, 0.42f, 4.0f, 0, 0, 0);
    note(land, 1.5f, 36, W_TRI, 0, 0.48f, 1.4f, 0, 0, 0);

    // Two pickaxe tings on the downbeats, and a gem-sparkle arp on the landing
    ting(0.05f, 96, 0.10f, -0.4f);
    ting(0.05f + 4 * e, 96, 0.08f, 0.4f);
    const int arp[] = { 84, 88, 91, 96, 100, 103 };
    for (int i = 0; i < 6; i++)
        note(land + 0.04f + i * 0.07f, 0.5f, arp[i], W_TRI, 0, 0.07f, 6.0f, 0, 0, (i & 1) ? 0.6f : -0.6f);
    ting(land + 0.48f, 108, 0.05f, 0.0f);

    // fade-out over the last 0.4 s, then normalize with headroom
    float peak = 0;
    for (int i = 0; i < total; i++) {
        float t = (float)i / RATE, g = 1;
        if (t > SECONDS - 0.4f) g = (SECONDS - t) / 0.4f;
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
    printf("wrote %s (%.1f s, %d Hz, 16-bit stereo)\n", out, SECONDS, RATE);
    return 0;
}
