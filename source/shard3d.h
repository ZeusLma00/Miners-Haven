// The Star Shard: a piece of a fallen star. One cut crystal, the same everywhere you meet one: on the
// Merchant's Star Exchange barrel (places3d.c), over the Big Job's post (bigjob3d.c) and on the Star Altar
// (room3d.c). Long point down, violet facets round a heart of gold, chips of it circling.
// Its pictures have the same shape: UI_IC_SHARD + UI_IC_SHARD_S (tools/ui_icons.py), IT_SHARD (itemart.c),
// the boards' starShape (boards3d.c).
#pragma once
#include <stdbool.h>

// Where the facets go: a mesh batch, with one color per corner (a triangle repeats its last corner)
typedef void (*ShardEmit)(const float p[4][3], const float c[4][3]);
typedef struct {
    float x, y, z;              // its middle
    float size;                 // from the middle to the top point; the bottom one is SHARD_LOW times as far
    float yaw;                  // how far it has turned; 0 = its star faces the eye
    int   chips;                // 0 .. 4 splinters circling it
    float time;                 // moves the chips (frames)
    float glow;                 // 0 = lit by light only .. 1 = shines by itself
    const float* light;         // r, g, b where it stands
    const float* eye;           // facets turned away from here are left out
} Shard3d;
#define SHARD_LOW 1.28f
void shard3dDraw(const Shard3d* s, ShardEmit emit);       // at most 32 quads, about 20 with 3 chips
