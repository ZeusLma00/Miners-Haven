// Voxel props for the town's weather events (V1.7): while an event is on, eight spots round the
// plaza grow something that belongs to it, and Market Day hangs lanterns between the lamp posts.
//   Ember Storm:   cracked cinder mounds with lava pools and dancing flames
//   Aurora Night:  clusters of ice crystals whose tips glow in the aurora's colors
//   Spore Bloom:   giant glowcap mushrooms that sprout and breathe out spores
//   Starfall:      fallen stars hovering over little craters
//   Market Day:    strings of paper lanterns and bunting, market crates with balloons
// (the particles are amb3d.c amb3dEventMotes, the sky is scenery.c skyTownEvent)
// Models are meshed when an event starts (one event's set in memory at a time).
// Plain C, no 3DS headers.
#pragma once
#include <stdbool.h>
#include "cave3d.h"

// Adds this frame's props (town only). eye = the camera, px / pz = the player's feet.
void wx3dBuild(const C3State* s, const float eye[3], float px, float pz);
// A grown prop blocks walking (never one that came up right under you)
bool wx3dSolid(float x, float z);
// The event's cast over the sky / fog color and the outdoor light (strength 0..1)
void wx3dTint(int kind, float strength, float sky[3], float outside[3]);
