// The Celestial World's sky on the 3DS graphics chip. See celsky.h for what's in it and celsky_gpu.h.
// tools/celsky_sw.h does the same for the PC previews: change both.
#include "celsky_gpu.h"
#include "celsky.h"
#include "scenery.h"
#include "laglog.h"
#include "celsky_shbin.h"
#include "celdust_shbin.h"
#include <math.h>
#include <string.h>

typedef struct { DVLB_s* dvlb; shaderProgram_s prog; int proj, view; } Shader;
static Shader sky, dust;
static int    uTint, uTwink, uUvOff, uOff, uSize, uOrg, uFade, uColA, uColB;
static C3D_AttrInfo attr;
static C3D_Tex tex[CSKY_PICS];
static CelVtx* still;                   // uploaded once
static CelVtx* moving[2];               // this frame's and the last one's
static int     cur, nMoving, skyFrame;
static CelSkyLook look;
static bool    tried;

// ---- loading ----
static const GPU_TEXCOLOR FMT[CSKY_PICS] = { GPU_RGB565, GPU_RGBA8, GPU_RGBA8, GPU_L8 };
#define STRIP 16                        // rows sent at a time (whole 8 x 8 tiles)
typedef struct { int pic; u8* buf; } Load;
static void loadRow(int y, const uint32_t* px, void* ctx) {
    const Load* l = (const Load*)ctx;
    int w = CEL_SKY_PIC[l->pic].w, sy = y % STRIP;
    for (int x = 0; x < w; x++) {       // 8x8 tiles, Morton order inside (as gfx3d.c)
        u32 at = (u32)((sy >> 3) * (w >> 3) + (x >> 3)) << 6 | (x & 1) | (y & 1) << 1 | (x & 2) << 1 | (y & 2) << 2 | (x & 4) << 2 | (y & 4) << 3;
        uint32_t p = px[x];
        if (FMT[l->pic] == GPU_RGBA8)       ((u32*)l->buf)[at] = p;
        else if (FMT[l->pic] == GPU_RGB565) ((u16*)l->buf)[at] = (u16)((p >> 27) << 11 | (p >> 18 & 63) << 5 | (p >> 11 & 31));
        else                                l->buf[at] = (u8)(p >> 24);
    }
    if (sy != STRIP - 1) return;
    u32 bytes = tex[l->pic].size / (u32)CEL_SKY_PIC[l->pic].h * STRIP;
    GSPGPU_FlushDataCache(l->buf, bytes);
    C3D_SyncTextureCopy((u32*)l->buf, 0, (u32*)((u8*)tex[l->pic].data + (u32)(y / STRIP) * bytes), 0, bytes, 8);
}
static bool shaderLoad(Shader* s, const u8* bin, u32 size) {
    s->dvlb = DVLB_ParseFile((u32*)bin, size);
    if (!s->dvlb) return false;
    shaderProgramInit(&s->prog);
    shaderProgramSetVsh(&s->prog, &s->dvlb->DVLE[0]);
    s->proj = shaderInstanceGetUniformLocation(s->prog.vertexShader, "projection");
    s->view = shaderInstanceGetUniformLocation(s->prog.vertexShader, "modelView");
    return true;
}
static bool load(void) {
    if (!shaderLoad(&sky, celsky_shbin, celsky_shbin_size) || !shaderLoad(&dust, celdust_shbin, celdust_shbin_size)) return false;
    uTint = shaderInstanceGetUniformLocation(sky.prog.vertexShader, "tint");
    uTwink = shaderInstanceGetUniformLocation(sky.prog.vertexShader, "twink");
    uUvOff = shaderInstanceGetUniformLocation(sky.prog.vertexShader, "uvOff");
    uOff = shaderInstanceGetUniformLocation(dust.prog.vertexShader, "boxOff");
    uSize = shaderInstanceGetUniformLocation(dust.prog.vertexShader, "boxSize");
    uOrg = shaderInstanceGetUniformLocation(dust.prog.vertexShader, "boxOrg");
    uFade = shaderInstanceGetUniformLocation(dust.prog.vertexShader, "fade");
    uColA = shaderInstanceGetUniformLocation(dust.prog.vertexShader, "colA");
    uColB = shaderInstanceGetUniformLocation(dust.prog.vertexShader, "colB");
    AttrInfo_Init(&attr);
    AttrInfo_AddLoader(&attr, 0, GPU_FLOAT, 3);
    AttrInfo_AddLoader(&attr, 1, GPU_FLOAT, 2);
    AttrInfo_AddLoader(&attr, 2, GPU_UNSIGNED_BYTE, 4);
    // what the loaders read must be the whole vertex, or a real 3DS freezes at the first draw (3dbrew: GPU/Pitfalls)
    _Static_assert(sizeof(CelVtx) == 3 * 4 + 2 * 4 + 4, "no gaps in a vertex");

    still = (CelVtx*)linearAlloc(sizeof(CelVtx) * 4 * CSKY_Q_STILL);
    for (int i = 0; i < 2; i++) moving[i] = (CelVtx*)linearAlloc(sizeof(CelVtx) * 4 * CSKY_Q_MOVING);
    if (!still || !moving[0] || !moving[1]) return false;
    celSkyStill(still);
    GSPGPU_FlushDataCache(still, sizeof(CelVtx) * 4 * CSKY_Q_STILL);

    for (int p = 0; p < CSKY_PICS; p++) {
        if (!C3D_TexInitVRAM(&tex[p], (u16)CEL_SKY_PIC[p].w, (u16)CEL_SKY_PIC[p].h, FMT[p])) return false;
        C3D_TexSetFilter(&tex[p], GPU_LINEAR, GPU_LINEAR);
        C3D_TexSetWrap(&tex[p], p == CSKY_SPRITES ? GPU_CLAMP_TO_EDGE : GPU_REPEAT, p == CSKY_WISPS ? GPU_REPEAT : GPU_CLAMP_TO_EDGE);
    }
    Load l = { 0, (u8*)linearAlloc(1024 * STRIP * 4) };
    if (!l.buf) return false;
    for (l.pic = 0; l.pic < CSKY_PICS; l.pic++) celSkyUnpack(l.pic, loadRow, &l);
    linearFree(l.buf);
    return true;
}
void celSkyGpuExit(void) {
    celSkyOn = false;
    for (int p = 0; p < CSKY_PICS; p++) if (tex[p].data) C3D_TexDelete(&tex[p]);
    memset(tex, 0, sizeof tex);
    if (still) linearFree(still);
    for (int i = 0; i < 2; i++) if (moving[i]) linearFree(moving[i]);
    still = moving[0] = moving[1] = NULL;
    Shader* const all[2] = { &sky, &dust };
    for (int i = 0; i < 2; i++) if (all[i]->dvlb) { shaderProgramFree(&all[i]->prog); DVLB_Free(all[i]->dvlb); all[i]->dvlb = NULL; }
}
void celSkyGpuWorld(int world) {
    if (world != CSKY_WORLD || tried) return;
    tried = true;
    celSkyOn = load();
    if (!celSkyOn) celSkyGpuExit();     // no room: scenery.c's own sky
}

