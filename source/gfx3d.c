// 3DS GPU drawing for the 3D beta. See gfx3d.h.
#include "gfx3d.h"
#include "tex3d.h"
#include "blockart.h"
#include "scenery.h"
#include "riverside.h"
#include "deco3d.h"
#include "world3d_shbin.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>

static DVLB_s*        dvlb;
static shaderProgram_s prog;
static int            uProj, uView, uFog;
static C3D_AttrInfo   attr;
static bool           ready;

static C3D_Tex  facTex, txTex[NUM_TX];
static C3D_Tex  boardTex;                // TEX_BOARD: board writing (boards3d.c), see gfx3dSetBoardTex
static bool     boardTexReady;
static const uint32_t* boardPix;         // waiting to be uploaded (NULL = nothing new)
static int      boardW, boardH, boardY0, boardY1;   // rows [y0, y1) changed
static C3D_Tex* texFor[NUM_TEX3];
static uint32_t* facPix;                 // CPU copy of the facade atlas (baked by facades.c)
static uint32_t* txPix;                  // scratch for tex3d.c
static C3D_Tex  decoTex;                 // TEX_DECO: deco3d.c's per-world decorations
static FacRect  rects[NUM_FACADES];

static u16*  ibo;
static Vtx3* vbo[2][NUM_TEX3];           // mesh3d.c builds into these directly, a set per frame
static int   vcount[NUM_TEX3];
static Vtx3* vdraw[NUM_TEX3];            // the set drawn this frame
static unsigned flushedId;               // last mesh build pushed out of the CPU cache

static C3D_Tex   gradeTex;                // Settings: brightness + color (gfx3dGrade), made when first needed
static Vtx3*     gradeVbo;

static Gfx3dLook lastLook;
static bool      haveLook;

// ---- textures ----
static void uploadPart(C3D_Tex* t, int w, const uint32_t* pix, int x0, int y0, int x1, int y1) {
    u32* dst = (u32*)t->data;                       // 8x8 tiles, Morton order inside (same as blockart.c)
    for (int y = y0; y < y1; y++)
        for (int x = x0; x < x1; x++) {
            u32 tile = ((y >> 3) * (w >> 3) + (x >> 3)) << 6;
            u32 m = (x & 1) | ((y & 1) << 1) | ((x & 2) << 1) | ((y & 2) << 2) | ((x & 4) << 2) | ((y & 4) << 3);
            dst[tile + m] = pix[y * w + x];
        }
    C3D_TexFlush(t);
}
static void uploadPix(C3D_Tex* t, int w, int h, const uint32_t* pix) { uploadPart(t, w, pix, 0, 0, w, h); }

