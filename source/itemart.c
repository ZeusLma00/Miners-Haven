// The menu pictures (see itemart.h). Fish come from fishart.c's voxel models;
// bottles and goods are the letter grids below. A dark outline is added to all.
#include "itemart.h"
#include "fishart.h"
#include <string.h>

static unsigned char pix[ITEMART_H][ITEMART_W][4];
// where things sit in the sheet
#define FISH_X(i)  (((i) % 6) * 40 + 1)
#define FISH_Y(i)  (((i) / 6) * 28 + 1)
#define DRIP_X(i)  FISH_X(i)
#define DRIP_Y(i)  (((i) / 6) * 28 + 200)
#define DARK_Y(i)  (((i) / 6) * 28 + 312)              // silhouettes (same x)
#define SMALL_X(i) (((i) % 12) * 21 + 1)
#define SMALL_Y(i) (((i) / 12) * 15 + 114)
#define POT_X(i)   (((i) % 12) * 20 + 1)
#define POT_Y(i)   (((i) / 12) * 22 + 146)
#define ITEM_X(i)  POT_X((i) + NUM_POTION_PICS)
#define ITEM_Y(i)  POT_Y((i) + NUM_POTION_PICS)

// 16 x 18 letter grids. L liquid, l light liquid, d dark liquid (per family);
// the other letters are fixed colors (PAL). '.' = nothing.
typedef const char* const Grid[18];
static const struct { char c; unsigned char r, g, b; } PAL[] = {
    { 'w', 255, 255, 255 }, { 'g', 196, 216, 236 }, { 'h', 132, 152, 186 }, { 'c', 178, 124, 72 }, { 'C', 122, 80, 46 },
    { 'y', 255, 214, 80 },  { 'Y', 206, 150, 36 },  { 'o', 255, 146, 40 },  { 'r', 222, 60, 56 },  { 'R', 146, 28, 44 },
    { 'e', 255, 240, 170 }, { 'b', 110, 210, 255 }, { 'B', 58, 130, 214 },  { 'i', 226, 246, 255 }, { 'n', 118, 198, 84 },
    { 'N', 66, 134, 58 },   { 'p', 150, 96, 226 },  { 'P', 88, 50, 156 },   { 'm', 255, 134, 220 }, { 't', 246, 226, 196 },
    { 'T', 206, 168, 122 }, { 'k', 44, 34, 48 },    { 'v', 226, 196, 255 }, { 'u', 184, 126, 255 }, { 'U', 116, 66, 200 },  { 'q', 74, 36, 142 },   { 's', 150, 156, 172 }, { 'S', 96, 100, 120 },
};
static const Grid BOTTLE[4] = {        // Double, Triple, Quadruple, Quintuple: fancier every step
    { "................", "................", "......cccc......", "......CccC......", "......gggg......", "......gwhh......",
      ".....ggwhhh.....", "....gg....hh....", "...gg......hh...", "..gwllLLLLLLhh..", "..gwlLLLLLLLdh..", "..gwLLLLLLLLdh..",
      "..ggLLLLLLLLdh..", "..ggLLLLLLLddh..", "...ggLLLLdddh...", "....ghhhhhhh....", "................", "................" },
    { "................", "......cccc......", "......CccC......", ".....ggwhhh.....", "......gwhh......", "......gwhh......",
      ".....gllLLh.....", "....gwlLLLdh....", "....gwLLLLdh....", "...gwlLLLLLdh...", "..gwlLLLLLLLdh..", "..gwLLLLLLLLdh..",
      "..gwLLLLLLLLdh..", "..ggLLLLLLLddh..", "...ggLLLLdddh...", "....ghhhhhhh....", "................", "................" },
    { "......yyyy......", ".....yeyyYY.....", "......yyYY......", ".......ss.......", "......gwhh......", "....yyyyyYYY....",
      "...gwlLLLLdh....", "..gwlLLLLLLdh...", ".gwlLLLLLLLLdh..", ".gwLLLLLLLLLLdh.", ".gwLLLLLLLLLLdh.", ".gwLLLLLLLLLLdh.",
      "..gwLLLLLLLLdh..", "...gwLLLLLLdh...", "....gwLLLLdh....", "....yyyyYYYY....", "...yyyyyyYYYY...", "................" },
    { ".......ee.......", "......eyyY......", "..ey.eyyyyY.yY..", "...yyyyyyyyYY...", "....yryyyyrY....", "....yyyyyYYY....",
      "...gwlLLLLdh....", "..gwlLLLLLLdh...", ".gwlLLLLLLLLdh..", "ygwLLLLLLLLLLdhY", "yywLLLLLLLLLLdYY", "ygwLLLLLLLLLLdhY",
      ".gwLLLLLLLLLLdh.", "..gwLLLLLLLLdh..", "...gwLLLLLLdh...", "....yyyyYYYY....", "..yyyyyyyyYYYY..", "..y..........Y.." },
};
static const unsigned char LIQ[3][3][3] = {        // light, plain, dark: Fast Clicks, Money, Luck
    { { 190, 244, 255 }, { 84, 196, 255 }, { 40, 118, 206 } },
    { { 255, 240, 160 }, { 255, 196, 50 }, { 206, 132, 20 } },
    { { 206, 255, 190 }, { 108, 224, 118 }, { 42, 150, 78 } },
};
static const char* const SIGN[3][5] = {            // what it does, on the glass
    { "..w..", ".ww..", "wwww.", "..ww.", "..w.." },            // a bolt
    { ".www.", "ww...", ".www.", "...ww", ".www." },            // money
    { "ww.ww", "wwwww", ".www.", "wwwww", "ww.ww" },            // a clover
};
static const Grid BREW[4] = {
    // Ember Tonic: a squat iron-bound jar with a live flame in it
    { "................", ".....SSSSSS.....", "....SssssssS....", ".....kkkkkk.....", "....gwoooohh....", "...gwooooorhh...",
      "..gwooyoooorhh..", "..gwoyyooyorrh..", ".SSSSSSSSSSSSSS.", ".gwoyyeyyyyorrh.", ".gwoyeweeyyoorh.", ".gwoyewweyyoorh.",
      ".SSSSSSSSSSSSSS.", "..gooyeeyyoorh..", "..grooyyyoorrh..", "...RrroorrrRR...", "....SSSSSSSS....", "................" },
    // Frost Draught: a vial carved from one icicle
    { "......cccc......", "......CccC......", "......iiib......", "....iiiiiiii....", "...iwbbbbbbBB...", "...iwibbbbbBB...",
      "...iwbbwbbbBB...", "....iwbbbbBB....", "....iwbbwbBB....", "....iwibbbBB....", ".....iwbbBB.....", ".....iwbbBB.....",
      ".....iwbwBB.....", "......iwBB......", "......iwBB......", ".......iB.......", ".......iB.......", "................" },
    // Spore Tea: a mossy teapot of a bottle under a mushroom cap
    { ".....rrrrrr.....", "...rrwwrrrrRR...", "..rrrwwrrrwrRR..", ".rrrrrrrrrrrrRR.", ".rwrrrrwwrrrwRR.", ".RRRRRRRRRRRRRR.",
      "....tTtTtTtT....", "......tTTT......", ".....gwnnNh.....", "...ggwnnnnNhh...", "..gwnnneennnNh..", "..gwnneeeennNh..",
      "..gwnnneennnNh..", "..gwnnnnnnnnNh..", "..ggnnnnnenNNh..", "...ghNNNNNNhh...", "....ghhhhhhh....", "................" },
    // Stardust Elixir: a star of glass, night sky inside
    { ".......yy.......", "......yyYY......", "......gwhh......", "......gphh......", ".....gwpphh.....", ".....gpmpPh.....",
      "ggggggpppPhhhhhh", ".gwpppppwpppPPh.", "..gwpmpppppppPh.", "...gwppeepmpPh..", "...ggppeeppPPh..", "...gwpppppppPh..",
      "..gwpppmppwppPh.", "..gwppPPPPpppPh.", ".gwppPhhhhPpppPh", ".gpPhh....hhPPPh", ".ghh........hhhh", "................" },
};
static const Grid ITEM[IT_COUNT] = {
    // Ingredient Crate
    { "................", "....bb...yy.....", "...bBBb.yYYy.rr.", "...bBBb.yYYyrRRr", "..CCCCCCCCCCCCCC", "..cccccccccccccC", "..CTTTTTTTTTTTcC", "..cCCCCCCCCCCCCC",
      "..cccccccccccccC", "..cTccccccccccTC", "..CCCCCCCCCCCCCC", "..cccccccccccccC", "..cTcccccccccTcC", "..CCCCCCCCCCCCCC", "..cccccccccccccC", "..CCCCCCCCCCCCCC", "................", "................" },
    // Pet Treat: a bone-shaped biscuit
    { "................", "................", "..........tt....", ".........ttttt..", ".........tttttt.", "..........ttttT.", ".........tttttT.", "........tTttT...",
      ".......tttT.....", "......tCtT......", "..tt.tttT.......", ".ttttttT........", ".tttttT.........", "..ttttT.........", "...tttT.........", "....TT..........", "................", "................" },
    // Golden Lure
    { "........s.......", ".......s.s......", "........s.......", ".......yy.......", "......yeyY......", ".....yewyyY.....", ".....yeyyyY.....", ".....yrryyY.....",
      ".....yrkyyY.....", ".....yyyyyY.....", "......yyyY......", ".......yY.......", "......r.sR......", ".....rr.s.RR....", "....r...s...R...", ".......ss.......", "....s.ss........", ".....sss........" },
    // Boss Bait: a ham nobody should leave near a boss
    { "................", ".........tt.....", "........tttt....", "........tttT....", ".......ttT......", "......trT.......", "...rrrrrrR......", "..rroorrrrR.....",
      ".rroorrrrrrR....", ".rorrrrmrrrRR...", ".rrrrrrrrrrRR...", ".rrmrrrrrmrRR...", ".rrrrrrrrrrRR...", "..rrrrmrrrRRR...", "..RrrrrrrRRR....", "....RRRRRRR.....", "................", "................" },
    // Star Cache
    { "................", "................", "...PPPPPPPPPP...", "..PppppppppppP..", ".PpppppppppppPP.", ".YYYYYYyyYYYYYY.", ".PPPPPyeeyPPPPP.", ".PppppyeeypppPP.",
      ".PpppppyypppppP.", ".PpwpppppppmppP.", ".PpppppppppppPP.", ".PpppmpppwpppPP.", ".PppppppppppppP.", ".YYYYYYYYYYYYYY.", "..k..........k..", "................", "................", "................" },
    // Drip Charm: the gold chain and its diamond
    { "................", "..yY........yY..", ".yY..........yY.", ".Yy..........Yy.", ".yY..........yY.", ".Yy..........Yy.", "..yY........yY..", "..Yy........Yy..",
      "...yYy....yYy...", ".....yYyyYy.....", ".......yY.......", ".....iiiiii.....", "....iwbbbbBB....", ".....iwbbBB.....", "......ibBB......", ".......BB.......", "................", "................" },
    // Star Treat: a star-shaped biscuit with star sugar
    { "................", ".......ee.......", ".......ey.......", "......eyyY......", "......eyyY......", ".....eymyyY.....", ".eeeeeyyyyYYYYY.", "..eyyyywyyybyY..",
      "...eyyyyyyyyY...", "....eybyymyY....", "....eyyyyyyY....", "...eyywyyyyyY...", "...eyyyYYyyyY...", "..eyyYY..YYyyY..", "..eYY......YYY..", "................", "................", "................" },
    // a Star Shard: the 3D one's cut (shard3d.c), long point down, a heart of gold, two chips off it
    { ".......w........", ".......v....w...", "......wvu..vu...", "......wvu...U...", "......wvuU......", ".....wvvuuU.....", "...wwvvmuuuU....", ".wwvvvmeymuuuUU.",
      "..uuuUUymUUUUq..", "....uuUmUUUq....", "..v...uuUq......", ".vu...uuUq......", "..U...uuUq......", "......uuUq......", ".......uU.......", ".......uU.......", ".......U........", ".......U........" },
};

