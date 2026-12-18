// PC preview of the tools' materials (toolmat3d.c on wardrobe3d.c's pickaxes, drills and
// pickaxe skins): every tool alone, close up, from a few angles, and short animation strips of
// the glints, glows and gem flashes. Compiles against older sources too (no materials there), for
// before / after pictures. Build like tools3d_preview.c (same file list + toolmat3d.c):
//   ./toolmat3d_preview outdir      (writes .ppm files + quads.txt)
#define main world3d_preview_main
#include "world3d_preview.c"
#undef main
#include "actors3d.h"
#include "vox3d.h"
#include "wardrobe3d.h"

static void fixTex(void) { for (int t = 0; t < NUM_TEX3; t++) if (!tex[t].pix) tex[t] = tex[TEX_MISC]; }
static void backdrop(void) {
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
        unsigned char* o = &fb[(y * W + x) * 3];
        float t = y / (float)H, r = ((x - W * 0.5f) * (x - W * 0.5f) + (y - H * 0.45f) * (y - H * 0.45f)) / (float)(W * W);
        float v = 1.0f - 1.6f * r;
        o[0] = (unsigned char)((44 + 26 * t) * v); o[1] = (unsigned char)((48 + 26 * t) * v); o[2] = (unsigned char)((66 + 24 * t) * v);
    }
    for (int i = 0; i < W * H; i++) zbuf[i] = 1e30f;
}
static void lookAt(float ex, float ey, float ez, float tx, float ty, float tz) {
    C3Camera cam; memset(&cam, 0, sizeof cam);
    cam.eye[0] = ex; cam.eye[1] = ey; cam.eye[2] = ez;
    cam.yaw = atan2f(-(tx - ex), -(tz - ez));
    cam.pitch = atan2f(ty - ey, sqrtf((tx - ex) * (tx - ex) + (tz - ez) * (tz - ez)));
    setCamera(&cam);
    float eye[3] = { ex, ey, ez };
    voxFrame(eye);
}
static FILE* qlog;
static void save(const char* dir, const char* name, int quads) {
    char path[512]; snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
    FILE* fo = fopen(path, "wb"); fprintf(fo, "P6\n%d %d\n255\n", W, H); fwrite(fb, 1, sizeof fb, fo); fclose(fo);
    if (qlog) fprintf(qlog, "%s %d quads\n", name, quads);
}

// One tool alone, turned `spin` round the vertical, lit by `lit`, at animation frame `frame`
static VoxQuad toolQ[W3_TOOL_MAX_QUADS];
static void beauty(const char* dir, const char* name, int tool, float spin, float tilt, int frame, float lit, float dist) {
    VoxMesh m = { toolQ, 0, W3_TOOL_MAX_QUADS };
    VoxCol pal[W3_PAL];
    wardrobe3dToolMesh(tool, &m, pal);
    bool drill = tool >= W3_FIRST_DRILL && tool < W3_PICK_TIERS;
    float cy = drill ? 5.0f : 0.0f, cz = drill ? -10.0f : -9.5f;
    backdrop();
    meshReset(); meshNoView();
    lookAt(0, 0.12f, dist, 0, 0, 0);
    VoxXf xf; voxXfIdent(&xf);
    voxXfRotX(&xf, tilt);
    voxXfRotY(&xf, spin);
    voxXfScale(&xf, 1.0f / 28.0f);
    voxXfTrans(&xf, 0, -cy, -cz);
#ifdef VOX_MATS
    // the glint crosses the tool every 150 frames, taking 30 (as actors3d.c runs it)
    VoxMatFx fx; memset(&fx, 0, sizeof fx);
    fx.time = (float)frame;
    fx.sweepDir[0] = 0; fx.sweepDir[1] = drill ? 0.25f : 0.55f; fx.sweepDir[2] = drill ? -0.97f : -0.83f;
    int ph = frame % 150;
    fx.sweepW = ph < 30 ? 4.0f : 0.0f;
    fx.sweepPos = -12.0f + ph * (40.0f / 30.0f);
    fx.detail = 2;
    voxMatFx(&fx);
#endif
    float light[3] = { lit, lit, lit };
    voxDraw(&m, 0, m.n, &xf, pal, light);
#ifdef VOX_MATS
    voxMatFx(NULL);
#endif
    int q = meshQuadCount(TEX_MISC);
    fogOn = false; drawBatch(TEX_MISC, false);
    save(dir, name, q);
}

int main(int argc, char** argv) {
    const char* dir = argc > 1 ? argv[1] : ".";
    c3Init(); blockArtInit(); C3State s; fakeMs = 300ull * 1000; setupWorld(0, &s); fixTex();
    char nm[96]; snprintf(nm, sizeof nm, "%s/quads.txt", dir); qlog = fopen(nm, "w");
    for (int k = 0; k < W3_NUM_PICKS; k++) {
        // side on (the head / bit to the left), a three-quarter view from above, and from the back
        // as big as in first person (about 5 px a voxel) and as in third person (about 2.5)
        snprintf(nm, sizeof nm, "side_%02d", k);  beauty(dir, nm, k, 1.5708f, 0.0f, 40, 1.0f, 1.43f);
        snprintf(nm, sizeof nm, "three_%02d", k); beauty(dir, nm, k, 1.5708f - 0.55f, 0.30f, 40, 1.0f, 1.43f);
        snprintf(nm, sizeof nm, "back_%02d", k);  beauty(dir, nm, k, -1.5708f + 0.5f, 0.2f, 40, 1.0f, 1.43f);
        snprintf(nm, sizeof nm, "dark_%02d", k);  beauty(dir, nm, k, 1.5708f - 0.55f, 0.30f, 40, 0.45f, 1.43f);
        snprintf(nm, sizeof nm, "far_%02d", k);   beauty(dir, nm, k, 1.5708f - 0.55f, 0.30f, 40, 1.0f, 2.86f);
    }
    // animation strips: a slow turn with the glint passing, for a few tools
    static const int ANIM[] = { 3, 4, 7, 10, 14, 17 };
    for (int a = 0; a < (int)(sizeof ANIM / sizeof ANIM[0]); a++)
        for (int i = 0; i < 48; i++) {
            snprintf(nm, sizeof nm, "anim%02d_%02d", ANIM[a], i);
            beauty(dir, nm, ANIM[a], 1.5708f - 0.55f + 0.35f * sinf(i * 6.2831853f / 48.0f), 0.3f, 140 + i, 1.0f, 1.43f);
        }
    if (qlog) fclose(qlog);
    return 0;
}