static Vtx3* stDraw;                       // the static town layer (mesh3d.h), as of the last gfx3dUpload
static int   stDrawQuads;
static void* stAlloc(unsigned n) { return linearAlloc(n); }
void gfx3dInit(void) {
    dvlb = DVLB_ParseFile((u32*)world3d_shbin, world3d_shbin_size);
    shaderProgramInit(&prog);
    shaderProgramSetVsh(&prog, &dvlb->DVLE[0]);
    uProj = shaderInstanceGetUniformLocation(prog.vertexShader, "projection");
    uView = shaderInstanceGetUniformLocation(prog.vertexShader, "modelView");
    uFog  = shaderInstanceGetUniformLocation(prog.vertexShader, "fogParam");

    AttrInfo_Init(&attr);
    AttrInfo_AddLoader(&attr, 0, GPU_FLOAT, 3);   // v0 = position
    AttrInfo_AddLoader(&attr, 1, GPU_FLOAT, 2);   // v1 = texcoord
    AttrInfo_AddLoader(&attr, 2, GPU_FLOAT, 3);   // v2 = light color

    ibo = (u16*)linearAlloc(sizeof(u16) * 6 * MESH_MAX_QUADS);
    for (int q = 0; q < MESH_MAX_QUADS; q++) {
        u16 b = (u16)(q * 4);
        u16* i = &ibo[q * 6];
        i[0] = b; i[1] = b + 1; i[2] = b + 2; i[3] = b; i[4] = b + 2; i[5] = b + 3;
    }
    for (int s = 0; s < 2; s++)
        for (int t = 0; t < NUM_TEX3; t++) vbo[s][t] = (Vtx3*)linearAlloc(sizeof(Vtx3) * 4 * MESH_CAP[t]);
    meshSetBuffers(vbo[0], vbo[1]);              // cave3d.c builds each frame right into GPU memory
    meshStaticSetAlloc(stAlloc, linearFree);     // the static town layer lives in GPU memory too

    C3D_TexInit(&facTex, FACADE_ATLAS_W, FACADE_ATLAS_H, GPU_RGBA8);
    C3D_TexSetFilter(&facTex, GPU_NEAREST, GPU_NEAREST);
    C3D_TexSetWrap(&facTex, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);
    for (int t = 0; t < NUM_TX; t++) {
        int sz = tex3dSize(t);
        C3D_TexInit(&txTex[t], sz, sz, GPU_RGBA8);
        C3D_TexSetFilter(&txTex[t], GPU_NEAREST, GPU_NEAREST);
        if (t == TX_MISC) C3D_TexSetWrap(&txTex[t], GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);
        else              C3D_TexSetWrap(&txTex[t], GPU_REPEAT, GPU_REPEAT);
    }
    facPix = (uint32_t*)malloc(sizeof(uint32_t) * FACADE_ATLAS_W * FACADE_ATLAS_H);
    txPix  = (uint32_t*)malloc(sizeof(uint32_t) * TX_MISC_SIZE * TX_MISC_SIZE);

    texFor[TEX_ORES] = blockArtTexture();
    texFor[TEX_FACADE] = texFor[TEX_SKYLINE] = &facTex;
    texFor[TEX_GRASS] = &txTex[TX_GRASS];   texFor[TEX_PATH] = &txTex[TX_PATH];
    texFor[TEX_ROCK] = &txTex[TX_ROCK];     texFor[TEX_PLANK] = &txTex[TX_PLANK];
    texFor[TEX_WATER] = &txTex[TX_WATER];   texFor[TEX_DARKWOOD] = &txTex[TX_DARKWOOD];
    texFor[TEX_MISC] = texFor[TEX_VOXW] = &txTex[TX_MISC];
    texFor[TEX_WALL] = &txTex[TX_WALL];     texFor[TEX_STONE] = &txTex[TX_STONE];
    texFor[TEX_ROOF] = &txTex[TX_ROOF];
    C3D_TexInit(&decoTex, DECO_ATLAS, DECO_ATLAS, GPU_RGBA8);
    C3D_TexSetFilter(&decoTex, GPU_NEAREST, GPU_NEAREST);
    C3D_TexSetWrap(&decoTex, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);
    texFor[TEX_DECO] = &decoTex;
    ready = dvlb && ibo && facPix && txPix;
}

void gfx3dExit(void) {
    if (!dvlb) return;
    meshStaticDrop();
    shaderProgramFree(&prog);
    DVLB_Free(dvlb);
    dvlb = NULL;
    C3D_TexDelete(&facTex);
    C3D_TexDelete(&decoTex);
    if (boardTexReady) C3D_TexDelete(&boardTex);
    boardTexReady = false;
    for (int t = 0; t < NUM_TX; t++) C3D_TexDelete(&txTex[t]);
    for (int s = 0; s < 2; s++) for (int t = 0; t < NUM_TEX3; t++) linearFree(vbo[s][t]);
    if (gradeVbo) { C3D_TexDelete(&gradeTex); linearFree(gradeVbo); gradeVbo = NULL; }
    linearFree(ibo);
    free(facPix); free(txPix);
    ready = false;
}

const FacRect* gfx3dFacRects(void) { return rects; }

