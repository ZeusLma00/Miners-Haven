// PC mock-up of the redesigned Upgrades Shop (to-do 57): tabs, a compact list and a detail card,
// drawn with the real baked font (font_data.c) and the real per-world Shop themes from main.c.
// Made-up save numbers; nothing here runs in the game.
//   sed -n '/^\/\/ ---- Shop look/,/^static void drawShopTabs/p' source/main.c | sed '$d' > /tmp/shoplook.inc
//   gcc -O2 -Itools/stub3ds -Itools -Isource -I/tmp tools/upshop_preview.c source/font_data.c -lm -o upshop_preview
//   ./upshop_preview bgdir outdir     (bgdir/bgN.rgb = 400x240 RGB backdrops; writes 400x240 .ppm files)
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <stdarg.h>
#include "3ds.h"
#include "citro2d.h"
#include "font_data.h"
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

// ---- the game's upgrade ids (new ones appended) ----
enum { UP_PACK, UP_DAMAGE, UP_SPEED, UP_HOLDDMG, UP_CRIT, UP_VALUE, UP_CART,
       UP_LUCK, UP_CRITPOW, UP_PETDMG, UP_CHEST, UP_WALK,
       UP_RHYTHM, UP_POLISH, UP_TEMPER, UP_MOLTEN, UP_FURPACK, UP_WARMERS,
       UP_SPOREFEED, UP_TRUFFLE, UP_STARCHART, UP_METEOR,
       // NEW (to-do 57)
       UP_STEADY, UP_SLAYER, UP_HAGGLE, UP_BOUNTY, UP_BREW, UP_TACKLE,
       UP_TREASMAP, UP_BELLOWS, UP_SKATES, UP_STEW, UP_NEBULA,
       NUM_UPGRADES };

#include "shoplook.inc"            // SHOP_THEMES, shopPanel, shopPanelDeco, shopRowEx, upgradeIcon (straight from main.c)

static const char* const SHOP_NAMES[5] = { "THE SHOP", "THE EMBER FORGE", "FROSTBITE OUTFITTERS", "SPORE & SPROUT", "STARFALL EMPORIUM" };
static const char* const KEEPERS[5] = { "Barnaby", "Cinda", "Sigrid", "Granny Morel", "Astra" };

