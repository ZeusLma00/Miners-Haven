// PC preview of the 3D pets (pets3d.c) in a plain studio: every pet front,
// side, back, face, mid-attack, walking and far away (low-detail mesh), plus
// group shots. Reuses world3d_preview.c's rasterizer. Build like
// actors3d_preview.c (its file list includes source/pets3d.c):
//   ./pets3d_preview outdir   (writes .ppm files + quads.txt)
//   ./pets3d_preview outdir style   every outfit on every pet, and each pet's own trick in 8 frames
#define main world3d_preview_main
#include "world3d_preview.c"
#undef main
#include "pets3d.h"
#include "vox3d.h"
static void fixTex(void) { for (int t = 0; t < NUM_TEX3; t++) if (!tex[t].pix) tex[t] = tex[TEX_MISC]; }
static void floorQuads(float cx, float cz, float r) {
    for (int i = -6; i < 6; i++) for (int k = -6; k < 6; k++) {
        float x0 = cx + i * r / 6, z0 = cz + k * r / 6, s = r / 6;
        float p[4][3] = { { x0, 0, z0 }, { x0 + s, 0, z0 }, { x0 + s, 0, z0 + s }, { x0, 0, z0 + s } };
        float c = ((i + k) & 1) ? 0.80f : 0.72f, rgb[3] = { c * 0.86f, c * 0.84f, c * 0.92f };
        voxGlowQuad(p, rgb);
    }
}
typedef struct { int pet; float x, y, z, yaw, walk; int strike, frame; int acc, trick, trickT; } PF;    // trickT 0 = no trick
static FILE* qlog;
static void studio(const char* dir, const char* name, const PF* f, int n, float ex, float ey, float ez, float yaw, float pitch) {
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        unsigned char* o = &fb[(y * W + x) * 3]; float t = y / (float)H;
        o[0] = (unsigned char)(58 + 40 * t); o[1] = (unsigned char)(66 + 38 * t); o[2] = (unsigned char)(92 + 30 * t);
    }
    for (int i = 0; i < W * H; i++) zbuf[i] = 1e30f;
    float eye[3] = { ex, ey, ez };
    meshReset(); meshNoView(); voxFrame(eye);
    floorQuads(0, 0, 4.0f);
    int before = meshQuadCount(TEX_MISC);
    float L[3] = { 1, 1, 1 };
    for (int i = 0; i < n; i++) pets3dDraw(f[i].pet, f[i].x, f[i].y, f[i].z, f[i].yaw, f[i].walk, f[i].strike, f[i].frame,
                                       f[i].acc, f[i].trickT > 0 ? f[i].trick : -1, f[i].trickT, L, eye);
    int q = meshQuadCount(TEX_MISC) - before;
    C3Camera cam; memset(&cam, 0, sizeof cam);
    cam.eye[0] = ex; cam.eye[1] = ey; cam.eye[2] = ez; cam.yaw = yaw; cam.pitch = pitch;
    setCamera(&cam); fogOn = false; drawBatch(TEX_MISC, false);
    char path[512]; snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
    FILE* fo = fopen(path, "wb"); fprintf(fo, "P6\n%d %d\n255\n", W, H); fwrite(fb, 1, sizeof fb, fo); fclose(fo);
    if (qlog) fprintf(qlog, "%s %d drawn quads\n", name, q);
}
static void look(const char* dir, const char* name, const PF* f, int n, float tx, float ty, float tz, float d, float a, float h) {
    float ex = tx - sinf(a) * d, ez = tz - cosf(a) * d, ey = ty + h;
    float yaw = atan2f(-(tx - ex), -(tz - ez));
    float pitch = atan2f(ty - ey, sqrtf((tx - ex) * (tx - ex) + (tz - ez) * (tz - ez)));
    studio(dir, name, f, n, ex, ey, ez, yaw, pitch);
}
int main(int argc, char** argv) {
    const char* dir = argc > 1 ? argv[1] : ".";
    c3Init(); blockArtInit(); C3State s; fakeMs = 300ull * 1000; setupWorld(0, &s); fixTex();
    char nm[128]; snprintf(nm, sizeof nm, "%s/quads.txt", dir); qlog = fopen(nm, "w");
    static const char* NM[PETS3D_N] = { "mole", "bat", "golem", "dragon", "crab", "imp", "fox", "yeti", "owl",
                                        "shroom", "toad", "moth", "rabbit", "whale", "phoenix" };
    if (argc > 2 && !strcmp(argv[2], "style")) {
        for (int p = 0; p < PETS3D_N; p++) {
            float y = pets3dFlies(p) ? 0.35f : 0;
            for (int a = 1; a < ACC_N; a++) {
                PF f = { p, 0, y, 0, 3.14159f, 0, 0, 40, a, -1, 0 };
                snprintf(nm, sizeof nm, "%s_acc%02d", NM[p], a); look(dir, nm, &f, 1, 0, y + 0.45f, 0, 1.7f, 3.14159f + 0.45f, 0.35f);
            }
            int len = pets3dTrickLen(TRICK_STAR);
            for (int k = 0; k < 8; k++) {
                int left = len - (int)((k + 0.7f) / 8 * len);
                PF f = { p, 0, y, 0, 3.14159f, 0, 0, 40 + len - left, ACC_NONE, TRICK_STAR, left > 0 ? left : 1 };
                snprintf(nm, sizeof nm, "%s_star%d", NM[p], k); look(dir, nm, &f, 1, 0, y + 0.6f, 0, 2.5f, 3.14159f + 0.4f, 0.6f);
            }
        }
        fclose(qlog);
        return 0;
    }
    int only = argc > 2 ? atoi(argv[2]) : -1;
    for (int p = 0; p < PETS3D_N; p++) {
        if (only >= 0 && p / 3 != only) continue;
        fprintf(qlog, "%s built hi %d lo %d reach %.2f\n", NM[p], pets3dQuads(p, false), pets3dQuads(p, true), pets3dReach(p));
        float y = pets3dFlies(p) ? 0.35f : 0;
        PF f = { p, 0, y, 0, 3.14159f, 0, 0, 40 };
        snprintf(nm, sizeof nm, "%s_front", NM[p]); look(dir, nm, &f, 1, 0, y + 0.4f, 0, 1.7f, 3.14159f + 0.55f, 0.35f);
        snprintf(nm, sizeof nm, "%s_side", NM[p]);  look(dir, nm, &f, 1, 0, y + 0.4f, 0, 1.8f, -1.5708f + 3.14159f, 0.2f);
        snprintf(nm, sizeof nm, "%s_back", NM[p]);  look(dir, nm, &f, 1, 0, y + 0.4f, 0, 1.8f, -0.6f, 0.6f);
        snprintf(nm, sizeof nm, "%s_face", NM[p]);  look(dir, nm, &f, 1, 0, y + 0.45f, -0.1f, 1.05f, 3.14159f + 0.2f, 0.12f);
        f.strike = 7; f.frame = 47;
        snprintf(nm, sizeof nm, "%s_strike", NM[p]); look(dir, nm, &f, 1, 0, y + 0.4f, 0, 1.8f, 3.14159f + 1.1f, 0.3f);
        f.strike = 0; f.walk = 0.17f;
        snprintf(nm, sizeof nm, "%s_walk", NM[p]); look(dir, nm, &f, 1, 0, y + 0.4f, 0, 1.8f, 3.14159f + 0.9f, 0.3f);
        // far (low detail) at the same framing via a telephoto-ish distance
        f.walk = 0;
        snprintf(nm, sizeof nm, "%s_far", NM[p]); look(dir, nm, &f, 1, 0, y + 0.4f, 0, 7.5f, 3.14159f + 0.55f, 1.2f);
    }
    for (int w = 0; w < 5; w++) {                     // each world's three pets
        PF g[3];
        memset(g, 0, sizeof g);
        for (int i = 0; i < 3; i++) { int p = w * 3 + i; g[i].pet = p; g[i].x = (i - 1) * 1.1f; g[i].y = pets3dFlies(p) ? 0.45f : 0; g[i].z = fabsf(i - 1.0f) * 0.2f; g[i].yaw = 3.14159f + (i - 1) * 0.25f; g[i].walk = 0; g[i].strike = 0; g[i].frame = 30 + i * 11; }
        snprintf(nm, sizeof nm, "group_w%d", w); look(dir, nm, g, 3, 0, 0.45f, 0.2f, 2.9f, 3.14159f + 0.35f, 0.8f);
    }
    PF g[PETS3D_N];
    memset(g, 0, sizeof g);
    for (int i = 0; i < PETS3D_N; i++) { g[i].pet = i; g[i].x = (i % 5 - 2) * 1.05f; g[i].y = pets3dFlies(i) ? 0.45f : 0; g[i].z = (i / 5) * 1.3f; g[i].yaw = 3.14159f; g[i].walk = 0; g[i].strike = 0; g[i].frame = 30 + i * 11; }
    look(dir, "group_all", g, PETS3D_N, 0, 0.45f, 1.3f, 5.6f, 3.14159f + 0.12f, 2.4f);
    // animation strips: 8 frames of walking / flying and 8 of a strike, per pet
    for (int p = 0; p < PETS3D_N; p++) {
        if (only >= 0 && p / 3 != only) continue;
        float y = pets3dFlies(p) ? 0.35f : 0;
        for (int k = 0; k < 8; k++) {
            PF f = { p, 0, y, 0, 3.14159f, 0.05f + k * 0.045f, 0, 40 + k * 3 };
            snprintf(nm, sizeof nm, "%s_aw%d", NM[p], k); look(dir, nm, &f, 1, 0, y + 0.4f, 0, 1.9f, 3.14159f + 1.0f, 0.3f);
            PF s2 = { p, 0, y, 0, 3.14159f, 0, 14 - k * 2 < 1 ? 1 : 14 - k * 2, 40 + k * 2 };
            snprintf(nm, sizeof nm, "%s_as%d", NM[p], k); look(dir, nm, &s2, 1, 0, y + 0.4f, 0, 1.9f, 3.14159f + 1.2f, 0.3f);
        }
    }
    fclose(qlog);
    return 0;
}
