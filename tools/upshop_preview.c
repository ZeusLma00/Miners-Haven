// PC preview of the Upgrades Shop (to-do 57) drawn by the REAL Shop code from source/main.c
// (tools/upshop_extract.sh pulls it out), with the real baked font and the per-world themes.
//   sh tools/upshop_extract.sh source/main.c /tmp/ups     (needs /tmp/ups to exist)
//   gcc -O2 -Itools/stub3ds -Itools -Isource -I/tmp/ups tools/upshop_preview.c source/font_data.c source/upicon_data.c -lm -o upshop_preview
//   ./upshop_preview bgdir outdir     (bgdir/bgN.rgb = optional 400x240 RGB backdrops of world N's Shop; writes .ppm)
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdarg.h>
#include "3ds.h"
#include "citro2d.h"
#include "font_data.h"
#include "upicon_data.h"
#undef C2D_Color32                       // a function in the real citro2d, so TC(c) can fill r, g, b
static inline u32 C2D_Color32(u8 r, u8 g, u8 b, u8 a) { return r | (g << 8) | (b << 16) | ((u32)a << 24); }

#define NUM_CAVES 5
#define FW 400
#define FH 240
static u8 fb[FW * FH * 3];
static int frameCount = 37;
static float vx, vy, vs = 1;              // C2D_ViewTranslate / C2D_ViewScale stand-in

static void blend(int x, int y, int r, int g, int b, int a) {
    if (x < 0 || y < 0 || x >= FW || y >= FH) return;
    u8* p = &fb[(y * FW + x) * 3];
    p[0] = (p[0] * (255 - a) + r * a) / 255; p[1] = (p[1] * (255 - a) + g * a) / 255; p[2] = (p[2] * (255 - a) + b * a) / 255;
}
bool C2D_DrawRectSolid(float x, float y, float z, float w, float h, u32 c) {
    (void)z;
    x = vx + x * vs; y = vy + y * vs; w *= vs; h *= vs;
    int x0 = (int)floorf(x + 0.5f), y0 = (int)floorf(y + 0.5f), x1 = (int)floorf(x + w + 0.5f), y1 = (int)floorf(y + h + 0.5f);
    for (int yy = y0; yy < y1; yy++) for (int xx = x0; xx < x1; xx++) blend(xx, yy, c & 255, (c >> 8) & 255, (c >> 16) & 255, c >> 24);
    return true;
}
static int fontPick(float scale) {
    float want = scale * 27.0f; int best = 0;
    for (int s = 1; s < FONT_NUM_SIZES; s++) if (fabsf(FONT_PX[s] - want) < fabsf(FONT_PX[best] - want)) best = s;
    return best;
}
static bool isInk(u32 c) { int r = c & 255, g = (c >> 8) & 255, b = (c >> 16) & 255; return r * 299 + g * 587 + b * 114 < 90000; }
static float fontWidthC(const char* s, float scale, u32 color) {
    const FontGlyph (*G)[FONT_NUM_GLYPHS] = isInk(color) ? FONT_GLYPHS_INK : FONT_GLYPHS;
    int sz = fontPick(scale); float w = 0;
    for (; *s; s++) { int c = (unsigned char)*s - FONT_FIRST_CHAR; if (c < 0 || c >= FONT_NUM_GLYPHS) c = '?' - FONT_FIRST_CHAR; w += G[sz][c].adv; }
    return w;
}
static float fontDraw(const char* s, float x, float y, float scale, u32 color) {
    const FontGlyph (*G)[FONT_NUM_GLYPHS] = isInk(color) ? FONT_GLYPHS_INK : FONT_GLYPHS;
    int sz = fontPick(scale); int px = (int)floorf(x + 0.5f), py = (int)floorf(y + 0.5f), start = px;
    int cr = color & 255, cg = (color >> 8) & 255, cb = (color >> 16) & 255;
    for (; *s; s++) {
        int c = (unsigned char)*s - FONT_FIRST_CHAR; if (c < 0 || c >= FONT_NUM_GLYPHS) c = '?' - FONT_FIRST_CHAR;
        const FontGlyph* g = &G[sz][c];
        for (int j = 0; j < g->h; j++) for (int i = 0; i < g->w; i++) {
            const unsigned char* p = &FONT_ATLAS[((g->y + j) * FONT_ATLAS_W + g->x + i) * 2];
            blend(px + g->xoff + i, py + g->yoff + j, p[0] * cr / 255, p[0] * cg / 255, p[0] * cb / 255, p[1]);
        }
        px += g->adv;
    }
    return px - start;
}
enum { AL_LEFT, AL_CENTER, AL_RIGHT };
static float drawTextf(int align, float x, float y, float scale, u32 color, const char* fmt, ...) {
    char buf[96]; va_list ap; va_start(ap, fmt); vsnprintf(buf, sizeof buf, fmt, ap); va_end(ap);
    float w = fontWidthC(buf, scale, color);
    if (align == AL_CENTER) x -= w / 2; else if (align == AL_RIGHT) x -= w;
    fontDraw(buf, x, y, scale, color);
    return w;
}
static void rect(float x, float y, float w, float h, u8 r, u8 g, u8 b, u8 a) { C2D_DrawRectSolid(x, y, 0, w, h, C2D_Color32(r, g, b, a)); }
static u32 white(void) { return C2D_Color32(255, 255, 255, 255); }
static u32 grey(void)  { return C2D_Color32(205, 205, 222, 255); }
static u32 green(void) { return C2D_Color32(130, 238, 130, 255); }
static u32 red(void)   { return C2D_Color32(255, 125, 120, 255); }
static const char* moneyStr(long long v) {
    static char bufs[8][24]; static int k; char* b = bufs[k++ & 7];
    static const char* const suf[] = { "M", "B", "T", "Qa", "Qi" };
    if (v < 1000000) {
        char tmp[24]; snprintf(tmp, sizeof tmp, "%lld", v); int len = (int)strlen(tmp), o = 0;
        for (int i = 0; i < len; i++) { if (i > 0 && (len - i) % 3 == 0) b[o++] = ','; b[o++] = tmp[i]; }
        b[o] = 0; return b;
    }
    double d = v / 1e6; int i = 0; while (d >= 1000 && i < 4) { d /= 1000; i++; }
    snprintf(b, 24, d < 10 ? "%.2f%s" : d < 100 ? "%.1f%s" : "%.0f%s", d, suf[i]); return b;
}



