// Miner's Haven 3D - the menu kit (see ui.h). Art: ui_data.c, painted by tools/make_ui.py.
#include "ui.h"
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "font.h"

// ---- the sheets ----
#define SHARED 5
static C3D_Tex tex[6];
static signed char ready[6];                // 0 not loaded yet, 1 loaded, -1 no memory (tried again after a second)
static int failedAt[6];
static int theme, frame;

bool uiSheetTex(C3D_Tex* t, const UiSheet* S, int W, int H) {
    if (!C3D_TexInit(t, W, H, GPU_RGBA8)) return false;
    u32 pal[256], *dst = (u32*)t->data;
    for (int i = 0; i < 256; i++) {
        const u8* c = S->pal + i * 4;
        pal[i] = (u32)c[0] << 24 | (u32)c[1] << 16 | (u32)c[2] << 8 | c[3];
    }
    int x = 0, y = 0;
    for (const u8 *p = S->pix, *end = p + S->len; p < end; ) {
        int n = *p++;
        bool run = n >= 128;
        n = run ? n - 125 : n + 1;
        for (; n > 0; n--) {                // the GPU wants 8x8 tiles in Morton order
            if (y < H) {
                u32 tile = ((y >> 3) * (W >> 3) + (x >> 3)) << 6;
                u32 m = (x & 1) | ((y & 1) << 1) | ((x & 2) << 1) | ((y & 2) << 2) | ((x & 4) << 2) | ((y & 4) << 3);
                dst[tile + m] = pal[*p];
            }
            if (++x == W) { x = 0; y++; }
            if (!run || n == 1) p++;
        }
    }
    C3D_TexFlush(t);
    C3D_TexSetFilter(t, GPU_NEAREST, GPU_NEAREST);
    C3D_TexSetWrap(t, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);
    return true;
}
static bool load(int s) {
    if (ready[s] > 0) return true;
    if (ready[s] < 0 && frame - failedAt[s] < 60) return false;
    bool shared = s == SHARED;
    if (!uiSheetTex(&tex[s], &UI_SHEET[s], shared ? UI_SHARED_W : UI_THEME_W, shared ? UI_SHARED_H : UI_THEME_H)) { ready[s] = -1; failedAt[s] = frame; return false; }
    ready[s] = 1;
    return true;
}
// ---- finished panels ----
// A box is put together from up to 240 little pieces of a sheet, and every piece costs as much to
// draw as a whole picture. So each size of box is put together once, in this texture, and drawn
// from there as one picture: the same pixels. No room (or no memory): drawn piece by piece.
#define PANEL_W 512
#define PANEL_H 512
#define PANELS 160
#define PANEL_BUDGET 12000                 // pixels put together in a frame (a menu full of new boxes: over a few frames)
#define PANEL_WAIT 3                       // frames before the texture is used again after it was full
typedef struct { short s, sx, sy, w, h, cx, cy, x, y; } Panel;
static C3D_Tex panelTex;
static bool    panelOk;
static Panel   panels[PANELS];
static int     nPanels, shelfX, shelfY, shelfH, panelWait, panelWork;
static struct { unsigned key; int frame; } asked[32];   // sizes asked for lately: one that lasts is worth keeping, a box that is growing isn't

void uiInit(void) {                        // the other worlds' sheets load when a menu first wears them
    load(SHARED); load(UI_HAVEN);
    panelOk = C3D_TexInit(&panelTex, PANEL_W, PANEL_H, GPU_RGBA8);
    if (panelOk) {
        C3D_TexSetFilter(&panelTex, GPU_NEAREST, GPU_NEAREST);
        C3D_TexSetWrap(&panelTex, GPU_CLAMP_TO_EDGE, GPU_CLAMP_TO_EDGE);
    }
}
void uiExit(void) {
    if (panelOk) C3D_TexDelete(&panelTex);
    panelOk = false; nPanels = shelfX = shelfY = shelfH = panelWait = 0;
    for (int s = 0; s < 6; s++) { if (ready[s] > 0) C3D_TexDelete(&tex[s]); ready[s] = 0; }
}
void uiTick(void) {
    frame++;
    panelWork = 0;
    // full: start over, once the GPU is done with the frames that still show the old panels
    if (panelWait > 0 && --panelWait == 0) nPanels = shelfX = shelfY = shelfH = 0;
}
int  uiFrame(void) { return frame; }
void uiSetTheme(int w) { theme = w < 0 || w >= UI_THEMES ? 0 : w; }
int  uiTheme(void) { return theme; }

