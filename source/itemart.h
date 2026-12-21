// Little pictures for the menus, all in one texture: the 24 fish (the same
// models the 3D view uses, see fishart.h), every potion and World Brew, the
// Merchant's goods and the Star Shard. Pixels are drawn 1:1 or at whole sizes.
#pragma once
#include <stdbool.h>

// Goods without a potion of their own
enum { IT_CRATE, IT_TREAT, IT_LURE, IT_BAIT, IT_CACHE, IT_CHARM, IT_STARTREAT, IT_SHARD, IT_COUNT };

#define ITEM_W 18               // a potion / item picture (with its dark outline)
#define ITEM_H 20
#define FISH_W 38               // a fish picture; the small one is half of it
#define FISH_H 26

void itemArtInit(void);         // once, after C2D_Prepare()
void itemArtExit(void);
// x, y = top left. scale 1 = the sizes above. drip = its Drip version. dark = a silhouette (not found yet)
void drawFishPic(int species, float x, float y, float scale, bool faceLeft, bool drip, bool dark);
void drawFishSmall(int species, float x, float y, bool faceLeft, bool dark);       // 19 x 13
void drawPotionPic(int style, float x, float y, float scale, bool dim);            // style: potionPic()
void drawItemPic(int item, float x, float y, float scale, bool dim);               // IT_*
// Which picture a potion uses. family 0 Fast Clicks, 1 Money, 2 Luck (mult 2..5); 3..6 = the World Brews
#define NUM_POTION_PICS 16
int  potionPic(int family, int mult);
// PC preview + itemart.c: the whole sheet, RGBA, row 0 = top
#define ITEMART_W 256
#define ITEMART_H 512
const unsigned char* itemArtPixels(void);
