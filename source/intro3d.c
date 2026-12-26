// See intro3d.h.
#include "intro3d.h"
#include "actors3d.h"
#include "cart3d.h"
#include "c3parts.h"
#include "mesh3d.h"
#include "tex3d.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>

#define PI 3.14159265f
static float clampf(float v, float a, float b) { return v < a ? a : v > b ? b : v; }
static float lerpf(float a, float b, float t) { return a + (b - a) * t; }
static float span(int t, int a, int b) { return clampf((float)(t - a) / (float)(b - a), 0, 1); }
static float ease(float x) { x = clampf(x, 0, 1); return x * x * (3 - 2 * x); }
static float easeOut(float x) { x = 1 - clampf(x, 0, 1); return 1 - x * x * x; }
static float easeIn(float x) { x = clampf(x, 0, 1); return x * x * x; }
static unsigned hsh(unsigned n) { n ^= n >> 16; n *= 0x7feb352du; n ^= n >> 15; n *= 0x846ca68bu; n ^= n >> 16; return n; }
static float hf(unsigned n) { return (float)(hsh(n) % 10000) / 10000.0f; }

#define PROP_GAP 5.5f                                 // between the pit props on the way out
static Intro3dWho who;
static int   grid[C3_ROWS * C3_COLS], hp[C3_ROWS * C3_COLS], mhp[C3_ROWS * C3_COLS];
static float faceZ;                                   // the dig face
static float cartZ, shake;
#define HIT_X    4                                    // the block that breaks: column, height
#define HIT_Y    1
#define MINER_X  (-2.35f)
#define LAND_X   (-1.25f)
#define LAND_Z   12.7f
#define EXIT_Z   (-3.0f)                              // where the daylight stands in the entrance

// ===================================================================
//  The stage
// ===================================================================
// Which ores lie round the pocket, per world (ore numbers as in main.c); the pocket itself is the rich one
static const unsigned char ORE_ROCK[5]  = { 1, 1, 1, 1, 1 };
static const unsigned char ORE_SOME[5][3] = { { 2, 3, 4 }, { 13, 14, 15 }, { 22, 23, 24 }, { 29, 30, 31 }, { 35, 36, 37 } };
static const unsigned char ORE_RICH[5]  = { 8, 16, 25, 33, 40 };

void intro3dStart(const Intro3dWho* w, C3State* s) {
    who = *w;
    s->cave = w->world; s->floor = w->floor; s->minFloor = 1; s->maxFloor = w->maxFloor;
    s->grid = grid; s->hp = hp; s->maxHp = mhp; s->nextGrid = NULL;
    s->chestX = s->chestY = -1; s->targetCx = s->targetCy = s->partnerCx = s->partnerCy = -1;
    s->pets[0] = s->pets[1] = -1;
    s->hasCart = s->cartOn = true;
    s->hideYou = true;                                // this file draws the miner
    for (int i = 0; i < C3_ROWS * C3_COLS; i++) {
        unsigned h = hsh((unsigned)i * 7919u + 77u);
        grid[i] = h % 5 == 0 ? ORE_SOME[w->world][(h >> 6) % 3] : ORE_ROCK[w->world];
        hp[i] = mhp[i] = 100;
    }
    // the pocket of gold behind the one block
    for (int z = 0; z < 3; z++) for (int y = 0; y < 3; y++) for (int x = HIT_X - 1; x <= HIT_X + 1; x++) if (z > 0) grid[c3Row(y, z) * C3_COLS + x] = ORE_RICH[w->world];
    grid[c3Row(HIT_Y, 1) * C3_COLS + HIT_X] = 0;
    static const signed char VEIN[6][2] = { { 0, 0 }, { -1, 0 }, { 1, 0 }, { 0, 1 }, { -1, 1 }, { 1, -1 } };   // the vein round it
    for (int i = 0; i < 6; i++) grid[c3Row(HIT_Y + VEIN[i][1], 0) * C3_COLS + HIT_X + VEIN[i][0]] = ORE_RICH[w->world];
    faceZ = c3FloorFrontZ(s);
    memset(c3IntroGlow, 0, sizeof c3IntroGlow);
    c3IntroBack = 0; cart3dIntroLoad = 0; shake = 0;
    cart3dReset();
}

static void glowSet(int i, float x, float y, float z, float k, float r2) { float* g = c3IntroGlow[i]; g[0] = x; g[1] = y; g[2] = z; g[3] = k; g[4] = r2; }

static float rideZ(int t) {                           // the cart on its rails
    float a = faceZ + 1.0f;
    if (t < I3_RIDE) return a;
    if (t >= I3_OUT) {                                // out of the mouth and into the buffer stop
        float k = span(t, I3_OUT, I3_STOP);
        float z = lerpf(-4.5f, 3.3f, 1 - (1 - k) * (1 - k) * 0.35f - (1 - k) * 0.65f);
        if (t > I3_STOP) z -= 0.35f * sinf(clampf((t - I3_STOP) / 14.0f, 0, 1) * PI);   // it bumps back
        return z;
    }
    float T = (float)(I3_OUT - I3_RIDE), k = (t - I3_RIDE) / T, end = -4.6f;
    k = 0.35f * k + 0.65f * k * k;                    // faster and faster
    return lerpf(a + 5.0f, end, k);
}

