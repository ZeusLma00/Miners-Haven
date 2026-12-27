// Tiny voxel-model kit for the 3D beta (the miner, the pets, the portals).
// Models are small voxel grids painted pixel-for-pixel from the 2D art's
// palettes, greedy-meshed once into quads, then drawn every frame with a
// transform per body part (so arms, legs, wings and tails can move).
// Drawn into the TEX_MISC batch on its plain white tile, colored by vertex
// colors, so no new textures are needed. Plain C, no 3DS headers.
#pragma once
#include <stdbool.h>

typedef struct { unsigned char r, g, b, glow; } VoxCol;   // glow: 1 = lights itself (not dimmed by night / cave),
                                                          // 2.. = a material slot (voxMatSet: the crafted tools)

// One flat rectangle: corner p, w long along axis (a + 1) % 3 and h along (a + 2) % 3, a = dir / 2 the axis it faces.
// Kept small: a figure walks over thousands of these every frame, and an Old 3DS reads memory slowly.
typedef struct { float p[3], w, h; unsigned char col, dir; } VoxQuad;   // dir: 0 +x, 1 -x, 2 +y, 3 -y, 4 +z, 5 -z
void voxCorners(const VoxQuad* q, float p[4][3]);   // its corners, in order

typedef struct { VoxQuad* q; int n, cap; } VoxMesh;

// ---- building: one scratch grid at a time (max VOX_MAX per side) ----
#define VOX_MAX 48
void voxBegin(int w, int h, int d);                       // empty grid
void voxSet(int x, int y, int z, int col);                // col 0 = empty; outside the grid is ignored
int  voxGet(int x, int y, int z);                         // 0 outside the grid
const unsigned char* voxRow(int y, int z);                // the cells of one row (x = 0 ..), for reading the whole grid quickly
void voxBox(int x0, int y0, int z0, int x1, int y1, int z1, int col);     // half-open box
// Halves the grid (w, h, d in/out), for a far-away copy: each 2x2x2 block becomes its most common
// color (empty unless at least 3 of the 8 are filled). Mesh it with twice the scale.
void voxHalve(int* w, int* h, int* d);
// Greedy-meshes the grid and appends the quads to m. Voxel (0,0,0)'s min
// corner lands at (ox, oy, oz); each voxel is `scale` model units. Returns quads added.
int  voxMesh(VoxMesh* m, float ox, float oy, float oz, float scale);
// From now on voxMesh cuts quads at every n model units (n voxels at scale 1, whole-number
// offsets), so a material's repeating tile fits each quad. 0 = off (the default). With a
// palette, only the colors that have a repeating material are cut (the rest merge as before).
void voxMeshCell(int n, const VoxCol* pal);

// ---- transforms: world = m * p + t (m row-major 3x3) ----
typedef struct { float m[9]; float t[3]; } VoxXf;
void voxXfIdent(VoxXf* x);
void voxXfMul(VoxXf* out, const VoxXf* a, const VoxXf* b);   // out = a after b (apply b first)
void voxXfTrans(VoxXf* x, float tx, float ty, float tz);     // x = x * T
void voxXfRotX(VoxXf* x, float a);                           // x = x * Rx(a)
void voxXfRotY(VoxXf* x, float a);
void voxXfRotZ(VoxXf* x, float a);
void voxXfScale(VoxXf* x, float s);
void voxXfApply(const VoxXf* x, const float p[3], float out[3]);

// ---- drawing (into mesh3d.h's TEX_MISC batch) ----
void voxHideFacing(const float n[3]);                     // voxDraw skips faces turned toward n (into a wall); NULL = off
void voxSetBatch(int tex);                                   // batch voxDraw/cubes go into (default TEX_MISC)
void voxTownBatch(int quads);                               // the town's TEX_VOXW, or TEX_MISC when it has no room left for this many quads
void voxFrame(const float camEye[3]);                        // the camera, for back-face culling (call once per frame / view)
// Quads [q0, q1) of m with transform xf. pal[col] colors; light = lighting multiplier
// at the model (c3LightAt), applied to everything that doesn't glow.
void voxDraw(const VoxMesh* m, int q0, int q1, const VoxXf* xf, const VoxCol* pal, const float light[3]);
// A glowing (unlit) cube / quad, for sparks, runes and portal swirls
void voxGlowCube(const float c[3], float half, const float rgb[3]);
void voxGlowQuad(const float p[4][3], const float rgb[3]);
// A cube lit like the models (shade per face)
void voxLitCube(const float c[3], float half, const float rgb[3], const float light[3]);

