// What moves in the sky of every world, and what drifts through the air of its town. See worldsky.h.
#include "worldsky.h"
#include "scenery.h"
#include <math.h>
#include <string.h>

#define PI 3.14159265f
static float cr(unsigned n) { return (skyHash(n) & 0xFFFF) / 65536.0f; }
static float wrap01(float v) { return v - floorf(v); }
static float wave(int frame, int frames, float at) { return sinf((skyLoop(frame, frames) + at) * 2 * PI); }

// ---- drawing one thing ----
typedef struct { SkyVtx* v; int n; float yaw; const float* eye; } Pen;
static float aside(const Pen* p, float az) {                                      // from where you look, sideways (radians)
    float off = az * SKY_DEG + p->yaw;
    return off - 2 * PI * floorf(off / (2 * PI) + 0.5f);
}
static bool inView(const Pen* p, float az, float el, float w) {                   // (45 degrees either way in view, a bit more when you look up)
    return el >= 50 || fabsf(aside(p, az)) <= 0.95f + 0.5f * w * SKY_DEG;
}
// az, el: where; w, h: how big (degrees across, up; w < 0 = mirrored); roll: turned (degrees, against the clock); k: brightness
static void put(Pen* p, const short rect[4], float az, float el, float w, float h, float roll, const float tint[3], float k) {
    if (p->n >= WSKY_Q_MOVING || k <= 0.01f || !inView(p, az, el, fabsf(w))) return;
    float d[3], c = cosf(roll * SKY_DEG), s = sinf(roll * SKY_DEG);
    skyDir(az, el, d);
    unsigned char col[4];
    for (int i = 0; i < 3; i++) { float v = 255 * k * (tint ? tint[i] : 1); col[i] = (unsigned char)(v > 255 ? 255 : v); }
    col[3] = (unsigned char)(255 * (k > 1 ? 1 : k));
    w *= 0.5f; h *= 0.5f;
    skySprite(&p->v[p->n++ * 4], rect, d, w * c, w * s, -h * s, h * c, col);
}
// The great galaxy: its disk turns, seen at a slant
static void putGalaxy(Pen* p, const short rect[4], float az, float el, float w, float slant, float roll, float turn, float k) {
    if (p->n >= WSKY_Q_MOVING || !inView(p, az, el, w)) return;
    float d[3], c = cosf(roll * SKY_DEG), s = sinf(roll * SKY_DEG), ct = cosf(turn), st = sinf(turn);
    skyDir(az, el, d);
    w *= 0.5f;
    float x[2] = { w * ct, -w * st }, y[2] = { w * st * slant, w * ct * slant };   // the disk's own two directions, squashed
    unsigned char v = (unsigned char)(255 * k), col[4] = { v, v, v, v };
    skySprite(&p->v[p->n++ * 4], rect, d, x[0] * c - y[0] * s, x[0] * s + y[0] * c, x[1] * c - y[1] * s, x[1] * s + y[1] * c, col);
}
// A shooting star or a comet: its head at (az, el), flying (daz, del) degrees a frame, its tail behind it
static void putTail(Pen* p, float az, float el, float daz, float del, float len, float thick, const float tint[3], float k) {
    static const short COMET[4] = { SKY_COMET };
    float roll = atan2f(del, daz * cosf(el * SKY_DEG)) / SKY_DEG;
    float back = len * 0.44f;                                                     // (the picture's head is near its right end)
    float c = cosf(roll * SKY_DEG), s = sinf(roll * SKY_DEG), ce = cosf(el * SKY_DEG);
    put(p, COMET, az - back * c / (ce > 0.2f ? ce : 0.2f), el - back * s, len, thick, roll, tint, k);
}
// A ring round (az, el), r degrees wide each way and `thick` across: the picture's columns go inwards to outwards
// (its middle row is used). from..to: which part of it, 0 = its right end, 90 = its top
static void putRing(Pen* p, const short rect[4], float az, float el, float r, float thick, float from, float to, int parts, const float tint[3], float k) {
    if (k <= 0.01f || !inView(p, az, el, 2 * (r + thick))) return;
    float d[3];
    skyDir(az, el, d);
    float l = sqrtf(d[0] * d[0] + d[2] * d[2]) + 1e-6f;
    const float side[3] = { -d[2] / l, 0, d[0] / l }, up[3] = { -d[0] * d[1] / l, l, -d[2] * d[1] / l };
    const float t = 1.0f - (rect[1] + rect[3] * 0.5f) / SKYART_SHEET_H, u0 = (rect[0] + 0.5f) / SKYART_SHEET_W, u1 = (rect[0] + rect[2] - 0.5f) / SKYART_SHEET_W;
    const float r0 = tanf((r - thick * 0.5f) * SKY_DEG), r1 = tanf((r + thick * 0.5f) * SKY_DEG);
    unsigned char c[4];
    for (int i = 0; i < 3; i++) c[i] = (unsigned char)(255 * sky01(k * tint[i]));
    c[3] = 0;                                                                     // only light
    for (int i = 0; i < parts && p->n < WSKY_Q_MOVING; i++, p->n++) {
        SkyVtx* q = &p->v[p->n * 4];
        for (int j = 0; j < 4; j++) {
            float a = (from + (to - from) * (i + (j == 1 || j == 2)) / parts) * SKY_DEG, rr = j < 2 ? r1 : r0, x = cosf(a) * rr, y = sinf(a) * rr;
            for (int m = 0; m < 3; m++) q[j].p[m] = (d[m] + side[m] * x + up[m] * y) * SKY_FAR;
            q[j].uv[0] = j < 2 ? u1 : u0; q[j].uv[1] = t;
            memcpy(q[j].c, c, 4);
        }
    }
}
// A spot on the horizon's painting (across, up from its foot: 0..1), seen from where you stand
static void ridgeSpot(const Pen* p, float u, float up, float* az, float* el, float* near) {
    const float R = 95.0f;                                                        // (worldsky.c buildRidge)
    float x = sinf(u * 2 * PI) * R - p->eye[0], z = 15.0f - cosf(u * 2 * PI) * R - p->eye[2], y = R * (0.485f * up - 0.05f) - p->eye[1], l = sqrtf(x * x + z * z);
    *az = atan2f(x, -z) / SKY_DEG; *el = atan2f(y, l) / SKY_DEG; *near = R / l;
}