void intro3dTick(C3State* s, int t) {
    int hit = HIT_X + c3Row(HIT_Y, 0) * C3_COLS;
    c3p.x = MINER_X; c3p.y = 0; c3p.yaw = 0; c3p.pitch = 0; c3p.ground = true; c3p.thirdPerson = true;
    c3p.riding = true;                                // (the cart goes where c3p is)
    cartZ = rideZ(t);
    c3p.z = t < I3_RIDE ? faceZ + 1.0f : cartZ;
    if (t == I3_HIT1) { hp[hit] = 62; shake = 0.10f; c3HitFx(s, HIT_X, c3Row(HIT_Y, 0), true); }
    if (t == I3_HIT2) { hp[hit] = 24; shake = 0.12f; c3HitFx(s, HIT_X, c3Row(HIT_Y, 0), true); }
    if (t == I3_HIT3) {
        shake = 0.30f;
        c3HitFx(s, HIT_X, c3Row(HIT_Y, 0), true);
        c3BreakFx(s, HIT_X, c3Row(HIT_Y, 0), grid[hit], 26);
        grid[hit] = 0;
    }
    if (t == I3_STOP) shake = 0.35f;
    if (t == I3_LAND) shake = 0.16f;
    if (t == I3_HAVEN) shake = 0.22f;
    if (t == I3_3D) shake = 0.16f;
    shake *= 0.86f;
    cart3dIntroLoad = t >= I3_RIDE ? 1.0f : 0.0f;
    s->cartFill = t < I3_RIDE ? 0.45f : 1.0f;
    static const unsigned char LOAD[3][3] = { { 246, 206, 70 }, { 224, 170, 44 }, { 255, 232, 130 } };
    memcpy(s->cartOre, LOAD, sizeof LOAD);
    // light through the cracks, then the burst
    float g = t < I3_HIT2 ? 0 : t < I3_HIT3 ? 0.25f + 0.08f * sinf(t * 0.5f) : t < I3_RIDE ? 0.75f + 0.75f * expf(-(t - I3_HIT3) / 9.0f) : 0;
    if (t >= I3_OUT && s->floor != 4) { s->floor = 4; for (int i = 0; i < C3_ROWS * C3_COLS; i++) { hp[i] = 100; if (!grid[i]) grid[i] = 1; } }   // seen from town: the tunnel ends in rock
    glowSet(0, -7 + HIT_X + 0.5f, HIT_Y + 0.5f, faceZ + (t < I3_HIT3 ? 0.35f : 0.1f), g, t < I3_HIT3 ? 5.0f : 30.0f);
    glowSet(1, 0, 0, 0, 0, 1);
    if (t >= I3_RIDE && t < I3_OUT) glowSet(1, 0.2f, 1.9f, cartZ + (t < I3_CHASE ? 2.6f : 0.6f), 0.50f, 42);   // the cart's lantern
    if (t >= I3_CHASE && t < I3_OUT) {                // daylight on the tunnel's walls
        float k = span(t, I3_CHASE, I3_OUT);
        glowSet(0, 0, 1.6f, EXIT_Z - 1.0f, 1.1f, 90 + 160 * k);
    }
    c3IntroBack = t >= I3_RIDE && t < I3_OUT ? 2 : 0;
}

// ===================================================================
//  The camera
// ===================================================================
static void lookAt(C3Camera* c, const float e[3], const float a[3]) {
    float dx = a[0] - e[0], dy = a[1] - e[1], dz = a[2] - e[2];
    memcpy(c->eye, e, 12);
    c->yaw = atan2f(-dx, -dz);
    c->pitch = atan2f(dy, sqrtf(dx * dx + dz * dz));
}
static void mix3(float o[3], const float a[3], const float b[3], float k) { for (int i = 0; i < 3; i++) o[i] = lerpf(a[i], b[i], k); }

static const float HERO_EYE[3] = { 0.0f, 1.85f, 16.6f }, HERO_AT[3] = { 0.0f, 2.45f, 8.0f };

static void flight(int t, float o[3]) {               // the miner, thrown off the cart
    float k = span(t, I3_STOP, I3_LAND), j = k * k * 0.15f + k * 0.85f;
    o[0] = lerpf(CART3D_X, LAND_X, j); o[2] = lerpf(3.3f, LAND_Z, j); o[1] = 0.43f * (1 - k) + 2.5f * 4 * k * (1 - k);
}

void intro3dCamera(const C3State* s, int t, C3Camera* cam) {
    float e[3], a[3], bx = -7 + HIT_X + 0.5f, by = HIT_Y + 0.5f, F = faceZ;
    if (t < I3_CUT1) {                                // low behind the miner's shoulder, creeping in
        float k = ease(span(t, 0, I3_CUT1 + 20));
        float e0[3] = { -5.6f, 0.70f, F + 4.2f }, e1[3] = { -5.0f, 0.90f, F + 3.1f }, a0[3] = { -2.0f, 1.20f, F + 0.6f };
        mix3(e, e0, e1, k); memcpy(a, a0, 12);
    } else if (t < I3_CUT2) {                         // right at the block
        float k = span(t, I3_CUT1, I3_CUT2);
        float e0[3] = { bx + 1.45f, 1.15f, F + 1.05f }, e1[3] = { bx + 1.25f, 1.22f, F + 0.95f }, a0[3] = { bx + 0.22f, by - 0.02f, F + 0.0f };
        mix3(e, e0, e1, k); memcpy(a, a0, 12);
    } else if (t < I3_RIDE) {                         // the miner's face, and the gold lighting it up
        float k = easeOut(span(t, I3_HIT3, I3_RIDE));
        float e0[3] = { -0.35f, 1.10f, F + 0.75f }, e1[3] = { 0.25f, 0.85f, F + 1.5f }, a0[3] = { MINER_X + 0.1f, 1.20f, F + 0.6f };
        mix3(e, e0, e1, k); memcpy(a, a0, 12);
    } else if (t < I3_CHASE) {                        // in front of the cart, it's right behind you
        float k = span(t, I3_RIDE, I3_CHASE);
        float e0[3] = { -0.9f, 0.75f, cartZ + 4.4f }, e1[3] = { 0.4f, 1.15f, cartZ + 2.9f }, a0[3] = { CART3D_X, 1.20f, cartZ };
        mix3(e, e0, e1, ease(k)); memcpy(a, a0, 12);
    } else if (t < I3_OUT) {                          // behind it, daylight ahead
        float k = span(t, I3_CHASE, I3_OUT);
        float e0[3] = { -0.2f, 1.75f, cartZ - 3.6f }, e1[3] = { 0.55f, 2.05f, cartZ - 2.6f }, a0[3] = { 0.75f, 1.35f, cartZ + 3.0f };
        mix3(e, e0, e1, ease(k)); memcpy(a, a0, 12);
    } else {                                          // outside: low by the rails, then up and back over the plaza
        float k = ease(span(t, I3_STOP - 8, I3_LAND + 14)), f = ease(span(t, I3_LAND - 4, I3_LETTERS + 4));
        float e0[3] = { -2.6f, 0.75f, 8.4f }, m[3], a0[3] = { 0.9f, 1.55f, 1.0f };
        flight(t, m);
        m[1] = 1.4f + (m[1] - 0.4f) * 0.55f;           // the look follows the miner through the air
        mix3(a, a0, m, ease(span(t, I3_STOP, I3_STOP + 16)));
        mix3(e, e0, HERO_EYE, k); mix3(a, a, HERO_AT, f);
        e[1] += 0.5f * sinf(k * PI);
        if (t > I3_LETTERS) {                         // the title: it never quite stands still
            float d = (t - I3_LETTERS) * 0.012f;
            e[0] += 0.42f * sinf(d) * span(t, I3_LETTERS, I3_LETTERS + 200); e[1] += 0.10f * sinf(d * 1.7f) * span(t, I3_LETTERS, I3_LETTERS + 200);
        }
    }
    if (t >= I3_RIDE && t < I3_OUT) { e[1] += 0.022f * sinf(t * 1.9f); e[0] += 0.018f * sinf(t * 1.3f); }   // the rails
    if (shake > 0.004f) {
        e[0] += (hf((unsigned)t * 7 + 1) - 0.5f) * shake; e[1] += (hf((unsigned)t * 7 + 2) - 0.5f) * shake;
        if (e[1] < 0.2f) e[1] = 0.2f;
    }
    lookAt(cam, e, a);
    bool cave = t < I3_OUT;
    cam->caveAmount = cave ? 1.0f : 0.0f; cam->inCave = cave;
    static const float DARK[3] = { 0.02f, 0.02f, 0.035f };
    for (int i = 0; i < 3; i++) cam->fogColor[i] = cave ? DARK[i] : s->sky[i];
    cam->fogNear = cave ? 3.5f : 40.0f; cam->fogFar = cave ? (t >= I3_RIDE ? 26.0f : 17.0f) : 105.0f;
}