static void outline(int x0, int y0, int w, int h) {
    for (int y = y0; y < y0 + h; y++) for (int x = x0; x < x0 + w; x++) {
        if (pix[y][x][3]) continue;
        bool by = (x > x0 && pix[y][x - 1][3] == 255) || (x < x0 + w - 1 && pix[y][x + 1][3] == 255)
               || (y > y0 && pix[y - 1][x][3] == 255) || (y < y0 + h - 1 && pix[y + 1][x][3] == 255);
        if (by) { pix[y][x][0] = 14; pix[y][x][1] = 12; pix[y][x][2] = 26; pix[y][x][3] = 254; }
    }
}
static void put(int x, int y, const unsigned char* c) { memcpy(pix[y][x], c, 3); pix[y][x][3] = 255; }
static void grid(const char* const* rows, int px, int py, int fam) {      // fam: whose liquid (L l d), -1 = none
    for (int y = 0; y < 18; y++) for (int x = 0; x < 16 && rows[y][x]; x++) {
        char c = rows[y][x];
        if (c == '.') continue;
        if (fam >= 0 && (c == 'l' || c == 'L' || c == 'd')) { put(px + 1 + x, py + 1 + y, LIQ[fam][c == 'l' ? 0 : c == 'L' ? 1 : 2]); continue; }
        for (unsigned i = 0; i < sizeof PAL / sizeof *PAL; i++) if (PAL[i].c == c) put(px + 1 + x, py + 1 + y, &PAL[i].r);
    }
}
int potionPic(int family, int mult) {
    if (family >= 3) return 12 + (family - 3) % 4;
    int t = mult < 2 ? 0 : mult > 5 ? 3 : mult - 2;
    return t * 3 + family;
}

