// 3DS GPU drawing for the 3D Rebirth Room. See room3d_gpu.h.
//
// gfx3dDrawWorld calls the hook (stage 0) right after the town batches, with
// its shader, attribute layout, uniforms, fog and texture combiners still
// bound, so this only binds the room atlas and draws: the walls/floor/pillars
// (uploaded once, they never move), this frame's moving parts, then smoke and
// the glows added on top, both without writing depth. During the rebirth blast
// the walls are drawn a second time, added, with the fire's light in their vertex
// colors. gfx3dDrawWorld rebinds its state after.
#include <3ds.h>
#include <string.h>
#include <stdlib.h>
#include "room3d.h"
#include "room3d_gpu.h"
#include "gfx3d.h"

static C3D_Tex tex;
static Vtx3*  vStatic;                 // walls, floor, pillars, dais (rebuilt only when r3StaticVersion changes)
static int    nStatic, staticVer = -1;
static Vtx3*  vLight;                  // the rebirth blast's light on them (only there during the blast)
static int    nLight, lightIdle;
static Vtx3*  vbo[2][R3B_NUM];         // DYNAMIC, SMOKE and GLOW, double-buffered (the GPU may still read last frame's)
static int    vcount[R3B_NUM];
static u16*   ibo;
static int    cur;
static bool   ready;

static int capOf(int b) {
    return b == R3B_STATIC ? R3_CAP_STATIC : b == R3B_DYNAMIC ? R3_CAP_DYNAMIC : b == R3B_SMOKE ? R3_CAP_SMOKE : R3_CAP_GLOW;
}

void room3dGpuInit(void) {
    uint32_t* pix = (uint32_t*)malloc(sizeof(uint32_t) * R3_ATLAS * R3_ATLAS);
    if (!pix) return;
    r3TexBake(pix);
    if (!C3D_TexInit(&tex, R3_ATLAS, R3_ATLAS, GPU_RGBA8)) { free(pix); return; }
    C3D_TexSetFilter(&tex, GPU_NEAREST, GPU_NEAREST);
    C3D_TexSetWrap(&tex, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);
    u32* dst = (u32*)tex.data;                         // 8x8 tiles, Morton order inside (as gfx3d.c)
    for (int y = 0; y < R3_ATLAS; y++)
        for (int x = 0; x < R3_ATLAS; x++) {
            u32 tile = ((y >> 3) * (R3_ATLAS >> 3) + (x >> 3)) << 6;
            u32 m = (x & 1) | ((y & 1) << 1) | ((x & 2) << 1) | ((y & 2) << 2) | ((x & 4) << 2) | ((y & 4) << 3);
            dst[tile + m] = pix[y * R3_ATLAS + x];
        }
    C3D_TexFlush(&tex);
    free(pix);

    int maxCap = R3_CAP_STATIC;
    ibo = (u16*)linearAlloc(sizeof(u16) * 6 * maxCap);
    vStatic = (Vtx3*)linearAlloc(sizeof(Vtx3) * 4 * R3_CAP_STATIC);
    for (int s = 0; s < 2; s++)
        for (int b = R3B_DYNAMIC; b < R3B_NUM; b++) vbo[s][b] = (Vtx3*)linearAlloc(sizeof(Vtx3) * 4 * capOf(b));
    if (!ibo || !vStatic) return;
    for (int s = 0; s < 2; s++)
        for (int b = R3B_DYNAMIC; b < R3B_NUM; b++) if (!vbo[s][b]) return;
    for (int q = 0; q < maxCap; q++) {
        u16 b = (u16)(q * 4);
        u16* i = &ibo[q * 6];
        i[0] = b; i[1] = b + 1; i[2] = b + 2; i[3] = b; i[4] = b + 2; i[5] = b + 3;
    }
    ready = true;
}

void room3dGpuExit(void) {
    if (tex.data) C3D_TexDelete(&tex);
    if (ibo) linearFree(ibo);
    if (vStatic) linearFree(vStatic);
    if (vLight) linearFree(vLight);
    for (int s = 0; s < 2; s++)
        for (int b = R3B_DYNAMIC; b < R3B_NUM; b++) if (vbo[s][b]) linearFree(vbo[s][b]);
    ibo = NULL; vStatic = NULL; vLight = NULL; nLight = 0; memset(vbo, 0, sizeof vbo);
    ready = false;
}

