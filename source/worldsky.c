// The sky of every world: what stands where, and how it's lit. See worldsky.h.
#include "worldsky.h"
#include "cave3d.h"
#include "scenery.h"
#include <math.h>
#include <string.h>
#include <zlib.h>

#define PI 3.14159265f

unsigned skyHash(unsigned n) {
    n = n * 2654435761u + 0x9E3779B9u;
    n ^= n >> 15; n *= 0x85EBCA6Bu; n ^= n >> 13; n *= 0xC2B2AE35u; n ^= n >> 16;
    return n;
}
static float cr(unsigned n) { return (skyHash(n) & 0xFFFF) / 65536.0f; }

// ---- the art ----
const SkyArt* worldSkyArt(int world) {
    static const SkyArt* const ART[SKY_WORLDS] = { &SKYART_HAVEN, &SKYART_CRIMSON, &SKYART_FROST, &SKYART_FUNGAL, &SKYART_CELESTIAL };
    return ART[world < 0 || world >= SKY_WORLDS ? 0 : world];
}
bool worldSkyUnpack(int world, int pic, void (*row)(int y, const uint32_t* px, void* ctx), void* ctx) {
    const SkyPic* p = &worldSkyArt(world)->pic[pic];
    unsigned char in[2048];
    uint32_t line[1024];
    const int bytes = p->pal ? p->w : p->w * 2;         // a color's number per pixel, or its 4 x 4 bits (first half of the row: RG, then BA)
    z_stream z;
    memset(&z, 0, sizeof z);
    z.next_in = (z_const Bytef*)p->z; z.avail_in = (uInt)p->bytes;
    if (inflateInit(&z) != Z_OK) return false;
    bool ok = true;
    for (int y = 0; y < p->h && ok; y++) {
        z.next_out = in; z.avail_out = (uInt)bytes;
        int r = inflate(&z, Z_SYNC_FLUSH);
        ok = (r == Z_OK || r == Z_STREAM_END) && !z.avail_out;
        if (!ok) break;
        if (p->pal) for (int x = 0; x < p->w; x++) line[x] = p->pal[in[x]];
        else        for (int x = 0; x < p->w; x++) {
            uint32_t a = in[x], b = in[p->w + x];
            line[x] = ((a >> 4) << 24 | (a & 15) << 16 | (b >> 4) << 8 | (b & 15)) * 17u;
        }
        row(y, line, ctx);
    }
    inflateEnd(&z);
    return ok;
}

// ---- directions ----
// Same as scenery.c's skyAt
void skyDir(float az, float el, float d[3]) {
    float c = cosf(el * SKY_DEG);
    d[0] = sinf(az * SKY_DEG) * c; d[1] = sinf(el * SKY_DEG); d[2] = -cosf(az * SKY_DEG) * c;
}
static void vtx(SkyVtx* v, const float p[3], float r, float u, float t, int c0, int c1, int c2, int c3) {
    for (int i = 0; i < 3; i++) v->p[i] = p[i] * r;
    v->uv[0] = u; v->uv[1] = t;
    v->c[0] = (unsigned char)c0; v->c[1] = (unsigned char)c1; v->c[2] = (unsigned char)c2; v->c[3] = (unsigned char)c3;
}
void skySprite(SkyVtx* q, const short rect[4], const float d[3], float ax, float ay, float bx, float by, const unsigned char c[4]) {
    float l = sqrtf(d[0] * d[0] + d[2] * d[2]) + 1e-6f;
    float side[3] = { -d[2] / l, 0, d[0] / l };
    float up[3] = { -d[0] * d[1] / l, l, -d[2] * d[1] / l };
    static const float K[4][2] = { { -1, 1 }, { 1, 1 }, { 1, -1 }, { -1, -1 } };
    for (int i = 0; i < 4; i++) {
        float x = (K[i][0] * ax + K[i][1] * bx) * SKY_DEG, y = (K[i][0] * ay + K[i][1] * by) * SKY_DEG, p[3];
        for (int k = 0; k < 3; k++) p[k] = d[k] + side[k] * x + up[k] * y;
        float u = rect[0] + (K[i][0] > 0 ? rect[2] : 0), t = rect[1] + (K[i][1] > 0 ? 0 : rect[3]);
        vtx(&q[i], p, SKY_FAR, u / SKYART_SHEET_W, 1.0f - t / SKYART_SHEET_H, c[0], c[1], c[2], c[3]);
    }
}

