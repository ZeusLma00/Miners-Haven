// PC preview of the 3D beta: builds the same 3D batches the 3DS draws
// (cave3d.c + facades + tex3d + blockart) and renders them with a small
// software rasterizer, so the town, cave and mining can be checked as PNG
// screenshots without a 3DS.
//
//   S=source; gcc -O2 -DSCENERY_PREVIEW -Itools -I$S tools/world3d_preview.c (continued)
//     $S/cave3d.c $S/entrance3d.c $S/amb3d.c $S/boss3d.c $S/cart3d.c $S/mesh3d.c $S/tex3d.c $S/facades.c $S/facades_scn.c $S/facades_riv.c $S/bldg3d.c $S/bldg3d_tex.c $S/plaza3d.c $S/plaza3d_tex.c $S/plaza3d_rim.c \
//     $S/scenery.c $S/celsky.c $S/celsky_data.c $S/riverside.c $S/blockart.c $S/blockart_data.c $S/blockart_hd.c -lm -o world3d_preview
//   ./world3d_preview outdir       (writes .ppm files)
#include "shopkit3d.h"
#include "cave3d.h"
#include "facades.h"
#include "bldg3d.h"
#include "tex3d.h"
#include "blockart.h"
#include "riverside.h"
#include "deco3d.h"
#include "plaza3d.h"
#include "entrance3d.h"
#include "scenery.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ore_rgb.h"

static uint64_t fakeMs;
uint64_t osGetTime(void) { return fakeMs; }
#ifndef W                         // -DW=800 -DH=480: twice as sharp as the 3DS, for looking at detail
#define W 400
#define H 240
#endif
static unsigned char fb[W * H * 3];
// the real scenery.c draws the 3D skybox (drawSky3D) through this: blend into the frame
static int skyRects;                // 2D rects drawn this frame (sky cost check)
bool C2D_DrawRectSolid(float x, float y, float z, float w, float h, uint32_t c) {
    (void)z;
    skyRects++;
    x *= W / 400.0f; w *= W / 400.0f; y *= H / 240.0f; h *= H / 240.0f;
    int x0 = (int)floorf(x), y0 = (int)floorf(y), x1 = (int)floorf(x + w), y1 = (int)floorf(y + h);
    int r = c & 255, g = (c >> 8) & 255, b = (c >> 16) & 255, a = (int)(c >> 24);
    for (int yy = y0 < 0 ? 0 : y0; yy < y1 && yy < H; yy++)
        for (int xx = x0 < 0 ? 0 : x0; xx < x1 && xx < W; xx++) {
            unsigned char* o = &fb[(yy * W + xx) * 3];
            o[0] = (o[0] * (255 - a) + r * a) / 255; o[1] = (o[1] * (255 - a) + g * a) / 255; o[2] = (o[2] * (255 - a) + b * a) / 255;
        }
    return true;
}

static float zbuf[W * H];

typedef struct { const uint32_t* pix; int w, h; bool repeat; const uint32_t* half[PLAZA_MIPS]; } Tex;      // half: smaller copies for far away
static Tex tex[NUM_TEX3];
static uint32_t facPix[FACADE_ATLAS_W * FACADE_ATLAS_H];
static uint32_t txPix[NUM_TX][TX_MISC_SIZE * TX_MISC_SIZE];
static FacRect rects[NUM_FACADES];

static float V[16], P[16];          // row-major view and projection
static void mul4(const float* m, const float* v, float* o) {
    for (int r = 0; r < 4; r++) o[r] = m[r * 4] * v[0] + m[r * 4 + 1] * v[1] + m[r * 4 + 2] * v[2] + m[r * 4 + 3] * v[3];
}
static float fogNear, fogFar, fogC[3];
static bool fogOn;

typedef struct { float x, y, z, w, u, v, r, g, b, d; } SV;   // screen-space vertex (x,y pixels), d = view distance

