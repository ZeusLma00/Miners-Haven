// Films the opening intro on a PC: the real 3D world and intro3d.c through world3d_preview.c's
// software 3DS screen (400 x 240). intro3d_film out world night first last step raw
#define main w3d_main
#include "world3d_preview.c"
#undef main
#include "places3d.h"
#include "boards3d.h"
#include "shops3d.h"
#include "actors3d.h"
#include "intro3d.h"
static void wash(int v, float k) { if (k <= 0) return; if (k > 1) k = 1; for (unsigned i = 0; i < sizeof fb; i++) fb[i] = (unsigned char)(fb[i] + (v - fb[i]) * k); }
int main(int argc, char** argv) {
    const char* out = argv[1];
    int w = atoi(argv[2]); bool night = atoi(argv[3]); int f0 = atoi(argv[4]), f1 = atoi(argv[5]), step = atoi(argv[6]), raw = atoi(argv[7]);
    int from = argc > 8 ? atoi(argv[8]) : 0;
    c3Init(); blockArtInit(); places3dInit();
    static C3State s;
    fakeMs = (night ? 900ull : 300ull) * 1000;
    setupWorld(w, &s); places3dSetWorld(w);
    boardsSetShopWorld(w, shops3dName(w), shops3dMotto(w), NULL, NULL);
    tex[TEX_BOARD].pix = boardsPixels(); tex[TEX_BOARD].w = BOARDS_TEX_W; tex[TEX_BOARD].h = BOARDS_TEX_H;
    { int y0, y1; static const char* const N[5] = { "HAVEN", "CRIMSON", "FROST", "FUNGAL", "CELESTIAL" }; boardsSetCaveSign(w, N[w], &y0, &y1); }
    static const int PET[5] = { 1, 5, 8, 11, 13 }, LOOK[5][4] = { { 0, 0, 0, -2 }, { 0, 0, 0, -6 }, { 0, 0, 0, -10 }, { 0, 0, 0, -13 }, { 0, 0, 0, -17 } };
    Intro3dWho who = { w, 9, 100, { LOOK[w][0], LOOK[w][1], LOOK[w][2], LOOK[w][3] }, PET[w], night };
    intro3dStart(&who, &s);
    FILE* f = raw ? fopen(out, "wb") : NULL;
    int maxq = 0, maxt = 0;
    for (int t = from; t <= f1; t++) {
        s.frame = 4000 + t; fakeMs += t % 3 == 0 ? 16 : 17;
        intro3dTick(&s, t);
        places3dTick(&s); c3Tick(&s);
        C3Camera cam;
        intro3dCamera(&s, t, &cam);
        bool shot = t >= f0 && (t - f0) % step == 0;
        if (t == I3_OUT || (t == from && !cam.inCave)) for (int i = 0; i < 3; i++) c3Build(&s, &cam, rects);    // (the town's bake)
        c3Build(&s, &cam, rects);
        intro3dBuild(&s, t, &cam);
        if (!shot) continue;
        setCamera(&cam);
        if (cam.inCave) memset(fb, 6, sizeof fb); else drawSky3D(cam.yaw, cam.pitch, 0.0f, s.frame);
        for (int i = 0; i < W * H; i++) zbuf[i] = 1e30f;
        fogNear = cam.fogNear; fogFar = cam.fogFar; memcpy(fogC, cam.fogColor, sizeof fogC);
        fogOn = false; drawBatch(TEX_SKYLINE, false);
        fogOn = true;
        for (int k = 0; k < NUM_TEX3; k++) if (k != TEX_SKYLINE && k != TEX_WATER && k != TEX_GLOW) drawBatch(k, false);
        drawLayers(); drawStatic(); drawBatch(TEX_WATER, true); drawGlow();
        wash(255, intro3dWhite(t)); wash(0, intro3dBlack(t));
        int q = 0; for (int k = 0; k < NUM_TEX3; k++) { q += meshQuadCount(k); if (meshQuadCount(k) >= MESH_CAP[k]) printf("!! t %d batch %d full\n", t, k); }
        if (q + staticQuadsDrawn > maxq) { maxq = q + staticQuadsDrawn; maxt = t; }
        if (raw) fwrite(fb, 1, sizeof fb, f);
        else { char n[512]; snprintf(n, sizeof n, "%s_%04d.ppm", out, t); FILE* g = fopen(n, "wb"); fprintf(g, "P6\n%d %d\n255\n", W, H); fwrite(fb, 1, sizeof fb, g); fclose(g); printf("t %d built %d (misc %d) baked %d\n", t, q, meshQuadCount(TEX_MISC), staticQuadsDrawn); }
    }
    if (f) fclose(f);
    printf("%s: most quads %d at %d\n", out, maxq, maxt);
    return 0;
}