// ---- what never changes ----
static float clearAt(float el) { return el <= 0 ? 0 : skyEase(-3, 27, el) * 0.97f + 0.03f; }       // the haze thins out as you look up
// Three bands of light go round the sky, crooked so they look like clouds of it
static int driftAt(float az, float el) {
    float p = 3 * az / 360 + el / 70 + 0.22f * sinf((2 * az + 3 * el) * SKY_DEG) + 0.16f * sinf((5 * az - 4 * el) * SKY_DEG + 1);
    return (int)(255 * (p - floorf(p)));
}
static void ring(SkyVtx* q, int step, float el0, float el1, float v0, float v1, int clear0, int clear1) {      // step: quads from one to the next
    const int high0 = (int)(255 * sky01(el0 / 90)), high1 = (int)(255 * sky01(el1 / 90));
    for (int i = 0; i < WSKY_AROUND; i++, q += 4 * step) {
        float a0 = 360.0f * i / WSKY_AROUND, a1 = 360.0f * (i + 1) / WSKY_AROUND, d[3];
        float u0 = (float)i / WSKY_AROUND, u1 = (float)(i + 1) / WSKY_AROUND;
        skyDir(a0, el1, d); vtx(&q[0], d, SKY_FAR, u0, v1, driftAt(a0, el1), high1, 255, clear1);
        skyDir(a1, el1, d); vtx(&q[1], d, SKY_FAR, u1, v1, driftAt(a1, el1), high1, 255, clear1);
        skyDir(a1, el0, d); vtx(&q[2], d, SKY_FAR, u1, v0, driftAt(a1, el0), high0, 255, clear0);
        skyDir(a0, el0, d); vtx(&q[3], d, SKY_FAR, u0, v0, driftAt(a0, el0), high0, 255, clear0);
    }
}
static float skyEl(float t) { return 90.0f * (0.62f * t + 0.38f * t * t); }       // the painting's rows (tools/skyart.py dome_el)

