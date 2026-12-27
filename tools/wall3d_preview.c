// PC preview of the living cave walls (wall3d.c): renders every mine section
// inside its world's cave over a few seconds, as numbered .ppm frames
// (tools/world3d_preview.c does the drawing).
//
//   S=source; gcc -O2 -DSCENERY_PREVIEW -Itools -I$S tools/wall3d_preview.c $S/wall3d.c (continued)
//     $S/cave3d.c $S/entrance3d.c $S/amb3d.c $S/boss3d.c $S/cart3d.c $S/mesh3d.c $S/tex3d.c $S/facades.c $S/facades_scn.c $S/facades_riv.c $S/bldg3d.c $S/bldg3d_tex.c $S/plaza3d.c $S/plaza3d_tex.c $S/plaza3d_rim.c \
//     $S/scenery.c $S/worldsky.c $S/skythings.c $S/skyart_*.c $S/riverside.c $S/blockart.c $S/blockart_data.c $S/blockart_hd.c $S/deco3d.c $S/celdeco3d.c $S/places3d.c $S/petcorner3d.c $S/wares3d.c $S/shard3d.c $S/portals3d.c \
//     $S/actors3d.c $S/vox3d.c $S/boards3d.c $S/font_data.c -lm -lz -o wall3d_preview
//   ./wall3d_preview outdir [frames] [step]
#define main world3d_preview_main
#include "world3d_preview.c"
#undef main

int main(int argc, char** argv) {
    const char* dir = argc > 1 ? argv[1] : ".";
    int frames = argc > 2 ? atoi(argv[2]) : 1, step = argc > 3 ? atoi(argv[3]) : 6;
    c3Init();
    blockArtInit();
    static C3State s;
    // every cave type: a floor in the middle of each world's 25-floor bands
    static const int SECS[5] = { 4, 6, 8, 10, 12 };
    int sec = 0;
    fakeMs = 300ull * 1000;
    for (int w = 0; w < 5; w++)
        for (int b = 0; b < SECS[w]; b++, sec++) {
            int floor = b * SEC_FLOORS + 12;
            float yaw = (sec & 1) ? -0.7f : 0.7f;
            setupWorld(w, &s);
            s.maxFloor = 300;
            s.minFloor = floor - 3;                    // a few dug-out floors behind you
            s.floor = floor;
            fillFloor(floor, 7 + sec, 30);
            c3ResetPlayer();
            int fi = s.floor - s.minFloor;
            s.pets[0] = -1;
            c3p.thirdPerson = false;
            c3p.x = yaw > 0 ? -1.5f : 2.5f; c3p.z = -ENTRY_LEN - CHUNK_D * fi + 5.5f; c3p.yaw = yaw; c3p.pitch = 0.12f;
            printf("section %d = %d %s\n", sec, mineSection(s.cave, s.floor), mineSectionName(mineSection(s.cave, s.floor)));
            for (int f = 0; f < frames; f++) {
                s.frame = 600 + f * step;
                blockArtAnimate(s.cave, s.floor, s.frame);
                char name[64];
                snprintf(name, sizeof name, "wall_%02d_%03d", sec, f);
                render(&s, dir, name);
            }
        }
    return 0;
}