// ---- colors ----
#define RGB(r, g, b) ((u32)(r) | (u32)(g) << 8 | (u32)(b) << 16 | 0xFF000000u)      // = C2D_Color32, usable in tables
static const u32 COLORS[UI_THEMES][NUM_UIC] = {
    { RGB(255, 206,  84), RGB(255, 246, 226), RGB(214, 196, 170), RGB(140, 128, 120), RGB(255, 206,  96), RGB(132, 236, 128), RGB(255, 128, 116), RGB(255, 214,  92) },
    { RGB(255, 150,  72), RGB(255, 240, 230), RGB(224, 188, 174), RGB(148, 122, 120), RGB(255, 132,  48), RGB(140, 236, 128), RGB(255, 112,  96), RGB(255, 206,  92) },
    { RGB(204, 238, 255), RGB(244, 251, 255), RGB(178, 204, 228), RGB(118, 142, 172), RGB(170, 226, 255), RGB(140, 240, 160), RGB(255, 142, 142), RGB(255, 222, 116) },
    { RGB(184, 246, 128), RGB(246, 252, 232), RGB(188, 210, 172), RGB(120, 138, 112), RGB(150, 255, 190), RGB(150, 246, 130), RGB(255, 140, 122), RGB(255, 222, 104) },
    { RGB(255, 220, 116), RGB(248, 246, 255), RGB(198, 192, 236), RGB(126, 120, 168), RGB(255, 226, 130), RGB(140, 240, 168), RGB(255, 132, 152), RGB(255, 222, 116) },
};
u32 uiCol(int c) { return COLORS[theme][c < 0 || c >= NUM_UIC ? UIC_TEXT : c]; }
u32 uiFade(u32 c, float a) {
    if (a < 0) a = 0; else if (a > 1) a = 1;
    return (c & 0xFFFFFF) | (u32)((c >> 24) * a + 0.5f) << 24;
}

// ---- drawing pieces ----
static void rect(float x, float y, float w, float h, u32 c) { C2D_DrawRectSolid(x, y, 0, w, h, c); }

// Part of a sheet (sx, sy, w, h in its own pixels) with its top-left at x, y
static void blit(int s, int sx, int sy, int w, int h, float x, float y, float scale, u32 color) {
    if (w <= 0 || h <= 0 || ready[s] <= 0) return;
    const float W = s == SHARED ? UI_SHARED_W : UI_THEME_W, H = s == SHARED ? UI_SHARED_H : UI_THEME_H;
    Tex3DS_SubTexture t = { (u16)w, (u16)h, sx / W, 1.0f - sy / H, (sx + w) / W, 1.0f - (sy + h) / H };
    C2D_ImageTint tint;
    C2D_PlainImageTint(&tint, color, 1.0f);
    C2D_DrawImageAt((C2D_Image){ &tex[s], &t }, floorf(x + 0.5f), floorf(y + 0.5f), 0.0f, &tint, scale, scale);
}
#define WHITE 0xFFFFFFFFu
static int sheet(void) { return load(theme) ? theme : UI_HAVEN; }

