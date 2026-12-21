// Tool materials (3D beta): what the crafted pickaxes and drills (and the Wardrobe's
// pickaxe skins) are made of.
//
// Every part of a tool (handle, head, collar, gems, housing, bit...) gets a texture
// tile painted here -- oak grain, twine, hammered copper, polished steel, diamond
// facets, dragon scales, ice, rime, void swirls, frost runes, mushroom flesh, rose
// quartz, star-flecked pearl, nebula clouds, molten cracks -- and a way of taking
// the light (vox3d.h VoxMat: matte, satin, metal, gem, glowing, molten, aurora,
// rainbow sheen). The tiles go into the misc atlas (tex3d.c), so tools still draw
// in the same batch as the miner. Plain C, no 3DS headers.
#pragma once
#include <stdbool.h>
#include <stdint.h>

// The tiles sit in the 256 x 256 misc atlas to the right of and below tex3d.c's 8 x 8 grid
// of 16-px tiles: up to 48 tiles of 32 x 32 texels, 2 texels a voxel (16 x 16 voxels, repeating).
#define TM_ATLAS   256
#define TM_TILE_PX 32

// Paints the tiles into the misc atlas (0xRRGGBBAA, row 0 = top; TM_ATLAS wide) and sets up
// the vox3d material slots. The tiles are made once and copied after that.
void toolmat3dBake(uint32_t* atlas);

// The VoxCol.glow a tool's palette key should get: tool = wardrobe3d.c's model (0..17 the
// crafted tools in main.c PICKS order, 18..28 the Wardrobe pickaxe skins), key 0..11
// (wardrobe3d.c KP(key)). A material slot (2..), or `glow` (0 / 1) for a part with no material.
#define TM_TOOLS 29
int  toolmat3dGlow(int tool, int key, int glow);