static int plazaPass;                // the plaza floor's alpha (plaza3d.h): 1 = the floor, 2 = only what glows
static void rasterTri(const SV* a, const SV* b, const SV* c, const Tex* t, bool blend) {
    float minx = fminf(a->x, fminf(b->x, c->x)), maxx = fmaxf(a->x, fmaxf(b->x, c->x));
    float miny = fminf(a->y, fminf(b->y, c->y)), maxy = fmaxf(a->y, fmaxf(b->y, c->y));
    int x0 = (int)fmaxf(0, floorf(minx)), x1 = (int)fminf(W - 1, ceilf(maxx));
    int y0 = (int)fmaxf(0, floorf(miny)), y1 = (int)fminf(H - 1, ceilf(maxy));
    float area = (b->x - a->x) * (c->y - a->y) - (b->y - a->y) * (c->x - a->x);
    if (fabsf(area) < 1e-6f) return;
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++) {
            float px = x + 0.5f, py = y + 0.5f;
            float w0 = ((b->x - px) * (c->y - py) - (b->y - py) * (c->x - px)) / area;
            float w1 = ((c->x - px) * (a->y - py) - (c->y - py) * (a->x - px)) / area;
            float w2 = 1 - w0 - w1;
            if (w0 < 0 || w1 < 0 || w2 < 0) continue;
            float iw = w0 / a->w + w1 / b->w + w2 / c->w;          // perspective-correct
            float z = (w0 * a->z / a->w + w1 * b->z / b->w + w2 * c->z / c->w) / iw;
            if (plazaPass == 2 ? z > zbuf[y * W + x] * 1.00001f : z >= zbuf[y * W + x]) continue;
            float u = (w0 * a->u / a->w + w1 * b->u / b->w + w2 * c->u / c->w) / iw;
            float v = (w0 * a->v / a->w + w1 * b->v / b->w + w2 * c->v / c->w) / iw;
            float d = (w0 * a->d / a->w + w1 * b->d / b->w + w2 * c->d / c->w) / iw;
            float cr = (w0 * a->r / a->w + w1 * b->r / b->w + w2 * c->r / c->w) / iw;
            float cg = (w0 * a->g / a->w + w1 * b->g / b->w + w2 * c->g / c->w) / iw;
            float cb = (w0 * a->b / a->w + w1 * b->b / b->w + w2 * c->b / c->w) / iw;
            // v = 1 is row 0 (top), like the 3DS textures
            float tu = u, tv = 1.0f - v;
            if (t->repeat) { tu -= floorf(tu); tv -= floorf(tv); }
            const uint32_t* pix = t->pix; int tw = t->w, th = t->h;
            if (t->half[0]) {                                       // which copy the GPU would take: texels per pixel at 400 x 240
                float s[2] = { 1, 0 }, lod = 0;
                for (int k = 0; k < 2; k++) {                       // one pixel to the right, one down
                    float qx = px + s[k] * W / 400, qy = py + (1 - s[k]) * H / 240;
                    float q0 = ((b->x - qx) * (c->y - qy) - (b->y - qy) * (c->x - qx)) / area, q1 = ((c->x - qx) * (a->y - qy) - (c->y - qy) * (a->x - qx)) / area, q2 = 1 - q0 - q1;
                    float qw = q0 / a->w + q1 / b->w + q2 / c->w;
                    float du = fabsf((q0 * a->u / a->w + q1 * b->u / b->w + q2 * c->u / c->w) / qw - u) * tw, dv = fabsf((q0 * a->v / a->w + q1 * b->v / b->w + q2 * c->v / c->w) / qw - v) * th;
                    lod = fmaxf(lod, fmaxf(du, dv));
                }
                int l = (int)floorf(log2f(lod + 1e-6f) + PLAZA_LOD_BIAS + 0.5f);
                if (l > PLAZA_MIPS) l = PLAZA_MIPS;
                if (l > 0) { pix = t->half[l - 1]; tw >>= l; th >>= l; }
            }
            int tx = (int)(tu * tw), ty = (int)(tv * th);
            if (tx < 0) tx = 0;
            if (tx >= tw) tx = tw - 1;
            if (ty < 0) ty = 0;
            if (ty >= th) ty = th - 1;
            uint32_t p = pix[ty * tw + tx];
            int alpha = p & 255;
            if (plazaPass) { if (alpha <= (plazaPass == 2 ? 0xD0 : 0x40)) continue; alpha = 255; }
            if (!blend && alpha <= 128) continue;                   // alpha test
            float ta = alpha < 250 && !blend ? alpha / 255.0f : 1.0f;   // (texels the test lets through still blend by their alpha)
            float r = (p >> 24) / 255.0f * cr, g = ((p >> 16) & 255) / 255.0f * cg, bb = ((p >> 8) & 255) / 255.0f * cb;
            if (fogOn) {
                float f = (d - fogNear) / (fogFar - fogNear);
                f = f < 0 ? 0 : f > 1 ? 1 : f;
                r = r + (fogC[0] - r) * f; g = g + (fogC[1] - g) * f; bb = bb + (fogC[2] - bb) * f;
            }
            unsigned char* o = &fb[(y * W + x) * 3];
            float rr = fminf(1, r) * 255, gg = fminf(1, g) * 255, b2 = fminf(1, bb) * 255;
            if (blend) {
                float a = 0.72f;
                o[0] = (unsigned char)(o[0] * (1 - a) + rr * a); o[1] = (unsigned char)(o[1] * (1 - a) + gg * a); o[2] = (unsigned char)(o[2] * (1 - a) + b2 * a);
            } else {
                o[0] = (unsigned char)(o[0] * (1 - ta) + rr * ta); o[1] = (unsigned char)(o[1] * (1 - ta) + gg * ta); o[2] = (unsigned char)(o[2] * (1 - ta) + b2 * ta);
                zbuf[y * W + x] = z;
            }
        }
}