// ---- what several worlds have ----
static void shootingStars(Pen* p, int frame, int lanes, float k) {
    static const float TAIL[4][3] = { { 1, 1, 1 }, { 1, 0.72f, 0.95f }, { 0.7f, 0.86f, 1 }, { 0.95f, 0.8f, 1 } };
    for (int l = 0; l < lanes; l++) {
        int per = (lanes > 3 ? 230 : 420) + l * 61, f = frame + l * 97, t = f % per;
        if (t >= 44) continue;
        unsigned h = skyHash((unsigned)(f / per) * 31u + (unsigned)l);
        float dir = h & 1 ? 1 : -1, a = t / 44.0f, daz = dir * (0.5f + (h >> 5 & 7) * 0.05f), del = -0.24f - (h >> 9 & 7) * 0.03f;
        putTail(p, (h >> 12) % 360 + daz * t, 38 + (h >> 21) % 24 + del * t, daz, del, 11 + (h >> 3 & 3) * 2, 1.5f, TAIL[h >> 16 & 3], k * skyEase(0, 0.15f, a) * skyEase(1, 0.45f, a));
    }
}
// A flock in a V, flapping: `n` birds, the first one leads. frames: three pictures of the wings (up, level, down)
static void flock(Pen* p, const short frames[3][4], int n, float az, float el, float dir, float size, int beat, int frame, const float tint[3], float k) {
    if (!inView(p, az, el, 30)) return;
    static const int FLAP[4] = { 0, 1, 2, 1 };
    for (int i = 0; i < n; i++) {
        int row = (i + 1) / 2, sd = i & 1 ? 1 : -1;
        float back = row * (1.9f + 0.3f * cr(i * 5u + 1u)) * size * 0.45f, x = az - dir * back, y = el - sd * row * size * 0.30f + 0.25f * wave(frame, 240, i * 0.23f);
        put(p, frames[FLAP[(frame / beat + i * 3) & 3]], x, y, dir * size, size * 2 / 3, 0, tint, k);
    }
}
// Clouds nearer than the painted ones, so they pass in front of them
typedef struct { int pic; float az, el, w; int round; } Bank;                     // round: frames for once round the sky
static void banks(Pen* p, const short pics[][4], const Bank* b, int n, int frame, const float tint[3], float k) {
    for (int i = 0; i < n; i++) {
        const short* r = pics[b[i].pic];
        put(p, r, b[i].az + 360 * skyLoop(frame, b[i].round), b[i].el, b[i].w, fabsf(b[i].w) * r[3] / r[2], 0, tint, k);
    }
}

// The town's weather events, as they look up here (1, 2 and 6: the same in every world)
static void putEvent(Pen* p, int kind, float s, int frame, float night) {
    static const short SPARK[4] = { SKY_SPARK }, FLARE[4] = { SKY_FLARE }, ORB[4] = { SKY_ORB };
    float facing = -p->yaw / SKY_DEG;                                                 // the az you look at
    if (kind == 1) {                                                              // Gold Rush: three golden lights fan their beams down
        static const float GOLD[3] = { 1, 0.80f, 0.36f }, PALE[3] = { 1, 0.92f, 0.62f };
        for (int src = 0; src < 3; src++) {
            float az = -20 + src * 120.0f;
            for (int r = 0; r < 7; r++) {
                float a = (-54 + r * 18 + 5 * sinf(frame * 0.004f + r * 1.3f + src)) * SKY_DEG, pulse = 0.55f + 0.45f * sinf(frame * 0.02f + r * 2.1f + src * 1.7f);
                putTail(p, az, 43, -sinf(a) / cosf(43 * SKY_DEG), cosf(a), 46, 7, GOLD, 0.42f * s * pulse);
            }
            put(p, ORB, az, 43, 15, 15, 0, GOLD, 0.8f * s);
            put(p, FLARE, az, 43, 17, 17, skyLoop(frame, 1200) * 360, PALE, s);
        }
        for (int i = 0; i < 40; i++) {                                            // gold glitter twinkling all over
            unsigned h = skyHash((unsigned)i * 53u + 11u);
            int per = 60 + (int)(h >> 20) % 50, tt = frame + (int)(h % 97), t = tt % per;
            if (t > 22) continue;
            unsigned q = skyHash(h + (unsigned)(tt / per) * 7u);
            put(p, SPARK, (q % 3600) / 10.0f, 8 + (q >> 12) % 60, 3.4f, 3.4f, 0, GOLD, (t < 11 ? t : 22 - t) / 11.0f * s);
        }
    } else if (kind == 2) {                                                       // Meteor Shower: many at once, all round, now and then a fireball
        static const float FIRE[3] = { 1, 0.72f, 0.44f }, BALL[3] = { 0.68f, 1, 0.76f };
        for (int k = 0; k < 26; k++) {
            bool ball = k % 6 == 0;
            int per = 70 + (k % 9) * 17, life = ball ? 56 : 38, tt = frame + k * 113, t = tt % per;
            if (t >= life) continue;
            unsigned h = skyHash((unsigned)(tt / per) * 31u + (unsigned)k * 977u);
            float dir = h & 0x10000 ? 1 : -1, slope = 0.45f + ((h >> 18) % 60) / 100.0f, d = (ball ? 30.0f : 22.0f) * t / life;
            float fade = skyEase(0, 4, t) * skyEase(life, life - 10, t) * (0.75f + 0.25f * night) * s, az = h % 360 + dir * d, el = 24 + (h >> 9) % 40 - slope * d;
            putTail(p, az, el, dir, -slope, ball ? 15 : 9.5f, ball ? 3.4f : 1.9f, ball ? BALL : FIRE, fade);
            if (ball) put(p, ORB, az, el, 5, 5, 0, BALL, fade);
        }
    } else if (kind == 6) {                                                       // Starfall: stars let go of the sky and sink, straight down
        static const float TINT[3][3] = { { 1, 0.93f, 0.6f }, { 0.67f, 0.83f, 1 }, { 0.96f, 0.71f, 1 } };
        for (int i = 0; i < 64; i++) {
            unsigned h = skyHash((unsigned)i * 59u + 13u);
            int per = 260 + (int)(h % 200u), tt = frame + (int)((h >> 9) % 997u);
            float t = (float)(tt % per) / per;
            unsigned q = skyHash(h + (unsigned)(tt / per) * 131u);
            float az = facing - 52 + fmodf((q % 1040) / 10.0f - facing + 72000.0f, 104.0f) + 0.5f * sinf(t * 14 + i);      // (always some where you look)
            float el = 62 - t * (58 + (q >> 12) % 6), k = skyEase(0, 0.1f, t) * skyEase(1, 0.8f, t) * s;
            const float* c = TINT[(q >> 5) % 3];
            bool big = i % 6 == 0;
            putTail(p, az, el, 0, -1, big ? 13 : 7, big ? 2.6f : 1.6f, c, 0.8f * k);
            put(p, big ? FLARE : SPARK, az, el, big ? 7 : 2.8f, big ? 7 : 2.8f, 0, c, k * (0.8f + 0.2f * sinf(frame * 0.2f + i)));
        }
    }
}


