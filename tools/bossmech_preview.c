// PC preview of the boss signature mechanics (chase #49, boss3d.c mechOverlay):
// each world's Giant in its mechanic's state. Build like boss3d_preview.c (+ blockart_hd,
// wall3d, wardrobe3d, pets3d), then ./bossmech_preview outdir (writes .ppm files)
#define main world3d_preview_main
#include "world3d_preview.c"
#undef main
#include "actors3d.h"
#include "boss3d.h"

static void fixTex(void) { for (int t = 0; t < NUM_TEX3; t++) if (!tex[t].pix) tex[t] = tex[TEX_MISC]; }
static void tick(C3State* s, int frames) {
    for (int i = 0; i < frames; i++) { s->frame++; c3Tick(s); C3Camera c; c3Camera(s, &c); c3Build(s, &c, rects); }
}
static void at(float x, float z, float yaw, float pitch) { c3p.x = x; c3p.z = z; c3p.yaw = yaw; c3p.pitch = pitch; }
static void bossFloor(C3State* s, int floor, int ore) {
    for (int i = 0; i < C3_ROWS * C3_COLS; i++) { grid[i] = 0; hp[i] = mhp[i] = 0; }
    for (int y = 6; y < 14; y++)
        for (int x = 3; x < 11; x++) { grid[y * C3_COLS + x] = ore; hp[y * C3_COLS + x] = mhp[y * C3_COLS + x] = 1; }
    s->floor = floor;
    s->bossActive = true; s->bossType = ore; s->bossX0 = 3; s->bossY0 = 6; s->bossCells = 8; s->bossFlash = 0;
    memcpy(s->bossRgb, ORE_RGB[ore], 3);
    s->bossHpFrac = 0.8f; s->bossGong = false;
    s->bossMech = 0; s->bossWeakCol = -1; s->bossShrug = 0;
    s->bossWeakFresh = s->bossHeat = s->bossIce = s->bossSpores = s->bossDark = s->bossStar = 0;
}
static void shot(C3State* s, const char* dir, const char* name) {
    float front = c3FloorFrontZ(s);
    at(0.6f, front + 4.2f, 0.0f, -0.04f); tick(s, 3);
    render(s, dir, name);
}
int main(int argc, char** argv) {
    const char* dir = argc > 1 ? argv[1] : ".";
    c3Init(); blockArtInit();
    C3State s;
    fakeMs = 300ull * 1000;
    int look[4] = { 0, 0, 0, 0 }, mate[4] = { 2, 4, 5, 4 };
    static const int ORE[5] = { 9, 16, 24, 30, 38 };
    for (int w = 0; w < 5; w++) {
        setupWorld(w, &s); fixTex(); s.pets[0] = -1; s.pets[1] = -1;
        actors3dSetLook(look, mate); c3ResetPlayer(); c3p.thirdPerson = true;
        bossFloor(&s, 25 * (w + 2), ORE[w]);
        s.bossMech = w;
        char nm[64];
        switch (w) {
            case 0: s.bossWeakCol = 5; s.bossWeakFresh = 0.3f; shot(&s, dir, "bm_1_haven_weak_spot"); break;
            case 1: s.bossHeat = 0.3f; shot(&s, dir, "bm_2a_crimson_warm");
                    s.bossHeat = 1.0f; shot(&s, dir, "bm_2b_crimson_white_hot"); break;
            case 2: s.bossIce = 0.35f; shot(&s, dir, "bm_3a_frost_freezing_over");
                    s.bossIce = 1.0f; shot(&s, dir, "bm_3b_frost_frozen"); break;
            case 3: s.bossSpores = 0.5f; shot(&s, dir, "bm_4a_fungal_6_spores");
                    s.bossSpores = 1.0f; shot(&s, dir, "bm_4b_fungal_12_spores"); break;
            case 4: s.bossDark = 1.0f; shot(&s, dir, "bm_5a_celestial_eclipse");
                    s.bossDark = 0; s.bossStar = 1.0f; shot(&s, dir, "bm_5b_celestial_starfall"); break;
        }
        (void)nm;
    }
    return 0;
}
