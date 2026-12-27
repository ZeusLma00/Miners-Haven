// 3DS GPU drawing for the 3D beta. See gfx3d.h.
#include "gfx3d.h"
#include "tex3d.h"
#include "entrance3d.h"
#include "blockart.h"
#include "scenery.h"
#include "riverside.h"
#include "deco3d.h"
#include "plaza3d.h"
#include "bldg3d.h"
#include "shopkit3d.h"           // the Shop rooms' texture (TEX_SHOP)
#include "celsky.h"
#include "celsky_gpu.h"
#include "world3d_shbin.h"
#include "laglog.h"
#include <math.h>
#include <string.h>
#include <stdlib.h>

static DVLB_s*        dvlb;
static shaderProgram_s prog;
static int            uProj, uView, uFog, uSky, uLamp, uScale, uAttrScale;
static C3D_AttrInfo   attr, attrS, attrRoom;      // of a Vtx3, a VtxS (what's baked), a RoomVtx (room layers)
static bool           ready;
_Static_assert(BLDG_ATLAS * BLDG_ATLAS >= FACADE_ATLAS_W * FACADE_ATLAS_H, "facPix holds either atlas");

static C3D_Tex  facTex, txTex[NUM_TX];
static C3D_Tex  boardTex;                // TEX_BOARD: board writing (boards3d.c), see gfx3dSetBoardTex
static bool     boardTexReady;
static const uint32_t* boardPix;         // waiting to be uploaded (NULL = nothing new)
static int      boardW, boardH, boardX0, boardX1, boardY0, boardY1;   // columns [x0, x1) of rows [y0, y1) changed
static C3D_Tex* texFor[NUM_TEX3];
static uint32_t* facPix;                 // scratch for facades.c, bldg3d_tex.c and plaza3d_tex.c
static uint32_t* txPix;                  // scratch for tex3d.c
static C3D_Tex  plazaTex;                // TEX_PLAZA: the plaza floor (plaza3d_tex.c), with smaller copies for far away
static C3D_Tex  bldgTex;                 // TEX_BLDG: the town's buildings (bldg3d_tex.c)
static C3D_Tex  gateTex;                 // TEX_GATE: entrance3d.c's per-world cave entrance
static C3D_Tex  shopTex;                 // TEX_SHOP: shopkit3d.c, made when you first walk into a Shop
static bool     shopTexReady;
static FacRect  rects[NUM_FACADES];

static u16*  ibo;
static Vtx3* vbo[2][NUM_TEX3];           // mesh3d.c builds into these directly, a set per frame
static int   vcount[NUM_TEX3];
static Vtx3* vdraw[NUM_TEX3];            // the set drawn this frame
static unsigned flushedId;               // last mesh build pushed out of the CPU cache

static C3D_Tex   gradeTex;                // Settings: brightness + color (gfx3dGrade), made when first needed
static Vtx3*     gradeVbo;

static int   lastWorld;
static bool  haveLook;

// ---- textures ----
// The world's textures live in the video memory (VRAM), which the GPU reads faster than the main memory. The CPU can't
// write there: a row of 8x8 tiles at a time goes to vramRow, and the GPU copies it over (so never between
// C3D_FrameBegin and C3D_FrameEnd, where a copy would wait for the end of the frame). Two rows in turn: a copy may
// still be running when C3D_SyncTextureCopy returns, but the next one only starts when it's done
#define VRAM_ROW (512 * 8)
static u32* vramRow;
static int  vramTurn;
_Static_assert(FACADE_ATLAS_W * 8 <= VRAM_ROW && PLAZA_W * 8 <= VRAM_ROW && BLDG_ATLAS * 8 <= VRAM_ROW, "the widest sheet fits a row");
static bool inVram(const void* p) { return (u32)p - OS_VRAM_VADDR < OS_VRAM_SIZE; }
static void uploadLevel(C3D_Tex* t, int level, int w, int h, const uint32_t* pix) {
    u32* dst = (u32*)C3D_Tex2DGetImagePtr(t, level, NULL);    // 8x8 tiles, Morton order inside (same as blockart.c)
    bool vram = inVram(dst);
    for (int y0 = 0; y0 < h; y0 += 8, dst += w * 8) {
        u32* row = vram ? vramRow + (vramTurn ^= 1) * VRAM_ROW : dst;
        for (int y = 0; y < 8; y++)
            for (int x = 0; x < w; x++) {
                u32 m = (x & 1) | ((y & 1) << 1) | ((x & 2) << 1) | ((y & 2) << 2) | ((x & 4) << 2) | ((y & 4) << 3);
                row[((x >> 3) << 6) + m] = pix[(y0 + y) * w + x];
            }
        GSPGPU_FlushDataCache(row, w * 8 * sizeof(u32));
        if (vram) C3D_SyncTextureCopy(row, 0, dst, 0, w * 8 * sizeof(u32), GX_TRANSFER_RAW_COPY(1));
    }
}
static void uploadPix(C3D_Tex* t, int w, int h, const uint32_t* pix) { uploadLevel(t, 0, w, h, pix); }

