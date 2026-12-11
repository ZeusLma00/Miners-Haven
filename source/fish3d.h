// 3D fishing for the 3D beta: draws the fishing scene at the Riverside dock
// (voxel fish from the original pixel fish, bobber, line, rod, ripples,
// splashes, the catch leap, and the flashy Drip fish) with its own small
// shader. Rules stay in main.c; it hands its state over with fishSync3D().
//
// In co-op it also draws every teammate who is fishing (fish3dOthers), each
// from their own spot on the dock, so everyone sees each other's rods,
// lines, bobbers, bites and catches.
//
// How the 3D engine uses it, per eye, at the Riverside:
//   riverbed + banks (opaque) -> fish3dDrawUnder() -> water (translucent) -> fish3dDrawOver()
// Both calls change the shader program, attributes, buffers, texenv, blend,
// depth and cull state: rebind your own state after each call.
#pragma once
#include <3ds.h>
#include <citro3d.h>
#include "fish3d_types.h"

extern Fish3DState fish3dState;     // filled by main.c (fishSync3D)
void fishSync3D(void);              // main.c: copy the fishing state into fish3dState (cheap, call every frame)
// Co-op: teammates fishing from their own dock spots, by teammate slot (main.c fills it
// every frame from the synced state; s.active = false for anyone not fishing)
extern F3Angler fish3dOthers[F3_MAX_OTHERS];

void fish3dInit(void);              // after C3D_Init
void fish3dExit(void);
void fish3dDrawUnder(const C3D_Mtx* proj, const C3D_Mtx* view, const Fish3DView* v);
void fish3dDrawOver(const C3D_Mtx* proj, const C3D_Mtx* view, const Fish3DView* v);

// Over-the-shoulder camera for while fishing (follows the bobber, the fish and the catch leap)
void fish3dCamera(const Fish3DView* v, float eye[3], float target[3]);
