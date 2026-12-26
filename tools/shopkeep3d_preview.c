// PC preview of the rebirth worlds' shopkeepers, Opal and the Alchemist (shopkeep3d.c) in a plain studio:
// front 3/4, back 3/4, face close-up, waving and talking. Reuses world3d_preview.c's rasterizer.
// Build like wardrobe3d_preview.c plus source/shopkeep3d.c:
//   ./shopkeep3d_preview outdir   (writes .ppm files + quads.txt)
#define main world3d_preview_main
#include "world3d_preview.c"
#undef main
#include "shopkeep3d.h"
#include "vox3d.h"

static void fixTex(void) { for (int t = 0; t < NUM_TEX3; t++) if (!tex[t].pix) tex[t] = tex[TEX_MISC]; }

typedef struct { int world; float yaw, headYaw; bool wave, talk; int frame; } Kp;

static void studio(const char* dir, const char* name, const Kp* k, float ex, float ey, float ez, float yaw, float pitch) {
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        unsigned char* o = &fb[(y * W + x) * 3];
        float t = y / (float)H;
        o[0] = (unsigned char)(58 + 40 * t); o[1] = (unsigned char)(66 + 38 * t); o[2] = (unsigned char)(92 + 30 * t);
    }
    for (int i = 0; i < W * H; i++) zbuf[i] = 1e30f;
    float eye[3] = { ex, ey, ez };
    meshReset(); meshNoView();
    voxFrame(eye);
    int before = meshQuadCount(TEX_MISC);
    static const float L[3] = { 1, 1, 1 };
    shopkeep3dDraw(k->world, 0, 0, 0, k->yaw, k->headYaw, k->wave, k->talk, k->frame, L);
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
    printf("%s %d quads\n", name, q);
}
static void look(const char* dir, const char* name, const Kp* k, float ty, float d, float a, float h) {
    float ex = -sinf(a) * d, ez = -cosf(a) * d, ey = ty + h;      // a = 0: in front of the keeper (who faces -z)
    float yaw = atan2f(ex, ez);
    float pitch = atan2f(ty - ey, sqrtf(ex * ex + ez * ez));
    studio(dir, name, k, ex, ey, ez, yaw, pitch);
}

int main(int argc, char** argv) {
    const char* dir = argc > 1 ? argv[1] : ".";
    c3Init();
    blockArtInit();
    C3State s;
    fakeMs = 300ull * 1000;
    setupWorld(0, &s); fixTex();
    char nm[96];
    for (int w = 1; w <= SK_ALCH + 4; w++) {
        Kp k = { w, 0, 0, false, false, 40 };
        snprintf(nm, sizeof nm, "keeper_%d_front", w); look(dir, nm, &k, 1.0f, 2.3f, 0.45f, 0.25f);
        snprintf(nm, sizeof nm, "keeper_%d_back", w);  look(dir, nm, &k, 1.0f, 2.3f, 3.14159f - 0.6f, 0.2f);
        snprintf(nm, sizeof nm, "keeper_%d_face", w);  look(dir, nm, &k, 1.62f, 1.2f, 0.25f, 0.05f);
        k.wave = true; k.talk = true; k.frame = 60;
        snprintf(nm, sizeof nm, "keeper_%d_wave", w);  look(dir, nm, &k, 1.0f, 2.3f, -0.4f, 0.2f);
    }
    return 0;
}