// clip a triangle against the near plane (view z < -near) then raster
static void drawTri(const Vtx3* in[3], const Tex* t, bool blend) {
    float vv[3][4], cl[3][4];
    SV sv[4];
    int n = 0;
    float pv[4][4]; const Vtx3* src[4];
    for (int i = 0; i < 3; i++) {
        float p[4] = { in[i]->x, in[i]->y, in[i]->z, 1 };
        mul4(V, p, vv[i]);
    }
    // near clip in view space
    float nearZ = -0.05f;
    float poly[4][4]; float puv[4][5]; int pc = 0;
    for (int i = 0; i < 3; i++) {
        int j = (i + 1) % 3;
        bool ii = vv[i][2] <= nearZ, jj = vv[j][2] <= nearZ;
        if (ii) { memcpy(poly[pc], vv[i], 16); puv[pc][0] = in[i]->u; puv[pc][1] = in[i]->v; puv[pc][2] = in[i]->r; puv[pc][3] = in[i]->g; puv[pc][4] = in[i]->b; pc++; }
        if (ii != jj) {
            float t2 = (nearZ - vv[i][2]) / (vv[j][2] - vv[i][2]);
            for (int k = 0; k < 4; k++) poly[pc][k] = vv[i][k] + (vv[j][k] - vv[i][k]) * t2;
            float a[5] = { in[i]->u, in[i]->v, in[i]->r, in[i]->g, in[i]->b }, b[5] = { in[j]->u, in[j]->v, in[j]->r, in[j]->g, in[j]->b };
            for (int k = 0; k < 5; k++) puv[pc][k] = a[k] + (b[k] - a[k]) * t2;
            pc++;
        }
    }
    (void)cl; (void)pv; (void)src; (void)n;
    if (pc < 3) return;
    for (int i = 0; i < pc; i++) {
        float c[4];
        mul4(P, poly[i], c);
        sv[i].x = (c[0] / c[3] * 0.5f + 0.5f) * W;
        sv[i].y = (1 - (c[1] / c[3] * 0.5f + 0.5f)) * H;
        sv[i].z = c[2]; sv[i].w = c[3];
        sv[i].u = puv[i][0]; sv[i].v = puv[i][1]; sv[i].r = puv[i][2]; sv[i].g = puv[i][3]; sv[i].b = puv[i][4];
        sv[i].d = -poly[i][2];
    }
    rasterTri(&sv[0], &sv[1], &sv[2], t, blend);
    if (pc == 4) rasterTri(&sv[0], &sv[2], &sv[3], t, blend);
}

static void drawBatch(int texId, bool blend) {
    Batch3* b = meshBatch(texId);
    if (!tex[texId].pix) return;          // a batch this preview has no texture for (board writing)
    for (int q = 0; q + 3 < b->n; q += 4) {
        const Vtx3* t0[3] = { &b->v[q], &b->v[q + 1], &b->v[q + 2] };
        const Vtx3* t1[3] = { &b->v[q], &b->v[q + 2], &b->v[q + 3] };
        drawTri(t0, &tex[texId], blend);
        drawTri(t1, &tex[texId], blend);
    }
}

