// Dialogue box for the 3D beta's NPCs (see npcui.h). citro2d rectangles +
// the baked game font (font.c). The portrait is the NPC's 8 x 8 voxel face
// from places3d.c, so the box matches the model you are talking to.
#include <citro2d.h>
#include <string.h>
#include <stdio.h>
#include "npcui.h"
#include "font.h"
#include "places3d.h"

#define MAX_PAGES  12
#define MAX_LINES  4
#define TEXT_SCALE 0.52f                  // 14 px plain ink letters (fontDrawInk), easy to read on parchment
#define TEXT_W     292.0f
#define LINE_H     18
#define INK        C2D_Color32(46, 28, 16, 255)

static int  speaker = -1, nPages, page, shown, age;
static const char* const* pages;
static char lines[MAX_LINES][96];
static int  nLines, total;                 // characters on this page (for the typewriter)

static void copyStr(char* d, size_t n, const char* s) {     // strcpy that cuts to fit
    size_t l = strlen(s);
    if (l >= n) l = n - 1;
    memcpy(d, s, l); d[l] = 0;
}
static void box(float x, float y, float w, float h, u32 c) { C2D_DrawRectSolid(x, y, 0.0f, w, h, c); }

// Word wrap the page into lines that fit the box
static void layout(void) {
    nLines = 0; total = 0;
    const char* s = pages[page];
    char cur[96] = "";
    while (*s && nLines < MAX_LINES) {
        while (*s == ' ') s++;
        const char* e = s;
        while (*e && *e != ' ') e++;
        char word[64];
        int wl = (int)(e - s);
        if (wl > 63) wl = 63;
        memcpy(word, s, wl); word[wl] = 0;
        char test[160];
        snprintf(test, sizeof test, "%s%s%s", cur, cur[0] ? " " : "", word);
        if (cur[0] && fontWidthInk(test, TEXT_SCALE) > TEXT_W) {
            snprintf(lines[nLines++], sizeof lines[0], "%s", cur);
            snprintf(cur, sizeof cur, "%s", word);
        } else copyStr(cur, sizeof cur, test);
        s = e;
    }
    if (cur[0] && nLines < MAX_LINES) snprintf(lines[nLines++], sizeof lines[0], "%s", cur);
    for (int i = 0; i < nLines; i++) total += (int)strlen(lines[i]);
    shown = 0;
}

void npcuiOpen(int npc, const char* const* p, int n) {
    if (n <= 0 || !p) return;
    speaker = npc; pages = p; nPages = n > MAX_PAGES ? MAX_PAGES : n; page = 0; age = 0;
    layout();
    places3dSetTalking(npc, true);
}
bool npcuiActive(void) { return speaker >= 0; }
int  npcuiSpeaker(void) { return speaker; }
int  npcuiPage(void) { return page; }

bool npcuiInput(u32 kDown) {
    if (speaker < 0) return false;
    age++;
    if (shown < total) shown += 2;                       // typewriter: 2 letters a frame
    if (!(kDown & (KEY_A | KEY_B)) || age < 6) return false;
    if (shown < total) { shown = total; return false; }   // first press: the whole page
    if (++page < nPages) { layout(); return false; }
    places3dSetTalking(speaker, false);
    speaker = -1;
    return true;
}

void npcuiDraw(void) {
    if (speaker < 0) return;
    const float X = 10, Y = 138, W = 380, H = 96;
    box(X - 2, Y - 2, W + 4, H + 4, C2D_Color32(40, 26, 16, 245));       // dark wood frame
    box(X, Y, W, H, C2D_Color32(250, 240, 214, 245));                    // parchment
    box(X, Y, W, 2, C2D_Color32(205, 160, 80, 255));                     // brass trim
    box(X, Y + H - 2, W, 2, C2D_Color32(205, 160, 80, 255));

    // portrait: the NPC's voxel face, 8 x 8 at 7 px a pixel, in a little frame
    const float px = X + 8, py = Y + 14, ps = 7;
    box(px - 3, py - 3, 8 * ps + 6, 8 * ps + 6, C2D_Color32(92, 64, 40, 255));
    box(px - 1, py - 1, 8 * ps + 2, 8 * ps + 2, C2D_Color32(150, 190, 210, 255));
    const char* const* face = places3dFace(speaker);
    for (int r = 0; face && r < 8; r++)
        for (int c = 0; c < 8 && face[r][c]; c++) {
            unsigned char rgb[3];
            if (!places3dFaceColor(speaker, face[r][c], rgb)) continue;
            box(px + c * ps, py + r * ps, ps, ps, C2D_Color32(rgb[0], rgb[1], rgb[2], 255));
        }

    // name tab
    const char* name = places3dNpcName(speaker);
    float nw = fontWidth(name, 0.5f) + 16;
    box(X + 76, Y - 12, nw, 20, C2D_Color32(40, 26, 16, 255));
    box(X + 77, Y - 11, nw - 2, 18, C2D_Color32(120, 84, 50, 255));
    fontDraw(name, X + 84, Y - 11, 0.5f, C2D_Color32(255, 214, 110, 255));

    // text, letter by letter
    int left = shown;
    for (int i = 0; i < nLines && left > 0; i++) {
        char buf[96];
        int len = (int)strlen(lines[i]);
        int n = left < len ? left : len;
        memcpy(buf, lines[i], n); buf[n] = 0;
        fontDrawInk(buf, X + 78, Y + 8 + i * LINE_H, TEXT_SCALE, INK);
        left -= n;
    }

    // page dots + "A" prompt
    for (int i = 0; i < nPages; i++)
        box(X + W - 14 - (nPages - i) * 7, Y + H - 9, 4, 4, i == page ? C2D_Color32(205, 140, 60, 255) : C2D_Color32(200, 182, 150, 255));
    if (shown >= total && (age / 20) % 2 == 0)
        fontDrawInk(page + 1 < nPages ? "A >" : "A", X + W - 28, Y + H - 21, 0.46f, C2D_Color32(160, 88, 28, 255));
}
