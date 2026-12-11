// PC preview of the 3D town weather events (V1.1.2): Gold Rush and Meteor Shower,
// the 3D part (amb3d.c amb3dEventMotes) and the sky part (scenery.c), as .ppm files.
//
//   S=source; gcc -O2 -DSCENERY_PREVIEW -Itools -I$S tools/wx3d_preview.c (same sources as amb3d_preview) -lm -o wx3d_preview
//   ./wx3d_preview outdir
#define main world3d_preview_main
#include "world3d_preview.c"
#undef main
#include "boards3d.h"

static void boardsTex(void) {
    BoardsInput in;
    memset(&in, 0, sizeof in);
    int y0, y1;
    boardsUpdate(&in, &y0, &y1);
    tex[TEX_BOARD].pix = boardsPixels(); tex[TEX_BOARD].w = BOARDS_TEX_W; tex[TEX_BOARD].h = BOARDS_TEX_H;
}

int main(int argc, char** argv) {
    const char* dir = argc > 1 ? argv[1] : ".";
    c3Init();
    blockArtInit();
    static C3State s;
    static const char* WN[5] = { "haven", "crimson", "frost", "fungal", "celestial" };
    static const char* EN[3] = { "", "goldrush", "meteors" };
    static const unsigned long long TOD[2] = { 300, 900 };
    static const char* TN[2] = { "day", "night" };
    static const int WORLDS[3] = { 0, 2, 4 };
    static const int FR[4] = { 0, 30, 70, 160 };
    if (argc > 3) {                     // ./wx3d_preview outdir <event 1|2> <world> [night]: a 40-frame sequence
        int ev = atoi(argv[2]), w = atoi(argv[3]), t = argc > 4;
        for (int f = 0; f < 40; f++) {
            fakeMs = TOD[t] * 1000ull;
            setupWorld(w, &s);
            boardsTex();
            s.floor = 1; fillFloor(1, 7 + w, 20);
            s.frame = 1200 + f * 8;
            fakeMs = TOD[t] * 1000ull + f * 8 * 16ull;
            sceneryUpdate();
            s.townEvent = ev; s.townEventStr = 1.0f;
            scenerySetTownEvent(ev, 1.0f);
            c3ResetPlayer();
            c3p.x = 0; c3p.z = 18; c3p.yaw = 0.15f; c3p.pitch = 0.1f; c3p.thirdPerson = true;
            s.pets[0] = -1;
            char name[64];
            snprintf(name, sizeof name, "seq_%s_%03d", EN[ev], f);
            render(&s, dir, name);
        }
        return 0;
    }
    for (int ev = 1; ev <= 2; ev++)
        for (int wi = 0; wi < 3; wi++)
            for (int t = 0; t < 2; t++)
                for (int f = 0; f < 4; f++) {
                    int w = WORLDS[wi];
                    fakeMs = TOD[t] * 1000ull;
                    setupWorld(w, &s);
                    boardsTex();
                    s.floor = 1; fillFloor(1, 7 + w, 20);
                    s.frame = 1200 + FR[f];
                    fakeMs = TOD[t] * 1000ull + FR[f] * 16ull;
                    sceneryUpdate();
                    s.townEvent = ev; s.townEventStr = 1.0f;
                    scenerySetTownEvent(ev, 1.0f);
                    static const float GOLD[3] = { 1.0f, 0.82f, 0.42f }, VIOLET[3] = { 0.62f, 0.42f, 1.0f };
                    const float* tc = ev == 1 ? GOLD : VIOLET;
                    for (int i = 0; i < 3; i++) {
                        s.sky[i] += (tc[i] - s.sky[i]) * 0.28f;
                        s.outside[i] *= 1.0f + (tc[i] - 0.8f) * 0.18f;
                    }
                    c3ResetPlayer();
                    c3p.x = 0; c3p.z = 18; c3p.yaw = (f & 1) ? 0.9f : 0.15f; c3p.pitch = f == 3 ? 0.45f : 0.12f;
                    c3p.thirdPerson = f != 3;
                    s.pets[0] = -1;
                    char name[64];
                    snprintf(name, sizeof name, "%s_%s_%s_%d", EN[ev], WN[w], TN[t], f);
                    render(&s, dir, name);
                }
    return 0;
}
