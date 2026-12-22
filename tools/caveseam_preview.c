// PC preview of the mine walls where one floor meets the next (cave3d.c) and of
// blocks breaking down. Uses world3d_preview.c's software rasterizer, with the
// batches' z origin at 0. Links every source/*.c the other cave previews need.
//   ./caveseam_preview outdir [views]      (writes .ppm files)
//   views: s = the seam between two floors, b = every change of cave (the wall of the 3 floors
//          before it and the one after, and a look down the mine), c = blocks at every stage of breaking (default: sbc)
#define main world3d_preview_main
#include "world3d_preview.c"
#undef main

static void openFloor(C3State* s, int world, int floor, int behind) {
    setupWorld(world, s);
    s->maxFloor = 300;
    s->minFloor = floor > behind ? floor - behind : 1;
    s->floor = floor;
    s->pets[0] = -1;
    fillFloor(floor, 7 + floor, 30);
    c3ResetPlayer();
    c3p.thirdPerson = false;
}
static void shot(C3State* s, const char* dir, const char* name, float x, float z, float yaw, float pitch) {
    c3p.x = x; c3p.z = z; c3p.y = 0; c3p.yaw = yaw; c3p.pitch = pitch;
    for (int f = s->frame - 12; f <= s->frame; f++) blockArtAnimate(s->cave, s->floor, f);
    render(s, dir, name);
}

int main(int argc, char** argv) {
    const char* dir = argc > 1 ? argv[1] : ".";
    const char* views = argc > 2 ? argv[2] : "sbc";
    static const int LAST[5] = { 100, 150, 200, 250, 300 };
    char name[64];
    static C3State s;
    c3Init();
    blockArtInit();
    fakeMs = 300ull * 1000;
    if (strchr(views, 's'))
        for (int w = 0; w < 5; w++)
            for (int b = 0; b < LAST[w] / SEC_FLOORS; b++) {
                openFloor(&s, w, b * SEC_FLOORS + 12, 4);
                s.frame = 660;
                float z = c3FloorZ(w, s.minFloor, s.floor - 1);        // the seam in the middle of the picture
                snprintf(name, sizeof name, "seam_%d_%02d", w, b);
                shot(&s, dir, name, 1.5f, z + 5.0f, 0.75f, 0.05f);
            }
    if (strchr(views, 'b'))                                            // every change of cave: floors 23, 24, 25 (boss), 26 (a world's end: 97, 98, 99, 100)
        for (int w = 0; w < 5; w++)
            for (int b = 1; b <= LAST[w] / SEC_FLOORS; b++) {
                int end = b * SEC_FLOORS, f0 = end < LAST[w] ? end - 2 : end - 3;
                openFloor(&s, w, end + (end < LAST[w] ? 3 : 0), end < LAST[w] ? 8 : 5);
                s.maxFloor = LAST[w];
                s.frame = 660;
                for (int i = 0; i < 4; i++) {
                    snprintf(name, sizeof name, "lead_%d_%02d_%d", w, b, i);
                    // straight at the left wall, at the middle of that floor
                    float z = c3FloorZ(w, s.minFloor, f0 + i) - c3FloorD(w, f0 + i) * 0.5f;
                    if (end == LAST[w] && i == 3) memset(grid, 0, sizeof grid);
                    shot(&s, dir, name, -1.6f, z, 1.5708f, 0.0f);
                }
                snprintf(name, sizeof name, "down_%d_%02d", w, b);      // looking down the mine from floor 23
                shot(&s, dir, name, 2.5f, c3FloorZ(w, s.minFloor, f0 + 1) + 3.0f, 0.55f, 0.0f);
                if (end < LAST[w]) continue;
                snprintf(name, sizeof name, "finale_%d", w);            // in the last floor, and from the floor before
                shot(&s, dir, name, 4.5f, c3FloorZ(w, s.minFloor, end) + 1.0f, 0.75f, -0.05f);
            }
    if (strchr(views, 'c'))
        for (int w = 0; w < 5; w++) {                                  // untouched on the left, one hit from breaking on the right
            openFloor(&s, w, 12, 2);
            s.frame = 660;
            static const int ORE[5][4] = { { 1, 3, 5, 6 }, { 9, 12, 14, 2 }, { 17, 19, 21, 23 }, { 25, 27, 29, 31 }, { 33, 35, 37, 40 } };
            for (int i = 0; i < C3_ROWS * C3_COLS; i++) hp[i] = mhp[i] = 700;
            for (int y = 0; y < CHUNK_H; y++)
                for (int x = 0; x < CHUNK_W; x++) {
                    int i = c3Row(y, 0) * C3_COLS + x, st = x - 3;
                    grid[i] = ORE[w][y];
                    if (st > 0 && st < 8) hp[i] = 700 - st * 100 + 40;
                }
            snprintf(name, sizeof name, "crack_%d", w);
            shot(&s, dir, name, 0.0f, c3FloorZ(w, s.minFloor, s.floor) + 3.6f, 0.0f, 0.1f);
        }
    return 0;
}
