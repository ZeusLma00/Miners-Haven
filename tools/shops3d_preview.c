// PC preview of every world's Shop (outside dressing, inside, the shopkeeper),
// using world3d_preview.c's software rasterizer.
//
//   S=source; gcc -O2 -DSCENERY_PREVIEW -Itools -I$S tools/shops3d_preview.c (continued)
//     $S/cave3d.c $S/entrance3d.c $S/amb3d.c $S/boss3d.c $S/cart3d.c $S/mesh3d.c $S/tex3d.c $S/facades.c $S/facades_scn.c $S/facades_riv.c $S/bldg3d.c $S/bldg3d_tex.c $S/plaza3d.c $S/plaza3d_tex.c $S/plaza3d_rim.c \
//     $S/scenery.c $S/worldsky.c $S/skythings.c $S/skyart_*.c $S/riverside.c $S/blockart.c $S/blockart_data.c $S/blockart_hd.c $S/deco3d.c $S/celdeco3d.c $S/places3d.c $S/petcorner3d.c $S/wares3d.c $S/shard3d.c \
//     $S/boards3d.c $S/font_data.c $S/vox3d.c $S/actors3d.c $S/portals3d.c $S/wall3d.c $S/pets3d.c $S/wardrobe3d.c \
//     $S/shopkeep3d.c $S/shops3d.c $S/shopkit3d.c $S/shoptex3d.c $S/shoprooms3d.c \
//     -lm -lz -o shops3d_preview
//   ./shops3d_preview outdir [world]     (writes .ppm files)
#define main w3d_main
#include "world3d_preview.c"
#undef main
#include "places3d.h"
#include "boards3d.h"
#include "shops3d.h"

static void boardsTex(void) {
    tex[TEX_BOARD].pix = boardsPixels(); tex[TEX_BOARD].w = BOARDS_TEX_W; tex[TEX_BOARD].h = BOARDS_TEX_H;
}

int main(int argc, char** argv) {
    const char* dir = argc > 1 ? argv[1] : ".";
    int only = argc > 2 ? atoi(argv[2]) : -1;
    c3Init();
    blockArtInit();
    places3dInit();
    static const char* const WN[5] = { "haven", "crimson", "frost", "fungal", "celestial" };
    for (int w = 0; w < 5; w++) {
        if (only >= 0 && w != only) continue;
        C3State s;
        fakeMs = 300ull * 1000;
        setupWorld(w, &s);
        places3dSetWorld(w);
        boardsSetShopWorld(w, shops3dName(w), shops3dMotto(w), NULL, NULL);
        boardsTex();
        s.floor = 3; fillFloor(3, 1, 40);
        s.pets[0] = -1;
        static const unsigned char PR[5][3] = { {150,120,90},{200,120,70},{190,190,200},{255,205,60},{120,230,255} };
        places3dSetShopInfo(4, PR, 3, w >= 3);
        { static const int FIRST[5] = { 0, 5, 8, 11, 14 }; places3dSetShopTools(FIRST[w], FIRST[w]); }
        for (int f = 0; f < 120; f++) { s.frame = 100 + f; places3dTick(&s); }
        char nm[64];
        c3ResetPlayer();
        c3p.thirdPerson = true;
        c3p.x = -4.5f; c3p.z = 19.5f; c3p.yaw = 1.85f; c3p.pitch = 0.05f;
        snprintf(nm, sizeof nm, "%s_1_outside", WN[w]); render(&s, dir, nm);
        c3p.thirdPerson = false;
        c3p.x = -7.0f; c3p.z = 13.0f; c3p.yaw = 2.2f; c3p.pitch = 0.12f;
        snprintf(nm, sizeof nm, "%s_2_outside_side", WN[w]); render(&s, dir, nm);
        places3dEnterShop();
        s.room = c3Room();
        for (int f = 0; f < 60; f++) { s.frame = 300 + f; places3dTick(&s); }
        { C3Camera cam; c3Camera(&s, &cam); for (int f = 0; f < 60 && (!f || !places3dShopReady()); f++) c3Build(&s, &cam, rects); }   // (the room is built over a few frames)
        c3p.thirdPerson = false;
        c3p.x = 0; c3p.z = 300.6f; c3p.yaw = 0; c3p.pitch = 0;
        snprintf(nm, sizeof nm, "%s_3_inside_door", WN[w]); render(&s, dir, nm);
        c3p.z = 297.6f; c3p.yaw = 0; c3p.pitch = 0.05f;
        snprintf(nm, sizeof nm, "%s_4_counter", WN[w]); render(&s, dir, nm);
        c3p.z = 297.6f; c3p.yaw = -1.3f; c3p.pitch = 0;
        snprintf(nm, sizeof nm, "%s_5_east_rack", WN[w]); render(&s, dir, nm);
        c3p.yaw = 1.3f;
        snprintf(nm, sizeof nm, "%s_6_west_wall", WN[w]); render(&s, dir, nm);
        c3p.z = 296.9f; c3p.x = 0; c3p.yaw = 3.14159f; c3p.pitch = 0.25f;
        snprintf(nm, sizeof nm, "%s_7_door_ceiling", WN[w]); render(&s, dir, nm);
        c3p.z = 296.62f; c3p.x = 0; c3p.yaw = 0; c3p.pitch = 0.12f;
        snprintf(nm, sizeof nm, "%s_8_keeper_close", WN[w]); render(&s, dir, nm);
        c3p.thirdPerson = true; c3p.z = 300.0f; c3p.x = 0; c3p.yaw = 0.0f; c3p.pitch = 0;
        snprintf(nm, sizeof nm, "%s_9_third_person", WN[w]); render(&s, dir, nm);
        places3dLeaveShop(); s.room = c3Room();
    }
    return 0;
}
