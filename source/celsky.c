// The Celestial World's sky: what stands where, and how it moves. See celsky.h.
#include "celsky.h"
#include "scenery.h"
#include <math.h>
#include <string.h>

#define PI 3.14159265f
#define DEG (PI / 180.0f)
#define FAR_AWAY 150.0f                 // round the camera, far enough that both eyes see it in the same place

static unsigned chash(unsigned n) {
    n = n * 2654435761u + 0x9E3779B9u;
    n ^= n >> 15; n *= 0x85EBCA6Bu; n ^= n >> 13; n *= 0xC2B2AE35u; n ^= n >> 16;
    return n;
}
static float cr(unsigned n) { return (chash(n) & 0xFFFF) / 65536.0f; }
static float clamp01(float v) { return v < 0 ? 0 : v > 1 ? 1 : v; }
static float ease(float a, float b, float v) { v = clamp01((v - a) / (b - a)); return v * v * (3 - 2 * v); }

void celSkyUnpack(int pic, void (*row)(int y, const uint32_t* px, void* ctx), void* ctx) {
    const CelSkyPic* p = &CEL_SKY_PIC[pic];
    const unsigned char* s = p->px;
    uint32_t line[1024];
    int skip = 0;                       // see-through pixels still to come
    for (int y = 0; y < p->h; y++) {
        for (int x = 0; x < p->w; x++) {
            if (!skip && *s) { line[x] = p->pal[*s++]; continue; }
            if (!skip) { skip = s[1]; s += 2; }
            line[x] = p->pal[0];
            skip--;
        }
        row(y, line, ctx);
    }
}

// ---- directions ----
// az: 0 = north (the cave), 90 = east; el: up from the horizon. Same as scenery.c's skyAt.
static void dirAt(float az, float el, float d[3]) {
    float c = cosf(el * DEG);
    d[0] = sinf(az * DEG) * c; d[1] = sinf(el * DEG); d[2] = -cosf(az * DEG) * c;
}
static void vtx(CelVtx* v, const float p[3], float r, float u, float t, int c0, int c1, int c2, int c3) {
    for (int i = 0; i < 3; i++) v->p[i] = p[i] * r;
    v->uv[0] = u; v->uv[1] = t;
    v->c[0] = (unsigned char)c0; v->c[1] = (unsigned char)c1; v->c[2] = (unsigned char)c2; v->c[3] = (unsigned char)c3;
}
// A picture out of the sprite sheet, facing you, its middle at d. (ax, ay) and (bx, by): how far half its width
// and half its height reach, in degrees sideways and up
static void spriteQuad(CelVtx* q, const int rect[4], const float d[3], float ax, float ay, float bx, float by, const unsigned char c[4]) {
    const CelSkyPic* s = &CEL_SKY_PIC[CSKY_SPRITES];
    float l = sqrtf(d[0] * d[0] + d[2] * d[2]) + 1e-6f;
    float side[3] = { -d[2] / l, 0, d[0] / l };
    float up[3] = { -d[0] * d[1] / l, l, -d[2] * d[1] / l };
    static const float K[4][2] = { { -1, 1 }, { 1, 1 }, { 1, -1 }, { -1, -1 } };
    for (int i = 0; i < 4; i++) {
        float x = (K[i][0] * ax + K[i][1] * bx) * DEG, y = (K[i][0] * ay + K[i][1] * by) * DEG, p[3];
        for (int k = 0; k < 3; k++) p[k] = d[k] + side[k] * x + up[k] * y;
        float u = rect[0] + (K[i][0] > 0 ? rect[2] : 0), t = rect[1] + (K[i][1] > 0 ? 0 : rect[3]);
        vtx(&q[i], p, FAR_AWAY, u / s->w, 1.0f - t / s->h, c[0], c[1], c[2], c[3]);
    }
}