// ---- icons for the new upgrades (12 x 12, same style as upgradeIcon) ----
static void newIcon(int id, float x, float y) {
    switch (id) {
    case UP_STEADY:     // a steady hand over a level combo bar
        rect(x + 1, y + 9, 10, 3, 40, 40, 50, 255); rect(x + 2, y + 10, 6, 1, 255, 190, 60, 255);
        rect(x + 3, y + 3, 6, 5, 230, 180, 140, 255); rect(x + 3, y + 1, 1, 3, 230, 180, 140, 255);
        rect(x + 5, y, 1, 3, 230, 180, 140, 255); rect(x + 7, y + 1, 1, 3, 230, 180, 140, 255);
        rect(x + 9, y + 4, 2, 2, 230, 180, 140, 255); rect(x + 3, y + 7, 6, 1, 190, 140, 110, 255);
        break;
    case UP_SLAYER:     // a cracked boss rock with a sword through it
        rect(x + 1, y + 4, 9, 8, 120, 110, 120, 255); rect(x + 2, y + 3, 7, 1, 150, 140, 150, 255);
        rect(x + 4, y + 6, 1, 4, 50, 40, 50, 255); rect(x + 5, y + 8, 2, 1, 50, 40, 50, 255);
        rect(x + 8, y, 2, 7, 220, 226, 240, 255); rect(x + 7, y + 6, 4, 1, 230, 190, 80, 255); rect(x + 8, y + 7, 2, 2, 140, 90, 50, 255);
        break;
    case UP_HAGGLE:     // a price tag with a coin
        rect(x + 1, y + 2, 8, 7, 240, 220, 170, 255); rect(x + 9, y + 3, 1, 5, 240, 220, 170, 255); rect(x + 10, y + 4, 1, 3, 240, 220, 170, 255);
        rect(x + 2, y + 3, 1, 1, 90, 70, 50, 255); rect(x + 4, y + 5, 4, 1, 200, 60, 60, 255);
        rect(x + 6, y + 7, 5, 5, 240, 196, 60, 255); rect(x + 8, y + 8, 1, 3, 190, 140, 30, 255);
        break;
    case UP_BOUNTY:     // a pinned quest note with a coin
        rect(x + 1, y + 1, 9, 10, 236, 222, 186, 255); rect(x + 5, y, 2, 2, 210, 60, 60, 255);
        rect(x + 3, y + 4, 5, 1, 120, 100, 80, 255); rect(x + 3, y + 6, 4, 1, 120, 100, 80, 255);
        rect(x + 7, y + 7, 5, 5, 240, 196, 60, 255); rect(x + 9, y + 8, 1, 3, 190, 140, 30, 255);
        break;
    case UP_BREW:       // a potion with a little clock
        rect(x + 2, y + 5, 7, 7, 160, 90, 230, 255); rect(x + 4, y + 2, 3, 3, 200, 220, 240, 255); rect(x + 4, y + 1, 3, 1, 150, 100, 60, 255);
        rect(x + 3, y + 6, 2, 2, 220, 180, 255, 255);
        rect(x + 8, y, 4, 4, 255, 255, 255, 255); rect(x + 9, y + 1, 1, 2, 40, 40, 60, 255); rect(x + 10, y + 2, 1, 1, 40, 40, 60, 255);
        break;
    case UP_TACKLE:     // a hook and a bobber
        rect(x + 6, y, 1, 7, 200, 200, 210, 255); rect(x + 3, y + 7, 4, 1, 200, 200, 210, 255); rect(x + 3, y + 5, 1, 2, 200, 200, 210, 255);
        rect(x + 7, y + 7, 4, 4, 230, 60, 60, 255); rect(x + 7, y + 9, 4, 2, 245, 245, 245, 255); rect(x + 8, y + 6, 2, 1, 60, 60, 60, 255);
        break;
    case UP_TREASMAP:   // a treasure map with an X
        rect(x, y + 2, 12, 9, 226, 200, 140, 255); rect(x, y + 2, 1, 9, 190, 160, 100, 255); rect(x + 11, y + 2, 1, 9, 190, 160, 100, 255);
        rect(x + 2, y + 8, 1, 1, 150, 110, 70, 255); rect(x + 3, y + 7, 2, 1, 150, 110, 70, 255); rect(x + 5, y + 6, 1, 1, 150, 110, 70, 255);
        rect(x + 7, y + 3, 1, 1, 210, 50, 50, 255); rect(x + 9, y + 3, 1, 1, 210, 50, 50, 255); rect(x + 8, y + 4, 1, 1, 210, 50, 50, 255);
        rect(x + 7, y + 5, 1, 1, 210, 50, 50, 255); rect(x + 9, y + 5, 1, 1, 210, 50, 50, 255);
        break;
    case UP_BELLOWS:    // forge bellows puffing fire
        rect(x, y + 4, 7, 6, 140, 90, 50, 255); rect(x + 1, y + 5, 5, 4, 110, 70, 40, 255); rect(x + 7, y + 6, 2, 2, 120, 120, 130, 255);
        rect(x + 9, y + 5, 2, 4, 255, 140, 40, 255); rect(x + 10, y + 3, 2, 2, 255, 200, 90, 255); rect(x + 11, y + 6, 1, 1, 255, 230, 140, 255);
        rect(x + 1, y + 10, 1, 2, 90, 60, 30, 255); rect(x + 5, y + 10, 1, 2, 90, 60, 30, 255);
        break;
    case UP_SKATES:     // an ice skate
        rect(x + 2, y + 1, 5, 6, 230, 236, 245, 255); rect(x + 2, y + 6, 9, 3, 230, 236, 245, 255);
        rect(x + 3, y + 2, 3, 1, 90, 130, 190, 255); rect(x + 3, y + 4, 3, 1, 90, 130, 190, 255);
        rect(x + 1, y + 10, 11, 1, 180, 220, 255, 255); rect(x + 3, y + 9, 1, 1, 150, 160, 170, 255); rect(x + 9, y + 9, 1, 1, 150, 160, 170, 255);
        break;
    case UP_STEW:       // a bowl of mushroom stew
        rect(x + 1, y + 6, 10, 3, 150, 100, 70, 255); rect(x + 2, y + 9, 8, 2, 120, 80, 56, 255);
        rect(x + 2, y + 5, 8, 1, 200, 140, 90, 255);
        rect(x + 3, y + 2, 4, 2, 210, 70, 70, 255); rect(x + 4, y + 4, 2, 1, 236, 226, 200, 255); rect(x + 4, y + 2, 1, 1, 255, 255, 255, 255);
        rect(x + 8, y + 1, 1, 2, 220, 220, 230, 160); rect(x + 9, y, 1, 2, 220, 220, 230, 120);
        break;
    case UP_NEBULA:     // a starry pouch
        rect(x + 2, y + 4, 8, 8, 90, 60, 160, 255); rect(x + 3, y + 2, 6, 2, 120, 90, 190, 255); rect(x + 4, y + 1, 4, 1, 240, 206, 110, 255);
        rect(x + 4, y + 6, 1, 1, 255, 255, 255, 255); rect(x + 7, y + 8, 1, 1, 255, 240, 180, 255); rect(x + 5, y + 10, 1, 1, 200, 220, 255, 255);
        break;
    }
}
static void icon(int id, float x, float y) { if (id >= UP_STEADY) newIcon(id, x, y); else upgradeIcon(id, x, y); }
static void iconAt(int id, float x, float y, float s) { vx = x; vy = y; vs = s; icon(id, 0, 0); vx = vy = 0; vs = 1; }