// What's baked: mesh3d's static town layer (the cells in view) and the placed models, lit like the vertex shader does it
static int staticQuadsDrawn;
static void drawRuns(const VtxS* v, const int* first, const int* count, int n, const float sky[3], const float lamp[3], const Tex* t) {
    for (int r = 0; r < n; r++)
        for (int q = first[r]; q < first[r] + count[r]; q++) {
            Vtx3 w[4];
            for (int i = 0; i < 4; i++) {
                const VtxS* s = &v[q * 4 + i];
                float k = s->c[3] / 255.0f;
                w[i] = (Vtx3){ s->x, s->y, s->z, s->u, s->v, s->c[0] / 128.0f * (sky[0] + lamp[0] * k), s->c[1] / 128.0f * (sky[1] + lamp[1] * k), s->c[2] / 128.0f * (sky[2] + lamp[2] * k) };
            }
            const Vtx3* t0[3] = { &w[0], &w[1], &w[2] };
            const Vtx3* t1[3] = { &w[0], &w[2], &w[3] };
            drawTri(t0, t, false);
            drawTri(t1, t, false);
            staticQuadsDrawn++;
        }
}
static void drawStatic(void) {
    VtxS* v; int nq; unsigned ver;
    static int first[MESH_RUNS], count[MESH_RUNS];
    static const float none[3] = { 0, 0, 0 };
    float lit[3];
    staticQuadsDrawn = 0;
    if (!meshStaticOn()) return;
    meshStaticBuffer(&v, &nq, &ver);
    meshStaticLight(lit);
    for (int t = 0; t < NUM_TEX3; t++) {
        if (t == TEX_SKYLINE || t == TEX_WATER || !tex[t].pix) continue;
        for (int cls = 0; cls < 2; cls++) {
            float glow[3], k = meshLampsOn() ? meshLampsColor()[0] / 1.8f : 0;
            for (int i = 0; i < 3; i++) glow[i] = t == TEX_PLAZA ? lit[i] + (plaza3dGlow(0) - lit[i]) * k : 1;
            plazaPass = t == TEX_PLAZA ? cls + 1 : 0;
            drawRuns(v, first, count, meshStaticRuns(t, cls, first, count, MESH_RUNS), cls ? glow : lit, cls ? none : meshLampsColor(), &tex[t]);
        }
        plazaPass = 0;
    }
    meshModelsBuffer(&v, &nq, &ver);
    for (int k = 0; k < MESH_MK_KINDS; k++)
        drawRuns(v, first, count, meshModelsRuns(k, first, count, MESH_RUNS), meshModelsLightOf(k), k == MESH_MK_LIT ? meshLampsColor() : none, &tex[TEX_VOXW]);
}
// The lamps' halos and the light under the trophies, added on top (gfx3d.c drawGlow)
static void drawGlow(void) {
    static const int TRI[2][3] = { { 0, 1, 2 }, { 0, 2, 3 } };
    Batch3* b = meshBatch(TEX_GLOW);
    for (int q = 0; q + 3 < b->n; q += 4) {
        float sx[4], sy[4], iw[4], z[4];
        bool behind = false;
        for (int i = 0; i < 4; i++) {
            const Vtx3* s = &b->v[q + i];
            float p[4] = { s->x, s->y, s->z, 1 }, v4[4], c[4];
            mul4(V, p, v4); mul4(P, v4, c);
            if (c[3] < 0.1f) { behind = true; break; }
            iw[i] = 1 / c[3]; z[i] = c[2];
            sx[i] = (c[0] * iw[i] * 0.5f + 0.5f) * W; sy[i] = (1 - (c[1] * iw[i] * 0.5f + 0.5f)) * H;
        }
        if (behind) continue;
        for (int t = 0; t < 2; t++) {
            int A = TRI[t][0], B = TRI[t][1], C = TRI[t][2];
            float area = (sx[B] - sx[A]) * (sy[C] - sy[A]) - (sx[C] - sx[A]) * (sy[B] - sy[A]);
            if (fabsf(area) < 1e-3f) continue;
            int x0 = (int)fmaxf(0, fminf(sx[A], fminf(sx[B], sx[C]))), x1 = (int)fminf(W - 1, fmaxf(sx[A], fmaxf(sx[B], sx[C])));
            int y0 = (int)fmaxf(0, fminf(sy[A], fminf(sy[B], sy[C]))), y1 = (int)fminf(H - 1, fmaxf(sy[A], fmaxf(sy[B], sy[C])));
            for (int y = y0; y <= y1; y++) for (int x = x0; x <= x1; x++) {
                float px = x + 0.5f, py = y + 0.5f;
                float wb = ((px - sx[A]) * (sy[C] - sy[A]) - (sx[C] - sx[A]) * (py - sy[A])) / area;
                float wc = ((sx[B] - sx[A]) * (py - sy[A]) - (px - sx[A]) * (sy[B] - sy[A])) / area, wa = 1 - wb - wc;
                if (wa < 0 || wb <= 0 || wc < 0) continue;
                float w = 1 / (wa * iw[A] + wb * iw[B] + wc * iw[C]);
                wa *= iw[A] * w; wb *= iw[B] * w; wc *= iw[C] * w;
                if (zbuf[y * W + x] < wa * z[A] + wb * z[B] + wc * z[C]) continue;
                const Vtx3* v = &b->v[q];
                float u = wa * v[A].u + wb * v[B].u + wc * v[C].u - 0.5f, o = wa * v[A].v + wb * v[B].v + wc * v[C].v - 0.5f;
                float k = 1 - 2 * sqrtf(u * u + o * o), f = 1 - (w - fogNear) / (fogFar - fogNear);
                if (k <= 0 || f <= 0) continue;
                f = f > 1 ? 1 : f;
                for (int i = 0; i < 3; i++) { float n = fb[(y * W + x) * 3 + i] + 255 * (&v->r)[i] * k * k * f; fb[(y * W + x) * 3 + i] = n > 255 ? 255 : (unsigned char)n; }
            }
        }
    }
}