static void piece(int id, float x, float y, u32 color) {
    const UiRect* r = &UI_PIECE[id];
    blit(sheet(), r->x, r->y, r->w, r->h, x, y, 1.0f, color);
}
// Repeats part of a piece over an area (cut off at the edges, never stretched)
static void tile(int s, int sx, int sy, int sw, int sh, float x, float y, int w, int h, u32 color) {
    for (int j = 0; j < h; j += sh)
        for (int i = 0; i < w; i += sw)
            blit(s, sx, sy, w - i < sw ? w - i : sw, h - j < sh ? h - j : sh, x + i, y + j, 1.0f, color);
}
static u32 texAt(int W, int x, int y) {    // where a pixel is in a texture (8x8 tiles in Morton order)
    return ((u32)((y >> 3) * (W >> 3) + (x >> 3)) << 6)
         + ((x & 1) | ((y & 1) << 1) | ((x & 2) << 1) | ((y & 2) << 2) | ((x & 4) << 2) | ((y & 4) << 3));
}
// The finished box of this size (NULL: draw it from its pieces)
static const Panel* panel(int s, const UiRect* r, int w, int h, int cx, int cy) {
    if (!panelOk || panelWait > 0 || w > PANEL_W || h > PANEL_H || r->w <= 2 * cx || r->h < 2 * cy || (r->h == 2 * cy && h > r->h)) return NULL;
    for (int i = 0; i < nPanels; i++) {
        const Panel* p = &panels[i];
        if (p->w == w && p->h == h && p->sx == r->x && p->sy == r->y && p->s == s && p->cx == cx && p->cy == cy) return p;
    }
    unsigned key = ((((unsigned)w * 521u + h) * 521u + r->x) * 521u + r->y) * 13u + s;
    int k = 0;
    for (int i = 0; i < 32; i++) {
        if (asked[i].key == key) { k = i; break; }
        if (asked[i].frame < asked[k].frame) k = i;                       // (not there: the oldest makes room)
    }
    if (asked[k].key != key || asked[k].frame == frame || frame - asked[k].frame > 60) {   // the first time
        asked[k].key = key; asked[k].frame = frame;
        return NULL;
    }
    if (panelWork > 0 && panelWork + w * h > PANEL_BUDGET) return NULL;    // next frame
    panelWork += w * h;
    if (shelfX + w > PANEL_W) { shelfY += shelfH; shelfX = shelfH = 0; }
    if (nPanels >= PANELS || shelfY + h > PANEL_H) { panelWait = PANEL_WAIT; return NULL; }
    Panel* p = &panels[nPanels++];
    *p = (Panel){ s, r->x, r->y, w, h, cx, cy, shelfX, shelfY };
    shelfX += w; if (h > shelfH) shelfH = h;
    const u32* src = (const u32*)tex[s].data;
    u32* dst = (u32*)panelTex.data;
    const int W = s == SHARED ? UI_SHARED_W : UI_THEME_W, mw = r->w - 2 * cx, mh = r->h - 2 * cy;
    static u32 to[PANEL_W], from[PANEL_W];                                // a column's part of texAt (its row's part is added)
    for (int i = 0; i < w; i++) {
        to[i] = texAt(PANEL_W, p->x + i, 0);
        from[i] = texAt(W, r->x + (i < cx ? i : i >= w - cx ? r->w - (w - i) : cx + (i - cx) % mw), 0);
    }
    for (int j = 0; j < h; j++) {
        int sy = j < cy ? j : j >= h - cy ? r->h - (h - j) : cy + (j - cy) % mh;
        u32 *d = dst + texAt(PANEL_W, 0, p->y + j);
        const u32* f = src + texAt(W, 0, r->y + sy);
        for (int i = 0; i < w; i++) d[to[i]] = f[from[i]];
    }
    int t0 = p->y >> 3, t1 = (p->y + h + 7) >> 3;                          // whole rows of tiles
    GSPGPU_FlushDataCache(dst + t0 * PANEL_W * 8, (t1 - t0) * PANEL_W * 8 * 4);
    return p;
}
// A piece as a box of any size: corners cx x cy stay, the edges and the middle repeat
static void nineOf(int s, const UiRect* r, float x, float y, float fw, float fh, int cx, int cy, u32 color) {
    int w = (int)(fw + 0.5f), h = (int)(fh + 0.5f);
    x = floorf(x + 0.5f); y = floorf(y + 0.5f);
    if (h < 2 * cy) cy = h / 2;
    if (w < 2 * cx) cx = w / 2;
    if (w <= 0 || h <= 0 || ready[s] <= 0) return;
    const Panel* p = panel(s, r, w, h, cx, cy);
    if (p) {
        Tex3DS_SubTexture t = { (u16)w, (u16)h, p->x / (float)PANEL_W, 1.0f - p->y / (float)PANEL_H,
                                (p->x + w) / (float)PANEL_W, 1.0f - (p->y + h) / (float)PANEL_H };
        C2D_ImageTint tint;
        C2D_PlainImageTint(&tint, color, 1.0f);
        C2D_DrawImageAt((C2D_Image){ &panelTex, &t }, x, y, 0.0f, &tint, 1.0f, 1.0f);
        return;
    }
    int mw = r->w - 2 * cx, mh = r->h - 2 * cy, iw = w - 2 * cx, ih = h - 2 * cy;
    for (int j = 0; j < 3; j++) {
        int sy = j == 0 ? 0 : j == 1 ? cy : r->h - cy, sh = j == 1 ? mh : cy;
        float dy = j == 0 ? 0 : j == 1 ? cy : h - cy;
        int dh = j == 1 ? ih : cy;
        if (dh <= 0) continue;
        tile(s, r->x, r->y + sy, cx, sh, x, y + dy, cx, dh, color);
        tile(s, r->x + cx, r->y + sy, mw, sh, x + cx, y + dy, iw, dh, color);
        tile(s, r->x + r->w - cx, r->y + sy, cx, sh, x + w - cx, y + dy, cx, dh, color);
    }
}
static void nine(int id, float x, float y, float w, float h, int cx, int cy, u32 color) {
    nineOf(sheet(), &UI_PIECE[id], x, y, w, h, cx, cy, color);
}

// ---- text ----
float uiText(int align, float x, float y, float scale, u32 color, const char* fmt, ...) {
    char s[160];
    va_list ap;
    va_start(ap, fmt); vsnprintf(s, sizeof s, fmt, ap); va_end(ap);
    float w = fontWidthC(s, scale, color);
    fontDraw(s, align == UI_CENTER ? x - w / 2 : align == UI_RIGHT ? x - w : x, y, scale, color);
    return w;
}
float uiTextFit(int align, float x, float y, float scale, float maxW, u32 color, const char* fmt, ...) {
    char s[160];
    va_list ap;
    va_start(ap, fmt); vsnprintf(s, sizeof s, fmt, ap); va_end(ap);
    float sc = scale;
    while (sc > 0.33f && fontWidthC(s, sc, color) > maxW) sc -= 0.037f;     // one baked size down at a time
    y += (scale - sc) * 13;                                                 // stay centered on the line
    return uiText(align, x, y, sc, color, "%s", s);
}
int uiTextWrap(float x, float y, float w, float scale, float lineH, u32 color, int maxLines, const char* s) {
    char line[128] = "";
    int n = 0;
    while (n < maxLines) {
        while (*s == ' ') s++;
        const char* e = s;
        while (*e && *e != ' ') e++;
        int wl = (int)(e - s);
        char tryl[196];
        snprintf(tryl, sizeof tryl, "%s%s%.*s", line, line[0] ? " " : "", wl > 60 ? 60 : wl, s);
        if (wl == 0 || (line[0] && fontWidthC(tryl, scale, color) > w)) {
            if (line[0]) fontDraw(line, x, y + n++ * lineH, scale, color);
            line[0] = 0;
            if (wl == 0) break;
            continue;
        }
        snprintf(line, sizeof line, "%.127s", tryl);
        s = e;
    }
    return n;
}

