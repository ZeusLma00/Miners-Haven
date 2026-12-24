// The plaza floors: one of a kind for every world, instead of the same cobbles in five colors.
//   Haven      a village square: honey sandstone, a herringbone lane, flower beds, a compass sun with a laurel wreath
//   Crimson    a forge floor: basalt columns with lava in the cracks, a lane of dragon scales, the dragon's eye
//   Frost      slabs of lake ice, a log boardwalk, knitted Nordic bands, a snowflake ringed with runes
//   Fungal     log slices in moss, stepping stones with glowing spirals, the old stump in its fairy ring
//   Celestial  marble with gold inlay, a lane of night sky, the great orrery
//
// Everything lies flat (or nearly: small things grow and stand along the border) and is baked into mesh3d's
// static town layer, so it costs no CPU time per frame. The pictures are one sheet a world (TEX_PLAZA,
// plaza3d_tex.c). Its alpha says how a pixel shines: PZ_GLOW pixels are drawn a second time with their own
// light (class 1 of the static layer), so lava, runes and stars light up at night. Plain C, no 3DS headers.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "cave3d.h"

#define PLAZA_W 512               // the sheet, row 0 = top; 64 pixels = 3 world units
#define PLAZA_H 256
#define PLAZA_MIPS 2              // smaller copies for far away: every piece starts on a multiple of 32
#define PLAZA_LOD_BIAS (-0.8f)    // how early they take over (seen at a slant the GPU would switch too soon)
enum { PZ_CLEAR = 0, PZ_SOLID = 0xA0, PZ_GLOW = 0xFF };      // alpha (gfx3d.c drawStatic doubles PZ_SOLID)

// The pieces, all seen from above with north up
enum {
    PZ_MEDAL,                     // the middle of the plaza, 12 x 12 units
    PZ_FIELD,                     // the paving, repeats every 6 units both ways
    PZ_LANE,                      // the way to the cave, 3 wide, repeats every 6, runs north - south
    PZ_PATH,                      // the paths to the doors, the same size, clear outside its ragged sides
    PZ_EDGE,                      // the border, 1.5 wide, repeats every 6; its outside is up
    PZ_RILL,                      // the band inside it, the same size
    PZ_CORNER,                    // 3 x 3, the outside at the top left
    PZ_GATE,                      // a path where it crosses the border, 3 wide, 1.5 long
    PZ_PLATE0, PZ_PLATE1, PZ_PLATE2, PZ_PLATE3,     // 3 x 3 pictures
    NUM_PZ
};
typedef struct { short x, y, w, h; } PzRect;
extern const PzRect PZ[NUM_PZ];

// Paints the world's sheet (PLAZA_W x PLAZA_H, 0xRRGGBBAA). grass = the world's ground, plain and sunlit.
void plaza3dPaint(int world, const uint8_t grass[3], const uint8_t grassLit[3], uint32_t* pix);
void plaza3dHalf(const uint32_t* from, int w, int h, uint32_t* to);      // the next smaller copy

// When the world changes: paints the sheet, notes what glows and builds what stands along the border
void plaza3dBake(int world, const uint8_t grass[3], const uint8_t grassLit[3], uint32_t* pix);
void plaza3dBuildStatic(const C3State* s);                    // while the static town layer is baked
// What stands along the border (plaza3d_rim.c): the two above call these
void plaza3dRimBake(int world, const uint8_t grass[3], const uint8_t grassLit[3]);
void plaza3dRimBuild(void);
void plaza3dPath(float x0, float z0, float x1, float z1, float y);   // one path in the world's style (the Pet Corner's): runs along its longer side
float plaza3dGlow(int frame);                                 // how brightly what glows shines now (it breathes slowly)