float intro3dWhite(int t) {
    float w = 0;
    if (t >= I3_OUT - 5 && t < I3_OUT) w = span(t, I3_OUT - 6, I3_OUT);
    if (t >= I3_OUT && t < I3_OUT + 22) w = 1 - ease(span(t, I3_OUT, I3_OUT + 22));
    return w;
}
float intro3dBlack(int t) { return t < 40 ? 1 - ease(span(t, 6, 40)) : 0; }

// ===================================================================
//  The logo: solid letters with cut edges (the 5x7 letters of the old logo)
// ===================================================================
const char* intro3dGlyph(char c, int* cols) {
    *cols = c == '\'' ? 1 : c == 'D' ? 6 : 5;
    switch (c) {
    case 'M': return "10001" "11011" "11111" "10101" "10001" "10001" "10001";
    case 'I': return "11111" "00100" "00100" "00100" "00100" "00100" "11111";
    case 'N': return "10001" "11001" "10101" "10011" "10001" "10001" "10001";
    case 'E': return "11111" "10000" "10000" "11110" "10000" "10000" "11111";
    case 'R': return "11110" "10001" "10001" "11110" "10100" "10010" "10001";
    case 'S': return "01111" "10000" "10000" "01110" "00001" "00001" "11110";
    case 'H': return "10001" "10001" "10001" "11111" "10001" "10001" "10001";
    case 'A': return "01110" "10001" "10001" "11111" "10001" "10001" "10001";
    case 'V': return "10001" "10001" "10001" "10001" "10001" "01010" "00100";
    case '3': return "11110" "00001" "00001" "01110" "00001" "00001" "11110";
    case 'D': return "111100" "100010" "100001" "100001" "100001" "100010" "111100";
    default:  return "1" "1" "0" "0" "0" "0" "0";
    }
}
typedef struct { float m[3][3], o[3]; } Xf;           // letter space -> world
static void put(const Xf* x, float px, float py, float pz, float o[3]) {
    for (int i = 0; i < 3; i++) o[i] = x->o[i] + x->m[i][0] * px + x->m[i][1] * py + x->m[i][2] * pz;
}
static float shineAt;                                 // where the shine is across the logo, in cells
static const float (*RAMP)[3];
static const float GOLD_R[4][3]    = { { 0.62f, 0.36f, 0.08f }, { 0.93f, 0.66f, 0.16f }, { 1.00f, 0.83f, 0.27f }, { 1.00f, 0.95f, 0.62f } };
static const float CRYSTAL_R[4][3] = { { 0.06f, 0.20f, 0.58f }, { 0.13f, 0.44f, 0.90f }, { 0.36f, 0.75f, 1.00f }, { 0.92f, 1.00f, 1.00f } };