static const UiGlyph* glyph(int big, char ch) {
    int c = (unsigned char)ch - 32;
    return &UI_TITLE[big ? 1 : 0][c < 0 || c > 94 ? 0 : c];
}
float uiTitleWidth(int big, const char* s) {
    float w = 0;
    for (; *s; s++) w += glyph(big, *s)->adv;
    return w;
}
float uiTitleCol(int align, float x, float y, int big, u32 color, const char* s) {
    float w = uiTitleWidth(big, s);
    if (align == UI_CENTER) x -= w / 2; else if (align == UI_RIGHT) x -= w;
    x = floorf(x + 0.5f);
    for (; *s; s++) {
        const UiGlyph* g = glyph(big, *s);
        blit(SHARED, g->x, g->y, g->w, g->h, x + g->xoff, y + g->yoff, 1.0f, color);
        x += g->adv;
    }
    return w;
}
float uiTitle(int align, float x, float y, int big, const char* s) { return uiTitleCol(align, x, y, big, uiCol(UIC_TITLE), s); }

// Hints: caps and words, left to right
#define HINT_SC 0.40f
static const struct { const char* name; short id; } KEYS[] = {
    { "A", UI_KEY_A }, { "B", UI_KEY_B }, { "X", UI_KEY_X }, { "Y", UI_KEY_Y }, { "L", UI_KEY_L }, { "R", UI_KEY_R }, { "ZL", UI_KEY_ZL }, { "ZR", UI_KEY_ZR }, { "START", UI_KEY_START }, { "SELECT", UI_KEY_SELECT },
    { "DPAD", UI_KEY_DPAD }, { "UD", UI_KEY_UD }, { "LR", UI_KEY_LR }, { "UP", UI_KEY_UP }, { "DOWN", UI_KEY_DOWN }, { "LEFT", UI_KEY_LEFT }, { "RIGHT", UI_KEY_RIGHT },
    { "STICK", UI_KEY_STICK }, { "TOUCH", UI_KEY_TOUCH },
};
static int (*hintMap)(int key, int out[4]);
void uiHintMap(int (*map)(int key, int out[4])) { hintMap = map; }
static float hintRun(float x, float y, const char* s, bool draw) {
    float x0 = x;
    u32 col = uiCol(UIC_DIM);
    while (*s) {
        if (*s == '{') {
            const char* e = strchr(s, '}');
            if (!e) break;
            for (unsigned i = 0; i < sizeof KEYS / sizeof *KEYS; i++)
                if (strlen(KEYS[i].name) == (size_t)(e - s - 1) && !strncmp(KEYS[i].name, s + 1, e - s - 1)) {
                    int id[4] = { KEYS[i].id }, n = hintMap ? hintMap(KEYS[i].id, id) : 1;
                    for (int k = 0; k < n; k++) {
                        if (draw) uiIcon(id[k], x, y, 1.0f, 1.0f);
                        x += UI_SHARED[id[k]].w + 1;
                    }
                }
            s = e + 1;
            continue;
        }
        char t[64];
        int n = 0;
        while (*s && *s != '{' && n < 63) t[n++] = *s++;
        t[n] = 0;
        if (draw) fontDraw(t, x, y, HINT_SC, col);
        x += fontWidthC(t, HINT_SC, col);
    }
    return x - x0;
}
float uiHintWidth(const char* s) { return hintRun(0, 0, s, false); }
float uiHint(float x, float y, int align, const char* s) {
    float w = uiHintWidth(s);
    x = floorf(align == UI_CENTER ? x - w / 2 : align == UI_RIGHT ? x - w : x);
    return hintRun(x, floorf(y), s, true);
}

// ---- slabs ----
void uiRock(float x, float y, float w, float h) {
    const UiRect* r = &UI_PIECE[UIP_BODY];
    tile(sheet(), r->x, r->y, r->w, r->h, x, y, (int)w, (int)h, WHITE);
}

