// Extra decorations for each world's 3D town (chase, Dec 6: "add a couple more
// for each world that match the style"), plus a stone medallion in the middle
// of the plaza. Painted as pixel-art sprites (like the 2D trees and props) into
// one small atlas per world (TEX_DECO) and drawn as camera-facing billboards.
// Plain C, no 3DS headers (the PC preview builds it too).
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "cave3d.h"

#define DECO_ATLAS 128            // 128 x 128 RGBA, row 0 = top

// Paints world's decorations into pix (DECO_ATLAS^2, 0xRRGGBBAA). Call when the world changes.
void deco3dBake(int world, uint32_t* pix);
// Adds this frame's decoration quads (TEX_DECO). camRX/camRZ = the camera's right vector.
void deco3dBuild(const C3State* s, float camRX, float camRZ);
// The bigger decorations block walking.
bool deco3dSolid(int world, float x, float z);