// Each letter's faces are cut once, in cells with the letter's middle at 0, and only turned, lit and placed
// every frame. n: which way a face looks (NORM), RIM = the dark edge behind
#define H7 0.707f
enum { RIM = 9 };
static const float NORM[RIM][3] = { { 0, 0, 1 }, { 0, H7, H7 }, { 0, -H7, H7 }, { -H7, 0, H7 }, { H7, 0, H7 }, { 0, 1, 0 }, { 0, -1, 0 }, { -1, 0, 0 }, { 1, 0, 0 } };
enum { NF, NT, NB, NL, NR, ST, SB, SL, SR };
typedef struct { float p[4][3]; int n; } LetterFace;
#define LETTERS_USED "MINER'SHAV3D"
#define MAX_FACES 220
static struct { LetterFace* f; int n; } cut[sizeof LETTERS_USED];
static LetterFace cutting[MAX_FACES];
static int nCutting;
static void addFace(int n, float ax, float ay, float az, float bx, float by, float bz, float cx, float cy, float cz, float dx, float dy, float dz) {
    if (nCutting >= MAX_FACES) return;
    LetterFace* f = &cutting[nCutting++];
    const float p[4][3] = { { ax, ay, az }, { bx, by, bz }, { cx, cy, cz }, { dx, dy, dz } };
    memcpy(f->p, p, sizeof p);
    f->n = n;
}
static void cutLetter(char ch, float depth) {
    int cols; const char* g = intro3dGlyph(ch, &cols);
    float X0 = -cols * 0.5f, Y0 = -3.5f, zf = depth * 0.5f, b = 0.24f, r = 0.27f, zb = zf - b;
    nCutting = 0;
#define ON(i, j) ((i) >= 0 && (j) >= 0 && (i) < cols && (j) < 7 && g[(6 - (j)) * cols + (i)] == '1')
#define Q addFace
    for (int j = 0; j < 7; j++) for (int i = 0; i < cols; i++) {
        if (!ON(i, j)) continue;
        float x0 = X0 + i, x1 = x0 + 1, y0 = Y0 + j, y1 = y0 + 1;
        bool L = !ON(i - 1, j), R = !ON(i + 1, j), B = !ON(i, j - 1), T = !ON(i, j + 1);
        float fx0 = L ? x0 + b : x0, fx1 = R ? x1 - b : x1, fy0 = B ? y0 + b : y0, fy1 = T ? y1 - b : y1;
        if (L) {                                      // the rim behind: a dark edge all round, so the logo reads over anything
            int e = i; while (ON(e + 1, j)) e++;
            float xe = X0 + e + 1 + r, xs = x0 - r;
            Q(RIM, xs, y1 + r, -zf, xe, y1 + r, -zf, xe, y0 - r, -zf, xs, y0 - r, -zf);
        }
        // inside corners (both neighbours there, the one between them not) are cut on the diagonal
        bool tl = !L && !T && !ON(i - 1, j + 1), tr = !R && !T && !ON(i + 1, j + 1), bl = !L && !B && !ON(i - 1, j - 1), br = !R && !B && !ON(i + 1, j - 1);
        if (!tl && !tr && !bl && !br) Q(NF, fx0, fy1, zf, fx1, fy1, zf, fx1, fy0, zf, fx0, fy0, zf);
        else {
            float yt = tl || tr ? y1 - b : fy1, yb = bl || br ? y0 + b : fy0;
            Q(NF, fx0, yt, zf, fx1, yt, zf, fx1, yb, zf, fx0, yb, zf);
            if (tl || tr) { float ax = tl ? x0 + b : fx0, bx = tr ? x1 - b : fx1; Q(NF, ax, y1, zf, bx, y1, zf, bx, yt, zf, ax, yt, zf); }
            if (bl || br) { float ax = bl ? x0 + b : fx0, bx = br ? x1 - b : fx1; Q(NF, ax, yb, zf, bx, yb, zf, bx, y0, zf, ax, y0, zf); }
            if (tl) { Q(NT, x0, y1, zb, x0 + b, y1 - b, zf, x0, y1 - b, zf, x0, y1 - b, zf); Q(NL, x0, y1, zb, x0 + b, y1, zf, x0 + b, y1 - b, zf, x0 + b, y1 - b, zf); }
            if (tr) { Q(NT, x1, y1, zb, x1 - b, y1 - b, zf, x1, y1 - b, zf, x1, y1 - b, zf); Q(NR, x1, y1, zb, x1 - b, y1, zf, x1 - b, y1 - b, zf, x1 - b, y1 - b, zf); }
            if (bl) { Q(NB, x0, y0, zb, x0 + b, y0 + b, zf, x0, y0 + b, zf, x0, y0 + b, zf); Q(NL, x0, y0, zb, x0 + b, y0, zf, x0 + b, y0 + b, zf, x0 + b, y0 + b, zf); }
            if (br) { Q(NB, x1, y0, zb, x1 - b, y0 + b, zf, x1, y0 + b, zf, x1, y0 + b, zf); Q(NR, x1, y0, zb, x1 - b, y0, zf, x1 - b, y0 + b, zf, x1 - b, y0 + b, zf); }
        }
        if (T) { Q(NT, x0, y1, zb, x1, y1, zb, fx1, fy1, zf, fx0, fy1, zf); Q(ST, x0, y1, -zf, x1, y1, -zf, x1, y1, zb, x0, y1, zb); }
        if (B) { Q(NB, fx0, fy0, zf, fx1, fy0, zf, x1, y0, zb, x0, y0, zb); Q(SB, x0, y0, zb, x1, y0, zb, x1, y0, -zf, x0, y0, -zf); }
        if (L) { Q(NL, x0, y1, zb, fx0, fy1, zf, fx0, fy0, zf, x0, y0, zb); Q(SL, x0, y1, -zf, x0, y1, zb, x0, y0, zb, x0, y0, -zf); }
        if (R) { Q(NR, fx1, fy1, zf, x1, y1, zb, x1, y0, zb, fx1, fy0, zf); Q(SR, x1, y1, zb, x1, y1, -zf, x1, y0, -zf, x1, y0, zb); }
    }
#undef Q
#undef ON
}
// One letter, its middle at x's origin; a = cell size, depth in cells, u0 = its place across the logo
static void letter(char ch, const Xf* x, float a, float depth, float u0, const float eye[3], const float rim[3]) {
    int id = (int)(strchr(LETTERS_USED, ch) - LETTERS_USED);
    if (!cut[id].f) {
        cutLetter(ch, depth);
        cut[id].f = malloc(nCutting * sizeof(LetterFace));
        if (!cut[id].f) return;
        memcpy(cut[id].f, cutting, nCutting * sizeof(LetterFace));
        cut[id].n = nCutting;
    }
    float far = a * 6;
    if (!meshBoxView(x->o[0] - far, x->o[1] - far, x->o[2] - far, x->o[0] + far, x->o[1] + far, x->o[2] + far)) return;
    Vtx3* v; int room = meshRun(TEX_MISC, &v), out = 0;
    if (!v) return;
    Xf X = *x;                                        // turned away: its other side is just as good
    float fd = 0; for (int i = 0; i < 3; i++) fd += X.m[i][2] * (eye[i] - X.o[i]);
    if (fd < 0) for (int i = 0; i < 3; i++) X.m[i][2] = -X.m[i][2];
    static const float LIGHT[3] = { -0.36f, 0.72f, 0.59f };
    float N[RIM][3], base[RIM], oz = meshOriginZ(), u0t, v0t, u1t, v1t;
    for (int n = 0; n < RIM; n++) {
        float l = 0, d = 0;
        for (int i = 0; i < 3; i++) { N[n][i] = X.m[i][0] * NORM[n][0] + X.m[i][1] * NORM[n][1] + X.m[i][2] * NORM[n][2]; l += N[n][i] * N[n][i]; }
        l = 1.0f / sqrtf(l);
        for (int i = 0; i < 3; i++) { N[n][i] *= l; d += N[n][i] * LIGHT[i]; }
        base[n] = 0.46f + 0.42f * d;
    }
    for (int i = 0; i < 3; i++) for (int j = 0; j < 3; j++) X.m[i][j] *= a;
    tex3dMiscUV(MT_WHITE, &u0t, &v0t, &u1t, &v1t);
    u0t = (u0t + u1t) * 0.5f; v0t = (v0t + v1t) * 0.5f;
    bool shine = fabsf(u0 - shineAt) < 12;
    for (int q = 0; q < cut[id].n && out < room; q++) {
        const LetterFace* f = &cut[id].f[q];
        float w[3];
        put(&X, f->p[0][0], f->p[0][1], f->p[0][2], w);
        const float* n = f->n == RIM ? NULL : N[f->n];
        if (n && (w[0] - eye[0]) * n[0] + (w[1] - eye[1]) * n[1] + (w[2] - eye[2]) * n[2] >= 0) continue;   // looks away
        for (int k = 0; k < 4; k++, v++) {
            const float* p = f->p[k];
            if (k) put(&X, p[0], p[1], p[2], w);
            v->x = w[0]; v->y = w[1]; v->z = w[2] - oz; v->u = u0t; v->v = v0t;
            if (!n) { v->r = rim[0]; v->g = rim[1]; v->b = rim[2]; continue; }
            float c = base[f->n] + 0.06f * p[1];      // lighter toward the top
            if (shine) { float s = (u0 + p[0] + p[1] * 0.5f - shineAt) * 0.42f; if (s > -2.3f && s < 2.3f) c += 0.55f * expf(-s * s); }
            c = clampf(c, 0, 1) * 3.0f;
            int i = (int)c; if (i > 2) i = 2;
            c -= i;
            v->r = lerpf(RAMP[i][0], RAMP[i + 1][0], c); v->g = lerpf(RAMP[i][1], RAMP[i + 1][1], c); v->b = lerpf(RAMP[i][2], RAMP[i + 1][2], c);
        }
        out++;
    }
    meshRunEnd(TEX_MISC, out);
}
// Letter space turned by rx, ry, rz and stretched, standing in front of the camera at right / up / ahead
static void place(Xf* x, const C3Camera* cam, float right, float up, float ahead, float rx, float ry, float rz, float sx, float sy) {
    float cy = cosf(cam->yaw), sy0 = sinf(cam->yaw), cp = cosf(cam->pitch), sp = sinf(cam->pitch);
    float R[3] = { cy, 0, -sy0 }, B[3] = { sy0 * cp, -sp, cy * cp }, U[3] = { sy0 * sp, cp, cy * sp };   // right, back (toward the eye), up
    float a = cosf(rx), b = sinf(rx), c = cosf(ry), d = sinf(ry), e = cosf(rz), f = sinf(rz);
    float M[3][3] = { { c * e, -c * f, d }, { a * f + b * d * e, a * e - b * d * f, -b * c }, { b * f - a * d * e, b * e + a * d * f, a * c } };
    for (int i = 0; i < 3; i++) {
        for (int j = 0; j < 3; j++) x->m[i][j] = (R[i] * M[0][j] + U[i] * M[1][j] + B[i] * M[2][j]) * (j == 0 ? sx : j == 1 ? sy : 1);
        x->o[i] = cam->eye[i] + R[i] * right + U[i] * up - B[i] * ahead;
    }
}

