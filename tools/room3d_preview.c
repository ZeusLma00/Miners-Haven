// PC preview of the 3D Rebirth Room (room3d.c): renders the room's batches and
// cave3d.c's (player, partner, pets) with world3d_preview's software rasterizer.
//   S=source; gcc -O2 -DSCENERY_PREVIEW -Itools -I$S tools/room3d_preview.c $S/room3d.c $S/room3d_tex.c 
//     $S/cave3d.c $S/entrance3d.c $S/amb3d.c $S/boss3d.c $S/cart3d.c $S/mesh3d.c $S/tex3d.c $S/facades.c $S/facades_scn.c $S/facades_riv.c $S/bldg3d.c $S/bldg3d_tex.c $S/plaza3d.c $S/plaza3d_tex.c $S/plaza3d_rim.c 
//     $S/scenery.c $S/worldsky.c $S/skythings.c $S/skyart_*.c $S/riverside.c $S/blockart.c $S/blockart_data.c (+ the 3D part files) -lm -lz -o room3d_preview
//   ./room3d_preview outdir
#include "room3d.h"
#include "rebmods.h"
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
            uint32_t p = t->pix[ty * t->w + tx];
            int alpha = p & 255;
            if (!blend && alpha <= 128) continue;
            if (blend && alpha == 0) continue;                   // alpha test
            float r = (p >> 24) / 255.0f * cr, g = ((p >> 16) & 255) / 255.0f * cg, bb = ((p >> 8) & 255) / 255.0f * cb;
            if (fogOn) {
                float f = (d - fogNear) / (fogFar - fogNear);
                f = f < 0 ? 0 : f > 1 ? 1 : f;
                r = r + (fogC[0] - r) * f; g = g + (fogC[1] - g) * f; bb = bb + (fogC[2] - bb) * f;
            }
            unsigned char* o = &fb[(y * W + x) * 3];
            float rr = fminf(1, r) * 255, gg = fminf(1, g) * 255, b2 = fminf(1, bb) * 255;
            if (blend) {                                            // additive (the room's glow batch)
                float a = alpha / 255.0f;
                o[0] = (unsigned char)fminf(255, o[0] + rr * a); o[1] = (unsigned char)fminf(255, o[1] + gg * a); o[2] = (unsigned char)fminf(255, o[2] + b2 * a);
            } else {
                o[0] = (unsigned char)rr; o[1] = (unsigned char)gg; o[2] = (unsigned char)b2;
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


static void drawB(Batch3* b, const Tex* t, bool blend) {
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
    drawB(r3Batch(R3B_STATIC), &roomTex, false);
    drawB(r3Batch(R3B_DYNAMIC), &roomTex, false);
    // (the rebirth blast has its own preview: tools/blast3d_preview.c)
    drawB(r3Batch(R3B_GLOW), &roomTex, true);
    char path[512];
    snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
    FILE* f = fopen(path, "wb");
    fprintf(f, "P6\n%d %d\n255\n", W, H);
    fwrite(fb, 1, sizeof fb, f);
    fclose(f);
    printf("%-26s static %d dynamic %d glow %d  facade %d misc %d\n", name, r3Batch(R3B_STATIC)->n / 4, r3Batch(R3B_DYNAMIC)->n / 4,
           r3Batch(R3B_GLOW)->n / 4, meshQuadCount(TEX_FACADE), meshQuadCount(TEX_MISC));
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
    s.pets[0] = 3; s.pets[1] = -1; s.room = ROOM_REBIRTH; s.frame = 100;
    float x, z, yaw;
    r3StartPos(&x, &z, &yaw);
    c3EnterRoom(ROOM_REBIRTH, x, z, yaw);
    c3p.thirdPerson = true;
    render(&s, dir, "room_1_enter");
    c3p.z = R3_ORIGIN_Z - 11.0f; s.frame = 160; render(&s, dir, "room_2_hall");
    c3p.z = R3_ORIGIN_Z - 18.4f; c3p.pitch = 0.12f; r3SetState(R3_TALK_ASK, 0); s.frame = 260;
    for (int i = 0; i < 30; i++) { s.frame++; C3Camera cc; c3Camera(&s, &cc); c3Build(&s, &cc, rects); }
    render(&s, dir, "room_3_guide_talk");
    c3p.thirdPerson = false; c3p.pitch = 0.2f; render(&s, dir, "room_4_guide_first_person");
    c3p.thirdPerson = true; r3SetState(0, 0);
    c3p.z = R3_ORIGIN_Z - 9.0f; c3p.x = 3.0f; c3p.yaw = 2.6f; c3p.pitch = 0.05f; render(&s, dir, "room_5_back_to_portal");
    c3p.z = R3_ORIGIN_Z - 13.5f; c3p.x = -2.6f; c3p.yaw = -0.7f; c3p.pitch = 0.35f; render(&s, dir, "room_6_circle_shafts");
    s.partner = true; s.partnerX = R3_ORIGIN_X + 1.2f; s.partnerZ = R3_ORIGIN_Z - 17.0f; s.partnerYaw = 0;
    c3p.x = -1.0f; c3p.z = R3_ORIGIN_Z - 15.0f; c3p.yaw = 0.15f; c3p.pitch = 0.05f; r3SetState(R3_TALK_WAIT, 0); render(&s, dir, "room_7_coop");
    // the Star Altar (chase #50) against the left wall
    r3SetState(R3_TALK_NONE, 0);
    c3p.x = 0.6f; c3p.z = R3_ORIGIN_Z - 13.0f; c3p.yaw = 1.75f; c3p.pitch = 0.1f; s.frame = 300; render(&s, dir, "room_8_star_altar");
    c3p.thirdPerson = false; c3p.x = -2.7f; c3p.z = R3_ORIGIN_Z - 9.2f; c3p.yaw = 1.2f; c3p.pitch = 0.08f; s.frame = 330;
    render(&s, dir, "room_9_star_altar_close");
    // the emblem of the run's modifier over the altar (rebmods.c)
    static const int EM[4] = { MOD_ANGLER, MOD_TREASURE, MOD_BREW, MOD_HARD };
    for (int i = 0; i < 4; i++) {
        char nm[40];
        snprintf(nm, sizeof nm, "room_10_emblem_%d", i);
        r3SetAltarEmblem(EM[i]);
        for (int f = 0; f < 30; f++) { s.frame++; C3Camera cc; c3Camera(&s, &cc); c3Build(&s, &cc, rects); r3Build(&s, &cc); }
        c3p.z = R3_ORIGIN_Z - (i & 1 ? 9.0f : 11.2f); c3p.x = -2.0f; c3p.yaw = i & 1 ? 1.2f : 1.85f; c3p.pitch = 0.22f;
        render(&s, dir, nm);
    }
    c3p.thirdPerson = true;
    return 0;
}
