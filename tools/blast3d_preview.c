// PC preview of the rebirth blast in the 3D Rebirth Room (room3d.c buildBlast, chase #41)
// Build like room3d_preview.c. Writes blast_*.ppm (with main.c drawFx's white flash / fade on top).
// (based on room3d_preview.c): renders the room's batches and
// cave3d.c's (player, partner, pets) with world3d_preview's software rasterizer.
//   S=source; gcc -O2 -DSCENERY_PREVIEW -Itools -I$S tools/room3d_preview.c $S/room3d.c $S/room3d_tex.c 
//     $S/cave3d.c $S/entrance3d.c $S/amb3d.c $S/boss3d.c $S/cart3d.c $S/mesh3d.c $S/tex3d.c $S/facades.c $S/facades_scn.c $S/facades_riv.c $S/bldg3d.c $S/bldg3d_tex.c $S/plaza3d.c $S/plaza3d_tex.c $S/plaza3d_rim.c 
//     $S/scenery.c $S/worldsky.c $S/skythings.c $S/skyart_*.c $S/riverside.c $S/blockart.c $S/blockart_data.c (+ the 3D part files) -lm -lz -o room3d_preview
//   ./room3d_preview outdir
#include "room3d.h"
#include "cave3d.h"
#include "facades.h"
#include "tex3d.h"
#include "blockart.h"
#include "riverside.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "ore_rgb.h"

static uint64_t fakeMs;
uint64_t osGetTime(void) { return fakeMs; }
bool C2D_DrawRectSolid(float x, float y, float z, float w, float h, uint32_t c) { (void)x; (void)y; (void)z; (void)w; (void)h; (void)c; return true; }

#define W 400
#define H 240
static float zbuf[W * H];
static unsigned char fb[W * H * 3];

typedef struct { const uint32_t* pix; int w, h; bool repeat; } Tex;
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

