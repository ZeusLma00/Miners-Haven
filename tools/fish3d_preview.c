// PC preview of the 3D fishing scene (3D beta). Runs the real fish3d_geom.c
// through a tiny software rasterizer, over a stand-in Riverside (ground,
// river, dock and a placeholder miner, laid out like the 3D engine's), and
// writes raw 400x240 RGB frames that tools/fish3d_preview.py turns into PNGs.
//   gcc -O2 -Isource tools/fish3d_preview.c source/{fish3d_geom,fishart,vox3d,mesh3d,tex3d}.c -DSCENERY_PREVIEW -Itools -lm -o /tmp/f3p && /tmp/f3p outdir
#include "fish3d_types.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define W 400
#define H 240
#define SS 2                       // supersampling
#define RW (W * SS)
#define RH (H * SS)

static float colr[RH][RW][3];
static float zb[RH][RW];
static float M[16];                // view-projection

typedef struct { float x, y, z; } V;
static V vsub(V a, V b) { V r = { a.x - b.x, a.y - b.y, a.z - b.z }; return r; }
static V vcross(V a, V b) { V r = { a.y * b.z - a.z * b.y, a.z * b.x - a.x * b.z, a.x * b.y - a.y * b.x }; return r; }
static V vnorm(V a) { float l = sqrtf(a.x * a.x + a.y * a.y + a.z * a.z); V r = { a.x / l, a.y / l, a.z / l }; return r; }
static float vdot(V a, V b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static V camR, camU;

static void setCamera(const float eye[3], const float tgt[3]) {
    V e = { eye[0], eye[1], eye[2] }, t = { tgt[0], tgt[1], tgt[2] }, up = { 0, 1, 0 };
    V f = vnorm(vsub(t, e)), r = vnorm(vcross(f, up)), u = vcross(r, f);
    camR = r; camU = u;
    float fov = 52 * 3.14159f / 180, a = (float)W / H, n = 0.05f, fa = 100;
    float ct = 1 / tanf(fov / 2);
    float view[16] = { r.x, r.y, r.z, -vdot(r, e),  u.x, u.y, u.z, -vdot(u, e),  -f.x, -f.y, -f.z, vdot(f, e),  0, 0, 0, 1 };
    float proj[16] = { ct / a, 0, 0, 0,  0, ct, 0, 0,  0, 0, (fa + n) / (n - fa), 2 * fa * n / (n - fa),  0, 0, -1, 0 };
    for (int i = 0; i < 4; i++) for (int j = 0; j < 4; j++) {
        float s = 0;
        for (int k = 0; k < 4; k++) s += proj[i * 4 + k] * view[k * 4 + j];
        M[i * 4 + j] = s;
    }
}

static void tri(const F3Vtx* a, const F3Vtx* b, const F3Vtx* c, int blend) {
    const F3Vtx* p[3] = { a, b, c };
    float sx[3], sy[3], sz[3];
    for (int i = 0; i < 3; i++) {
        float x = p[i]->x, y = p[i]->y, z = p[i]->z;
        float cx = M[0] * x + M[1] * y + M[2] * z + M[3];
        float cy = M[4] * x + M[5] * y + M[6] * z + M[7];
        float cz = M[8] * x + M[9] * y + M[10] * z + M[11];
        float cw = M[12] * x + M[13] * y + M[14] * z + M[15];
        if (cw < 0.06f) return;
        sx[i] = (cx / cw * 0.5f + 0.5f) * RW;
        sy[i] = (1 - (cy / cw * 0.5f + 0.5f)) * RH;
        sz[i] = cz / cw;
    }
    float area = (sx[1] - sx[0]) * (sy[2] - sy[0]) - (sx[2] - sx[0]) * (sy[1] - sy[0]);
    if (fabsf(area) < 1e-6f) return;
    int x0 = (int)floorf(fminf(sx[0], fminf(sx[1], sx[2]))), x1 = (int)ceilf(fmaxf(sx[0], fmaxf(sx[1], sx[2])));
    int y0 = (int)floorf(fminf(sy[0], fminf(sy[1], sy[2]))), y1 = (int)ceilf(fmaxf(sy[0], fmaxf(sy[1], sy[2])));
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > RW - 1) x1 = RW - 1;
    if (y1 > RH - 1) y1 = RH - 1;
    for (int y = y0; y <= y1; y++)
        for (int x = x0; x <= x1; x++) {
            float px = x + 0.5f, py = y + 0.5f;
            float w0 = ((sx[1] - px) * (sy[2] - py) - (sx[2] - px) * (sy[1] - py)) / area;
            float w1 = ((sx[2] - px) * (sy[0] - py) - (sx[0] - px) * (sy[2] - py)) / area;
            float w2 = 1 - w0 - w1;
            if (w0 < 0 || w1 < 0 || w2 < 0) continue;
            float z = w0 * sz[0] + w1 * sz[1] + w2 * sz[2];
            if (z >= zb[y][x]) continue;
            float al = a->a;
            if (!blend) { zb[y][x] = z; al = 1; }
            colr[y][x][0] = colr[y][x][0] * (1 - al) + a->r * al;
            colr[y][x][1] = colr[y][x][1] * (1 - al) + a->g * al;
            colr[y][x][2] = colr[y][x][2] * (1 - al) + a->b * al;
        }
}
static void drawList(const F3Vtx* v, int start, int count, int blend) {
    for (int i = start; i + 2 < start + count; i += 3) tri(&v[i], &v[i + 1], &v[i + 2], blend);
}