// mesh3d's room layers (a Shop's still insides, with shopkit3d.c's texture)
static int layerQuadsDrawn;
static void drawLayers(void) {
    const MeshLayerRun* r;
    int n = meshLayerRuns(&r);
    layerQuadsDrawn = 0;
    if (skTexPixels()) { tex[TEX_SHOP].pix = skTexPixels(); tex[TEX_SHOP].w = tex[TEX_SHOP].h = SK_TEX; }
    for (int i = 0; i < n; i++) {
        if (!tex[r[i].tex].pix) continue;
        for (int q = r[i].first; q < r[i].first + r[i].count; q++) {
            Vtx3 w[4];
            for (int k = 0; k < 4; k++) meshLayerVertex(&r[i].v[q * 4 + k], r[i].oz, &w[k]);
            const Vtx3* t0[3] = { &w[0], &w[1], &w[2] };
            const Vtx3* t1[3] = { &w[0], &w[2], &w[3] };
            drawTri(t0, &tex[r[i].tex], false);
            drawTri(t1, &tex[r[i].tex], false);
            layerQuadsDrawn++;
        }
    }
}

static void setCamera(const C3Camera* cam) {
    // view = Rx(-pitch) * Ry(-yaw) * T(-eye)   (same as gfx3d.c with citro3d)
    float cy = cosf(-cam->yaw), sy = sinf(-cam->yaw), cp = cosf(-cam->pitch), sp = sinf(-cam->pitch);
    float Ry[16] = { cy, 0, sy, 0,  0, 1, 0, 0,  -sy, 0, cy, 0,  0, 0, 0, 1 };
    float Rx[16] = { 1, 0, 0, 0,  0, cp, -sp, 0,  0, sp, cp, 0,  0, 0, 0, 1 };
    float T[16] = { 1, 0, 0, -cam->eye[0],  0, 1, 0, -cam->eye[1],  0, 0, 1, -cam->eye[2],  0, 0, 0, 1 };
    float A[16];
    for (int r = 0; r < 4; r++) for (int c = 0; c < 4; c++) {
        A[r * 4 + c] = 0; for (int k = 0; k < 4; k++) A[r * 4 + c] += Rx[r * 4 + k] * Ry[k * 4 + c];
    }
    for (int r = 0; r < 4; r++) for (int c = 0; c < 4; c++) {
        V[r * 4 + c] = 0; for (int k = 0; k < 4; k++) V[r * 4 + c] += A[r * 4 + k] * T[k * 4 + c];
    }
    float fovy = 62.0f * 3.14159265f / 180.0f, f = 1.0f / tanf(fovy / 2), asp = 400.0f / 240.0f, n = 0.05f, fa = 200.0f;
    float Pm[16] = { f / asp, 0, 0, 0,  0, f, 0, 0,  0, 0, (fa + n) / (n - fa), 2 * fa * n / (n - fa),  0, 0, -1, 0 };
    memcpy(P, Pm, sizeof P);
}

