// Miner's Haven 3D - the town menus' pictures: Marketplace, Alchemist, the Shop's forge,
// Willow's Pet Corner and the traveling merchant. Painted by tools/make_town_ui.py
// (the pets, Willow and the merchant are pictures of their own 3D models).
// Every picture's size is in TOWN_PIECE[] / PEN_PIECE[]; places inside a scene are in the TOWN_* defines.
#ifndef TOWNART_H
#define TOWNART_H
#include <3ds.h>
#include <citro2d.h>
#include "townart_data.h"           // TA_* pictures, TP_* pet pictures

void townArtExit(void);             // the sheets load by themselves the first time a menu needs them

#define TOWN_WHITE 0xFFFFFFFFu      // "as painted" (any other color tints the picture)
void townPic(int id, float x, float y, u32 color);                                  // TA_*, top-left at x, y
void townPicPart(int id, int sx, int sy, int w, int h, float x, float y);           // a piece cut out of one
void townPet(int world, int id, float x, float y, float sx, float sy, u32 color);   // TP_* of that world, stretched
void townAwning(int awn, float x, float y, int w);                                  // TA_AWN_* repeated, 26 high
void townFire(float cx, float foot, int size, u32 outer, u32 inner);                // flames burning on `foot`; size 0 low, 1 full
void townPets(int world);           // (loads a world's pet sheet ahead of the first townPet)

// Where things go in the scenes (from the scene's top-left)
#define TOWN_BEAM_X   82            // TA_MARKET: the scale's beam turns here
#define TOWN_BEAM_Y   17
#define TOWN_POT_X    52            // TA_LAB: the middle of the cauldron's mouth
#define TOWN_POT_Y    21
#define TOWN_ARCH_X  132            // TA_LAB: the dark arch the bottle floats in
#define TOWN_ARCH_Y   26
#define TOWN_FIRE_X   60            // TA_FORGE: the fire
#define TOWN_FIRE_Y   60
#define TOWN_GOODS_X 112            // TA_WAGON: the middle of the cushion's top
#define TOWN_GOODS_Y  53
#define TOWN_PET_X    92            // TP_PEN: where the pet stands
#define TOWN_PET_Y    94

#endif
