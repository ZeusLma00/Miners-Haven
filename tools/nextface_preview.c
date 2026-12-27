// PC preview of the cave face past the current floor (cave3d.c buildNextFace):
// the next floor's first layer shown as real ore, a golden next floor, a boss
// floor's chamber, plus close-ups of the HD ores. Writes .ppm files.
//
//   S=source; gcc -O2 -DSCENERY_PREVIEW -Itools -I$S tools/nextface_preview.c $S/wall3d.c (continued)
//     $S/cave3d.c $S/entrance3d.c $S/amb3d.c $S/boss3d.c $S/cart3d.c $S/mesh3d.c $S/tex3d.c $S/facades.c $S/facades_scn.c $S/facades_riv.c $S/bldg3d.c $S/bldg3d_tex.c $S/plaza3d.c $S/plaza3d_tex.c $S/plaza3d_rim.c \
//     $S/scenery.c $S/worldsky.c $S/skythings.c $S/skyart_*.c $S/riverside.c $S/blockart.c $S/blockart_data.c $S/blockart_hd.c $S/deco3d.c $S/celdeco3d.c $S/places3d.c $S/petcorner3d.c $S/wares3d.c $S/shard3d.c \
//     $S/portals3d.c $S/actors3d.c $S/vox3d.c $S/boards3d.c $S/font_data.c -lm -lz -o nextface_preview
//   ./nextface_preview outdir
#define main world3d_preview_main
#include "world3d_preview.c"
#undef main

static int nextG[C3_ROWS * C3_COLS];

static void scene(C3State* s, int world, int floor, unsigned seed, int nextKind) {
    setupWorld(world, s);
    s->maxFloor = 300;
    s->minFloor = floor - 2;
    s->floor = floor;
    fillFloor(floor, seed, 0);
    for (int i = 0; i < C3_ROWS * C3_COLS; i++) {          // most of this floor dug out: a few blocks left at the front
        int row = i / C3_COLS, x = i % C3_COLS;
        bool keep = c3CellZ(row) == 0 && (x < 2 || x > 11) && c3CellY(row) < 2;
        if (!keep) grid[i] = 0;
    }
    for (int i = 0; i < C3_ROWS * C3_COLS; i++) {          // the next floor
        unsigned h = (unsigned)(i * 2246822519u) ^ (seed * 3266489917u);
        h ^= h >> 15; h *= 2654435761u; h ^= h >> 13;
        nextG[i] = 1 + (int)(h % 3 == 0 ? (h >> 4) % (floor < 30 ? 6 : 20) : (h >> 6) % 2);
        if (nextKind == 1) nextG[i] = 20;                   // golden: all Starmetal
    }
    nextG[c3Row(1, 0) * C3_COLS + 7] = 0;                   // a cave pocket
    s->nextGrid = nextG;
    s->nextBoss = nextKind == 2;
    s->nextBossType = 9;
    s->bossX0 = 3; s->bossCells = 8;
    c3ResetPlayer();
    int fi = s->floor - s->minFloor;
    s->pets[0] = -1;
    c3p.thirdPerson = false;
    c3p.x = 0.5f; c3p.z = -ENTRY_LEN - CHUNK_D * fi - 0.6f; c3p.yaw = 0.18f; c3p.pitch = -0.05f;
}

int main(int argc, char** argv) {
    const char* dir = argc > 1 ? argv[1] : ".";
    c3Init();
    blockArtInit();
    static C3State s;
    fakeMs = 300ull * 1000;
    s.frame = 600;
    scene(&s, 0, 12, 3, 0);  s.frame = 600; render(&s, dir, "next_1_haven_ores");
    scene(&s, 0, 62, 5, 0);  s.frame = 600; render(&s, dir, "next_2_crystal_ores");
    scene(&s, 2, 40, 9, 1);  s.frame = 600; render(&s, dir, "next_3_frost_golden");
    scene(&s, 0, 24, 4, 2);  s.frame = 600; c3p.z += 3.5f; c3p.yaw = 0.05f; render(&s, dir, "next_4_boss_chamber");
    scene(&s, 1, 74, 6, 2);  s.frame = 640; c3p.z += 3.5f; c3p.yaw = -0.1f; c3p.thirdPerson = true; render(&s, dir, "next_5_crimson_boss");
    // close-up of the HD ores: stand right at a wall of blocks
    scene(&s, 0, 60, 11, 0);
    for (int i = 0; i < C3_ROWS * C3_COLS; i++) grid[i] = 0;
    for (int y = 0; y < CHUNK_H; y++)
        for (int x = 3; x < 11; x++) grid[c3Row(y, 1) * C3_COLS + x] = 2 + ((x - 3) + y * 8) % 39;
    c3p.x = 0.0f; c3p.z = -ENTRY_LEN - CHUNK_D * 2 + 0.6f; c3p.yaw = 0.0f; c3p.pitch = 0.05f;
    render(&s, dir, "next_6_hd_ores_closeup");
    c3p.thirdPerson = true;
    render(&s, dir, "next_7_hd_ores_third");
    return 0;
}
