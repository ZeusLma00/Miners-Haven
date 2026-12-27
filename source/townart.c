// Miner's Haven 3D - the town menus' pictures (see townart.h). Art: townart_data.c, painted by tools/make_town_ui.py.
#include "townart.h"
#include <math.h>
#include <stdbool.h>
#include "ui.h"

// Two textures: the common sheet, and ONE for the pets, filled with the world you are in
enum { COMMON, PETS_TEX };
static C3D_Tex tex[2];
static signed char ready[2];                // 0 not made yet, 1 made, -1 no memory (tried again after a second)
static int failedAt[2];
static int petWorld = -1;                   // whose pets are in PETS_TEX

static bool fill(int t, const UiSheet* S) {
    if (ready[t] < 0) {
        if (uiFrame() - failedAt[t] < 60) return false;
        ready[t] = 0;
    }
    if (!ready[t]) {
        if (!C3D_TexInit(&tex[t], TOWN_W, TOWN_H, GPU_RGBA8)) { ready[t] = -1; failedAt[t] = uiFrame(); return false; }
        C3D_TexSetFilter(&tex[t], GPU_NEAREST, GPU_NEAREST);
        C3D_TexSetWrap(&tex[t], GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);
        ready[t] = 1;
    }
    u32 pal[256], *dst = (u32*)tex[t].data;
    for (int i = 0; i < 256; i++) {
        const u8* c = S->pal + i * 4;
        pal[i] = (u32)c[0] << 24 | (u32)c[1] << 16 | (u32)c[2] << 8 | c[3];
    }
    int x = 0, y = 0;
    for (const u8 *p = S->pix, *end = p + S->len; p < end; ) {      // packed like the menu kit's sheets (ui.c)
        int n = *p++;
        bool run = n >= 128;
        n = run ? n - 125 : n + 1;
        for (; n > 0; n--) {                                        // 8x8 tiles in Morton order
            if (y < TOWN_H) {
                u32 tile = ((y >> 3) * (TOWN_W >> 3) + (x >> 3)) << 6;
                u32 m = (x & 1) | ((y & 1) << 1) | ((x & 2) << 1) | ((y & 2) << 2) | ((x & 4) << 2) | ((y & 4) << 3);
                dst[tile + m] = pal[*p];
            }
            if (++x == TOWN_W) { x = 0; y++; }
            if (!run || n == 1) p++;
        }
    }
    C3D_TexFlush(&tex[t]);
    return true;
}
static bool common(void) { return ready[COMMON] > 0 || fill(COMMON, &TOWN_SHEET[0]); }
void townPets(int world) {
    if (world < 0 || world >= UI_THEMES || world == petWorld) return;
    if (fill(PETS_TEX, &TOWN_SHEET[1 + world])) petWorld = world;
}
void townArtExit(void) {
    for (int t = 0; t < 2; t++) { if (ready[t] > 0) C3D_TexDelete(&tex[t]); ready[t] = 0; }
    petWorld = -1;
}

static void blit(int t, int sx, int sy, int w, int h, float x, float y, float kx, float ky, u32 color) {
    if (w <= 0 || h <= 0) return;
    Tex3DS_SubTexture s = { (u16)w, (u16)h, sx / (float)TOWN_W, 1.0f - sy / (float)TOWN_H, (sx + w) / (float)TOWN_W, 1.0f - (sy + h) / (float)TOWN_H };
    C2D_ImageTint tint;
    C2D_PlainImageTint(&tint, color, 1.0f);
    C2D_DrawImageAt((C2D_Image){ &tex[t], &s }, floorf(x + 0.5f), floorf(y + 0.5f), 0.0f, &tint, kx, ky);
}
void townPic(int id, float x, float y, u32 color) {
    if (id < 0 || id >= NUM_TA || !common()) return;
    const UiRect* r = &TOWN_PIECE[id];
    blit(COMMON, r->x, r->y, r->w, r->h, x, y, 1, 1, color);
}
void townPicPart(int id, int sx, int sy, int w, int h, float x, float y) {
    if (id < 0 || id >= NUM_TA || !common()) return;
    const UiRect* r = &TOWN_PIECE[id];
    if (sx + w > r->w) w = r->w - sx;
    if (sy + h > r->h) h = r->h - sy;
    blit(COMMON, r->x + sx, r->y + sy, w, h, x, y, 1, 1, TOWN_WHITE);
}
void townPet(int world, int id, float x, float y, float sx, float sy, u32 color) {
    townPets(world);
    if (id < 0 || id >= NUM_TP || petWorld != world) return;
    const UiRect* r = &PEN_PIECE[id];
    blit(PETS_TEX, r->x, r->y, r->w, r->h, x, y, sx, sy, color);
}
void townAwning(int awn, float x, float y, int w) {
    const int W = TOWN_PIECE[TA_AWN_HAVEN].w;
    for (int i = 0; i < w; i += W) townPicPart(awn, 0, 0, w - i < W ? w - i : W, 64, x + i, y);
}
void townFire(float cx, float foot, int size, u32 outer, u32 inner) {
    if (!common()) return;
    int f = uiFrame() / 6;
    const UiRect *a = &TOWN_PIECE[TA_FIRE0 + (f & 3)], *b = &TOWN_PIECE[TA_FIRE0 + ((f + 2) & 3)];
    float k = size ? 1.0f : 0.6f, w = 1.0f + 0.5f * size;           // whole pixels wide, so the flames stay crisp
    blit(COMMON, a->x, a->y, a->w, a->h, cx - a->w * w / 2, foot - a->h * k, w, k, outer);
    blit(COMMON, b->x, b->y, b->w, b->h, cx - b->w * w * 0.3f, foot - b->h * k * 0.6f, w * 0.6f, k * 0.6f, inner);
}
