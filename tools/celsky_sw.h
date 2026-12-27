// The Celestial World's sky (source/celsky.c) for the PC previews: does by hand what celsky.v.pica,
// celdust.v.pica and celsky_gpu.c make the 3DS graphics chip do. Included by world3d_preview.c, whose
// camera (V, P), picture (fb) and depth (zbuf) it uses. Keep both sides the same.
#include "celsky.h"

static uint32_t celPix[CSKY_PICS][1024 * 256];
static CelVtx   celStill[CSKY_Q_STILL * 4];
static void celSwRow(int y, const uint32_t* px, void* ctx) { int p = *(int*)ctx; memcpy(&celPix[p][y * CEL_SKY_PIC[p].w], px, 4 * CEL_SKY_PIC[p].w); }
static void celSwInit(void) {
    static bool done;
    if (!done) for (int p = 0; p < CSKY_PICS; p++) celSkyUnpack(p, celSwRow, &p);
    if (!done) celSkyStill(celStill);
    done = true;
}
enum { SW_SKY, SW_WISP, SW_LIGHT, SW_RIDGE, SW_DUST };
typedef struct { float p[3], u, v, c[4]; } SwV;            // p in view space, c what the vertex shader hands on
static const float* swHaze;
static float swMul[3];
static void swTexel(int pic, float u, float v, bool wrapY, float o[4]) {      // linear filter; u repeats, v = 1 is the top row
    const CelSkyPic* p = &CEL_SKY_PIC[pic];
    float x = u * p->w - 0.5f, y = (1 - v) * p->h - 0.5f, fx = x - floorf(x), fy = y - floorf(y);
    int x0 = (int)floorf(x), y0 = (int)floorf(y);
    for (int k = 0; k < 4; k++) o[k] = 0;
    for (int j = 0; j < 2; j++) for (int i = 0; i < 2; i++) {
        int yy = y0 + j; yy = wrapY ? ((yy % p->h) + p->h) % p->h : yy < 0 ? 0 : yy >= p->h ? p->h - 1 : yy;
        uint32_t t = celPix[pic][yy * p->w + (((x0 + i) % p->w) + p->w) % p->w];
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
            swTexel(pic, u, vv, how == SW_WISP, t);
            unsigned char* o = &fb[(y * W + x) * 3];
            for (int j = 0; j < 3; j++) {
                float d = o[j] / 255.0f;
                if (how == SW_SKY)        { d = fminf(1, t[j] * swMul[j]); d = swHaze[j] + (d - swHaze[j]) * k[3]; }
                else if (how == SW_WISP)  d += d * t[j] * swMul[j] * k[3];
                else if (how == SW_RIDGE) { float r = t[j] * swMul[j]; r = swHaze[j] + (r - swHaze[j]) * k[3]; d += (r - d) * t[3]; }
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
static float swTurn, swStill;                    // celsky.v.pica's matrix: the camera's turn (x the sky's own), 0 = no position
static void celSwRun(const CelVtx* v, int quads, int pic, int how, const float tint[4], const float tw[4], const float uvOff[2]) {
    for (int q = 0; q < quads; q++, v += 4) {
        SwV s[4];
        for (int i = 0; i < 4; i++) {
            float c = cosf(swTurn), sn = sinf(swTurn), p[4] = { v[i].p[0] * c - v[i].p[2] * sn, v[i].p[1], v[i].p[0] * sn + v[i].p[2] * c, swStill }, o[4];
            mul4(V, p, o);
            memcpy(s[i].p, o, 12);
            s[i].u = v[i].uv[0] + uvOff[0]; s[i].v = v[i].uv[1] + uvOff[1];
            float ph = fabsf(2 * swFract(v[i].c[3] / 255.0f + tw[0]) - 1), k = 1 - tw[1] * ph * ph * (3 - 2 * ph);
            for (int j = 0; j < 3; j++) s[i].c[j] = v[i].c[j] / 255.0f * tint[j] * k;
            s[i].c[3] = v[i].c[3] / 255.0f * tint[3] + tw[3] * k;
        }
        swQuad(s, pic, how);
    }
}
static CelSkyLook swLook;
static void celSwSky(const C3Camera* cam, int frame, int detail) {
    static const float NO[4] = { 0, 0, 0, 0 };
    static CelVtx mv[CSKY_Q_MOVING * 4];
    CelSkyLook* l = &swLook;
    celSwInit();
    celSkyLook(l, frame);
    swHaze = l->haze; swStill = 0; swTurn = l->turn;
    const CelVtx* v = celStill;
    memcpy(swMul, l->sky, sizeof swMul);
    celSwRun(v, CSKY_Q_SKY, CSKY_DOME, SW_SKY, (float[4]){ 1, 1, 1, 1 - l->veil }, NO, NO);
    v += CSKY_Q_SKY * 4;
    memcpy(swMul, l->wisp, sizeof swMul);
    if (detail > 0) celSwRun(v, CSKY_Q_WISPS, CSKY_WISPS, SW_WISP, (float[4]){ 1, 1, 1, 1 }, NO, l->wispOff);
    v += CSKY_Q_WISPS * 4;
    for (int h = 0; h < 2; h++, v += CSKY_Q_STARS / 2 * 4)
        celSwRun(v, CSKY_Q_STARS / 2, CSKY_SPRITES, SW_LIGHT, (float[4]){ l->star, l->star, l->star, 0 }, (float[4]){ l->clock[h], l->twinkle, 0, l->star }, NO);
    swTurn = 0;
    celSwRun(mv, celSkyMoving(mv, cam->yaw, frame), CSKY_SPRITES, SW_LIGHT, (float[4]){ 1, 1, 1, 1 }, NO, NO);
}
static void celSwRidge(const C3Camera* cam) {
    static const float NO[4] = { 0, 0, 0, 0 };
    if (cam->eye[2] < -1.0f) return;
    swStill = 1; swTurn = 0;
    memcpy(swMul, swLook.ridge, sizeof swMul);
    celSwRun(celStill + (CSKY_Q_SKY + CSKY_Q_WISPS + CSKY_Q_STARS) * 4, CSKY_Q_RIDGE, CSKY_RIDGE, SW_RIDGE, (float[4]){ 1, 1, 1, 1 }, NO, NO);
}
static void celSwDust(const C3Camera* cam, int frame, float keep) {
    CelDust d[CSKY_DUSTS];
    if (cam->caveAmount >= 0.6f) return;
    int n = celSkyDust(d, cam->eye, frame, keep);
    for (int i = 0; i < n; i++) {
        const CelVtx* v = celStill + (CSKY_Q_STILL - CSKY_Q_DUST + d[i].first) * 4;
        for (int q = 0; q < d[i].count; q++, v += 4) {
            SwV s[4];
            for (int k = 0; k < 4; k++) {
                float rnd = v[k].c[2] / 255.0f, mix = v[k].c[3] / 255.0f, f[3], p[4], o[4], w[3];
                for (int a = 0; a < 3; a++) f[a] = swFract(v[k].p[a] + d[i].off[a]);
                for (int a = 0; a < 3; a++) { float t = fabsf(2 * swFract(rnd + d[i].clock + a * 0.25f) - 1); w[a] = t * t * (3 - 2 * t); }
                for (int a = 0; a < 3; a++) p[a] = f[a] * d[i].box[a] + d[i].org[a] + (a == 1 ? 0 : (w[a] - 0.5f) * d[i].wobble);
                float far = 1 - (p[0] * p[0] + p[2] * p[2]) * d[i].far2, near = (p[0] * p[0] + p[1] * p[1] + p[2] * p[2]) * d[i].near2;
                float edge = 8 * f[1] * (1 - f[1]), wall = p[2] - d[i].floorZ;
                float show = fminf(1, fmaxf(0, 2 * far)) * fminf(1, near) * fminf(1, edge) * fminf(1, fmaxf(0, wall)) * (0.35f + 0.65f * w[1]);
                float size = d[i].size * fminf(1, 6 * show);
                p[3] = 0;
                mul4(V, p, o);
                s[k].p[0] = o[0] + (v[k].c[0] - 128) / 127.0f * size; s[k].p[1] = o[1] + (v[k].c[1] - 128) / 127.0f * size; s[k].p[2] = o[2];
                s[k].u = v[k].uv[0]; s[k].v = v[k].uv[1];
                for (int a = 0; a < 3; a++) s[k].c[a] = (d[i].c1[a] + (d[i].c2[a] - d[i].c1[a]) * mix) * show;
                s[k].c[3] = show;
            }
            swQuad(s, CSKY_SPRITES, SW_DUST);
        }
    }
}
