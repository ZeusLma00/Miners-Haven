// PC preview of the V1.2.0 "medium" 3D items: the traveling merchant's 3D wagon (day / night /
// empty camp) and a pet walking out of Willow's pen when you adopt it.
//
//   S=source; gcc -O2 -DSCENERY_PREVIEW -Itools -I$S tools/medium3d_preview.c (continued)
//     $S/cave3d.c $S/entrance3d.c $S/amb3d.c $S/boss3d.c $S/cart3d.c $S/mesh3d.c $S/tex3d.c $S/facades.c $S/facades_scn.c $S/facades_riv.c $S/bldg3d.c $S/bldg3d_tex.c $S/plaza3d.c $S/plaza3d_tex.c $S/plaza3d_rim.c \
//     $S/scenery.c $S/worldsky.c $S/skythings.c $S/skyart_*.c $S/riverside.c $S/blockart.c $S/blockart_data.c $S/deco3d.c $S/celdeco3d.c $S/places3d.c $S/petcorner3d.c $S/wares3d.c $S/shard3d.c \
//     $S/boards3d.c $S/font_data.c $S/vox3d.c $S/actors3d.c $S/portals3d.c (+ whatever world3d_preview.c needs) -lm -lz
//   ./medium3d_preview outdir       (writes .ppm files)
#define main w3d_main
#include "world3d_preview.c"
#undef main
#include "places3d.h"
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
    places3dInit();
    C3State s;
    fakeMs = 900ull * 1000;                                   // night: the merchant's here
    setupWorld(0, &s);
    boardsTex();
    s.floor = 3; fillFloor(3, 1, 40);
    s.pets[0] = s.pets[1] = -1;
    s.merchantHere = true;
    for (int f = 0; f < 120; f++) { s.frame = 100 + f; places3dTick(&s); }
    c3ResetPlayer();
    c3p.thirdPerson = true;
    c3p.x = 13.2f; c3p.z = 30.0f; c3p.yaw = -1.5708f; c3p.pitch = -0.05f; render(&s, dir, "mw_1_wagon_night");
    c3p.x = 14.0f; c3p.z = 35.0f; c3p.yaw = -0.85f; render(&s, dir, "mw_2_wagon_night_front");
    c3p.x = 14.6f; c3p.z = 31.0f; c3p.yaw = -1.5708f; c3p.thirdPerson = false; c3p.pitch = -0.1f; render(&s, dir, "mw_3_counter_first_person");
    c3p.thirdPerson = true; c3p.pitch = -0.05f;
    fakeMs = 300ull * 1000;                                   // day
    setupWorld(0, &s); boardsTex(); s.floor = 3; s.pets[0] = s.pets[1] = -1; s.merchantHere = true;
    c3p.x = 14.0f; c3p.z = 35.0f; c3p.yaw = -0.85f; render(&s, dir, "mw_4_wagon_day_front");
    c3p.x = 14.0f; c3p.z = 25.0f; c3p.yaw = -2.3f; render(&s, dir, "mw_5_wagon_day_back");
    c3p.thirdPerson = false; c3p.x = 15.2f; c3p.z = 32.3f; c3p.yaw = -1.85f; c3p.pitch = -0.02f;
    for (int f = 0; f < 90; f++) { s.frame = 2000 + f; places3dTick(&s); }
    render(&s, dir, "mw_7_merchant_close");
    c3p.thirdPerson = true; c3p.x = 14.4f; c3p.z = 33.6f; c3p.yaw = -1.9f; c3p.pitch = 0.05f; render(&s, dir, "mw_8_merchant_third_person");
    c3p.thirdPerson = true; c3p.pitch = -0.05f;
    s.merchantHere = false;
    c3p.x = 12.5f; c3p.z = 30.0f; c3p.yaw = -1.5708f; render(&s, dir, "mw_6_empty_camp");

    // adopting a pet: the Crystal Fox walks out of the pen to you
    s.merchantHere = false;
    c3p.x = -17.3f; c3p.z = 17.6f; c3p.yaw = 0.75f; c3p.pitch = -0.15f; c3p.thirdPerson = false;
    for (int f = 0; f < 60; f++) { s.frame = 300 + f; places3dTick(&s); }
    s.pets[0] = 1;                                            // the Bat: it flies out
    places3dAdoptPet(1);
    int shot = 0;
    for (int f = 0; f < 900; f++) {
        s.frame = 400 + f;
        places3dTick(&s);
        float x, y, z, yaw;
        int st = places3dAdoptState(1, &x, &y, &z, &yaw);
        if (f == 1 || f == 30 || f == 55 || f == 75 || st == 2) {
            char nm[40]; snprintf(nm, sizeof nm, "pa_%d_adopt_f%d", ++shot, f);
            printf("%s: state %d at %.2f %.2f\n", nm, st, x, z);
            render(&s, dir, nm);
        }
        if (st == 2) { places3dAdoptDone(); break; }
    }
    return 0;
}