#define LOGO_D   9.0f                                 // how far in front of the camera it hangs
#define CELL     0.268f                               // 6 pixels there
#define LINE1    3.55f                                // the middle of each line, up from the middle of the screen
#define LINE2    1.18f
static float lineW(const char* s) { float w = 0; int c; for (; *s; s++) { intro3dGlyph(*s, &c); w += c + (s[1] ? 0.72f : 0); } return w; }

static void drawLogo(int t, const C3Camera* cam) {
    if (t < I3_LETTERS - 26) return;
    static const float RIM_G[3] = { 0.13f, 0.065f, 0.035f }, RIM_C[3] = { 0.03f, 0.07f, 0.20f };
    int cyc = t < I3_DONE ? t - I3_SHINE : (t - I3_SHINE) % 300;
    shineAt = cyc >= 0 && cyc < 60 ? -12 + cyc * 1.05f : -100;
    float idle = span(t, I3_DONE, I3_DONE + 60);
    RAMP = GOLD_R;
    const char* w1 = "MINER'S"; const char* w2 = "HAVEN";
    float x = -lineW(w1) * 0.5f;
    for (int i = 0; w1[i]; i++) {
        int c; intro3dGlyph(w1[i], &c);
        int land = I3_LETTERS + i * I3_LETTER_GAP;
        float mid = x + c * 0.5f; x += c + 0.72f;
        if (t < land - 24) continue;
        float up = LINE1, sq = 1, st = 1, rx = 0, rz = 0;
        if (t < land) {                               // tumbling down out of the sky
            float k = (land - t) / 24.0f;
            up += k * k * 4.2f + k * 1.4f; rx = -k * 2.6f; rz = (i & 1 ? 1 : -1) * k * 0.9f;
        } else {
            float k = t - land, d = expf(-k / 5.0f);
            sq = 1 - 0.28f * d * cosf(k * 0.55f); st = 1 + 0.16f * d * cosf(k * 0.55f);
            up -= (1 - sq) * 3.5f * CELL;
        }
        up += idle * 0.035f * sinf(t * 0.035f + i * 0.6f);
        Xf X; place(&X, cam, mid * CELL, up, LOGO_D, rx, idle * 0.05f * sinf(t * 0.02f + i * 0.5f), rz, st, sq);
        letter(w1[i], &X, CELL, 1.5f, mid, cam->eye, RIM_G);
    }
    float w3 = lineW("3D") * 1.22f, wh = lineW(w2), all = wh + 1.9f + w3;
    x = -all * 0.5f;
    float hx = x + wh * 0.5f;
    if (t >= I3_HAVEN - 15) {                          // HAVEN: one heavy piece
        float up = LINE2, sq = 1, st = 1, ahead = LOGO_D;
        if (t < I3_HAVEN) { float k = (I3_HAVEN - t) / 15.0f; up += k * k * 6.5f; ahead -= k * 2.0f; }
        else { float k = t - I3_HAVEN, d = expf(-k / 6.0f); sq = 1 - 0.34f * d * cosf(k * 0.5f); st = 1 + 0.10f * d * cosf(k * 0.5f); up -= (1 - sq) * 3.5f * CELL; }
        for (int i = 0; w2[i]; i++) {
            int c; intro3dGlyph(w2[i], &c);
            float mid = x + c * 0.5f; x += c + 0.72f;
            Xf X; place(&X, cam, (hx + (mid - hx) * st) * CELL, up + idle * 0.035f * sinf(t * 0.035f + 2 + i * 0.6f), ahead, 0, idle * 0.05f * sinf(t * 0.02f + 2 + i * 0.5f), 0, st, sq);
            letter(w2[i], &X, CELL, 1.5f, mid, cam->eye, RIM_G);
        }
    }
    if (t >= I3_3D - 22) {                             // the crystal 3D: spins in from right behind you
        RAMP = CRYSTAL_R;
        float k = span(t, I3_3D - 22, I3_3D), j = 1 - k, pop = t < I3_3D ? 1 : 1 + 0.22f * expf(-(t - I3_3D) / 6.0f) * cosf((t - I3_3D) * 0.5f);
        float ry = -j * j * 2 * PI * 1.5f, ahead = LOGO_D - 0.35f - 6.6f * j * j, rgt = (all * 0.5f - w3 * 0.5f) * CELL + j * j * 1.0f, up = LINE2 + 0.12f - j * 1.6f;
        if (t > I3_DONE) ry += 0.22f * sinf((t - I3_DONE) * 0.022f);
        static const char* const W3 = "3D";
        float s3 = CELL * 1.22f, px = -lineW(W3) * 0.5f;
        for (int i = 0; i < 2; i++) {
            int c; intro3dGlyph(W3[i], &c);
            float mid = px + c * 0.5f; px += c + 0.72f;
            Xf X; place(&X, cam, rgt, up, ahead, 0, ry, 0, pop, pop);
            float o[3]; put(&X, mid * s3, 0, 0, o); memcpy(X.o, o, 12);
            letter(W3[i], &X, s3, 2.0f, hx + 14 + mid, cam->eye, RIM_C);
        }
    }
}