// ---- stand-in Riverside ----
static F3Vtx sc[200000];
static int scN;
static void sq1(float ax, float ay, float az, float bx, float by, float bz, float cx, float cy, float cz, float dx, float dy, float dz,
               float r, float g, float b, float a) {
    F3Vtx p[4] = { { ax, ay, az, r, g, b, a }, { bx, by, bz, r, g, b, a }, { cx, cy, cz, r, g, b, a }, { dx, dy, dz, r, g, b, a } };
    sc[scN++] = p[0]; sc[scN++] = p[1]; sc[scN++] = p[2];
    sc[scN++] = p[0]; sc[scN++] = p[2]; sc[scN++] = p[3];
}
// big quads are cut into small tiles (the preview rasterizer drops triangles that reach behind the camera)
static void sq(float ax, float ay, float az, float bx, float by, float bz, float cx, float cy, float cz, float dx, float dy, float dz,
               float r, float g, float b, float a) {
    float lu = sqrtf((bx-ax)*(bx-ax)+(by-ay)*(by-ay)+(bz-az)*(bz-az)), lv = sqrtf((dx-ax)*(dx-ax)+(dy-ay)*(dy-ay)+(dz-az)*(dz-az));
    int nu = (int)(lu / 1.5f) + 1, nv = (int)(lv / 1.5f) + 1;
    for (int j = 0; j < nv; j++) for (int i = 0; i < nu; i++) {
        float u0 = (float)i / nu, u1 = (float)(i + 1) / nu, v0 = (float)j / nv, v1 = (float)(j + 1) / nv;
#define PT(u, v, k) (a##k + (b##k - a##k) * (u) + (d##k - a##k) * (v) + (c##k - b##k - d##k + a##k) * (u) * (v))
        sq1(PT(u0, v0, x), PT(u0, v0, y), PT(u0, v0, z), PT(u1, v0, x), PT(u1, v0, y), PT(u1, v0, z),
            PT(u1, v1, x), PT(u1, v1, y), PT(u1, v1, z), PT(u0, v1, x), PT(u0, v1, y), PT(u0, v1, z), r, g, b, a);
#undef PT
    }
}
static void cube(float x0, float y0, float z0, float x1, float y1, float z1, float r, float g, float b, const float L[3]) {
    float R = r * L[0], G = g * L[1], B = b * L[2];
    sq(x0, y1, z0, x1, y1, z0, x1, y1, z1, x0, y1, z1, R, G, B, 1);
    sq(x0, y0, z0, x1, y0, z0, x1, y1, z0, x0, y1, z0, R * .7f, G * .7f, B * .7f, 1);
    sq(x0, y0, z1, x1, y0, z1, x1, y1, z1, x0, y1, z1, R * .7f, G * .7f, B * .7f, 1);
    sq(x0, y0, z0, x0, y0, z1, x0, y1, z1, x0, y1, z0, R * .82f, G * .82f, B * .82f, 1);
    sq(x1, y0, z0, x1, y0, z1, x1, y1, z1, x1, y1, z0, R * .82f, G * .82f, B * .82f, 1);
}
typedef struct { unsigned char deep[3], mid[3], top[3], shine[3], mud[3], grass[3], wood[3]; } WaterLook;
static const WaterLook WATER[5] = {     // riverside.c's colors per world
    { { 30, 70, 140 },  { 46, 104, 182 }, { 84, 150, 220 }, { 200, 235, 255 }, { 74, 56, 40 },  { 70, 130, 60 },  { 120, 84, 50 } },
    { { 60, 10, 18 },   { 104, 22, 32 },  { 150, 46, 50 },  { 255, 150, 120 }, { 64, 30, 30 },  { 110, 40, 40 },  { 60, 24, 24 } },
    { { 50, 100, 150 }, { 90, 150, 200 }, { 160, 210, 240 }, { 255, 255, 255 }, { 100, 110, 132 }, { 200, 220, 240 }, { 150, 170, 200 } },
    { { 20, 50, 34 },   { 36, 90, 56 },   { 70, 140, 90 },  { 180, 255, 160 }, { 60, 44, 60 },  { 90, 150, 70 },  { 210, 90, 170 } },
    { { 30, 16, 80 },   { 56, 36, 130 },  { 100, 80, 190 }, { 255, 240, 180 }, { 130, 110, 166 }, { 160, 200, 255 }, { 255, 230, 140 } },
};
#define C(a, i) ((a)[i] / 255.0f)
static int scWaterStart, scWaterN;
static void buildScene(int world, const float L[3]) {
    const WaterLook* w = &WATER[world];
    scN = 0;
    float gr = C(w->grass, 0), gg = C(w->grass, 1), gb = C(w->grass, 2);
    for (int i = 0; i < 12; i++) {             // ground both sides of the river, in stripes
        float z0 = -20 + i * 7, z1 = z0 + 7, k = (i % 2) ? 1.0f : 0.93f;
        sq(-20, 0, z0, 21, 0, z0, 21, 0, z1, -20, 0, z1, gr * k * L[0], gg * k * L[1], gb * k * L[2], 1);
        sq(34, 0, z0, 70, 0, z0, 70, 0, z1, 34, 0, z1, gr * k * L[0], gg * k * L[1], gb * k * L[2], 1);
    }
    float mr = C(w->mud, 0), mg = C(w->mud, 1), mb = C(w->mud, 2);
    sq(21, 0, -20, 21, -1.5f, -20, 21, -1.5f, 64, 21, 0, 64, mr * .8f * L[0], mg * .8f * L[1], mb * .8f * L[2], 1);
    sq(34, 0, -20, 34, -1.5f, -20, 34, -1.5f, 64, 34, 0, 64, mr * .8f * L[0], mg * .8f * L[1], mb * .8f * L[2], 1);
    sq(21, -1.5f, -20, 34, -1.5f, -20, 34, -1.5f, 64, 21, -1.5f, 64, mr * .6f * L[0], mg * .6f * L[1], mb * .6f * L[2], 1);
    for (int i = 0; i < 40; i++) {             // pebbles on the riverbed
        float x = 21.5f + (i * 37 % 120) / 10.0f, z = (i * 53 % 400) / 10.0f;
        cube(x, -1.5f, z, x + 0.25f, -1.35f, z + 0.2f, mr * 1.3f, mg * 1.3f, mb * 1.3f, L);
    }
    float wr = C(w->wood, 0), wg = C(w->wood, 1), wb = C(w->wood, 2);
    for (int i = 0; i < 14; i++)                // dock planks
        cube(19 + i * 0.5f, 0.05f, 13, 19 + i * 0.5f + 0.46f, 0.15f, 15, wr * ((i % 2) ? 1 : .88f), wg * ((i % 2) ? 1 : .88f), wb * ((i % 2) ? 1 : .88f), L);
    for (int i = 0; i < 3; i++) {               // posts
        cube(21.5f + i * 2, -1.5f, 12.9f, 21.7f + i * 2, 0.05f, 13.1f, wr * .7f, wg * .7f, wb * .7f, L);
        cube(21.5f + i * 2, -1.5f, 14.9f, 21.7f + i * 2, 0.05f, 15.1f, wr * .7f, wg * .7f, wb * .7f, L);
    }
    for (int i = 0; i < 9; i++) {               // trees on the far bank
        float x = 37 + (i * 29 % 50) / 10.0f, z = 2 + i * 4.3f;
        cube(x, 0, z, x + 0.4f, 1.2f, z + 0.4f, 0.45f, 0.3f, 0.18f, L);
        cube(x - 0.7f, 1.2f, z - 0.7f, x + 1.1f, 2.8f, z + 1.1f, gr * .7f, gg * .8f, gb * .7f, L);
    }
    // placeholder miner (the game shows your Wardrobe sprite here)
    float px = 25.5f, pz = 14;
    cube(px - 0.18f, 0.15f, pz - 0.12f, px + 0.18f, 0.45f, pz + 0.12f, 0.59f, 0.37f, 0.22f, L);
    cube(px - 0.2f, 0.45f, pz - 0.14f, px + 0.2f, 0.85f, pz + 0.14f, 0.27f, 0.47f, 0.78f, L);
    cube(px - 0.16f, 0.85f, pz - 0.14f, px + 0.16f, 1.15f, pz + 0.14f, 0.94f, 0.75f, 0.59f, L);
    cube(px - 0.2f, 1.12f, pz - 0.18f, px + 0.2f, 1.28f, pz + 0.18f, 0.94f, 0.78f, 0.24f, L);
    // water (drawn later, see-through)
    scWaterStart = scN;
    sq(21, -0.25f, -20, 34, -0.25f, -20, 34, -0.25f, 64, 21, -0.25f, 64, C(w->mid, 0) * L[0], C(w->mid, 1) * L[1], C(w->mid, 2) * L[2], 0.62f);
    for (int i = 0; i < 18; i++) {             // shine streaks
        float x = 21.5f + (i * 41 % 115) / 10.0f, z = (i * 67 % 420) / 10.0f;
        sq(x, -0.24f, z, x + 0.9f, -0.24f, z, x + 0.9f, -0.24f, z + 0.08f, x, -0.24f, z + 0.08f, C(w->shine, 0), C(w->shine, 1), C(w->shine, 2), 0.45f);
    }
    scWaterN = scN - scWaterStart;
}

