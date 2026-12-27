// The sky of every world (source/worldsky.c, skythings.c) for the PC previews: does by hand what worldsky.v.pica,
// skydome.v.pica, skydust.v.pica and worldsky_gpu.c make the 3DS graphics chip do. Included by world3d_preview.c, whose
// camera (V, P), picture (fb) and depth (zbuf) it uses. Keep both sides the same.
#include "worldsky.h"

static uint32_t swPix[SKYART_PICS][1024 * 256];
static SkyVtx   swStillV[WSKY_Q_STILL * 4];
static int      swHere = -1;
static void skySwRow(int y, const uint32_t* px, void* ctx) { int p = *(int*)ctx, w = worldSkyArt(swHere)->pic[p].w; memcpy(&swPix[p][y * w], px, 4 * w); }
static void skySwInit(int world) {
    if (swHere == world) return;
    swHere = world;
    for (int p = 0; p < SKYART_PICS; p++) if (!worldSkyUnpack(world, p, skySwRow, &p)) printf("   !! sky picture %d of world %d is broken\n", p, world);
    worldSkyStill(world, swStillV);
}
enum { SW_SKY, SW_LIGHT, SW_RIDGE, SW_DUST, SW_PACKED };
typedef struct { float p[3], u, v, c[4]; } SwV;            // p in view space, c what the vertex shader hands on
static WorldSkyLook swLook;
static void swTexel(int pic, float u, float v, float o[4]) {      // linear filter; u repeats, v = 1 is the top row
    const SkyPic* p = &worldSkyArt(swHere)->pic[pic];
    float x = u * p->w - 0.5f, y = (1 - v) * p->h - 0.5f, fx = x - floorf(x), fy = y - floorf(y);
    int x0 = (int)floorf(x), y0 = (int)floorf(y);
    for (int k = 0; k < 4; k++) o[k] = 0;
    for (int j = 0; j < 2; j++) for (int i = 0; i < 2; i++) {
        int yy = y0 + j; yy = yy < 0 ? 0 : yy >= p->h ? p->h - 1 : yy;
        uint32_t t = swPix[pic][yy * p->w + (((x0 + i) % p->w) + p->w) % p->w];
        float w = (i ? fx : 1 - fx) * (j ? fy : 1 - fy);
        for (int k = 0; k < 4; k++) o[k] += w * ((t >> (24 - 8 * k)) & 255) / 255.0f;
    }
}
static void swTri(const SwV* a, const SwV* b, const SwV* c, int pic, int how) {
    const SwV* v[3] = { a, b, c };
    float s[3][4];
    for (int i = 0; i < 3; i++) {
        float p[4] = { v[i]->p[0], v[i]->p[1], v[i]->p[2], 1 }, o[4];
        mul4(P, p, o);
        s[i][0] = (o[0] / o[3] * 0.5f + 0.5f) * W; s[i][1] = (0.5f - o[1] / o[3] * 0.5f) * H; s[i][2] = o[2]; s[i][3] = o[3];
    }
    float area = (s[1][0] - s[0][0]) * (s[2][1] - s[0][1]) - (s[1][1] - s[0][1]) * (s[2][0] - s[0][0]);
    if (fabsf(area) < 1e-6f) return;
    int x0 = (int)fmaxf(0, floorf(fminf(s[0][0], fminf(s[1][0], s[2][0])))), x1 = (int)fminf(W - 1, ceilf(fmaxf(s[0][0], fmaxf(s[1][0], s[2][0]))));
    int y0 = (int)fmaxf(0, floorf(fminf(s[0][1], fminf(s[1][1], s[2][1])))), y1 = (int)fminf(H - 1, ceilf(fmaxf(s[0][1], fmaxf(s[1][1], s[2][1]))));
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++) {
            float px = x + 0.5f, py = y + 0.5f, w[3], t[4], u = 0, vv = 0, k[4] = { 0, 0, 0, 0 };
            w[0] = ((s[1][0] - px) * (s[2][1] - py) - (s[1][1] - py) * (s[2][0] - px)) / area;
            w[1] = ((s[2][0] - px) * (s[0][1] - py) - (s[2][1] - py) * (s[0][0] - px)) / area;
            w[2] = 1 - w[0] - w[1];
            if (w[0] < 0 || w[1] < 0 || w[2] < 0) continue;
            float iw = w[0] / s[0][3] + w[1] / s[1][3] + w[2] / s[2][3], z = 0;
            for (int i = 0; i < 3; i++) {
                float q = w[i] / s[i][3] / iw;
                z += q * s[i][2]; u += q * v[i]->u; vv += q * v[i]->v;
                for (int j = 0; j < 4; j++) k[j] += q * v[i]->c[j];
            }
            if (how == SW_DUST && z >= zbuf[y * W + x]) continue;
            swTexel(pic, u, vv, t);
            unsigned char* o = &fb[(y * W + x) * 3];
            for (int j = 0; j < 3; j++) {
                float d = o[j] / 255.0f;
                const WorldSkyLook* l = &swLook;
                if (how == SW_SKY)        { d = fminf(1, t[j] * k[j] * 2); d = l->haze[j] + (d - l->haze[j]) * k[3]; d += (l->cast[j] - d) * l->cast[3]; }
                else if (how == SW_PACKED) {
                    float S = sky01(k[j]);
                    d = fminf(1, t[0] * sky01(l->lit[j]) + S * sky01(l->shade[j]));
                    d = S + (d - S) * t[1];
                    d = fminf(1, d + t[2] * k[3] * sky01(l->light1[j]));
                    d = fminf(1, d + t[3] * (l->sway ? 1 - k[3] : k[3]) * sky01(l->light2[j]));
                    d += (l->cast[j] - d) * l->cast[3];
                }
                else if (how == SW_RIDGE) {
                    float g = sky01((t[3] - 0.502f) * 2) * k[0], r = fminf(1, t[j] * l->ridge[j]);
                    r += (t[j] - r) * g;
                    r = l->haze[j] + (r - l->haze[j]) * k[3];
                    d += (r - d) * fminf(1, t[3] * 2);
                }
                else                      d = t[j] * fminf(1, k[j]) + d * (1 - t[3] * k[3]);
                o[j] = (unsigned char)(255 * (d < 0 ? 0 : d > 1 ? 1 : d));
            }
        }
}
static void swQuad(const SwV q[4], int pic, int how) {
    for (int half = 0; half < 2; half++) {
        const SwV* in[3] = { &q[0], &q[1 + half], &q[2 + half] };
        SwV out[4]; int n = 0;
        for (int i = 0; i < 3; i++) {                                       // cut off what's behind the camera
            const SwV* a = in[i], *b = in[(i + 1) % 3];
            bool ina = a->p[2] <= -0.05f, inb = b->p[2] <= -0.05f;
            if (ina) out[n++] = *a;
            if (ina != inb) {
                float t = (-0.05f - a->p[2]) / (b->p[2] - a->p[2]);
                for (int k = 0; k < 9; k++) ((float*)&out[n])[k] = ((const float*)a)[k] + (((const float*)b)[k] - ((const float*)a)[k]) * t;
                n++;
            }
        }
        for (int i = 2; i < n; i++) swTri(&out[0], &out[i - 1], &out[i], pic, how);
    }
}
static float swFract(float v) { return v - floorf(v); }
static float swTurn, swStill;                    // worldsky.v.pica's matrix: the camera's turn (x the sky's own), 0 = no position
static void skySwRun(const SkyVtx* v, int quads, int pic, int how, const float tint[4], const float tw[4]) {
    const bool pulse = how == SW_SKY || how == SW_RIDGE;                      // (worldsky.v.pica's phase and white)
    const WorldSkyLook* l = &swLook;
    for (int q = 0; q < quads; q++, v += 4) {
        SwV s[4];
        for (int i = 0; i < 4; i++) {
            float c = cosf(swTurn), sn = sinf(swTurn), p[4] = { v[i].p[0] * c - v[i].p[2] * sn, v[i].p[1], v[i].p[0] * sn + v[i].p[2] * c, swStill }, o[4];
            mul4(V, p, o);
            memcpy(s[i].p, o, 12);
            s[i].u = v[i].uv[0]; s[i].v = v[i].uv[1];
            float ph = fabsf(2 * swFract(v[i].c[pulse || how == SW_PACKED ? 0 : 3] / 255.0f + tw[0]) - 1), k = 1 - tw[1] * ph * ph * (3 - 2 * ph);
            if (how == SW_PACKED) {                                              // skydome.v.pica
                float h = v[i].c[1] / 255.0f, a = fminf(1, 4 * h), b = fmaxf(0, h * 1.33333f - 0.33333f);
                float g = fmaxf(0, (p[0] * l->sun[0] + p[1] * l->sun[1] + p[2] * l->sun[2]) / SKY_FAR);
                g *= g; g *= g;
                g = (0.45f * g + 0.55f * g * g * g * g) * fminf(1, 24 * h);
                for (int j = 0; j < 3; j++) s[i].c[j] = l->haze[j] + (l->mid[j] - l->haze[j]) * a + (l->top[j] - l->mid[j]) * b + l->glow[j] * g;
                s[i].c[3] = k;
                continue;
            }
            for (int j = 0; j < 3; j++) s[i].c[j] = (pulse ? 1 : v[i].c[j] / 255.0f) * tint[j] * k;
            s[i].c[3] = v[i].c[3] / 255.0f * tint[3] + tw[3] * k;
        }
        swQuad(s, pic, how);
    }
}
static int skySwAll;                             // 1 = draw what's behind you too (it must not change the picture)
static void skySwArc(const SkyVtx* v, int per, int cols, const C3Camera* cam, float turn, const float* from, int pic, int how, const float tint[4], const float tw[4]) {
    int first = 0, n = skySwAll ? cols : worldSkyArc(cols, cam->yaw, cam->pitch, turn, from, &first), one = first + n > cols ? cols - first : n;
    skySwRun(v + first * per * 4, one * per, pic, how, tint, tw);
    skySwRun(v, (n - one) * per, pic, how, tint, tw);
}
static void skySwSky(const C3Camera* cam, int world, int frame) {
    static const float NO[4] = { 0, 0, 0, 0 };
    static SkyVtx mv[WSKY_Q_MOVING * 4];
    WorldSkyLook* l = &swLook;
    skySwInit(world);
    worldSkyLook(world, l, frame);
    for (int i = 0; i < W * H * 3; i++) fb[i] = (unsigned char)(255 * l->haze[i % 3] + 0.5f);        // worldSkyGpuClear
    swStill = 0; swTurn = l->turn;
    const SkyVtx* v = swStillV;
    if (world == SKY_CELESTIAL)
        skySwArc(v + WSKY_Q_UNDER * 4, WSKY_ROWS, WSKY_AROUND, cam, l->turn, NULL, SKYART_DOME, SW_SKY, (float[4]){ l->sky[0] * 0.5f, l->sky[1] * 0.5f, l->sky[2] * 0.5f, 1 - l->veil }, (float[4]){ l->drift, l->driftBy, 0, 0 });
    else
        skySwArc(v + WSKY_Q_UNDER * 4, WSKY_ROWS, WSKY_AROUND, cam, l->turn, NULL, SKYART_DOME, SW_PACKED, NO, (float[4]){ l->drift, l->driftBy, 0, 0 });
    v += WSKY_Q_SKY * 4;
    const int half = worldSkyStars(world) / 2;
    int at = 0, n = skySwAll ? WSKY_AROUND : worldSkyArc(WSKY_AROUND, cam->yaw, cam->pitch, l->turn, NULL, &at);
    for (int k = 0; k < 4 && l->star > 0.01f; k++) {
        int h = k & 1, a = k > 1 ? 0 : at, b = k > 1 ? at + n - WSKY_AROUND : at + n < WSKY_AROUND ? at + n : WSKY_AROUND;
        if (b > a)
            skySwRun(v + (h * half + worldSkyStarsTo(h, a)) * 4, worldSkyStarsTo(h, b) - worldSkyStarsTo(h, a), SKYART_SPRITES, SW_LIGHT, (float[4]){ l->star, l->star, l->star, 0 }, (float[4]){ l->clock[h], l->twinkle, 0, l->star });
    }
    swTurn = 0;
    skySwRun(mv, worldSkyMoving(world, mv, l, cam->eye, cam->yaw, frame), SKYART_SPRITES, SW_LIGHT, (float[4]){ 1, 1, 1, 1 }, NO);
}
static void skySwRidge(const C3Camera* cam) {
    if (cam->eye[2] < -1.0f) return;
    swStill = 1; swTurn = 0;
    skySwArc(swStillV + (WSKY_Q_SKY + WSKY_Q_STARS) * 4, 1, WSKY_Q_RIDGE, cam, 0, cam->eye, SKYART_RIDGE, SW_RIDGE, (float[4]){ 1, 1, 1, 1 }, (float[4]){ swLook.pulse, swLook.pulseBy, 0, 0 });
}
static void skySwDust(const C3Camera* cam, int frame, float keep) {
    SkyDust d[WSKY_DUSTS];
    if (cam->caveAmount >= 0.6f) return;
    int n = worldSkyDust(swHere, d, cam->eye, cam->yaw, frame, keep);
    for (int i = 0; i < n; i++) {
        const SkyVtx* v = swStillV + (WSKY_Q_STILL - WSKY_Q_DUST + d[i].first) * 4;
        for (int q = 0; q < d[i].count; q++, v += 4) {
            SwV s[4];
            for (int k = 0; k < 4; k++) {
                float rnd = v[k].c[2] / 255.0f, mix = v[k].c[3] / 255.0f, f[3], p[4], o[4], w[3];
                for (int a = 0; a < 3; a++) f[a] = swFract(v[k].p[a] + d[i].off[a]);
                for (int a = 0; a < 3; a++) { float t = fabsf(2 * swFract(rnd + d[i].clock + a * 0.25f) - 1); w[a] = t * t * (3 - 2 * t); }
                for (int a = 0; a < 3; a++) p[a] = f[a] * d[i].box[a] + d[i].org[a] + (a == 1 ? 0 : (w[a] - 0.5f) * d[i].wobble);
                float far = 1 - (p[0] * p[0] + p[2] * p[2]) * d[i].far2, near = (p[0] * p[0] + p[1] * p[1] + p[2] * p[2]) * d[i].near2;
                float edge = 8 * f[1] * (1 - f[1]), wall = p[2] - d[i].floorZ;
                float show = fminf(1, fmaxf(0, 2 * far)) * fminf(1, near) * fminf(1, edge) * fminf(1, fmaxf(0, wall)) * (1 - d[i].blink * (1 - w[1]));
                float size = d[i].size * fminf(1, 6 * show);
                p[3] = 0;
                mul4(V, p, o);
                s[k].p[0] = o[0] + (v[k].c[0] - 128) / 127.0f * size; s[k].p[1] = o[1] + (v[k].c[1] - 128) / 127.0f * size; s[k].p[2] = o[2];
                s[k].u = v[k].uv[0]; s[k].v = v[k].uv[1];
                for (int a = 0; a < 3; a++) s[k].c[a] = (d[i].c1[a] + (d[i].c2[a] - d[i].c1[a]) * mix) * show;
                s[k].c[3] = show;
            }
            swQuad(s, SKYART_SPRITES, SW_DUST);
        }
    }
}