// ===================================================================
//  The people, and the effects
// ===================================================================
static void halo(const float at[3], const C3Camera* cam, float r, const float c[3]) {   // a soft light, added on top
    float rx = cosf(cam->yaw) * r, rz = -sinf(cam->yaw) * r;
    float p[4][3] = { { at[0] - rx, at[1] + r, at[2] - rz }, { at[0] + rx, at[1] + r, at[2] + rz }, { at[0] + rx, at[1] - r, at[2] + rz }, { at[0] - rx, at[1] - r, at[2] - rz } };
    static const float uv[4][2] = { { 0, 1 }, { 1, 1 }, { 1, 0 }, { 0, 0 } };
    meshQuad(TEX_GLOW, p, uv, c);
}

// The same, but over everything in between: a light so bright it washes out the picture. r = its size on the screen
static void bloom(const float at[3], const C3Camera* cam, float r, const float c[3]) {
    float d[3], l = 0;
    for (int i = 0; i < 3; i++) { d[i] = at[i] - cam->eye[i]; l += d[i] * d[i]; }
    l = 0.6f / sqrtf(l);
    for (int i = 0; i < 3; i++) d[i] = cam->eye[i] + d[i] * l;
    halo(d, cam, r * 0.6f, c);
}

static float swingAt(int t, int hit) {                // the swing round a blow: slower than in the game, with weight
    float k = (t - (hit - 14)) / 14.0f;               // 0.36 of the swing is where it lands
    if (k < 0) return 0;
    if (k <= 1) return 0.02f + 0.34f * (k < 0.72f ? k / 0.72f * 0.55f : 0.55f + (k - 0.72f) / 0.28f * 0.45f);
    k = (t - hit) / 24.0f;
    return k < 1 ? 0.36f + 0.64f * k : 0;
}

static void drawPeople(const C3State* s, int t, const C3Camera* cam) {
    Miner3dPose p; memset(&p, 0, sizeof p);
    memcpy(p.look, who.look, sizeof p.look);
    p.frame = t;
    p.x = MINER_X; p.z = faceZ + 0.95f; p.yaw = 0;
    float px = 0, py = 0, pz = 0, pyaw = 0; bool pet = false;
    if (t < I3_RIDE) {
        p.busy = span(t, 10, 30) * (1 - span(t, I3_HIT3 + 26, I3_HIT3 + 40));
        p.swing = t < I3_HIT1 + 24 ? swingAt(t, I3_HIT1) : t < I3_HIT2 + 24 ? swingAt(t, I3_HIT2) : swingAt(t, I3_HIT3);
        if (t > I3_HIT3 + 22) {                       // a jump for joy
            float k = fmodf((t - I3_HIT3 - 22) / 19.0f, 1.0f);
            p.y = 0.42f * 4 * k * (1 - k); p.air = p.y > 0.06f; p.yaw = -0.8f * ease(span(t, I3_HIT3 + 18, I3_HIT3 + 28));
        }
    } else if (t < I3_STOP) {                         // on the cart, leaning into it
        p.x = CART3D_X; p.z = cartZ; p.y = 0.43f + 0.02f * sinf(t * 1.3f); p.yaw = PI; p.busy = 1;
        p.headPitch = 0.12f;
        pet = true; px = t < I3_CHASE ? 0.05f : -1.35f; py = 1.45f + 0.15f * sinf(t * 0.13f); pz = cartZ + (t < I3_CHASE ? -0.9f : 0.9f); pyaw = PI;
        if (t >= I3_OUT) pz = cartZ - 0.8f;
    } else if (t < I3_LAND) {                         // off it: up, over and round
        float k = span(t, I3_STOP, I3_LAND), m[3];
        flight(t, m); p.x = m[0]; p.y = m[1]; p.z = m[2];
        p.yaw = PI; p.flip = -ease(span(t, I3_STOP + 3, I3_LAND - 4)) * 2 * PI; p.air = true;
        pet = true; px = lerpf(-1.35f, 1.75f, k * k); py = 1.45f + 1.9f * sinf(k * PI); pz = lerpf(2.5f, LAND_Z - 0.5f, k); pyaw = PI;
    } else {
        p.x = LAND_X; p.z = LAND_Z; p.yaw = PI + 0.22f * ease(span(t, I3_LAND + 20, I3_LAND + 60)); p.busy = ease(span(t, I3_LAND + 8, I3_LAND + 24));
        float cr = expf(-(t - I3_LAND) / 7.0f); p.headPitch = 0.10f - 0.5f * cr;
        pet = true; px = 1.75f; py = 1.45f - 0.45f * ease(span(t, I3_LAND, I3_LETTERS)) + 0.10f * sinf((t - I3_LAND) * 0.05f); pz = LAND_Z - 0.5f; pyaw = PI - 0.30f;
    }
    c3pLight(p.x, p.y + 0.9f, p.z, 1.0f, p.light);
    if (t >= I3_OUT) for (int i = 0; i < 3; i++) if (p.light[i] < 1.0f) p.light[i] = 1.0f;
    actors3dDrawMiner(&p, cam->eye);
    if (pet && who.pet >= 0) {
        float L[3]; c3pLight(px, py, pz, 1.0f, L);
        for (int i = 0; i < 3; i++) { float lo = t >= I3_OUT ? 1.15f : 0.55f; if (L[i] < lo) L[i] = lo; }
        if (!actors3dPetFlies(who.pet)) py = t < I3_STOP ? 0.45f : 0;
        actors3dDrawPet(who.pet, px, py, pz, pyaw, t < I3_LAND ? t * 0.12f : 0, 0, t, 0, -1, 0, L, cam->eye);
    }
}