// blend: 0 solid, 1 added (glows), 2 smoke (see-through), 3 the fire's light on the walls (added, times tint)
static float tint[3];
static long  filled;                 // pixels blended (overdraw)
static uint32_t texel(const Tex* t, int x, int y) {
    x = x < 0 ? 0 : x >= t->w ? t->w - 1 : x; y = y < 0 ? 0 : y >= t->h ? t->h - 1 : y;
    return t->pix[y * t->w + x];
}
static uint32_t smoothTexel(const Tex* t, float u, float v) {      // = GPU_LINEAR
    float x = u * t->w - 0.5f, y = v * t->h - 0.5f;
    int ix = (int)floorf(x), iy = (int)floorf(y);
    float fx = x - ix, fy = y - iy;
    uint32_t p[4] = { texel(t, ix, iy), texel(t, ix + 1, iy), texel(t, ix, iy + 1), texel(t, ix + 1, iy + 1) }, o = 0;
    for (int s = 0; s < 32; s += 8) {
        float a = ((p[0] >> s) & 255) * (1 - fx) + ((p[1] >> s) & 255) * fx, b = ((p[2] >> s) & 255) * (1 - fx) + ((p[3] >> s) & 255) * fx;
        o |= (uint32_t)(a + (b - a) * fy + 0.5f) << s;
    }
    return o;
}
static bool linear;
static float dim = 1;
static void rasterTri(const SV* a, const SV* b, const SV* c, const Tex* t, int blend) {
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
            if (z >= zbuf[y * W + x]) continue;
            float u = (w0 * a->u / a->w + w1 * b->u / b->w + w2 * c->u / c->w) / iw;
            float v = (w0 * a->v / a->w + w1 * b->v / b->w + w2 * c->v / c->w) / iw;
            float d = (w0 * a->d / a->w + w1 * b->d / b->w + w2 * c->d / c->w) / iw;
            float cr = (w0 * a->r / a->w + w1 * b->r / b->w + w2 * c->r / c->w) / iw;
            float cg = (w0 * a->g / a->w + w1 * b->g / b->w + w2 * c->g / c->w) / iw;
            float cb = (w0 * a->b / a->w + w1 * b->b / b->w + w2 * c->b / c->w) / iw;
            // v = 1 is row 0 (top), like the 3DS textures
            float tu = u, tv = 1.0f - v;
            if (t->repeat) { tu -= floorf(tu); tv -= floorf(tv); }
            int tx = (int)(tu * t->w), ty = (int)(tv * t->h);
            if (tx < 0) tx = 0;
            if (tx >= t->w) tx = t->w - 1;
            if (ty < 0) ty = 0;
            if (ty >= t->h) ty = t->h - 1;
            uint32_t p = linear ? smoothTexel(t, tu, tv) : t->pix[ty * t->w + tx];
            if (blend) filled++;
            int alpha = p & 255;
            if (!blend && alpha <= 128) continue;
            if (blend && alpha == 0) continue;                   // alpha test
            float r = (p >> 24) / 255.0f * cr, g = ((p >> 16) & 255) / 255.0f * cg, bb = ((p >> 8) & 255) / 255.0f * cb;
            if (blend == 3) { r = fminf(1, fminf(1, r) * tint[0] * 4); g = fminf(1, fminf(1, g) * tint[1] * 4); bb = fminf(1, fminf(1, bb) * tint[2] * 4); }
            else if (fogOn) {
                float f = (d - fogNear) / (fogFar - fogNear);
                f = f < 0 ? 0 : f > 1 ? 1 : f;
                r = r + (fogC[0] - r) * f; g = g + (fogC[1] - g) * f; bb = bb + (fogC[2] - bb) * f;
            }
            r *= dim; g *= dim; bb *= dim;
            unsigned char* o = &fb[(y * W + x) * 3];
            float rr = fminf(1, r) * 255, gg = fminf(1, g) * 255, b2 = fminf(1, bb) * 255;
            if (blend == 2) {
                float a = alpha / 255.0f;
                o[0] = (unsigned char)(o[0] * (1 - a) + rr * a); o[1] = (unsigned char)(o[1] * (1 - a) + gg * a); o[2] = (unsigned char)(o[2] * (1 - a) + b2 * a);
            } else if (blend) {                                     // additive (the room's glow batch)
                float a = alpha / 255.0f;
                o[0] = (unsigned char)fminf(255, o[0] + rr * a); o[1] = (unsigned char)fminf(255, o[1] + gg * a); o[2] = (unsigned char)fminf(255, o[2] + b2 * a);
            } else {
                o[0] = (unsigned char)rr; o[1] = (unsigned char)gg; o[2] = (unsigned char)b2;
                zbuf[y * W + x] = z;
            }
        }
}