// The plaza floor and its smaller copies (facPix holds the sheet, txPix has room for them)
static void plazaUpload(void) {
    if (!texFor[TEX_PLAZA]) return;
    const uint32_t* from = facPix;
    uint32_t* to = txPix;
    uploadLevel(&plazaTex, 0, PLAZA_W, PLAZA_H, facPix);
    for (int l = 1, w = PLAZA_W, h = PLAZA_H; l <= PLAZA_MIPS; l++) {
        plaza3dHalf(from, w, h, to);
        w /= 2; h /= 2;
        uploadLevel(&plazaTex, l, w, h, to);
        from = to; to += w * h;
    }
}

static VtxS* stDraw;                       // the static town layer (mesh3d.h), as of the last gfx3dUpload
static int   stDrawQuads;
static VtxS* mdDraw;                       // the placed models (mesh3d.h)
static int   mdDrawQuads;
static C3D_Tex glowTex;                    // TEX_GLOW: a soft round light
static void* stAlloc(unsigned n) { return linearAlloc(n); }
static bool texNew(C3D_Tex* t, int w, int h, GPU_TEXTURE_WRAP_PARAM wrap) {
    if (!C3D_TexInitVRAM(t, w, h, GPU_RGBA8) && !C3D_TexInit(t, w, h, GPU_RGBA8)) return false;
    C3D_TexSetFilter(t, GPU_NEAREST, GPU_NEAREST);
    C3D_TexSetWrap(t, wrap, wrap);
    return true;
}
// All the memory the 3D world can't do without; false = something didn't fit
static bool allocAll(void) {
    ibo = (u16*)linearAlloc(sizeof(u16) * 6 * MESH_MAX_QUADS);
    vramRow = (u32*)linearAlloc(2 * VRAM_ROW * sizeof(u32));
    if (!ibo || !vramRow) return false;
    for (int s = 0; s < 2; s++)
        for (int t = 0; t < NUM_TEX3; t++) if (!(vbo[s][t] = (Vtx3*)linearAlloc(sizeof(Vtx3) * 4 * MESH_CAP[t]))) return false;
    if (!texNew(&facTex, FACADE_ATLAS_W, FACADE_ATLAS_H, GPU_CLAMP_TO_EDGE)) return false;
    for (int t = 0; t < NUM_TX; t++)
        if (!texNew(&txTex[t], tex3dSize(t), tex3dSize(t), t == TX_MISC ? GPU_CLAMP_TO_EDGE : GPU_REPEAT)) return false;
    if (!texNew(&bldgTex, BLDG_ATLAS, BLDG_ATLAS, GPU_CLAMP_TO_EDGE) || !texNew(&gateTex, GATE_ATLAS, GATE_ATLAS, GPU_CLAMP_TO_EDGE)
        || !texNew(&glowTex, 32, 32, GPU_CLAMP_TO_EDGE)) return false;
    _Static_assert(PLAZA_W * PLAZA_H >= BLDG_ATLAS * BLDG_ATLAS && PLAZA_W * PLAZA_H >= FACADE_ATLAS_W * FACADE_ATLAS_H, "facPix fits every sheet");
    facPix = (uint32_t*)malloc(sizeof(uint32_t) * PLAZA_W * PLAZA_H);
    txPix  = (uint32_t*)malloc(sizeof(uint32_t) * TX_MISC_SIZE * TX_MISC_SIZE);
    return facPix && txPix;
}
void gfx3dInit(void) {
    dvlb = DVLB_ParseFile((u32*)world3d_shbin, world3d_shbin_size);
    if (!dvlb) return;                            // no 3D world: main.c falls back to the flat one
    shaderProgramInit(&prog);
    shaderProgramSetVsh(&prog, &dvlb->DVLE[0]);
    uProj = shaderInstanceGetUniformLocation(prog.vertexShader, "projection");
    uView = shaderInstanceGetUniformLocation(prog.vertexShader, "modelView");
    uFog  = shaderInstanceGetUniformLocation(prog.vertexShader, "fogParam");
    uSky  = shaderInstanceGetUniformLocation(prog.vertexShader, "skyLight");
    uLamp = shaderInstanceGetUniformLocation(prog.vertexShader, "lampLight");
    uScale = shaderInstanceGetUniformLocation(prog.vertexShader, "colScale");
    uAttrScale = shaderInstanceGetUniformLocation(prog.vertexShader, "attrScale");

    AttrInfo_Init(&attr);
    AttrInfo_AddLoader(&attr, 0, GPU_FLOAT, 3);   // v0 = position
    AttrInfo_AddLoader(&attr, 1, GPU_FLOAT, 2);   // v1 = texcoord
    AttrInfo_AddLoader(&attr, 2, GPU_FLOAT, 3);   // v2 = light color
    AttrInfo_Init(&attrS);                        // the baked town: the color in bytes, w = lamp light
    AttrInfo_AddLoader(&attrS, 0, GPU_FLOAT, 3);
    AttrInfo_AddLoader(&attrS, 1, GPU_FLOAT, 2);
    AttrInfo_AddLoader(&attrS, 2, GPU_UNSIGNED_BYTE, 4);
    AttrInfo_Init(&attrRoom);
    AttrInfo_AddLoader(&attrRoom, 0, GPU_SHORT, 4);
    AttrInfo_AddLoader(&attrRoom, 1, GPU_SHORT, 2);
    AttrInfo_AddLoader(&attrRoom, 2, GPU_UNSIGNED_BYTE, 4);
    // what the loaders read must be the whole vertex, or a real 3DS freezes at the first draw (3dbrew: GPU/Pitfalls)
    _Static_assert(sizeof(Vtx3) == 3 * 4 + 2 * 4 + 3 * 4 && sizeof(VtxS) == 3 * 4 + 2 * 4 + 4 && sizeof(RoomVtx) == 4 * 2 + 2 * 2 + 4, "no gaps in a vertex");

    if (!allocAll()) { gfx3dExit(); return; }     // (gives back what it did get)
    for (int q = 0; q < MESH_MAX_QUADS; q++) {
        u16 b = (u16)(q * 4);
        u16* i = &ibo[q * 6];
        i[0] = b; i[1] = b + 1; i[2] = b + 2; i[3] = b; i[4] = b + 2; i[5] = b + 3;
    }
    meshSetBuffers(vbo[0], vbo[1]);              // cave3d.c builds each frame right into GPU memory
    meshStaticSetAlloc(stAlloc, linearFree);     // the static town layer lives in GPU memory too

    texFor[TEX_ORES] = blockArtTexture();
    texFor[TEX_FACADE] = texFor[TEX_SKYLINE] = &facTex;
    texFor[TEX_GRASS] = &txTex[TX_GRASS];   texFor[TEX_PATH] = &txTex[TX_PATH];
    texFor[TEX_ROCK] = &txTex[TX_ROCK];     texFor[TEX_PLANK] = &txTex[TX_PLANK];
    texFor[TEX_WATER] = &txTex[TX_WATER];   texFor[TEX_DARKWOOD] = &txTex[TX_DARKWOOD];
    texFor[TEX_MISC] = texFor[TEX_VOXW] = &txTex[TX_MISC];
    texFor[TEX_WALL] = &txTex[TX_WALL];     texFor[TEX_STONE] = &txTex[TX_STONE];
    texFor[TEX_ROOF] = &txTex[TX_ROOF];
    if (C3D_TexInitWithParams(&plazaTex, NULL, (C3D_TexInitParams){ PLAZA_W, PLAZA_H, PLAZA_MIPS, GPU_RGBA8, GPU_TEX_2D, true })
        || C3D_TexInitWithParams(&plazaTex, NULL, (C3D_TexInitParams){ PLAZA_W, PLAZA_H, PLAZA_MIPS, GPU_RGBA8, GPU_TEX_2D, false })) {
        C3D_TexSetFilter(&plazaTex, GPU_NEAREST, GPU_NEAREST);
        C3D_TexSetFilterMipmap(&plazaTex, GPU_NEAREST);
        C3D_TexSetLodBias(&plazaTex, PLAZA_LOD_BIAS);
        C3D_TexSetWrap(&plazaTex, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);
        texFor[TEX_PLAZA] = &plazaTex;
    }
    texFor[TEX_BLDG] = &bldgTex;
    texFor[TEX_GATE] = &gateTex;
    uint32_t glow[32 * 32];
    for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) {
        float r = sqrtf((x - 15.5f) * (x - 15.5f) + (y - 15.5f) * (y - 15.5f)) / 15.5f, k = r < 1 ? 1 - r : 0;
        glow[y * 32 + x] = 0xFFFFFF00u | (uint32_t)(255 * k * k);
    }
    C3D_TexSetFilter(&glowTex, GPU_LINEAR, GPU_LINEAR);
    uploadPix(&glowTex, 32, 32, glow);
    texFor[TEX_GLOW] = &glowTex;
    ready = true;
}