void room3dGpuUpload(void) {
    if (!ready) return;
    if (r3StaticVersion() != staticVer) {               // the room never moves: copy it once
        Batch3* b = r3Batch(R3B_STATIC);
        nStatic = b->n;
        if (nStatic > 0) memcpy(vStatic, b->v, sizeof(Vtx3) * nStatic);
        GSPGPU_FlushDataCache(vStatic, sizeof(Vtx3) * nStatic);
        staticVer = r3StaticVersion();
    }
    Batch3* l = r3BlastLight();
    if (l) {                                            // the blast: its light is worked out once, at the start
        lightIdle = 0;
        if (!vLight && l->n > 0 && (vLight = (Vtx3*)linearAlloc(sizeof(Vtx3) * l->n)) != NULL) {   // (no room for it: no light)
            nLight = l->n;
            memcpy(vLight, l->v, sizeof(Vtx3) * nLight);
            GSPGPU_FlushDataCache(vLight, sizeof(Vtx3) * nLight);
        }
    } else if (vLight && ++lightIdle > 3) {             // over, and the GPU is done with it
        linearFree(vLight);
        vLight = NULL; nLight = 0;
    }
    cur ^= 1;
    for (int t = R3B_DYNAMIC; t < R3B_NUM; t++) {
        Batch3* b = r3Batch(t);
        vcount[t] = b->n;
        if (b->n > 0) { memcpy(vbo[cur][t], b->v, sizeof(Vtx3) * b->n); GSPGPU_FlushDataCache(vbo[cur][t], sizeof(Vtx3) * b->n); }
    }
}

static void drawVerts(Vtx3* v, int n) {
    int quads = n / 4;
    if (quads <= 0) return;
    C3D_BufInfo* bi = C3D_GetBufInfo();
    BufInfo_Init(bi);
    BufInfo_Add(bi, v, sizeof(Vtx3), 3, 0x210);
    C3D_DrawElements(GPU_TRIANGLES, quads * 6, C3D_UNSIGNED_SHORT, ibo);
}

// The walls once more, added on top: texture x the light on that spot x the fire's color now
static void drawBlastLight(void) {
    float c[3];
    r3BlastTint(c);
    C3D_TexEnv fog = *C3D_GetTexEnv(1);                 // (stage 1 is the fog: borrow it)
    C3D_TexEnv* e = C3D_GetTexEnv(1);
    C3D_TexEnvInit(e);
    C3D_TexEnvSrc(e, C3D_RGB, GPU_PREVIOUS, GPU_CONSTANT, 0);
    C3D_TexEnvFunc(e, C3D_RGB, GPU_MODULATE);
    C3D_TexEnvScale(e, C3D_RGB, GPU_TEVSCALE_4);
    C3D_TexEnvSrc(e, C3D_Alpha, GPU_PREVIOUS, 0, 0);
    C3D_TexEnvFunc(e, C3D_Alpha, GPU_REPLACE);
    C3D_TexEnvColor(e, (u32)(c[0] * 255) | (u32)(c[1] * 255) << 8 | (u32)(c[2] * 255) << 16 | 0xFF000000u);
    drawVerts(vLight, nLight);
    C3D_SetTexEnv(1, &fog);
}

void room3dGpuHook(int stage, const C3D_Mtx* proj, const C3D_Mtx* view) {
    (void)proj; (void)view;
    if (stage != 0 || !ready) return;
    gfx3dHookOriginZ(R3_ORIGIN_Z);                      // (the room's batches are in room coordinates)
    C3D_TexBind(0, &tex);
    float dim = r3BlastDim();
    if (dim < 0.999f) {                                 // one more multiply after the fog
        C3D_TexEnv* e = C3D_GetTexEnv(2);
        C3D_TexEnvInit(e);
        C3D_TexEnvSrc(e, C3D_RGB, GPU_PREVIOUS, GPU_CONSTANT, 0);
        C3D_TexEnvFunc(e, C3D_RGB, GPU_MODULATE);
        u32 k = (u32)(dim * 255);
        C3D_TexEnvColor(e, k | k << 8 | k << 16 | 0xFF000000u);
        drawVerts(vStatic, nStatic);
        C3D_TexEnvInit(C3D_GetTexEnv(2));
    } else drawVerts(vStatic, nStatic);
    drawVerts(vbo[cur][R3B_DYNAMIC], vcount[R3B_DYNAMIC]);
    bool blast = nLight > 0 && lightIdle == 0;
    C3D_DepthTest(true, GPU_GREATER, GPU_WRITE_COLOR);
    if (blast) {
        C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE, GPU_ZERO, GPU_ONE);
        C3D_DepthMap(true, -1.0f, 3.0f / 65536.0f);     // a touch nearer than the wall it lies on: the 16-bit depth can't tell them apart far off (stripes)
        drawBlastLight();
        C3D_DepthMap(true, -1.0f, 0.0f);
    }
    C3D_AlphaTest(true, GPU_GREATER, 0);
    if (vcount[R3B_SMOKE] > 0) {                        // smoke: smooth, big pixels would look like blocks
        C3D_TexSetFilter(&tex, GPU_LINEAR, GPU_LINEAR);
        C3D_TexBind(0, &tex);
        C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA, GPU_ZERO, GPU_ONE);
        drawVerts(vbo[cur][R3B_SMOKE], vcount[R3B_SMOKE]);
    }
    // glows: added on top (light shafts, halos, starlight), tested against depth but never writing it
    C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE, GPU_ZERO, GPU_ONE);
    drawVerts(vbo[cur][R3B_GLOW], vcount[R3B_GLOW]);
    C3D_TexSetFilter(&tex, GPU_NEAREST, GPU_NEAREST);
    C3D_AlphaTest(true, GPU_GREATER, 0x80);
    C3D_DepthTest(true, GPU_GREATER, GPU_WRITE_ALL);
    C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA);
}
