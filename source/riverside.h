// Riverside: the area right of town (walk off the right edge).
// A fishing dock over the river, and the traveling merchant's wagon,
// which only shows up on some nights. Also draws the town weather events
// (meteor showers, gold rushes). Pixel art from rectangles, like scenery.c.
#pragma once
#include "scenery.h"          // citro2d (or the PC preview shim), day/night clock

// x ranges of what stands there (ground at y = 190)
#define MERCHANT_X0     18     // merchant wagon (or the empty camp)
#define MERCHANT_X1    146
#define DOCK_X0        176     // wooden dock; stand on its end to fish
#define DOCK_X1        262
#define FISH_SPOT_X0   200     // where "A: Fish" works
#define FISH_SPOT_X1   262
#define RIVER_X0       200     // the water starts here and runs off the right edge
#define RIVERSIDE_MAX_X 256    // the player can't walk past the end of the dock

void drawRiversideBack(int world, int frame);        // sky + ground (drawOutsideBack) + river, banks, dock
void drawRiversideFront(int world, int frame);       // reeds in front, fireflies, world weather
void drawMerchantWagon(float x0, int frame, bool here);   // here = false: an empty camp + signpost

// Fishing line. state: 0 = rod up (not cast), 1 = bobber floating, 2 = bite (bobber dips),
// 3 = reeling (line taut, bobber pulled around). golden = Master Angler's gold rod
void drawFishingRod(float playerX, float feetY, float bobX, int state, int frame, bool golden);

// A small fish (menus, the reel bar). (x, y) = top left, s = pixel size
void drawFishIcon(float x, float y, int s, int r, int g, int b, bool faceLeft);

// Town weather events, drawn over the outside (town, Hall of Fame, Riverside)
enum { TOWNWX_NONE, TOWNWX_GOLDRUSH, TOWNWX_METEORS, TOWNWX_EMBER, TOWNWX_AURORA, TOWNWX_SPORE, TOWNWX_STARFALL, TOWNWX_MARKET, NUM_TOWNWX };   // V1.7 Hermes: one signature event per world; values of old kinds unchanged
void drawTownWeather(int kind, int frame, float strength);   // strength 0..1 fades it in/out

// For the 3D view: this world's river colors (0 Haven .. 4 Celestial)
void riversideWaterColors(int world, u8 deep[3], u8 mid[3], u8 top[3], u8 shine[3]);