void gfx3dExit(void) {
    if (!dvlb) return;
    celSkyGpuExit();
    meshStaticDrop();
    while (!meshModelsDrop()) {}
    shaderProgramFree(&prog);
    DVLB_Free(dvlb);
    dvlb = NULL;
    C3D_TexDelete(&facTex);
    if (texFor[TEX_PLAZA]) C3D_TexDelete(&plazaTex);
    C3D_TexDelete(&bldgTex);
    C3D_TexDelete(&glowTex);
    C3D_TexDelete(&gateTex);
    if (boardTexReady) C3D_TexDelete(&boardTex);
    boardTexReady = false;
    if (shopTexReady) C3D_TexDelete(&shopTex);
    shopTexReady = false;
    for (int t = 0; t < NUM_TX; t++) C3D_TexDelete(&txTex[t]);
    for (int s = 0; s < 2; s++) for (int t = 0; t < NUM_TEX3; t++) linearFree(vbo[s][t]);
    if (gradeVbo) { C3D_TexDelete(&gradeTex); linearFree(gradeVbo); gradeVbo = NULL; }
    linearFree(ibo);
    linearFree(vramRow);
    free(facPix); free(txPix);
    ready = false;
}

const FacRect* gfx3dFacRects(void) { return rects; }

void gfx3dSetLook(const Gfx3dLook* lk) {
    if (!ready) return;
    bldg3dSetTrophies(lk->trophies, lk->nTrophies);     // the Hall of Fame's cups (the town bakes again if they changed)
    if (haveLook && lk->world == lastWorld) return;     // same world: nothing to paint (the miners are voxel models: actors3d.c)
    lastWorld = lk->world;
    haveLook = true;
    lagMark(LAG_M_WORLD);

    bldg3dPaint(lk->world, facPix);
    uploadPix(&bldgTex, BLDG_ATLAS, BLDG_ATLAS, facPix);
    FacadeInput in;
    in.world = lk->world;
    memcpy(in.look, lk->look, sizeof in.look);
    memcpy(in.partnerLook, lk->partnerLook, sizeof in.partnerLook);
    in.trophies = lk->trophies;
    in.nTrophies = lk->nTrophies;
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
    plaza3dBake(lk->world, pal.grass, pal.grassTop, facPix);
    plazaUpload();
    deco3dBake(lk->world);                        // this world's voxel decorations
    entrance3dBake(lk->world, txPix);             // the cave entrance: its tiles and its shape
    uploadPix(&gateTex, GATE_ATLAS, GATE_ATLAS, txPix);
    celSkyGpuWorld(lk->world);                    // the Celestial World's galaxy (loads once)
}

