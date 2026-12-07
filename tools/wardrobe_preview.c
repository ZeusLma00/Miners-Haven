// Renders the Wardrobe looks (characters, hats, outfits, pickaxe skins) and
// the miner in town / the depth view to PPM screenshots on a PC.
//   gcc -O2 -DSCENERY_PREVIEW -Itools -Isource tools/wardrobe_preview.c source/scenery.c -lm -o wardrobe_preview
//   ./wardrobe_preview outdir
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
static void panel(void) {
    W = 400; H = 240; memset(fb, 0, sizeof fb);
    C2D_DrawRectSolid(0, 0, 0, 400, 240, C2D_Color32(46, 34, 25, 255));
    C2D_DrawRectSolid(0, 196, 0, 400, 44, C2D_Color32(92, 66, 44, 255));
}
static bool oreColor(int floor, unsigned pick, u8 rgb[3]) { (void)floor; (void)pick; rgb[0] = 90; rgb[1] = 225; rgb[2] = 235; return true; }

int main(int argc, char** argv) {
    const char* dir = argc > 1 ? argv[1] : ".";
    fakeMs = 300 * 1000; sceneryUpdate();
    // characters: no hat (top row is drawn with the helmet in the town shots)
    panel();
    for (int c = 0; c < NUM_CHARACTERS; c++) drawMinerPreview(30 + c * 56, 120, 2, 0, c, 1, 0, 0);
    for (int c = 0; c < NUM_CHARACTERS; c++) drawMinerPreview(30 + c * 56, 200, 2, 0, c, 0, 0, 0);
    save(dir, "ward_characters");
    panel();
    for (int h = 0; h < NUM_HATS; h++) drawMinerPreview(24 + (h % 5) * 78, h < 5 ? 112 : 206, 3, 0, 0, h, 0, 0);
    save(dir, "ward_hats");
    panel();
    for (int o = 0; o < NUM_OUTFITS; o++) drawMinerPreview(24 + (o % 5) * 78, o < 5 ? 112 : 206, 3, 0, 0, 0, o, 0);
    save(dir, "ward_outfits");
    panel();
    for (int p = 0; p < NUM_PICKSKINS; p++) drawPickSkinIcon(14 + (p % 5) * 78, p < 5 ? 40 : 140, 5, p, 40);
    save(dir, "ward_pickaxes");
    // mixed looks, swinging (frame 220 = strike pose)
    panel();
    static const int mix[6][4] = { { 1, 2, 1, 1 }, { 2, 4, 5, 4 }, { 3, 3, 2, 2 }, { 4, 5, 9, 3 }, { 5, 7, 4, 5 }, { 6, 9, 8, 8 } };
    for (int i = 0; i < 6; i++) drawMinerPreview(28 + (i % 3) * 130, i < 3 ? 112 : 206, 3, i % 2 ? 230 : 120, mix[i][0], mix[i][1], mix[i][2], mix[i][3]);
    save(dir, "ward_mixed");
    // town, day and night, with a few looks walking
    static const int ws[2] = { 300, 900 };
    for (int k = 0; k < 2; k++) {
        W = 400; H = 240; memset(fb, 0, sizeof fb);
        fakeMs = (u64)ws[k] * 1000; sceneryUpdate();
        scenerySetWorld(k ? 2 : 0);
        drawOutsideBack(500);
        drawShopHouse(100);
        for (int i = 0; i < 5; i++) {
            scenerySetLook(i + (k ? 2 : 0), (i * 3 + k) % NUM_HATS, (i * 2 + k) % NUM_OUTFITS, (i + k * 4) % NUM_PICKSKINS);
            float x = 40 + i * 76;
            drawPlayerSprite(x + (i % 2 ? 3 : -3), 190, 500); drawPlayerSprite(x, 190, 500);
        }
        drawOutsideFront(500);
        save(dir, k ? "ward_town_night" : "ward_town_day");
    }
    // depth view: Bolt in Dragon Scale with the Flame Pick, mid-swing
    scenerySetWorld(0);
    W = 400; H = 240; memset(fb, 0, sizeof fb);
    DepthView v; memset(&v, 0, sizeof v);
    v.cave = 0; v.floor = 30; v.minFloor = 1; v.maxFloor = 100; v.scroll = 30; v.mining = true; v.oreColorAt = oreColor;
    scenerySetLook(5, 4, 5, 4);
    drawDepthView(&v, 7);
    save(dir, "ward_depth_mining");
    // Rebirth Room bottom with Nova
    W = 320; H = 240; memset(fb, 0, sizeof fb);
    scenerySetLook(6, 9, 9, 8);
    drawRebirthRoomBottom(300); drawRoomPlayer(160, 200, 300); drawRoomPlayer(160, 200, 300);
    save(dir, "ward_rebirth_room");
    return 0;
}