// Each world's own weather, inside a slab: dust in the lantern light, embers, snow, spores, twinkling stars
static void ambience(float x, float y, float w, float h) {
    static const u8 COL[UI_THEMES][3] = { { 255, 226, 150 }, { 255, 140, 60 }, { 240, 250, 255 }, { 150, 255, 200 }, { 240, 236, 255 } };
    const u8* c = COL[theme];
    int n = (int)(w * h / 5200) + 2;
    for (int i = 0; i < n; i++) {
        unsigned q = (unsigned)i * 2654435761u >> 8;
        int life = 200 + q % 120, t = (frame + (int)(q % 997) * 7) % life;
        float k = (float)t / life, px = x + 6 + (q >> 4) % (unsigned)(w - 12), py = y + 6 + (q >> 9) % (unsigned)(h - 12);
        int a = (int)(200 * sinf(k * 3.1416f));
        if (theme == UI_CELESTIAL) {                                    // stars stay put
            a = (int)(a * (0.6f + 0.4f * sinf(frame * 0.09f + i)));
            if (q % 5 == 0) { rect(px - 1, py, 3, 1, C2D_Color32(c[0], c[1], c[2], a / 3)); rect(px, py - 1, 1, 3, C2D_Color32(c[0], c[1], c[2], a / 3)); }
        } else {
            float rise = theme == UI_FROST ? 26 : theme == UI_CRIMSON ? -44 : -14;
            py += k * rise;
            px += sinf(frame * 0.03f + i) * 4;
            if (py < y + 2 || py > y + h - 3) continue;
        }
        if (theme == UI_HAVEN) a /= 3;
        if (a > 0) rect(floorf(px), floorf(py), 1 + (q >> 3) % 2, 1 + (q >> 3) % 2, C2D_Color32(c[0], c[1], c[2], a));
    }
}
// Light falling in from the top, dark at the foot
static void light(float x, float y, float w, float h) {
    u32 g = uiFade(uiCol(UIC_GLOW), 0.13f + 0.015f * sinf(frame * 0.05f)), g0 = uiFade(g, 0);
    C2D_DrawRectangle(x, y, 0, w, h * 0.45f, g, g, g0, g0);
    u32 k0 = C2D_Color32(0, 0, 0, 0), k = C2D_Color32(0, 0, 0, 96);
    C2D_DrawRectangle(x, y + h * 0.5f, 0, w, h * 0.5f, k0, k0, k, k);
}
#define FC 28                               // the frame pieces' corner size; the rock starts 8 px in
void uiPanel(float x, float y, float fw, float fh) {
    int w = (int)fw, h = (int)fh, iw = w - 2 * FC, ih = h - 2 * FC, s = sheet();
    x = floorf(x); y = floorf(y);
    uiRock(x + 8, y + 8, w - 16, h - 16);
    light(x + 8, y + 8, w - 16, h - 16);
    ambience(x + 13, y + 13, w - 26, h - 26);
    const UiRect *T = &UI_PIECE[UIP_FR_T], *B = &UI_PIECE[UIP_FR_B], *L = &UI_PIECE[UIP_FR_L], *R = &UI_PIECE[UIP_FR_R];
    tile(s, T->x, T->y, T->w, T->h, x + FC, y, iw, FC, WHITE);
    tile(s, B->x, B->y, B->w, B->h, x + FC, y + h - FC, iw, FC, WHITE);
    tile(s, L->x, L->y, L->w, L->h, x, y + FC, FC, ih, WHITE);
    tile(s, R->x, R->y, R->w, R->h, x + w - FC, y + FC, FC, ih, WHITE);
    piece(UIP_FR_TL, x, y, WHITE);
    piece(UIP_FR_TR, x + w - FC, y, WHITE);
    piece(UIP_FR_BL, x, y + h - FC, WHITE);
    piece(UIP_FR_BR, x + w - FC, y + h - FC, WHITE);
}
void uiScreen(int w) {
    C2D_DrawRectSolid(0, 0, 0, w, 240, C2D_Color32(10, 8, 12, 255));      // behind the frame's see-through edge
    uiPanel(-3, -3, w + 6, 246);
}