#include "celsky_sw.h"
static bool noCrosshair;
static const C3Camera* fixedCam;     // look from here instead of from the player's eyes
static void render(const C3State* s, const char* dir, const char* name) {
    C3Camera cam;
    for (int i = 0; i < 40; i++) c3Camera(s, &cam);      // let the third-person camera settle
    if (fixedCam) cam = *fixedCam;
    setCamera(&cam);
    // sky: the same animated skybox as the 3DS (scenery.c drawSky3D)
    skyRects = 0;
    celSkyOn = true;                                     // (Celestial: the graphics chip's galaxy, celsky_sw.h)
    bool galaxy = celSkyOn && s->cave == CSKY_WORLD && !cam.inCave;
    if (galaxy) celSwSky(&cam, s->frame, c3Detail);
    if (cam.inCave) memset(fb, 6, sizeof fb);
    else drawSky3D(cam.yaw, cam.pitch, 0.0f, s->frame);
    for (int i = 0; i < W * H; i++) zbuf[i] = 1e30f;
    for (int i = 0; i < 3; i++)                          // (a new day/night bake of the town takes three frames)
        c3Build(s, &cam, rects);
    fogNear = cam.fogNear; fogFar = cam.fogFar;
    memcpy(fogC, cam.fogColor, sizeof fogC);
    if (galaxy) celSwRidge(&cam);
    fogOn = false; drawBatch(TEX_SKYLINE, false);
    fogOn = true;
    for (int t = 0; t < NUM_TEX3; t++) if (t != TEX_SKYLINE && t != TEX_WATER && t != TEX_GLOW) drawBatch(t, false);
    drawLayers();
    drawStatic();
    drawBatch(TEX_WATER, true);
    drawGlow();
    if (galaxy && meshStaticOn()) celSwDust(&cam, s->frame, c3Detail == C3_DETAIL_LOW ? 0.35f : c3Detail == C3_DETAIL_MED ? 0.65f : 1);
    // crosshair
    if (!noCrosshair) for (int i = -4; i <= 4; i++) { unsigned char* o = &fb[(H / 2 * W + W / 2 + i) * 3]; o[0] = o[1] = o[2] = 255; o = &fb[((H / 2 + i) * W + W / 2) * 3]; o[0] = o[1] = o[2] = 255; }
    char path[512];
    snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
    FILE* f = fopen(path, "wb");
    fprintf(f, "P6\n%d %d\n255\n", W, H);
    fwrite(fb, 1, sizeof fb, f);
    fclose(f);
    int q = 0;
    for (int t = 0; t < NUM_TEX3; t++) q += meshQuadCount(t);
    printf("%-28s layer %d, static %d/%d, sky rects %d, quads %d (ores %d, misc %d, facade %d, voxw %d)\n", name, layerQuadsDrawn, staticQuadsDrawn, meshStaticQuads(), skyRects, q, meshQuadCount(TEX_ORES), meshQuadCount(TEX_MISC), meshQuadCount(TEX_FACADE), meshQuadCount(TEX_VOXW));
    for (int t = 0; t < NUM_TEX3; t++) if (meshQuadCount(t) >= MESH_CAP[t]) printf("   !! batch %d full (%d)\n", t, MESH_CAP[t]);
}

static int grid[C3_ROWS * C3_COLS], hp[C3_ROWS * C3_COLS], mhp[C3_ROWS * C3_COLS];