#define MAX_TROPHIES 128
void gfx3dSetLook(const Gfx3dLook* lk) {
    if (!ready) return;
    int n = lk->nTrophies > MAX_TROPHIES ? MAX_TROPHIES : lk->nTrophies;     // (a count over the cap would never match and re-bake every frame)
    bool newWorld = !haveLook || lk->world != lastLook.world;
    bool newTrophies = !haveLook || n != lastLook.nTrophies;
    if (!newTrophies && lk->trophies && lastLook.trophies)
        for (int i = 0; i < n; i++) newTrophies |= lk->trophies[i] != ((const bool*)lastLook.trophies)[i];
    if (!newWorld && !newTrophies && !memcmp(lk->look, lastLook.look, sizeof lk->look)
        && !memcmp(lk->partnerLook, lastLook.partnerLook, sizeof lk->partnerLook)) return;
    static bool trophyCopy[MAX_TROPHIES];
    for (int i = 0; i < n; i++) trophyCopy[i] = lk->trophies ? lk->trophies[i] : false;
    lastLook = *lk;
    lastLook.trophies = trophyCopy;
    lastLook.nTrophies = n;
    haveLook = true;

    FacadeInput in;
    in.world = lk->world;
    memcpy(in.look, lk->look, sizeof in.look);
    memcpy(in.partnerLook, lk->partnerLook, sizeof in.partnerLook);
    in.trophies = trophyCopy;
    in.nTrophies = n;
    if (!newWorld) {                            // same world: painting everything again froze the game for a moment
        if (!newTrophies) return;               // (the miners are voxel models now: their look isn't in the atlas's drawn art)
        if (facadesRebake(FAC_TROPHY, &in, facPix, rects)) {   // an achievement: just the Hall of Fame's shelves
            const FacRect* r = &rects[FAC_TROPHY];
            uploadPart(&facTex, FACADE_ATLAS_W, facPix, r->x, r->y, r->x + r->w, r->y + r->h);
            return;
        }
    }
    facadesBake(&in, facPix, rects);
    uploadPix(&facTex, FACADE_ATLAS_W, FACADE_ATLAS_H, facPix);

    // town textures in the world's own 2D colors
    scenerySetWorld(lk->world);
    SceneryColors sc;
    sceneryWorldColors(&sc);
    Tex3dPalette pal;
    memcpy(pal.grass, sc.grass, 3); memcpy(pal.grassTop, sc.grassTop, 3); memcpy(pal.tuft, sc.tuft, 3);
    memcpy(pal.soil1, sc.soil1, 3); memcpy(pal.soil2, sc.soil2, 3); memcpy(pal.soil3, sc.soil3, 3); memcpy(pal.pebble, sc.pebble, 3);
    memcpy(pal.mtn, sc.mtn, 3); memcpy(pal.mtnShade, sc.mtnShade, 3); memcpy(pal.cap, sc.cap, 3); memcpy(pal.trunk, sc.trunk, 3);
    memcpy(pal.flower, sc.flower, sizeof pal.flower);
    riversideWaterColors(lk->world, pal.waterDeep, pal.waterMid, pal.waterTop, pal.waterShine);
    memcpy(pal.chestWood, lk->chestWood, sizeof pal.chestWood);
    memcpy(pal.chestTrim, lk->chestTrim, sizeof pal.chestTrim);
    for (int t = 0; t < NUM_TX; t++) {
        tex3dBuild(t, txPix, &pal);
        uploadPix(&txTex[t], tex3dSize(t), tex3dSize(t), txPix);
    }
    deco3dBake(lk->world, txPix);                 // plaza medallion (txPix is 128x128) + this world's voxel decorations
    uploadPix(&decoTex, DECO_ATLAS, DECO_ATLAS, txPix);
}

// ---- per frame ----
void gfx3dUpload(void) {
    if (!ready) return;
    bool fresh = meshBuildId() != flushedId;
    flushedId = meshBuildId();
    {   // the static town layer: flushed once after each bake
        static unsigned stSeen;
        unsigned ver;
        meshStaticBuffer(&stDraw, &stDrawQuads, &ver);
        if (ver != stSeen && stDraw && stDrawQuads > 0) GSPGPU_FlushDataCache(stDraw, sizeof(Vtx3) * 4 * stDrawQuads);
        stSeen = ver;
    }
    for (int t = 0; t < NUM_TEX3; t++) {
        Batch3* b = meshBatch(t);
        vcount[t] = b->v ? b->n : 0;
        vdraw[t] = b->v;
        if (fresh && vcount[t] > 0) GSPGPU_FlushDataCache(b->v, sizeof(Vtx3) * b->n);   // the GPU reads memory, not the CPU cache
    }
    if (boardPix) {                                  // new board writing: safe now, the last frame is done
        if (!boardTexReady && C3D_TexInit(&boardTex, boardW, boardH, GPU_RGBA8)) {
            C3D_TexSetFilter(&boardTex, GPU_LINEAR, GPU_LINEAR);       // text stays smooth up close and far away
            C3D_TexSetWrap(&boardTex, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);
            boardTexReady = true;
        }
        if (boardTexReady) {
            if (texFor[TEX_BOARD] != &boardTex) { boardY0 = 0; boardY1 = boardH; }   // first time: all of it
            u32* dst = (u32*)boardTex.data;          // only the rows that changed (8x8 tiles, Morton order inside)
            for (int y = boardY0 & ~7; y < boardY1 && y < boardH; y++)
                for (int x = 0; x < boardW; x++) {
                    u32 tile = ((y >> 3) * (boardW >> 3) + (x >> 3)) << 6;
                    u32 m = (x & 1) | ((y & 1) << 1) | ((x & 2) << 1) | ((y & 2) << 2) | ((x & 4) << 2) | ((y & 4) << 3);
                    dst[tile + m] = boardPix[y * boardW + x];
                }
            C3D_TexFlush(&boardTex);
            texFor[TEX_BOARD] = &boardTex;
        }
        boardPix = NULL;
    }
}