// ---- materials: the crafted tools' surfaces (toolmat3d.c fills the slots) ----
// A palette color whose glow is a slot (2..VOX_MATS-1) is drawn with that slot's material: a tile of
// the misc atlas (wood grain, hammered copper, gem facets, dragon scales...) tinted to the color, so
// the color stays what the model says, plus the way it takes the light (matte, metal, gem, glowing).
enum { VM_NONE, VM_MATTE, VM_SATIN, VM_METAL, VM_GEM, VM_GLOW, VM_HOT, VM_AURORA, VM_IRID };
typedef struct {
    unsigned char model;        // VM_*: SATIN = oiled wood / leather (a soft sheen), METAL = reflects the room,
                                // GEM = facets flash, GLOW = lights itself and breathes, HOT = lights itself
                                // (dark with glowing veins: molten, nebula), AURORA = glows in drifting colors,
                                // IRID = metal with a rainbow sheen
    unsigned char decal;        // 1: the tile is stretched over each face (eyes, gems, emblems); 0: it repeats, 2 texels a voxel
    unsigned char rot;          // 1: the pattern turned 90 degrees (runs up the tool instead of along it)
    unsigned char shift;        // where the repeat starts, in voxels: 8 on clothes, so the seams (where faces are cut) miss the middle
    float u0, v0, du;           // the tile's top-left corner in the atlas (v = 1 at the top) and its width in uv
    float mu0, mv0, mdu;        // the same tile at 1 texel a voxel (drawn when the tool is small on screen)
    float inv[3], invGray;      // 1 / the tile's average color, brightness: tints it to the palette color
    float sheen, tint;          // reflection strength, and how much the reflection takes the color (0 chrome .. 1 gold)
    float glint, twinkle;       // the glint that sweeps along the tool; facet flashes (gems, star specks)
    float pulse, pulseSpd, pulseLen;   // glowing: how much it breathes, how fast (rad / frame), wave length along the tool (voxels, 0 = all at once)
} VoxMat;
#define VOX_MATS 224
void voxMatSet(int slot, const VoxMat* m);
const VoxMat* voxMatGet(int slot);            // NULL if the slot is empty
// The tool being drawn right now (actors3d.c sets it round a figure's tool; NULL = a still tool, e.g. the Shop racks)
typedef struct {
    float time;                         // frames (glows, twinkles)
    float sweepDir[3], sweepPos, sweepW;    // the glint: a band across the tool at sweepPos along sweepDir (model voxels); sweepW 0 = none
    int   detail;                       // the most detail allowed (voxDraw picks it by size on screen): 2 = sharp
                                        // tiles + shine per corner, 1 = soft tiles + shine per face, 0 = plain colors
    bool  faceShine;                    // shine per face even up close (whole outfits: hundreds of small faces)
} VoxMatFx;
void voxMatFx(const VoxMatFx* fx);

// A model that floats and turns on the spot: bake its quads [q0, q1) with xf round (0, 0, 0) into out
// (returns how many), then draw them every frame at `at`, turned by yaw. Light from under it fades out
// on the way up. Costs little more than a still model: faces turned away are skipped before any of it.
typedef struct { float p[4][3]; float n[3], d, shade; unsigned char col; } VoxWQ;
int  voxBakeWorld(const VoxMesh* m, int q0, int q1, const VoxXf* xf, VoxWQ* out);
typedef struct { float at[3], yaw; float under[3], underH; } VoxSpin;   // under: that light's color, underH: how high it reaches (0 = none)
void voxDrawSpin(const VoxWQ* q, int n, const VoxCol* pal, const float light[3], const VoxSpin* s);
