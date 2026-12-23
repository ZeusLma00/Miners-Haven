// The Celestial World's town decorations (deco3d.c draws every other world's):
//   shrine     a carved altar with a crystal hovering over it, a gold ring and two moons going round it
//   lantern    a crescent moon on a post with a star hanging from its horn
//   geode      a meteorite split open, crystals growing inside
//   trees      great crystal clusters, starlight trees (cloudy crowns with hanging stars), small clusters
//   bush       a moonpetal bush, and the world's own lamp posts
// Each model is a few small voxel grids, every one with its own turn and tilt, so crystals can lean
// and moons can orbit. Voxels are about as fine as the Wardrobe characters', and the surfaces are
// textured (tiles in the misc atlas), shaded per corner (a color running along the crystal, darker
// where two parts meet), so the detail doesn't cost more quads. Plain C, no 3DS headers.
#pragma once
#include <stdbool.h>
#include <stdint.h>

// Paints this file's tiles into the misc atlas (tex3d.c TX_MISC, 256 wide, row 0 = top): the 128 x 64
// block at (0, 64), which nothing else uses.
void celDecoTiles(uint32_t* atlas);
// Paints the plaza medallion (n x n, 0xRRGGBBAA): the moon's phases round a star chart.
void celDecoMedallion(uint32_t* pix, int n);
// Builds the models (once; they never change).
void celDecoBake(void);
// This frame's camera, light and clock. Call before celDecoDraw.
void celDecoBegin(const float eye[3], const float light[3], bool night, int frame);
// The model's size (world units): half its width, its height, for the view test. model = deco3d.h DECO_*.
void celDecoSize(int model, float* half, float* height);
// Puts one's parts that stand still into mesh3d.h's placed models. True if others move: celDecoDraw those every frame.
bool celDecoStatic(int model, float x, float y, float z, float scale, float yaw, int lod);
// Draws the parts that move into voxel batch `tex`. lod 0 = everything, 1 / 2 = the simpler copies (Low detail).
void celDecoDraw(int tex, int model, float x, float y, float z, float scale, float yaw, int lod);