// ---- per frame ----
static void flushRange(const void* p, unsigned bytes) { GSPGPU_FlushDataCache(p, bytes); }
static void shopTexUpload(void) {               // a Shop's materials were painted (once per world you visit)
    const uint32_t* pix = skTexFresh();
    if (!pix) return;
    lagMark(LAG_M_SHOP);
    if (!shopTexReady && C3D_TexInit(&shopTex, SK_TEX, SK_TEX, GPU_RGBA5551)) {
        C3D_TexSetFilter(&shopTex, GPU_NEAREST, GPU_NEAREST);
        C3D_TexSetWrap(&shopTex, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);
        shopTexReady = true;
        texFor[TEX_SHOP] = &shopTex;
    }
    if (shopTexReady) {
        u16* dst = (u16*)shopTex.data;
        for (int y = 0; y < SK_TEX; y++)
            for (int x = 0; x < SK_TEX; x++) {
                u32 p = pix[y * SK_TEX + x];
                u32 tile = ((y >> 3) * (SK_TEX >> 3) + (x >> 3)) << 6;
                u32 m = (x & 1) | ((y & 1) << 1) | ((x & 2) << 1) | ((y & 2) << 2) | ((x & 4) << 2) | ((y & 4) << 3);
                dst[tile + m] = (u16)((p >> 27) << 11 | (p >> 19 & 31) << 6 | (p >> 11 & 31) << 1 | (p >> 7 & 1));
            }
        C3D_TexFlush(&shopTex);
    }
    skTexDone();
}
void gfx3dUpload(void) {
    if (!ready) return;
    bool fresh = meshBuildId() != flushedId;
    flushedId = meshBuildId();
    {   // the static town layer: flushed once after each bake
        static unsigned stSeen;
        unsigned ver;
        meshStaticBuffer(&stDraw, &stDrawQuads, &ver);
        if (ver != stSeen && stDraw && stDrawQuads > 0) GSPGPU_FlushDataCache(stDraw, sizeof(VtxS) * 4 * stDrawQuads);
        stSeen = ver;
        static unsigned mdSeen;                      // ... and the placed models
        meshModelsBuffer(&mdDraw, &mdDrawQuads, &ver);
        if (ver != mdSeen && mdDraw && mdDrawQuads > 0) { GSPGPU_FlushDataCache(mdDraw, sizeof(VtxS) * 4 * mdDrawQuads); mdSeen = ver; }
    }
    meshLayerFlushed(flushRange);                    // room layers baked since the last frame
    shopTexUpload();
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
        lagMark(LAG_M_BOARD);
        if (boardTexReady) {
            if (texFor[TEX_BOARD] != &boardTex) { boardX0 = boardY0 = 0; boardX1 = boardW; boardY1 = boardH; }   // first time: all of it
            u32* dst = (u32*)boardTex.data;          // only the rows that changed (8x8 tiles, Morton order inside)
            for (int y = boardY0 & ~7; y < boardY1 && y < boardH; y++)
                for (int x = boardX0; x < boardX1; x++) {
                    u32 tile = ((y >> 3) * (boardW >> 3) + (x >> 3)) << 6;
                    u32 m = (x & 1) | ((y & 1) << 1) | ((x & 2) << 1) | ((y & 2) << 2) | ((x & 4) << 2) | ((y & 4) << 3);
                    dst[tile + m] = boardPix[y * boardW + x];
                }
            GSPGPU_FlushDataCache(dst + (boardY0 >> 3) * boardW * 8, ((boardY1 + 7) / 8 - (boardY0 >> 3)) * boardW * 8 * sizeof(u32));
            texFor[TEX_BOARD] = &boardTex;
        }
        boardPix = NULL;
    }
}