static void puff(int t, int t0, float x, float z, int n, float speed, float size, const float c0[3], unsigned seed) {   // dust along the ground
    float a = t - t0;
    if (a < 0 || a > 34) return;
    for (int i = 0; i < n; i++) {
        float d = hf(seed + i * 5) * 2 * PI, v = speed * (0.5f + hf(seed + i * 5 + 1)), k = 1 - expf(-a * 0.09f), f = 1 - a / 34;
        c3pSprite(MT_DOT, x + cosf(d) * v * k, 0.10f + 0.5f * hf(seed + i * 5 + 2) * k, z + sinf(d) * v * k, size * (0.5f + 0.7f * hf(seed + i * 5 + 3)) * f, c0);
    }
}
static void sparksAt(int t, int t0, const float at[3], int n, float speed, float size, const float c0[3], unsigned seed, int life) {
    float a = t - t0;
    if (a < 0 || a > life) return;
    for (int i = 0; i < n; i++) {
        float d = hf(seed + i * 7) * 2 * PI, e = hf(seed + i * 7 + 1) * PI - PI * 0.5f, v = speed * (0.4f + hf(seed + i * 7 + 2)), f = 1 - a / life;
        c3pSprite(MT_SPARK, at[0] + cosf(d) * cosf(e) * v * a, at[1] + sinf(e) * v * a + 0.02f * a - 0.0016f * a * a, at[2] + sinf(d) * cosf(e) * v * a, size * (0.4f + 0.8f * hf(seed + i * 7 + 3)) * f, c0);
    }
}
static void onScreen(const C3Camera* cam, float right, float up, float ahead, float o[3]) { Xf x; place(&x, cam, right, up, ahead, 0, 0, 0, 1, 1); memcpy(o, x.o, 12); }