// The boards' writing changed: uploaded at the next gfx3dUpload (pix must stay valid until then)
void gfx3dSetBoardTex(const uint32_t* pix, int w, int h, int y0, int y1) {
    if (!ready || !pix) return;
    if (boardPix) { if (y0 > boardY0) y0 = boardY0; if (y1 < boardY1) y1 = boardY1; }   // not uploaded yet: merge
    boardPix = pix; boardW = w; boardH = h; boardY0 = y0 < 0 ? 0 : y0; boardY1 = y1 > h ? h : y1;
}

// originZ: where the vertices' z = 0 is in the world (meshOriginZ for the batches)
static void viewMtx(const C3Camera* cam, float originZ, C3D_Mtx* v) {
    Mtx_Identity(v);
    Mtx_RotateX(v, -cam->pitch, true);
    Mtx_RotateY(v, -cam->yaw, true);
    Mtx_Translate(v, -cam->eye[0], -cam->eye[1], originZ - cam->eye[2], true);
}

bool gfx3dReady(void) { return ready; }

// World point -> top screen pixel for one eye. The stereo projection puts the
// screen plane 3 units away: nearer points cross over, farther ones spread
// apart, so labels drawn at this x sit at the depth of what they name.
bool gfx3dProjectEye(const C3Camera* cam, const float p[3], float iod, float* sx, float* sy) {
    float dx = p[0] - cam->eye[0], dy = p[1] - cam->eye[1], dz = p[2] - cam->eye[2];
    float cy = cosf(-cam->yaw), syw = sinf(-cam->yaw), cp = cosf(-cam->pitch), sp = sinf(-cam->pitch);
    float x1 = cy * dx + syw * dz, z1 = -syw * dx + cy * dz;      // Ry(-yaw)
    float y2 = cp * dy - sp * z1, z2 = sp * dy + cp * z1;          // Rx(-pitch)
    if (z2 > -0.1f) return false;
    float f = 1.0f / tanf(C3_FOVY_DEG * (float)M_PI / 360.0f);
    float fx = f / (400.0f / 240.0f);
    float d = -z2;
    float nx = (x1 * fx) / d + iod * 0.5f * (1.0f / 3.0f - 1.0f / d) * fx, ny = (y2 * f) / d;
    *sx = (nx * 0.5f + 0.5f) * 400.0f;
    *sy = (1.0f - (ny * 0.5f + 0.5f)) * 240.0f;
    return *sx > -40 && *sx < 440 && *sy > -40 && *sy < 280;
}
bool gfx3dProject(const C3Camera* cam, const float p[3], float* sx, float* sy) {
    return gfx3dProjectEye(cam, p, 0.0f, sx, sy);
}

// ---- sky (citro2d) ----

void gfx3dDrawSky(const C3Camera* cam, int frame) { gfx3dDrawSkyEye(cam, frame, 0.0f); }

