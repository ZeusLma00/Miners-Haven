// The sky of every world on the 3DS graphics chip. See worldsky.h for what's in it and worldsky_gpu.h.
// tools/worldsky_sw.h does the same for the PC previews: change both.
#include "worldsky_gpu.h"
#include "worldsky.h"
#include "scenery.h"
#include "laglog.h"
#include "worldsky_shbin.h"
#include "skydome_shbin.h"
#include "skydust_shbin.h"
#include <math.h>
#include <string.h>

typedef struct { DVLB_s* dvlb; shaderProgram_s prog; int proj, view; } Shader;
static Shader sky, dome, dust;
static int    uTint, uTwink, uPhase, uWhite, uOff, uSize, uOrg, uFade, uColA, uColB;
static int    uHaze, uMid, uTop, uSun, uGlow, uWax;
static C3D_AttrInfo attr;
static C3D_Tex tex[SKYART_PICS];
static SkyVtx* still;                   // uploaded once a world
static SkyVtx* moving[2];               // this frame's and the last one's
static int     cur, nMoving, skyFrame, here = -1;
static WorldSkyLook look;
static bool    ready, tried;

// ---- loading ----
// The three textures are the same for every world, only what's painted on them changes: DOME (16 bits a pixel: the
// Celestial World's colors, or the others' clouds and night lights), RIDGE and SPRITES
static GPU_TEXCOLOR fmtOf(int world, int pic) { return pic != SKYART_DOME ? GPU_RGBA8 : world == SKY_CELESTIAL ? GPU_RGB565 : GPU_RGBA4; }
#define STRIP 16                        // rows sent at a time (whole 8 x 8 tiles)
typedef struct { int pic, w, h; u8* buf; } Load;
static void loadRow(int y, const uint32_t* px, void* ctx) {
    const Load* l = (const Load*)ctx;
    const int w = l->w, sy = y % STRIP;
    const GPU_TEXCOLOR fmt = tex[l->pic].fmt;
    static const u8 MORTON[8] = { 0, 1, 4, 5, 16, 17, 20, 21 };                    // 8x8 tiles, Morton order inside (as gfx3d.c)
    u32 row = (u32)((sy >> 3) * (w >> 3)) << 6 | (u32)MORTON[y & 7] << 1;
    if (fmt == GPU_RGBA8)
        for (int x = 0; x < w; x++) ((u32*)l->buf)[row + ((u32)(x >> 3) << 6) + MORTON[x & 7]] = px[x];
    else if (fmt == GPU_RGBA4)
        for (int x = 0; x < w; x++) { uint32_t p = px[x]; ((u16*)l->buf)[row + ((u32)(x >> 3) << 6) + MORTON[x & 7]] = (u16)((p >> 28) << 12 | (p >> 20 & 15) << 8 | (p >> 12 & 15) << 4 | (p >> 4 & 15)); }
    else
        for (int x = 0; x < w; x++) { uint32_t p = px[x]; ((u16*)l->buf)[row + ((u32)(x >> 3) << 6) + MORTON[x & 7]] = (u16)((p >> 27) << 11 | (p >> 18 & 63) << 5 | (p >> 11 & 31)); }
    if (sy != STRIP - 1) return;
    u32 bytes = tex[l->pic].size / (u32)l->h * STRIP;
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
static bool init(void) {
    if (!shaderLoad(&sky, worldsky_shbin, worldsky_shbin_size) || !shaderLoad(&dome, skydome_shbin, skydome_shbin_size) || !shaderLoad(&dust, skydust_shbin, skydust_shbin_size)) return false;
    uTint = shaderInstanceGetUniformLocation(sky.prog.vertexShader, "tint");
    uTwink = shaderInstanceGetUniformLocation(sky.prog.vertexShader, "twink");
    uPhase = shaderInstanceGetUniformLocation(sky.prog.vertexShader, "phase");
    uWhite = shaderInstanceGetUniformLocation(sky.prog.vertexShader, "white");
    uHaze = shaderInstanceGetUniformLocation(dome.prog.vertexShader, "haze");
    uMid = shaderInstanceGetUniformLocation(dome.prog.vertexShader, "midUp");
    uTop = shaderInstanceGetUniformLocation(dome.prog.vertexShader, "topUp");
    uSun = shaderInstanceGetUniformLocation(dome.prog.vertexShader, "sun");
    uGlow = shaderInstanceGetUniformLocation(dome.prog.vertexShader, "glow");
    uWax = shaderInstanceGetUniformLocation(dome.prog.vertexShader, "twink");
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
    _Static_assert(sizeof(SkyVtx) == 3 * 4 + 2 * 4 + 4, "no gaps in a vertex");

    still = (SkyVtx*)linearAlloc(sizeof(SkyVtx) * 4 * WSKY_Q_STILL);
    for (int i = 0; i < 2; i++) moving[i] = (SkyVtx*)linearAlloc(sizeof(SkyVtx) * 4 * WSKY_Q_MOVING);
    if (!still || !moving[0] || !moving[1]) return false;
    for (int p = 0; p < SKYART_PICS; p++) {
        const SkyPic* a = &worldSkyArt(SKY_CELESTIAL)->pic[p];
        if (!C3D_TexInitVRAM(&tex[p], (u16)a->w, (u16)a->h, fmtOf(SKY_CELESTIAL, p))) return false;
        C3D_TexSetFilter(&tex[p], GPU_LINEAR, GPU_LINEAR);
        C3D_TexSetWrap(&tex[p], p == SKYART_SPRITES ? GPU_CLAMP_TO_EDGE : GPU_REPEAT, GPU_CLAMP_TO_EDGE);
    }
    return true;
}
// This world's art over the last one's (about 0.1 s). Only between frames
static bool load(int world) {
    u8* buf = (u8*)linearAlloc(1024 * STRIP * 4);
    if (!buf) return false;
    bool ok = true;
    for (int p = 0; p < SKYART_PICS && ok; p++) {
        const SkyPic* a = &worldSkyArt(world)->pic[p];
        Load l = { p, a->w, a->h, buf };
        tex[p].fmt = fmtOf(world, p);
        ok = worldSkyUnpack(world, p, loadRow, &l);
    }
    linearFree(buf);
    if (!ok) return false;
    worldSkyStill(world, still);
    GSPGPU_FlushDataCache(still, sizeof(SkyVtx) * 4 * WSKY_Q_STILL);
    skyFrame = -1;
    return true;
}
void worldSkyGpuExit(void) {
    worldSkyOn = ready = false; here = -1;
    for (int p = 0; p < SKYART_PICS; p++) if (tex[p].data) C3D_TexDelete(&tex[p]);
    memset(tex, 0, sizeof tex);
    if (still) linearFree(still);
    for (int i = 0; i < 2; i++) if (moving[i]) linearFree(moving[i]);
    still = moving[0] = moving[1] = NULL;
    Shader* const all[3] = { &sky, &dome, &dust };
    for (int i = 0; i < 3; i++) if (all[i]->dvlb) { shaderProgramFree(&all[i]->prog); DVLB_Free(all[i]->dvlb); all[i]->dvlb = NULL; }
}
void worldSkyGpuWorld(int world) {
    if (!tried) {
        tried = true;
        ready = init();
        if (!ready) worldSkyGpuExit();  // no room: scenery.c's own sky
    }
    if (!ready || world == here) return;
    here = world;
    worldSkyOn = load(world);
}

// ---- drawing ----
static u32 rgb(const float c[3], float k) {
    u32 o = 0xFF000000u;
    for (int i = 0; i < 3; i++) { int v = (int)(c[i] * k * 255 + 0.5f); o |= (u32)(v < 0 ? 0 : v > 255 ? 255 : v) << (8 * i); }
    return o;
}
static void run(const SkyVtx* v, int quads, const u16* quadIdx) {
    if (quads <= 0) return;
    C3D_BufInfo* bi = C3D_GetBufInfo();
    BufInfo_Init(bi);
    BufInfo_Add(bi, v, sizeof(SkyVtx), 3, 0x210);
    C3D_DrawElements(GPU_TRIANGLES, quads * 6, C3D_UNSIGNED_SHORT, quadIdx);
    lagQuads(LAG_Q_LIVE, quads);
}
// Only the part of something round you that's in front: `per` quads in each of `cols` pieces of it
static void runArc(const SkyVtx* v, int per, int cols, const C3Camera* cam, float turn, const float* from, const u16* quadIdx) {
    int first, n = worldSkyArc(cols, cam->yaw, cam->pitch, turn, from, &first), one = first + n > cols ? cols - first : n;
    run(v + first * per * 4, one * per, quadIdx);
    run(v, (n - one) * per, quadIdx);
}
static void bindSky(const C3D_Mtx* proj, const C3D_Mtx* view) {
    C3D_BindProgram(&sky.prog);
    C3D_CullFace(GPU_CULL_NONE);
    C3D_AlphaTest(false, GPU_ALWAYS, 0);
    C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR);
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, sky.proj, proj);
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, sky.view, view);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, uTint, 1, 1, 1, 1);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, uTwink, 0, 0, 0, 0);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, uPhase, 0, 0, 0, 1);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, uWhite, 0, 0, 0, 0);
}
static void plainEnvs(void) { for (int i = 0; i < 6; i++) C3D_TexEnvInit(C3D_GetTexEnv(i)); }
static void turned(const C3Camera* cam, float turn, C3D_Mtx* m) {       // round the camera: its turn, not where it is
    Mtx_Identity(m);
    Mtx_RotateX(m, -cam->pitch, true);
    Mtx_RotateY(m, -cam->yaw - turn, true);
}
static C3D_TexEnv* env(int stage, u32 color) {
    C3D_TexEnv* e = C3D_GetTexEnv(stage);
    C3D_TexEnvInit(e);
    C3D_TexEnvColor(e, color);
    return e;
}
static u32 rgba(const float c[3], float a) { return (rgb(c, 1) & 0xFFFFFFu) | (u32)(sky01(a) * 255 + 0.5f) << 24; }
// Stages, one after the other. A weather event's light over all of it:
static void envCast(int stage) {
    C3D_TexEnv* e = env(stage, rgba(look.cast, look.cast[3]));
    C3D_TexEnvSrc(e, C3D_RGB, GPU_CONSTANT, GPU_PREVIOUS, GPU_CONSTANT);
    C3D_TexEnvOpRgb(e, GPU_TEVOP_RGB_SRC_COLOR, GPU_TEVOP_RGB_SRC_COLOR, GPU_TEVOP_RGB_SRC_ALPHA);
    C3D_TexEnvFunc(e, C3D_RGB, GPU_INTERPOLATE);
}
// The Celestial World: texture x vertex color (x2), then the horizon's haze by the vertex alpha
static void envGalaxy(void) {
    C3D_TexEnv* e = env(0, 0);
    C3D_TexEnvSrc(e, C3D_RGB, GPU_TEXTURE0, GPU_PRIMARY_COLOR, 0);
    C3D_TexEnvFunc(e, C3D_RGB, GPU_MODULATE);
    C3D_TexEnvScale(e, C3D_RGB, GPU_TEVSCALE_2);
    e = env(1, rgb(look.haze, 1));
    C3D_TexEnvSrc(e, C3D_RGB, GPU_PREVIOUS, GPU_CONSTANT, GPU_PRIMARY_COLOR);
    C3D_TexEnvOpRgb(e, GPU_TEVOP_RGB_SRC_COLOR, GPU_TEVOP_RGB_SRC_COLOR, GPU_TEVOP_RGB_SRC_ALPHA);
    C3D_TexEnvFunc(e, C3D_RGB, GPU_INTERPOLATE);
    envCast(2);
}
// The other worlds: the texture has no colors but four amounts (skyart.h). The open sky is the vertex color S:
//   clouds = R x lit + S x shade;  sky = S to clouds by G;  + B x vertex alpha x light1;  + A x light2
static void envPacked(void) {
    C3D_TexEnv* e = env(0, rgb(look.lit, 1));
    C3D_TexEnvSrc(e, C3D_RGB, GPU_TEXTURE0, GPU_CONSTANT, 0);
    C3D_TexEnvOpRgb(e, GPU_TEVOP_RGB_SRC_R, GPU_TEVOP_RGB_SRC_COLOR, GPU_TEVOP_RGB_SRC_COLOR);
    C3D_TexEnvFunc(e, C3D_RGB, GPU_MODULATE);
    C3D_TexEnvSrc(e, C3D_Alpha, GPU_TEXTURE0, GPU_PRIMARY_COLOR, 0);              // (alpha carries B x vertex alpha along)
    C3D_TexEnvOpAlpha(e, GPU_TEVOP_A_SRC_B, GPU_TEVOP_A_SRC_ALPHA, GPU_TEVOP_A_SRC_ALPHA);
    C3D_TexEnvFunc(e, C3D_Alpha, GPU_MODULATE);
    e = env(1, rgb(look.shade, 1));
    C3D_TexEnvSrc(e, C3D_RGB, GPU_PRIMARY_COLOR, GPU_CONSTANT, GPU_PREVIOUS);
    C3D_TexEnvFunc(e, C3D_RGB, GPU_MULTIPLY_ADD);
    e = env(2, 0);
    C3D_TexEnvSrc(e, C3D_RGB, GPU_PREVIOUS, GPU_PRIMARY_COLOR, GPU_TEXTURE0);
    C3D_TexEnvOpRgb(e, GPU_TEVOP_RGB_SRC_COLOR, GPU_TEVOP_RGB_SRC_COLOR, GPU_TEVOP_RGB_SRC_G);
    C3D_TexEnvFunc(e, C3D_RGB, GPU_INTERPOLATE);
    e = env(3, rgb(look.light1, 1));
    C3D_TexEnvSrc(e, C3D_RGB, GPU_PREVIOUS, GPU_CONSTANT, GPU_PREVIOUS);
    C3D_TexEnvOpRgb(e, GPU_TEVOP_RGB_SRC_ALPHA, GPU_TEVOP_RGB_SRC_COLOR, GPU_TEVOP_RGB_SRC_COLOR);
    C3D_TexEnvFunc(e, C3D_RGB, GPU_MULTIPLY_ADD);
    C3D_TexEnvSrc(e, C3D_Alpha, GPU_TEXTURE0, GPU_PRIMARY_COLOR, 0);              // (now A x how much of light2 there is)
    C3D_TexEnvOpAlpha(e, GPU_TEVOP_A_SRC_ALPHA, look.sway ? GPU_TEVOP_A_ONE_MINUS_SRC_ALPHA : GPU_TEVOP_A_SRC_ALPHA, GPU_TEVOP_A_SRC_ALPHA);
    C3D_TexEnvFunc(e, C3D_Alpha, GPU_MODULATE);
    e = env(4, rgb(look.light2, 1));
    C3D_TexEnvSrc(e, C3D_RGB, GPU_PREVIOUS, GPU_CONSTANT, GPU_PREVIOUS);
    C3D_TexEnvOpRgb(e, GPU_TEVOP_RGB_SRC_ALPHA, GPU_TEVOP_RGB_SRC_COLOR, GPU_TEVOP_RGB_SRC_COLOR);
    C3D_TexEnvFunc(e, C3D_RGB, GPU_MULTIPLY_ADD);
    envCast(5);
}
// The mountains. The texture's alpha is two things: up to a half how much they cover, over it how much they shine by
// themselves (lava, windows), whatever the light. Vertex red = those lights' pulse, vertex alpha = clear of the haze
static void envRidge(void) {
    C3D_TexEnv* e = env(0, (rgb(look.ridge, 0.5f) & 0xFFFFFFu) | 0x80000000u);
    C3D_TexEnvSrc(e, C3D_Both, GPU_TEXTURE0, GPU_CONSTANT, 0);
    C3D_TexEnvFunc(e, C3D_RGB, GPU_MODULATE);
    C3D_TexEnvFunc(e, C3D_Alpha, GPU_SUBTRACT);
    C3D_TexEnvScale(e, C3D_Both, GPU_TEVSCALE_2);
    e = env(1, 0);
    C3D_TexEnvSrc(e, C3D_Alpha, GPU_PREVIOUS, GPU_PRIMARY_COLOR, 0);
    C3D_TexEnvOpAlpha(e, GPU_TEVOP_A_SRC_ALPHA, GPU_TEVOP_A_SRC_R, GPU_TEVOP_A_SRC_ALPHA);
    C3D_TexEnvFunc(e, C3D_Alpha, GPU_MODULATE);
    e = env(2, 0);
    C3D_TexEnvSrc(e, C3D_RGB, GPU_TEXTURE0, GPU_PREVIOUS, GPU_PREVIOUS);
    C3D_TexEnvOpRgb(e, GPU_TEVOP_RGB_SRC_COLOR, GPU_TEVOP_RGB_SRC_COLOR, GPU_TEVOP_RGB_SRC_ALPHA);
    C3D_TexEnvFunc(e, C3D_RGB, GPU_INTERPOLATE);
    C3D_TexEnvSrc(e, C3D_Alpha, GPU_TEXTURE0, 0, 0);
    C3D_TexEnvScale(e, C3D_Alpha, GPU_TEVSCALE_2);
    e = env(3, rgb(look.haze, 1));
    C3D_TexEnvSrc(e, C3D_RGB, GPU_PREVIOUS, GPU_CONSTANT, GPU_PRIMARY_COLOR);
    C3D_TexEnvOpRgb(e, GPU_TEVOP_RGB_SRC_COLOR, GPU_TEVOP_RGB_SRC_COLOR, GPU_TEVOP_RGB_SRC_ALPHA);
    C3D_TexEnvFunc(e, C3D_RGB, GPU_INTERPOLATE);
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

u32 worldSkyGpuClear(void) {
    float haze[3];
    worldSkyHaze(here, haze);
    return rgb(haze, 1);
}
void worldSkyGpuDraw(const C3Camera* cam, const C3D_Mtx* proj, int frame, float iod, bool cleared, const u16* quadIdx) {
    if (iod <= 0.0f || frame != skyFrame) {            // the first eye: what moves is worked out once
        worldSkyLook(here, &look, frame);
        cur ^= 1;
        nMoving = worldSkyMoving(here, moving[cur], &look, cam->eye, cam->yaw, frame);
        GSPGPU_FlushDataCache(moving[cur], sizeof(SkyVtx) * 4 * nMoving);
        skyFrame = frame;
    }
    C3D_Mtx view;
    const SkyVtx* v = still;
    turned(cam, look.turn, &view);
    C3D_SetAttrInfo(&attr);
    C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_ONE, GPU_ZERO, GPU_ONE, GPU_ZERO);
    plainEnvs();
    C3D_TexBind(0, &tex[SKYART_DOME]);
    if (here == SKY_CELESTIAL) {
        bindSky(proj, &view);
        envGalaxy();
        C3D_FVUnifSet(GPU_VERTEX_SHADER, uTint, look.sky[0] * 0.5f, look.sky[1] * 0.5f, look.sky[2] * 0.5f, 1 - look.veil);
        C3D_FVUnifSet(GPU_VERTEX_SHADER, uTwink, look.drift, look.driftBy, 0, 0);
        C3D_FVUnifSet(GPU_VERTEX_SHADER, uPhase, 1, 0, 0, 0);
        C3D_FVUnifSet(GPU_VERTEX_SHADER, uWhite, 1, 1, 1, 0);
        if (!cleared) run(v, WSKY_Q_UNDER, quadIdx);   // (the screen may have the haze's color already)
        runArc(v + WSKY_Q_UNDER * 4, WSKY_ROWS, WSKY_AROUND, cam, look.turn, NULL, quadIdx);
    } else {
        C3D_BindProgram(&dome.prog);
        C3D_CullFace(GPU_CULL_NONE);
        C3D_AlphaTest(false, GPU_ALWAYS, 0);
        C3D_DepthTest(false, GPU_ALWAYS, GPU_WRITE_COLOR);
        envPacked();
        const float ct = cosf(look.turn), st = sinf(look.turn);
        C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, dome.proj, proj);
        C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, dome.view, &view);
        C3D_FVUnifSet(GPU_VERTEX_SHADER, uHaze, look.haze[0], look.haze[1], look.haze[2], 1.0f / SKY_FAR);
        C3D_FVUnifSet(GPU_VERTEX_SHADER, uMid, look.mid[0] - look.haze[0], look.mid[1] - look.haze[1], look.mid[2] - look.haze[2], 0);
        C3D_FVUnifSet(GPU_VERTEX_SHADER, uTop, look.top[0] - look.mid[0], look.top[1] - look.mid[1], look.top[2] - look.mid[2], 0);
        C3D_FVUnifSet(GPU_VERTEX_SHADER, uSun, look.sun[0] * ct + look.sun[2] * st, look.sun[1], -look.sun[0] * st + look.sun[2] * ct, 0);
        C3D_FVUnifSet(GPU_VERTEX_SHADER, uGlow, look.glow[0], look.glow[1], look.glow[2], 0);
        C3D_FVUnifSet(GPU_VERTEX_SHADER, uWax, look.drift, look.driftBy, 0, 0);
        if (!cleared) run(v, WSKY_Q_UNDER, quadIdx);
        runArc(v + WSKY_Q_UNDER * 4, WSKY_ROWS, WSKY_AROUND, cam, look.turn, NULL, quadIdx);
        bindSky(proj, &view);
    }
    v += WSKY_Q_SKY * 4;

    plainEnvs();
    envLight();
    C3D_TexBind(0, &tex[SKYART_SPRITES]);
    const int half = worldSkyStars(here) / 2;
    if (look.star > 0.01f) {
        int at, n = worldSkyArc(WSKY_AROUND, cam->yaw, cam->pitch, look.turn, NULL, &at);
        C3D_FVUnifSet(GPU_VERTEX_SHADER, uTint, look.star, look.star, look.star, 0);
        C3D_FVUnifSet(GPU_VERTEX_SHADER, uPhase, 0, 0, 0, 1);
        C3D_FVUnifSet(GPU_VERTEX_SHADER, uWhite, 0, 0, 0, 0);
        for (int h = 0; h < 2; h++) {
            C3D_FVUnifSet(GPU_VERTEX_SHADER, uTwink, look.clock[h], look.twinkle, 0, look.star);
            for (int k = 0; k < 2; k++) {              // (past the end it goes on from the first)
                int a = k ? 0 : at, b = k ? at + n - WSKY_AROUND : at + n < WSKY_AROUND ? at + n : WSKY_AROUND;
                if (b > a) run(v + (h * half + worldSkyStarsTo(h, a)) * 4, worldSkyStarsTo(h, b) - worldSkyStarsTo(h, a), quadIdx);
            }
        }
    }
    turned(cam, 0, &view);
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, sky.view, &view);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, uTint, 1, 1, 1, 1);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, uTwink, 0, 0, 0, 0);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, uWhite, 0, 0, 0, 0);
    run(moving[cur], nMoving, quadIdx);
}

