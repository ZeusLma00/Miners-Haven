// Boss floors in 3D (the beta). Every 25th floor's giant boss ore, drawn
// like the 2D one (cavefx.c drawBossOre): a beveled chunk of rock packed with
// crystals of its ore that glint and twinkle, a pulsing glow in the ore's
// color, cracks that spread as it loses health, and a white flash + shake on
// every hit. It fills the middle of the floor's chunk (8 wide, 3 tall, 3 deep)
// so you can walk right up to it and around its sides.
//
// The Boss Gong: when the boss clock runs out you're knocked back to the floor
// before it. The gong then stands against the left wall in front of the floor
// you dig, glowing. Ring it (A) to fight the boss again whenever you're ready
// (in co-op both of you ring it, like rebirthing).
// Plain C, no 3DS headers: drawn into the TEX_MISC batch through c3parts.h.
#pragma once
#include <stdbool.h>
#include "cave3d.h"

// From cave3d.c c3Build, while the current floor is in view
void boss3dBuild(const C3State* s);                         // the giant ore (when s->bossActive)
void boss3dBuildGong(const C3State* s);                     // the gong (when s->bossGong)
// Where the gong stands (feet, middle of its frame). False when it isn't out.
bool boss3dGongPos(const C3State* s, float* x, float* z);
bool boss3dGongSolid(const C3State* s, float x, float z);   // its frame blocks walking
// The middle of the boss's front face (for names, hit sparks)
void boss3dFront(const C3State* s, float out[3]);