static F3Vtx fb[26000];
static void render(const char* path, int world, const float L[3], const float sky0[3], const float sky1[3],
                   const Fish3DView* v, const Fish3DState* s, const float eye[3], const float tgt[3]) {
    setCamera(eye, tgt);
    for (int y = 0; y < RH; y++) for (int x = 0; x < RW; x++) {
        float t = (float)y / RH;
        for (int k = 0; k < 3; k++) colr[y][x][k] = sky0[k] * (1 - t) + sky1[k] * t;
        zb[y][x] = 1e9f;
    }
    buildScene(world, L);
    float r[3] = { camR.x, camR.y, camR.z }, u[3] = { camU.x, camU.y, camU.z };
    F3Lists ls;
    f3Build(fb, 26000, v, s, NULL, r, u, &ls);
    drawList(sc, 0, scWaterStart, 0);
    drawList(fb, ls.underOpaque.start, ls.underOpaque.count, 0);
    drawList(fb, ls.underAlpha.start, ls.underAlpha.count, 1);
    drawList(sc, scWaterStart, scWaterN, 1);
    drawList(fb, ls.overOpaque.start, ls.overOpaque.count, 0);
    drawList(fb, ls.overAlpha.start, ls.overAlpha.count, 1);
    FILE* f = fopen(path, "wb");
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        float c[3] = { 0, 0, 0 };
        for (int j = 0; j < SS; j++) for (int i = 0; i < SS; i++) for (int k = 0; k < 3; k++) c[k] += colr[y * SS + j][x * SS + i][k];
        for (int k = 0; k < 3; k++) { float q = c[k] / (SS * SS); fputc(q < 0 ? 0 : q > 1 ? 255 : (int)(q * 255), f); }
    }
    fclose(f);
}

