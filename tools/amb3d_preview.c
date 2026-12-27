// PC preview of the 3D town's ambient particles and skies (amb3d.c + scenery.c
// drawSky3D): every world by day, dusk and night from the plaza, as .ppm files
// (tools/world3d_preview.c does the drawing).
//
//   S=source; gcc -O2 -DSCENERY_PREVIEW -Itools -I$S tools/amb3d_preview.c $S/amb3d.c $S/wall3d.c (continued)
//     $S/cave3d.c $S/entrance3d.c $S/boss3d.c $S/cart3d.c $S/mesh3d.c $S/tex3d.c $S/facades.c $S/facades_scn.c $S/facades_riv.c $S/bldg3d.c $S/bldg3d_tex.c $S/plaza3d.c $S/plaza3d_tex.c $S/plaza3d_rim.c \
//     $S/scenery.c $S/worldsky.c $S/skythings.c $S/skyart_*.c $S/riverside.c $S/blockart.c $S/blockart_data.c $S/deco3d.c $S/celdeco3d.c $S/places3d.c $S/petcorner3d.c $S/wares3d.c $S/shard3d.c $S/portals3d.c \
//     $S/actors3d.c $S/vox3d.c $S/boards3d.c $S/font_data.c $S/wardrobe3d.c -lm -lz -o amb3d_preview
//   ./amb3d_preview outdir [frames] [step]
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
    int frames = argc > 2 ? atoi(argv[2]) : 1, step = argc > 3 ? atoi(argv[3]) : 4;
    c3Init();
    blockArtInit();
    static C3State s;
    static const char* WN[5] = { "haven", "crimson", "frost", "fungal", "celestial" };
    // time of day: fakeMs drives scenery.c's clock (300 s = day, 900 s = night, ~600 s = dusk)
    static const unsigned long long TOD[3] = { 300, 590, 900 };
    static const char* TN[3] = { "day", "dusk", "night" };
    // views: plaza looking at the cave; plaza looking the other way; looking up at the sky
    static const float VX[3] = { 0.0f, 3.0f, 0.0f }, VZ[3] = { 16.0f, 20.0f, 18.0f }, VY[3] = { 0.25f, 3.0f, 0.35f }, VP[3] = { 0.18f, 0.05f, 0.62f };
    for (int w = 0; w < 5; w++)
        for (int t = 0; t < 3; t++)
            for (int v = 0; v < 3; v++) {
                fakeMs = TOD[t] * 1000ull;
                setupWorld(w, &s);
                boardsTex();
                s.floor = 1; fillFloor(1, 7 + w, 20);
                for (int f = 0; f < frames; f++) {
                    s.frame = 600 + w * 37 + f * step;
                    fakeMs = TOD[t] * 1000ull + f * step * 16ull;
                    sceneryUpdate();
                    c3ResetPlayer();
                    c3p.x = VX[v]; c3p.z = VZ[v]; c3p.yaw = VY[v]; c3p.pitch = VP[v];
                    c3p.thirdPerson = v != 2;
                    s.pets[0] = v == 2 ? -1 : 3;              // the sky shot: first person, nothing in the way
                    char name[64];
                    if (frames > 1) snprintf(name, sizeof name, "%s_%s_%d_%03d", WN[w], TN[t], v, f);
                    else snprintf(name, sizeof name, "%s_%s_%d", WN[w], TN[t], v);
                    render(&s, dir, name);
                }
            }
    return 0;
}