// ---- mock rows ----
enum { ST_MINING, ST_LOOT, ST_EXTRAS, ST_SPECIAL, ST_TOOLS, NUM_STABS };
typedef struct {
    int id, tab, lv, max; long long cost; bool isNew;
    const char *name, *stat, *now, *next, *blurb;
} Row;
static const Row GLOBAL_ROWS[] = {
    { UP_DAMAGE,  ST_MINING, 24, 80, 1250, 0, "Click Damage", "Tap & hold damage", "12.5", "13.0", "Every tap and held tap hits harder." },
    { UP_SPEED,   ST_MINING,  7, 20,  980, 0, "Fast Clicks", "Held taps / second", "8.6", "9.8", "Hold the stylus to keep on tapping." },
    { UP_CRIT,    ST_MINING,  6, 25, 1720, 0, "Crit Chance", "Crit chance", "3.0%", "3.5%", "More of your taps land a critical hit." },
    { UP_CRITPOW, ST_MINING,  2, 15, 2400, 0, "Crit Power", "Crit damage", "x6", "x8", "Critical hits hit even harder." },
    { UP_STEADY,  ST_MINING,  2, 10, 1100, 1, "Steady Hands", "Combo drain", "-16%", "-24%", "Your combo meter drains slower." },
    { UP_SLAYER,  ST_MINING,  0, 15, 1200, 1, "Giant Slayer", "Boss damage", "+0%", "+5%", "Hit boss rocks harder and beat the 60 s clock." },
    { UP_PACK,    ST_LOOT,   12, 40,  780, 0, "Backpack", "Backpack space", "64", "72", "Carry more ore before you have to sell." },
    { UP_VALUE,   ST_LOOT,    3, 15, 5800, 0, "Ore Value", "Ore sell value", "130%", "140%", "Every ore you sell is worth more." },
    { UP_LUCK,    ST_LOOT,    4, 20,  640, 0, "Lucky Find", "Lucky drop chance", "2.0%", "2.5%", "Blocks sometimes drop a pricier ore." },
    { UP_CHEST,   ST_LOOT,    1, 15, 2250, 0, "Treasure Hunter", "Chest chance", "12%", "14%", "Treasure chests show up on more floors." },
    { UP_CART,    ST_LOOT,    1,  5, 7500, 0, "Mine Cart", "Cart level", "1", "2", "The cart sells a full backpack for you." },
    { UP_HAGGLE,  ST_LOOT,    2, 10, 1920, 1, "Haggler", "Merchant prices", "-6%", "-9%", "The traveling merchant gives you a better deal." },
    { UP_BOUNTY,  ST_LOOT,    0, 10,  600, 1, "Bounty Hunter", "Quest cash", "+0%", "+10%", "Quest Board cash rewards pay out more." },
    { UP_WALK,    ST_EXTRAS,  5, 15, 1500, 0, "Walk Speed", "Walk speed", "3.5", "3.6", "Walk and sprint faster everywhere." },
    { UP_PETDMG,  ST_EXTRAS,  3, 20, 4900, 0, "Pet Training", "Pet damage", "+15%", "+20%", "Your pets hit blocks harder." },
    { UP_BREW,    ST_EXTRAS,  1, 10,  600, 1, "Long Brew", "Potion time", "16:30", "18:00", "Every potion you drink lasts longer." },
    { UP_TACKLE,  ST_EXTRAS,  0, 10,  300, 1, "Bait & Tackle", "Bite wait", "-0%", "-5%", "Fish bite sooner at the river dock." },
};
static const Row WORLD_ROWS[5][3] = {
    { { UP_RHYTHM, ST_SPECIAL, 3, 10, 520, 0, "Rhythm Gloves", "Combo fill speed", "+24%", "+32%", "Your combo meter fills faster. Haven only." },
      { UP_POLISH, ST_SPECIAL, 2, 15, 770, 0, "Polishing Kit", "Ore sells for", "+6%", "+9%", "Polished ore sells for more. Haven only." },
      { UP_TREASMAP, ST_SPECIAL, 0, 10, 500, 1, "Treasure Map", "Chest cash", "+0%", "+15%", "Haven's chests hold more cash. Haven only." } },
    { { UP_TEMPER, ST_SPECIAL, 4, 15, 1740, 0, "Tempered Edge", "Tap damage", "+20%", "+25%", "Cinda's steel hits harder. Crimson only." },
      { UP_MOLTEN, ST_SPECIAL, 1, 10, 900, 0, "Molten Crits", "Crit power", "+x2", "+x4", "Crits hit harder in the heat. Crimson only." },
      { UP_BELLOWS, ST_SPECIAL, 2, 10, 1575, 1, "Forge Bellows", "Held tap damage", "+12%", "+18%", "Held taps hit harder. Crimson only." } },
    { { UP_FURPACK, ST_SPECIAL, 3, 10, 1030, 0, "Fur-Lined Pack", "Extra backpack", "+30", "+40", "Fur lining makes room for more. Frost only." },
      { UP_WARMERS, ST_SPECIAL, 2, 10, 1800, 0, "Hand Warmers", "Held taps", "+10%", "+15%", "Warm hands tap faster. Frost only." },
      { UP_SKATES, ST_SPECIAL, 0, 10, 400, 1, "Ice Skates", "Walk speed", "+0.0", "+0.2", "Glide over the ice faster. Frost only." } },
    { { UP_SPOREFEED, ST_SPECIAL, 5, 15, 11400, 0, "Spore Feed", "Pet damage", "+30%", "+36%", "Well-fed pets hit harder. Fungal only." },
      { UP_TRUFFLE, ST_SPECIAL, 2, 10, 2030, 0, "Truffle Nose", "Lucky drops", "+2%", "+3%", "Sniff out pricier ore. Fungal only." },
      { UP_STEW, ST_SPECIAL, 1, 10, 900, 1, "Mushroom Stew", "Potion timers", "-5%", "-10%", "Potions tick down slower. Fungal only." } },
    { { UP_STARCHART, ST_SPECIAL, 6, 15, 13700, 0, "Star Chart", "Crit chance", "+2.4%", "+2.8%", "Read the stars for more crits. Celestial only." },
      { UP_METEOR, ST_SPECIAL, 3, 10, 8600, 0, "Meteor Hammer", "Boss damage", "+24%", "+32%", "Bosses take more damage. Celestial only." },
      { UP_NEBULA, ST_SPECIAL, 0, 10, 1500, 1, "Nebula Pouch", "Extra backpack", "+0", "+12", "A pouch bigger inside than out. Celestial only." } },
};
static const double WORLD_PRICE[5] = { 1, 220, 9.0e4, 4.1e7, 2.2e10 };
static const long long WORLD_MONEY[5] = { 48210, 9540000, 412000000LL, 1630000000000LL, 412000000000000LL };

