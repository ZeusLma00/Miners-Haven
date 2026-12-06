// Scenery: pixel-art backgrounds, buildings, the player sprite and the
// day/night cycle. Everything is drawn with plain citro2d rectangles, so
// no image files or extra build steps are needed.
#pragma once

#ifdef SCENERY_PREVIEW
#include "preview_shim.h"      // tools/scenery_preview.c renders this on a PC
#else
#include <3ds.h>
#include <citro2d.h>
#endif
#include <stdbool.h>

// ---- Day / night ----
// One full day is DAY_CYCLE_SECS long: half day, half night, with a
// gradual sunset and sunrise around each switch. It runs on the 3DS clock,
// so it keeps going while the game is closed.
#define DAY_CYCLE_SECS   1200     // 20 minutes: 10 min day, then 10 min night
#define DAY_FADE_SECS    150      // sunset/sunrise lasts this long on each side of the switch

void  sceneryUpdate(void);             // call once per frame
void  sceneryAddTime(int secs);        // debug: fast-forward the clock
float sceneryDaylight(void);           // 1.0 = full day, 0.0 = full night
bool  sceneryIsNight(void);
int   scenerySecsToSwitch(void);       // seconds until the next sunset/sunrise

// ---- Outside (top screen town) ----
void drawOutsideBack(int frame);                   // sky, sun/moon, stars, mountains, trees, ground
void drawOutsideFront(int frame);                  // lamps, fireflies (in front of the buildings)
void drawSellerStall(float x0);
void drawShopHouse(float x0);
void drawAlchemistHut(float x0, int frame);
void drawCavePortal(float x0, int frame);
void drawRebirthTemple(float x0, int frame);
void drawPlayerSprite(float x, float feetY, int frame);

// ---- Mine (bottom screen) ----
// Theme changes with the cave and how deep you are.
enum { THEME_TOPSOIL, THEME_STONE, THEME_CRYSTAL, THEME_MAGMA, THEME_CRIMSON, THEME_VOID, NUM_THEMES };
int  mineTheme(int cave, int floor);
void drawMineSides(int theme, int fieldX, int fieldW, int frame);
u32  mineEmptyColor(int theme);                     // back wall behind mined-out cells
void drawMineFrame(int theme, int fieldX, int fieldW);

// ---- Rebirth Room ----
void drawRebirthRoomBackdrop(int frame);            // top screen (behind the room's own details)

// ---- Hall of Fame (walk off the left edge of town) ----
// x ranges of what stands there (ground at y = 190)
#define HALL_PLOT_X0     14     // empty plot saved for a future building
#define HALL_PLOT_X1    124
#define HALL_BOARD_X0   140     // Stats Board
#define HALL_BOARD_X1   240
#define HALL_TROPHY_X0  256     // Trophy Hall
#define HALL_TROPHY_X1  376
void drawHallBack(int frame);                      // sky, mountains, garden wall, plaza
void drawHallFront(int frame);                     // lamps, fireflies
void drawEmptyPlot(float x0);
void drawStatsBoard(float x0, int frame);
void drawTrophyHall(float x0, int frame, const bool* done, int n);