// The boards' writing changed: uploaded at the next gfx3dUpload (pix must stay valid until then)
void gfx3dSetBoardTex(const uint32_t* pix, int w, int h, int x0, int x1, int y0, int y1) {
    if (!ready || !pix) return;
    if (boardPix) {                                  // not uploaded yet: merge
        if (y0 > boardY0) y0 = boardY0;
        if (y1 < boardY1) y1 = boardY1;
        if (x0 > boardX0) x0 = boardX0;
        if (x1 < boardX1) x1 = boardX1;
    }
    boardPix = pix; boardW = w; boardH = h; boardX0 = x0 < 0 ? 0 : x0; boardX1 = x1 > w ? w : x1; boardY0 = y0 < 0 ? 0 : y0; boardY1 = y1 > h ? h : y1;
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

static bool skyClear;                      // the screen has the color for it already: the cave's fog, or the sky's at the horizon
u32 gfx3dSkyClear(const C3Camera* cam) {
    skyClear = true;
    return cam->inCave ? C2D_Color32(5, 5, 8, 255) : skyClearColor();
}
void gfx3dDrawSky(const C3Camera* cam, int frame) { gfx3dDrawSkyEye(cam, frame, 0.0f); }

// The 2D town's animated sky wrapped round the camera (scenery.c drawSky3D): each
// world's clouds, flyers, sun/moon, stars and extras. iod as for gfx3dDrawWorld:
// the sky sits at infinity, so each eye just shifts it sideways.
// The Celestial World's galaxy is drawn by the graphics chip (celsky_gpu.c), with only the town's events on top.
static bool galaxy;                                // this eye's sky was it
static void projMtx(const C3Camera* cam, float iod, C3D_Mtx* m) {     // (filming: nothing is close, and the screen's 16-bit depth goes 5 times as far)
    Mtx_PerspStereoTilt(m, C3D_AngleFromDegrees(C3_FOVY_DEG), C3D_AspectRatioTop, cam->filming ? 0.5f : 0.1f, 200.0f, iod, 3.0f, false);
}
void gfx3dDrawSkyEye(const C3Camera* cam, int frame, float iod) {
    // citro2d normally writes depth (0.5 at z = 0), which would hide every 3D pixel farther than
    // a few cm (GPU_GREATER): the sky must only write color. Applies when C2D_Flush draws it.
    C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR);
    bool cleared = skyClear;
    skyClear = galaxy = false;
    if (cam->inCave) {                               // = the cave's fog color
        if (!cleared) C2D_DrawRectSolid(0, 0, 0, 400, 240, C2D_Color32(5, 5, 8, 255));
        return;
    }
    float sunP, moonP; int world;
    sceneryCelestial(&sunP, &moonP, &world);
    if (celSkyOn && world == CSKY_WORLD) {
        C3D_Mtx proj;
        projMtx(cam, iod, &proj);
        C2D_Flush();
        celSkyGpuDraw(cam, &proj, frame, iod, cleared, ibo);
        gfx3dRestore2D();
        galaxy = true;
    }
    float f = 1.0f / tanf(C3_FOVY_DEG * (float)M_PI / 360.0f), fx = f / (400.0f / 240.0f);
    drawSky3D(cam->yaw, cam->pitch, floorf(iod * 0.5f * (1.0f / 3.0f) * fx * 200.0f + 0.5f), frame);
}

