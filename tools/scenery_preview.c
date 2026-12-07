// Renders the scenery to PNG-ready PPM screenshots on a PC (no 3DS needed).
//   gcc -O2 -DSCENERY_PREVIEW -Itools -Isource tools/scenery_preview.c source/scenery.c -lm -o scenery_preview
//   ./scenery_preview outdir
#include "scenery.h"
#include <stdio.h>
#include <string.h>
#include <math.h>

static int W, H; static u8 fb[400 * 240 * 3];
static u64 fakeMs;
u64 osGetTime(void) { return fakeMs; }
bool C2D_DrawRectSolid(float x, float y, float z, float w, float h, u32 c) {
    (void)z;
    int x0 = (int)floorf(x), y0 = (int)floorf(y), x1 = (int)floorf(x + w), y1 = (int)floorf(y + h);
    if (x0 < 0) x0 = 0; if (y0 < 0) y0 = 0; if (x1 > W) x1 = W; if (y1 > H) y1 = H;
    int r = c & 255, g = (c >> 8) & 255, b = (c >> 16) & 255, a = c >> 24;
    for (int yy = y0; yy < y1; yy++) for (int xx = x0; xx < x1; xx++) {
        u8* p = &fb[(yy * W + xx) * 3];
        p[0] = (p[0] * (255 - a) + r * a) / 255; p[1] = (p[1] * (255 - a) + g * a) / 255; p[2] = (p[2] * (255 - a) + b * a) / 255;
    }
    return true;
}
static void save(const char* dir, const char* name) {
    char path[512]; snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
    FILE* f = fopen(path, "wb"); fprintf(f, "P6\n%d %d\n255\n", W, H); fwrite(fb, 3, W * H, f); fclose(f);
}
static void town(int frame, float px) {
    W = 400; H = 240; memset(fb, 0, sizeof fb);
    sceneryUpdate();
    drawOutsideBack(frame);
    drawSellerStall(14); drawShopHouse(100); drawAlchemistHut(186, frame);
    drawCavePortal(272, frame); drawRebirthTemple(346, frame);
    drawPlayerSprite(px - 3, 190, frame); drawPlayerSprite(px, 190, frame);
    drawOutsideFront(frame);
    C2D_DrawRectSolid(0, 0, 0, 400, 50, C2D_Color32(0, 0, 0, 70));
}
int main(int argc, char** argv) {
    const char* dir = argc > 1 ? argv[1] : ".";
    struct { const char* n; int secs; } times[] = {
        { "town_1_morning", 120 }, { "town_2_noon", 300 }, { "town_3_sunset_start", 520 },
        { "town_4_sunset", 600 }, { "town_5_dusk", 680 }, { "town_6_night", 900 }, { "town_7_sunrise", 1180 } };
    for (unsigned i = 0; i < sizeof times / sizeof times[0]; i++) {
        fakeMs = (u64)times[i].secs * 1000;
        town(400 + i * 37, i % 2 ? 230 : 160);
        save(dir, times[i].n);
    }
    // mine themes (fake ore field in the middle)
    const char* tn[NUM_THEMES] = { "topsoil", "stone", "crystal", "magma", "crimson", "void",
                                   "frost", "fungal", "celestial" };
    for (int t = 0; t < NUM_THEMES; t++) {
        W = 320; H = 240; memset(fb, 0, sizeof fb);
        drawMineSides(t, 48, 224, 300 + t * 50);
        drawMineFrame(t, 48, 224);
        for (int y = 0; y < 15; y++) for (int x = 0; x < 14; x++) {
            u32 c = ((x * 7 + y * 3) % 11 == 0) ? mineEmptyColor(t) : C2D_Color32(120 + (x * y) % 40, 120, 120, 255);
            C2D_DrawRectSolid(48 + x * 16, y * 16, 0, 15, 15, c);
        }
        char n[64]; snprintf(n, sizeof n, "mine_%d_%s", t + 1, tn[t]); save(dir, n);
    }
    W = 400; H = 240; memset(fb, 0, sizeof fb);
    C2D_DrawRectSolid(0, 0, 0, 400, 240, C2D_Color32(40, 28, 58, 255));
    drawRebirthRoomBackdrop(200); save(dir, "rebirth_room_extras");
    // Rebirth Room, both screens
    W = 400; H = 240; memset(fb, 0, sizeof fb);
    drawRebirthRoomTop(300); save(dir, "rebirth_room_top");
    W = 320; H = 240; memset(fb, 0, sizeof fb);
    drawRebirthRoomBottom(300); drawRoomPlayer(160, 200, 300); save(dir, "rebirth_room_bottom");
    // pets following the miner in town (both animation frames)
    for (int k = 0; k < 2; k++) {
        W = 400; H = 240; memset(fb, 0, sizeof fb);
        fakeMs = (u64)(k ? 900 : 300) * 1000;
        sceneryUpdate();
        drawOutsideBack(500);
        drawPlayerSprite(60, 190, 500);
        for (int p = 0; p < NUM_PET_SPRITES; p++)
            for (int a = 0; a < 2; a++) drawPetSprite(p, 110 + p * 60 + a * 22, (p == 1 || p == 3) ? 165 : 183, a, false, true);
        drawOutsideFront(500);
        save(dir, k ? "pets_night" : "pets_day");
    }
    // Hall of Fame (left of town), day and night
    bool trophies[25];
    for (int i = 0; i < 25; i++) trophies[i] = (i * 7) % 3 != 0;
    for (int k = 0; k < 2; k++) {
        W = 400; H = 240; memset(fb, 0, sizeof fb);
        fakeMs = (u64)(k ? 900 : 300) * 1000;
        sceneryUpdate();
        drawHallBack(500);
        drawEmptyPlot(HALL_PLOT_X0);
        drawStatsBoard(HALL_BOARD_X0, 500);
        drawTrophyHall(HALL_TROPHY_X0, 500, trophies, 25);
        drawPlayerSprite(300, 190, 500);
        drawHallFront(500);
        save(dir, k ? "hall_night" : "hall_day");
    }
    // every world's outside, day / sunset / night, town and Hall of Fame
    static const char* wn[5] = { "haven", "crimson", "frost", "fungal", "celestial" };
    static const int ws[3] = { 300, 600, 900 };
    static const char* wt[3] = { "day", "sunset", "night" };
    for (int w = 0; w < 5; w++) {
        scenerySetWorld(w);
        for (int k = 0; k < 3; k++) {
            fakeMs = (u64)ws[k] * 1000;
            char n[64];
            town(700 + w * 31, 170);
            snprintf(n, sizeof n, "world_%d_%s_%s", w + 1, wn[w], wt[k]); save(dir, n);
            if (k == 1) continue;
            W = 400; H = 240; memset(fb, 0, sizeof fb);
            sceneryUpdate();
            drawHallBack(500);
            drawEmptyPlot(HALL_PLOT_X0);
            drawStatsBoard(HALL_BOARD_X0, 500);
            drawTrophyHall(HALL_TROPHY_X0, 500, trophies, 25);
            drawPlayerSprite(300, 190, 500);
            drawHallFront(500);
            snprintf(n, sizeof n, "world_%d_%s_hall_%s", w + 1, wn[w], wt[k]); save(dir, n);
        }
    }
    scenerySetWorld(0);
    return 0;
}