// what this mock screen shows
typedef struct { int world, tab, sel; int maxRow; bool justBought; } Scene;   // maxRow: 1-based row shown maxed (0 none)
static Row rows[16]; static int nRows;
static int world;
static long long money;
static bool rebornOnce;

static void collect(int tab, Row* out, int* n) {
    *n = 0;
    if (tab == ST_SPECIAL) { for (int i = 0; i < 3; i++) out[(*n)++] = WORLD_ROWS[world][i]; }
    else for (size_t i = 0; i < sizeof GLOBAL_ROWS / sizeof *GLOBAL_ROWS; i++) if (GLOBAL_ROWS[i].tab == tab) out[(*n)++] = GLOBAL_ROWS[i];
    for (int i = 0; i < *n; i++) {
        if (tab != ST_SPECIAL) out[i].cost = (long long)(out[i].cost * WORLD_PRICE[world]);
        else out[i].cost = (long long)(out[i].cost * WORLD_PRICE[world] * (world ? 1.4 : 1));
        if (world > 0 && tab != ST_SPECIAL) out[i].max += out[i].id == UP_VALUE || out[i].id == UP_WALK ? 3 * world : out[i].id == UP_DAMAGE ? 20 * world : 0;
    }
}
static int affordable(int tab) {
    if (tab == ST_TOOLS) return 0;
    Row r[16]; int n; collect(tab, r, &n);
    int k = 0; for (int i = 0; i < n; i++) if (r[i].lv < r[i].max && money >= r[i].cost) k++;
    return k;
}

