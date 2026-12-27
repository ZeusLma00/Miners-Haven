// PC preview of the 3D boss ore and the Boss Gong (source/boss3d.c). Reuses
// world3d_preview.c's software rasterizer. Build (from the "3D MinersHaven" folder):
//   S=source; gcc -O2 -DSCENERY_PREVIEW -Itools -I$S tools/boss3d_preview.c \
//     $S/cave3d.c $S/entrance3d.c $S/amb3d.c $S/boss3d.c $S/cart3d.c $S/mesh3d.c $S/tex3d.c $S/facades.c $S/facades_scn.c $S/facades_riv.c $S/bldg3d.c $S/bldg3d_tex.c $S/plaza3d.c $S/plaza3d_tex.c $S/plaza3d_rim.c \
//     $S/scenery.c $S/worldsky.c $S/skythings.c $S/skyart_*.c $S/riverside.c $S/blockart.c $S/blockart_data.c $S/vox3d.c $S/actors3d.c \
//     $S/portals3d.c $S/places3d.c $S/petcorner3d.c $S/wares3d.c $S/shard3d.c $S/deco3d.c $S/celdeco3d.c $S/boards3d.c $S/font_data.c -lm -lz -o boss3d_preview
//   ./boss3d_preview outdir      (writes .ppm files)
#define main world3d_preview_main
#include "world3d_preview.c"
#undef main
#include "actors3d.h"
#include "boss3d.h"

static void fixTex(void) { for (int t = 0; t < NUM_TEX3; t++) if (!tex[t].pix) tex[t] = tex[TEX_MISC]; }

static void tick(C3State* s, int frames) {
    for (int i = 0; i < frames; i++) {
        s->frame++;
        c3Tick(s);
        C3Camera c; c3Camera(s, &c); c3Build(s, &c, rects);
    }
}
static void at(float x, float z, float yaw, float pitch) { c3p.x = x; c3p.z = z; c3p.yaw = yaw; c3p.pitch = pitch; }

// main.c's boss floor: everything empty but the 8 x 8 boss cells (cols 3-10, rows 4-11)
static void bossFloor(C3State* s, int floor, int ore) {
    for (int i = 0; i < C3_ROWS * C3_COLS; i++) { grid[i] = 0; hp[i] = mhp[i] = 0; }
    for (int y = 4; y < 12; y++)
        for (int x = 3; x < 11; x++) { grid[y * C3_COLS + x] = ore; hp[y * C3_COLS + x] = mhp[y * C3_COLS + x] = 1; }
    s->floor = floor;
    s->bossActive = true; s->bossType = ore; s->bossX0 = 3; s->bossY0 = 4; s->bossCells = 8; s->bossFlash = 0;
    memcpy(s->bossRgb, ORE_RGB[ore], 3);
    s->bossHpFrac = 1.0f;
    s->bossGong = false;
}

int main(int argc, char** argv) {
    const char* dir = argc > 1 ? argv[1] : ".";
    c3Init();
    blockArtInit();
    C3State s;
    fakeMs = 300ull * 1000;
    setupWorld(0, &s); fixTex();
    s.pets[0] = -1; s.pets[1] = -1;
    int look[4] = { 0, 0, 0, 0 }, mate[4] = { 2, 4, 5, 4 };
    actors3dSetLook(look, mate);
    c3ResetPlayer();
    c3p.thirdPerson = true;

    bossFloor(&s, 25, 8);
    float front = c3FloorFrontZ(&s);

    // walking up to the Giant: full health
    at(0.6f, front + 4.0f, 0.0f, -0.05f); tick(&s, 30);
    render(&s, dir, "boss3d_1_walk_up");
    at(-3.0f, front + 1.8f, 0.55f, -0.12f); tick(&s, 20);
    render(&s, dir, "boss3d_2_side_view");
    c3p.thirdPerson = false;
    at(0.0f, front + 1.0f, 0.0f, -0.05f); s.targetCx = 6; s.targetCy = 5;
    render(&s, dir, "boss3d_3_first_person");
    c3p.thirdPerson = true;

    // being hit: cracks spread, below 30% they glow
    s.bossHpFrac = 0.55f; s.bossFlash = 5;
    at(0.6f, front + 2.6f, 0.1f, -0.1f); tick(&s, 2);
    render(&s, dir, "boss3d_4_hit_cracked");
    s.bossHpFrac = 0.18f; s.bossFlash = 0; tick(&s, 6);
    render(&s, dir, "boss3d_5_almost_broken");

    // another world's boss (Frost, an icy blue ore)
    setupWorld(2, &s); fixTex(); s.pets[0] = -1; s.pets[1] = -1;
    bossFloor(&s, 50, 24);
    front = c3FloorFrontZ(&s);
    at(1.4f, front + 3.4f, -0.2f, -0.08f); tick(&s, 30);
    render(&s, dir, "boss3d_6_frost_boss");

    // knocked back: the Boss Gong stands in front of floor 24
    setupWorld(0, &s); fixTex(); s.pets[0] = -1; s.pets[1] = -1;
    fillFloor(24, 7, 70);
    s.floor = 24; s.bossActive = false; s.bossGong = true; s.bossGongRing = 999; s.bossGongVoted = false;
    front = c3FloorFrontZ(&s);
    float gx = 0, gz = 0;
    boss3dGongPos(&s, &gx, &gz);
    printf("gong at %.2f %.2f (floor front %.2f)\n", gx, gz, front);
    at(gx + 2.2f, gz + 2.2f, 0.75f, -0.1f); tick(&s, 30);
    render(&s, dir, "boss3d_7_gong_waiting");
    s.bossGongRing = 0; tick(&s, 10);
    render(&s, dir, "boss3d_8_gong_rung");
    s.bossGongRing = 999; s.bossGongVoted = true; tick(&s, 10);
    render(&s, dir, "boss3d_9_gong_coop_voted");
    at(-0.4f, gz + 5.0f, 0.15f, -0.08f); tick(&s, 4);
    render(&s, dir, "boss3d_10_gong_from_tunnel");
    return 0;
}