// ---- world ----
static u32 abgr(const float c[3], int a) {
    int r = (int)(c[0] * 255), g = (int)(c[1] * 255), b = (int)(c[2] * 255);
    r = r < 0 ? 0 : r > 255 ? 255 : r; g = g < 0 ? 0 : g > 255 ? 255 : g; b = b < 0 ? 0 : b > 255 ? 255 : b;
    return ((u32)a << 24) | ((u32)b << 16) | ((u32)g << 8) | (u32)r;
}

// TexEnv for the world: texture x vertex color x2, then fog
static void setWorldEnv(const C3Camera* cam, bool water) {
    C3D_TexEnv* e = C3D_GetTexEnv(0);
    // stage 0: texture x light (x2, so lamps can over-brighten); alpha = texture (alpha test)
    C3D_TexEnvInit(e);
    C3D_TexEnvSrc(e, C3D_RGB, GPU_TEXTURE0, GPU_PRIMARY_COLOR, 0);
    C3D_TexEnvFunc(e, C3D_RGB, GPU_MODULATE);
    C3D_TexEnvScale(e, C3D_RGB, GPU_TEVSCALE_2);
    C3D_TexEnvSrc(e, C3D_Alpha, GPU_TEXTURE0, 0, 0);
    C3D_TexEnvFunc(e, C3D_Alpha, GPU_REPLACE);
    // then: fade to the fog color by the vertex alpha (1 = clear)
    e = C3D_GetTexEnv(1);
    C3D_TexEnvInit(e);
    C3D_TexEnvSrc(e, C3D_RGB, GPU_PREVIOUS, GPU_CONSTANT, GPU_PRIMARY_COLOR);
    C3D_TexEnvOpRgb(e, GPU_TEVOP_RGB_SRC_COLOR, GPU_TEVOP_RGB_SRC_COLOR, GPU_TEVOP_RGB_SRC_ALPHA);
    C3D_TexEnvFunc(e, C3D_RGB, GPU_INTERPOLATE);
    if (water) C3D_TexEnvSrc(e, C3D_Alpha, GPU_CONSTANT, 0, 0);
    else       C3D_TexEnvSrc(e, C3D_Alpha, GPU_PREVIOUS, 0, 0);
    C3D_TexEnvFunc(e, C3D_Alpha, GPU_REPLACE);
    C3D_TexEnvColor(e, abgr(cam->fogColor, water ? 0xB8 : 0xFF));
    for (int i = 2; i < 6; i++) C3D_TexEnvInit(C3D_GetTexEnv(i));
}
// The light the vertex shader puts on what's baked (sky = the outdoor light, lamp = the lamp posts').
// sky NULL: this frame's own batches, whose colors are lit already
static void setLight(const float* sky, const float* lamp) {
    const float k = 255.0f / 128.0f;                  // bytes come in as 0..255, 128 = 1.0
    if (!sky) {
        C3D_FVUnifSet(GPU_VERTEX_SHADER, uSky, 1.0f, 1.0f, 1.0f, 0.0f);
        C3D_FVUnifSet(GPU_VERTEX_SHADER, uLamp, 0.0f, 0.0f, 0.0f, 0.0f);
        C3D_FVUnifSet(GPU_VERTEX_SHADER, uScale, 1.0f, 1.0f, 1.0f, 0.0f);
        return;
    }
    C3D_FVUnifSet(GPU_VERTEX_SHADER, uSky, sky[0], sky[1], sky[2], 0.0f);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, uLamp, lamp ? lamp[0] : 0.0f, lamp ? lamp[1] : 0.0f, lamp ? lamp[2] : 0.0f, 0.0f);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, uScale, k / 255.0f, k / 255.0f, k / 255.0f, 1.0f / 255.0f);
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
    C3D_FVUnifSet(GPU_VERTEX_SHADER, uAttrScale, 1.0f, 1.0f, 1.0f, 0.0f);

    setWorldEnv(cam, water);
    setLight(NULL, NULL);
}

static void drawBatch(int t) {
    int quads = vcount[t] / 4;
    if (quads <= 0 || !texFor[t]) return;
    C3D_TexBind(0, texFor[t]);
    C3D_BufInfo* bi = C3D_GetBufInfo();
    BufInfo_Init(bi);
    BufInfo_Add(bi, vdraw[t], sizeof(Vtx3), 3, 0x210);
    C3D_DrawElements(GPU_TRIANGLES, quads * 6, C3D_UNSIGNED_SHORT, ibo);
    lagQuads(LAG_Q_LIVE, quads);
}

