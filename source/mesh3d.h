// 3D vertex batches, rebuilt every frame by cave3d.c and drawn by gfx3d.c
// (or by the PC preview's software rasterizer). Plain C, no 3DS headers.
#pragma once
#include <stdbool.h>
#include <stdint.h>

// One vertex = what the vertex shader (world3d.v.pica) reads:
// v0 = position, v1 = texcoord, v2 = color (r, g, b) lighting multiplier.
typedef struct { float x, y, z, u, v, r, g, b; } Vtx3;

// Textures. Each batch is one draw call.
enum {
    TEX_ORES,        // blockart.c atlas: ore blocks, cracks, mine back walls (clamped)
    TEX_FACADE,      // facades.c atlas: buildings, boards, trees, pets, miner (alpha-tested)
    TEX_SKYLINE,     // same atlas, drawn without fog (the mountain panorama)
    TEX_GRASS, TEX_PATH, TEX_ROCK, TEX_PLANK, TEX_WATER, TEX_DARKWOOD,   // tex3d.c, repeating
    TEX_MISC,        // tex3d.c misc atlas (chests, lanterns, rails, particles, signs)
    TEX_BOARD,       // boards3d.c: the writing on the Stats + Quest Boards and shop signs (painted on the CPU)
    TEX_WALL, TEX_STONE, TEX_ROOF,   // tex3d.c, repeating: building outsides (plaster + timber, dressed stone, slates)
    TEX_PLAZA,       // plaza3d.c: the plaza floor (its alpha: plaza3d.h PZ_*)
    TEX_VOXW,        // deco3d.c voxel town models (props, trees, lamps): drawn with the TEX_MISC texture
    TEX_BLDG,        // bldg3d.c: the town's buildings (their own 256 x 256 atlas, one per world)
    TEX_GATE,        // entrance3d.c atlas: the world's cave entrance
    TEX_SHOP,        // shopkit3d.c atlas: the Shop rooms' materials, rugs and pictures (only drawn from a MeshLayer)
    TEX_GLOW,        // soft round halos (the lamp posts at night): drawn last, added on top, never into the depth
    NUM_TEX3
};

#define MESH_MAX_QUADS 10240         // biggest batch (indices are u16: 4 vertices per quad, so at most 16383)
extern const int MESH_CAP[NUM_TEX3];  // quads each batch can hold

typedef struct { Vtx3* v; int n; } Batch3;

void    meshInit(void);              // allocates the CPU-side arrays
// gfx3d.c's two GPU vertex buffer sets: meshReset then switches sets every frame and the
// batches are built right where the GPU reads them (meshBatch = the last built set).
void    meshSetBuffers(Vtx3* const a[NUM_TEX3], Vtx3* const b[NUM_TEX3]);
void    meshReset(void);             // empty every batch (start of a frame)
// Where the batches' z = 0 is in the world, from the next meshReset on. The GPU's vertex math only has 16 bits
// of mantissa: 100 floors down (z = -700) it can only place a corner to a third of a voxel, so models shook
// and came apart while you walked. Builders keep working in world coordinates; whoever writes vertices
// takes meshOriginZ() off their z (0 while recording or baking, which stay in world coordinates).
void    meshSetOriginZ(float z);
float   meshOriginZ(void);
unsigned meshBuildId(void);          // goes up by one at every meshReset
// View culling: after meshSetView, quads wholly outside the camera's view are dropped
// (meshQuad/meshQuadC skip them; builders can ask meshHidden before lighting a quad).
void    meshSetView(const float eye[3], float yaw, float pitch, float fovyDeg, float aspect);
void    meshNoView(void);
bool    meshHidden(const float p[4][3]);
int     meshBoxView(float x0, float y0, float z0, float x1, float y1, float z1);  // 0 off, 1 all on, 2 partly
void    meshSetFar(float dist);           // after meshSetView: also hide what's further in front than this (lost in the fog)
int     meshPointCode(const float p[3]);   // quad hidden = the codes of its 4 corners share a bit
void    meshViewSkip(bool skip);
// Which faces of an axis-aligned box can be seen: bit 0 +z, 1 -z, 2 +x, 3 -x, 4 +y, 5 -y (0 = box off screen).
// closed: the box has a bottom face. All 63 while recording geometry or from inside the box.
int     meshBoxSides(float x0, float y0, float z0, float x1, float y1, float z1, bool closed);
// From outside the cave: also drop what can't be seen through the hole x0..x1, y0..y1 at depth z
// (only while set; call after meshSetView, and meshNoPortal when done)
void    meshSetPortal(float z, float x0, float x1, float y0, float y1);
bool    meshPortalRange(float z, float* x0, float* x1, float* y0, float* y1);  // see mesh3d.c
void    meshNoPortal(void);     // true: stop testing quads (box was all on screen); false: test again
Batch3* meshBatch(int tex);
int     meshQuadCount(int tex);