// ---- drawing ----
static u32 rgb(const float c[3], float k) {
    u32 o = 0xFF000000u;
    for (int i = 0; i < 3; i++) { int v = (int)(c[i] * k * 255 + 0.5f); o |= (u32)(v < 0 ? 0 : v > 255 ? 255 : v) << (8 * i); }
    return o;
}
static void run(const CelVtx* v, int quads, const u16* quadIdx) {
    if (quads <= 0) return;
    C3D_BufInfo* bi = C3D_GetBufInfo();
    BufInfo_Init(bi);
    BufInfo_Add(bi, v, sizeof(CelVtx), 3, 0x210);
    C3D_DrawElements(GPU_TRIANGLES, quads * 6, C3D_UNSIGNED_SHORT, quadIdx);
    lagQuads(LAG_Q_LIVE, quads);
}
static void bindSky(const C3D_Mtx* proj, const C3D_Mtx* view) {
    C3D_BindProgram(&sky.prog);
    C3D_SetAttrInfo(&attr);
    C3D_CullFace(GPU_CULL_NONE);
    C3D_AlphaTest(false, GPU_ALWAYS, 0);
    C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR);
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, sky.proj, proj);
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, sky.view, view);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, uTint, 1, 1, 1, 1);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, uTwink, 0, 0, 0, 0);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, uUvOff, 0, 0, 0, 0);
    for (int i = 0; i < 6; i++) C3D_TexEnvInit(C3D_GetTexEnv(i));
}
static void turned(const C3Camera* cam, float turn, C3D_Mtx* m) {       // round the camera: its turn, not where it is
    Mtx_Identity(m);
    Mtx_RotateX(m, -cam->pitch, true);
    Mtx_RotateY(m, -cam->yaw - turn, true);
}
// texture x color (x2), then the horizon's haze by the vertex alpha
static void envHazed(const float col[3], bool solid) {
    C3D_TexEnv* e = C3D_GetTexEnv(0);
    C3D_TexEnvInit(e);
    C3D_TexEnvSrc(e, C3D_RGB, GPU_TEXTURE0, GPU_CONSTANT, 0);
    C3D_TexEnvFunc(e, C3D_RGB, GPU_MODULATE);
    C3D_TexEnvScale(e, C3D_RGB, GPU_TEVSCALE_2);
    C3D_TexEnvSrc(e, C3D_Alpha, solid ? GPU_CONSTANT : GPU_TEXTURE0, 0, 0);
    C3D_TexEnvFunc(e, C3D_Alpha, GPU_REPLACE);
    C3D_TexEnvColor(e, rgb(col, 0.5f));
    e = C3D_GetTexEnv(1);
    C3D_TexEnvInit(e);
    C3D_TexEnvSrc(e, C3D_RGB, GPU_PREVIOUS, GPU_CONSTANT, GPU_PRIMARY_COLOR);
    C3D_TexEnvOpRgb(e, GPU_TEVOP_RGB_SRC_COLOR, GPU_TEVOP_RGB_SRC_COLOR, GPU_TEVOP_RGB_SRC_ALPHA);
    C3D_TexEnvFunc(e, C3D_RGB, GPU_INTERPOLATE);
    C3D_TexEnvSrc(e, C3D_Alpha, GPU_PREVIOUS, 0, 0);
    C3D_TexEnvFunc(e, C3D_Alpha, GPU_REPLACE);
    C3D_TexEnvColor(e, rgb(look.haze, 1));
}
// The sprites: the texture holds color x alpha already, so light adds to what's behind it and solid things cover it
static void envLight(void) {
    C3D_TexEnv* e = C3D_GetTexEnv(0);
    C3D_TexEnvInit(e);
    C3D_TexEnvSrc(e, C3D_Both, GPU_TEXTURE0, GPU_PRIMARY_COLOR, 0);
    C3D_TexEnvFunc(e, C3D_Both, GPU_MODULATE);
    C3D_TexEnvInit(C3D_GetTexEnv(1));
    C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_ONE, GPU_ONE_MINUS_SRC_ALPHA, GPU_ZERO, GPU_ONE);
}

