// PC preview of the plaza floors (plaza3d.c) in every world, by day and by night: from above, and as you see them
// while you play. Build and run it with tools/plaza3d_preview.sh (same options as tools/bldg3d_preview.sh).
//   ./plaza3d_preview outdir [world 0-4 | -1 all] [d | n | dn] [views, e.g. 0123]     (writes .ppm files)
#define main w3d_main
#include "world3d_preview.c"
#undef main
#include "places3d.h"
#include "boards3d.h"
#include "shops3d.h"

typedef struct { const char* name; float x, z, yaw, pitch; bool third; } View;     // yaw 0 = north (the cave), + = west
static const View VIEWS[] = {
    { "above",      0.0f, 18.0f, 0.0f, 0.0f, false },            // 0 straight down on all of it
    { "start",      0.0f, 27.0f, 0.0f, 0.0f, true },             // 1 as you play
    { "middle",     0.0f, 25.5f, 0.0f, -0.45f, false },          // 2 the picture in the middle
    { "left",       2.0f, 25.0f, 0.8f, -0.05f, true },           // 3
    { "right",     -2.0f, 25.0f, -0.8f, -0.05f, true },          // 4
    { "shopdoor",  -5.0f, 17.0f, 1.571f, -0.35f, false },        // 5 a path through the border
    { "corner",    -4.0f, 8.5f, 0.75f, -0.35f, false },          // 6
    { "boards",     0.0f, 26.5f, 3.142f, -0.12f, false },        // 7
    { "dock",       5.5f, 14.0f, -1.571f, -0.25f, false },       // 8
    { "east",      19.0f, 24.0f, 1.2f, -0.05f, true },           // 9 from the river
    { "petpath",  -12.0f, 12.45f, 1.571f, -0.30f, false },       // a
    { "cave",       0.0f, 9.5f, 0.0f, -0.20f, false },           // b
    { "edge",      -8.4f, 11.6f, 0.5f, -0.45f, false },          // c the border close by
    { "southeast",  6.0f, 28.5f, -2.5f, -0.30f, false },         // d
    { "rimwest",   -7.6f, 22.4f, 1.571f, -0.62f, false },        // e what stands along the border
    { "rimnorth",  -4.8f,  4.3f, 0.0f, -0.62f, false },          // f
};

int main(int argc, char** argv) {
    const char* dir = argc > 1 ? argv[1] : ".";
    int only = argc > 2 ? atoi(argv[2]) : -1;
    const char* when = argc > 3 ? argv[3] : "dn";
    const char* views = argc > 4 ? argv[4] : "0123456789abcdef";
    c3Init();
    blockArtInit();
    places3dInit();
    noCrosshair = true;
    static const char* const WN[5] = { "haven", "crimson", "frost", "fungal", "celestial" };
    for (int w = 0; w < 5; w++) {
        if (only >= 0 && w != only) continue;
        for (const char* t = when; *t; t++) {
            C3State s;
            fakeMs = (*t == 'n' ? 900ull : 300ull) * 1000;
            setupWorld(w, &s);
            places3dSetWorld(w);
            boardsSetShopWorld(w, shops3dName(w), shops3dMotto(w), NULL, NULL);
            tex[TEX_BOARD].pix = boardsPixels(); tex[TEX_BOARD].w = BOARDS_TEX_W; tex[TEX_BOARD].h = BOARDS_TEX_H;
            s.floor = 3; fillFloor(3, 1, 40);
            s.pets[0] = -1; s.merchantHere = true;
            for (int f = 0; f < 60; f++) { s.frame = 100 + f; places3dTick(&s); }
            for (const char* v = views; *v; v++) {
                int i = *v >= 'a' ? *v - 'a' + 10 : *v - '0';
                if (i < 0 || i >= (int)(sizeof VIEWS / sizeof VIEWS[0])) continue;
                char nm[64];
                c3ResetPlayer();
                c3p.thirdPerson = VIEWS[i].third;
                s.hideYou = !VIEWS[i].third;
                c3p.x = VIEWS[i].x; c3p.z = VIEWS[i].z; c3p.yaw = VIEWS[i].yaw; c3p.pitch = VIEWS[i].pitch;
                C3Camera up;
                fixedCam = NULL;
                if (i == 0) {
                    c3Camera(&s, &up);
                    up.eye[0] = 0; up.eye[1] = 33; up.eye[2] = 19; up.yaw = 0; up.pitch = -1.5707f; up.fogNear = 500; up.fogFar = 600;
                    fixedCam = &up;
                }
                snprintf(nm, sizeof nm, "%s_%c_%c_%s", WN[w], *t, *v, VIEWS[i].name);
                render(&s, dir, nm);
            }
        }
    }
    return 0;
}