// A quad: p[4] corners in order (any winding, culling is off), uv per corner,
// one color for all corners or per-corner colors.
void meshQuad(int tex, const float p[4][3], const float uv[4][2], const float c[3]);
void meshQuadC(int tex, const float p[4][3], const float uv[4][2], const float c[4][3]);
void meshQuadSeen(int tex, const float p[4][3], const float uv[4][2], const float c[4][3]);   // already passed meshHidden
int  meshRun(int tex, Vtx3** v);          // many quads at once: write them at *v (4 vertices each, no more than the return value)...
void meshRunEnd(int tex, int quads);      // ...then say how many there are

// ---- Recorded geometry: build something once, then copy it into the batches every frame ----
// meshRecBegin turns view culling off (everything is kept) and marks where each batch is;
// meshRecEnd moves what was built since into r (cut into small chunks, each with its box;
// the batches are put back as they were) and turns culling back on. meshRecPlay appends r's chunks that are in view.
typedef struct { int tex, first, quads; float box[6]; } MeshRecChunk;
typedef struct { Vtx3* v; int quads, capQuads; MeshRecChunk* ch; int nCh, capCh; } MeshRec;
void meshRecBegin(void);
void meshRecEnd(MeshRec* r);
void meshRecPlay(const MeshRec* r);
void meshRecFree(MeshRec* r);
bool meshAllSides(void);   // recording or baking: keep faces turned away from the eye too

// ---- Lamps: the town's lamp posts light what's round them at night ----
// A lamp's color x how strongly it reaches a point (0..1) is added to the outdoor light there. The static
// town and the placed models carry the reach with each vertex (VtxS.c[3]), so the GPU lights them and
// the lamps can come on slowly without building anything again. What moves asks meshLampAdd.
#define MESH_LAMPS 16
void  meshLampsSet(const float (*at)[3], int n);          // where the lights are (only what's baked after this sees them)
void  meshLampsLight(const float rgb[3]);                  // this frame's color x strength (all 0 = off, by day)
bool  meshLampsOn(void);
const float* meshLampsColor(void);
float meshLampReach(const float p[3], const float n[3]);   // n: the way the face looks, NULL = none
void  meshLampAdd(const float p[3], float light[3]);       // adds the lamps' light at p (nothing while baking)

// One vertex of what's baked: colors in bytes (128 = 1.0), c[3] = how much lamp light gets there (255 = all)
typedef struct { float x, y, z, u, v; unsigned char c[4]; } VtxS;

// ---- Room layers: a room's still geometry, kept in GPU memory ----
// meshLayerBegin captures every quad built from then on (no limit per batch, nothing culled);
// meshLayerEnd sorts them by texture and place into L and hands them to the GPU. meshLayerShow(L) then
// draws what's in view this frame without the CPU touching a single vertex, however much there is.
// Every byte of a vertex must belong to an attribute the GPU is told about (w and a are never used, but they're loaded):
// a real 3DS freezes when the attributes add up to less than the stride. Emulators don't show it.
typedef struct { int16_t x, y, z, w, u, v; uint8_t r, g, b, a; } RoomVtx;   // half a Vtx3: whole steps of...
#define ROOMV_POS (1.0f / 1024.0f)            // ...a unit (reaches 32 units from oz)
#define ROOMV_UV  (1.0f / 16384.0f)           // ...a texture
#define ROOMV_RGB (2.0f / 255.0f)             // ...the light
typedef struct {
    RoomVtx* v; int quads, cap, reserved;                 // z is stored from oz on (see meshSetOriginZ)
    MeshRecChunk* ch; int nCh, capCh;
    float oz;
} MeshLayer;
typedef struct { const RoomVtx* v; int tex, first, count; float oz; } MeshLayerRun;    // quads [first, first + count) of v
void meshLayerBegin(float oz, bool more);    // z is kept from oz on (the room's middle); more: go on after a meshLayerPause
void meshLayerPause(void);                   // half done: back to building the frame
bool meshLayerEnd(MeshLayer* L);             // false: no GPU memory left
void meshLayerReserve(MeshLayer* L, int quads);   // at the start of the game: its memory, so there's always some
void meshLayerShow(const MeshLayer* L);      // while building a frame
int  meshLayerRuns(const MeshLayerRun** r);  // what the last built frame shows
void meshLayerVertex(const RoomVtx* s, float oz, Vtx3* out);
void meshLayerFlushed(void (*flush)(const void* p, unsigned bytes));   // calls flush for layers baked since the last call