void worldSkyGpuRidge(const C3Camera* cam, const C3D_Mtx* proj, const C3D_Mtx* view, const u16* quadIdx) {
    if (cam->inCave || cam->eye[2] < -1.0f) return;    // (from inside the mine it would show in the dark tunnel)
    bindSky(proj, view);
    C3D_SetAttrInfo(&attr);
    plainEnvs();
    envRidge();
    C3D_FVUnifSet(GPU_VERTEX_SHADER, uTwink, look.pulse, look.pulseBy, 0, 0);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, uPhase, 1, 0, 0, 0);
    C3D_FVUnifSet(GPU_VERTEX_SHADER, uWhite, 1, 1, 1, 0);
    C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD, GPU_SRC_ALPHA, GPU_ONE_MINUS_SRC_ALPHA, GPU_ZERO, GPU_ONE);
    C3D_TexBind(0, &tex[SKYART_RIDGE]);
    runArc(still + (WSKY_Q_SKY + WSKY_Q_STARS) * 4, 1, WSKY_Q_RIDGE, cam, 0, cam->eye, quadIdx);
}

void worldSkyGpuDust(const C3Camera* cam, const C3D_Mtx* proj, bool stereo, const u16* quadIdx) {
    if (cam->inCave || cam->caveAmount >= 0.6f) return;
    SkyDust d[WSKY_DUSTS];
    float keep = (c3Detail == C3_DETAIL_LOW ? 0.35f : c3Detail == C3_DETAIL_MED ? 0.65f : 1.0f) * (stereo ? 0.7f : 1.0f);   // (3D slider up: all of it is drawn twice)
    int n = worldSkyDust(here, d, cam->eye, cam->yaw, skyFrame, keep);
    C3D_Mtx view;
    turned(cam, 0, &view);
    C3D_BindProgram(&dust.prog);
    C3D_SetAttrInfo(&attr);
    C3D_CullFace(GPU_CULL_NONE);
    C3D_AlphaTest(false, GPU_ALWAYS, 0);
    C3D_DepthTest(true, GPU_GREATER, GPU_WRITE_COLOR);
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, dust.proj, proj);
    C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, dust.view, &view);
    plainEnvs();
    envLight();
    C3D_TexBind(0, &tex[SKYART_SPRITES]);
    for (int i = 0; i < n; i++) {
        const SkyDust* k = &d[i];
        C3D_FVUnifSet(GPU_VERTEX_SHADER, uOff, k->off[0], k->off[1], k->off[2], k->clock);
        C3D_FVUnifSet(GPU_VERTEX_SHADER, uSize, k->box[0], k->box[1], k->box[2], k->wobble);
        C3D_FVUnifSet(GPU_VERTEX_SHADER, uOrg, k->org[0], k->org[1], k->org[2], k->size);
        C3D_FVUnifSet(GPU_VERTEX_SHADER, uFade, k->far2, k->near2, k->floorZ, k->blink);
        C3D_FVUnifSet(GPU_VERTEX_SHADER, uColA, k->c1[0], k->c1[1], k->c1[2], 0);
        C3D_FVUnifSet(GPU_VERTEX_SHADER, uColB, k->c2[0] - k->c1[0], k->c2[1] - k->c1[1], k->c2[2] - k->c1[2], 0);
        run(still + (WSKY_Q_STILL - WSKY_Q_DUST + k->first) * 4, k->count, quadIdx);
    }
}