static void C2D_ViewTranslate(float x, float y) { vx += x * vs; vy += y * vs; }
static void C2D_ViewScale(float x, float y) { (void)y; vs *= x; }
static void C2D_ViewReset(void) { vx = vy = 0; vs = 1; }
static void fmtTenths(char* out, size_t n, int tenths) { snprintf(out, n, "%d.%d", tenths / 10, tenths % 10); }

// ---- game state the Shop reads ----
#define NUM_CAVES 5
static int rebirths, curCave, menuSel, shopTab, uiShopThemeSeed;
static long long money;
#include "shop_defs.inc"
#include "shop_ups.inc"
static int  upgradeLevel[NUM_UPGRADES];
static bool upEver[NUM_UPGRADES];
static int scaleDmg(int base) { return base * 10 / DMG_SCALE * 5; }   // made-up pickaxe + rebirth bonus
#include "shop_cost.inc"
#include "shop_tabs.inc"

static const char* shops3dName(int w) {
    static const char* const N[5] = { "THE SHOP", "THE EMBER FORGE", "FROSTBITE OUTFITTERS", "SPORE & SPROUT", "STARFALL EMPORIUM" };
    return N[w];
}
enum { NPC_BARNABY };
static const char* places3dNpcName(int npc) { static const char* const K[5] = { "Barnaby", "Cinda", "Sigrid", "Granny Morel", "Astra" }; (void)npc; return K[curCave]; }
static const char* const KFACE[5][8] = {
    { "HHHHHHHH", "HH....HH", "H......H", ".WE..EW.", "...NN...", ".MMMMMM.", "MM.MM.MM", "........" },   // Barnaby
    { "BBBBBBBB", "GLLGGLLG", "HS....HH", ".WE..EW.", "...NN.o.", "........", "..mmmm..", "........" },   // Cinda
    { "FFFFFFFF", "FHHHHHHF", "FH....HF", "F.WE.EWF", "FRR..RRF", "F..mm..F", "FFFFFFFF", "Y......Y" },   // Sigrid
    { "CCCCCCCC", "CCCCCCCC", "HwwHHwwH", "gEgggEgg", "...NN...", ".R.mm.R.", "...mm...", "HH....HH" },   // Granny Morel
    { "..SSSS..", "HHHHHHHH", "HHHGGHHH", "H.WE.EWH", "H......H", "H.R..R.H", "H..mm..H", "H......H" },   // Astra
};
static bool kcol(int w, char c, u8 rgb[3]) {
    static const struct { int w; char c; u8 r, g, b; } T[] = {
        { 0, 'H', 196, 196, 204 }, { 0, 'W', 250, 250, 245 }, { 0, 'E', 38, 30, 34 }, { 0, 'N', 214, 160, 124 }, { 0, 'M', 214, 214, 220 },
        { 1, 'B', 184, 42, 32 }, { 1, 'G', 204, 156, 76 }, { 1, 'L', 255, 160, 60 }, { 1, 'H', 46, 34, 36 }, { 1, 'S', 255, 120, 40 },
        { 1, 'W', 250, 246, 240 }, { 1, 'E', 38, 26, 22 }, { 1, 'N', 172, 118, 86 }, { 1, 'o', 88, 76, 76 }, { 1, 'm', 130, 56, 46 },
        { 2, 'F', 244, 244, 246 }, { 2, 'H', 248, 232, 176 }, { 2, 'W', 255, 255, 255 }, { 2, 'E', 40, 86, 150 }, { 2, 'R', 244, 140, 146 },
        { 2, 'm', 196, 88, 96 }, { 2, 'Y', 222, 198, 136 },
        { 3, 'C', 186, 104, 52 }, { 3, 'H', 238, 238, 242 }, { 3, 'w', 244, 244, 244 }, { 3, 'g', 214, 178, 80 }, { 3, 'E', 40, 30, 30 },
        { 3, 'N', 198, 158, 128 }, { 3, 'R', 224, 140, 128 }, { 3, 'm', 150, 80, 70 },
        { 4, 'S', 226, 228, 242 }, { 4, 'H', 226, 228, 242 }, { 4, 'G', 120, 224, 255 }, { 4, 'W', 255, 255, 255 }, { 4, 'E', 112, 70, 184 },
        { 4, 'R', 238, 162, 176 }, { 4, 'm', 178, 90, 112 },
    };
    static const u8 SK[5][3] = { { 238, 190, 150 }, { 200, 146, 108 }, { 248, 226, 212 }, { 226, 190, 160 }, { 242, 220, 208 } };
    if (c == '.') { memcpy(rgb, SK[w], 3); return true; }
    for (unsigned i = 0; i < sizeof T / sizeof *T; i++) if (T[i].w == w && T[i].c == c) { rgb[0] = T[i].r; rgb[1] = T[i].g; rgb[2] = T[i].b; return true; }
    return false;
}