// ---- the Celestial World ----
static void celestial(Pen* p, int frame, float day, float warm) {
    static const short GIANT[4] = { CELESTIAL_GIANT }, GALAXY[4] = { CELESTIAL_GALAXY }, HOLE[4] = { CELESTIAL_HOLE }, SUN[4] = { SKY_SUN }, MOON[4] = { SKY_MOON },
                       ICE[4] = { CELESTIAL_ICE }, EMBER[4] = { CELESTIAL_EMBER }, SWIRL[4] = { CELESTIAL_SWIRL }, TINY[4] = { CELESTIAL_TINY },
                       ROCK[4][4] = { { CELESTIAL_ROCK0 }, { CELESTIAL_ROCK1 }, { CELESTIAL_ROCK2 }, { CELESTIAL_ROCK3 } };
    float n = 1 - day;
    float far = 0.94f - 0.12f * day;                                              // far things pale a little in the daylight
    // far galaxies, then the great one over the cave
    putGalaxy(p, SWIRL, 292, 47, 6.0f, 0.75f, 30, -skyLoop(frame, 14400) * 2 * PI, 0.75f * far);
    putGalaxy(p, SWIRL, 62, 52, 4.4f, 0.5f, -35, skyLoop(frame, 14400) * 2 * PI, 0.65f * far);
    putGalaxy(p, SWIRL, 182, 40, 5.0f, 0.6f, 12, 1 + skyLoop(frame, 18000) * 2 * PI, 0.7f * far);
    putGalaxy(p, GALAXY, 17, 25, 34, 0.42f, 20, -skyLoop(frame, 21600) * 2 * PI, far);
    put(p, TINY, 122, 45, 4.6f, 4.6f, 0, NULL, far);
    put(p, TINY, 342, 53, 3.6f, 3.6f, -40, NULL, far * 0.9f);
    // the sun and the moon, on the path they have in every world
    for (int k = 0; k < 2; k++) {
        float az, el;
        if (!worldSkyOrb(k, &az, &el)) continue;
        const float gold[3] = { 1, 1 - 0.28f * warm, 1 - 0.30f * warm };
        if (k == 0) put(p, SUN, az, el, 27 + 5 * warm, 27 + 5 * warm, skyLoop(frame, 21600) * 360, gold, 1);
        else        put(p, MOON, az, el, 12.5f, 12.5f, 0, NULL, 1);
    }
    put(p, HOLE, 101, 23, 33, 22.7f, 5 + 2.5f * sinf(skyLoop(frame, 3600) * 2 * PI), NULL, 0.97f);
    put(p, EMBER, 150, 27, 10, 10, 0, NULL, far + 0.06f);
    put(p, ICE, 320, 23, 13, 13, 0, NULL, far + 0.06f);
    // the ringed giant, and the asteroids that stream past it
    for (int i = 0; i < 40; i++) {
        unsigned h = 900u + (unsigned)i * 7u;
        if (i == 20) put(p, GIANT, 228, 23, 42, 28.6f, 0, NULL, far + 0.06f);     // (half of them pass behind it)
        float t = wrap01(cr(h) + skyLoop(frame, 21600 + i * 97)), az = 176 + t * 128, lane = cr(h + 1) - 0.5f;
        float el = 22 + 8 * sinf((az - 176) * 0.049f) + lane * (6 + 5 * cr(h + 2));
        float sz = (i < 20 ? 0.8f : 1.1f) + cr(h + 3) * cr(h + 3) * (i < 20 ? 1.4f : 2.6f);
        put(p, ROCK[i & 3], az, el, sz, sz, cr(h + 4) * 360 + skyLoop(frame, 1800 + i * 40) * (i & 1 ? 360 : -360), NULL, far * skyEase(0, 0.08f, t) * skyEase(1, 0.92f, t));
    }
    shootingStars(p, frame, 6, 0.75f + 0.25f * n);
    static const float TAIL[3][3] = { { 1, 0.72f, 0.95f }, { 0.7f, 0.86f, 1 }, { 0.95f, 0.8f, 1 } };
    // three comets crossing the sky, slow and long
    for (int c = 0; c < 3; c++) {
        int per = 2100 + c * 760, f = frame + c * 900, t = f % per;
        float k = (float)t / 1500;
        if (k >= 1) continue;
        unsigned h = skyHash((unsigned)(f / per) * 53u + 7u + (unsigned)c);
        float dir = h & 1 ? 1 : -1, az = (h >> 4) % 360 + dir * k * 95, el = 30 + (h >> 14) % 14 + 9 * sinf(k * PI);
        putTail(p, az, el, dir * 95, 9 * PI * cosf(k * PI), 24, 5.2f, TAIL[(h >> 20) % 3], skyEase(0, 0.12f, k) * skyEase(1, 0.86f, k));
    }
}

// ---- Haven ----
// The light on the painted clouds, for the ones that drift in front of them
static void cloudTint(const WorldSkyLook* l, float up, float out[3]) {
    for (int i = 0; i < 3; i++) out[i] = sky01(l->lit[i] * up + l->shade[i] * l->mid[i] + l->cast[3] * (l->cast[i] - 0.5f));
}
static void haven(Pen* p, const WorldSkyLook* l, int frame, float day, float warm) {
    static const short SUN[4] = { SKY_SUN }, MOON[4] = { SKY_MOON }, ORB[4] = { SKY_ORB }, RAINBOW[4] = { HAVEN_RAINBOW },
                       CLOUD[4][4] = { { HAVEN_CLOUD0 }, { HAVEN_CLOUD1 }, { HAVEN_CLOUD2 }, { HAVEN_CLOUD3 } },
                       BALLOON[4][4] = { { HAVEN_BALLOON0 }, { HAVEN_BALLOON1 }, { HAVEN_BALLOON2 }, { HAVEN_BALLOON3 } },
                       BIRD[3][4] = { { HAVEN_BIRD0 }, { HAVEN_BIRD1 }, { HAVEN_BIRD2 } }, EAGLE[3][4] = { { HAVEN_EAGLE0 }, { HAVEN_EAGLE1 }, { HAVEN_EAGLE2 } };
    static const float ONE[3] = { 1, 1, 1 }, FIRE[3] = { 1, 0.72f, 0.34f };
    float n = 1 - day, az, el, tint[3];
    if (worldSkyOrb(0, &az, &el)) {
        const float gold[3] = { 1, 1 - 0.24f * warm, 1 - 0.52f * warm };
        put(p, SUN, az, el, 25 + 7 * warm, 25 + 7 * warm, 15 * wave(frame, 5400, 0), gold, 1);
        // a rainbow over the morning's dew, always opposite the sun
        if (az < 0) putRing(p, RAINBOW, az + 180, -el, 42, 3.4f, 24 + el * 0.4f, 156 - el * 0.4f, 18, ONE, 0.42f * day * (1 - warm) * skyEase(39, 25, el));
    }
    if (worldSkyOrb(1, &az, &el)) put(p, MOON, az, el, 12.5f, 12.5f, 0, NULL, 0.35f + 0.65f * n);
    if (n > 0.3f) shootingStars(p, frame, 3, n);
    // far balloons drift past between the clouds, their burners glowing in the dark
    static const struct { short pic, round; float az, el, h; } FLY[6] = { { 0, 27000, 38, 21, 13 }, { 1, 32000, 118, 27, 9 }, { 2, 29000, 171, 18, 15 }, { 3, 31000, 236, 30, 10 }, { 0, 32500, 288, 22, 8 }, { 2, 30000, 336, 33, 7 } };
    static const Bank FAR_ONES[4] = { { 1, 20, 16, 26, 61000 }, { 2, 140, 21, 22, 52000 }, { 3, 205, 34, 26, 45000 }, { 0, 300, 18, 30, 57000 } };
    static const Bank NEAR_ONES[3] = { { 2, 80, 30, 27, 36000 }, { 3, 250, 42, 32, 30000 }, { 1, 190, 24, 30, 39000 } };
    cloudTint(l, 1, tint);
    banks(p, CLOUD, FAR_ONES, 4, frame, tint, 1);
    float lamp[3];
    for (int i = 0; i < 3; i++) lamp[i] = sky01(l->ridge[i] * 1.05f + 0.10f);
    for (int i = 0; i < 6; i++) {
        float a = FLY[i].az + 360 * skyLoop(frame, FLY[i].round), e = FLY[i].el + 1.2f * wave(frame, 1500, i * 0.17f), h = FLY[i].h;
        put(p, BALLOON[FLY[i].pic], a, e, h * 40 / 56, h, 3 * wave(frame, 900, i * 0.31f), lamp, 1);
        int burn = (frame + i * 137) % 420;
        float fire = burn < 70 ? skyEase(0, 8, burn) * skyEase(70, 50, burn) : 0;
        put(p, ORB, a, e - h * 0.22f, h * 0.8f, h * 0.8f, 0, FIRE, fire * (0.30f + 0.55f * n));
    }
    banks(p, CLOUD, NEAR_ONES, 3, frame, tint, 1);
    if (day > 0.25f) {
        float k = skyEase(0.25f, 0.5f, day), dark[3] = { 0.5f + 0.5f * day, 0.5f + 0.4f * day, 0.6f + 0.3f * day };
        flock(p, BIRD, 7, 30 + 360 * skyLoop(frame, 5400), 23 + 4 * wave(frame, 1700, 0), 1, 2.6f, 7, frame, dark, k);
        flock(p, BIRD, 5, 200 - 360 * skyLoop(frame, 6900), 30 + 5 * wave(frame, 2100, 0.4f), -1, 2.1f, 8, frame, dark, k);
        // an eagle circling over the cliff: mostly gliding, now and then a few beats
        float a = 2 * PI * skyLoop(frame, 1100);
        put(p, EAGLE[(frame / 9) % 40 < 6 ? (frame / 9) % 3 : 1], -34 + 15 * sinf(a), 34 + 5 * cosf(a), cosf(a) > 0 ? 7.5f : -7.5f, 3.8f, -16 * sinf(a) * (cosf(a) > 0 ? 1 : -1), dark, k);
    }
}
// Market Day: more balloons lift off, and fireworks pop above them
static void marketDay(Pen* p, const WorldSkyLook* l, float s, int frame, float n) {
    static const short BALLOON[4][4] = { { HAVEN_BALLOON0 }, { HAVEN_BALLOON1 }, { HAVEN_BALLOON2 }, { HAVEN_BALLOON3 } }, BURST[4] = { HAVEN_BURST }, ORB[4] = { SKY_ORB };
    static const float COL[6][3] = { { 1, 0.42f, 0.36f }, { 1, 0.82f, 0.36f }, { 0.44f, 0.74f, 1 }, { 0.52f, 1, 0.56f }, { 1, 0.56f, 0.86f }, { 0.74f, 0.58f, 1 } };
    float lamp[3];
    for (int i = 0; i < 3; i++) lamp[i] = sky01(l->ridge[i] + 0.25f * n);
    for (int i = 0; i < 9; i++) {
        float h = 11 + 8 * cr(47u + (unsigned)i), el = 15 + 24 * cr(147u + (unsigned)i) - (1 - s) * 32;      // they lift off as the market opens
        put(p, BALLOON[i & 3], i * 40.0f + 18 * cr(247u + (unsigned)i) + 360 * skyLoop(frame, 30000), el + 1.2f * wave(frame, 520, i * 0.16f), h * 40 / 56, h, 3 * wave(frame, 700, i * 0.27f), lamp, skyEase(2, 6, el));
    }
    for (int i = 0; i < 9; i++) {                                                 // a rocket, then a burst that opens and droops
        int per = 190 + i * 23, tt = frame + i * 101, t = tt % per;
        unsigned q = skyHash((unsigned)(tt / per) * 31u + (unsigned)i * 7u);
        float az = i * 40.0f + q % 30, el = 26 + (q >> 8) % 22;
        const float* c = COL[(q >> 14) % 6];
        if (t < 34) putTail(p, az, 4 + (el - 4) * t / 34.0f, 0, 1, 7, 1.6f, COL[1], s);
        else if (t < 104) {
            float f = (t - 34) / 70.0f, r = 24 * sqrtf(f), k = (1 - f) * (1 - f * 0.4f) * s;
            put(p, BURST, az, el - 6 * f * f, r, r, (q >> 5) % 90, c, k);
            put(p, BURST, az, el - 7 * f * f, r * 0.6f, r * 0.6f, 40 + (q >> 5) % 90, COL[(q >> 20) % 6], k);
            put(p, ORB, az, el, 17 * (1 - f), 17 * (1 - f), 0, c, k * (t < 44 ? 1 : 0.3f));
        }
    }
}

