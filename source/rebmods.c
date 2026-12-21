// Rebirth modifiers. See rebmods.h.
#include "rebmods.h"
#include <stdio.h>

static const char* const NAME[NUM_MODS] = { "Gold Rush", "Iron Arms", "Boss Hunter", "Pet Pals", "Lucky Strike", "Head Start",
    "Angler", "Treasure Seeker", "Brewmaster", "Hardcore" };
static const char* const BLURB[NUM_MODS] = {
    "Every ore sells for more",
    "You and your pets hit harder",
    "Bosses fall faster (spores too)",
    "Pets hit harder and level up faster",
    "More critical hits",
    "Start the run with cash in hand",
    "Fish bite sooner and more of them are Drips",
    "Chests turn out rarer than they look",
    "Longer potions, lucky brews",
    "Tougher rock, richer ore, bonus shards at the end",
};
static const short VAL[NUM_MODS][MOD_MAX_LVL] = {
    { 110, 115, 120, 125, 130 },       // ore value %
    { 110, 115, 120, 125, 130 },       // damage %
    { 125, 150, 175, 200, 250 },       // boss damage %
    { 120, 140, 160, 180, 200 },       // pet damage + pet XP %
    {  20,  30,  40,  50,  60 },       // + crit chance, permille (2% .. 6%)
    {   2,   4,   6,   8,  10 },       // start money, % of the rebirth you paid
    { 130, 160, 190, 230, 270 },       // bite speed %
    {  40,  55,  70,  85, 100 },       // chance a chest is one rarity better, %
    { 125, 150, 175, 200, 225 },       // potion time %
    { 130, 140, 150, 160, 175 },       // ore value %
};
static const unsigned char COL[NUM_MODS][3] = {
    { 255, 205, 70 }, { 230, 120, 80 }, { 255, 95, 85 }, { 120, 220, 140 }, { 120, 200, 255 }, { 200, 150, 255 },
    {  60, 200, 190 }, { 235, 235, 245 }, { 245, 130, 190 }, { 255, 140, 60 },
};
// What the last four do on top (their second effect), per level
static const signed char EXTRA[NUM_MODS][MOD_MAX_LVL] = {
    [MOD_ANGLER] = { 2, 3, 4, 5, 6 },          // + Drip chance, %
    [MOD_BREW]   = { 10, 15, 20, 25, 30 },     // chance a brew gives a second bottle, %
    [MOD_HARD]   = { 3, 4, 5, 6, 8 },          // Star Shards when the run ends in a rebirth
};
static const signed char COST[MOD_MAX_LVL] = { 3, 5, 8, 12, -1 };   // to level 2, 3, 4, 5

static int clampLvl(int l) { return l < 1 ? 1 : l > MOD_MAX_LVL ? MOD_MAX_LVL : l; }
const char* modName(int m)  { return (m >= 0 && m < NUM_MODS) ? NAME[m] : "None"; }
const char* modBlurb(int m) { return (m >= 0 && m < NUM_MODS) ? BLURB[m] : ""; }
int modValue(int m, int lvl) { return (m >= 0 && m < NUM_MODS) ? VAL[m][clampLvl(lvl) - 1] : 0; }
int modExtra(int m, int lvl) { return (m >= 0 && m < NUM_MODS) ? EXTRA[m][clampLvl(lvl) - 1] : 0; }
int modCost(int lvl) { return (lvl >= 1 && lvl <= MOD_MAX_LVL) ? COST[lvl - 1] : -1; }
void modColor(int m, unsigned char rgb[3]) {
    for (int i = 0; i < 3; i++) rgb[i] = (m >= 0 && m < NUM_MODS) ? COL[m][i] : 200;
}
void modEffect(int m, int lvl, char* out, int n) {
    int v = modValue(m, lvl);
    switch (m) {
        case MOD_GOLD:  snprintf(out, n, "+%d%% ore value", v - 100); break;
        case MOD_ARMS:  snprintf(out, n, "+%d%% damage", v - 100); break;
        case MOD_BOSS:  snprintf(out, n, "+%d%% boss damage", v - 100); break;
        case MOD_PETS:  snprintf(out, n, "+%d%% pet damage + XP", v - 100); break;
        case MOD_LUCK:  snprintf(out, n, "+%d%% crit chance", v / 10); break;
        case MOD_START: snprintf(out, n, "Start with %d%% of the cost", v); break;
        case MOD_ANGLER:   snprintf(out, n, "+%d%% bite speed, +%d%% Drip", v - 100, modExtra(m, lvl)); break;
        case MOD_TREASURE: if (v >= 100) snprintf(out, n, "Every chest a rarity up");
                           else snprintf(out, n, "%d%% of chests a rarity up", v);
                           break;
        case MOD_BREW:     snprintf(out, n, "+%d%% potion time, %d%% double brew", v - 100, modExtra(m, lvl)); break;
        case MOD_HARD:     snprintf(out, n, "+%d%% ore value, +%d shards", v - 100, modExtra(m, lvl)); break;
        default:        snprintf(out, n, "-"); break;
    }
}
void modOffer(unsigned seed, int out[MOD_OFFER]) {
    int pool[NUM_MODS];
    for (int i = 0; i < NUM_MODS; i++) pool[i] = i;
    for (int i = NUM_MODS - 1; i > 0; i--) {                 // shuffle, pick the first three
        seed = seed * 1103515245u + 12345u;
        int j = (int)((seed >> 16) % (unsigned)(i + 1));
        int t = pool[i]; pool[i] = pool[j]; pool[j] = t;
    }
    for (int i = 0; i < MOD_OFFER; i++) out[i] = pool[i];
}