int worldSkyStars(int world) { return world == SKY_CELESTIAL ? WSKY_Q_STARS : worldSkyArt(world)->nStars; }
static short starsTo[2][WSKY_AROUND + 1];
int worldSkyStarsTo(int half, int sector) { return starsTo[half][sector]; }
static void buildStars(int world, SkyVtx* q) {
    static const short SHEET[3][4] = { { SKY_DOT }, { SKY_SPARK }, { SKY_FLARE } };
    static const unsigned char TINT[8][3] = { { 255, 255, 255 }, { 214, 206, 255 }, { 255, 214, 244 }, { 190, 214, 255 }, { 255, 232, 206 }, { 232, 190, 255 }, { 255, 176, 150 }, { 184, 255, 226 } };
    const SkyArt* art = worldSkyArt(world);
    const int half = worldSkyStars(world) / 2;
    memset(q, 0, sizeof *q * 4 * WSKY_Q_STARS);
    for (int part = 0; part < 2; part++) {
        int n = 0;
        for (int sector = 0; sector < WSKY_AROUND; sector++) {                    // in order round the sky
            starsTo[part][sector] = (short)n;
            for (int i = part * half; i < (part + 1) * half; i++) {
                unsigned h = 7000u + (unsigned)i * 11u;
                float az, el, d[3];
                int kind, tint;
                if (world == SKY_CELESTIAL) {                                     // evenly over the sky
                    az = cr(h + 1) * 360; el = asinf(0.05f + 0.93f * cr(h)) / SKY_DEG;
                    kind = i % 28 == 0 ? 2 : i % 5 == 0 ? 1 : 0; tint = (int)(skyHash(h + 3) % 6);
                } else {                                                          // where the painter found room between the clouds
                    const unsigned char* s = art->stars[i];
                    az = (s[0] << 4 | s[1] >> 4) * (360.0f / 4096); el = ((s[1] & 15) << 8 | s[2]) * (90.0f / 4096);
                    kind = s[3] >> 4; tint = s[3] & 7;
                }
                if ((int)(az * WSKY_AROUND / 360) != sector) continue;
                skyDir(az, el, d);
                float w = kind == 2 ? 2.6f + cr(h + 2) * 1.6f : kind == 1 ? 1.15f + cr(h + 2) * 0.7f : 0.55f + cr(h + 2) * 0.5f;
                const unsigned char* t = TINT[tint];
                float k = (kind ? 0.8f : 0.55f + 0.45f * cr(h + 4)) * skyEase(2, 14, el);
                unsigned char c[4] = { (unsigned char)(t[0] * k), (unsigned char)(t[1] * k), (unsigned char)(t[2] * k), (unsigned char)(skyHash(h + 5) & 255) };
                skySprite(&q[(part * half + n++) * 4], SHEET[kind], d, w, 0, 0, w, c);
            }
        }
        starsTo[part][WSKY_AROUND] = (short)n;
    }
}
#define RIDGE_R 95.0f                       // round the middle of town
#define RIDGE_Z 15.0f
static void buildRidge(int world, SkyVtx* q) {
    const float R = RIDGE_R, CX = 0.0f, CZ = RIDGE_Z;
    const float y0 = -R * 0.05f, high = R * 0.485f;
    const SkyArt* art = worldSkyArt(world);
    const int rows = art->pic[SKYART_RIDGE].h;
    const int foot = world == SKY_CELESTIAL ? 178 : 214;                          // how clear it is down in the mist
    for (int i = 0; i < WSKY_Q_RIDGE; i++, q += 4) {
        float u0 = (float)i / WSKY_Q_RIDGE, u1 = (float)(i + 1) / WSKY_Q_RIDGE;
        float x0 = CX + sinf(u0 * 2 * PI) * R, z0 = CZ - cosf(u0 * 2 * PI) * R, x1 = CX + sinf(u1 * 2 * PI) * R, z1 = CZ - cosf(u1 * 2 * PI) * R;
        const float half = 0.5f / rows, t1 = 1 - (float)art->ridgeTop[i] / rows, y1 = y0 + high * t1;
        float p[4][3] = { { x0, y1, z0 }, { x1, y1, z1 }, { x1, y0, z1 }, { x0, y0, z0 } };
        for (int k = 0; k < 4; k++) {
            bool right = k == 1 || k == 2;
            vtx(&q[k], p[k], 1, right ? u1 : u0, k < 2 ? (t1 > 1 - half ? 1 - half : t1) : half, (int)(255 * cr(500u + (unsigned)((i + right) % WSKY_Q_RIDGE))), 255, 255, k < 2 ? foot + (int)((255 - foot) * t1) : foot);
        }
    }
}

void worldSkyStill(int world, SkyVtx* out) {
    static const float T[WSKY_ROWS + 1] = { 0, 0.045f, 0.11f, 0.19f, 0.28f, 0.39f, 0.52f, 0.67f, 0.83f, 1 };
    ring(out, 1, -85, 0, 0.002f, 0.002f, 0, 0);                                // under the horizon: all haze
    out += WSKY_Q_UNDER * 4;
    for (int i = 0; i < WSKY_ROWS; i++) {
        float a = skyEl(T[i]), b = skyEl(T[i + 1]);
        ring(out + i * 4, WSKY_ROWS, a, b, T[i] < 0.002f ? 0.002f : T[i], T[i + 1] > 0.998f ? 0.998f : T[i + 1], (int)(255 * clearAt(a)), (int)(255 * clearAt(b)));
    }
    out += WSKY_AROUND * WSKY_ROWS * 4;
    buildStars(world, out);  out += WSKY_Q_STARS * 4;
    buildRidge(world, out);  out += WSKY_Q_RIDGE * 4;
    skyThingsDust(world, out);
}

int worldSkyArc(int cols, float yaw, float pitch, float turn, const float* from, int* first) {
    // (a little wider than the screen: 3D moves the sky sideways, and stars reach out of their piece)
    const float ty = tanf(C3_FOVY_DEG * SKY_DEG * 0.5f) * 1.06f, tx = ty * (400.0f / 240.0f) * 1.08f;
    float ahead = cosf(pitch) - ty * fabsf(sinf(pitch));                          // how far the screen's corners reach forward
    *first = 0;
    if (ahead < 0.15f) return cols;                                               // looking up: it's all round you
    float half = atan2f(tx, ahead), at[2] = { -yaw - half - turn, -yaw + half - turn };
    if (from)
        for (int i = 0; i < 2; i++) {                                             // where that line of sight meets the ring round the town
            float dx = sinf(at[i]), dz = -cosf(at[i]), x = from[0], z = from[2] - RIDGE_Z;
            float b = x * dx + z * dz, far = -b + sqrtf(fmaxf(b * b + RIDGE_R * RIDGE_R - x * x - z * z, 0));
            float hit = atan2f(x + dx * far, -(z + dz * far));
            at[i] = hit + 2 * PI * floorf((at[i] - hit) / (2 * PI) + 0.5f);       // (the same way round as before)
        }
    const int a = (int)floorf(at[0] / (2 * PI) * cols), n = (int)floorf(at[1] / (2 * PI) * cols) - a + 1;
    if (n >= cols || n <= 0) return cols;
    *first = (a % cols + cols) % cols;
    return n;
}

