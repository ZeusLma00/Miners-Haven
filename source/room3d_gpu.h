// 3DS GPU side of the 3D Rebirth Room (room3d.c): its own texture atlas and
// vertex buffers, drawn from gfx3dDrawWorld's hook so gfx3d.c stays untouched.
#pragma once
#include <citro3d.h>

void room3dGpuInit(void);        // after gfx3dInit (bakes + uploads the room atlas)
void room3dGpuExit(void);
void room3dGpuUpload(void);      // once per frame while in the room, after c3Build
// Pass as gfx3dDrawWorld's hook while in the Rebirth Room
void room3dGpuHook(int stage, const C3D_Mtx* proj, const C3D_Mtx* view);