// ---- a scripted fishing session ----
static Fish3DView VW;
static Fish3DState S;
static int frame;
static void tick(float eye[3], float tgt[3]) {
    VW.frame = ++frame;
    F3Lists ls;
    float r[3] = { 1, 0, 0 }, u[3] = { 0, 1, 0 };
    f3Build(fb, 26000, &VW, &S, NULL, r, u, &ls);      // steps the animation
    f3Camera(&VW, &S, eye, tgt);
}
static void run(int n, float eye[3], float tgt[3]) { for (int i = 0; i < n; i++) tick(eye, tgt); }

int main(int argc, char** argv) {
    const char* out = argc > 1 ? argv[1] : ".";
    char p[512];
    float eye[3], tgt[3];
    float day[3] = { 1, 1, 1 }, night[3] = { 0.45f, 0.5f, 0.78f };
    float skyD0[3] = { 0.45f, 0.68f, 0.95f }, skyD1[3] = { 0.78f, 0.88f, 0.98f };
    float skyN0[3] = { 0.04f, 0.05f, 0.14f }, skyN1[3] = { 0.12f, 0.14f, 0.3f };
    float skyC0[3] = { 0.25f, 0.06f, 0.08f }, skyC1[3] = { 0.55f, 0.2f, 0.18f };

    VW = (Fish3DView){ 25.5f, 0.15f, 14, -3.14159265f / 2, -0.25f, 0, { 1, 1, 1 }, 0 };
    S = (Fish3DState){ .active = true, .state = F3_READY, .species = -1, .showSp = -1, .castDist = 5.2f, .castSide = -0.6f };

    // 1) waiting: a shadow circles the bobber
    run(30, eye, tgt);
    S.state = F3_WAIT; S.timer = 200;
    for (int i = 0; i < 140; i++) { S.timer--; tick(eye, tgt); }
    snprintf(p, sizeof p, "%s/fish3d_1_wait.rgb", out);  render(p, 0, day, skyD0, skyD1, &VW, &S, eye, tgt);
    // 2) the bite
    S.state = F3_BITE; S.timer = 45;
    for (int i = 0; i < 12; i++) { S.timer--; tick(eye, tgt); }
    snprintf(p, sizeof p, "%s/fish3d_2_bite.rgb", out);  render(p, 0, day, skyD0, skyD1, &VW, &S, eye, tgt);
    // 3) reeling in a Drip Dragon Koi
    S.state = F3_REEL; S.species = 5; S.r = 230; S.g = 70; S.b = 180; S.drip = true; S.rare = true;
    S.zonePos = 0.35f; S.zoneW = 0.15f; S.progress = 0.3f;
    for (int i = 0; i < 90; i++) {
        S.fishPos = 0.5f + 0.3f * sinf(i * 0.05f); S.fishVel = cosf(i * 0.05f);
        S.zonePos = S.fishPos - 0.07f; S.progress += 0.004f;
        tick(eye, tgt);
    }
    snprintf(p, sizeof p, "%s/fish3d_3_reel_drip.rgb", out);  render(p, 0, day, skyD0, skyD1, &VW, &S, eye, tgt);
    // 4) landed: it leaps out of the river
    S.state = F3_DONE; S.landed++;
    run(24, eye, tgt);
    snprintf(p, sizeof p, "%s/fish3d_4_leap_drip.rgb", out);  render(p, 0, day, skyD0, skyD1, &VW, &S, eye, tgt);
    // 5) the close-up of your Drip catch
    run(70, eye, tgt);
    snprintf(p, sizeof p, "%s/fish3d_5_drip_closeup.rgb", out);  render(p, 0, day, skyD0, skyD1, &VW, &S, eye, tgt);

    // 6) night: a normal Golden Carp close-up
    VW.light[0] = night[0]; VW.light[1] = night[1]; VW.light[2] = night[2];
    S.state = F3_WAIT; S.timer = 60; S.drip = false; S.species = 6; S.r = 255; S.g = 215; S.b = 60;
    run(40, eye, tgt);
    S.state = F3_REEL; run(40, eye, tgt);
    S.state = F3_DONE; S.landed++; run(95, eye, tgt);
    snprintf(p, sizeof p, "%s/fish3d_6_night_carp.rgb", out);  render(p, 0, night, skyN0, skyN1, &VW, &S, eye, tgt);

    // 7) Crimson World, reeling a normal Ruby Minnow
    VW.light[0] = VW.light[1] = VW.light[2] = 1; VW.world = 1;
    S.state = F3_WAIT; S.timer = 30; S.castSide = 0.8f; run(30, eye, tgt);
    S.state = F3_REEL; S.species = 2; S.r = 235; S.g = 60; S.b = 70; S.progress = 0.5f;
    for (int i = 0; i < 80; i++) { S.fishPos = 0.5f + 0.35f * sinf(i * 0.07f); S.fishVel = cosf(i * 0.07f); S.zonePos = 0.1f; tick(eye, tgt); }
    snprintf(p, sizeof p, "%s/fish3d_7_crimson_reel.rgb", out);  render(p, 1, day, skyC0, skyC1, &VW, &S, eye, tgt);

    // 8+) the Fish Log showcase: every species (argv[2] = "all"), else a few
    S.state = F3_READY; VW.world = 0;
    bool all = argc > 2;
    for (int i = 0; i < 24; i++) {
        if (!all && i != 6 && i != 14 && i != 19 && i != 23) continue;
        S.showSp = i; S.showDrip = i == 14; S.showDark = !all && i == 23;
        run(i == 6 || all ? 60 : 87, eye, tgt);
        snprintf(p, sizeof p, "%s/fish3d_8_show_%02d.rgb", out, i);  render(p, all ? (i < 12 ? 0 : 1 + (i - 12) / 3) : 0, day, skyD0, skyD1, &VW, &S, eye, tgt);
    }
    return 0;
}