// ---- what never changes ----
static float clearAt(float el) { return el <= 0 ? 0 : ease(-3, 27, el) * 0.97f + 0.03f; }       // the haze thins out as you look up
// Three bands of light go round the sky, crooked so they look like clouds of it
static int driftAt(float az, float el) {
    float p = 3 * az / 360 + el / 70 + 0.22f * sinf((2 * az + 3 * el) * DEG) + 0.16f * sinf((5 * az - 4 * el) * DEG + 1);
    return (int)(255 * (p - floorf(p)));
}
static void ring(CelVtx* q, float el0, float el1, float v0, float v1, int clear0, int clear1) {
    for (int i = 0; i < CSKY_AROUND; i++, q += 4) {
        float a0 = 360.0f * i / CSKY_AROUND, a1 = 360.0f * (i + 1) / CSKY_AROUND, d[3];
        float u0 = (float)i / CSKY_AROUND, u1 = (float)(i + 1) / CSKY_AROUND;
        dirAt(a0, el1, d); vtx(&q[0], d, FAR_AWAY, u0, v1, driftAt(a0, el1), 255, 255, clear1);
        dirAt(a1, el1, d); vtx(&q[1], d, FAR_AWAY, u1, v1, driftAt(a1, el1), 255, 255, clear1);
        dirAt(a1, el0, d); vtx(&q[2], d, FAR_AWAY, u1, v0, driftAt(a1, el0), 255, 255, clear0);
        dirAt(a0, el0, d); vtx(&q[3], d, FAR_AWAY, u0, v0, driftAt(a0, el0), 255, 255, clear0);
    }
}
static float skyEl(float t) { return 90.0f * (0.62f * t + 0.38f * t * t); }       // the painting's rows (celsky_gen.py dome_el)

static void buildStars(CelVtx* q) {
    static const int DOT[4] = { CSP_DOT }, SPARK[4] = { CSP_SPARK }, FLARE[4] = { CSP_FLARE };
    static const unsigned char TINT[6][3] = { { 255, 255, 255 }, { 214, 206, 255 }, { 255, 214, 244 }, { 190, 214, 255 }, { 255, 232, 206 }, { 232, 190, 255 } };
    for (int i = 0; i < CSKY_Q_STARS; i++, q += 4) {
        unsigned h = 7000u + (unsigned)i * 11u;
        float up = 0.05f + 0.93f * cr(h), el = asinf(up) / DEG, d[3];             // (evenly over the sky)
        dirAt(cr(h + 1) * 360, el, d);
        int kind = i % 28 == 0 ? 2 : i % 5 == 0 ? 1 : 0;
        float w = kind == 2 ? 2.6f + cr(h + 2) * 1.6f : kind == 1 ? 1.15f + cr(h + 2) * 0.7f : 0.55f + cr(h + 2) * 0.5f;
        const unsigned char* t = TINT[chash(h + 3) % 6];
        float k = (kind ? 0.8f : 0.55f + 0.45f * cr(h + 4)) * ease(2, 14, el);
        unsigned char c[4] = { (unsigned char)(t[0] * k), (unsigned char)(t[1] * k), (unsigned char)(t[2] * k), (unsigned char)(chash(h + 5) & 255) };
        spriteQuad(q, kind == 2 ? FLARE : kind == 1 ? SPARK : DOT, d, w, 0, 0, w, c);
    }
}
static void buildRidge(CelVtx* q) {
    const float R = 95.0f, CX = 0.0f, CZ = 15.0f;                                 // round the middle of town
    const float y0 = -R * 0.05f, high = R * 0.485f;
    const int rows = CEL_SKY_PIC[CSKY_RIDGE].h;
    for (int i = 0; i < CSKY_Q_RIDGE; i++, q += 4) {
        float u0 = (float)i / CSKY_Q_RIDGE, u1 = (float)(i + 1) / CSKY_Q_RIDGE;
        float x0 = CX + sinf(u0 * 2 * PI) * R, z0 = CZ - cosf(u0 * 2 * PI) * R, x1 = CX + sinf(u1 * 2 * PI) * R, z1 = CZ - cosf(u1 * 2 * PI) * R;
        const float half = 0.5f / rows, t1 = 1 - (float)CEL_RIDGE_TOP[i] / rows, y1 = y0 + high * t1;
        float p[4][3] = { { x0, y1, z0 }, { x1, y1, z1 }, { x1, y0, z1 }, { x0, y0, z0 } };
        for (int k = 0; k < 4; k++) vtx(&q[k], p[k], 1, k == 1 || k == 2 ? u1 : u0, k < 2 ? (t1 > 1 - half ? 1 - half : t1) : half, 255, 255, 255, k < 2 ? 178 + (int)(77 * t1) : 178);
    }
}
static void buildDust(CelVtx* q);

