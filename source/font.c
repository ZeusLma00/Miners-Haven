// Miner's Haven - smooth game font.
// Each letter is one textured quad from a pre-baked atlas (outline and shadow
// already in the pixels; all text uses the letters of Barnaby's dialogue), tinted with C2D_TintMult so white fill takes
// the text color and the dark outline stays dark.
#include <citro2d.h>
#include <math.h>
#include "font.h"
#include "font_data.h"

static C3D_Tex fontTex;
static bool    fontReady;
static Tex3DS_SubTexture subs[2][FONT_NUM_SIZES][FONT_NUM_GLYPHS];   // [0] outlined, [1] ink

void fontInit(void) {
    if (!C3D_TexInit(&fontTex, FONT_ATLAS_W, FONT_ATLAS_H, GPU_LA8)) return;
    // The GPU wants textures in 8x8 tiles with Morton (Z) order inside each tile
    u16* dst = (u16*)fontTex.data;
    for (int y = 0; y < FONT_ATLAS_H; y++) {
        for (int x = 0; x < FONT_ATLAS_W; x++) {
            u32 tile = ((y >> 3) * (FONT_ATLAS_W >> 3) + (x >> 3)) << 6;
            u32 m = (x & 1) | ((y & 1) << 1) | ((x & 2) << 1) | ((y & 2) << 2) | ((x & 4) << 2) | ((y & 4) << 3);
            const unsigned char* p = &FONT_ATLAS[(y * FONT_ATLAS_W + x) * 2];
            dst[tile + m] = (u16)((p[0] << 8) | p[1]);          // LA8: luminance high byte, alpha low byte
        }
    }
    C3D_TexFlush(&fontTex);
    C3D_TexSetFilter(&fontTex, GPU_LINEAR, GPU_LINEAR);         // drawn 1:1, so this stays crisp
    C3D_TexSetWrap(&fontTex, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);

    for (int st = 0; st < 2; st++)
    for (int s = 0; s < FONT_NUM_SIZES; s++)
        for (int i = 0; i < FONT_NUM_GLYPHS; i++) {
            const FontGlyph* g = st ? &FONT_GLYPHS_INK[s][i] : &FONT_GLYPHS[s][i];
            Tex3DS_SubTexture* t = &subs[st][s][i];
            t->width  = g->w;
            t->height = g->h;
            t->left   = (float)g->x / FONT_ATLAS_W;
            t->right  = (float)(g->x + g->w) / FONT_ATLAS_W;
            t->top    = 1.0f - (float)g->y / FONT_ATLAS_H;             // row 0 of the atlas is v = 1
            t->bottom = 1.0f - (float)(g->y + g->h) / FONT_ATLAS_H;
        }
    C2D_SetTintMode(C2D_TintMult);      // only the font draws tinted images
    fontReady = true;
}

void fontExit(void) {
    if (fontReady) C3D_TexDelete(&fontTex);
    fontReady = false;
}

// Old system-font scale -> baked size. The baked em size is about 27 x scale.
static int fontPick(float scale) {
    float want = scale * 27.0f;
    int best = 0;
    for (int s = 1; s < FONT_NUM_SIZES; s++)
        if (fabsf(FONT_PX[s] - want) < fabsf(FONT_PX[best] - want)) best = s;
    return best;
}

static float widthOf(const FontGlyph (*G)[FONT_NUM_GLYPHS], const char* s, float scale) {
    int sz = fontPick(scale);
    float w = 0;
    for (; *s; s++) {
        int c = (unsigned char)*s - FONT_FIRST_CHAR;
        if (c < 0 || c >= FONT_NUM_GLYPHS) c = '?' - FONT_FIRST_CHAR;
        w += G[sz][c].adv;
    }
    return w;
}

static float drawWith(int st, const char* s, float x, float y, float scale, u32 color) {
    if (!fontReady) return 0;
    const FontGlyph (*G)[FONT_NUM_GLYPHS] = st ? FONT_GLYPHS_INK : FONT_GLYPHS;
    int sz = fontPick(scale);
    float px = floorf(x + 0.5f), py = floorf(y + 0.5f);     // whole pixels keep the letters sharp
    float start = px;
    C2D_ImageTint tint;
    C2D_PlainImageTint(&tint, color, 1.0f);
    for (; *s; s++) {
        int c = (unsigned char)*s - FONT_FIRST_CHAR;
        if (c < 0 || c >= FONT_NUM_GLYPHS) c = '?' - FONT_FIRST_CHAR;
        const FontGlyph* g = &G[sz][c];
        if (g->w) {
            C2D_Image img = { &fontTex, &subs[st][sz][c] };
            C2D_DrawImageAt(img, px + g->xoff, py + g->yoff, 0.0f, &tint, 1.0f, 1.0f);
        }
        px += g->adv;
    }
    return px - start;
}

// Dark text has no business wearing a dark outline: it sits on a light panel
// (speech bubbles, parchment), so it gets Barnaby's plain ink letters.
bool fontIsInk(u32 color) {
    int r = color & 0xFF, g = (color >> 8) & 0xFF, b = (color >> 16) & 0xFF;   // C2D_Color32 is 0xAABBGGRR
    return r * 299 + g * 587 + b * 114 < 90 * 1000;
}

float fontWidth(const char* s, float scale)    { return widthOf(FONT_GLYPHS, s, scale); }
float fontWidthInk(const char* s, float scale) { return widthOf(FONT_GLYPHS_INK, s, scale); }
float fontWidthC(const char* s, float scale, u32 color) {
    return fontIsInk(color) ? fontWidthInk(s, scale) : fontWidth(s, scale);
}
float fontDraw(const char* s, float x, float y, float scale, u32 color)    { return drawWith(fontIsInk(color) ? 1 : 0, s, x, y, scale, color); }
float fontDrawInk(const char* s, float x, float y, float scale, u32 color) { return drawWith(1, s, x, y, scale, color); }
