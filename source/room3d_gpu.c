// 3DS GPU drawing for the 3D Rebirth Room. See room3d_gpu.h.
//
// gfx3dDrawWorld calls the hook (stage 0) right after the town batches, with
// its shader, attribute layout, uniforms, fog and texture combiners still
// bound, so this only binds the room atlas and draws: the walls/floor/pillars
// (uploaded once, they never move), this frame's moving parts, then the glows
// added on top without writing depth. gfx3dDrawWorld rebinds its state after.
#include <3ds.h>
#include <string.h>
#include <stdlib.h>
#include "room3d.h"
#include "room3d_gpu.h"

static C3D_Tex tex;
static Vtx3*  vStatic;                 // walls, floor, pillars, dais (rebuilt only when r3StaticVersion changes)
static int    nStatic, staticVer = -1;
static Vtx3*  vbo[2][R3B_NUM];         // DYNAMIC and GLOW, double-buffered (the GPU may still read last frame's)
static int    vcount[R3B_NUM];
static u16*   ibo;
static int    cur;
static bool   ready;

static int capOf(int b) { return b == R3B_STATIC ? R3_CAP_STATIC : b == R3B_DYNAMIC ? R3_CAP_DYNAMIC : R3_CAP_GLOW; }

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
    if (!ibo || !vStatic || !vbo[0][R3B_DYNAMIC] || !vbo[1][R3B_DYNAMIC] || !vbo[0][R3B_GLOW] || !vbo[1][R3B_GLOW]) return;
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
    for (int s = 0; s < 2; s++)
        for (int b = R3B_DYNAMIC; b < R3B_NUM; b++) if (vbo[s][b]) linearFree(vbo[s][b]);
    ibo = NULL; vStatic = NULL; memset(vbo, 0, sizeof vbo);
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

void room3dGpuHook(int stage, const C3D_Mtx* proj, const C3D_Mtx* view) {
    (void)proj; (void)view;
    if (stage != 0 || !ready) return;
    C3D_TexBind(0, &tex);
    drawVerts(vStatic, nStatic);
    drawVerts(vbo[cur][R3B_DYNAMIC], vcount[R3B_DYNAMIC]);
    // glows: added on top (light shafts, halos, starlight), tested against depth but never writing it
    C3D_AlphaTest(false, GPU_ALWAYS, 0);
    C3D_DepthTest(true, GPU_GREATER, GPU_WRITE_COLOR);
    C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE, GPU_ZERO, GPU_ONE);
    drawVerts(vbo[cur][R3B_GLOW], vcount[R3B_GLOW]);
    C3D_AlphaTest(true, GPU_GREATER, 0x80);
    C3D_DepthTest(true, GPU_GREATER, GPU_WRITE_ALL);
    C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA);
}