// The 2D town's animated sky wrapped round the camera (scenery.c drawSky3D): each
// world's clouds, flyers, sun/moon, stars and extras. iod as for gfx3dDrawWorld:
// the sky sits at infinity, so each eye just shifts it sideways.
void gfx3dDrawSkyEye(const C3Camera* cam, int frame, float iod) {
    // citro2d normally writes depth (0.5 at z = 0), which would hide every 3D pixel farther than
    // a few cm (GPU_GREATER): the sky must only write color. Applies when C2D_Flush draws it.
    C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR);
    if (cam->inCave) { C2D_DrawRectSolid(0, 0, 0, 400, 240, C2D_Color32(5, 5, 8, 255)); return; }   // = the cave's fog color
    float f = 1.0f / tanf(C3_FOVY_DEG * (float)M_PI / 360.0f), fx = f / (400.0f / 240.0f);
    drawSky3D(cam->yaw, cam->pitch, floorf(iod * 0.5f * (1.0f / 3.0f) * fx * 200.0f + 0.5f), frame);
}

// ---- world ----
static u32 abgr(const float c[3], int a) {
    int r = (int)(c[0] * 255), g = (int)(c[1] * 255), b = (int)(c[2] * 255);
    r = r < 0 ? 0 : r > 255 ? 255 : r; g = g < 0 ? 0 : g > 255 ? 255 : g; b = b < 0 ? 0 : b > 255 ? 255 : b;
    return ((u32)a << 24) | ((u32)b << 16) | ((u32)g << 8) | (u32)r;
}

// TexEnv for the world. lit != NULL: the static town layer's class-0 quads, stored at full daylight:
// texture x lit (the outdoor light, a constant) x vertex color x2, then fog. NULL: texture x vertex
// color x2, then fog (everything else).
static void setWorldEnv(const C3Camera* cam, bool water, const float* lit) {
    C3D_TexEnv* e = C3D_GetTexEnv(0);
    int fogStage = 1;
    if (lit) {
        C3D_TexEnvInit(e);
        C3D_TexEnvSrc(e, C3D_RGB, GPU_TEXTURE0, GPU_CONSTANT, 0);
        C3D_TexEnvFunc(e, C3D_RGB, GPU_MODULATE);
        C3D_TexEnvSrc(e, C3D_Alpha, GPU_TEXTURE0, 0, 0);
        C3D_TexEnvFunc(e, C3D_Alpha, GPU_REPLACE);
        float l[3];
        for (int i = 0; i < 3; i++) l[i] = lit[i] < 0 ? 0 : lit[i] > 1 ? 1 : lit[i];
        C3D_TexEnvColor(e, abgr(l, 0xFF));
        e = C3D_GetTexEnv(1);
        C3D_TexEnvInit(e);
        C3D_TexEnvSrc(e, C3D_RGB, GPU_PREVIOUS, GPU_PRIMARY_COLOR, 0);
        C3D_TexEnvFunc(e, C3D_RGB, GPU_MODULATE);
        C3D_TexEnvScale(e, C3D_RGB, GPU_TEVSCALE_2);
        C3D_TexEnvSrc(e, C3D_Alpha, GPU_PREVIOUS, 0, 0);
        C3D_TexEnvFunc(e, C3D_Alpha, GPU_REPLACE);
        fogStage = 2;
    } else {
        // stage 0: texture x light (x2, so lamps can over-brighten); alpha = texture (alpha test)
        C3D_TexEnvInit(e);
        C3D_TexEnvSrc(e, C3D_RGB, GPU_TEXTURE0, GPU_PRIMARY_COLOR, 0);
        C3D_TexEnvFunc(e, C3D_RGB, GPU_MODULATE);
        C3D_TexEnvScale(e, C3D_RGB, GPU_TEVSCALE_2);
        C3D_TexEnvSrc(e, C3D_Alpha, GPU_TEXTURE0, 0, 0);
        C3D_TexEnvFunc(e, C3D_Alpha, GPU_REPLACE);
    }
    // then: fade to the fog color by the vertex alpha (1 = clear)
    e = C3D_GetTexEnv(fogStage);
    C3D_TexEnvInit(e);
    C3D_TexEnvSrc(e, C3D_RGB, GPU_PREVIOUS, GPU_CONSTANT, GPU_PRIMARY_COLOR);
    C3D_TexEnvOpRgb(e, GPU_TEVOP_RGB_SRC_COLOR, GPU_TEVOP_RGB_SRC_COLOR, GPU_TEVOP_RGB_SRC_ALPHA);
    C3D_TexEnvFunc(e, C3D_RGB, GPU_INTERPOLATE);
    if (water) C3D_TexEnvSrc(e, C3D_Alpha, GPU_CONSTANT, 0, 0);
    else       C3D_TexEnvSrc(e, C3D_Alpha, GPU_PREVIOUS, 0, 0);
    C3D_TexEnvFunc(e, C3D_Alpha, GPU_REPLACE);
    C3D_TexEnvColor(e, abgr(cam->fogColor, water ? 0xB8 : 0xFF));
    for (int i = fogStage + 1; i < 6; i++) C3D_TexEnvInit(C3D_GetTexEnv(i));
}
static void bindWorld(const C3D_Mtx* proj, const C3D_Mtx* view, const C3Camera* cam, bool water) {
    C3D_BindProgram(&prog);
    C3D_SetAttrInfo(&attr);
    C3D_CullFace(GPU_CULL_NONE);
    C3D_AlphaTest(true, GPU_GREATER, 0x80);
    C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA);
    C3D_DepthTest(true, GPU_GREATER, water ? GPU_WRITE_COLOR : GPU_WRITE_ALL);
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, uProj, proj);
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, uView, view);

    setWorldEnv(cam, water, NULL);
}