// ---- Emblems: 16 x 16 pixel art, drawn 2x on the cards and the Star Altar's menu,
//      and cut out of light over the altar in the 3D room (room3d.c) ----
static const struct { char k; unsigned char rgb[3]; } INK[] = {
    { 'k', { 24, 16, 34 } }, { 'w', { 255, 252, 244 } }, { 'g', { 250, 200, 70 } }, { 'h', { 255, 236, 150 } }, { 'j', { 192, 132, 40 } }, { 's', { 188, 194, 212 } },
    { 't', { 232, 238, 248 } }, { 'u', { 122, 128, 150 } }, { 'b', { 150, 98, 54 } }, { 'n', { 104, 66, 38 } }, { 'r', { 236, 70, 60 } }, { 'q', { 156, 40, 44 } },
    { 'o', { 250, 146, 50 } }, { 'e', { 112, 216, 132 } }, { 'f', { 62, 152, 90 } }, { 'c', { 120, 220, 255 } }, { 'd', { 64, 140, 220 } }, { 'i', { 36, 78, 156 } },
    { 'p', { 250, 140, 200 } }, { 'm', { 204, 72, 152 } }, { 'l', { 214, 196, 240 } }, { 'z', { 70, 208, 196 } }, { 'y', { 32, 136, 136 } }, { 'a', { 94, 86, 112 } },
};
static const char* const EMBLEM[NUM_MODS][MOD_EMBLEM] = {
    {   // Gold Rush: a pile of nuggets
        ".......kkk......", "......khhgk.....", ".....khhggjk.k..", ".....khgggjkkwk.",
        ".....kgggjjk.k..", ".k.kkkkjjkkkk...", "kwkhhgkkkhhgk...", ".kkhggjkkhggjk..",
        "..kggjjkkggjjk..", ".kkkkkkkkkkkkkk.", "khhgkkhhgkkhhgk.", "khggjkhggjkhggjk",
        "kggjjkggjjkggjjk", "kjjjjkjjjjkjjjjk", ".kkkkkkkkkkkkkk.", "................",
    },
    {   // Iron Arms: a steel gauntlet with a pickaxe
        "...kkkkkk.......", "..kttttssskk....", "..kksssssuuskk..", "....kkkkssuussk.",
        "......kbbkssuuk.", ".....kbbnkkssusk", "..kkkkbnkk.kssuk", ".kttsktskk.kssuk",
        "kttskttsskkkssuk", "ktsskssksskkkuk.", "kssukssuksk..k..", "kuuksuuksuk.....",
        ".kkuuuuuuk......", ".khhgggjjk......", ".kggjjjjjk......", "..kkkkkkk.......",
    },
    {   // Boss Hunter: a horned giant
        ".kk..........kk.", "ktuk........ktuk", "ktuukkkkkkkkuuuk", ".kuuaaaaaaaauuk.",
        "..kaasssaassaak.", "..kasaaaaaaauak.", ".kaakkaaaakkaak.", ".kakrokaakorkak.",
        ".kakrrkaakrrkak.", ".kaakkaaaakkaak.", ".kaaaakaaokaaak.", ".kakkkkkkkkkkak.",
        ".kakwkwkwkwkkak.", "..kkwkwkwkwkkk..", "...kkkkkkkkkk...", "................",
    },
    {   // Pet Pals: a paw
        "................", "....kk....kk....", "...keek..keek...", "...keek..keek...",
        ".kkkeefkkfeekkk.", "keekkfkeekfkkeek", "keeekkeeeekkeeek", "kfeekeeeeeekeefk",
        ".kfkeewpppeekfk.", "..kkeppppppekk..", "...keppppppek...", "...kfepppeefk...",
        "...kfeepeeefk...", "....kffeeffk....", ".....kkkkkk.....", "................",
    },
    {   // Lucky Strike: a crit spark
        ".......kk.......", "..c...kwwk....c.", ".cwc..kwck...cwc", "..c...kwck....c.",
        "......kwck......", ".....kwwcck.....", ".kkkkkwwcckkkkk.", "kwwwwwwwccccccdk",
        "kcccccccddddddik", ".kkkkkccddkkkkk.", ".....kccddk.....", "......kcdk......",
        "..c...kcdk....c.", ".cwc..kcdk...cwc", "..c...kddk....c.", ".......kk.......",
    },
    {   // Head Start: a bag of cash
        ".....kkkkkk.....", "....kbbbbnnk....", ".....kbbnnk.....", ".....krrrqk.....",
        "....kbbbbnnk....", "...kbbbbbbnnk...", "..kbbbhggbbnnk..", ".kbbbhgggggbnnk.",
        ".kbbbhgbbbbbnnk.", ".kbbbbgggjbbnnk.", ".kbbbbbbbgjbnnkk", ".kbbbhggggjbkkhk",
        ".kkkbbbggbbkhhgk", "khhhkbbbbbnkhggj", "khggjkkkkkkkkkkk", ".kkkk...........",
    },
    {   // Angler: a fish on the hook
        "............kk..", "...........ktuk.", "...........ktuk.", "....kkkkk..ktuk.",
        "..kkzzzzzkkktuk.", ".kzzzzzzzzyktuk.", "kzwkzzzzzzzyuuk.", "kzkkzzzfzzzyyukk",
        "kzzzzzfzzzyyyuzk", "kkzzzzzfzyyyyzzk", "ktkkzzzyyyykkyzk", "ksk.kkkhhkk..kyk",
        "kuskkkkhhjsk..k.", ".kuuuuukkusk....", "..kkkkkkkkk.....", "................",
    },
    {   // Treasure Seeker: a chest full of gems
        "...kkkkkkkkkk...", "..kbbghhggbbbk..", ".kbbbgkkkkgbbbk.", ".kbnngkkkkgnnbk.",
        ".kkkkkkkkkkkkkk.", ".kihcwkrwkgwgik.", ".kkccckrqkghgkk.", "kkkkkkkkkkkkkkkk",
        "kbbbggkkkkggbbbk", "kbbngjkhhkjgnbbk", "kbbngjkhgkjgnbbk", "kbbngjjkkjjgnbbk",
        "kbbbgjjjjjjgbbnk", "kbnngjbbbnjgnnnk", "kkkkkkkkkkkkkkkk", "................",
    },
    {   // Brewmaster: a bubbling potion
        ".....kkkkkk.....", ".....kbbnnk.....", ".....kkkkkk.....", "......kwlk..w...",
        "......kwlk......", ".....kwlllk.....", "....kwlllllk....", "...kwllllwllk...",
        "..kwppppppppmk..", "..kppwppppppmk..", ".kpppppppwpmmmk.", ".kpwpppppppmmmk.",
        ".kpppppwppmmmmk.", "..kpppppmmmmmk..", "...kkmmmmmmkk...", ".....kkkkkk.....",
    },
    {   // Hardcore: a burning skull
        ".......k........", "......kok...k...", "..k..kook..kok..", ".kok.koookkook..",
        ".kookookkkkoook.", ".kokkkkwwwwkkok.", ".kokwwwwwwwtkok.", ".kkwwwwwwwwttkk.",
        ".kwwkkkwwkkkttk.", ".kwkrrkwwkrrktk.", ".kwkrkkwwkkrktk.", ".kwwkkwkkwkkttk.",
        "..ktwwwkkwwttk..", "...kwkwkwktkk...", "...kwkwkwktk....", "....kkkkkkk.....",
    },
};
bool modEmblemPixel(int m, int x, int y, unsigned char rgb[3]) {
    if (m < 0 || m >= NUM_MODS || x < 0 || y < 0 || x >= MOD_EMBLEM || y >= MOD_EMBLEM) return false;
    char c = EMBLEM[m][y][x];
    if (c == '.') return false;
    for (unsigned i = 0; i < sizeof INK / sizeof INK[0]; i++)
        if (INK[i].k == c) { for (int j = 0; j < 3; j++) rgb[j] = INK[i].rgb[j]; break; }
    return true;
}