// Runs of quads out of a baked buffer (VtxS)
static void drawRuns(const VtxS* v, int quads, const int* first, const int* count, int n, int what) {   // what: LAG_Q_*, for the lag log
    for (int r = 0; r < n; r++)
        for (int q = first[r], left = count[r]; left > 0;) {
            int k = left > MESH_MAX_QUADS ? MESH_MAX_QUADS : left;
            if (q + k > quads) break;
            C3D_BufInfo* bi = C3D_GetBufInfo();
            BufInfo_Init(bi);
            BufInfo_Add(bi, v + q * 4, sizeof(VtxS), 3, 0x210);
            C3D_DrawElements(GPU_TRIANGLES, k * 6, C3D_UNSIGNED_SHORT, ibo);
            lagQuads(what, k);
            q += k; left -= k;
        }
}
// The plaza floor (plaza3d.h): its alpha isn't see-through but how a pixel shines. Class 0 = the floor, lit like the rest.
// Class 1 = the same faces again, only the pixels that glow: from nightfall on they go from the outdoor light to their own
static void plazaDraw(int cls, const float lit[3], const VtxS* v, int quads, const int* first, const int* count, int n) {
    C3D_TexEnv* e = C3D_GetTexEnv(0);
    if (cls == 0) C3D_TexEnvScale(e, C3D_Alpha, GPU_TEVSCALE_2);     // PZ_SOLID (0xA0) becomes solid
    else {
        float k = meshLampsColor()[0] / 1.8f, own = plaza3dGlow((int)meshBuildId()), g[3];
        for (int i = 0; i < 3; i++) g[i] = lit[i] + (own - lit[i]) * (meshLampsOn() ? k : 0);
        setLight(g, NULL);
        C3D_AlphaTest(true, GPU_GREATER, 0xD0);
        C3D_DepthTest(true, GPU_GEQUAL, GPU_WRITE_COLOR);            // (exactly where the floor is)
    }
    drawRuns(v, quads, first, count, n, LAG_Q_BAKED);
    if (cls == 0) C3D_TexEnvScale(C3D_GetTexEnv(0), C3D_Alpha, GPU_TEVSCALE_1);
    else {
        static const float one[3] = { 1, 1, 1 };
        setLight(one, NULL);
        C3D_AlphaTest(true, GPU_GREATER, 0x80);
        C3D_DepthTest(true, GPU_GREATER, GPU_WRITE_ALL);
    }
}
// The static town layer (mesh3d.h), only the cells in view, and the placed models. Class 0 (lit) quads
// get the outdoor light and the lamp posts' in the vertex shader, class 1 (glowing) ones are drawn as they are.
static void drawStatic(void) {
    static int first[MESH_RUNS], count[MESH_RUNS];
    static const float one[3] = { 1, 1, 1 };
    float lit[3];
    meshStaticLight(lit);
    for (int i = 0; i < 3; i++) lit[i] = lit[i] < 0 ? 0 : lit[i] > 1 ? 1 : lit[i];
    C3D_SetAttrInfo(&attrS);
    if (stDraw && meshStaticOn())
        for (int cls = 0; cls < 2; cls++) {
            setLight(cls == 0 ? lit : one, cls == 0 ? meshLampsColor() : NULL);
            for (int t = 0; t < NUM_TEX3; t++) {
                if (t == TEX_SKYLINE || t == TEX_WATER || t == TEX_GLOW || !texFor[t]) continue;
                int n = meshStaticRuns(t, cls, first, count, MESH_RUNS);
                if (n <= 0) continue;
                C3D_TexBind(0, texFor[t]);
                if (t == TEX_PLAZA) plazaDraw(cls, lit, stDraw, stDrawQuads, first, count, n);
                else drawRuns(stDraw, stDrawQuads, first, count, n, LAG_Q_BAKED);
            }
        }
    if (mdDraw && mdDrawQuads > 0) {
        C3D_TexBind(0, texFor[TEX_VOXW]);
        for (int k = 0; k < MESH_MK_KINDS; k++) {
            int n = meshModelsRuns(k, first, count, MESH_RUNS);
            if (n <= 0) continue;
            setLight(meshModelsLightOf(k), k == MESH_MK_LIT ? meshLampsColor() : NULL);
            drawRuns(mdDraw, mdDrawQuads, first, count, n, LAG_Q_MODELS);
        }
    }
}
// The lamps' halos: added on top of everything, tested against depth but never writing it
static void drawGlow(void) {
    if (vcount[TEX_GLOW] <= 0) return;
    C3D_TexEnv* e = C3D_GetTexEnv(0);                  // color = the vertex's x2, strength = the texture's x (1 - fog)
    C3D_TexEnvInit(e);
    C3D_TexEnvSrc(e, C3D_RGB, GPU_PRIMARY_COLOR, 0, 0);
    C3D_TexEnvFunc(e, C3D_RGB, GPU_REPLACE);
    C3D_TexEnvScale(e, C3D_RGB, GPU_TEVSCALE_2);
    C3D_TexEnvSrc(e, C3D_Alpha, GPU_TEXTURE0, GPU_PRIMARY_COLOR, 0);
    C3D_TexEnvFunc(e, C3D_Alpha, GPU_MODULATE);
    C3D_TexEnvInit(C3D_GetTexEnv(1));
    C3D_AlphaTest(false, GPU_ALWAYS, 0);
    C3D_DepthTest(true, GPU_GREATER, GPU_WRITE_COLOR);
    C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE, GPU_ZERO, GPU_ONE);
    drawBatch(TEX_GLOW);
}

