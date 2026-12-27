// The Celestial World's sky (celsky.h) on the 3DS graphics chip.
#pragma once
#include <3ds.h>
#include <citro3d.h>
#include <stdbool.h>
#include "cave3d.h"

// Loads the sky the first time the Celestial World is visited (scenery.h celSkyOn says if it's there). Its pictures
// go to video memory, which has room to spare, not to the memory the town needs. Not between FrameBegin and FrameEnd
void celSkyGpuWorld(int world);
void celSkyGpuExit(void);
// For one eye. quadIdx: 0 1 2, 0 2 3 for every quad (gfx3d.c's index buffer). All leave the GPU state to the caller
void celSkyGpuDraw(const C3Camera* cam, const C3D_Mtx* proj, int frame, float iod, bool cleared, const u16* quadIdx);    // galaxy, stars, planets
void celSkyGpuRidge(const C3Camera* cam, const C3D_Mtx* proj, const C3D_Mtx* view, const u16* quadIdx);    // the mountains (before the town)
void celSkyGpuDust(const C3Camera* cam, const C3D_Mtx* proj, bool stereo, const u16* quadIdx);             // stardust (after the town)