// ---- Static layer: town geometry that never moves, baked once and drawn every frame ----
// The town is cut into MESH_ST_CELL x MESH_ST_CELL cells; each frame only the cells in view are
// drawn (no per-quad work on the CPU). The bake builds everything twice (meshStaticBegin(1) with
// the outdoor light at full, meshStaticBegin(2) at half): quads whose color didn't change glow on
// their own (class 1), the rest (class 0) are stored at full light and the GPU multiplies them by
// the outdoor light, so day/night never needs a new bake.
#define MESH_ST_X0   (-72.0f)
#define MESH_ST_Z0   (-72.0f)
#define MESH_ST_CELL 8.0f            // (12 drew an eighth more that was off screen)
#define MESH_ST_NX   18
#define MESH_ST_NZ   21
#define MESH_ST_CELLS (MESH_ST_NX * MESH_ST_NZ)
// always / only close by (full-detail models) / only far / the same two for the finest voxels, nearer by (MESH_ST_FINE)
enum { MESH_ST_ALL, MESH_ST_NEAR, MESH_ST_FAR, MESH_ST_NEAR_F, MESH_ST_FAR_F, MESH_ST_LODS };
#define MESH_ST_FINE 15.0f           // a halved 1/28 voxel is one pixel from here on
void meshStaticSetAlloc(void* (*alloc)(unsigned bytes), void (*fr)(void* p));   // GPU memory (default malloc)
void meshStaticBegin(int pass);      // 1 = full light, 2 = half light: meshQuad* now go to the bake
void meshStaticEnd(void);            // end of a pass (the passes may be in different frames)
void meshStaticLod(int lod);         // which MESH_ST_* the next quads are
bool meshStaticCapturing(void);
// meshQuadC for closed models in the static layer: n = the way the face looks. The lamps need it, and faces
// that all look away from the camera aren't drawn (so not for sheets you can see from behind). Corners go either way round
void meshQuadOut(int tex, const float p[4][3], const float uv[4][2], const float c[4][3], const float n[3]);
bool meshStaticFinish(void);         // sort + store the bake (false: passes differed or no memory; frees what was collected)
void meshStaticDrop(void);
int  meshStaticQuads(void);
bool meshStaticSettled(void);        // the bake before this one is out of memory again (it stays 3 frames: the GPU may be reading it)
int  meshStaticCellOf(float x, float z);
// Per frame, after meshSetView: which cells are seen (on = draw the layer at all this frame)
void meshStaticFrame(bool on, const float eye[3], float nearDist, const float outside[3]);
void meshStaticLight(float out[3]);  // the outdoor light class-0 quads are multiplied by (this frame)
bool meshStaticOn(void);
void meshStaticBuffer(VtxS** v, int* quads, unsigned* version);
// Runs of quads to draw for (tex, class): first/count in quads into the static buffer
#define MESH_RUNS 512                // plenty for one call
int  meshStaticRuns(int tex, int cls, int* first, int* count, int maxRuns);

// ---- Placed models: the town's trees, props and lamp posts (deco3d.c, celdeco3d.c) ----
// Baked once per world into GPU memory; each frame only says which are in view. Faces are kept by how
// they take the light (kind: the light of each is set per frame, so night and pulsing cost nothing) and
// by when they show. Kind 0 is lit by the outdoors and the lamps.
#define MESH_MK_LIT   0
#define MESH_MK_GLOW  3
#define MESH_MK_KINDS 8
enum { MESH_MW_ALWAYS, MESH_MW_DAY, MESH_MW_NIGHT, MESH_MW_NEAR, MESH_MW_FAR, MESH_MW_NUM };
#define MESH_MODELS   96
void meshModelsBegin(void);
bool meshModel(const float box[6], float farDist);         // the next faces are this model's (false: no room)
void meshModelQuad(int kind, int when, const float p[4][3], const float uv[4][2], const float c[4][3], const float n[3]);
bool meshModelsEnd(void);                                  // false: no GPU memory for them
bool meshModelsRoom(void);                                 // after that: would they fit now?
bool meshModelsDrop(void);                                 // stop drawing them; true once their memory is free again (ask each frame)
void meshModelsFrame(bool on, const float eye[3], bool night);     // after meshSetView
void meshModelsLight(int kind, const float rgb[3]);
const float* meshModelsLightOf(int kind);
void meshModelsBuffer(VtxS** v, int* quads, unsigned* version);
int  meshModelsRuns(int kind, int* first, int* count, int maxRuns);