// ---- Crimson ----
static void crimson(Pen* p, const WorldSkyLook* l, int frame, float day, float warm) {
    static const short SUN[4] = { SKY_SUN }, MOON[4] = { SKY_MOON }, ORB[4] = { SKY_ORB }, DOT[4] = { SKY_DOT }, FLARE[4] = { SKY_FLARE }, PLUME[4] = { CRIMSON_PLUME },
                       ASH[3][4] = { { CRIMSON_ASH0 }, { CRIMSON_ASH1 }, { CRIMSON_ASH2 } }, FOUNT[3][4] = { { CRIMSON_FOUNT0 }, { CRIMSON_FOUNT1 }, { CRIMSON_FOUNT2 } },
                       BOLT[2][4] = { { CRIMSON_BOLT0 }, { CRIMSON_BOLT1 } }, BAT[3][4] = { { CRIMSON_BAT0 }, { CRIMSON_BAT1 }, { CRIMSON_BAT2 } },
                       DRAGON[3][4] = { { CRIMSON_DRAGON0 }, { CRIMSON_DRAGON1 }, { CRIMSON_DRAGON2 } };
    static const float LAVA[3] = { 1, 0.50f, 0.16f }, HOT[3] = { 1, 0.74f, 0.36f }, PALE[3] = { 1, 0.86f, 0.80f }, CRATER[CRIMSON_CRATERS][2] = { CRIMSON_CRATER_AT };
    float n = 1 - day, az, el, near, smoke[3], tint[3];
    if (worldSkyOrb(0, &az, &el)) put(p, SUN, az, el, 24 + 5 * warm, 24 + 5 * warm, 0, NULL, 1);
    if (worldSkyOrb(1, &az, &el)) put(p, MOON, az, el, 17, 17, 0, NULL, 0.3f + 0.7f * n);
    if (n > 0.3f) shootingStars(p, frame, 2, 0.8f * n);
    for (int i = 0; i < 3; i++) { smoke[i] = sky01(l->ridge[i] * 1.05f); tint[i] = sky01(l->ridge[i] * (0.9f + 0.1f * day)); }
    // smoke rolls out of the volcanoes, lightning in it, and lava spouts from them
    for (int v = 0; v < CRIMSON_CRATERS; v++) {
        ridgeSpot(p, CRATER[v][0], CRATER[v][1], &az, &el, &near);
        if (!inView(p, az, el, 60)) continue;
        for (int i = 0; i < 3; i++) {
            float t = wrap01(skyLoop(frame, 1300) + i / 3.0f + v * 0.11f), w = (9 + 11 * t) * near, up = 19 * powf(t, 0.75f) * near;
            put(p, PLUME, az + 7 * t * t * near, el + up, w, w * 0.9f, (i & 1 ? 14 : -20) + 50 * t, smoke, 0.92f * skyEase(0, 0.12f, t) * skyEase(1, 0.55f, t));
        }
        int f = (frame + v * 331) % 700, flash = (frame + v * 197) % 410;
        float burst = f < 220 ? skyEase(0, 20, f) * skyEase(220, 150, f) : 0, h = (6 + 7 * burst) * near;
        if (flash < 9 && flash % 4 < 3) {
            put(p, FLARE, az + 2, el + 11 * near, 24, 24, 0, PALE, 0.55f);
            put(p, BOLT[(frame / 410 + v) & 1], az + 2 + flash / 4, el + 9 * near, 5 * near, 12 * near, 0, PALE, 1);
        }
        put(p, ORB, az, el + 0.5f, (14 + 8 * burst) * near, (10 + 7 * burst) * near, 0, LAVA, 0.60f + 0.25f * burst + 0.12f * wave(frame, 130, v * 0.3f));
        put(p, FOUNT[(frame / 6 + v) % 3], az, el + h * 0.40f, h * 0.75f * (frame / 18 & 1 ? -1 : 1), h, 0, NULL, 0.35f + 0.65f * burst);
        for (int i = 0; i < 5 && burst > 0.1f; i++) {                             // lava bombs
            float t = wrap01(f / 74.0f + i * 0.2f), dir = cr((unsigned)(v * 9 + i)) * 2 - 1;
            put(p, DOT, az + dir * 11 * t * near, el + (3 + (15 + 5 * cr((unsigned)i + 3u)) * t - 21 * t * t) * near, 1.9f * near, 1.9f * near, 0, HOT, burst * (1 - t * 0.6f));
        }
    }
    static const Bank SMOKE[4] = { { 0, 25, 26, 34, 41000 }, { 2, 118, 31, 26, 34000 }, { 1, 196, 22, 27, 47000 }, { 0, 290, 29, -31, 38000 } };
    cloudTint(l, 1, tint);
    for (int i = 0; i < 3; i++) tint[i] = sky01(0.25f + 0.75f * l->lit[i] / (l->lit[0] + 0.05f)) * (0.55f + 0.45f * day);
    banks(p, ASH, SMOKE, 4, frame, tint, 1);
    // two dragons on their rounds, and bats
    const float dark[3] = { 0.55f + 0.45f * day, 0.5f + 0.5f * day, 0.6f + 0.4f * day };
    for (int i = 0; i < 2; i++) {
        static const int FLAP[4] = { 0, 1, 2, 1 };
        float a = 2 * PI * wrap01(skyLoop(frame, 2300 + i * 700) + i * 0.4f), dir = cosf(a) > 0 ? 1 : -1, w = (i ? 9 : 13) + 2 * sinf(a);
        put(p, DRAGON[FLAP[frame / 9 & 3]], (i ? 214 : 32) + 34 * sinf(a), (i ? 31 : 27) + 5 * sinf(2 * a) + 0.5f * wave(frame, 36, 0), dir * w, w * 0.75f, -9 * sinf(a) * dir, dark, 1);
    }
    for (int i = 0; i < 8; i++) {
        static const int FLAP[4] = { 0, 1, 2, 1 };
        put(p, BAT[FLAP[(frame / 4 + i) & 3]], i * 45.0f + 360 * skyLoop(frame, 2400 + i % 3 * 500), 14 + i % 4 * 5 + 3 * wave(frame, 90 + i * 7, i * 0.2f), 2.9f, 1.95f, 0, dark, 1);
    }
    for (int i = 0; i < 22; i++) {                                                // embers carried up high
        unsigned h = 700u + (unsigned)i * 5u;
        float t = wrap01(skyLoop(frame, 900 + i * 40) + cr(h));
        put(p, DOT, cr(h + 1) * 360 + 30 * t, 5 + 42 * t + 1.5f * wave(frame, 200, cr(h + 2)), 1.0f, 1.0f, 0, HOT, skyEase(0, 0.1f, t) * (1 - t));
    }
}
// Ember Storm: smoke banks roll over the town, and embers stream up and across
static void emberStorm(Pen* p, float s, int frame) {
    static const short ASH[3][4] = { { CRIMSON_ASH0 }, { CRIMSON_ASH1 }, { CRIMSON_ASH2 } }, ORB[4] = { SKY_ORB };
    static const float FIRE[3] = { 1, 0.45f, 0.13f }, BANK[3] = { 1, 0.62f, 0.5f }, HOT[3] = { 1, 0.66f, 0.26f };
    float facing = -p->yaw / SKY_DEG;
    for (int i = 0; i < 9; i++) {                                                 // firelight flickering behind the mountains
        float az = i * 40.0f;
        put(p, ORB, az, 9, 46, 26, 0, FIRE, 0.42f * s * (0.8f + 0.2f * sinf(frame * 0.09f + i * 2) * sinf(frame * 0.041f + i)));
    }
    for (int i = 0; i < 9; i++)
        put(p, ASH[i % 3], i * 40.0f + 20 * cr(61u + (unsigned)i) + 360 * skyLoop(frame, 10500), 17 + 24 * cr(161u + (unsigned)i), i & 1 ? 32 : -36, 13, 0, BANK, 0.9f * s);
    for (int i = 0; i < 44; i++) {
        unsigned h = skyHash((unsigned)i * 37u + 5u);
        float t = wrap01(skyLoop(frame, 330 + (int)(h % 9) * 24) + cr(h)), az = facing - 60 + fmodf((h % 1200) / 10.0f + t * 72 - facing + 72000.0f, 120.0f);
        putTail(p, az, 3 + t * 50 + 2 * sinf(t * 22 + i), 1.5f, 1, i % 5 ? 3.6f : 6, i % 5 ? 1.0f : 1.7f, HOT, s * skyEase(0, 0.06f, t) * skyEase(1, 0.7f, t));
    }
}