void intro3dBuild(const C3State* s, int t, const C3Camera* cam) {
    drawPeople(s, t, cam);
    static const float GOLD[3] = { 1.5f, 1.2f, 0.45f }, DUST[3] = { 0.78f, 0.70f, 0.58f }, ICE[3] = { 0.8f, 1.25f, 1.5f }, HOT[3] = { 1.5f, 0.95f, 0.35f };
    if (t < I3_RIDE) {
        float at[3] = { c3IntroGlow[0][0], c3IntroGlow[0][1], faceZ - 0.2f };
        if (t >= I3_HIT3) {
            float k = 0.42f + 0.6f * expf(-(t - I3_HIT3) / 8.0f), c[3] = { 0.62f * k, 0.44f * k, 0.13f * k };
            at[2] = faceZ + 0.15f; halo(at, cam, 2.1f, c);
            if (t < I3_HIT3 + 16) { float f = 1 - (t - I3_HIT3) / 16.0f, cc[3] = { 1.0f * f, 0.72f * f, 0.24f * f }; bloom(at, cam, 1.3f + 0.8f * f, cc); }
            sparksAt(t, I3_HIT3, at, 36, 0.045f, 0.26f, GOLD, 900, 50);
        } else if (t >= I3_HIT2) {                    // light leaks out of the cracks
            float k = 0.5f + 0.1f * sinf(t * 0.6f), c[3] = { 0.5f * k, 0.34f * k, 0.1f * k };
            at[2] = faceZ + 0.1f; halo(at, cam, 0.75f, c);
        }
    } else if (t < I3_OUT) {
        // pit props with lanterns fly past, and dust in the lamplight
        int k0 = (int)floorf(cam->eye[2] / PROP_GAP);
        for (int k = k0 - 4; k <= k0 + 4; k++) {
            float z = k * PROP_GAP;
            if (z > -ENTRY_LEN - 1.0f || z < faceZ + 6) continue;
            c3pBox(TEX_DARKWOOD, -3.25f, 0, z - 0.17f, -2.91f, 3.35f, z + 0.17f, 0.6f, 0);
            c3pBox(TEX_DARKWOOD, 2.91f, 0, z - 0.17f, 3.25f, 3.35f, z + 0.17f, 0.6f, 0);
            c3pBox(TEX_DARKWOOD, -3.7f, 3.35f, z - 0.2f, 3.7f, 3.75f, z + 0.2f, 0.6f, 0);
            for (int j = -1; j <= 1; j += 2) {
                float o[3] = { j * 2.75f, 2.45f, z }, c[3] = { 0.42f, 0.27f, 0.10f }, w[3] = { 1.7f, 1.3f, 0.7f };
                c3pSprite(MT_LANTERN, o[0], o[1], o[2], 0.42f, w);
                if (k > k0 - 3 && k < k0 + 3) halo(o, cam, 0.95f, c);
            }
        }
        int m0 = (int)floorf(cam->eye[2] / 0.7f);
        for (int k = m0 - 9; k <= m0 + 9; k++) {
            float c[3] = { 0.75f, 0.62f, 0.45f }, x = (hf(k * 3 + 5000) - 0.5f) * 5.2f;
            c3pSprite(MT_DOT, x, 0.3f + 2.7f * hf(k * 3 + 5001), k * 0.7f, 0.035f + 0.045f * hf(k * 3 + 5002), c);
        }
        // sparks off the wheels, in bursts
        for (int j = 0; j < 14; j++) {
            unsigned h = (unsigned)((t + j * 3) / 9 * 31 + j * 17); int age = (t + j * 3) % 9;
            float side = j & 1 ? 0.42f : -0.42f;
            c3pSprite(MT_SPARK, CART3D_X + side + (hf(h) - 0.5f) * 0.05f * age, 0.06f + 0.035f * age * hf(h + 1), cartZ - 0.5f - age * (0.10f + 0.10f * hf(h + 2)), 0.17f * (1 - age / 9.0f), HOT);
        }
        if (t >= I3_CHASE) {                          // the way out
            float z = EXIT_Z, d = z - cam->eye[2], k = span(t, I3_CHASE, I3_OUT);
            float dd = d > 13 ? 13 : d, sc = dd / d;  // (as far off as the fog lets it show)
            float o[3], ax = cam->eye[0] + (0 - cam->eye[0]) * sc, ay = cam->eye[1] + (1.5f - cam->eye[1]) * sc, az = cam->eye[2] + dd;
            float hw = 2.0f * sc, hh = 1.5f * sc, u0, v0, u1, v1;
            tex3dMiscUV(MT_WHITE, &u0, &v0, &u1, &v1);
            float p[4][3] = { { ax + hw, ay + hh, az }, { ax - hw, ay + hh, az }, { ax - hw, ay - hh, az }, { ax + hw, ay - hh, az } };
            float uv[4][2] = { { u0, v0 }, { u1, v0 }, { u1, v1 }, { u0, v1 } };
            float c4[4][3] = { { 2.2f, 2.2f, 2.1f }, { 2.2f, 2.2f, 2.1f }, { 1.6f, 1.9f, 1.2f }, { 1.6f, 1.9f, 1.2f } }; meshQuadC(TEX_MISC, p, uv, c4);
            o[0] = ax; o[1] = ay; o[2] = az - 0.3f;
            float c2[3] = { 0.50f + 0.3f * k, 0.46f + 0.3f * k, 0.34f + 0.3f * k };
            halo(o, cam, hh * 3.2f + 0.8f, c2);
            float c3[3] = { 0.16f + 0.3f * k, 0.14f + 0.28f * k, 0.09f + 0.25f * k };
            halo(o, cam, hh * 6.0f + 2.5f, c3);
            float g = easeIn(span(t, I3_OUT - 34, I3_OUT)), c5[3] = { 1.5f * g, 1.45f * g, 1.3f * g };
            if (g > 0) bloom(o, cam, 0.6f + 2.6f * g, c5);
        }
    } else {
        float at[3] = { CART3D_X, 0.5f, 3.9f };
        sparksAt(t, I3_STOP, at, 30, 0.07f, 0.3f, HOT, 300, 34);
        // the load carries on without the cart: gold over the plaza
        for (int i = 0; i < 26; i++) {
            float a = t - I3_STOP;
            if (a < 0 || a > 90) break;
            float vx = (hf(i * 9 + 4) - 0.6f) * 0.11f, vz = 0.05f + hf(i * 9 + 5) * 0.12f, vy = 0.10f + hf(i * 9 + 6) * 0.09f, g = 0.0058f, x = CART3D_X, y = 1.0f, z = 3.5f;
            float T = (vy + sqrtf(vy * vy + 2 * g * 0.9f)) / g;      // it lands once, hops once, lies still
            if (a < T) { x += vx * a; z += vz * a; y += vy * a - 0.5f * g * a * a; }
            else { float b = a - T, T2 = 0.8f * vy / g; if (b > T2) b = T2; x += vx * T + vx * 0.5f * b; z += vz * T + vz * 0.5f * b; y = 0.1f + 0.4f * vy * b - 0.5f * g * b * b; }
            c3pSprite(a < T ? MT_COIN : MT_COIN, x, y < 0.1f ? 0.1f : y, z, 0.26f, (const float[3]){ 1.15f, 1.1f, 1.0f });
        }
        puff(t, I3_LAND, LAND_X, LAND_Z, 22, 1.5f, 0.34f, DUST, 500);
        puff(t, I3_STOP, CART3D_X, 4.1f, 14, 1.1f, 0.34f, DUST, 560);
        const char* w1 = "MINER'S"; float x = -lineW(w1) * 0.5f, o[3];
        for (int i = 0; w1[i]; i++) {
            int c; intro3dGlyph(w1[i], &c); float mid = x + c * 0.5f; x += c + 0.72f;
            onScreen(cam, mid * CELL, LINE1 - 3.2f * CELL, LOGO_D - 0.4f, o);
            sparksAt(t, I3_LETTERS + i * I3_LETTER_GAP, o, 9, 0.05f, 0.26f, GOLD, 700 + i * 90, 22);
        }
        if (t >= I3_HAVEN && t < I3_HAVEN + 40) for (int i = 0; i < 4; i++) { onScreen(cam, (-7.5f + i * 3.6f) * CELL, LINE2 - 3.2f * CELL, LOGO_D - 0.4f, o); sparksAt(t, I3_HAVEN, o, 12, 0.075f, 0.32f, i & 1 ? GOLD : DUST, 1500 + i * 99, 36); }
        onScreen(cam, 7.6f * CELL * 1.0f, LINE2, LOGO_D - 1.0f, o);
        sparksAt(t, I3_3D, o, 34, 0.075f, 0.30f, ICE, 2100, 40);
        if (t >= I3_3D && t < I3_3D + 18) { float k = 1 - (t - I3_3D) / 18.0f, c[3] = { 0.25f * k, 0.5f * k, 0.8f * k }; halo(o, cam, 2.6f, c); }
        drawLogo(t, cam);
    }
}

void intro3dLogo(int t, const C3Camera* cam) {
    meshReset();
    meshSetView(cam->eye, cam->yaw, cam->pitch, C3_FOVY_DEG, 400.0f / 240.0f);
    static const float DAY[3] = { 1, 1, 1 };
    meshStaticFrame(false, cam->eye, 0, DAY);
    meshModelsFrame(false, cam->eye, false);
    drawLogo(t, cam);
}
void intro3dLook(const int look[4], int pet) { memcpy(who.look, look, sizeof who.look); who.pet = pet; }
void intro3dEnd(void) {
    memset(c3IntroGlow, 0, sizeof c3IntroGlow);
    c3IntroBack = 0; cart3dIntroLoad = 0;
    cart3dReset();
}
float intro3dDepth(int t) { return lerpf(0.4f, 1.0f, ease(span(t, I3_STOP, I3_LAND))); }
