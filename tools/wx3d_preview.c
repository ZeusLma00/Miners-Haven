// PC preview of the 3D town weather events (riverside.h TOWNWX_*): the particles (amb3d.c
// amb3dEventMotes), the props (wx3d.c) and the sky (scenery.c), as .ppm files.
//
//   S=source; gcc -O2 -DSCENERY_PREVIEW -Itools -I$S tools/wx3d_preview.c (same sources as amb3d_preview) -lm -o wx3d_preview
//   ./wx3d_preview outdir                          every event in its own world, day and night, 4 views
//   ./wx3d_preview outdir <event> <world> [night]  a 40-frame sequence
#define main world3d_preview_main
#include "world3d_preview.c"
#undef main
#include "boards3d.h"
#include "wx3d.h"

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
    static const char* EN[8] = { "", "goldrush", "meteors", "ember", "aurora", "spore", "starfall", "market" };
    static const unsigned long long TOD[2] = { 300, 900 };
    static const char* TN[2] = { "day", "night" };
    static const int HOME[8] = { 0, 0, 2, 1, 2, 3, 4, 0 };      // the world each one is shown in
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
            wx3dTint(ev, 1.0f, s.sky, s.outside);
            c3ResetPlayer();
            c3p.x = 0; c3p.z = 18; c3p.yaw = 0.15f; c3p.pitch = 0.1f; c3p.thirdPerson = true;
            s.pets[0] = -1;
            char name[64];
            snprintf(name, sizeof name, "seq_%s_%03d", EN[ev], f);
            render(&s, dir, name);
        }
        return 0;
    }
    // plaza, along the west shops, the south side, a close look at a prop (first person)
    static const float VIEW[4][4] = { { 0, 21, 0.1f, 0.10f }, { -6.5f, 26, 0.35f, 0.02f }, { 0, 20, 3.5f, 0.12f }, { -6.5f, 23.9f, 0.75f, -0.16f } };
    for (int ev = 1; ev <= 7; ev++)
        for (int t = 0; t < 2; t++)
            for (int f = 0; f < 4; f++) {
                int w = HOME[ev];
                fakeMs = TOD[t] * 1000ull;
                setupWorld(w, &s);
                boardsTex();
                s.floor = 1; fillFloor(1, 7 + w, 20);
                s.frame = 1200 + FR[f];
                fakeMs = TOD[t] * 1000ull + FR[f] * 16ull;
                sceneryUpdate();
                s.townEvent = ev; s.townEventStr = 1.0f;
                scenerySetTownEvent(ev, 1.0f);
                wx3dTint(ev, 1.0f, s.sky, s.outside);
                c3ResetPlayer();
                c3p.x = VIEW[f][0]; c3p.z = VIEW[f][1]; c3p.yaw = VIEW[f][2]; c3p.pitch = VIEW[f][3];
                c3p.thirdPerson = f != 3;
                s.pets[0] = -1;
                char name[64];
                snprintf(name, sizeof name, "%d_%s_%s_%d", ev, EN[ev], TN[t], f);
                render(&s, dir, name);
            }
    return 0;
}