void uiSign(float cx, float y, const char* title, int icon) {
    float tw = uiTitleWidth(0, title), w = floorf(tw + (icon >= 0 ? 86 : 64) + 0.5f);
    if (w < 104) w = 104;
    float x = floorf(cx - w / 2);
    nine(UIP_SIGN, x, y, w, 32, 26, 16, WHITE);
    float t = icon >= 0 ? cx + 10 : cx;
    if (icon >= 0) uiIcon(icon, floorf(t - tw / 2 - 21), y + 6, 1.0f, 1.0f);
    uiTitle(UI_CENTER, t, y - 2, 0, title);
}
void uiWell(float x, float y, float w, float h)  { nine(UIP_WELL, x, y, w, h, 8, 8, WHITE); }
void uiSocket(float x, float y, float s)         { nine(UIP_SOCKET, x, y, s, s, 12, 12, WHITE); }
void uiPaper(float x, float y, float w, float h) { nineOf(SHARED, &UI_SHARED[UI_PAPER], x, y, w, h, 16, 16, WHITE); }
void uiPlate(float x, float y, float w, float h, float a) { nine(UIP_PLATE, x, y, w, h, 12, 8, uiFade(WHITE, a)); }
void uiCard(float x, float y, float w, float h, const char* title, int icon, bool on) {
    nine(on ? UIP_CARD_ON : UIP_CARD, x, y, w, h, 12, 18, WHITE);
    float tx = x + 6;
    if (icon >= 0) { uiIcon(icon, x + 3, y, 1.0f, 1.0f); tx = x + 20; }
    if (title) uiTextFit(UI_LEFT, tx, y + 1, 0.36f, x + w - 5 - tx, uiCol(UIC_TITLE), "%s", title);
}
void uiHead(float w, const char* title, int icon) {
    const UiRect* r = &UI_PIECE[UIP_HEAD];
    tile(sheet(), r->x, r->y, r->w, r->h, 0, 0, (int)w, r->h, WHITE);
    float tx = 7;
    if (icon >= 0) { uiIcon(icon, 5, 2, 1.0f, 1.0f); tx = 25; }
    if (title) uiText(UI_LEFT, tx, 2, 0.46f, uiCol(UIC_TEXT), "%s", title);
}
void uiRail(float x, float y, float h) {
    const UiRect* r = &UI_PIECE[UIP_RAIL];
    tile(sheet(), r->x, r->y, r->w, r->h, x, y, r->w, (int)h, WHITE);
}
void uiDivider(float cx, float y, float w) {
    const UiRect* r = &UI_PIECE[UIP_DIVIDER];
    int half = (int)w / 2 - 12, s = sheet();
    u32 c = uiFade(uiCol(UIC_GLOW), 0.6f), c0 = uiFade(c, 0);
    cx = floorf(cx);
    if (half > 0) {
        C2D_DrawRectangle(cx - 8 - half, y + 4, 0, half, 1, c0, c, c0, c);
        C2D_DrawRectangle(cx + 8, y + 4, 0, half, 1, c, c0, c, c0);
    }
    blit(s, r->x + r->w / 2 - 8, r->y, 16, r->h, cx - 8, y, 1.0f, WHITE);
}
void uiShelf(float x, float y, float w) {
    const UiRect* r = &UI_PIECE[UIP_SHELF];
    tile(sheet(), r->x, r->y, r->w, r->h, floorf(x), floorf(y), (int)w, r->h, WHITE);
}
void uiEmblem(int world, float x, float y, float scale) {
    if (world < 0 || world >= UI_THEMES) return;
    const UiRect* r = &UI_PIECE[UIP_EMBLEM];
    blit(load(world) ? world : UI_HAVEN, r->x, r->y, r->w, r->h, x, y, scale, WHITE);
}

