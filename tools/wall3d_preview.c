// PC preview of the living cave walls (wall3d.c): renders every mine section
// inside its world's cave over a few seconds, as numbered .ppm frames
// (tools/world3d_preview.c does the drawing).
//
//   S=source; gcc -O2 -DSCENERY_PREVIEW -Itools -I$S tools/wall3d_preview.c $S/wall3d.c (continued)
//     $S/cave3d.c $S/amb3d.c $S/boss3d.c $S/cart3d.c $S/mesh3d.c $S/tex3d.c $S/facades.c $S/facades_scn.c $S/facades_riv.c \
//     $S/scenery.c $S/riverside.c $S/blockart.c $S/blockart_data.c $S/deco3d.c $S/places3d.c $S/portals3d.c \
//     $S/actors3d.c $S/vox3d.c $S/boards3d.c $S/font_data.c -lm -o wall3d_preview
//   ./wall3d_preview outdir [frames] [step]
#define main world3d_preview_main
#include "world3d_preview.c"
#undef main

int mineSection(int cave, int floor);

int main(int argc, char** argv) {
    const char* dir = argc > 1 ? argv[1] : ".";
    int frames = argc > 2 ? atoi(argv[2]) : 1, step = argc > 3 ? atoi(argv[3]) : 6;
    c3Init();
    blockArtInit();
    static C3State s;
    // world + a floor in each of the 12 sections
    static const int WORLD[12] = { 0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4 };
    static const int FLOOR[12] = { 12, 38, 62, 88, 40, 110, 60, 160, 80, 180, 100, 220 };
    static const float YAW[12] = { 0.7f, -0.7f, 0.7f, 0.7f, -0.7f, 0.7f, 0.7f, -0.7f, 0.7f, -0.7f, 0.7f, -0.7f };
    fakeMs = 300ull * 1000;
    for (int sec = 0; sec < 12; sec++) {
        setupWorld(WORLD[sec], &s);
        s.maxFloor = 300;
        s.minFloor = FLOOR[sec] - 3;               // a few dug-out floors behind you
        s.floor = FLOOR[sec];
        fillFloor(FLOOR[sec], 7 + sec, 30);
        c3ResetPlayer();
        int fi = s.floor - s.minFloor;
        s.pets[0] = -1;
        c3p.thirdPerson = false;
        c3p.x = YAW[sec] > 0 ? -1.5f : 2.5f; c3p.z = -ENTRY_LEN - CHUNK_D * fi + 5.5f; c3p.yaw = YAW[sec]; c3p.pitch = 0.12f;
        printf("section %d = %d\n", sec, mineSection(s.cave, s.floor));
        for (int f = 0; f < frames; f++) {
            s.frame = 600 + f * step;
            blockArtAnimate(s.cave, s.frame);       // Fungal worms
            char name[64];
            snprintf(name, sizeof name, "wall_%02d_%03d", sec, f);
            render(&s, dir, name);
        }
    }
    return 0;
}
