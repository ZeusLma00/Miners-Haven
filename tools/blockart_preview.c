// Renders ore textures and mine back walls to PPM screenshots on a PC.
//   (on 3DS each block is one textured quad; here the atlas pixels are drawn as 1x1 rects)
//   gcc -O2 -DSCENERY_PREVIEW -Itools -Isource tools/blockart_preview.c source/blockart.c source/blockart_data.c source/scenery.c -lm -o blockart_preview
//   ./blockart_preview outdir
#include "blockart.h"
#include <stdio.h>
#include <string.h>
#include <math.h>

static int W, H; static u8 fb[1200 * 1000 * 3];
static float S = 1;          // zoom
u64 osGetTime(void) { return 300000; }
static int count;
bool C2D_DrawRectSolid(float x, float y, float z, float w, float h, u32 c) {
    (void)z; count++;
    x *= S; y *= S; w *= S; h *= S;
    int x0 = (int)floorf(x), y0 = (int)floorf(y), x1 = (int)floorf(x + w), y1 = (int)floorf(y + h);
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > W) x1 = W;
    if (y1 > H) y1 = H;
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
// ore colors (copy of BLOCKS[] in main.c) and world tints
static const int COL[ORE_ART_COUNT][3] = {
    {60,40,25},{120,120,120},{35,35,40},{205,165,140},{215,120,50},{190,200,210},{95,100,135},{210,20,20},
    {235,195,40},{90,225,235},{30,80,200},{55,25,85},{235,230,220},{140,150,175},{60,150,170},{110,220,60},{200,40,160},
    {110,170,255},{40,160,90},{240,150,120},{250,250,140},{25,10,60},{240,240,255},
    {180,230,255},{110,195,235},{225,248,255},{150,170,215},{110,255,190},{80,130,255},
    {205,180,145},{170,220,80},{110,200,40},{215,255,140},{80,255,60},{255,120,200},
    {180,160,255},{255,210,80},{215,225,240},{140,90,255},{255,110,220},{255,250,200}};
static const int TINT[5][4] = { {0,0,0,0}, {45,150,8,8}, {30,120,200,255}, {30,110,230,60}, {25,235,200,255} };
static int curCave, dmg = 100;
static void bake(int c) {
    static unsigned char rgb[ORE_ART_COUNT][3];
    for (int i = 0; i < ORE_ART_COUNT; i++) for (int k = 0; k < 3; k++) rgb[i][k] = (unsigned char)COL[i][k];
    blockArtBake(rgb, TINT[c][0], TINT[c][1], TINT[c][2], TINT[c][3]);
}
static const char* NAMES[ORE_ART_COUNT] = { "Dirt","Stone","Coal","Iron","Copper","Tin","Lead","Ardite","Gold","Diamond","Cobalt","Obsidian","Quartz","Titanium","Osmium","Uranium","Draconium","Mithril","Adamantite","Plutonium","Starmetal","Voidstone","Eternium","Frostite","Glacium","Cryolite","Rimesteel","Aurorium","Everfrost","Mycelite","Sporite","Venomite","Luminite","Toxium","Bloomstone","Astralite","Solarium","Lunarite","Cosmium","Nebulite","Celestium" };
// pool of ores per section for the mock mine
static const int POOLS[NUM_SECTIONS][6] = {
    {1,2,3,4,1,2},{5,6,7,2,3,5},{8,9,10,11,12,11},{13,14,15,16,11,13},
    {1,3,5,7,8,13},{17,18,19,20,21,22},
    {17,20,23,24,25,22},{26,27,28,23,24,25},{29,30,31,20,23,26},{32,33,34,29,30,31},{35,36,37,32,33,26},{38,39,40,35,36,37} };
static const int SECCAVE[NUM_SECTIONS] = {0,0,0,0,1,1,2,2,3,3,4,4};
static const int SECFLOOR[NUM_SECTIONS] = {10,40,60,90,40,120,20,80,20,80,20,80};
int main(int argc, char** argv) {
    const char* dir = argc > 1 ? argv[1] : ".";
    // 1) every ore, big, three damage stages, untinted
    blockArtInit();
    bake(0);
    S = 4; W = 1200; H = 960; memset(fb, 24, sizeof fb);
    for (int i = 1; i < ORE_ART_COUNT; i++) {
        int col = (i - 1) % 8, row = (i - 1) / 8;
        float x = 4 + col * 37, y = 4 + row * 47;
        drawOreBlock(i, x, y, 100, 0);
        drawOreBlock(i, x + 17, y, 70, 2);
    }
    save(dir, "ores_all_x4");
    // 2) a mock mine per section, with the real side walls
    for (int s = 0; s < NUM_SECTIONS; s++) {
        S = 1; W = 320; H = 240; memset(fb, 0, sizeof fb);
        curCave = SECCAVE[s]; bake(curCave);
        int theme = mineTheme(curCave, SECFLOOR[s]);
        drawMineSides(theme, 48, 224, 400);
        drawMineFrame(theme, 48, 224);
        count = 0;
        for (int y = 0; y < 15; y++) for (int x = 0; x < 14; x++) {
            unsigned h = (unsigned)(x * 2654435761u) ^ (unsigned)(y * 40503u) ^ (unsigned)(s * 977u);
            h ^= h >> 13; h *= 0x5bd1e995u; h ^= h >> 15;
            bool dug = (y < 4 && x > 3 && x < 11) || (y < 9 && (x == 6 || x == 7)) || (y >= 7 && y < 10 && x > 2 && x < 12) || (h % 7 == 0);
            if (dug) { drawBackWall(mineSection(curCave, SECFLOOR[s]), 48 + x * 16, y * 16, x, y, 7); continue; }
            int t = POOLS[s][h % 6];
            dmg = (h >> 8) % 5 == 0 ? 60 : 100;
            drawOreBlock(t, 48 + x * 16, y * 16, dmg, dmg < 100 ? 2 : 0);
        }
        
        char n[64]; snprintf(n, sizeof n, "mine_%02d_%s", s + 1, mineSectionName(s));
        for (char* p = n; *p; p++) if (*p == ' ') *p = '_';
        save(dir, n);
    }
    (void)NAMES;
    return 0;
}