#define TH_ (&SHOP_THEMES[world])
static void tabIcon(int tab, float x, float y) {
    const ShopTheme* t = TH_;
    switch (tab) {
    case ST_MINING: icon(UP_DAMAGE, x, y); break;
    case ST_LOOT:   icon(UP_VALUE, x, y); break;
    case ST_EXTRAS: icon(UP_WALK, x, y); break;
    case ST_SPECIAL: {                                 // this world's star
        float g = 0.75f + 0.25f * sinf(frameCount * 0.08f);
        int r = (int)(t->special[0] * g), gg = (int)(t->special[1] * g), b = (int)(t->special[2] * g);
        rect(x + 5, y, 2, 12, r, gg, b, 255); rect(x, y + 5, 12, 2, r, gg, b, 255);
        rect(x + 3, y + 3, 6, 6, r, gg, b, 255); rect(x + 5, y + 5, 2, 2, 255, 255, 255, 255);
        break; }
    case ST_TOOLS:                                     // a tool rack silhouette: two little picks on a plank
        rect(x, y + 10, 12, 2, 120, 84, 52, 255);
        rect(x + 1, y + 1, 4, 2, 190, 196, 210, 255); rect(x + 2, y + 3, 2, 7, 150, 100, 56, 255);
        rect(x + 7, y + 1, 4, 2, 110, 200, 235, 255); rect(x + 8, y + 3, 2, 7, 150, 100, 56, 255);
        break;
    }
}
static void drawTabsStrip(int sel) {
    const ShopTheme* t = TH_;
    static const char* const NAMES[NUM_STABS] = { "MINING", "LOOT", "EXTRAS", "SPECIAL", "TOOLS" };
    for (int i = 0; i < NUM_STABS; i++) {
        float x = 22 + i * 72, w = 68;
        const char* nm = NAMES[i];
        bool s = i == sel;
        if (s) {
            rect(x, 40, w, 21, TC(t->trim), 255);
            rect(x + 1, 41, w - 2, 21, TC(t->rowSel), 255);
            rect(x + 1, 41, w - 2, 1, TC(t->rowHiSel), 255);
        } else {
            rect(x + 1, 43, w - 2, 16, TC(t->tabOff), 255);
            rect(x + 1, 58, w - 2, 1, TC(t->rowShadow), 255);
        }
        int k = affordable(i);                                     // how many you can buy right now in that tab
        float tw = fontWidthC(nm, 0.38f, white());
        float ix = x + (w - tw - 15) / 2, ty = s ? 44 : 45;
        tabIcon(i, ix, ty + 1);
        drawTextf(AL_LEFT, ix + 15, ty, 0.38f, s ? C2D_Color32(TC(t->title), 255) : C2D_Color32(TC(t->tabOffText), 255), "%s", nm);
        if (k > 0 && !s) {                                         // a little green bubble on the tab's corner
            float bx = x + w - 8, by = 36;
            rect(bx, by, 10, 10, 30, 80, 30, 255);
            rect(bx + 1, by + 1, 8, 8, 110, 210, 110, 255);
            rect(bx + 1, by + 1, 8, 1, 180, 250, 180, 255);
            drawTextf(AL_CENTER, bx + 5, by, 0.3f, C2D_Color32(16, 40, 16, 255), "%d", k);
        }
    }
    // the content card the selected tab opens onto
    rect(20, 61, 360, 1, TC(t->trim), 255);
    rect(22 + sel * 72 + 1, 61, 66, 1, TC(t->rowSel), 255);
}

static void listRow(float x, float y, float w, float h, bool sel, bool special) {
    const ShopTheme* t = TH_;
    if (sel) { rect(x - 2, y - 2, w + 4, h + 4, TC(t->outline), 255); rect(x - 1, y - 1, w + 2, h + 2, TC(t->outlineIn), 255); }
    rect(x, y, w, h, TC(sel ? t->rowSel : t->row), 255);
    rect(x, y, w, 1, TC(sel ? t->rowHiSel : t->rowHi), 255);
    rect(x, y + h - 1, w, 1, TC(t->rowShadow), 255);
    if (special) {
        float g = 0.7f + 0.3f * sinf(frameCount * 0.08f + y);
        rect(x, y, 2, h, (int)(t->special[0] * g), (int)(t->special[1] * g), (int)(t->special[2] * g), 255);
        rect(x, y, w, h, TC(t->special), 18);
    }
    if (sel) {
        float b = (frameCount / 15) % 2 ? 1.0f : 0.0f;
        rect(x - 6 - b, y + h / 2 - 4, 2, 8, TC(t->pointer), 255);
        rect(x - 4 - b, y + h / 2 - 3, 2, 6, TC(t->pointer), 255);
    }
}

// split text into lines that fit maxW (by words)
static int wrap(const char* s, float scale, float maxW, char out[][64], int maxLines) {
    int n = 0; char line[64] = ""; char buf[128]; snprintf(buf, sizeof buf, "%s", s);
    for (char* w = strtok(buf, " "); w; w = strtok(NULL, " ")) {
        char tryl[64]; snprintf(tryl, sizeof tryl, "%s%s%s", line, line[0] ? " " : "", w);
        if (fontWidthC(tryl, scale, white()) > maxW && line[0]) { if (n < maxLines) snprintf(out[n++], 64, "%s", line); snprintf(line, sizeof line, "%s", w); }
        else snprintf(line, sizeof line, "%s", tryl);
    }
    if (line[0] && n < maxLines) snprintf(out[n++], 64, "%s", line);
    return n;
}