static const char* const* places3dFace(int npc) { (void)npc; return KFACE[curCave]; }
static bool places3dFaceColor(int npc, char c, unsigned char rgb[3]) { (void)npc; return kcol(curCave, c, rgb); }
static void drawPickTab(void) { drawTextf(AL_CENTER, 200, 120, 0.5f, white(), "(tools tab)"); }
// the upgrade pictures: upicon.c's calls, straight from the baked sheet (upicon_data.c)
static float uiFade_(float a) { return a < 0 ? 0 : a > 1 ? 1 : a; }
static void upPic(int piece, float x, float y, float a) {
    static unsigned char ix[UPICON_TEX * UPICON_TEX + 130];
    static bool ready;
    if (!ready) {
        int o = 0;
        for (const unsigned char *q = UPICON_SHEET.pix, *end = q + UPICON_SHEET.len; q < end; ) {
            int n = *q++;
            if (n >= 128) { memset(ix + o, *q++, n - 125); o += n - 125; }
            else { memcpy(ix + o, q, n + 1); q += n + 1; o += n + 1; }
        }
        ready = true;
    }
    const UiRect* r = &UPICON_PIECE[piece];
    for (int j = 0; j < r->h; j++) for (int i = 0; i < r->w; i++) {
        const unsigned char* c = UPICON_SHEET.pal + 4 * ix[(r->y + j) * UPICON_TEX + r->x + i];
        blend((int)floorf(x + 0.5f) + i, (int)floorf(y + 0.5f) + j, c[0], c[1], c[2], (int)(c[3] * uiFade_(a)));
    }
}
static void uiGlow(float cx, float cy, float r, u32 col, float a) {
    for (int y = (int)(cy - r); y < cy + r; y++) for (int x = (int)(cx - r); x < cx + r; x++) {
        float d = 1 - hypotf(x + 0.5f - cx, y + 0.5f - cy) / r;
        if (d > 0) blend(x, y, col & 255, col >> 8 & 255, col >> 16 & 255, (int)(255 * d * d * uiFade_(a)));
    }
}
static void upIcon(int pic, float x, float y) { upPic(NUM_UPI + pic, x, y, 1); }
static void upIconTab(int pic, float x, float y, float a) { upPic(pic, x, y, a); }
static void upIconCard(int pic, float x, float y, float flash) {
    const unsigned char* c = UPICON_GLOW[pic];
    uiGlow(x + 18, y + 18, 19, C2D_Color32(c[0], c[1], c[2], 255), 0.42f + 0.4f * flash);
    upPic(pic, x, y, 1);
}
#include "shop_look.inc"
#include "shop_body.inc"