void celSkyStill(CelVtx* out) {
    static const float T[CSKY_ROWS + 1] = { 0, 0.045f, 0.11f, 0.19f, 0.28f, 0.39f, 0.52f, 0.67f, 0.83f, 1 };
    ring(out, -85, 0, 0.002f, 0.002f, 0, 0);                                   // under the horizon: all haze
    out += CSKY_AROUND * 4;
    for (int i = 0; i < CSKY_ROWS; i++, out += CSKY_AROUND * 4) {
        float a = skyEl(T[i]), b = skyEl(T[i + 1]);
        ring(out, a, b, T[i] < 0.002f ? 0.002f : T[i], T[i + 1] > 0.998f ? 0.998f : T[i + 1], (int)(255 * clearAt(a)), (int)(255 * clearAt(b)));
    }
    buildStars(out);  out += CSKY_Q_STARS * 4;
    buildRidge(out);  out += CSKY_Q_RIDGE * 4;
    buildDust(out);
}

// ---- every frame ----
static float wrap01(float v) { return v - floorf(v); }
static float loop01(int frame, int frames) { return (float)(frame % frames) / frames; }

void celSkyLook(CelSkyLook* l, int frame) {
    float day = sceneryDaylight(), warm = sceneryWarmth();
    int r, g, b;
    scenerySkyColor(1.0f, &r, &g, &b);
    l->haze[0] = r / 255.0f; l->haze[1] = g / 255.0f; l->haze[2] = b / 255.0f;
    l->turn = loop01(frame, 144000) * 2 * PI;                                     // once round in 40 minutes
    // by night the galaxy is all there is; by day the light in the air lifts it a little, at sunset it turns rosy
    static const float NIGHT[3] = { 0.66f, 0.68f, 0.80f }, DAY[3] = { 0.80f, 0.82f, 0.92f }, SET[3] = { 1.02f, 0.78f, 0.86f };
    for (int i = 0; i < 3; i++) {
        l->sky[i] = NIGHT[i] + (DAY[i] - NIGHT[i]) * day;
        l->sky[i] += (SET[i] - l->sky[i]) * warm;
    }
    l->veil = 0.16f * day * (1 - warm) + 0.10f * warm;
    // Gold Rush, Meteor Shower, Starfall: their light over the sky, and pooling on the horizon
    static const float CAST[3][7] = { { 1, 0.80f, 0.31f, 0.18f,  1, 0.78f, 0.28f }, { 0.47f, 0.27f, 0.78f, 0.12f,  0.67f, 0.43f, 1 }, { 0.16f, 0.12f, 0.43f, 0.17f,  0.59f, 0.67f, 1 } };
    float ev;
    int kind = sceneryTownEvent(&ev);
    const float* cast = kind == 1 ? CAST[0] : kind == 2 ? CAST[1] : CAST[2];
    if (kind != 1 && kind != 2 && kind != 6) ev = 0;
    for (int i = 0; i < 3; i++) { l->cast[i] = cast[i]; l->haze[i] += (cast[4 + i] - l->haze[i]) * 0.32f * ev; }
    l->cast[3] = cast[3] * ev;
    l->drift = loop01(frame, 1500); l->driftBy = 0.30f;
    for (int i = 0; i < 3; i++) l->sky[i] *= 1.30f;
    l->star = 1.0f - 0.3f * day; l->twinkle = 0.6f;
    l->clock[0] = loop01(frame, 260); l->clock[1] = loop01(frame, 410);
    // dark against the bright horizon by day, moonlit by night
    static const float RN[3] = { 0.78f, 0.72f, 1.0f }, RD[3] = { 0.66f, 0.58f, 0.80f }, RS[3] = { 0.86f, 0.56f, 0.80f };
    for (int i = 0; i < 3; i++) {
        l->ridge[i] = RN[i] + (RD[i] - RN[i]) * day;
        l->ridge[i] += (RS[i] - l->ridge[i]) * warm;
    }
}