static void drawDetail(const Row* r, bool justBought) {
    const ShopTheme* t = TH_;
    bool special = r->tab == ST_SPECIAL, maxed = r->lv >= r->max, can = money >= r->cost;
    float X = 230, Y = 66, W = 148, H = 144;
    rect(X - 1, Y - 1, W + 2, H + 2, TC(t->outline), 255);
    rect(X, Y, W, H, TC(t->header), 255);
    rect(X, Y, W, 1, TC(t->rowHi), 255);
    // icon slot (the icon at 2x)
    rect(X + 5, Y + 5, 32, 32, TC(t->outlineIn), 255);
    rect(X + 6, Y + 6, 30, 30, TC(t->rowShadow), 255);
    rect(X + 6, Y + 6, 30, 1, TC(t->row), 255);
    iconAt(r->id, X + 9, Y + 9, 2);
    // name + level
    u32 nameCol = special ? C2D_Color32(TC(t->special), 255) : C2D_Color32(TC(t->title), 255);
    float nameScale = fontWidthC(r->name, 0.46f, nameCol) > W - 46 ? 0.40f : 0.46f;
    drawTextf(AL_LEFT, X + 42, Y + 4, nameScale, nameCol, "%s", r->name);
    if (maxed) drawTextf(AL_LEFT, X + 42, Y + 20, 0.36f, C2D_Color32(TC(t->pointer), 255), "MAX LEVEL %d", r->max);
    else       drawTextf(AL_LEFT, X + 42, Y + 20, 0.36f, C2D_Color32(TC(t->desc), 255), "Level %d / %d", r->lv, r->max);
    // level track: one notch per level, a tick every 5
    {
        float bx = X + 6, by = Y + 42, bw = W - 12;
        rect(bx - 1, by - 1, bw + 2, 7, TC(t->border), 255);
        rect(bx, by, bw, 5, TC(t->rowShadow), 255);
        float fill = bw * r->lv / r->max;
        rect(bx, by, fill, 5, TC(t->pointer), 255);
        rect(bx, by, fill, 1, 255, 255, 255, 110);
        if (justBought) rect(bx + fill - bw / r->max, by - 1, bw / r->max, 7, 255, 255, 255, 200);
        for (int k = 5; k < r->max; k += 5) rect(bx + bw * k / r->max, by, 1, 5, TC(t->border), 200);
    }
    // what it does
    char lines[3][64]; int nl = wrap(r->blurb, 0.36f, W - 12, lines, 3);
    if (nl > 2) nl = 2;
    for (int i = 0; i < nl; i++) drawTextf(AL_LEFT, X + 6, Y + 52 + i * 12, 0.36f, C2D_Color32(TC(t->desc), 255), "%s", lines[i]);
    // now -> next
    {
        float by = Y + 80;
        drawTextf(AL_LEFT, X + 6, by, 0.34f, C2D_Color32(TC(t->tabOffText), 255), "%s", r->stat);
        float bw = 60, bh = 22, y2 = by + 13;
        if (maxed) {                                               // maxed: one box with where it ended up
            float mw = W - 12;
            rect(X + 6, y2, mw, bh, TC(t->rowShadow), 255);
            float vw = drawTextf(AL_CENTER, X + 6 + mw / 2 - 6, y2 + 4, 0.44f, white(), "%s", r->now);
            float sx = X + 6 + mw / 2 - 6 + vw / 2 + 5;                // a little star: it's done
            rect(sx + 2, y2 + 6, 2, 8, TC(t->pointer), 255); rect(sx - 1, y2 + 9, 8, 2, TC(t->pointer), 255);
            rect(sx + 1, y2 + 8, 4, 4, TC(t->pointer), 255);
        } else {
            rect(X + 6, y2, bw, bh, TC(t->rowShadow), 255);
            drawTextf(AL_CENTER, X + 6 + bw / 2, y2 + 4, 0.44f, white(), "%s", r->now);
            float ax = X + 6 + bw + 4;                              // arrow
            rect(ax, y2 + 10, 8, 2, TC(t->pointer), 255); rect(ax + 6, y2 + 8, 2, 6, TC(t->pointer), 255); rect(ax + 8, y2 + 9, 2, 4, TC(t->pointer), 255);
            float nx = X + W - 6 - bw;
            rect(nx, y2, bw, bh, TC(t->rowSel), 255);
            rect(nx, y2, bw, 1, TC(t->rowHiSel), 255);
            drawTextf(AL_CENTER, nx + bw / 2, y2 + 4, 0.44f, green(), "%s", r->next);
        }
    }
    // buy button
    {
        float by = Y + H - 26, bx = X + 6, bw = W - 12, bh = 21;
        if (maxed) {
            rect(bx, by, bw, bh, TC(t->rowShadow), 255);
            drawTextf(AL_CENTER, bx + bw / 2, by + 4, 0.44f, C2D_Color32(185, 185, 195, 255), "MAXED OUT");
        } else if (can) {
            rect(bx - 1, by - 1, bw + 2, bh + 2, TC(t->trim), 255);
            rect(bx, by, bw, bh, TC(justBought ? t->rowHiSel : t->rowSel), 255);
            rect(bx, by, bw, 1, TC(t->rowHiSel), 255);
            rect(bx, by + bh - 2, bw, 2, TC(t->rowShadow), 255);
            // the A button
            rect(bx + 5, by + 4, 13, 13, 70, 70, 80, 255); rect(bx + 6, by + 5, 11, 11, 235, 235, 240, 255);
            drawTextf(AL_CENTER, bx + 11.5f, by + 4, 0.36f, C2D_Color32(40, 40, 50, 255), "A");
            drawTextf(AL_CENTER, bx + bw / 2 + 8, by + 3, 0.46f, green(), "BUY  $%s", moneyStr(r->cost));
        } else {
            rect(bx, by, bw, bh, TC(t->tabOff), 255);
            drawTextf(AL_CENTER, bx + bw / 2, by + 1, 0.40f, red(), "$%s", moneyStr(r->cost));
            drawTextf(AL_CENTER, bx + bw / 2, by + 11, 0.33f, C2D_Color32(TC(t->tabOffText), 255), "need $%s more", moneyStr(r->cost - money));
        }
    }
}