// The room layers (mesh3d.h): a run of quads for every stretch in view
static void drawLayers(const C3Camera* cam) {
    const MeshLayerRun* r;
    int n = meshLayerRuns(&r), tex = -1;
    float oz = 1e9f;
    if (n <= 0) return;
    C3D_SetAttrInfo(&attrRoom);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, uAttrScale, ROOMV_POS, ROOMV_UV, 0.0f, 0.0f);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, uScale, ROOMV_RGB, ROOMV_RGB, ROOMV_RGB, 0.0f);     // (the light: 1 x sky, no lamps)
    for (int i = 0; i < n; i++) {
        if (!texFor[r[i].tex]) continue;
        if (r[i].oz != oz) {
            C3D_Mtx v;
            oz = r[i].oz;
            viewMtx(cam, oz, &v);
            C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, uView, &v);
        }
        if (r[i].tex != tex) { tex = r[i].tex; C3D_TexBind(0, texFor[tex]); }
        for (int q = r[i].first, left = r[i].count; left > 0;) {
            int k = left > MESH_MAX_QUADS ? MESH_MAX_QUADS : left;
            C3D_BufInfo* bi = C3D_GetBufInfo();
            BufInfo_Init(bi);
            BufInfo_Add(bi, r[i].v + q * 4, sizeof(RoomVtx), 3, 0x210);
            C3D_DrawElements(GPU_TRIANGLES, k * 6, C3D_UNSIGNED_SHORT, ibo);
            lagQuads(LAG_Q_ROOM, k);
            q += k; left -= k;
        }
    }
    C3D_SetAttrInfo(&attr);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, uAttrScale, 1.0f, 1.0f, 1.0f, 0.0f);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, uScale, 1.0f, 1.0f, 1.0f, 0.0f);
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
    C3D_FVUnifSet(GPU_VERTEX_SHADER, uAttrScale, 1.0f, 1.0f, 1.0f, 0.0f);
    setLight(NULL, NULL);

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

static const C3Camera* hookCam;
void gfx3dHookOriginZ(float z) {
    C3D_Mtx v;
    viewMtx(hookCam, z, &v);
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, uView, &v);
}
void gfx3dDrawWorld(const C3Camera* cam, float iod, Gfx3dHook hook) {
    if (!ready) return;
    hookCam = cam;
    C2D_Flush();
    C3D_Mtx proj, view, bview;                      // world coordinates; the batches' own (mesh3d.h meshSetOriginZ)
    projMtx(cam, iod, &proj);
    viewMtx(cam, 0.0f, &view);
    viewMtx(cam, meshOriginZ(), &bview);
    float inv = 1.0f / (cam->fogFar - cam->fogNear);

    if (galaxy) celSkyGpuRidge(cam, &proj, &view, ibo);
    bindWorld(&proj, &bview, cam, false);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, uFog, 0.0f, 0.0f, 0.0f, 0.0f);       // the skyline never fogs
    drawBatch(TEX_SKYLINE);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, uFog, cam->fogNear, -inv, 0.0f, 0.0f);
    for (int t = 0; t < NUM_TEX3; t++)
        if (t != TEX_SKYLINE && t != TEX_WATER && t != TEX_GLOW) drawBatch(t);
    drawLayers(cam);
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, uView, &bview);
    if (meshStaticOn()) {
        C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, uView, &view);
        drawStatic();
        bindWorld(&proj, &bview, cam, false);
    }

    if (hook) {
        C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, uView, &view);      // what a hook draws is in world coordinates, not from meshOriginZ on
        hook(0, &proj, &view);
        bindWorld(&proj, &view, cam, false);
    }
    if (vcount[TEX_WATER] > 0) {
        bindWorld(&proj, &bview, cam, true);
        C3D_FVUnifSet(GPU_VERTEX_SHADER, uFog, cam->fogNear, -inv, 0.0f, 0.0f);
        drawBatch(TEX_WATER);
    }
    if (vcount[TEX_GLOW] > 0) {
        bindWorld(&proj, &bview, cam, false);
        C3D_FVUnifSet(GPU_VERTEX_SHADER, uFog, cam->fogNear, -inv, 0.0f, 0.0f);
        drawGlow();
    }
    if (galaxy && meshStaticOn()) celSkyGpuDust(cam, &proj, iod != 0.0f, ibo);
    if (hook) hook(1, &proj, &view);
    gfx3dRestore2D();
}