static void setupWorld(int world, C3State* s) {
    scenerySetWorld(world);
    sceneryUpdate();
    // facades
    bool tr[40] = { 0 }; tr[0] = tr[1] = tr[4] = true;
    FacadeInput in = { world, { 0, 0, 0, 0 }, { 2, 3, 4, 1 }, tr, 34 };
    facadesBake(&in, facPix, rects);
    // textures
    SceneryColors sc;
    sceneryWorldColors(&sc);
    Tex3dPalette pal;
    memcpy(pal.grass, sc.grass, 3); memcpy(pal.grassTop, sc.grassTop, 3); memcpy(pal.tuft, sc.tuft, 3);
    memcpy(pal.soil1, sc.soil1, 3); memcpy(pal.soil2, sc.soil2, 3); memcpy(pal.soil3, sc.soil3, 3); memcpy(pal.pebble, sc.pebble, 3);
    memcpy(pal.mtn, sc.mtn, 3); memcpy(pal.mtnShade, sc.mtnShade, 3); memcpy(pal.cap, sc.cap, 3); memcpy(pal.trunk, sc.trunk, 3);
    memcpy(pal.flower, sc.flower, 12);
    riversideWaterColors(world, pal.waterDeep, pal.waterMid, pal.waterTop, pal.waterShine);
    static const unsigned char CW[5][3] = { {150,95,45},{125,85,50},{140,80,35},{90,45,130},{235,240,255} };
    static const unsigned char CT[5][3] = { {140,140,150},{215,225,240},{255,205,60},{255,205,60},{90,230,255} };
    memcpy(pal.chestWood, CW, 15); memcpy(pal.chestTrim, CT, 15);
    for (int t = 0; t < NUM_TX; t++) tex3dBuild(t, txPix[t], &pal);
    static const int MAP[NUM_TX] = { TEX_GRASS, TEX_PATH, TEX_ROCK, TEX_PLANK, TEX_WATER, TEX_DARKWOOD, TEX_MISC, TEX_WALL, TEX_STONE, TEX_ROOF };
    for (int t = 0; t < NUM_TX; t++) {
        tex[MAP[t]].pix = txPix[t]; tex[MAP[t]].w = tex[MAP[t]].h = tex3dSize(t); tex[MAP[t]].repeat = t != TX_MISC;
    }
    tex[TEX_VOXW] = tex[TEX_MISC];      // deco3d voxel models use the misc texture
    deco3dBake(world);
    static uint32_t plazaPix[PLAZA_W * PLAZA_H], plazaHalf[PLAZA_W * PLAZA_H / 2];
    plaza3dBake(world, pal.grass, pal.grassTop, plazaPix);
    tex[TEX_PLAZA].pix = plazaPix; tex[TEX_PLAZA].w = PLAZA_W; tex[TEX_PLAZA].h = PLAZA_H;
    const uint32_t* from = plazaPix; uint32_t* to = plazaHalf;
    for (int l = 0, w = PLAZA_W, h = PLAZA_H; l < PLAZA_MIPS; l++) { plaza3dHalf(from, w, h, to); tex[TEX_PLAZA].half[l] = to; from = to; w /= 2; h /= 2; to += w * h; }
    static uint32_t gatePix[GATE_ATLAS * GATE_ATLAS];
    entrance3dBake(world, gatePix);
    tex[TEX_GATE].pix = gatePix; tex[TEX_GATE].w = tex[TEX_GATE].h = GATE_ATLAS;
    tex[TEX_FACADE].pix = tex[TEX_SKYLINE].pix = facPix;
    tex[TEX_FACADE].w = tex[TEX_SKYLINE].w = FACADE_ATLAS_W; tex[TEX_FACADE].h = tex[TEX_SKYLINE].h = FACADE_ATLAS_H;
    static uint32_t bldgPix[BLDG_ATLAS * BLDG_ATLAS];
    bldg3dPaint(world, bldgPix);
    bldg3dSetTrophies(tr, 34);
    tex[TEX_BLDG].pix = bldgPix; tex[TEX_BLDG].w = tex[TEX_BLDG].h = BLDG_ATLAS;
    static const int TINT[5][4] = { {0,0,0,0},{45,150,8,8},{30,120,200,255},{30,110,230,60},{25,235,200,255} };
    blockArtBake(world, ORE_RGB, TINT[world][0], TINT[world][1], TINT[world][2], TINT[world][3]);
    tex[TEX_ORES].pix = (const uint32_t*)blockArtPixels(); tex[TEX_ORES].w = BLOCKART_W; tex[TEX_ORES].h = BLOCKART_H;

    memset(s, 0, sizeof *s);
    s->cave = world; s->minFloor = 1; s->maxFloor = 100;
    s->grid = grid; s->hp = hp; s->maxHp = mhp;
    s->chestX = -1; s->chestY = -1; s->targetCx = s->targetCy = -1; s->partnerCx = s->partnerCy = -1;
    s->pets[0] = 3; s->pets[1] = -1;
    s->portalOpen = s->templeOpen = true;
    int r, g, b;
    sceneryAmbient(&r, &g, &b);
    s->outside[0] = r / 256.0f; s->outside[1] = g / 256.0f; s->outside[2] = b / 256.0f;
    scenerySkyColor(1.0f, &r, &g, &b);
    s->sky[0] = r / 255.0f; s->sky[1] = g / 255.0f; s->sky[2] = b / 255.0f;
    s->night = sceneryIsNight();
    s->weatherKind = sc.weather;
    memcpy(s->weatherRgb, sc.fly, 3);
}
static void fillFloor(int floor, unsigned seed, int dug) {
    for (int i = 0; i < C3_ROWS * C3_COLS; i++) {
        unsigned h = (unsigned)(i * 2654435761u) ^ (seed * 40503u);
        h ^= h >> 13;
        int ore = 1 + (int)(h % 3 == 0 ? (h >> 4) % (floor < 30 ? 4 : 12) : 0);
        grid[i] = ore; hp[i] = mhp[i] = 10;
    }
    // dig a pocket from the front, like a player would
    for (int k = 0; k < dug; k++) {
        int x = 4 + (k % 6), z = k / 18, y = (k / 6) % 3;
        if (z < CHUNK_D) grid[c3Row(y, z) * C3_COLS + x] = 0;
    }
    hp[c3Row(1, 1) * C3_COLS + 6] = 4;   // a cracked block
}

