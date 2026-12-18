// Rebirth modifiers. See rebmods.h.
#include "rebmods.h"
#include <stdio.h>

static const char* const NAME[NUM_MODS] = { "Gold Rush", "Iron Arms", "Boss Hunter", "Pet Pals", "Lucky Strike", "Head Start",
    "Angler", "Treasure Seeker", "Brewmaster", "Hardcore" };                    // V1.7.0 (Hermes)
static const char* const BLURB[NUM_MODS] = {
    "Every ore sells for more",
    "You and your pets hit harder",
    "Bosses fall faster (spores too)",
    "Pets hit harder and level up faster",
    "More critical hits",
    "Start the run with cash in hand",
    "Fish bite far sooner",                       // V1.7.0 (Hermes)
    "Chests roll one rarity better",
    "Potions last longer",
    "Rewards up, blocks tougher, shards extra",
};
static const short VAL[NUM_MODS][MOD_MAX_LVL] = {
    { 110, 115, 120, 125, 130 },       // ore value %
    { 110, 115, 120, 125, 130 },       // damage %
    { 125, 150, 175, 200, 250 },       // boss damage %
    { 120, 140, 160, 180, 200 },       // pet damage + pet XP %
    {  20,  30,  40,  50,  60 },       // + crit chance, permille (2% .. 6%)
    {   2,   4,   6,   8,  10 },       // start money, % of the rebirth you paid
    { 130, 165, 200, 235, 270 },       // bite speed % (higher = bites sooner)
    {  40,  60,  80, 100, 120 },       // chest rarity-upgrade chance % (capped at best rarity)
    { 125, 150, 175, 200, 225 },       // potion duration %
    { 160, 180, 200, 220, 240 },       // ore reward %; blocks +30% hits at any level
};
static const unsigned char COL[NUM_MODS][3] = {
    { 255, 205, 70 }, { 230, 120, 80 }, { 255, 95, 85 }, { 120, 220, 140 }, { 120, 200, 255 }, { 200, 150, 255 },
    {  60, 200, 190 }, { 235, 235, 245 }, { 245, 130, 190 }, { 140, 140, 160 },   // V1.7.0 (Hermes)
};
static const signed char COST[MOD_MAX_LVL] = { 3, 5, 8, 12, -1 };   // to level 2, 3, 4, 5

static int clampLvl(int l) { return l < 1 ? 1 : l > MOD_MAX_LVL ? MOD_MAX_LVL : l; }
const char* modName(int m)  { return (m >= 0 && m < NUM_MODS) ? NAME[m] : "None"; }
const char* modBlurb(int m) { return (m >= 0 && m < NUM_MODS) ? BLURB[m] : ""; }
int modValue(int m, int lvl) { return (m >= 0 && m < NUM_MODS) ? VAL[m][clampLvl(lvl) - 1] : 0; }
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
        // V1.7.0 (Hermes)
        case MOD_ANGLER:    snprintf(out, n, "+%d%% bite speed", v - 100); break;
        case MOD_TREASURE:  snprintf(out, n, "%d%% better chests", v); break;
        case MOD_BREW:      snprintf(out, n, "+%d%% potion time", v - 100); break;
        case MOD_HARD:      snprintf(out, n, "+%d%% rewards, tougher blocks, +1 shard/level", v - 100); break;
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