// The Drip version: rainbow scales, a gold chain with a diamond, shades
static void drip(unsigned char f[FI_H][FI_W][4], const FishArt* a) {
    static const unsigned char HUE[6][3] = { { 255, 120, 120 }, { 255, 214, 110 }, { 140, 255, 140 }, { 120, 226, 255 }, { 150, 150, 255 }, { 255, 140, 240 } };
    #define DOT(x, y, r, g, b) do { int X_ = (x), Y_ = (y); if (X_ >= 0 && Y_ >= 0 && X_ < FI_W && Y_ < FI_H) { \
        f[Y_][X_][0] = r; f[Y_][X_][1] = g; f[Y_][X_][2] = b; f[Y_][X_][3] = 255; } } while (0)
    for (int y = 0; y < FI_H * 3 / 5; y++) for (int x = 0; x < FI_W; x++) if (f[y][x][3] == 255)
        for (int k = 0; k < 3; k++) f[y][x][k] = (f[y][x][k] * 58 + HUE[((x + y) / 4) % 6][k] * 42) / 100;
    int nx = (int)a->neckX + 1, ny = FA_H - (int)a->neckY, h = a->flat ? 4 : (int)(a->neckUp + 0.5f);
    for (int y = ny - h; y <= ny + h; y++) { DOT(nx, y, y & 1 ? 255 : 214, y & 1 ? 220 : 150, y & 1 ? 90 : 34); DOT(nx + 1, y, y & 1 ? 206 : 250, y & 1 ? 140 : 206, y & 1 ? 30 : 74); }
    for (int j = 0; j < 3; j++) for (int i = -1 + (j == 2); i <= 1 - (j == 2); i++) DOT(nx + i, ny + h + 1 + j, i < 0 || j == 0 ? 236 : 130, i < 0 || j == 0 ? 255 : 220, 255);
    int ex = (int)a->eyeX + 1, ey = FA_H - (int)a->eyeY;
    if (a->flat) for (int s = -1; s <= 1; s += 2) for (int j = -1; j <= 1; j++) for (int i = -2; i <= 1; i++) DOT(ex + i, FA_H / 2 + 1 + s * 3 + j, 16, 14, 26);
    else for (int j = -1; j <= 1; j++) for (int i = -3 - (j < 0 ? 2 : 0); i <= 2; i++) DOT(ex + i, ey + j, 16, 14, 26);
    DOT(ex, a->flat ? FA_H / 2 - 3 : ey - 1, 255, 255, 255); DOT(ex + 1, a->flat ? FA_H / 2 - 3 : ey - 1, 255, 255, 255); DOT(ex - 1, a->flat ? FA_H / 2 - 2 : ey, 150, 170, 220);
    #undef DOT
}
static void paint(void) {
    static unsigned char f[FI_H][FI_W][4];
    memset(pix, 0, sizeof pix);
    for (int i = 0; i < FISHART_COUNT; i++) {
        fishArtIcon(i, f);
        for (int y = 0; y < FI_H; y++) memcpy(pix[FISH_Y(i) + y][FISH_X(i)], f[y], FI_W * 4);
        for (int y = 0; y < FI_H / 2; y++) for (int x = 0; x < FI_W / 2; x++) {      // half size: average the body, keep the outline
            int r = 0, g = 0, b = 0, n = 0, any = 0;
            for (int j = 0; j < 2; j++) for (int k = 0; k < 2; k++) {
                const unsigned char* p = f[y * 2 + j][x * 2 + k];
                if (p[3]) any++;
                if (p[3] == 255) { r += p[0]; g += p[1]; b += p[2]; n++; }
            }
            unsigned char* o = pix[SMALL_Y(i) + y][SMALL_X(i) + x];
            if (n >= 2) { o[0] = r / n; o[1] = g / n; o[2] = b / n; o[3] = 255; }
            else if (any > 1) { o[0] = 14; o[1] = 16; o[2] = 30; o[3] = 254; }
        }
        for (int y = 0; y < FI_H; y++) for (int x = 0; x < FI_W; x++) if (f[y][x][3]) {
            bool in = f[y][x][3] == 255;
            unsigned char* o = pix[DARK_Y(i) + y][FISH_X(i) + x];
            o[0] = in ? 58 : 32; o[1] = in ? 80 : 44; o[2] = in ? 118 : 70; o[3] = 255;
        }
        drip(f, fishArtBuild(i));
        for (int y = 0; y < FI_H; y++) memcpy(pix[DRIP_Y(i) + y][DRIP_X(i)], f[y], FI_W * 4);
    }
    for (int i = 0; i < NUM_POTION_PICS; i++) {
        int x = POT_X(i), y = POT_Y(i);
        if (i >= 12) grid(BREW[i - 12], x, y, -1);
        else {
            grid(BOTTLE[i / 3], x, y, i % 3);
            for (int j = 0; j < 5; j++) for (int k = 0; k < 5; k++)
                if (SIGN[i % 3][j][k] == 'w') put(x + 6 + k, y + 10 + j - (i >= 6), PAL[0].c == 'w' ? &PAL[0].r : LIQ[0][0]);
        }
        outline(x, y, ITEM_W, ITEM_H);
    }
    for (int i = 0; i < IT_COUNT; i++) { grid(ITEM[i], ITEM_X(i), ITEM_Y(i), -1); outline(ITEM_X(i), ITEM_Y(i), ITEM_W, ITEM_H); }
}
const unsigned char* itemArtPixels(void) { paint(); return &pix[0][0][0]; }

