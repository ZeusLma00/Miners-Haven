// PC preview of the 3D Wardrobe looks (wardrobe3d.c drawn by actors3d.c) in
// a plain "studio": every character, hat, outfit and pickaxe, front and back,
// at the 3DS top screen's 400x240. Reuses world3d_preview.c's rasterizer.
// Build like actors3d_preview.c plus source/wardrobe3d.c + toolmat3d.c:
//   ./wardrobe3d_preview outdir   (writes .ppm files + quads.txt)
#define main world3d_preview_main
#include "world3d_preview.c"
#undef main
#include "actors3d.h"
#include "vox3d.h"
#include "wardrobe3d.h"

static void fixTex(void) { for (int t = 0; t < NUM_TEX3; t++) if (!tex[t].pix) tex[t] = tex[TEX_MISC]; }

typedef struct { int look[4]; float x, z, yaw, swing, stride, walk; int frame; } Fig;

static void floorQuads(float cx, float cz, float r) {
    for (int i = -6; i < 6; i++) for (int k = -6; k < 6; k++) {
        float x0 = cx + i * r / 6, z0 = cz + k * r / 6, s = r / 6;
        float p[4][3] = { { x0, 0, z0 }, { x0 + s, 0, z0 }, { x0 + s, 0, z0 + s }, { x0, 0, z0 + s } };
        float c = ((i + k) & 1) ? 0.80f : 0.72f, rgb[3] = { c * 0.86f, c * 0.84f, c * 0.92f };
        voxGlowQuad(p, rgb);
    }
}

static FILE* qlog;
static bool fpv;          // draw the first-person arm instead of whole figures
static void studio(const char* dir, const char* name, const Fig* f, int n, float ex, float ey, float ez, float yaw, float pitch, bool floor) {
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        unsigned char* o = &fb[(y * W + x) * 3];
        float t = y / (float)H;
        o[0] = (unsigned char)(58 + 40 * t); o[1] = (unsigned char)(66 + 38 * t); o[2] = (unsigned char)(92 + 30 * t);
    }
    for (int i = 0; i < W * H; i++) zbuf[i] = 1e30f;
    float eye[3] = { ex, ey, ez };
    meshReset(); meshNoView();
    voxFrame(eye);
    if (floor) floorQuads(0, 0, 4.0f);
    int before = meshQuadCount(TEX_MISC);
    for (int i = 0; i < n; i++) {
        Miner3dPose p; memset(&p, 0, sizeof p);
        p.x = f[i].x; p.z = f[i].z; p.yaw = f[i].yaw; p.swing = f[i].swing; p.stride = f[i].stride; p.walk = f[i].walk;
        memcpy(p.look, f[i].look, sizeof p.look);
        p.light[0] = p.light[1] = p.light[2] = 1.0f; p.frame = f[i].frame;
        if (fpv) actors3dDrawArm(&p, eye, yaw, pitch, 0); else actors3dDrawMiner(&p, eye);
    }
    int q = meshQuadCount(TEX_MISC) - before;
    C3Camera cam; memset(&cam, 0, sizeof cam);
    cam.eye[0] = ex; cam.eye[1] = ey; cam.eye[2] = ez; cam.yaw = yaw; cam.pitch = pitch;
    setCamera(&cam);
    fogOn = false;
    drawBatch(TEX_MISC, false);
    char path[512];
    snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
    FILE* fo = fopen(path, "wb");
    fprintf(fo, "P6\n%d %d\n255\n", W, H); fwrite(fb, 1, sizeof fb, fo); fclose(fo);
    if (qlog) fprintf(qlog, "%s %d drawn quads (%d figures)\n", name, q, n);
}

// a camera looking at (tx,ty,tz) from distance d, at yaw a (0 = from the front, model faces -z... we put the camera at -z)
static void look(const char* dir, const char* name, const Fig* f, int n, float tx, float ty, float tz, float d, float a, float h) {
    float ex = tx - sinf(a) * d, ez = tz - cosf(a) * d, ey = ty + h;
    float yaw = atan2f(-(tx - ex), -(tz - ez));
    float pitch = atan2f(ty - ey, sqrtf((tx - ex) * (tx - ex) + (tz - ez) * (tz - ez)));
    studio(dir, name, f, n, ex, ey, ez, yaw, pitch, true);
}

