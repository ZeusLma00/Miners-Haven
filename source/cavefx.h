// Cave extras drawn on the bottom screen: boss ores (every 25th floor).
// (The decorative cave hazards, gas/lava/cave-ins, were removed Dec 10 2026.)
#pragma once
#include "scenery.h"          // brings in citro2d (or the PC preview shim)

// One giant ore. (cx, cy) = center, size = width in pixels.
// hpFrac 1.0 = full health (cracks grow as it drops), hitFlash > 0 shakes it.
void drawBossOre(float cx, float cy, float size, int r, int g, int b,
                 float hpFrac, int frame, int hitFlash);