// ---- Frost ----
static void frost(Pen* p, const WorldSkyLook* l, int frame, float day, float warm) {
    static const short SUN[4] = { SKY_SUN }, MOON[4] = { SKY_MOON }, ORB[4] = { SKY_ORB }, SPARK[4] = { SKY_SPARK }, HALO[4] = { FROST_HALO }, PILLAR[4] = { FROST_PILLAR }, DRIFT[4] = { FROST_DRIFT },
                       CLOUD[3][4] = { { FROST_CLOUD0 }, { FROST_CLOUD1 }, { FROST_CLOUD2 } }, GOOSE[3][4] = { { FROST_GOOSE0 }, { FROST_GOOSE1 }, { FROST_GOOSE2 } },
                       OWL[3][4] = { { FROST_OWL0 }, { FROST_OWL1 }, { FROST_OWL2 } };
    static const float ONE[3] = { 1, 1, 1 }, DOG[3] = { 1, 0.86f, 0.66f }, MIST[3] = { 0.66f, 0.84f, 1 }, PEAK[FROST_PEAKS][2] = { FROST_PEAK_AT };
    float n = 1 - day, az, el, near, tint[3];
    if (worldSkyOrb(0, &az, &el)) {
        const float gold[3] = { 1, 1 - 0.20f * warm, 1 - 0.30f * warm };
        put(p, SUN, az, el, 22, 22, 0, gold, 1);
        putRing(p, HALO, az, el, 22, 3.4f, 0, 360, 26, gold, 0.50f * day);        // ice in the air: a halo, two mock suns, a pillar
        for (int sd = -1; sd <= 1; sd += 2) {
            float x = az + sd * 22 / cosf(el * SKY_DEG);
            put(p, ORB, x, el, 9, 6.5f, 0, DOG, 0.95f * day);
            put(p, SPARK, x, el, 7, 4, 0, ONE, 0.7f * day);
        }
        put(p, PILLAR, az, el, 5, 38, 0, gold, 0.55f * day);
    }
    if (worldSkyOrb(1, &az, &el)) {
        put(p, MOON, az, el, 12.5f, 12.5f, 0, NULL, 0.35f + 0.65f * n);
        putRing(p, HALO, az, el, 11, 2.6f, 0, 360, 18, MIST, 0.55f * n);
    }
    if (n > 0.3f) shootingStars(p, frame, 3, n);
    // snow blown off the highest peaks
    for (int i = 0; i < FROST_PEAKS; i++) {
        ridgeSpot(p, PEAK[i][0], PEAK[i][1], &az, &el, &near);
        for (int j = 0; j < 2; j++) {
            float t = wrap01(skyLoop(frame, 620) + j * 0.5f + i * 0.21f);
            float k = sinf(t * PI), white[3] = { l->ridge[0], l->ridge[1], l->ridge[2] };
            put(p, DRIFT, az + (3.5f + 4 * t) * near, el + (0.3f + 1.2f * t) * near, (9 + 5 * t) * near, (3.2f + 2 * t) * near, 0, white, 0.8f * k);
        }
    }
    static const Bank FAR_ONES[6] = { { 0, 15, 17, 32, 66000 }, { 1, 88, 27, 27, 52000 }, { 2, 150, 19, 24, 60000 }, { 1, 214, 33, -30, 47000 }, { 0, 268, 21, -29, 57000 }, { 2, 326, 31, 24, 50000 } };
    cloudTint(l, 1, tint);
    banks(p, CLOUD, FAR_ONES, 6, frame, tint, 1);
    if (day > 0.25f) {
        float k = skyEase(0.25f, 0.5f, day);
        flock(p, GOOSE, 9, 360 * skyLoop(frame, 6000), 25 + 4 * wave(frame, 1900, 0), 1, 3.3f, 9, frame, tint, k);
        flock(p, GOOSE, 7, 170 + 360 * skyLoop(frame, 7300), 33 + 4 * wave(frame, 2300, 0.3f), 1, 2.6f, 9, frame, tint, k);
    }
    // a snowy owl on silent wings, day and night
    static const int FLAP[4] = { 0, 1, 2, 1 };
    float a = 2 * PI * skyLoop(frame, 1900), dir = cosf(a) > 0 ? 1 : -1, white[3] = { sky01(l->ridge[0] * 1.2f), sky01(l->ridge[1] * 1.2f), sky01(l->ridge[2] * 1.1f) };
    put(p, OWL[(frame / 10) % 30 < 12 ? FLAP[frame / 10 & 3] : 1], 200 + 48 * sinf(a), 26 + 6 * sinf(2 * a), dir * 7.5f, 5.0f, -10 * sinf(a) * dir, white, 1);
}
// Aurora Night: tall curtains of light, folding, all the way round (the sky itself is dark, whatever the hour)
static void auroraNight(Pen* p, float s, int frame) {
    static const short RAY[4] = { FROST_RAY };
    static const float COL[2][3] = { { 0.70f, 1, 0.74f }, { 0.96f, 0.80f, 1 } };
    const short inner[4] = { RAY[0] + 2, RAY[1], RAY[2] - 4, RAY[3] };            // (nothing from beside the picture in the joints)
    float az0 = floorf(-p->yaw / SKY_DEG / 4) * 4;
    for (int c = 0; c < 2; c++)
        for (int k = -15; k <= 15; k++) {                                         // each strip leans against the next, so the hem is one line
            float at[2][4];                                                       // its two edges: az, the hem, the top, how bright
            for (int e = 0; e < 2; e++) {
                float az = az0 + (k + e) * 4, w = az * SKY_DEG, ray = 0.58f + 0.26f * sinf(18 * w + 2 * PI * skyLoop(frame, 260) + c) + 0.16f * sinf(43 * w - 2 * PI * skyLoop(frame, 190));
                at[e][0] = az;
                at[e][1] = 17 + c * 13 + 5 * sinf(3 * w + 2 * PI * skyLoop(frame, 900 + c * 300) + c * 2) + 2.4f * sinf(8 * w - 2 * PI * skyLoop(frame, 700) + c);
                at[e][2] = at[e][1] + 17 + 8 * ray;
                at[e][3] = ray;
            }
            int first = p->n;
            put(p, inner, at[0][0] + 2, 0, 4.3f, 2, 0, COL[c], 1);
            if (p->n == first) continue;
            SkyVtx* q = &p->v[first * 4];                                         // (put only picked the picture and the color)
            for (int j = 0; j < 4; j++) {
                const float* a = at[j == 1 || j == 2];
                float d[3];
                skyDir(a[0], j < 2 ? a[2] : a[1], d);
                for (int m = 0; m < 3; m++) { q[j].p[m] = d[m] * SKY_FAR; q[j].c[m] = (unsigned char)(q[j].c[m] * sky01(s * a[3] * 0.9f)); }
                q[j].c[3] = 0;
            }
        }
}