static void loadBg(const char* dir, int w) {
    char p[512]; snprintf(p, sizeof p, "%s/bg%d.rgb", dir, w);
    FILE* f = fopen(p, "rb"); if (!f) { memset(fb, 30, sizeof fb); return; }
    if (fread(fb, 1, sizeof fb, f) != sizeof fb) memset(fb, 30, sizeof fb);
    fclose(f);
}
static void savePpm(const char* path) {
    FILE* f = fopen(path, "wb"); fprintf(f, "P6\n%d %d\n255\n", FW, FH); fwrite(fb, 1, sizeof fb, f); fclose(f);
}


// A made-up save per world: some levels bought, money to match the world's prices
static void fakeSave(int w) {
    memset(upgradeLevel, 0, sizeof upgradeLevel); memset(upEver, 0, sizeof upEver);
    curCave = w; rebirths = w;
    static const int LV[NUM_UPGRADES] = { [UP_PACK] = 12, [UP_DAMAGE] = 24, [UP_SPEED] = 7, [UP_CRIT] = 6, [UP_VALUE] = 3, [UP_CART] = 1,
        [UP_LUCK] = 4, [UP_CRITPOW] = 2, [UP_PETDMG] = 3, [UP_CHEST] = 1, [UP_WALK] = 5, [UP_STEADY] = 2, [UP_HAGGLE] = 2, [UP_BREW] = 1,
        [UP_RHYTHM] = 3, [UP_POLISH] = 2, [UP_TEMPER] = 4, [UP_MOLTEN] = 1, [UP_BELLOWS] = 2, [UP_FURPACK] = 3, [UP_WARMERS] = 2,
        [UP_SPOREFEED] = 5, [UP_TRUFFLE] = 2, [UP_STEW] = 1, [UP_STARCHART] = 6, [UP_METEOR] = 3 };
    for (int i = 0; i < NUM_UPGRADES; i++) { upgradeLevel[i] = LV[i] < upgradeMax(i) ? LV[i] : upgradeMax(i); upEver[i] = upgradeLevel[i] > 0; }
    money = upgradeCost(UP_DAMAGE) * 30;
}

int main(int argc, char** argv) {
    const char* bg = argc > 1 ? argv[1] : ".";
    const char* out = argc > 2 ? argv[2] : ".";
    static const struct { int world, tab, sel, maxRow; long long moneyDiv; } SC[] = {
        { 0, ST_MINING, 4, 0, 1 }, { 1, ST_SPECIAL, 2, 0, 1 }, { 2, ST_LOOT, 2, 0, 40 }, { 3, ST_EXTRAS, 2, 0, 1 },
        { 4, ST_LOOT, 0, 1, 1 }, { 0, ST_LOOT, 5, 0, 1 }, { 0, ST_SPECIAL, 2, 0, 1 }, { 2, ST_SPECIAL, 2, 0, 1 },
        { 3, ST_SPECIAL, 2, 0, 1 }, { 4, ST_SPECIAL, 2, 0, 1 }, { 4, ST_TOOLS, 0, 0, 1 },
    };
    for (size_t i = 0; i < sizeof SC / sizeof *SC; i++) {
        fakeSave(SC[i].world);
        money /= SC[i].moneyDiv;
        shopTab = SC[i].tab; menuSel = SC[i].sel;
        if (SC[i].maxRow) { int ids[NUM_UPGRADES]; upgradesInTab(shopTab, ids); upgradeLevel[ids[SC[i].maxRow - 1]] = upgradeMax(ids[SC[i].maxRow - 1]); }
        if (i == 3) shopBuyFlash = 20;
        loadBg(bg, SC[i].world);
        frameCount = 37 + (int)i * 11;
        uiShopTheme = SC[i].world;
        drawShopBody();
        char p[512]; snprintf(p, sizeof p, "%s/real_%02d.ppm", out, (int)i);
        savePpm(p);
    }
    return 0;
}
