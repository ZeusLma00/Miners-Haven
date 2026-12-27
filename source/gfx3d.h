// 3DS GPU side of the 3D beta: the vertex shader (world3d.v.pica), the
// textures (ore atlas from blockart.c, facade atlas from facades.c, the
// procedural tex3d.c textures) and drawing cave3d.c's batches, in stereo 3D
// when the 3D slider is up. Mixes with citro2d: draw the 2D sky first, then
// the 3D world, then the 2D HUD on top.
#pragma once
#include <3ds.h>
#include <citro3d.h>
#include <citro2d.h>
#include "cave3d.h"
#include "facades.h"

typedef struct {
    int  world;
    int  look[4];
    int  partnerLook[4];
    const bool* trophies;
    int  nTrophies;
    unsigned char chestWood[5][3], chestTrim[5][3];
} Gfx3dLook;

void gfx3dInit(void);                         // after C3D_Init / C2D_Init / blockArtInit
void gfx3dExit(void);
// (Re)bakes the facade art and town textures when the world / miner look / trophies change.
// Cheap to call every frame: it only works when something changed.
void gfx3dSetLook(const Gfx3dLook* look);
const FacRect* gfx3dFacRects(void);

// Per frame (after C3D_FrameBegin): copy cave3d's batches to the GPU once...
void gfx3dUpload(void);
// ...then per eye: the 2D sky (citro2d, call after C2D_SceneBegin), then the world.
void gfx3dDrawSky(const C3Camera* cam, int frame);
u32  gfx3dSkyClear(const C3Camera* cam);     // the color to clear the screen to, right before gfx3dDrawSkyEye
void gfx3dDrawSkyEye(const C3Camera* cam, int frame, float iod);   // same, shifted for one eye (stereo)
// Draws the world; leaves citro2d ready for the HUD (C2D_Prepare + no depth test).
// iod: eye offset (-slider/3 for the left eye, +slider/3 for the right, 0 = no 3D).
// hook (may be NULL): called between the opaque world and the see-through water
// (stage 0) and after the water (stage 1), for the fishing scene.
typedef void (*Gfx3dHook)(int stage, const C3D_Mtx* proj, const C3D_Mtx* view);
void gfx3dDrawWorld(const C3Camera* cam, float iod, Gfx3dHook hook);
void gfx3dHookOriginZ(float z);        // in a hook: the vertices' z = 0 is here in the world (keeps the GPU's numbers small)

// World point -> top screen pixel (no 3D offset). False if behind the camera / off screen.
bool gfx3dProject(const C3Camera* cam, const float p[3], float* sx, float* sy);
// Same, for one eye of the stereo pair (iod as for gfx3dDrawWorld)
bool gfx3dProjectEye(const C3Camera* cam, const float p[3], float iod, float* sx, float* sy);
bool gfx3dReady(void);                        // gfx3dInit worked (shader + textures)
// citro2d after anything else touched the GPU state: rebind it, 2D draws in order (no depth)
void gfx3dRestore2D(void);
// Settings > Brightness (50..150) and Color (0 = black and white .. 200 = extra vivid) for one finished
// screen, just before C3D_FrameEnd. 100 and 100 = returns at once, no cost.
void gfx3dGrade(C3D_RenderTarget* t, int bright, int color);
// TEX_BOARD (the Stats/Quest Board writing, shop signs): w x h 0xRRGGBBAA pixels, row 0 = top,
// painted by boards3d.c; rows [y0, y1) changed. Uploaded at the next gfx3dUpload (the first upload
// sends every row); pix must stay valid until then.
void gfx3dSetBoardTex(const uint32_t* pix, int w, int h, int x0, int x1, int y0, int y1);