// ---- how it's lit ----
// Every world by night, by day and right at sunset (and sunrise)
enum { NIGHT, DAY, DUSK };
typedef struct {
    float mid[3][3], top[3][3];         // the open sky over the haze (whose color is scenery.c's, at the horizon)
    float glow[3][3];                   // round the moon, round the sun, round the setting sun
    float lit[3][3], shade[3][3];       // WorldSkyLook
    float light1[3], light2[3];         // the night lights...
    float byDay;                        // ...and how much of them shows by day
    float ridge[3][3];
    int   turn, drift, pulse;           // frames for one round of each
    float driftBy, pulseBy;
    bool  sway;
} Style;
static const Style STYLE[SKY_WORLDS - 1] = {
    {   // Haven: a deep clear blue, white cumulus; gold and rose at sunset; the Milky Way
        { { 0.075f, 0.105f, 0.27f }, { 0.40f, 0.70f, 0.98f }, { 0.86f, 0.50f, 0.56f } }, { { 0.02f, 0.03f, 0.115f }, { 0.13f, 0.38f, 0.84f }, { 0.30f, 0.26f, 0.60f } },
        { { 0.08f, 0.11f, 0.17f }, { 0.22f, 0.18f, 0.06f }, { 0.62f, 0.30f, 0.02f } },
        { { 0.13f, 0.15f, 0.25f }, { 0.66f, 0.58f, 0.44f }, { 0.74f, 0.46f, 0.22f } }, { { 1.0f, 1.0f, 1.0f }, { 0.92f, 0.82f, 0.80f }, { 0.74f, 0.70f, 0.90f } },
        { 0.72f, 0.70f, 1.0f }, { 0.95f, 0.80f, 0.86f }, 0,
        { { 0.30f, 0.36f, 0.62f }, { 1.0f, 1.0f, 1.0f }, { 1.0f, 0.74f, 0.66f } },
        72000, 1800, 900, 0.2f, 0.25f, false },
    {   // Crimson: a burning sky, black ash lit from below; the volcanoes' light on the clouds at night
        { { 0.17f, 0.025f, 0.045f }, { 0.62f, 0.20f, 0.18f }, { 0.80f, 0.22f, 0.13f } }, { { 0.05f, 0.008f, 0.028f }, { 0.26f, 0.06f, 0.11f }, { 0.26f, 0.04f, 0.14f } },
        { { 0.26f, 0.05f, 0.03f }, { 0.34f, 0.16f, 0.04f }, { 0.50f, 0.22f, 0.02f } },
        { { 0.46f, 0.11f, 0.03f }, { 0.86f, 0.42f, 0.20f }, { 1.0f, 0.46f, 0.14f } }, { { 0.42f, 0.50f, 0.60f }, { 0.24f, 0.36f, 0.42f }, { 0.22f, 0.32f, 0.42f } },
        { 1.0f, 0.36f, 0.10f }, { 1.0f, 0.20f, 0.10f }, 0.45f,
        { { 0.42f, 0.30f, 0.38f }, { 0.96f, 0.82f, 0.80f }, { 1.0f, 0.66f, 0.58f } },
        96000, 700, 330, 0.5f, 0.5f, false },
    {   // Frost: thin cold air, snow clouds; curtains of northern lights that wax and wane against each other
        { { 0.05f, 0.12f, 0.27f }, { 0.55f, 0.78f, 0.96f }, { 0.80f, 0.60f, 0.80f } }, { { 0.012f, 0.03f, 0.12f }, { 0.24f, 0.50f, 0.86f }, { 0.34f, 0.38f, 0.72f } },
        { { 0.10f, 0.16f, 0.22f }, { 0.20f, 0.18f, 0.12f }, { 0.52f, 0.28f, 0.18f } },
        { { 0.12f, 0.17f, 0.27f }, { 0.46f, 0.42f, 0.38f }, { 0.60f, 0.42f, 0.36f } }, { { 1.0f, 1.0f, 1.0f }, { 0.94f, 0.88f, 0.88f }, { 0.80f, 0.80f, 0.94f } },
        { 0.22f, 1.0f, 0.66f }, { 0.62f, 0.34f, 1.0f }, 0,
        { { 0.36f, 0.48f, 0.76f }, { 1.0f, 1.0f, 1.0f }, { 1.0f, 0.80f, 0.84f } },
        108000, 640, 900, 0.75f, 0.2f, true },
    {   // Fungal: teal mist under a violet sky, clouds of spores; at night it all glows by itself
        { { 0.05f, 0.17f, 0.18f }, { 0.34f, 0.66f, 0.62f }, { 0.74f, 0.44f, 0.62f } }, { { 0.05f, 0.03f, 0.14f }, { 0.40f, 0.34f, 0.70f }, { 0.34f, 0.20f, 0.50f } },
        { { 0.06f, 0.18f, 0.12f }, { 0.26f, 0.24f, 0.06f }, { 0.50f, 0.28f, 0.10f } },
        { { 0.12f, 0.24f, 0.24f }, { 0.50f, 0.44f, 0.40f }, { 0.62f, 0.40f, 0.42f } }, { { 0.95f, 0.95f, 1.05f }, { 0.86f, 0.84f, 0.90f }, { 0.74f, 0.74f, 0.90f } },
        { 0.24f, 1.0f, 0.74f }, { 0.95f, 0.36f, 0.95f }, 0.12f,
        { { 0.42f, 0.50f, 0.66f }, { 1.0f, 1.0f, 1.0f }, { 1.0f, 0.78f, 0.86f } },
        90000, 900, 420, 0.55f, 0.45f, true },
};
// The light of a weather event: over the whole sky (and how much), and pooling on the horizon
static const float CAST[8][7] = {
    { 0 },
    { 1, 0.80f, 0.31f, 0.18f,         1, 0.78f, 0.28f },            // Gold Rush
    { 0.47f, 0.27f, 0.78f, 0.12f,     0.67f, 0.43f, 1 },            // Meteor Shower
    { 0.42f, 0.06f, 0.02f, 0.26f,     1, 0.42f, 0.10f },            // Ember Storm
    { 0.04f, 0.22f, 0.26f, 0.10f,     0.10f, 0.52f, 0.50f },        // Aurora Night
    { 0.30f, 0.85f, 0.60f, 0.13f,     0.62f, 1, 0.80f },            // Spore Bloom
    { 0.16f, 0.12f, 0.43f, 0.17f,     0.59f, 0.67f, 1 },            // Starfall
    { 1, 0.76f, 0.46f, 0.07f,         1, 0.80f, 0.54f },            // Market Day
};
static float mix3(const float c[3][3], int i, float day, float warm) {
    float v = c[NIGHT][i] + (c[DAY][i] - c[NIGHT][i]) * day;
    return v + (c[DUSK][i] - v) * warm;
}
// The day's light up there: Aurora Night brings the polar night with it, whatever the hour
static float skyDay(float* warm, int* kind, float* ev) {
    float day = sceneryDaylight();
    *warm = sceneryWarmth();
    *kind = sceneryTownEvent(ev);
    if (*kind < 1 || *kind > 7) *kind = 0;
    if (!*kind) *ev = 0;
    if (*kind == 4) { day *= 1 - 0.92f * *ev; *warm *= 1 - 0.8f * *ev; }
    return day;
}
float worldSkyNight(void) { float w, e; int k; return 1 - skyDay(&w, &k, &e); }
void worldSkyHaze(int world, float haze[3]) {
    float warm, ev;
    int kind, r, g, b;
    skyDay(&warm, &kind, &ev);
    scenerySkyColor(1.0f, &r, &g, &b);
    haze[0] = r / 255.0f; haze[1] = g / 255.0f; haze[2] = b / 255.0f;
    if (kind == 4) for (int i = 0; i < 3; i++) haze[i] += (haze[i] * 0.25f - haze[i]) * 0.92f * ev * sceneryDaylight();
    for (int i = 0; i < 3; i++) haze[i] += (CAST[kind][4 + i] - haze[i]) * (kind == 3 ? 0.5f : 0.32f) * ev;
    (void)world;
}
// Where the sun (0) or the moon (1) is, on the path they have in every world. false = below the horizon
bool worldSkyOrb(int which, float* az, float* el) {
    float p[2]; int w;
    sceneryCelestial(&p[0], &p[1], &w);
    float a = PI * sky01(p[which]), d[3] = { -cosf(a), sinf(a) * 0.85f + 0.06f, -0.55f };
    float l = sqrtf(d[0] * d[0] + d[1] * d[1] + d[2] * d[2]);
    *az = atan2f(d[0], -d[2]) / SKY_DEG; *el = asinf(d[1] / l) / SKY_DEG;
    return p[which] > 0 && p[which] < 1;
}

