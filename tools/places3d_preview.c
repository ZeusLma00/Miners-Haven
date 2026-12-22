// PC preview of the Shop room, Barnaby, the Wardrobe, Willow's Pet Corner and
// the board writing (places3d.c + boards3d.c), using world3d_preview.c's
// software rasterizer.
//
//   S=source; gcc -O2 -DSCENERY_PREVIEW -Itools -I$S tools/places3d_preview.c (continued)
//     $S/cave3d.c $S/amb3d.c $S/boss3d.c $S/cart3d.c $S/mesh3d.c $S/tex3d.c $S/facades.c $S/facades_scn.c $S/facades_riv.c \
//     $S/scenery.c $S/riverside.c $S/blockart.c $S/blockart_data.c $S/deco3d.c $S/celdeco3d.c $S/places3d.c $S/wares3d.c \
//     $S/boards3d.c $S/font_data.c $S/vox3d.c $S/actors3d.c $S/portals3d.c -lm -o places3d_preview
//   ./places3d_preview outdir       (writes .ppm files)
#define main w3d_main
#include "world3d_preview.c"
#undef main
#ifdef PL_NO_MAIN              // (quests3d_preview.c brings its own)
#define main pl_main
#endif
#include "places3d.h"
#include "boards3d.h"

static void boardsTex(void) {
    BoardsInput in;
    memset(&in, 0, sizeof in);
    static const char* L[14] = { "Play time", "This run", "Fastest rebirth", "Rebirths", "Max depth", "Floors cleared",
        "Blocks broken", "Ore collected", "Money earned", "Critical hits", "Potions crafted", "Pickaxes crafted",
        "Mined by pets", "Achievement bonus" };
    static const char* V[14] = { "3h 12m", "41m 05s", "1h 58m", "2", "142", "318", "24.1K", "19.7K", "$4.21M", "1,204", "17", "5", "2,311", "+18%" };
    for (int i = 0; i < 14; i++) {
        snprintf(in.stats[i].label, sizeof in.stats[i].label, "%s", L[i]);
        snprintf(in.stats[i].value, sizeof in.stats[i].value, "%s", V[i]);
        in.stats[i].gold = i == 8 || i == 13;
    }
    in.nStats = 14;
    snprintf(in.statsFoot, sizeof in.statsFoot, "A: ore collection + more");
    in.nQuests = 3;
    snprintf(in.quests[0].text, 48, "Mine 40 Copper"); snprintf(in.quests[0].count, 56, "40 / 40");
    snprintf(in.quests[0].reward, 48, "Speed Potion ingredients"); in.quests[0].frac = 1; in.quests[0].state = 1;
    in.quests[0].hasOre = true; in.quests[0].ore[0] = 200; in.quests[0].ore[1] = 120; in.quests[0].ore[2] = 70;
    snprintf(in.quests[1].text, 48, "Clear 12 floors"); snprintf(in.quests[1].count, 56, "5 / 12");
    snprintf(in.quests[1].reward, 48, "$25.0K"); in.quests[1].frac = 5 / 12.0f;
    snprintf(in.quests[2].text, 48, "Earn $50.0K at the Marketplace"); snprintf(in.quests[2].count, 56, "50.0K / 50.0K");
    snprintf(in.quests[2].reward, 48, "$10.0K"); in.quests[2].frac = 1; in.quests[2].state = 2;
    snprintf(in.questFoot, sizeof in.questFoot, "New quests in 5h 12m");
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
    fakeMs = 300ull * 1000;
    setupWorld(0, &s);
    boardsTex();
    static const unsigned char PR[7][3] = { {150,120,90},{200,120,70},{190,190,200},{255,205,60},{120,230,255},{170,90,255},{255,90,90} };
    places3dSetShopInfo(7, PR, 3, false);
    s.floor = 3; fillFloor(3, 1, 40);
    s.questReady = true;
    s.pets[0] = -1;
    for (int f = 0; f < 120; f++) { s.frame = 100 + f; places3dTick(&s); }

    c3ResetPlayer();
    c3p.thirdPerson = false;
    // Hall of Fame boards (around z 40)
    c3p.x = -1.5f; c3p.z = 36.0f; c3p.yaw = 3.14159f; c3p.pitch = 0.0f;
    c3pPlaced(FAC_STATS, NULL, NULL, NULL);
    { float x, z; int d; if (c3pPlaced(FAC_STATS, &x, &z, &d)) { c3p.x = x + (d == 1 ? 6.5f : d == 3 ? -6.5f : 0); c3p.z = z + (d == 0 ? 6.5f : d == 2 ? -6.5f : 0); c3p.yaw = d == 0 ? 0 : d == 1 ? -1.5708f : d == 2 ? 3.14159f : 1.5708f; } }
    render(&s, dir, "pl_1_stats_board");
    { float x, z; int d; if (c3pPlaced(FAC_QUEST_READY, &x, &z, &d) || c3pPlaced(FAC_QUEST, &x, &z, &d)) { c3p.x = x + (d == 1 ? 6.5f : d == 3 ? -6.5f : 0); c3p.z = z + (d == 0 ? 6.5f : d == 2 ? -6.5f : 0); c3p.yaw = d == 0 ? 0 : d == 1 ? -1.5708f : d == 2 ? 3.14159f : 1.5708f; } }
    render(&s, dir, "pl_2_quest_board");
    // the Wardrobe (faces west, at x 12.9 z 25.5)
    c3p.thirdPerson = true;
    c3p.x = 8.6f; c3p.z = 25.5f; c3p.yaw = -1.5708f; c3p.pitch = -0.05f;
    render(&s, dir, "pl_3_wardrobe");
    // the Pet Corner: signpost from the plaza, then Willow and the pen
    c3p.x = -7.5f; c3p.z = 13.5f; c3p.yaw = 1.25f; render(&s, dir, "pl_4_pet_sign_plaza");
    c3p.x = -15.0f; c3p.z = 12.45f; c3p.yaw = 1.5708f; render(&s, dir, "pl_5_pet_corner");
    c3p.x = -17.6f; c3p.z = 17.6f; c3p.yaw = 0.75f; render(&s, dir, "pl_5b_pet_pen");
    // the Shop: walk in
    c3p.x = -9.5f; c3p.z = 17.0f; c3p.yaw = 1.5708f;
    render(&s, dir, "pl_6_shop_door_outside");
    places3dEnterShop();
    s.room = c3Room();
    places3dSay(NPC_BARNABY, "Come in, come in!");
    for (int f = 0; f < 60; f++) { s.frame = 300 + f; places3dTick(&s); }
    c3p.thirdPerson = false;
    render(&s, dir, "pl_7_shop_inside_counter");
    c3p.z = 297.6f; c3p.yaw = -1.3f; render(&s, dir, "pl_8_shop_pickaxe_rack");
    c3p.yaw = 1.3f; render(&s, dir, "pl_9_shop_west_wall");
    c3p.z = 296.9f; c3p.x = 0; c3p.yaw = 3.14159f; render(&s, dir, "pl_10_shop_door_inside");
    c3p.thirdPerson = true; c3p.z = 299.5f; c3p.yaw = 0.0f; render(&s, dir, "pl_11_shop_third_person");
    places3dLeaveShop(); s.room = c3Room();
    printf("after leaving: x %.2f z %.2f yaw %.2f room %d\n", c3p.x, c3p.z, c3p.yaw, s.room);
    // night: lanterns
    fakeMs = 900ull * 1000;
    setupWorld(0, &s); boardsTex(); s.floor = 3; s.pets[0] = -1; s.questReady = true;
    c3p.x = -13.5f; c3p.z = 12.45f; c3p.yaw = 1.5708f; render(&s, dir, "pl_12_pet_corner_night");
    c3p.x = 8.6f; c3p.z = 25.5f; c3p.yaw = -1.5708f; render(&s, dir, "pl_13_wardrobe_night");
    return 0;
}
