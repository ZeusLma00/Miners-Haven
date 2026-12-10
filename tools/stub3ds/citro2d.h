// Stand-in for <citro2d.h> (see 3ds.h here)
#pragma once
#include "3ds.h"
#define C2D_Color32(r, g, b, a) ((u32)(u8)(r) | ((u32)(u8)(g) << 8) | ((u32)(u8)(b) << 16) | ((u32)(u8)(a) << 24))
bool C2D_DrawRectSolid(float x, float y, float z, float w, float h, u32 clr);