static void lookCelestial(WorldSkyLook* l, int frame, float day, float warm) {
    l->turn = skyLoop(frame, 144000) * 2 * PI;                                    // once round in 40 minutes
    // by night the galaxy is all there is; by day the light in the air lifts it a little, at sunset it turns rosy
    static const float SKY[3][3] = { { 0.66f, 0.68f, 0.80f }, { 0.80f, 0.82f, 0.92f }, { 1.02f, 0.78f, 0.86f } };
    // dark against the bright horizon by day, moonlit by night
    static const float RIDGE[3][3] = { { 0.78f, 0.72f, 1.0f }, { 0.66f, 0.58f, 0.80f }, { 0.86f, 0.56f, 0.80f } };
    for (int i = 0; i < 3; i++) { l->sky[i] = 1.30f * mix3(SKY, i, day, warm); l->ridge[i] = mix3(RIDGE, i, day, warm); }
    l->veil = 0.16f * day * (1 - warm) + 0.10f * warm;
    l->drift = skyLoop(frame, 1500); l->driftBy = 0.30f;
    l->star = 1.0f - 0.3f * day;
}
void worldSkyLook(int world, WorldSkyLook* l, int frame) {
    float warm, ev;
    int kind;
    float day = skyDay(&warm, &kind, &ev);
    memset(l, 0, sizeof *l);
    worldSkyHaze(world, l->haze);
    for (int i = 0; i < 3; i++) l->cast[i] = CAST[kind][i];
    l->cast[3] = CAST[kind][3] * ev;
    l->twinkle = 0.6f;
    l->clock[0] = skyLoop(frame, 260); l->clock[1] = skyLoop(frame, 410);
    if (world == SKY_CELESTIAL) { lookCelestial(l, frame, day, warm); return; }

    const Style* s = &STYLE[world < 0 || world >= SKY_CELESTIAL ? 0 : world];
    float az, el, sunAz, sunEl, night = skyEase(0.55f, 0.05f, day), lights = s->byDay + (1 - s->byDay) * night;
    l->turn = skyLoop(frame, s->turn) * 2 * PI;
    l->drift = skyLoop(frame, s->drift); l->driftBy = s->driftBy; l->sway = s->sway;
    l->pulse = skyLoop(frame, s->pulse); l->pulseBy = s->pulseBy;
    l->star = night;
    if (kind == 4) lights *= 1 + 0.9f * ev;                                       // the northern lights at their best...
    if (kind == 3) lights = sky01(lights + 0.5f * ev);                            // ...the fires on the clouds
    if (kind == 5) lights = sky01(lights + 0.4f * ev);
    bool sun = worldSkyOrb(0, &sunAz, &sunEl);
    worldSkyOrb(1, &az, &el);
    if (sun || warm > 0.02f) { az = sunAz; el = sunEl; }
    skyDir(az, el, l->sun);
    for (int i = 0; i < 3; i++) {
        l->mid[i] = mix3(s->mid, i, day, warm); l->top[i] = mix3(s->top, i, day, warm); l->glow[i] = mix3(s->glow, i, day, warm);
        l->lit[i] = mix3(s->lit, i, day, warm); l->shade[i] = mix3(s->shade, i, day, warm);
        l->light1[i] = s->light1[i] * lights; l->light2[i] = s->light2[i] * lights;
        l->ridge[i] = mix3(s->ridge, i, day, warm);
    }
}