void celSkyGpuDraw(const C3Camera* cam, const C3D_Mtx* proj, int frame, float iod, const u16* quadIdx) {
    if (iod <= 0.0f || frame != skyFrame) {            // the first eye: what moves is worked out once
        celSkyLook(&look, frame);
        cur ^= 1;
        nMoving = celSkyMoving(moving[cur], cam->yaw, frame);
        GSPGPU_FlushDataCache(moving[cur], sizeof(CelVtx) * 4 * nMoving);
        skyFrame = frame;
    }
    C3D_Mtx view;
    const CelVtx* v = still;
    turned(cam, look.turn, &view);
    bindSky(proj, &view);

    C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_ONE, GPU_ZERO, GPU_ONE, GPU_ZERO);
    envHazed(look.sky, true);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, uTint, 1, 1, 1, 1 - look.veil);
    C3D_TexBind(0, &tex[CSKY_DOME]);
    run(v, CSKY_Q_SKY, quadIdx);
    v += CSKY_Q_SKY * 4;

    if (c3Detail != C3_DETAIL_LOW) {                   // light drifting through the clouds: brightens what's there
        C3D_TexEnv* e = C3D_GetTexEnv(0);
        C3D_TexEnvInit(e);
        C3D_TexEnvSrc(e, C3D_RGB, GPU_TEXTURE0, GPU_CONSTANT, 0);
        C3D_TexEnvFunc(e, C3D_RGB, GPU_MODULATE);
        C3D_TexEnvColor(e, rgb(look.wisp, 1));
        e = C3D_GetTexEnv(1);
        C3D_TexEnvInit(e);
        C3D_TexEnvSrc(e, C3D_RGB, GPU_PREVIOUS, GPU_PRIMARY_COLOR, 0);
        C3D_TexEnvOpRgb(e, GPU_TEVOP_RGB_SRC_COLOR, GPU_TEVOP_RGB_SRC_ALPHA, 0);
        C3D_TexEnvFunc(e, C3D_RGB, GPU_MODULATE);
        C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_DST_COLOR, GPU_ONE, GPU_ZERO, GPU_ONE);
        C3D_FVUnifSet(GPU_VERTEX_SHADER, uTint, 1, 1, 1, 1);
        C3D_FVUnifSet(GPU_VERTEX_SHADER, uUvOff, look.wispOff[0], look.wispOff[1], 0, 0);
        C3D_TexBind(0, &tex[CSKY_WISPS]);
        run(v, CSKY_Q_WISPS, quadIdx);
        C3D_FVUnifSet(GPU_VERTEX_SHADER, uUvOff, 0, 0, 0, 0);
    }
    v += CSKY_Q_WISPS * 4;

    envLight();
    C3D_TexBind(0, &tex[CSKY_SPRITES]);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, uTint, look.star, look.star, look.star, 0);
    for (int h = 0; h < 2; h++, v += CSKY_Q_STARS / 2 * 4) {
        C3D_FVUnifSet(GPU_VERTEX_SHADER, uTwink, look.clock[h], look.twinkle, 0, look.star);
        run(v, CSKY_Q_STARS / 2, quadIdx);
    }
    turned(cam, 0, &view);
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, sky.view, &view);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, uTint, 1, 1, 1, 1);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, uTwink, 0, 0, 0, 0);
    run(moving[cur], nMoving, quadIdx);
}

