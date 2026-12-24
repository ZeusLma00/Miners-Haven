// PC preview of the town's buildings (bldg3d.c) in every world, by day and by night,
// using world3d_preview.c's software rasterizer.
//
//   S=source; gcc -O2 -DW=800 -DH=480 -DSCENERY_PREVIEW -Itools -I$S tools/bldg3d_preview.c (continued)
//     $(ls $S/*.c | grep -v -e main.c -e gfx3d.c -e _gpu.c ...)      (see tools/bldg3d_preview.sh)
//   ./bldg3d_preview outdir [world 0-4 | -1 all] [d | n | dn] [views, e.g. 0123]     (writes .ppm files)
#define main w3d_main
#include "world3d_preview.c"
#undef main
#include "places3d.h"
#include "boards3d.h"
#include "shops3d.h"

typedef struct { const char* name; float x, z, yaw, pitch; bool third; } View;     // yaw 0 = north (the cave), + = west
static const View VIEWS[] = {
    { "plaza_west",   1.0f, 17.5f,  1.571f,  0.12f, false },     // 0 the three houses
    { "plaza_south",  0.5f, 26.0f,  3.142f,  0.10f, false },     // 1 the boards and the hall
    { "market",      -5.8f,  7.2f,  1.45f,   0.16f, false },     // 2
    { "shop",        -5.0f, 17.0f,  1.571f,  0.20f, false },     // 3
    { "alchemist",   -5.4f, 25.6f,  1.62f,   0.18f, false },     // 4
    { "hall",        10.3f, 29.3f,  3.142f,  0.20f, false },     // 5
    { "quest",       -8.4f, 31.6f,  3.0f,    0.12f, false },     // 6
    { "stats",        0.0f, 32.4f,  3.142f,  0.12f, false },     // 7
    { "wardrobe",     8.2f, 26.0f, -1.571f,  0.05f, false },     // 8
    { "wagon",       12.2f, 29.8f, -1.571f,  0.05f, false },     // 9
    { "corner_ne",   -4.5f, 12.8f,  1.1f,    0.15f, false },     // a market from the south side
    { "corner_sw",   -5.5f, 22.0f,  2.15f,   0.15f, false },     // b the alchemist from the north side
    { "play_west",    0.0f, 14.0f,  1.9f,    0.05f, true },      // c as you see it while you play
    { "play_south",   0.0f, 24.0f,  3.5f,    0.05f, true },      // d
    { "shop_back",   -20.0f, 20.5f, -1.0f,   0.10f, false },     // e behind the Shop
    { "door",        -9.4f, 15.6f,  1.571f,  0.10f, false },     // f close to the Shop door
    { "market_near", -9.2f,  8.0f,  1.571f,  0.05f, false },     // g
    { "alch_near",   -9.2f, 26.0f,  1.571f,  0.10f, false },     // h
    { "hall_near",   10.5f, 33.2f,  3.142f,  0.15f, false },     // i
    { "plaza_east",   2.0f, 25.0f, -1.571f,  0.08f, false },     // j the Wardrobe from the plaza
    { "ward_in",     12.3f, 25.5f,  1.571f, -0.10f, true },      // k standing in the Wardrobe, looking out
    { "ward_play",    9.0f, 25.5f, -1.571f, -0.05f, true },      // l walking up to it
    { "gems",        -8.2f, 34.0f,  1.571f,  0.16f, false },     // m the Gem Cutter
    { "gems_near",  -12.6f, 33.6f,  1.6f,    0.05f, false },     // n at Opal's counter
    { "gems_play",   -4.0f, 30.0f,  2.0f,    0.05f, true },      // o from the plaza
    { "gems_side",  -10.8f, 30.8f,  2.2f,    0.14f, false },     // p from the Alchemist's side
};

int main(int argc, char** argv) {
    const char* dir = argc > 1 ? argv[1] : ".";
    int only = argc > 2 ? atoi(argv[2]) : -1;
    const char* when = argc > 3 ? argv[3] : "dn";
    const char* views = argc > 4 ? argv[4] : "0123456789abcdefghijklmnop";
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
            s.pets[0] = -1; s.merchantHere = true; s.questReady = w & 1;
            for (int f = 0; f < 60; f++) { s.frame = 100 + f; places3dTick(&s); }
            for (const char* v = views; *v; v++) {
                int i = *v >= 'a' ? *v - 'a' + 10 : *v - '0';
                if (i < 0 || i >= (int)(sizeof VIEWS / sizeof VIEWS[0])) continue;
                char nm[64];
                c3ResetPlayer();
                c3p.thirdPerson = VIEWS[i].third;
                s.hideYou = !VIEWS[i].third;         // no pickaxe in front of the picture
                c3p.x = VIEWS[i].x; c3p.z = VIEWS[i].z; c3p.yaw = VIEWS[i].yaw; c3p.pitch = VIEWS[i].pitch;
                snprintf(nm, sizeof nm, "%s_%c_%c_%s", WN[w], *t, *v, VIEWS[i].name);
                render(&s, dir, nm);
            }
        }
    }
    return 0;
}
