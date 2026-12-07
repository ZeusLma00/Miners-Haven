// Renders Riverside / weather screenshots on a PC (PPM files).
//   gcc -O2 -DSCENERY_PREVIEW -Itools -Isource tools/riverside_preview.c source/riverside.c source/scenery.c -lm -o riverside_preview
//   ./riverside_preview outdir
#include "riverside.h"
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
static int rects;
static void save(const char* dir, const char* name) {
    char path[512]; snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
    FILE* f = fopen(path, "wb"); fprintf(f, "P6\n%d %d\n255\n", W, H); fwrite(fb, 3, W * H, f); fclose(f);
}
static void scene(int world, int secs, int frame, bool merchant, int rod, int wx, float px) {
    W = 400; H = 240; memset(fb, 0, sizeof fb);
    fakeMs = (u64)secs * 1000; sceneryUpdate();
    scenerySetWorld(world);
    drawRiversideBack(world, frame);
    drawMerchantWagon(MERCHANT_X0, frame, merchant);
    drawPlayerSprite(px - 2, 190, frame); drawPlayerSprite(px, 190, frame);
    if (rod >= 0) drawFishingRod(px, 190, 320, rod, frame, false);
    drawRiversideFront(world, frame);
    drawTownWeather(wx, frame, 1.0f);
    C2D_DrawRectSolid(0, 0, 0, 400, 50, C2D_Color32(0, 0, 0, 80));
}
int main(int argc, char** argv) {
    const char* d = argv[1];
    scene(0, 300, 500, false, 1, 0, 236); save(d, "riverside_day_fishing");
    scene(0, 900, 500, true, 3, 0, 236);  save(d, "riverside_night_merchant");
    scene(0, 300, 520, false, 2, 1, 236); save(d, "riverside_goldrush_bite");
    scene(0, 900, 540, true, 0, 2, 90);   save(d, "riverside_meteors_night");
    static const char* wn[5] = { "haven", "crimson", "frost", "fungal", "celestial" };
    for (int w = 1; w < 5; w++) { char n[64]; scene(w, w % 2 ? 900 : 300, 600, w % 2, 1, 0, 236); snprintf(n, 64, "riverside_%s", wn[w]); save(d, n); }
    // town with weather
    W = 400; H = 240; memset(fb, 0, sizeof fb); fakeMs = 300000; sceneryUpdate(); scenerySetWorld(0);
    drawOutsideBack(500); drawSellerStall(14); drawShopHouse(100); drawAlchemistHut(186, 500); drawOutsideFront(500);
    drawTownWeather(TOWNWX_GOLDRUSH, 500, 1); save(d, "town_goldrush");
    W = 400; H = 240; memset(fb, 0, sizeof fb); fakeMs = 300000; sceneryUpdate();
    drawOutsideBack(530); drawSellerStall(14); drawShopHouse(100); drawAlchemistHut(186, 530); drawOutsideFront(530);
    drawTownWeather(TOWNWX_METEORS, 530, 1); save(d, "town_meteors_day");
    return 0;
}
