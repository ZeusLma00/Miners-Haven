// PC preview of the per-world tools (wardrobe3d.c pickaxes + drills, animated by
// actors3d.c): every crafted tool in the hand from the side, in first person
// (idle and mid-thrust / mid-swing), and animation frames of a miner drilling.
// Build like wardrobe3d_preview.c (same file list), with this file instead:
//   ./tools3d_preview outdir      (writes .ppm files + quads.txt)
#define main world3d_preview_main
#include "world3d_preview.c"
#undef main
#include "actors3d.h"
#include "vox3d.h"

static void fixTex(void) { for (int t = 0; t < NUM_TEX3; t++) if (!tex[t].pix) tex[t] = tex[TEX_MISC]; }
typedef struct { int look[4]; float x, z, yaw, swing, busy, pitch; int frame; } Fig;
static void floorQuads(float cx, float cz, float r) {
    for (int i = -6; i < 6; i++) for (int k = -6; k < 6; k++) {
        float x0 = cx + i * r / 6, z0 = cz + k * r / 6, s = r / 6;
        float p[4][3] = { { x0, 0, z0 }, { x0 + s, 0, z0 }, { x0 + s, 0, z0 + s }, { x0, 0, z0 + s } };
        float c = ((i + k) & 1) ? 0.80f : 0.72f, rgb[3] = { c * 0.86f, c * 0.84f, c * 0.92f };
        voxGlowQuad(p, rgb);
    }
}
static FILE* qlog;
static bool fpv, withSparks;
static void studio(const char* dir, const char* name, const Fig* f, int n, float ex, float ey, float ez, float yaw, float pitch, bool floor) {
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        unsigned char* o = &fb[(y * W + x) * 3]; float t = y / (float)H;
        o[0] = (unsigned char)(58 + 40 * t); o[1] = (unsigned char)(66 + 38 * t); o[2] = (unsigned char)(92 + 30 * t);
    }
    for (int i = 0; i < W * H; i++) zbuf[i] = 1e30f;
    float eye[3] = { ex, ey, ez };
    meshReset(); meshNoView(); voxFrame(eye);
    if (floor) floorQuads(0, 0, 4.0f);
    int before = meshQuadCount(TEX_MISC);
    for (int i = 0; i < n; i++) {
        Miner3dPose p; memset(&p, 0, sizeof p);
        p.x = f[i].x; p.z = f[i].z; p.yaw = f[i].yaw; p.swing = f[i].swing; p.busy = f[i].busy; p.headPitch = f[i].pitch;
        memcpy(p.look, f[i].look, sizeof p.look);
        p.light[0] = p.light[1] = p.light[2] = 1.0f; p.frame = f[i].frame;
        if (fpv) actors3dDrawArm(&p, eye, yaw, pitch, 0); else actors3dDrawMiner(&p, eye);
    }
    if (withSparks) actors3dTickSparks();
    int q = meshQuadCount(TEX_MISC) - before;
    C3Camera cam; memset(&cam, 0, sizeof cam);
    cam.eye[0] = ex; cam.eye[1] = ey; cam.eye[2] = ez; cam.yaw = yaw; cam.pitch = pitch;
    setCamera(&cam); fogOn = false; drawBatch(TEX_MISC, false);
    char path[512]; snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
    FILE* fo = fopen(path, "wb"); fprintf(fo, "P6\n%d %d\n255\n", W, H); fwrite(fb, 1, sizeof fb, fo); fclose(fo);
    if (qlog) fprintf(qlog, "%s %d drawn quads\n", name, q);
}
static void look(const char* dir, const char* name, const Fig* f, int n, float tx, float ty, float tz, float d, float a, float h) {
    float ex = tx - sinf(a) * d, ez = tz - cosf(a) * d, ey = ty + h;
    float yaw = atan2f(-(tx - ex), -(tz - ez));
    float pitch = atan2f(ty - ey, sqrtf((tx - ex) * (tx - ex) + (tz - ez) * (tz - ez)));
    studio(dir, name, f, n, ex, ey, ez, yaw, pitch, true);
}
int main(int argc, char** argv) {
    const char* dir = argc > 1 ? argv[1] : ".";
    c3Init(); blockArtInit(); C3State s; fakeMs = 300ull * 1000; setupWorld(0, &s); fixTex();
    char nm[96]; snprintf(nm, sizeof nm, "%s/quads.txt", dir); qlog = fopen(nm, "w");
    for (int k = 0; k < 18; k++) {
        Fig f = { { 0, 1, 0, -(2 + k) }, 0, 0, 3.14159f, 0, 0, 0, 40 };
        bool drill = k >= 11;
        snprintf(nm, sizeof nm, "tool_%02d", k); look(dir, nm, &f, 1, -0.3f, 0.75f, 0.35f, 1.05f, 1.5708f, 0.05f);
        snprintf(nm, sizeof nm, "toolq_%02d", k); look(dir, nm, &f, 1, -0.2f, 0.8f, -0.1f, 1.35f, 3.14159f + 0.9f, 0.25f);
        fpv = true;
        snprintf(nm, sizeof nm, "toolfp_%02d", k); studio(dir, nm, &f, 1, 0, 1.35f, 0, 0, 0, false);
        if (drill) { f.busy = 1; f.swing = 0.4f; f.frame = 41; } else f.swing = 0.47f;
        snprintf(nm, sizeof nm, "toolfs_%02d", k); studio(dir, nm, &f, 1, 0, 1.35f, 0, 0, 0, false);
        fpv = false;
        if (drill) {                                   // third person, drilling
            f.busy = 1; f.swing = 0.3f; f.frame = 43;
            snprintf(nm, sizeof nm, "tooldr_%02d", k); look(dir, nm, &f, 1, -0.1f, 0.9f, -0.2f, 1.9f, 3.14159f + 1.1f, 0.25f);
        }
    }
    // animation frames: a miner drilling with the Starforge Drill, and one swinging the Everfrost Pickaxe
    for (int a = 0; a < 2; a++)
        for (int i = 0; i < 24; i++) {
            Fig f = { { a ? 3 : 0, a ? 3 : 0, a ? 2 : 0, a ? -12 : -19 }, 0, 0, 3.14159f, 0, 0, 0, 100 + i };
            float busyRamp = i < 4 ? i / 4.0f : 1.0f;
            if (!a) { f.busy = busyRamp; f.swing = (i % 11) / 11.0f + 0.001f; }
            else    { f.swing = (i % 12) / 12.0f + 0.001f; f.look[3] = -12; f.busy = 0; }
            if (a) { f.look[3] = -12; }
            snprintf(nm, sizeof nm, "anim%d_%02d", a, i); look(dir, nm, &f, 1, -0.1f, 0.85f, -0.2f, 2.0f, 3.14159f + 1.15f, 0.3f);
        }
    // first-person drilling frames (Nebula Drill)
    for (int i = 0; i < 24; i++) {
        Fig f = { { 0, 1, 0, -17 }, 0, 0, 3.14159f, (i % 11) / 11.0f + 0.001f, i < 3 ? i / 3.0f : 1.0f, 0, 200 + i };
        fpv = true; snprintf(nm, sizeof nm, "fpanim_%02d", i); studio(dir, nm, &f, 1, 0, 1.35f, 0, 0, 0, false); fpv = false;
    }
    // the whole line-up, held at rest
    {
        Fig g[7];
        for (int i = 0; i < 7; i++) {
            int lk[4] = { i % 7, (i * 3) % 11, (i * 2) % 10, -(2 + 11 + i) };
            memcpy(g[i].look, lk, sizeof lk);
            g[i].x = (i - 3) * 0.95f; g[i].z = fabsf(i - 3.0f) * 0.25f; g[i].yaw = 3.14159f + (i - 3) * 0.12f + 0.5f;
            g[i].swing = (i & 1) ? 0.3f : 0; g[i].busy = (i & 1) ? 1 : 0; g[i].pitch = 0; g[i].frame = 40 + i * 9;
        }
        look(dir, "drills_group", g, 7, 0, 0.85f, 0.4f, 5.0f, 3.14159f + 0.25f, 0.6f);
    }
    // drill animation: each drill digging (sparks, rotor, glow, style particles), third person
    // (dN_fKK) and first person (dfN_fKK); the first 16 frames warm up the particles
    withSparks = true;
    for (int i = 0; i < 100; i++) actors3dTickSparks();     // clear out sparks left by the shots above
    for (int d = 0; d < 7; d++)
        for (int pass = 0; pass < 2; pass++) {
            fpv = pass == 1;
            for (int i = 0; i < 100; i++) actors3dTickSparks();
            for (int k = 0; k < 64; k++) {
                float sw = (k % 16) / 16.0f + 0.001f;             // a push every 16 frames
                Fig f = { { 0, 1, 0, -(2 + 11 + d) }, 0, 0, 3.14159f, sw, 1.0f, 0.1f, 200 + k };
                if (k < 16) { if (fpv) studio(dir, "warm", &f, 1, 0, 1.35f, 0, 0, 0, false); else look(dir, "warm", &f, 1, -0.3f, 0.95f, 0.45f, 1.3f, 1.5708f + 0.35f, 0.15f); continue; }
                snprintf(nm, sizeof nm, "%s%d_f%02d", fpv ? "df" : "d", d, k - 16);
                if (fpv) studio(dir, nm, &f, 1, 0, 1.35f, 0, 0, 0, false);
                else look(dir, nm, &f, 1, -0.3f, 0.95f, 0.45f, 1.3f, 1.5708f + 0.35f, 0.15f);
            }
        }
    fpv = false; withSparks = false;
    if (qlog) fclose(qlog);
    return 0;
}