// Planets and the rest
typedef struct { CelVtx* v; int n; float yaw; } Pen;
// az, el: where; w, h: how big (degrees across, up); roll: turned (degrees, against the clock); k: brightness, clear: 0 = only its light
static void put(Pen* p, const int rect[4], float az, float el, float w, float h, float roll, const float tint[3], float k) {
    if (p->n >= CSKY_Q_MOVING || k <= 0.01f) return;
    float off = az * DEG + p->yaw;                                                // from where you look, sideways
    off -= 2 * PI * floorf(off / (2 * PI) + 0.5f);
    if (el < 50 && fabsf(off) > 0.95f + 0.5f * w * DEG) return;                   // (45 degrees either way in view, a bit more when you look up)
    float d[3], c = cosf(roll * DEG), s = sinf(roll * DEG);
    dirAt(az, el, d);
    unsigned char col[4];
    for (int i = 0; i < 3; i++) { float v = 255 * k * (tint ? tint[i] : 1); col[i] = (unsigned char)(v > 255 ? 255 : v); }
    col[3] = (unsigned char)(255 * (k > 1 ? 1 : k));
    w *= 0.5f; h *= 0.5f;
    spriteQuad(&p->v[p->n++ * 4], rect, d, w * c, w * s, -h * s, h * c, col);
}
// The great galaxy: its disk turns, seen at a slant
static void putGalaxy(Pen* p, const int rect[4], float az, float el, float w, float slant, float roll, float turn, float k) {
    if (p->n >= CSKY_Q_MOVING) return;
    float off = az * DEG + p->yaw;
    off -= 2 * PI * floorf(off / (2 * PI) + 0.5f);
    if (el < 50 && fabsf(off) > 0.95f + 0.5f * w * DEG) return;
    float d[3], c = cosf(roll * DEG), s = sinf(roll * DEG), ct = cosf(turn), st = sinf(turn);
    dirAt(az, el, d);
    w *= 0.5f;
    float x[2] = { w * ct, -w * st }, y[2] = { w * st * slant, w * ct * slant };   // the disk's own two directions, squashed
    unsigned char v = (unsigned char)(255 * k), col[4] = { v, v, v, v };
    spriteQuad(&p->v[p->n++ * 4], rect, d, x[0] * c - y[0] * s, x[0] * s + y[0] * c, x[1] * c - y[1] * s, x[1] * s + y[1] * c, col);
}
// A shooting star or a comet: its head at (az, el), flying (daz, del) degrees a frame, its tail behind it
static void putTail(Pen* p, float az, float el, float daz, float del, float len, float thick, const float tint[3], float k) {
    static const int COMET[4] = { CSP_COMET };
    float roll = atan2f(del, daz * cosf(el * DEG)) / DEG;
    float back = len * 0.44f;                                                     // (the picture's head is near its right end)
    float c = cosf(roll * DEG), s = sinf(roll * DEG), ce = cosf(el * DEG);
    put(p, COMET, az - back * c / (ce > 0.2f ? ce : 0.2f), el - back * s, len, thick, roll, tint, k);
}