void celSkyGpuRidge(const C3Camera* cam, const C3D_Mtx* proj, const C3D_Mtx* view, const u16* quadIdx) {
    if (cam->inCave || cam->eye[2] < -1.0f) return;    // (from inside the mine it would show in the dark tunnel)
    bindSky(proj, view);
    envHazed(look.ridge, false);
    C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA, GPU_ZERO, GPU_ONE);
    C3D_TexBind(0, &tex[CSKY_RIDGE]);
    run(still + (CSKY_Q_SKY + CSKY_Q_WISPS + CSKY_Q_STARS) * 4, CSKY_Q_RIDGE, quadIdx);
}

void celSkyGpuDust(const C3Camera* cam, const C3D_Mtx* proj, bool stereo, const u16* quadIdx) {
    if (cam->inCave || cam->caveAmount >= 0.6f) return;
    CelDust d[CSKY_DUSTS];
    float keep = (c3Detail == C3_DETAIL_LOW ? 0.35f : c3Detail == C3_DETAIL_MED ? 0.65f : 1.0f) * (stereo ? 0.7f : 1.0f);   // (3D slider up: all of it is drawn twice)
    int n = celSkyDust(d, cam->eye, skyFrame, keep);
    C3D_Mtx view;
    turned(cam, 0, &view);
    C3D_BindProgram(&dust.prog);
    C3D_SetAttrInfo(&attr);
    C3D_CullFace(GPU_CULL_NONE);
    C3D_AlphaTest(false, GPU_ALWAYS, 0);
    C3D_DepthTest(true, GPU_GREATER, GPU_WRITE_COLOR);
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, dust.proj, proj);
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, dust.view, &view);
    for (int i = 0; i < 6; i++) C3D_TexEnvInit(C3D_GetTexEnv(i));
    envLight();
    C3D_TexBind(0, &tex[CSKY_SPRITES]);
    for (int i = 0; i < n; i++) {
        const CelDust* k = &d[i];
        C3D_FVUnifSet(GPU_VERTEX_SHADER, uOff, k->off[0], k->off[1], k->off[2], k->clock);
        C3D_FVUnifSet(GPU_VERTEX_SHADER, uSize, k->box[0], k->box[1], k->box[2], k->wobble);
        C3D_FVUnifSet(GPU_VERTEX_SHADER, uOrg, k->org[0], k->org[1], k->org[2], k->size);
        C3D_FVUnifSet(GPU_VERTEX_SHADER, uFade, k->far2, k->near2, k->floorZ, 0);
        C3D_FVUnifSet(GPU_VERTEX_SHADER, uColA, k->c1[0], k->c1[1], k->c1[2], 0);
        C3D_FVUnifSet(GPU_VERTEX_SHADER, uColB, k->c2[0] - k->c1[0], k->c2[1] - k->c1[1], k->c2[2] - k->c1[2], 0);
        run(still + (CSKY_Q_STILL - CSKY_Q_DUST + k->first) * 4, k->count, quadIdx);
    }
}
