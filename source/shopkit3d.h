// The Shop rooms' building kit: textured voxel props, walls, floors and beams with their
// light and corner shadows worked out per corner, once. shoprooms3d.c builds a room with it
// into a mesh3d MeshLayer, so all of this costs nothing while you walk around in there.
//
// A prop: skBegin(w, h, d) starts a voxel grid (1 voxel = 1/28 unit, like the Wardrobe's
// miners; y up, +z = its front), skInk... picks materials, the shapes fill it, skPut stands it
// in the room. Plain C, no 3DS headers.
#pragma once
#include <stdbool.h>
#include <stdint.h>

#define SK_V   (1.0f / 28.0f)          // a voxel
#define SK_TEX 256                     // the atlas is 256 x 256

// ---- the atlas (shoptex3d.c): 32 x 32 tiles, 2 texels a voxel ----
// Most are gray and take the ink's color; (c) ones bring their own: use white-ish inks on those.
enum {
    SK_FLAT, SK_GRIT, SK_WOOD, SK_PLANK, SK_BARK, SK_IRON, SK_BRASS, SK_LEATHER,
    SK_CLOTH, SK_KNIT, SK_FUR, SK_ROPE, SK_PAPER, SK_GLASS, SK_BRICK, SK_BLOCK,
    SK_MARBLE, SK_LEAF, SK_MOSS, SK_CRYSTAL, SK_BOOKS /*c*/, SK_BOOKS2 /*c*/, SK_COINS /*c*/, SK_COALS /*c*/,
    SK_ORE, SK_TINS /*c*/, SK_GILL, SK_CAP, SK_SNOW, SK_ICE, SK_STARS /*c*/, SK_FILIGREE,
    SK_PLASTER, SK_WICKER, SK_SLAB, SK_COBBLE, SK_PARQUET, SK_DRAWER, SK_FLOWERS /*c*/, SK_CHECK,
    SK_TILES
};
#define SK_ROT  0x40                   // add to a tile: turned 90 degrees (grain running up)
#define SK_GLOWS 0x80                  // add to a tile: lights itself
// Pictures painted for each world (all in their own colors)
enum { SKD_RUG, SKD_BANNER, SKD_BANNER2, SKD_PIC1, SKD_PIC2, SKD_PIC3, SKD_PIC4, SKD_FRIEZE, SKD_FRIEZE2, SKD_PICS };
void skTilesInit(void);                                    // paints the tiles, once (while the game starts: it takes a moment)
void skTilesPaint(int world);                              // paints the world's pictures below them (skOpen calls it when the world changed)
const uint32_t* skTexPixels(void);                         // 0xRRGGBBAA, row 0 = top; NULL before skTilesInit
const uint32_t* skTexFresh(void);                          // the same, only while it waits to be uploaded...
void skTexDone(void);                                      // ...uploaded
void skTileAvg(int tile, float rgb[3]);
void skPicRect(int pic, int* x, int* y, int* w, int* h);   // in texels, from the top left

// ---- building a room ----
typedef void (*SkLight)(const float p[3], const float n[3], float out[3]);   // light on a surface facing n
bool skOpen(int world, SkLight light);                     // false: out of memory
void skClose(void);
// A whole room takes the console about half a second, so it's built a bit per frame: skSlice, then run
// all of the room's code again; whatever was built before `from`, or comes after `quads` more, is skipped.
void skSlice(int from, int quads);
bool skNext(void);                                         // one more thing to build (each prop, beam, wall... calls it): false = not in this slice
int  skSliceEnd(void);                                     // where the next slice starts; 0 = that was all of it

// ---- props ----
void skBegin(int w, int h, int d);                         // up to 48 each way
int  skInk(int lo, int hi, int tile);                      // 0xRRGGBB at the bottom and the top of the grid
int  skTint(int rgb, int tile);                            // the same, shaded by itself
void skBox(int x0, int y0, int z0, int x1, int y1, int z1, int ink);        // half open; ink 0 carves
void skTubeY(float cx, float cz, float r0, float r1, int y0, int y1, int ink);   // round, radius r0 at y0 .. r1 at y1
void skTubeX(float cy, float cz, float r0, float r1, int x0, int x1, int ink);
void skTubeZ(float cx, float cy, float r0, float r1, int z0, int z1, int ink);
void skBall(float cx, float cy, float cz, float rx, float ry, float rz, int ink);
void skLine(float x0, float y0, float z0, float x1, float y1, float z1, float r, int ink);  // a rod
void skSwap(int from, int to, int percent, int seed);      // sprinkles `to` over `from`
void skTilt(float rx, float rz);                           // leans the next skPut (radians, about its foot)
void skPut(float x, float y, float z, float yaw, float scale);   // middle of the grid's foot at x, y, z; yaw 0 faces +z, PI/2 faces +x
void skPutAt(float x, float y, float z, float yaw, float scale, float ox, float oy, float oz);   // voxel (ox, oy, oz) there instead

// ---- the shell (tile = its size in units) ----
enum { SK_BACK, SK_FRONT, SK_WEST, SK_EAST };              // the walls: z = Z0, z = Z1, x = X0, x = X1
void skWall(int side, float u0, float u1, float y0, float y1, float out, int tile, int lo, int hi, float size);  // u = x or z; out = how far it stands off the wall
void skFloor(float x0, float z0, float x1, float z1, float y, int tile, int rgb, float size);
void skCeil(float x0, float z0, float x1, float z1, float y, int tile, int rgb, float size);
void skShade(float x0, float z0, float x1, float z1, float reach);   // before skFloor: a prop stands here, darken the floor round it
void skBeam(float x0, float y0, float z0, float x1, float y1, float z1, int tile, int lo, int hi, float size);  // a box in world units, grain along it
void skPic(int pic, const float o[3], const float U[3], const float V[3], float bright);   // a picture: top left corner, right edge, down edge; bright > 0: lit by itself
void skWallPic(int pic, int side, float u, float y, float w, float h, float out);          // centered at u, y on a wall
void skRug(int pic, float x0, float z0, float x1, float z1);
int  skQuads(void);                                        // so far in this room