// The town's weather events, as they look up here
static void putEvent(Pen* p, int kind, float s, int frame, float night) {
    static const int SPARK[4] = { CSP_SPARK }, FLARE[4] = { CSP_FLARE }, ORB[4] = { CSP_ORB };
    float facing = -p->yaw / DEG;                                                 // the az you look at
    if (kind == 1) {                                                              // Gold Rush: three golden lights fan their beams down
        static const float GOLD[3] = { 1, 0.80f, 0.36f }, PALE[3] = { 1, 0.92f, 0.62f };
        for (int src = 0; src < 3; src++) {
            float az = -20 + src * 120.0f;
            for (int r = 0; r < 7; r++) {
                float a = (-54 + r * 18 + 5 * sinf(frame * 0.004f + r * 1.3f + src)) * DEG, pulse = 0.55f + 0.45f * sinf(frame * 0.02f + r * 2.1f + src * 1.7f);
                putTail(p, az, 43, -sinf(a) / cosf(43 * DEG), cosf(a), 46, 7, GOLD, 0.42f * s * pulse);
            }
            put(p, ORB, az, 43, 15, 15, 0, GOLD, 0.8f * s);
            put(p, FLARE, az, 43, 17, 17, loop01(frame, 1200) * 360, PALE, s);
        }
        for (int i = 0; i < 40; i++) {                                            // gold glitter twinkling all over
            unsigned h = chash((unsigned)i * 53u + 11u);
            int per = 60 + (int)(h >> 20) % 50, tt = frame + (int)(h % 97), t = tt % per;
            if (t > 22) continue;
            unsigned q = chash(h + (unsigned)(tt / per) * 7u);
            put(p, SPARK, (q % 3600) / 10.0f, 8 + (q >> 12) % 60, 3.4f, 3.4f, 0, GOLD, (t < 11 ? t : 22 - t) / 11.0f * s);
        }
    } else if (kind == 2) {                                                       // Meteor Shower: many at once, all round, now and then a fireball
        static const float FIRE[3] = { 1, 0.72f, 0.44f }, BALL[3] = { 0.68f, 1, 0.76f };
        for (int k = 0; k < 26; k++) {
            bool ball = k % 6 == 0;
            int per = 70 + (k % 9) * 17, life = ball ? 56 : 38, tt = frame + k * 113, t = tt % per;
            if (t >= life) continue;
            unsigned h = chash((unsigned)(tt / per) * 31u + (unsigned)k * 977u);
            float dir = h & 0x10000 ? 1 : -1, slope = 0.45f + ((h >> 18) % 60) / 100.0f, d = (ball ? 30.0f : 22.0f) * t / life;
            float fade = ease(0, 4, t) * ease(life, life - 10, t) * (0.75f + 0.25f * night) * s, az = h % 360 + dir * d, el = 24 + (h >> 9) % 40 - slope * d;
            putTail(p, az, el, dir, -slope, ball ? 15 : 9.5f, ball ? 3.4f : 1.9f, ball ? BALL : FIRE, fade);
            if (ball) put(p, ORB, az, el, 5, 5, 0, BALL, fade);
        }
    } else if (kind == 6) {                                                       // Starfall: stars let go of the sky and sink, straight down
        static const float TINT[3][3] = { { 1, 0.93f, 0.6f }, { 0.67f, 0.83f, 1 }, { 0.96f, 0.71f, 1 } };
        for (int i = 0; i < 64; i++) {
            unsigned h = chash((unsigned)i * 59u + 13u);
            int per = 260 + (int)(h % 200u), tt = frame + (int)((h >> 9) % 997u);
            float t = (float)(tt % per) / per;
            unsigned q = chash(h + (unsigned)(tt / per) * 131u);
            float az = facing - 52 + fmodf((q % 1040) / 10.0f - facing + 72000.0f, 104.0f) + 0.5f * sinf(t * 14 + i);      // (always some where you look)
            float el = 62 - t * (58 + (q >> 12) % 6), k = ease(0, 0.1f, t) * ease(1, 0.8f, t) * s;
            const float* c = TINT[(q >> 5) % 3];
            bool big = i % 6 == 0;
            putTail(p, az, el, 0, -1, big ? 13 : 7, big ? 2.6f : 1.6f, c, 0.8f * k);
            put(p, big ? FLARE : SPARK, az, el, big ? 7 : 2.8f, big ? 7 : 2.8f, 0, c, k * (0.8f + 0.2f * sinf(frame * 0.2f + i)));
        }
    }
}