int main(int argc, char** argv) {
    const char* dir = argc > 1 ? argv[1] : ".";
    c3Init();
    blockArtInit();
    C3State s;

    fakeMs = 300ull * 1000;
    setupWorld(0, &s);
    s.floor = 3; fillFloor(3, 1, 40);
    s.frame = 100;
    c3ResetPlayer();
    render(&s, dir, "w3d_1_town_cave_view");
    c3p.yaw = 1.2f; c3p.x = 2; c3p.z = 18; render(&s, dir, "w3d_2_town_west");
    c3p.yaw = -1.2f; render(&s, dir, "w3d_3_town_east_river");
    c3p.yaw = 3.14159f; c3p.z = 10; render(&s, dir, "w3d_4_town_south_hall");
    c3p.x = 0; c3p.z = 7; c3p.yaw = 0; c3p.pitch = 0.05f; render(&s, dir, "w3d_5_cave_mouth");
    // inside: walking to the face of floor 3
    c3p.z = -ENTRY_LEN - 5 * 2 + 1.5f; c3p.x = 0.5f; c3p.pitch = -0.1f;
    s.targetCx = 6; s.targetCy = c3Row(1, 0);
    render(&s, dir, "w3d_6_cave_floor3_face");
    c3p.thirdPerson = false; render(&s, dir, "w3d_7_cave_first_person");
    c3p.thirdPerson = true;
    c3p.z = -ENTRY_LEN - 3; c3p.yaw = 0; render(&s, dir, "w3d_8_tunnel_walk");
    // golden + chest + boss variety in other worlds
    s.golden = true; s.chestX = 2; s.chestY = c3Row(1, 0); s.chestRarity = 2;
    c3p.z = -ENTRY_LEN - 5 * 2 + 1.5f; c3p.yaw = 0.35f; render(&s, dir, "w3d_9_golden_chest");

    fakeMs = 900ull * 1000;       // night
    setupWorld(1, &s); s.floor = 1; fillFloor(1, 2, 20); s.frame = 200;
    c3ResetPlayer(); c3p.z = 14; render(&s, dir, "w3d_10_crimson_night");
    fakeMs = 300ull * 1000;
    setupWorld(2, &s); s.floor = 1; fillFloor(1, 3, 20); s.frame = 300;
    c3ResetPlayer(); c3p.yaw = 0.6f; render(&s, dir, "w3d_11_frost_day");
    setupWorld(3, &s); s.floor = 1; fillFloor(1, 4, 20); s.frame = 300;
    c3ResetPlayer(); c3p.yaw = -0.6f; render(&s, dir, "w3d_12_fungal_day");
    setupWorld(4, &s); s.floor = 2; fillFloor(1, 5, 30); s.frame = 300;
    c3ResetPlayer(); render(&s, dir, "w3d_13_celestial_day");
    c3p.z = -ENTRY_LEN - 5 + 1.5f; c3p.x = 0; c3p.yaw = 0; render(&s, dir, "w3d_14_celestial_cave");
    return 0;
}