// ---- things to press ----
// A gleam that crosses the picked button every few seconds
static void gleam(float x, float y, float w, float h) {
    int t = frame % 170, n = (int)h;
    float gx = x + t * 5.0f - 30;
    if (gx > x + w) return;
    for (int j = 0; j < n; j += 2) {
        float a = gx + (n - j) * 0.6f, b = a + 10;
        if (a < x) a = x;
        if (b > x + w) b = x + w;
        if (b > a) rect(a, y + j, b - a, 2, C2D_Color32(255, 255, 255, 44));
    }
}
static void buttonBox(float x, float y, float w, float h, int state) {
    static const u8 ART[4] = { UIP_BTN, UIP_BTN_ON, UIP_BTN_DOWN, UIP_BTN_OFF };
    if (state < 0 || state > 3) state = 0;
    if (state == UIB_ON) uiGlow(x + w / 2, y + h / 2, w * 0.62f, uiCol(UIC_GLOW), 0.30f + 0.08f * sinf(frame * 0.08f));
    nine(ART[state], x, y, w, h, 12, 12, WHITE);
    if (state == UIB_ON) gleam(x + 9, y + 2, w - 18, h - 9);
}
static u32 labelCol(int state) { return state == UIB_OFF ? uiCol(UIC_OFF) : state == UIB_IDLE ? uiCol(UIC_TEXT) : C2D_Color32(255, 255, 255, 255); }
void uiButton(float x, float y, float w, float h, const char* label, int icon, int state) {
    buttonBox(x, y, w, h, state);
    float sc = h >= 30 ? 0.52f : 0.44f, iw = icon >= 0 ? 20 : 0;
    u32 c = labelCol(state);
    while (sc > 0.33f && fontWidthC(label, sc, c) + iw > w - 22) sc -= 0.037f;
    float tw = fontWidthC(label, sc, c), x0 = floorf(x + (w - tw - iw) / 2), dy = state == UIB_DOWN ? 3 : 0;
    float mid = y + (h - 5) / 2 + dy;                            // the middle of the face
    if (icon >= 0) uiIcon(icon, x0, floorf(mid - 8), 1.0f, state == UIB_OFF ? 0.4f : 1.0f);
    fontDraw(label, x0 + iw, floorf(mid - sc * 17 + 0.5f), sc, c);
}
void uiButton2(float x, float y, float w, float h, const char* label, const char* note, int icon, int state) {
    buttonBox(x, y, w, h, state);
    float dy = state == UIB_DOWN ? 3 : 0, mid = y + (h - 5) / 2 + dy, tx = x + 14;
    if (icon >= 0) {
        uiSocket(x + 12, floorf(mid - 17), 34);
        uiIcon(icon, x + 21, floorf(mid - 8), 1.0f, state == UIB_OFF ? 0.4f : 1.0f);
        tx = x + 53;
    }
    uiTextFit(UI_LEFT, tx, floorf(mid - 17), 0.58f, x + w - 12 - tx, labelCol(state), "%s", label);
    uiTextFit(UI_LEFT, tx, floorf(mid + 1), 0.40f, x + w - 12 - tx, state == UIB_OFF ? uiCol(UIC_OFF) : uiCol(UIC_DIM), "%s", note);
}
void uiMini(float x, float y, float w, float h, const char* label, int icon, int state) {
    bool on = state == UIB_ON || state == UIB_DOWN;
    nine(on ? UIP_ROW_ON : UIP_ROW, x, y, w, h, 8, 8, state == UIB_OFF ? C2D_Color32(150, 150, 150, 255) : WHITE);
    if (!on && state != UIB_OFF) rect(x + 3, y + 1, w - 6, 1, uiFade(uiCol(UIC_GLOW), 0.55f));
    float sc = h >= 19 ? 0.40f : 0.36f, iw = icon >= 0 ? 17 : 0;
    u32 c = labelCol(state);
    while (sc > 0.33f && fontWidthC(label, sc, c) + iw > w - 6) sc -= 0.037f;
    float x0 = floorf(x + (w - fontWidthC(label, sc, c) - iw + 1) / 2);
    if (icon >= 0) uiIcon(icon, x0, floorf(y + h / 2 - 8), 1.0f, state == UIB_OFF ? 0.4f : 1.0f);
    fontDraw(label, x0 + iw, floorf(y + h / 2 - sc * 17 + 0.5f), sc, c);
}
void uiTile(float x, float y, float w, float h, const char* line1, const char* line2, int icon, int state) {
    buttonBox(x, y, w, h, state);
    float dy = state == UIB_DOWN ? 3 : 0, lines = line2 ? 27 : 14, top = floorf(y + (h - 5 - 36 - lines) / 2 + dy), cx = x + w / 2;
    if (state == UIB_ON) uiGlow(cx, top + 16, 26, uiCol(UIC_GLOW), 0.5f);
    uiIcon(icon, floorf(cx - 16), top + (state == UIB_ON ? floorf(sinf(frame * 0.12f) * 1.5f) : 0), 2.0f, state == UIB_OFF ? 0.4f : 1.0f);
    uiTextFit(UI_CENTER, cx, top + 35, 0.46f, w - 20, labelCol(state), "%s", line1);
    if (line2) uiTextFit(UI_CENTER, cx, top + 49, 0.46f, w - 20, labelCol(state), "%s", line2);
}
void uiRow(float x, float y, float w, float h, bool on) { nine(on ? UIP_ROW_ON : UIP_ROW, x, y, w, h, 8, 8, WHITE); }
void uiPointer(float x, float cy) {
    float nudge = sinf(frame * 0.12f) * 1.6f;
    piece(UIP_GEM, x - 9 + nudge, cy - 9, WHITE);
}

void uiTabs(float x, float y, float w, const char* const* names, const int* icons, int n, int sel) {
    float tw = floorf(w / n);
    for (int pass = 0; pass < 2; pass++)
        for (int i = 0; i < n; i++) {
            bool on = i == sel;
            if (on != (pass == 1)) continue;                     // the open one last, on top
            float tx = x + i * tw;
            nine(on ? UIP_TAB_ON : UIP_TAB, tx + 1, y, tw - 2, 26, 10, 10, WHITE);
            u32 c = on ? C2D_Color32(255, 255, 255, 255) : uiCol(UIC_DIM);
            float iw = icons ? 18 : 0, sc = 0.42f;
            while (sc > 0.33f && fontWidthC(names[i], sc, c) + iw > tw - 10) sc -= 0.037f;
            float lw = fontWidthC(names[i], sc, c), lx = floorf(tx + (tw - lw - iw) / 2), dy = on ? 0 : 2;
            if (icons) uiIcon(icons[i], lx, y + 4 + dy, 1.0f, on ? 1.0f : 0.6f);
            fontDraw(names[i], lx + iw, y + 5 + dy, sc, c);
        }
}
int uiTabHit(float x, float y, float w, int n, int tx, int ty) {
    if (ty < y || ty >= y + 26 || tx < x || tx >= x + w) return -1;
    int i = (int)((tx - x) / floorf(w / n));
    return i >= n ? n - 1 : i;
}
void uiBadge(float x, float y, int n) {
    rect(x + 1, y, 11, 13, C2D_Color32(18, 44, 18, 255)); rect(x, y + 1, 13, 11, C2D_Color32(18, 44, 18, 255));
    rect(x + 2, y + 1, 9, 11, C2D_Color32(84, 190, 90, 255)); rect(x + 1, y + 2, 11, 9, C2D_Color32(84, 190, 90, 255));
    rect(x + 2, y + 1, 9, 2, C2D_Color32(176, 246, 160, 255));
    char s[8];
    if (n < 0) snprintf(s, sizeof s, "!"); else snprintf(s, sizeof s, "%d", n > 9 ? 9 : n);
    uiText(UI_CENTER, x + 6.5f, y - 1, 0.40f, WHITE, "%s", s);
}
void uiSwitch(float x, float y, bool on) { piece(on ? UIP_SW_ON : UIP_SW_OFF, x, y, WHITE); }

