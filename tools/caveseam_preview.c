// PC preview of the mine walls where one floor meets the next (cave3d.c) and of
// blocks breaking down. Uses world3d_preview.c's software rasterizer, with the
// batches' z origin at 0. Links every source/*.c the other cave previews need.
//   ./caveseam_preview outdir [views]      (writes .ppm files)
//   views: s = the seam between two floors, b = the change of cave after a boss,
//          w = the same, straight at the wall, c = blocks at every stage of breaking (default: sbwc)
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
    const char* views = argc > 2 ? argv[2] : "sbwc";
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
    if (strchr(views, 'b'))
        for (int w = 0; w < 5; w++) {
            openFloor(&s, w, 2 * SEC_FLOORS + 3, 6);
            s.frame = 660;
            float z = c3FloorZ(w, s.minFloor, 2 * SEC_FLOORS + 1);     // the first floor after the boss
            snprintf(name, sizeof name, "band_%d", w);
            shot(&s, dir, name, 1.5f, z + 5.0f, 0.75f, 0.05f);
        }
    if (strchr(views, 'w'))                                            // the change of cave, looking straight at the wall
        for (int w = 0; w < 5; w++) {
            openFloor(&s, w, 2 * SEC_FLOORS + 3, 6);
            s.frame = 660;
            float z = c3FloorZ(w, s.minFloor, 2 * SEC_FLOORS + 1);
            snprintf(name, sizeof name, "wall_%d", w);
            shot(&s, dir, name, -2.6f, z - 2.0f, 1.5708f, 0.0f);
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
