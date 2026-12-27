// The sky, the horizon and the air of every world (worldsky.h) on the 3DS graphics chip.
#pragma once
#include <3ds.h>
#include <citro3d.h>
#include <stdbool.h>
#include "cave3d.h"

// Loads this world's sky if another one's is there (scenery.h worldSkyOn says if it worked). The pictures share the same
// three textures in video memory, which has room to spare, not in the memory the town needs. Not between FrameBegin and FrameEnd
void worldSkyGpuWorld(int world);
void worldSkyGpuExit(void);
u32  worldSkyGpuClear(void);            // the color to clear the screen to: then worldSkyGpuDraw(cleared) leaves out what's under the horizon
// For one eye. quadIdx: 0 1 2, 0 2 3 for every quad (gfx3d.c's index buffer). All leave the GPU state to the caller
void worldSkyGpuDraw(const C3Camera* cam, const C3D_Mtx* proj, int frame, float iod, bool cleared, const u16* quadIdx);    // sky, stars, clouds, flyers
void worldSkyGpuRidge(const C3Camera* cam, const C3D_Mtx* proj, const C3D_Mtx* view, const u16* quadIdx);    // the mountains (before the town)
void worldSkyGpuDust(const C3Camera* cam, const C3D_Mtx* proj, bool stereo, const u16* quadIdx);             // snow, embers, spores... (after the town)