int celSkyMoving(CelVtx* out, float yaw, int frame) {
    static const int GIANT[4] = { CSP_GIANT }, GALAXY[4] = { CSP_GALAXY }, HOLE[4] = { CSP_HOLE }, SUN[4] = { CSP_SUN }, MOON[4] = { CSP_MOON },
                     ICE[4] = { CSP_ICE }, EMBER[4] = { CSP_EMBER }, SWIRL[4] = { CSP_SWIRL }, TINY[4] = { CSP_TINY },
                     ROCK[4][4] = { { CSP_ROCK0 }, { CSP_ROCK1 }, { CSP_ROCK2 }, { CSP_ROCK3 } };
    Pen pen = { out, 0, yaw }, *p = &pen;
    float day = sceneryDaylight(), warm = sceneryWarmth(), n = 1 - day;
    float far = 0.94f - 0.12f * day;                                              // far things pale a little in the daylight
    // far galaxies, then the great one over the cave
    putGalaxy(p, SWIRL, 292, 47, 6.0f, 0.75f, 30, -loop01(frame, 14400) * 2 * PI, 0.75f * far);
    putGalaxy(p, SWIRL, 62, 52, 4.4f, 0.5f, -35, loop01(frame, 14400) * 2 * PI, 0.65f * far);
    putGalaxy(p, SWIRL, 182, 40, 5.0f, 0.6f, 12, 1 + loop01(frame, 18000) * 2 * PI, 0.7f * far);
    putGalaxy(p, GALAXY, 17, 25, 34, 0.42f, 20, -loop01(frame, 21600) * 2 * PI, far);
    put(p, TINY, 122, 45, 4.6f, 4.6f, 0, NULL, far);
    put(p, TINY, 342, 53, 3.6f, 3.6f, -40, NULL, far * 0.9f);
    // the sun and the moon, on the path they have in every world
    float sunP, moonP; int w;
    sceneryCelestial(&sunP, &moonP, &w);
    for (int k = 0; k < 2; k++) {
        float pp = k == 0 ? sunP : moonP;
        if (pp <= 0.0f || pp >= 1.0f) continue;
        float a = PI * pp, d[3] = { -cosf(a), sinf(a) * 0.85f + 0.06f, -0.55f };
        float l = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
        float az = atan2f(d[0], -d[2]) / DEG, el = asinf(d[1] / l) / DEG;
        const float gold[3] = { 1, 1 - 0.28f * warm, 1 - 0.30f * warm };
        if (k == 0) put(p, SUN, az, el, 27 + 5 * warm, 27 + 5 * warm, loop01(frame, 21600) * 360, gold, 1);
        else        put(p, MOON, az, el, 12.5f, 12.5f, 0, NULL, 1);
    }
    put(p, HOLE, 101, 23, 33, 22.7f, 5 + 2.5f * sinf(loop01(frame, 3600) * 2 * PI), NULL, 0.97f);
    put(p, EMBER, 150, 27, 10, 10, 0, NULL, far + 0.06f);
    put(p, ICE, 320, 23, 13, 13, 0, NULL, far + 0.06f);
    // the ringed giant, and the asteroids that stream past it
    for (int i = 0; i < 40; i++) {
        unsigned h = 900u + (unsigned)i * 7u;
        if (i == 20) put(p, GIANT, 228, 23, 42, 28.6f, 0, NULL, far + 0.06f);     // (half of them pass behind it)
        float t = wrap01(cr(h) + loop01(frame, 21600 + i * 97)), az = 176 + t * 128, lane = cr(h + 1) - 0.5f;
        float el = 22 + 8 * sinf((az - 176) * 0.049f) + lane * (6 + 5 * cr(h + 2));
        float sz = (i < 20 ? 0.8f : 1.1f) + cr(h + 3) * cr(h + 3) * (i < 20 ? 1.4f : 2.6f);
        put(p, ROCK[i & 3], az, el, sz, sz, cr(h + 4) * 360 + loop01(frame, 1800 + i * 40) * (i & 1 ? 360 : -360), NULL, far * ease(0, 0.08f, t) * ease(1, 0.92f, t));
    }
    // shooting stars, six lanes of them
    static const float TAIL[4][3] = { { 1, 1, 1 }, { 1, 0.72f, 0.95f }, { 0.7f, 0.86f, 1 }, { 0.95f, 0.8f, 1 } };
    for (int l = 0; l < 6; l++) {
        int per = 230 + l * 61, f = frame + l * 97, t = f % per;
        if (t >= 44) continue;
        unsigned h = chash((unsigned)(f / per) * 31u + (unsigned)l);
        float dir = h & 1 ? 1 : -1, k = t / 44.0f, daz = dir * (0.5f + (h >> 5 & 7) * 0.05f), del = -0.24f - (h >> 9 & 7) * 0.03f;
        putTail(p, (h >> 12) % 360 + daz * t, 38 + (h >> 21) % 24 + del * t, daz, del, 11 + (h >> 3 & 3) * 2, 1.5f, TAIL[h >> 16 & 3], (0.75f + 0.25f * n) * ease(0, 0.15f, k) * ease(1, 0.45f, k));
    }
    // three comets crossing the sky, slow and long
    for (int c = 0; c < 3; c++) {
        int per = 2100 + c * 760, f = frame + c * 900, t = f % per;
        float k = (float)t / 1500;
        if (k >= 1) continue;
        unsigned h = chash((unsigned)(f / per) * 53u + 7u + (unsigned)c);
        float dir = h & 1 ? 1 : -1, az = (h >> 4) % 360 + dir * k * 95, el = 30 + (h >> 14) % 14 + 9 * sinf(k * PI);
        putTail(p, az, el, dir * 95, 9 * PI * cosf(k * PI), 24, 5.2f, TAIL[1 + (h >> 20) % 3], ease(0, 0.12f, k) * ease(1, 0.86f, k));
    }
    float ev;
    int kind = sceneryTownEvent(&ev);
    if (kind) putEvent(p, kind, ev, frame, n);
    return p->n;
}