// ---- Fungal ----
static void fungal(Pen* p, const WorldSkyLook* l, int frame, float day, float warm) {
    static const short SUN[4] = { SKY_SUN }, MOON[4] = { SKY_MOON }, ORB[4] = { SKY_ORB }, MIST[2][4] = { { FUNGAL_MIST0 }, { FUNGAL_MIST1 } }, POD[2][4] = { { FUNGAL_POD0 }, { FUNGAL_POD1 } },
                       JELLY[3][4] = { { FUNGAL_JELLY0 }, { FUNGAL_JELLY1 }, { FUNGAL_JELLY2 } }, MOTH[3][4] = { { FUNGAL_MOTH0 }, { FUNGAL_MOTH1 }, { FUNGAL_MOTH2 } }, CAP[4] = { FUNGAL_CAP };
    static const float GLOW[4][3] = { { 0.55f, 1, 0.72f }, { 1, 0.58f, 0.92f }, { 0.95f, 1, 0.55f }, { 0.47f, 0.90f, 1 } };
    static const float JCOL[3][3] = { { 0.62f, 1, 0.92f }, { 1, 0.72f, 1 }, { 1, 0.92f, 0.62f } };
    float n = 1 - day, az, el, tint[3], lit[3];
    if (worldSkyOrb(0, &az, &el)) put(p, SUN, az, el, 25 + 5 * warm, 25 + 5 * warm, 12 * wave(frame, 6000, 0), NULL, 1);
    if (worldSkyOrb(1, &az, &el)) put(p, MOON, az, el, 15, 15, 0, NULL, 0.35f + 0.65f * n);
    if (n > 0.3f) shootingStars(p, frame, 2, 0.8f * n);
    cloudTint(l, 1, tint);
    for (int i = 0; i < 3; i++) lit[i] = sky01(l->ridge[i] * 0.85f + 0.30f * n + 0.12f);
    static const Bank FAR_ONES[3] = { { 0, 60, 16, 32, 60000 }, { 1, 170, 24, 27, 48000 }, { 0, 285, 19, -31, 54000 } }, NEAR_ONES[1] = { { 1, 225, 34, -28, 33000 } };
    banks(p, MIST, FAR_ONES, 3, frame, tint, 1);
    // floating mushrooms, spore pods on their parachutes, jellyfish pulsing along
    static const struct { float az, el, w; } FLOAT_AT[4] = { { 46, 33, 15 }, { 142, 27, 12 }, { 233, 38, 17 }, { 318, 29, 11 } };
    for (int i = 0; i < 4; i++) {
        float e = FLOAT_AT[i].el + 1.0f * wave(frame, 1400, i * 0.3f), w = FLOAT_AT[i].w, a = FLOAT_AT[i].az + 360 * skyLoop(frame, 150000);
        put(p, ORB, a, e - w * 0.05f, w * 1.5f, w * 1.1f, 0, GLOW[i], 0.35f * n * (0.8f + 0.2f * wave(frame, 300, i * 0.2f)));
        put(p, CAP, a, e, i & 1 ? -w : w, w * 0.75f, 2 * wave(frame, 1100, i * 0.4f), lit, 1);
    }
    for (int i = 0; i < 9; i++) {
        float t = wrap01(skyLoop(frame, 5200 + i * 300) + cr(300u + (unsigned)i)), h = 5.5f + 5 * cr(320u + (unsigned)i);
        put(p, POD[i & 1], i * 40.0f + 25 * cr(340u + (unsigned)i) + 40 * t, 47 - 42 * t, h * 40 / 56, h, 9 * wave(frame, 420, i * 0.37f), lit, skyEase(0, 0.1f, t) * skyEase(1, 0.88f, t));
    }
    for (int i = 0; i < 7; i++) {
        static const int BEAT[6] = { 0, 1, 2, 2, 1, 0 };
        int b = (frame / 11 + i * 2) % 6;
        float h = 8 + 6 * cr(360u + (unsigned)i), a = i * 51.4f + 360 * skyLoop(frame, 21000 + i % 3 * 4000), e = 15 + i % 3 * 8 + 2.5f * wave(frame, 520 + i * 30, i * 0.4f);
        put(p, ORB, a, e + h * 0.15f, h * 1.1f, h * 1.0f, 0, JCOL[i % 3], 0.38f * n);
        put(p, JELLY[BEAT[b]], a, e, h * 48 / 72, h, 8 * wave(frame, 800, i * 0.3f), JCOL[i % 3], 0.80f + 0.20f * n);
    }
    banks(p, MIST, NEAR_ONES, 1, frame, tint, 0.9f);
    for (int i = 0; i < 6; i++) {
        static const int FLAP[4] = { 0, 1, 2, 1 };
        put(p, MOTH[FLAP[(frame / 5 + i) & 3]], i * 60.0f + 360 * skyLoop(frame, 4200 + i % 3 * 900), 16 + i % 3 * 7 + 3.5f * wave(frame, 210 + i * 17, i * 0.3f), 3.4f, 2.27f, 10 * wave(frame, 160, i * 0.2f), lit, 1);
    }
    for (int i = 0; i < 26; i++) {                                                // lights rising out of the forest
        unsigned h = 800u + (unsigned)i * 5u;
        float t = wrap01(skyLoop(frame, 1500 + i * 60) + cr(h)), z = 1.3f + 1.2f * cr(h + 2);
        put(p, ORB, cr(h + 1) * 360 + 4 * sinf(t * 12 + i), 5 + 46 * t, z, z, 0, GLOW[i & 3], (0.65f + 0.35f * n) * skyEase(0, 0.1f, t) * (1 - t));
    }
}
// Spore Bloom: soft clouds of light drift by, and strings of spores rise everywhere
static void sporeBloom(Pen* p, float s, int frame, float n) {
    static const short PUFF[4] = { FUNGAL_PUFF }, ORB[4] = { SKY_ORB };
    static const float GLOW[4][3] = { { 0.55f, 1, 0.70f }, { 1, 0.59f, 0.90f }, { 0.94f, 0.98f, 0.55f }, { 0.47f, 0.90f, 1 } };
    for (int i = 0; i < 11; i++) {
        float w = 15 + 9 * cr(71u + (unsigned)i), k = (0.8f + 0.2f * wave(frame, 180, i * 0.3f)) * (0.72f + 0.28f * n) * s;
        put(p, PUFF, i * 32.7f + 15 * cr(171u + (unsigned)i) + 360 * skyLoop(frame, 30000), 17 + 26 * cr(271u + (unsigned)i) + 2 * wave(frame, 480, i * 0.2f), w, w, 360 * skyLoop(frame, 2600) * (i & 1 ? 1 : -1), GLOW[i & 3], k);
    }
    for (int i = 0; i < 44; i++) {
        unsigned h = skyHash((unsigned)i * 43u + 3u);
        float t = wrap01(skyLoop(frame, 1100 + (int)(h % 8) * 90) + cr(h)), z = i % 6 ? 1.7f : 3.2f;
        put(p, ORB, (h % 3600) / 10.0f + 5 * sinf(t * 9 + i), 3 + t * 58, z, z, 0, GLOW[(h >> 4) & 3], s * skyEase(0, 0.06f, t) * (1 - t));
    }
}