// ---- the keeper's corner under the world's own upgrades: their portrait and a word ----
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
static const char* const KEEPER_LINE[5] = {
    "Haven-made gear, friend! You won't find it in any other world.",
    "Forged in this heat. It only holds its edge here in Crimson.",
    "Frost gear for Frost folk. It's no use anywhere warmer.",
    "Grown right here, dearie. It wilts outside the Fungal caves.",
    "Starstuff only shines under these skies. Celestial only.",
};
static void keeperCorner(float y) {
    const ShopTheme* t = TH_;
    float px = 30, py = y + 2, s = 4;
    rect(px - 2, py - 2, 8 * s + 4, 8 * s + 4, TC(t->outline), 255);
    rect(px - 1, py - 1, 8 * s + 2, 8 * s + 2, TC(t->rowShadow), 255);
    for (int r = 0; r < 8; r++) for (int c = 0; KFACE[world][r][c]; c++) {
        u8 rgb[3];
        if (kcol(world, KFACE[world][r][c], rgb)) rect(px + c * s, py + r * s, s, s, rgb[0], rgb[1], rgb[2], 255);
    }
    // parchment speech bubble, ink letters (like npcui.c)
    float bx = px + 8 * s + 10, bw = 222 - bx, by = y, bh = 40;
    rect(bx - 1, by - 1, bw + 2, bh + 2, 92, 66, 40, 255);
    rect(bx, by, bw, bh, 236, 222, 186, 255);
    rect(bx, by + bh - 2, bw, 2, 210, 190, 150, 255);
    rect(bx - 5, by + 14, 5, 2, 92, 66, 40, 255); rect(bx - 3, by + 16, 3, 2, 92, 66, 40, 255);   // the tail
    rect(bx - 3, by + 15, 3, 1, 236, 222, 186, 255);
    char lines[3][64]; int n = wrap(KEEPER_LINE[world], 0.36f, bw - 10, lines, 3);
    for (int i = 0; i < n; i++) drawTextf(AL_LEFT, bx + 5, by + 2 + i * 12, 0.36f, C2D_Color32(60, 40, 24, 255), "%s", lines[i]);
}

static void drawUpgradesShop(const Scene* sc) {
    const ShopTheme* t = TH_;
    shopPanel();
    // header: the shop's name and keeper, your money
    float nw = drawTextf(AL_LEFT, 26, 17, 0.5f, C2D_Color32(TC(t->title), 255), "%s", SHOP_NAMES[world]);
    drawTextf(AL_LEFT, 26 + nw + 6, 20, 0.36f, C2D_Color32(TC(t->desc), 255), "- %s", KEEPERS[world]);
    drawTextf(AL_RIGHT, 372, 18, 0.55f, green(), "$%s", moneyStr(money));
    drawTabsStrip(sc->tab);

    collect(sc->tab, rows, &nRows);
    if (sc->maxRow > 0) { rows[sc->maxRow - 1].lv = rows[sc->maxRow - 1].max; rows[sc->maxRow - 1].now = "328"; }
    for (int i = 0; i < nRows; i++) {
        const Row* r = &rows[i];
        float y = 67 + i * 20.5f, x = 26, w = 196;
        bool sel = i == sc->sel, maxed = r->lv >= r->max;
        listRow(x, y, w, 18, sel, r->tab == ST_SPECIAL);
        icon(r->id, x + 4, y + 3);
        u32 nc = r->tab == ST_SPECIAL ? C2D_Color32(TC(t->special), 255) : white();
        float tw = drawTextf(AL_LEFT, x + 21, y + 2, 0.42f, nc, "%s", r->name);
        if (r->isNew && r->lv == 0 && !rebornOnce) {               // NEW tag until you buy it the first time
            float nx = x + 21 + tw + 4;
            rect(nx, y + 4, 22, 10, 120, 80, 20, 255);
            rect(nx + 1, y + 5, 20, 8, 255, 214, 90, 255);
            drawTextf(AL_CENTER, nx + 11, y + 3, 0.33f, C2D_Color32(70, 34, 10, 255), "NEW");
        }
        if (maxed) drawTextf(AL_RIGHT, x + w - 4, y + 3, 0.38f, C2D_Color32(TC(t->pointer), 255), "MAX");
        else drawTextf(AL_RIGHT, x + w - 4, y + 3, 0.38f, money >= r->cost ? green() : red(), "$%s", moneyStr(r->cost));
        // level progress along the bottom of the row
        float px = x + 21, pw = w - 25;
        rect(px, y + 15, pw, 1, TC(t->rowShadow), 255);
        rect(px, y + 15, pw * r->lv / r->max, 1, TC(t->pointer), 220);
    }
    if (sc->tab == ST_SPECIAL) keeperCorner(67 + nRows * 20.5f + 6);
    if (nRows > 0) drawDetail(&rows[sc->sel], sc->justBought);
    drawTextf(AL_CENTER, 200, 216, 0.38f, grey(), "L/R: tab    Up/Down: pick    A: buy    X: buy max    B: close");
}