static void arrow(float x, float cy, int dir, u32 c) {           // 6 x 11, x = its left edge
    for (int i = 0; i < 6; i++) {
        int hh = dir < 0 ? i : 5 - i;
        rect(x + i, cy - hh, 1, hh * 2 + 1, c);
    }
}
void uiPicker(float x, float y, float w, const char* value, bool on) {
    float n = on ? sinf(frame * 0.12f) * 1.2f : 0;
    u32 c = on ? uiCol(UIC_GLOW) : uiCol(UIC_OFF);
    uiWell(x + 11, y, w - 22, 20);
    arrow(x + 1 - n, y + 10, -1, c);
    arrow(x + w - 7 + n, y + 10, 1, c);
    uiTextFit(UI_CENTER, x + w / 2, y + 3, 0.42f, w - 30, uiCol(UIC_TEXT), "%s", value);
}
void uiBar(float x, float y, float w, float k, u32 color) {
    nine(UIP_BAR, x, y, w, 14, 6, 7, WHITE);
    if (k > 1) k = 1;
    int n = (int)((w - 6) * k + 0.5f), off = 31 - (frame / 2) % 32;     // the shine runs along the tube
    if (k > 0 && n < 1) n = 1;
    const UiRect* r = &UI_PIECE[UIP_FILL];
    for (int i = 0; i < n; ) {
        int m = 32 - off;
        if (m > n - i) m = n - i;
        blit(sheet(), r->x + off, r->y, m, r->h, x + 3 + i, y + 3, 1.0f, color);
        i += m; off = 0;
    }
}
void uiSlider(float x, float y, float w, float k, bool on) {
    k = k < 0 ? 0 : k > 1 ? 1 : k;
    uiBar(x, y + 3, w, k, uiCol(on ? UIC_GLOW : UIC_DIM));
    piece(UIP_KNOB, x + (w - 15) * k, y, WHITE);
}
void uiScroll(float x, float y, float h, int first, int shown, int total) {
    if (total <= shown) return;
    float th = floorf(h * shown / total), ty;
    if (th < 12) th = 12;
    ty = floorf(y + (h - th) * first / (total - shown));
    rect(x, y, 6, h, C2D_Color32(0, 0, 0, 150));
    rect(x + 1, ty, 4, th, uiCol(UIC_GLOW));
    rect(x + 1, ty, 4, 1, WHITE);
    rect(x + 4, ty + 1, 1, th - 1, C2D_Color32(0, 0, 0, 90));
}

// ---- pictures ----
void uiIcon(int i, float x, float y, float scale, float a) {
    if (i < 0 || i >= NUM_UIS) return;
    const UiRect* r = &UI_SHARED[i];
    blit(SHARED, r->x, r->y, r->w, r->h, x, y, scale, uiFade(WHITE, a));
}
void uiGlow(float cx, float cy, float rad, u32 color, float a) {
    const UiRect* r = &UI_SHARED[UI_GLOW];
    blit(SHARED, r->x, r->y, r->w, r->h, cx - rad, cy - rad, rad * 2 / r->w, uiFade(color, a));
}
void uiWait(float cx, float y) {
    for (int i = 0; i < 3; i++) {
        float k = 0.5f + 0.5f * sinf(frame * 0.12f - i * 1.1f);
        uiGlow(cx - 22 + i * 22, y + 8, 14, uiCol(UIC_GLOW), k * 0.6f);
        piece(UIP_GEM, cx - 31 + i * 22, y - floorf(k * 4), uiFade(WHITE, 0.45f + 0.55f * k));
    }
}
void uiShade(float w, float h, float a) {
    rect(0, 0, w, h, C2D_Color32(8, 5, 14, (int)(150 * a)));
    u32 k = C2D_Color32(0, 0, 0, (int)(150 * a)), k0 = C2D_Color32(0, 0, 0, 0);
    C2D_DrawRectangle(0, 0, 0, w, h * 0.35f, k, k, k0, k0);
    C2D_DrawRectangle(0, h * 0.65f, 0, w, h * 0.35f, k0, k0, k, k);
}

// ---- motion ----
float uiEase(int t, int len) {
    if (t <= 0) return 0;
    if (t >= len) return 1;
    float k = 1.0f - (float)t / len;
    return 1.0f - k * k * k;
}
float uiSlideIn(int t, int len, float from) { return floorf(from * (1.0f - uiEase(t, len)) + 0.5f); }
void uiGlide(float* v, float target) {
    float d = target - *v;
    *v = fabsf(d) < 0.6f || fabsf(d) > 400 ? target : *v + d * 0.38f;
}
bool uiHit(float x, float y, float w, float h, int tx, int ty) { return tx >= x && tx < x + w && ty >= y && ty < y + h; }
