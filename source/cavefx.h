// Cave extras drawn on the bottom screen: boss ores (every 25th floor)
// and decorative cave hazards (gas pockets, lava, cave-ins). Hazards are
// only for looks: they never hurt the player or slow mining.
#pragma once
#include "scenery.h"          // brings in citro2d (or the PC preview shim)

// Which hazards show on a floor (bit mask)
enum { HAZ_GAS = 1, HAZ_LAVA = 2, HAZ_CAVEIN = 4 };

// empty[y * cols + x] != 0 for cells that are dug out. Hazards only appear
// in dug-out cells (and on the side walls), so digging uncovers them.
// seed: anything that changes per floor, so each floor has its own layout.
void drawCaveHazards(int mask, const unsigned char* empty, int cols, int rows,
                     int fieldX, int cell, unsigned seed, int frame);

// One giant ore. (cx, cy) = center, size = width in pixels.
// hpFrac 1.0 = full health (cracks grow as it drops), hitFlash > 0 shakes it.
void drawBossOre(float cx, float cy, float size, int r, int g, int b,
                 float hpFrac, int frame, int hitFlash);