int worldSkyMoving(int world, SkyVtx* out, const WorldSkyLook* l, const float eye[3], float yaw, int frame) {
    Pen pen = { out, 0, yaw, eye }, *p = &pen;
    float n = worldSkyNight(), day = 1 - n, warm = sceneryWarmth(), s;
    switch (world) {
    case SKY_CRIMSON:   crimson(p, l, frame, day, warm); break;
    case SKY_FROST:     frost(p, l, frame, day, warm); break;
    case SKY_FUNGAL:    fungal(p, l, frame, day, warm); break;
    case SKY_CELESTIAL: celestial(p, frame, day, warm); break;
    default:            haven(p, l, frame, day, warm); break;
    }
    int kind = sceneryTownEvent(&s);
    if (kind == 1 || kind == 2 || kind == 6)        putEvent(p, kind, s, frame, n);
    else if (kind == 3 && world == SKY_CRIMSON)     emberStorm(p, s, frame);
    else if (kind == 4 && world == SKY_FROST)       auroraNight(p, s, frame);
    else if (kind == 5 && world == SKY_FUNGAL)      sporeBloom(p, s, frame, n);
    else if (kind == 7 && world == SKY_HAVEN)       marketDay(p, l, s, frame, n);
    return p->n;
}

// ---- in the air of the town ----
// Three kinds a world, one after the other in the DUST quads
typedef struct {
    short pic[2][4];                    // one of these two each
    int   count;
    float box[3], y0;                   // the box they're in: how big, and how high its floor is
    float size, wobble, far, blink;
    int   per[3], wob;                  // frames to drift one whole box (0 = still, less than 0 = the other way), and to sway and blink
    float c1[3], c2[3];
    float byDay, byNight;               // how many of them there are then
    bool  lit;                          // takes the light of the day, or glows by itself
} Kind;
static const Kind AIR[SKY_WORLDS][WSKY_DUSTS] = {
    {   // Haven: golden pollen, dandelion seeds on the breeze, fireflies at night
        { { { SKY_DOT }, { SKY_DOT } }, 78, { 18.5f, 5.0f, 18.5f }, 0.05f, 0.050f, 0.6f, 12, 0.8f, { 2780, 2100, 4620 }, 360, { 1.0f, 0.92f, 0.58f }, { 1.0f, 1.0f, 0.86f }, 1, 0.15f, false },
        { { { HAVEN_SEED0 }, { HAVEN_SEED1 } }, 50, { 20, 5.0f, 20 }, 0.3f, 0.135f, 1.2f, 13, 0, { 1150, -2600, 4000 }, 520, { 1.0f, 1.0f, 0.96f }, { 1.0f, 0.98f, 0.88f }, 1, 0.35f, true },
        { { { SKY_ORB }, { SKY_ORB } }, 122, { 20, 3.4f, 20 }, 0.05f, 0.115f, 2.2f, 13, 1.0f, { 0, 5200, 0 }, 250, { 0.86f, 1.0f, 0.36f }, { 1.0f, 0.92f, 0.42f }, 0, 1, false },
    },
    {   // Crimson: embers rising off the ground, bigger sparks, flakes of ash
        { { { SKY_DOT }, { SKY_DOT } }, 136, { 18.5f, 6.5f, 18.5f }, 0.02f, 0.070f, 1.0f, 12, 0.7f, { 2000, 620, 4010 }, 150, { 1.0f, 0.52f, 0.14f }, { 1.0f, 0.80f, 0.34f }, 1, 1, false },
        { { { SKY_SPARK }, { SKY_ORB } }, 34, { 18.5f, 6.0f, 18.5f }, 0.02f, 0.150f, 1.4f, 12, 0.8f, { 1620, 480, 3240 }, 110, { 1.0f, 0.44f, 0.12f }, { 1.0f, 0.70f, 0.30f }, 1, 1, false },
        { { { CRIMSON_FLAKE0 }, { CRIMSON_FLAKE1 } }, 80, { 18.5f, 6.0f, 18.5f }, 0.05f, 0.095f, 1.0f, 12, 0, { 1700, -900, 3700 }, 260, { 0.74f, 0.66f, 0.66f }, { 0.44f, 0.38f, 0.40f }, 1, 1, true },
    },
    {   // Frost: snow, small and near, and glints of ice hanging in the air
        { { { SKY_DOT }, { FROST_FLAKE0 } }, 160, { 18.5f, 6.5f, 18.5f }, 0.02f, 0.072f, 0.7f, 12.5f, 0, { 1540, -560, 2780 }, 300, { 1, 1, 1 }, { 0.80f, 0.88f, 1.0f }, 1, 1, true },
        { { { FROST_FLAKE1 }, { FROST_FLAKE2 } }, 66, { 17, 6.5f, 17 }, 0.02f, 0.150f, 1.0f, 11.5f, 0, { 1310, -680, 2400 }, 380, { 1, 1, 1 }, { 0.84f, 0.92f, 1.0f }, 1, 1, true },
        { { { SKY_SPARK }, { SKY_SPARK } }, 24, { 18.5f, 4.0f, 18.5f }, 0.2f, 0.190f, 0.2f, 12, 1.0f, { 0, -9000, 0 }, 130, { 1.0f, 1.0f, 1.0f }, { 0.70f, 0.92f, 1.0f }, 1, 0.8f, false },
    },
    {   // Fungal: glowing spores rising, soft puffs, tiny lights low over the ground
        { { { SKY_ORB }, { SKY_DOT } }, 118, { 20, 5.5f, 20 }, 0.02f, 0.095f, 1.0f, 13, 0.6f, { 4000, 1300, 6000 }, 330, { 0.50f, 1.0f, 0.66f }, { 1.0f, 0.56f, 0.90f }, 1, 1, false },
        { { { FUNGAL_SPORE0 }, { FUNGAL_SPORE1 } }, 48, { 20, 5.0f, 20 }, 0.3f, 0.140f, 1.5f, 13, 0, { 2000, -3400, 4000 }, 560, { 0.92f, 0.80f, 1.0f }, { 0.84f, 1.0f, 0.84f }, 1, 0.8f, true },
        { { { SKY_DOT }, { SKY_ORB } }, 82, { 20, 1.8f, 20 }, 0.02f, 0.080f, 2.0f, 13, 1.0f, { 0, 2600, 0 }, 240, { 0.40f, 0.96f, 1.0f }, { 0.76f, 1.0f, 0.46f }, 0.35f, 1, false },
    },
    {   // Celestial: fine stardust rising, bigger sparks sinking, slow glowing orbs
        { { { SKY_DOT }, { SKY_DOT } }, 178, { 20, 6.5f, 20 }, 0.05f, 0.075f, 0.5f, 13, 0.65f, { 6920, 2600, 9230 }, 420, { 1.0f, 0.86f, 1.0f }, { 0.62f, 0.80f, 1.0f }, 1, 1, false },
        { { { SKY_SPARK }, { SKY_SPARK } }, 50, { 18.5f, 7.0f, 18.5f }, 0.1f, 0.17f, 0.8f, 12, 0.65f, { 4010, -2100, 5400 }, 300, { 1.0f, 0.70f, 0.96f }, { 0.80f, 0.74f, 1.0f }, 1, 1, false },
        { { { SKY_ORB }, { SKY_ORB } }, 22, { 21.5f, 5.0f, 21.5f }, 0.5f, 0.22f, 1.6f, 14, 0.65f, { 0, 0, 0 }, 700, { 0.86f, 0.58f, 1.0f }, { 0.55f, 0.72f, 1.0f }, 1, 1, false },
    },
};
static const Kind* airOf(int world) { return AIR[world < 0 || world >= SKY_WORLDS ? 0 : world]; }
void skyThingsDust(int world, SkyVtx* q) {
    const Kind* k = airOf(world);
    int left = k->count, at = 0;
    for (int i = 0; i < WSKY_Q_DUST; i++, left--) {
        while (!left && at < WSKY_DUSTS - 1) { k++; at++; left = k->count; }
        unsigned h = 31000u + (unsigned)i * 13u;
        const short* r = k->pic[i & 1];
        int half = (int)(127 * (0.55f + 0.45f * cr(h + 3)));
        for (int c = 0; c < 4; c++, q++) {
            bool right = c == 1 || c == 2, up = c < 2;
            for (int a = 0; a < 3; a++) q->p[a] = cr(h + (unsigned)a);
            q->uv[0] = (r[0] + (right ? r[2] : 0)) / (float)SKYART_SHEET_W; q->uv[1] = 1.0f - (r[1] + (up ? 0 : r[3])) / (float)SKYART_SHEET_H;
            q->c[0] = (unsigned char)(128 + (right ? half : -half)); q->c[1] = (unsigned char)(128 + (up ? half : -half));
            q->c[2] = (unsigned char)(skyHash(h + 4) & 255); q->c[3] = (unsigned char)(skyHash(h + 5) & 255);
        }
    }
}
int worldSkyDust(int world, SkyDust out[WSKY_DUSTS], const float eye[3], float yaw, int frame, float keep) {
    const Kind* k = airOf(world);
    float day = sceneryDaylight(), warm = sceneryWarmth();
    const float light[3] = { 0.60f + 0.40f * day, 0.64f + (0.36f - 0.12f * warm) * day, 0.84f + (0.16f - 0.18f * warm) * day };
    const float ahead[3] = { -0.38f * sinf(yaw), 0, -0.38f * cosf(yaw) };            // the box is mostly in front of you: no motes wasted behind
    int first = 0, n = 0;
    for (int i = 0; i < WSKY_DUSTS; i++, first += k->count, k++) {
        float there = k->byNight + (k->byDay - k->byNight) * day;
        int count = (int)(k->count * sky01(keep) * there + 0.5f);
        if (!count) continue;
        SkyDust* d = &out[n++];
        d->first = first; d->count = count;
        for (int a = 0; a < 3; a++) {
            int per = k->per[a] < 0 ? -k->per[a] : k->per[a];
            float drift = per ? skyLoop(frame, per) * (k->per[a] < 0 ? -1 : 1) : 0;
            d->box[a] = k->box[a];
            if (a == 1) { d->off[a] = wrap01(drift); d->org[a] = k->y0 - eye[1]; }
            else        { d->off[a] = wrap01(drift - eye[a] / k->box[a] - ahead[a] + 0.5f); d->org[a] = (ahead[a] - 0.5f) * k->box[a]; }
            d->c1[a] = k->c1[a] * (k->lit ? light[a] : 1); d->c2[a] = k->c2[a] * (k->lit ? light[a] : 1);
        }
        d->clock = skyLoop(frame, k->wob);
        d->size = k->size; d->wobble = k->wobble; d->blink = k->blink;
        d->floorZ = 0.7f - eye[2];                                                // none in the rock beside the cave
        d->far2 = 1.0f / (k->far * k->far); d->near2 = 1.0f / (0.9f * 0.9f);
    }
    return n;
}