static void drawBatch(int t) {
    int quads = vcount[t] / 4;
    if (quads <= 0 || !texFor[t]) return;
    C3D_TexBind(0, texFor[t]);
    C3D_BufInfo* bi = C3D_GetBufInfo();
    BufInfo_Init(bi);
    BufInfo_Add(bi, vdraw[t], sizeof(Vtx3), 3, 0x210);
    C3D_DrawElements(GPU_TRIANGLES, quads * 6, C3D_UNSIGNED_SHORT, ibo);
}

// The static town layer (mesh3d.h): only the cells in view, as runs of quads. Class 0 (lit) quads
// get the outdoor light from the TexEnv constant, class 1 (glowing) ones are drawn as they are.
static void drawStatic(const C3Camera* cam) {
    if (!stDraw || !meshStaticOn()) return;
    static int first[256], count[256];
    float lit[3];
    meshStaticLight(lit);
    for (int cls = 0; cls < 2; cls++) {
        setWorldEnv(cam, false, cls == 0 ? lit : NULL);
        for (int t = 0; t < NUM_TEX3; t++) {
            if (t == TEX_SKYLINE || t == TEX_WATER || !texFor[t]) continue;
            int n = meshStaticRuns(t, cls, first, count, 256);
            if (n <= 0) continue;
            C3D_TexBind(0, texFor[t]);
            for (int r = 0; r < n; r++)
                for (int q = first[r], left = count[r]; left > 0;) {
                    int k = left > MESH_MAX_QUADS ? MESH_MAX_QUADS : left;
                    if (q + k > stDrawQuads) break;
                    C3D_BufInfo* bi = C3D_GetBufInfo();
                    BufInfo_Init(bi);
                    BufInfo_Add(bi, stDraw + q * 4, sizeof(Vtx3), 3, 0x210);
                    C3D_DrawElements(GPU_TRIANGLES, k * 6, C3D_UNSIGNED_SHORT, ibo);
                    q += k; left -= k;
                }
        }
    }
    setWorldEnv(cam, false, NULL);
}

void gfx3dRestore2D(void) {
    C2D_Prepare();
    C3D_AlphaTest(false, GPU_ALWAYS, 0);
    C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR);      // 2D draws in plain painter's order
    C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA);
}

