// The Big Job's post (V1.7, idea 3): a carved notice post between the Quest Board and the
// Stats Board that carries this week's contract (boards3d.c BOARD_BIGJOB). A Star Shard
// crystal turns over its roof and lights up when the job is ready to claim. Plain C.
#pragma once
#include "cave3d.h"

#define BIGJOB_X  (-5.5f)
#define BIGJOB_Z  37.2f        // faces the plaza (-z), in line with the boards on either side

void bigJob3dBuildStatic(const C3State* s);          // the post itself: baked into the static town layer
void bigJob3dBuildDynamic(const C3State* s);         // the poster, the crystal, the lanterns' glow
bool bigJob3dSolid(float x, float z);
bool bigJob3dKeepClear(float x, float z);            // no grass, bushes or pebbles here
#ifdef DECO_STATS
void bigJob3dStats(void);
#endif
