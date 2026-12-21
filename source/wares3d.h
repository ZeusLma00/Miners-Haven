// The Merchant's wares in 3D (drawn on the wagon by places3d.c): voxel potion
// bottles, each world's own brew as the centerpiece, and the Star Shard that
// floats over the Star Exchange barrel. Same brews as itemart.c's pictures.
#pragma once
#include <stdbool.h>

#define WARE_BOTTLES 3          // plain bottle shapes (any liquid)
// A plain bottle standing at x, y, z (its foot), turned by yaw. liquid: 0 .. 5 (WARE_LIQUID colors)
void wareBottle(int shape, int liquid, float x, float y, float z, float yaw, const float light[3]);
extern const unsigned char WARE_LIQUID[6][3];
// The centerpiece: world 1..4 = that world's brew, 0 (Haven) = a crowned Quintuple
void wareBrew(int world, float x, float y, float z, float yaw, const float light[3]);
extern const unsigned char WARE_BREW_RGB[5][3];       // its glow
void wareStar(float x, float y, float z, float yaw, float scale, const float light[3]);     // x, y, z = its middle
