// PC preview of the Quest Board corner: the board's notes and the weekly Big Job's post (bigjob3d.c),
// using places3d_preview.c's rasterizer (same build line, this file instead).
//   ./quests3d_preview outdir       (writes .ppm files)
#define PL_NO_MAIN
#include "places3d_preview.c"
#undef main
#include "bigjob3d.h"

static void bigTex(int state) {
    BoardsInput in;
    memset(&in, 0, sizeof in);
    in.nQuests = 3;
    snprintf(in.quests[0].text, 48, "Mine 140 Copper"); snprintf(in.quests[0].count, 56, "96 / 140");
    snprintf(in.quests[0].reward, 48, "Triple Luck Potion ingredients"); in.quests[0].frac = 96 / 140.0f;
    in.quests[0].hasOre = true; in.quests[0].ore[0] = 200; in.quests[0].ore[1] = 120; in.quests[0].ore[2] = 70;
    snprintf(in.quests[1].text, 48, "Hit a boss's weak spot 30 times"); snprintf(in.quests[1].count, 56, "12 / 30");
    snprintf(in.quests[1].reward, 48, "$25,000"); in.quests[1].frac = 0.4f;
    snprintf(in.quests[2].text, 48, "Catch a Drip fish"); snprintf(in.quests[2].count, 56, "1 / 1");
    snprintf(in.quests[2].reward, 48, "$25,000"); in.quests[2].frac = 1; in.quests[2].state = 2;
    snprintf(in.questFoot, sizeof in.questFoot, "New quests in 5h 12m");
    snprintf(in.bigTitle, sizeof in.bigTitle, state ? "Gold Fever" : "Giant Hunt");
    snprintf(in.big.text, 48, state ? "Clear 3 golden floors" : "Defeat 3 bosses");
    snprintf(in.big.count, 56, state ? "3 / 3" : "1 / 3");
    snprintf(in.big.reward, 48, "$125,000"); in.big.frac = state ? 1 : 1 / 3.0f; in.big.state = state;
    snprintf(in.bigShards, sizeof in.bigShards, "+5 Star Shards");
    snprintf(in.bigFoot, sizeof in.bigFoot, "4 days left");
    int y0, y1;
    boardsUpdate(&in, &y0, &y1);
    tex[TEX_BOARD].pix = boardsPixels(); tex[TEX_BOARD].w = BOARDS_TEX_W; tex[TEX_BOARD].h = BOARDS_TEX_H;
}
static void at(float x, float z, float pitch) {           // look at the post from (x, z)
    c3p.x = x; c3p.z = z; c3p.pitch = pitch;
    c3p.yaw = atan2f(-(BIGJOB_X - x), -(BIGJOB_Z - z));
}
int main(int argc, char** argv) {
    const char* dir = argc > 1 ? argv[1] : ".";
    c3Init(); blockArtInit(); places3dInit();
    C3State s;
    fakeMs = 300ull * 1000;
    setupWorld(0, &s);
    s.floor = 3; fillFloor(3, 1, 40); s.pets[0] = -1;
    c3ResetPlayer(); c3p.thirdPerson = false;
    bigTex(0);
    at(BIGJOB_X + 0.3f, 34.2f, 0.12f); render(&s, dir, "bj_1_front");
    at(-7.6f, 34.6f, 0.05f); render(&s, dir, "bj_2_left");
    at(-5.6f, 29.5f, 0.02f); render(&s, dir, "bj_3_row");
    bigTex(1); s.bigJobReady = true; s.questReady = true; s.frame = 140;
    at(-3.4f, 34.4f, 0.12f); render(&s, dir, "bj_4_ready");
    fakeMs = 900ull * 1000;
    setupWorld(0, &s); bigTex(1); s.floor = 3; s.pets[0] = -1; s.bigJobReady = true; s.frame = 140;
    c3p.thirdPerson = true; at(-6.6f, 33.4f, 0.0f); render(&s, dir, "bj_5_night");
    setupWorld(2, &s); bigTex(0); s.floor = 3; s.pets[0] = -1;
    at(-5.0f, 33.8f, 0.0f); render(&s, dir, "bj_6_frost_night");
    bigJob3dStats();
    return 0;
}