static void loadBg(const char* dir, int w) {
    char p[512]; snprintf(p, sizeof p, "%s/bg%d.rgb", dir, w);
    FILE* f = fopen(p, "rb"); if (!f) { memset(fb, 30, sizeof fb); return; }
    if (fread(fb, 1, sizeof fb, f) != sizeof fb) memset(fb, 30, sizeof fb);
    fclose(f);
}
static void savePpm(const char* path) {
    FILE* f = fopen(path, "wb"); fprintf(f, "P6\n%d %d\n255\n", FW, FH); fwrite(fb, 1, sizeof fb, f); fclose(f);
}

int main(int argc, char** argv) {
    const char* bg = argc > 1 ? argv[1] : ".";
    const char* out = argc > 2 ? argv[2] : ".";
    static const Scene SC[] = {
        { 0, ST_MINING, 4, 0, false },      // Haven: Mining tab, the new Steady Hands
        { 1, ST_SPECIAL, 2, 0, false },     // Crimson: Specials tab, the new Forge Bellows
        { 2, ST_LOOT, 4, 0, false },        // Frost: Loot tab, Mine Cart too pricey
        { 3, ST_EXTRAS, 2, 0, true },       // Fungal: Extras tab, Long Brew just bought
        { 4, ST_LOOT, 0, 1, false },        // Celestial: Loot tab, Backpack maxed
        { 0, ST_LOOT, 5, 0, false },        // Haven: Loot tab, the new Haggler
        { 0, ST_SPECIAL, 2, 0, false },     // Haven: Specials
        { 2, ST_SPECIAL, 2, 0, false },     // Frost: Specials, Ice Skates
        { 4, ST_SPECIAL, 2, 0, false },     // Celestial: Specials, Nebula Pouch
        { 3, ST_SPECIAL, 2, 0, false },     // Fungal: Specials, Mushroom Stew
    };
    {   // every blurb must fit two lines of the detail card
        char l[3][64];
        for (size_t i = 0; i < sizeof GLOBAL_ROWS / sizeof *GLOBAL_ROWS; i++)
            if (wrap(GLOBAL_ROWS[i].blurb, 0.36f, 136, l, 3) > 2) fprintf(stderr, "too long: %s\n", GLOBAL_ROWS[i].name);
        for (int w = 0; w < 5; w++) for (int i = 0; i < 3; i++)
            if (wrap(WORLD_ROWS[w][i].blurb, 0.36f, 136, l, 3) > 2) fprintf(stderr, "too long: %s\n", WORLD_ROWS[w][i].name);
    }
    for (size_t i = 0; i < sizeof SC / sizeof *SC; i++) {
        world = SC[i].world; money = WORLD_MONEY[world]; rebornOnce = false;
        loadBg(bg, world);
        frameCount = 37 + (int)i * 11;
        if (SC[i].world == 4 && SC[i].tab == ST_LOOT) { /* Backpack maxed in this save */ }
        drawUpgradesShop(&SC[i]);
        char p[512]; snprintf(p, sizeof p, "%s/shop_%02d.ppm", out, (int)i);
        savePpm(p);
    }
    {   // the new icons at 4x on Haven's planks
        world = 0;
        static const int IDS[] = { UP_STEADY, UP_SLAYER, UP_HAGGLE, UP_BOUNTY, UP_BREW, UP_TACKLE, UP_TREASMAP, UP_BELLOWS, UP_SKATES, UP_STEW, UP_NEBULA };
        static const char* const NM[] = { "Steady Hands", "Giant Slayer", "Haggler", "Bounty Hunter", "Long Brew", "Bait & Tackle",
                                          "Treasure Map", "Forge Bellows", "Ice Skates", "Mushroom Stew", "Nebula Pouch" };
        memset(fb, 0, sizeof fb);
        rect(0, 0, 400, 240, 46, 34, 25, 255);
        for (int i = 0; i < 11; i++) {
            float x = 12 + (i % 4) * 96, y = 10 + (i / 4) * 76;
            rect(x + 22, y, 52, 52, 30, 22, 16, 255);
            iconAt(IDS[i], x + 24, y + 2, 4);
            drawTextf(AL_CENTER, x + 48, y + 54, 0.38f, white(), "%s", NM[i]);
        }
        char p[512]; snprintf(p, sizeof p, "%s/new_icons.ppm", out);
        savePpm(p);
    }
    return 0;
}