// ---- stardust ----
#define DUST_A 300                       // fine stardust, rising
#define DUST_B 84                        // bigger sparks, sinking
#define DUST_C (CSKY_Q_DUST - DUST_A - DUST_B)       // slow glowing orbs
static void buildDust(CelVtx* q) {
    static const int SHEET[3][4] = { { CSP_DOT }, { CSP_SPARK }, { CSP_ORB } };
    const CelSkyPic* s = &CEL_SKY_PIC[CSKY_SPRITES];
    for (int i = 0; i < CSKY_Q_DUST; i++) {
        unsigned h = 31000u + (unsigned)i * 13u;
        int kind = i < DUST_A ? 0 : i < DUST_A + DUST_B ? 1 : 2;
        const int* r = SHEET[kind];
        float p[3] = { cr(h), cr(h + 1), cr(h + 2) };
        int half = (int)(127 * (0.55f + 0.45f * cr(h + 3))), rnd = (int)(chash(h + 4) & 255), mix = (int)(chash(h + 5) & 255);
        for (int k = 0; k < 4; k++, q++) {
            int sx = k == 1 || k == 2 ? 1 : 0, sy = k < 2 ? 1 : 0;
            vtx(q, p, 1, (r[0] + (sx ? r[2] : 0)) / (float)s->w, 1.0f - (r[1] + (sy ? 0 : r[3])) / (float)s->h,
                128 + (sx ? half : -half), 128 + (sy ? half : -half), rnd, mix);
        }
    }
}
int celSkyDust(CelDust out[CSKY_DUSTS], const float eye[3], int frame, float keep) {
    typedef struct { int first, count; float box[3], y0, size, wobble, far; int per[3], wob; float c1[3], c2[3]; } Kind;     // per: frames to drift one whole box (0 = still)
    static const Kind K[CSKY_DUSTS] = {
        { 0, DUST_A, { 26, 6.5f, 26 }, 0.05f, 0.075f, 0.5f, 13, { 9000, 2600, 12000 }, 420, { 1.0f, 0.86f, 1.0f }, { 0.62f, 0.80f, 1.0f } },
        { DUST_A, DUST_B, { 24, 7.0f, 24 }, 0.1f, 0.17f, 0.8f, 12, { 5200, -2100, 7000 }, 300, { 1.0f, 0.70f, 0.96f }, { 0.80f, 0.74f, 1.0f } },
        { DUST_A + DUST_B, DUST_C, { 28, 5.0f, 28 }, 0.5f, 0.22f, 1.6f, 14, { 0, 0, 0 }, 700, { 0.86f, 0.58f, 1.0f }, { 0.55f, 0.72f, 1.0f } },
    };
    for (int i = 0; i < CSKY_DUSTS; i++) {
        const Kind* k = &K[i];
        CelDust* d = &out[i];
        d->first = k->first;
        d->count = (int)(k->count * clamp01(keep));
        for (int a = 0; a < 3; a++) {
            int per = k->per[a] < 0 ? -k->per[a] : k->per[a];
            float drift = per ? loop01(frame, per) * (k->per[a] < 0 ? -1 : 1) : 0;
            d->box[a] = k->box[a];
            if (a == 1) { d->off[a] = wrap01(drift); d->org[a] = k->y0 - eye[1]; }
            else        { d->off[a] = wrap01(drift - eye[a] / k->box[a] + 0.5f); d->org[a] = -0.5f * k->box[a]; }
        }
        d->clock = loop01(frame, k->wob);
        memcpy(d->c1, k->c1, sizeof d->c1); memcpy(d->c2, k->c2, sizeof d->c2);
        d->size = k->size; d->wobble = k->wobble;
        d->floorZ = 0.7f - eye[2];                                                // none in the rock beside the cave
        d->far2 = 1.0f / (k->far * k->far); d->near2 = 1.0f / (0.9f * 0.9f);
    }
    return CSKY_DUSTS;
}