// ---- Settings: brightness + color ----
// The finished screen is copied to a texture and drawn back over itself through the six color
// stages: 0-3 mix each pixel with its own grey (or push it away from it), 4-5 bend it brighter or
// darker so black stays black and white stays white.
static u32 rgbaConst(int rgb, int a) { return (u32)a << 24 | (u32)rgb << 16 | (u32)rgb << 8 | (u32)rgb; }
void gfx3dGrade(C3D_RenderTarget* t, int bright, int color) {
    if (!ready || (bright == 100 && color == 100)) return;
    const int W = 256, H = 512;
    if (!gradeVbo) {                                   // first time it's needed
        if (!C3D_TexInitVRAM(&gradeTex, W, H, GPU_RGBA8) && !C3D_TexInit(&gradeTex, W, H, GPU_RGBA8)) return;
        C3D_TexSetFilter(&gradeTex, GPU_NEAREST, GPU_NEAREST);
        C3D_TexSetWrap(&gradeTex, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);
        gradeVbo = (Vtx3*)linearAlloc(sizeof(Vtx3) * 8);
        if (!gradeVbo) { C3D_TexDelete(&gradeTex); return; }
        memset(gradeVbo, 0, sizeof(Vtx3) * 8);
        for (int k = 0; k < 8; k++) {                  // a strip over the whole screen: 0-3 top (400 long), 4-7 bottom (320)
            Vtx3* v = &gradeVbo[k];
            int right = k & 1, low = k >> 1 & 1;
            v->x = right ? 1.0f : -1.0f; v->y = low ? -1.0f : 1.0f; v->z = -0.5f;
            v->u = right ? 240.0f / W : 0.0f; v->v = low ? 1.0f - (k < 4 ? 400.0f : 320.0f) / H : 1.0f;
        }
        GSPGPU_FlushDataCache(gradeVbo, sizeof(Vtx3) * 8);
    }
    C2D_Flush();
    const int w = t->frameBuf.width, h = t->frameBuf.height;       // 240 x 400 or 320: the screens lie on their side
    if (w != 240 || (h != 400 && h != 320)) return;
    // rows of 8x8 tiles, with a gap up to the texture's width (sizes in 16 byte steps)
    C3D_SyncTextureCopy((u32*)t->frameBuf.colorBuf, GX_BUFFER_DIM(w * 8 * 4 / 16, 0), (u32*)gradeTex.data,
                        GX_BUFFER_DIM(w * 8 * 4 / 16, (W - w) * 8 * 4 / 16), w * h * 4, GX_TRANSFER_RAW_COPY(1));

    C3D_FrameDrawOn(t);
    C3D_BindProgram(&prog);
    C3D_SetAttrInfo(&attr);
    C3D_CullFace(GPU_CULL_NONE);
    C3D_AlphaTest(false, GPU_ALWAYS, 0);
    C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_ONE, GPU_ZERO, GPU_ONE, GPU_ZERO);
    C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR);
    C3D_Mtx id;
    Mtx_Identity(&id);
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, uProj, &id);
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, uView, &id);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, uFog, 0.0f, 0.0f, 0.0f, 0.0f);

    // color = s x pixel + (1 - s) x grey. The grey is added up in the alpha stages, one channel each.
    // Over 100% that's s x pixel - (s - 1) x grey, at half size and doubled at the end (s goes up to 2).
    color = color < 0 ? 0 : color > 200 ? 200 : color;
    bool vivid = color > 100;
    int s = vivid ? (color * 255 + 100) / 200 : color * 255 / 100, g = vivid ? s - 128 : 255 - s;
    if (g < 0) g = 0;
    int gr = (g * 77 + 128) >> 8, gb = (g * 29 + 128) >> 8, gg = g - gr - gb;
    static const GPU_TEVOP_A CH[3] = { GPU_TEVOP_A_SRC_R, GPU_TEVOP_A_SRC_G, GPU_TEVOP_A_SRC_B };
    const int add[3] = { gr, gg, gb };
    for (int i = 0; i < 6; i++) C3D_TexEnvInit(C3D_GetTexEnv(i));
    for (int i = 0; i < 3; i++) {
        C3D_TexEnv* e = C3D_GetTexEnv(i);
        if (i == 0) {
            C3D_TexEnvSrc(e, C3D_RGB, GPU_TEXTURE0, GPU_CONSTANT, 0);
            C3D_TexEnvFunc(e, C3D_RGB, GPU_MODULATE);
        }
        C3D_TexEnvSrc(e, C3D_Alpha, GPU_TEXTURE0, GPU_CONSTANT, GPU_PREVIOUS);
        C3D_TexEnvOpAlpha(e, CH[i], GPU_TEVOP_A_SRC_ALPHA, GPU_TEVOP_A_SRC_ALPHA);
        C3D_TexEnvFunc(e, C3D_Alpha, i == 0 ? GPU_MODULATE : GPU_MULTIPLY_ADD);
        C3D_TexEnvColor(e, rgbaConst(s, add[i]));
    }
    C3D_TexEnv* e = C3D_GetTexEnv(3);
    C3D_TexEnvSrc(e, C3D_RGB, GPU_PREVIOUS, GPU_PREVIOUS, 0);
    C3D_TexEnvOpRgb(e, GPU_TEVOP_RGB_SRC_COLOR, GPU_TEVOP_RGB_SRC_ALPHA, GPU_TEVOP_RGB_SRC_COLOR);
    C3D_TexEnvFunc(e, C3D_RGB, vivid ? GPU_SUBTRACT : GPU_ADD);
    if (vivid) C3D_TexEnvScale(e, C3D_RGB, GPU_TEVSCALE_2);
    if (bright != 100) {
        bool up = bright > 100;
        int k = (up ? bright - 100 : 100 - bright) * 255 / 50;
        C3D_TexEnvBufUpdate(C3D_RGB, BIT(3));          // stage 5 needs stage 3's color again
        e = C3D_GetTexEnv(4);
        if (up) {                                      // c + c x (1 - c)
            C3D_TexEnvSrc(e, C3D_RGB, GPU_PREVIOUS, GPU_PREVIOUS, GPU_PREVIOUS);
            C3D_TexEnvOpRgb(e, GPU_TEVOP_RGB_SRC_COLOR, GPU_TEVOP_RGB_ONE_MINUS_SRC_COLOR, GPU_TEVOP_RGB_SRC_COLOR);
            C3D_TexEnvFunc(e, C3D_RGB, GPU_MULTIPLY_ADD);
        } else {                                       // c x c
            C3D_TexEnvSrc(e, C3D_RGB, GPU_PREVIOUS, GPU_PREVIOUS, 0);
            C3D_TexEnvFunc(e, C3D_RGB, GPU_MODULATE);
        }
        e = C3D_GetTexEnv(5);                          // as much of it as you asked for
        C3D_TexEnvSrc(e, C3D_RGB, GPU_PREVIOUS, GPU_PREVIOUS_BUFFER, GPU_CONSTANT);
        C3D_TexEnvFunc(e, C3D_RGB, GPU_INTERPOLATE);
        C3D_TexEnvColor(e, rgbaConst(k > 255 ? 255 : k, 255));
    }
    C3D_TexBind(0, &gradeTex);
    C3D_BufInfo* bi = C3D_GetBufInfo();
    BufInfo_Init(bi);
    BufInfo_Add(bi, gradeVbo, sizeof(Vtx3), 3, 0x210);
    C3D_DrawArrays(GPU_TRIANGLE_STRIP, h == 400 ? 0 : 4, 4);

    C3D_TexEnvBufUpdate(C3D_RGB, 0);
    for (int i = 0; i < 6; i++) C3D_TexEnvInit(C3D_GetTexEnv(i));
    gfx3dRestore2D();
}