int main(int argc, char** argv) {
    const char* dir = argc > 1 ? argv[1] : ".";
    int newModels = argc > 2 ? atoi(argv[2]) : 1;      // 0: old look[3] meaning (skins 0..8)
    c3Init();
    blockArtInit();
    C3State s;
    fakeMs = 300ull * 1000;
    setupWorld(0, &s); fixTex();
    char nm[96];
    snprintf(nm, sizeof nm, "%s/quads.txt", dir);
    qlog = fopen(nm, "w");
    int pk0 = newModels ? -2 : 0;                      // new: the crafted Wooden pickaxe
    // ---- characters: no hat, classic overalls; front 3/4 and back 3/4 ----
    for (int ch = 0; ch < 7; ch++) {
        Fig f = { { ch, 1, 0, pk0 }, 0, 0, 3.14159f, 0, 0, 0, 40 };
        snprintf(nm, sizeof nm, "char_%d_front", ch); look(dir, nm, &f, 1, 0, 0.75f, 0, 1.8f, 3.14159f + 0.45f, 0.15f);
        snprintf(nm, sizeof nm, "char_%d_back", ch);  look(dir, nm, &f, 1, 0, 0.75f, 0, 1.8f, -0.6f, 0.02f);
        snprintf(nm, sizeof nm, "char_%d_face", ch);  look(dir, nm, &f, 1, 0, 1.25f, 0, 1.25f, 3.14159f + 0.25f, 0.05f);
    }
    // ---- hats on Max (and a couple on others) ----
    for (int h = 0; h < W3_NUM_HATS; h++) {
        Fig f = { { h == 6 ? 1 : 0, h, 0, pk0 }, 0, 0, 3.14159f, 0, 0, 0, 40 };
        snprintf(nm, sizeof nm, "hat_%d_front", h); look(dir, nm, &f, 1, 0, 1.3f, 0, 1.45f, 3.14159f + 0.55f, 0.2f);
        snprintf(nm, sizeof nm, "hat_%d_side", h);  look(dir, nm, &f, 1, 0, 1.3f, 0, 1.45f, -1.2f, 0.3f);
    }
    // ---- outfits on Max with the helmet; front 3/4 + back 3/4 ----
    for (int o = 0; o < W3_NUM_OUTFITS; o++) {
        Fig f = { { 0, 1, o, pk0 }, 0, 0, 3.14159f, 0, 0, 0, 40 };
        snprintf(nm, sizeof nm, "out_%d_front", o); look(dir, nm, &f, 1, 0, 0.76f, 0, 1.9f, 3.14159f + 0.5f, 0.12f);
        snprintf(nm, sizeof nm, "out_%d_back", o);  look(dir, nm, &f, 1, 0, 0.76f, 0, 1.9f, -0.55f, 0.02f);
    }
    // ---- the rebirth-world looks (V1.7) on every character: each needs to fit all seven heads ----
    for (int ch = 0; ch < 7; ch++) for (int k = 0; k < 4; k++) {
        Fig f = { { ch, 14 + k, 13 + k, pk0 }, 0, 0, 3.14159f, 0, 0, 0, 40 };
        snprintf(nm, sizeof nm, "v17_%d_%d", k, ch); look(dir, nm, &f, 1, 0, 0.86f, 0, 2.0f, 3.14159f + 0.5f, 0.12f);
    }
    // ---- pickaxes: side view in the hand, and first person (resting + mid-swing) ----
    int npk = newModels ? 18 : 9;
    for (int k = 0; k < npk; k++) {
        int code = !newModels ? k : k < 7 ? -(2 + k) : k - 6;       // pick model k as the game sends it
        Fig f = { { 0, 1, 0, code }, 0, 0, 3.14159f, 0, 0, 0, 40 };
        snprintf(nm, sizeof nm, "pick_%d", k); look(dir, nm, &f, 1, -0.3f, 0.75f, 0.35f, 1.05f, 1.5708f, 0.05f);
        fpv = true;
        snprintf(nm, sizeof nm, "pickfp_%d", k); studio(dir, nm, &f, 1, 0, 1.35f, 0, 0, 0, false);
        f.swing = 0.47f;
        snprintf(nm, sizeof nm, "pickfs_%d", k); studio(dir, nm, &f, 1, 0, 1.35f, 0, 0, 0, false);
        fpv = false;
    }
    // ---- group shots ----
    {
        Fig g[7];
        static const int LK[7][4] = { { 0, 0, 0, -2 }, { 1, 2, 1, -3 }, { 2, 4, 5, -6 }, { 3, 3, 2, -5 }, { 4, 5, 9, -11 }, { 5, 7, 7, -14 }, { 6, 9, 8, -19 } };
        for (int i = 0; i < 7; i++) {
            memcpy(g[i].look, LK[i], sizeof g[i].look);
            if (!newModels) g[i].look[3] = i;
            g[i].x = (i - 3) * 0.95f; g[i].z = fabsf(i - 3.0f) * 0.25f; g[i].yaw = 3.14159f + (i - 3) * 0.12f;
            g[i].swing = 0; g[i].stride = 0; g[i].walk = 0; g[i].frame = 40 + i * 9;
        }
        look(dir, "group_front", g, 7, 0, 0.85f, 0.4f, 4.9f, 3.14159f, 0.55f);
        look(dir, "group_back", g, 7, 0, 0.85f, 0.4f, 4.4f, 0.25f, 0.55f);
        // walking + swinging
        for (int i = 0; i < 7; i++) { g[i].yaw = 3.14159f + 0.6f; g[i].stride = (i & 1) ? 1.0f : 0.0f; g[i].walk = 0.15f + i * 0.07f; g[i].swing = (i & 1) ? 0 : 0.45f; }
        look(dir, "group_action", g, 7, 0, 0.85f, 0.4f, 4.9f, 3.14159f + 0.3f, 0.7f);
    }
    if (qlog) fclose(qlog);
    return 0;
}
