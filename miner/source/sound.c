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
};

// Loudness of each effect (1.0 = full scale)
static const float SFX_PEAK[NUM_SFX] = {
    0.55f, 0.55f, 0.55f,   // mine hits: frequent, so a bit quieter
    0.70f,                 // break
    0.80f,                 // sell
    0.75f,                 // potion
    0.80f,                 // portal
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
    }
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

static const Song SONGS[NUM_MUSIC] = {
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
};

#define MAX_TOKENS 256
typedef struct {
    int melody[MAX_TOKENS];   // midi note, 0 = rest, -1 = hold
    int root[64];             // chord root (midi, octave 2)
    int minor[64];
} ParsedSong;
static ParsedSong parsed[NUM_MUSIC];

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
    int   cur, target;
    float gain;            // fade in/out
    int   step;            // 16th-note step in the song
    int   stepSamples, stepPos;
    int   arpIdx;
    Voice lead, bass, arp, pad[3];
    float kickT, kickV, snareT, snareV, hatT, hatV;   // seconds since hit (-1 = idle), volume
    float kickPh, snLp, hatLp;
} M;

void music_init(void) {
    for (int i = 0; i < NUM_MUSIC; i++) parseSong(i);
    memset(&M, 0, sizeof(M));
    M.cur = M.target = MUS_NONE;
}

void music_set(int track) { M.target = track; }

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
    if (M.stepPos == 0) doStep();
    if (++M.stepPos >= M.stepSamples) M.stepPos = 0;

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