void gfx3dDrawWorld(const C3Camera* cam, float iod, Gfx3dHook hook) {
    if (!ready) return;
    C2D_Flush();
    C3D_Mtx proj, view, bview;                      // world coordinates; the batches' own (mesh3d.h meshSetOriginZ)
    Mtx_PerspStereoTilt(&proj, C3D_AngleFromDegrees(C3_FOVY_DEG), C3D_AspectRatioTop, 0.1f, 200.0f, iod, 3.0f, false);
    viewMtx(cam, 0.0f, &view);
    viewMtx(cam, meshOriginZ(), &bview);
    float inv = 1.0f / (cam->fogFar - cam->fogNear);

    bindWorld(&proj, &bview, cam, false);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, uFog, 0.0f, 0.0f, 0.0f, 0.0f);       // the skyline never fogs
    drawBatch(TEX_SKYLINE);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, uFog, cam->fogNear, -inv, 0.0f, 0.0f);
    for (int t = 0; t < NUM_TEX3; t++)
        if (t != TEX_SKYLINE && t != TEX_WATER) drawBatch(t);
    if (meshStaticOn()) {
        C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, uView, &view);
        drawStatic(cam);
    }

    if (hook) { hook(0, &proj, &view); bindWorld(&proj, &view, cam, false); }
    if (vcount[TEX_WATER] > 0) {
        bindWorld(&proj, &bview, cam, true);
        C3D_FVUnifSet(GPU_VERTEX_SHADER, uFog, cam->fogNear, -inv, 0.0f, 0.0f);
        drawBatch(TEX_WATER);
    }
    if (hook) hook(1, &proj, &view);
    gfx3dRestore2D();
}