#ifndef SCENERY_PREVIEW
#include <3ds.h>
#include <citro2d.h>
static C3D_Tex tex;
static bool    ready;

static inline u32 swz(int x, int y) {
    u32 tile = ((y >> 3) * (ITEMART_W >> 3) + (x >> 3)) << 6;
    return tile + ((x & 1) | ((y & 1) << 1) | ((x & 2) << 1) | ((y & 2) << 2) | ((x & 4) << 2) | ((y & 4) << 3));
}
void itemArtInit(void) {
    if (ready || !C3D_TexInit(&tex, ITEMART_W, ITEMART_H, GPU_RGBA5551)) return;
    C3D_TexSetFilter(&tex, GPU_NEAREST, GPU_NEAREST);
    C3D_TexSetWrap(&tex, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);
    paint();
    u16* dst = (u16*)tex.data;
    for (int y = 0; y < ITEMART_H; y++) for (int x = 0; x < ITEMART_W; x++) {
        const unsigned char* p = pix[y][x];
        dst[swz(x, y)] = (u16)((p[0] >> 3) << 11 | (p[1] >> 3) << 6 | (p[2] >> 3) << 1 | (p[3] ? 1 : 0));
    }
    C3D_TexFlush(&tex);
    ready = true;
}
void itemArtExit(void) {
    if (ready) C3D_TexDelete(&tex);
    ready = false;
}
static void pic(int sx, int sy, int w, int h, float x, float y, float scale, bool flip, u32 color) {
    if (!ready) return;
    Tex3DS_SubTexture s = { (u16)w, (u16)h, sx / (float)ITEMART_W, 1.0f - sy / (float)ITEMART_H, (sx + w) / (float)ITEMART_W, 1.0f - (sy + h) / (float)ITEMART_H };
    if (flip) { float t = s.left; s.left = s.right; s.right = t; }
    C2D_ImageTint t;
    C2D_PlainImageTint(&t, color, 1.0f);                  // C2D_TintMult (set in fontInit): white = as painted
    C2D_DrawImageAt((C2D_Image){ &tex, &s }, x, y, 0, &t, scale, scale);
}
#define PLAIN C2D_Color32(255, 255, 255, 255)
#define DARK  C2D_Color32(30, 44, 72, 255)
#define DIM   C2D_Color32(112, 112, 128, 255)
void drawFishPic(int sp, float x, float y, float scale, bool faceLeft, bool isDrip, bool dark) {
    if (sp >= 0 && sp < FISHART_COUNT) pic(FISH_X(sp), dark ? DARK_Y(sp) : isDrip ? DRIP_Y(sp) : FISH_Y(sp), FISH_W, FISH_H, x, y, scale, faceLeft, PLAIN);
}
void drawFishSmall(int sp, float x, float y, bool faceLeft, bool dark) {
    if (sp >= 0 && sp < FISHART_COUNT) pic(SMALL_X(sp), SMALL_Y(sp), FISH_W / 2, FISH_H / 2, x, y, 1, faceLeft, dark ? DARK : PLAIN);
}
void drawPotionPic(int style, float x, float y, float scale, bool dim) {
    if (style >= 0 && style < NUM_POTION_PICS) pic(POT_X(style), POT_Y(style), ITEM_W, ITEM_H, x, y, scale, false, dim ? DIM : PLAIN);
}
void drawItemPic(int item, float x, float y, float scale, bool dim) {
    if (item >= 0 && item < IT_COUNT) pic(ITEM_X(item), ITEM_Y(item), ITEM_W, ITEM_H, x, y, scale, false, dim ? DIM : PLAIN);
}
#endif