// clip a triangle against the near plane (view z < -near) then raster
static void drawTri(const Vtx3* in[3], const Tex* t, int blend) {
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

static void drawBatch(int texId, int blend) {
    Batch3* b = meshBatch(texId);
    for (int q = 0; q + 3 < b->n; q += 4) {
        const Vtx3* t0[3] = { &b->v[q], &b->v[q + 1], &b->v[q + 2] };
        const Vtx3* t1[3] = { &b->v[q], &b->v[q + 2], &b->v[q + 3] };
        drawTri(t0, &tex[texId], blend);
        drawTri(t1, &tex[texId], blend);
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


static void drawB(Batch3* b, const Tex* t, int blend) {
    for (int q = 0; q + 3 < b->n; q += 4) {
        Vtx3 w[4];                                        // (room -> world coordinates)
        for (int k = 0; k < 4; k++) { w[k] = b->v[q + k]; w[k].x += R3_ORIGIN_X; w[k].z += R3_ORIGIN_Z; }
        const Vtx3* t0[3] = { &w[0], &w[1], &w[2] };
        const Vtx3* t1[3] = { &w[0], &w[2], &w[3] };
        drawTri(t0, t, blend);
        drawTri(t1, t, blend);
    }
}

// parts other threads are still writing: weak stand-ins so the preview links either way
__attribute__((weak)) bool places3dTownSolid(const C3State* s, float x, float z) { (void)s; (void)x; (void)z; return false; }
__attribute__((weak)) int places3dTownSpot(const C3State* s, int best, float d) { (void)s; (void)d; return best; }
__attribute__((weak)) int places3dRoomSpot(const C3State* s) { (void)s; return 0; }
__attribute__((weak)) void places3dSpotLabel(int spot, float out[3]) { (void)spot; out[0] = out[1] = out[2] = 0; }
__attribute__((weak)) const char* places3dSpotName(int spot) { (void)spot; return ""; }
__attribute__((weak)) void places3dBuildTown(const C3State* s) { (void)s; }
__attribute__((weak)) bool places3dKeepClear(float x, float z) { (void)x; (void)z; return false; }

static uint32_t roomPix[R3_ATLAS * R3_ATLAS];
static Tex roomTex = { roomPix, R3_ATLAS, R3_ATLAS, false };
static int grid[C3_ROWS * C3_COLS], hp[C3_ROWS * C3_COLS], mhp[C3_ROWS * C3_COLS];

static void render(C3State* s, const char* dir, const char* name) {
    C3Camera cam;
    for (int i = 0; i < 40; i++) c3Camera(s, &cam);
    setCamera(&cam);
    for (int i = 0; i < W * H; i++) { zbuf[i] = 1e30f; fb[i * 3] = 6; fb[i * 3 + 1] = 3; fb[i * 3 + 2] = 12; }
    c3Build(s, &cam, rects);
    fogNear = cam.fogNear; fogFar = cam.fogFar; memcpy(fogC, cam.fogColor, sizeof fogC); fogOn = true;
    for (int t = 0; t < NUM_TEX3; t++) if (t != TEX_SKYLINE && t != TEX_WATER) drawBatch(t, false);
    dim = r3BlastDim();
    drawB(r3Batch(R3B_STATIC), &roomTex, false);
    dim = 1;
    drawB(r3Batch(R3B_DYNAMIC), &roomTex, false);
    filled = 0;
    if (r3BlastLight()) { r3BlastTint(tint); drawB(r3BlastLight(), &roomTex, 3); }
    linear = r3Batch(R3B_SMOKE)->n > 0;
    drawB(r3Batch(R3B_SMOKE), &roomTex, 2);
    drawB(r3Batch(R3B_GLOW), &roomTex, 1);
    linear = false;
    char path[512];
    snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
    FILE* f = fopen(path, "wb");
    fprintf(f, "P6\n%d %d\n255\n", W, H);
    fwrite(fb, 1, sizeof fb, f);
    fclose(f);
    printf("%-18s blended %4.1f screens  light %d smoke %d static %d dynamic %d glow %d  facade %d misc %d\n", name, filled / (float)(W * H),
           r3BlastLight() ? r3BlastLight()->n / 4 : 0, r3Batch(R3B_SMOKE)->n / 4, r3Batch(R3B_STATIC)->n / 4, r3Batch(R3B_DYNAMIC)->n / 4,
           r3Batch(R3B_GLOW)->n / 4, meshQuadCount(TEX_FACADE), meshQuadCount(TEX_MISC));
}


static void overlay(int t) {            // = main.c drawFx (FX_* timeline)
    int r = 255, g = 255, b = 255, a = 0;
    if (t < 12)       { a = 235 - t * 18; g = 250; b = 230; }
    else if (t < 106) { a = 0; }
    else if (t < 132) { a = 255 * (t - 106) / 26; g = 240; b = 215; }
    else if (t < 156) { r = g = b = 255 * (156 - t) / 24; a = 255; }
    else              { r = g = b = 0; a = 255; }
    for (int i = 0; i < W * H; i++) {
        fb[i * 3]     = (unsigned char)((fb[i * 3] * (255 - a) + r * a) / 255);
        fb[i * 3 + 1] = (unsigned char)((fb[i * 3 + 1] * (255 - a) + g * a) / 255);
        fb[i * 3 + 2] = (unsigned char)((fb[i * 3 + 2] * (255 - a) + b * a) / 255);
    }
}
static void shot(C3State* s, const char* dir, int t, const char* tag) {
    r3SetState(R3_TALK_NONE, t);
    s->frame = 1000 + t;
    char nm[64]; snprintf(nm, sizeof nm, "blast_%s_t%03d", tag, t);
    render(s, dir, nm);
    overlay(t);
    char path[512];
    snprintf(path, sizeof path, "%s/%s.ppm", dir, nm);
    FILE* f = fopen(path, "wb");
    fprintf(f, "P6\n%d %d\n255\n", W, H);
    fwrite(fb, 1, sizeof fb, f);
    fclose(f);
}

int main(int argc, char** argv) {
    const char* dir = argc > 1 ? argv[1] : ".";
    c3Init();
    blockArtInit();
    fakeMs = 300ull * 1000;
    scenerySetWorld(0);
    sceneryUpdate();
    bool tr[40] = { 0 };
    FacadeInput in = { 0, { 0, 0, 0, 0 }, { 2, 3, 4, 1 }, tr, 34 };
    facadesBake(&in, facPix, rects);
    tex[TEX_FACADE].pix = facPix; tex[TEX_FACADE].w = FACADE_ATLAS_W; tex[TEX_FACADE].h = FACADE_ATLAS_H;
    Tex3dPalette pal; memset(&pal, 128, sizeof pal);
    tex3dBuild(TX_MISC, txPix[TX_MISC], &pal);
    tex[TEX_MISC].pix = txPix[TX_MISC]; tex[TEX_MISC].w = tex[TEX_MISC].h = TX_MISC_SIZE;
    r3TexBake(roomPix);
    r3Register();
    C3State s; memset(&s, 0, sizeof s);
    s.minFloor = 1; s.maxFloor = 100; s.floor = 1; s.grid = grid; s.hp = hp; s.maxHp = mhp;
    s.chestX = s.chestY = -1; s.targetCx = s.targetCy = s.partnerCx = s.partnerCy = -1;
    s.pets[0] = -1; s.pets[1] = -1; s.room = ROOM_REBIRTH; s.frame = 100;
    float x, z, yaw;
    r3StartPos(&x, &z, &yaw);
    c3EnterRoom(ROOM_REBIRTH, x, z, yaw);
    // where you say yes: up against the dais, in front of the guide (main.c startRebirth turns you to the circle);
    // the blast's own camera does the rest (room3d.c blastFilm), wherever you stand. argv[2] = every Nth frame, for a video
    static const int T[] = { 2, 5, 9, 14, 20, 28, 38, 50, 60, 70, 78, 88, 98, 108, 120 };
    static const struct { const char* tag; float x, z; bool third; } SPOT[] = {
        { "dais", 0, -20.2f, true }, { "first", 0, -18.4f, false }, { "side", 3.2f, -18.6f, true }, { "door", 0.6f, -4.5f, true } };
    int step = argc > 2 ? atoi(argv[2]) : 0;
    for (int k = 0; k < (step ? 1 : 4); k++) {
        c3p.thirdPerson = SPOT[k].third; c3p.x = R3_ORIGIN_X + SPOT[k].x; c3p.z = R3_ORIGIN_Z + SPOT[k].z;
        c3p.yaw = atan2f(SPOT[k].x, SPOT[k].z - R3_CIRCLE_Z); c3p.pitch = 0.22f;
        if (step) for (int t = 1; t < 160; t += step) shot(&s, dir, t, SPOT[k].tag);
        else for (unsigned i = 0; i < sizeof T / sizeof T[0]; i++) shot(&s, dir, T[i], SPOT[k].tag);
        r3SetState(R3_TALK_NONE, 0);
    }
    return 0;
}
