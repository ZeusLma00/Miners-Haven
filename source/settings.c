// Miner's Haven 3D beta - Settings screen (see settings.h).
#include "settings.h"
#include <citro2d.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include <sys/stat.h>
#include "font.h"
#include "sound.h"
#include "ui.h"
#include "controls.h"
#include "laglog.h"

#define SETTINGS_PATH "sdmc:/3ds/MinersHaven3D/settings.cfg"

Settings gSettings;
static bool open_;
static int  page, sel;             // open tab; picked row in it (the last one is the Reset button)
static int  flash;                 // frames of the "Back to the defaults" note
static int  arm;                   // Reset pressed once: frames left to press it again
static int  openT;                 // frames since the tab opened (rows slide in)

enum { ST_CAMERA, ST_LOOK, ST_INVERT, ST_BOB, ST_SHAKE, ST_BRIGHT, ST_COLOR, ST_DEPTH, ST_DETAIL, ST_CONTROLS, ST_NAMES, ST_POPS, ST_CROSS, ST_CROSSCOL, ST_FPS, ST_MUSIC, ST_SFX,
#if DEBUG_CHEATS
       ST_LAGAUTO, ST_LAGSAVE,
#endif
       ST_DEFAULTS, ST_BUTTON, NUM_ST };   // ST_BUTTON: any row of the Controls tab (which one is sel)
static const struct { const char* name; int icon; const char* help; } ROW[NUM_ST] = {
    [ST_CAMERA]   = { "Camera view", UI_IC_CAMERA, "3rd person: camera behind you. 1st person: through your miner's eyes." },
    [ST_LOOK]     = { "Look speed", UI_IC_TURN, "How fast the look buttons and the C-Stick turn the camera." },
    [ST_INVERT]   = { "Invert look", UI_IC_FLIP, "Push up to look down and down to look up." },
    [ST_BOB]      = { "Head bobbing", UI_IC_STAIRS, "1st person: the view moves a little with every step. Off keeps it still." },
    [ST_SHAKE]    = { "Screen shake", UI_IC_SHAKE, "The camera shakes on crits, boss hits and big breaks." },
    [ST_BRIGHT]   = { "Brightness", UI_IC_FLAME, "Lighter or darker on both screens. 100% is the normal picture." },
    [ST_COLOR]    = { "Saturation", UI_IC_EYE, "How strong the colors are. 0% is black and white, 100% is normal." },
    [ST_DEPTH]    = { "3D depth", UI_IC_CUBE, "How strong the 3D effect is with the 3D slider all the way up." },
    [ST_DETAIL]   = { "Graphics detail", UI_IC_SCREEN, "Low runs smoother on an Old 3DS: simpler trees and props, fewer particles." },
    [ST_CONTROLS] = { "Button hints", UI_IC_PAD, "The hint line at the bottom of the top screen (Mine, Ride the cart...)." },
    [ST_NAMES]    = { "Building names", UI_IC_SIGN, "Names floating over the buildings in town." },
    [ST_POPS]     = { "Ore pop-ups", UI_IC_POPS, "\"+1 Coal\" floating up when a block breaks." },
    [ST_CROSS]    = { "Crosshair", UI_IC_AIM, "The aiming cross in the cave." },
    [ST_CROSSCOL] = { "Crosshair color", UI_IC_AIM, "Classic is white and turns gold on a block. Other colors light up on a block." },
    [ST_FPS]      = { "Show FPS", UI_IC_METER, "Frames per second and how long each frame takes (CPU / GPU), top right." },
#if DEBUG_CHEATS
    [ST_LAGSAVE]  = { "Save lag log", UI_IC_SCROLL, "Saves what the last 20 seconds were spent on. It goes to 3ds/MinersHaven3D/lag-logs on the SD card." },
    [ST_LAGAUTO]  = { "Auto lag log", UI_IC_CLOCK, "Saves a lag log by itself when the game stays under 50 fps for a few seconds." },
#endif
    [ST_MUSIC]    = { "Music", UI_IC_NOTE, "Music loudness." },
    [ST_SFX]      = { "Sounds", UI_IC_SOUND, "Loudness of mining, selling, menus and everything else." },
    [ST_DEFAULTS] = { "Reset to defaults", UI_IC_RESET, "Put every setting back the way it started. Your buttons stay as they are." },
};
// The tabs and what's on them
enum { PG_CAMERA, PG_PICTURE, PG_SCREEN, PG_SOUND, PG_CONTROLS,
#if DEBUG_CHEATS
       PG_DEBUG,                   // debug builds only: the release has no FPS meter and no lag log
#endif
       NUM_PAGES };
static const char* const PAGE_NAME[NUM_PAGES] = { "Camera", "Picture", "Screen", "Sound", "Controls",
#if DEBUG_CHEATS
    "Debug",
#endif
};
#define ROWS_MAX 6                 // rows that fit; the Controls tab scrolls
static const s8 PAGE[NUM_PAGES][ROWS_MAX + 1] = {
    [PG_CAMERA]   = { ST_CAMERA, ST_LOOK, ST_INVERT, ST_BOB, ST_SHAKE, -1 },
    [PG_PICTURE]  = { ST_BRIGHT, ST_COLOR, ST_DEPTH, ST_DETAIL, -1 },
    [PG_SCREEN]   = { ST_CONTROLS, ST_NAMES, ST_POPS, ST_CROSS, ST_CROSSCOL, -1 },
    [PG_SOUND]    = { ST_MUSIC, ST_SFX, -1 },
    [PG_CONTROLS] = { -1 },        // the actions in controls.h
#if DEBUG_CHEATS
    [PG_DEBUG]    = { ST_FPS, ST_LAGSAVE, ST_LAGAUTO, -1 },
#endif
};
// Crosshair colors: away from a block / aiming at one
static const struct { const char* name; u8 idle[3], on[3]; } CROSS[NUM_CROSS_COLORS] = {
    { "Classic", { 230, 230, 230 }, { 255, 215,  90 } },
    { "White",   { 190, 190, 190 }, { 255, 255, 255 } },
    { "Red",     { 190,  50,  46 }, { 255,  70,  64 } },
    { "Orange",  { 190, 104,  30 }, { 255, 146,  44 } },
    { "Yellow",  { 190, 176,  40 }, { 255, 240,  60 } },
    { "Green",   {  56, 170,  60 }, {  90, 255,  96 } },
    { "Cyan",    {  46, 166, 180 }, {  80, 240, 255 } },
    { "Blue",    {  58, 100, 200 }, {  90, 150, 255 } },
    { "Purple",  { 132,  72, 190 }, { 186, 110, 255 } },
    { "Pink",    { 190,  78, 140 }, { 255, 116, 196 } },
};
static int first;                  // Controls tab: the top row in view
static int waitBtn;                // frames left to press the new button for the picked action (0 = not waiting)
static int swapped = -1;           // the action that got the old button in exchange, for the note
#define WAIT_FRAMES (60 * 6)
static int rowsOn(int p) {
    if (p == PG_CONTROLS) return controlsCount();
    int n = 0;
    while (PAGE[p][n] >= 0) n++;
    return n;
}
static int current(void) { int n = rowsOn(page); return sel >= n ? ST_DEFAULTS : page == PG_CONTROLS ? ST_BUTTON : PAGE[page][sel]; }

static void defaults(Settings* s) {
    s->showControls = true; s->showNames = true; s->showPops = true; s->crosshair = true; s->crossColor = 0; s->shake = true;
    s->invertY = false; s->lookSpeed = 3; s->depthPct = 100; s->musicVol = 8; s->sfxVol = 10;
    s->showFps = false; s->thirdPerson = true;
#if DEBUG_CHEATS
    lagAuto = false;
#endif
    s->headBob = true; s->bright = s->color = 100;
    bool n3ds = false;
    APT_CheckNew3DS(&n3ds);
    s->detail = n3ds ? 2 : 0;          // New 3DS: High, Old 3DS: Low
}
static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

void settingsInit(void) {
    defaults(&gSettings);
    controlsDefaults();
    FILE* f = fopen(SETTINGS_PATH, "rb");
    if (!f) return;
    char line[64];
    while (fgets(line, sizeof line, f)) {
        char key[32]; int v;
        if (sscanf(line, "%31[^=]=%d", key, &v) != 2) continue;
        if (!strcmp(key, "controls")) gSettings.showControls = v != 0;
        else if (!strcmp(key, "names")) gSettings.showNames = v != 0;
        else if (!strcmp(key, "pops")) gSettings.showPops = v != 0;
        else if (!strcmp(key, "crosshair")) gSettings.crosshair = v != 0;
        else if (!strcmp(key, "crosscolor")) gSettings.crossColor = clampi(v, 0, NUM_CROSS_COLORS - 1);
        else if (!strcmp(key, "shake")) gSettings.shake = v != 0;
        else if (!strcmp(key, "invert")) gSettings.invertY = v != 0;
        else if (!strcmp(key, "look")) gSettings.lookSpeed = clampi(v, 1, 5);
        else if (!strcmp(key, "depth")) gSettings.depthPct = clampi(v, 50, 150);
        else if (!strcmp(key, "music")) gSettings.musicVol = clampi(v, 0, 10);
        else if (!strcmp(key, "sfx")) gSettings.sfxVol = clampi(v, 0, 10);
        else if (!strcmp(key, "fps")) gSettings.showFps = v != 0;
#if DEBUG_CHEATS
        else if (!strcmp(key, "lagauto")) lagAuto = v != 0;
#endif
        else if (!strcmp(key, "camera")) gSettings.thirdPerson = v != 0;
        else if (!strcmp(key, "detail")) gSettings.detail = clampi(v, 0, 2);
        else if (!strcmp(key, "bob")) gSettings.headBob = v != 0;
        else if (!strcmp(key, "bright")) gSettings.bright = clampi(v, 50, 150);
        else if (!strcmp(key, "introseen")) gSettings.introSeen = v != 0;
        else if (!strcmp(key, "color")) gSettings.color = clampi(v, 0, 200);
        else if (!strncmp(key, "ctl", 3)) controlsSet(atoi(key + 3), v);
    }
    fclose(f);
    controlsCheck();
}

void settingsSave(void) {
    mkdir("sdmc:/3ds", 0777);
    mkdir("sdmc:/3ds/MinersHaven3D", 0777);
    FILE* f = fopen(SETTINGS_PATH, "wb");
    if (!f) return;
    const Settings* s = &gSettings;
    fprintf(f, "controls=%d\nnames=%d\npops=%d\ncrosshair=%d\nshake=%d\ninvert=%d\nlook=%d\ndepth=%d\nmusic=%d\nsfx=%d\nfps=%d\ncamera=%d\ndetail=%d\n",
            s->showControls, s->showNames, s->showPops, s->crosshair, s->shake, s->invertY,
            s->lookSpeed, s->depthPct, s->musicVol, s->sfxVol, s->showFps, s->thirdPerson, s->detail);
#if DEBUG_CHEATS
    fprintf(f, "lagauto=%d\n", lagAuto);
#endif
    fprintf(f, "crosscolor=%d\n", s->crossColor);
    fprintf(f, "bob=%d\nbright=%d\ncolor=%d\nintroseen=%d\n", s->headBob, s->bright, s->color, s->introSeen);
    for (int i = 0; i < NUM_CTL; i++) fprintf(f, "ctl%d=%d\n", i, controlsGet(i));
    fclose(f);
}

void settingsOpen(void) { open_ = true; page = sel = flash = arm = openT = first = waitBtn = 0; swapped = -1; }
bool settingsActive(void) { return open_; }

static bool* boolOf(int row) {
    switch (row) {
    case ST_CONTROLS: return &gSettings.showControls;
    case ST_NAMES:    return &gSettings.showNames;
    case ST_POPS:     return &gSettings.showPops;
    case ST_CROSS:    return &gSettings.crosshair;
    case ST_SHAKE:    return &gSettings.shake;
    case ST_BOB:      return &gSettings.headBob;
    case ST_INVERT:   return &gSettings.invertY;
    case ST_FPS:      return &gSettings.showFps;
#if DEBUG_CHEATS
    case ST_LAGAUTO:  return &lagAuto;
#endif
    case ST_CAMERA:   return &gSettings.thirdPerson;
    default:          return NULL;
    }
}
// Bottom screen: tabs, the open tab's rows, Reset + Back. x 14..306 is inside the frame.
#define TAB_Y    12
#define ROW_X    14
#define ROW_W   292
#define ROW_Y0   42
#define ROW_H    25
#define CTL_X   176              // switch / slider / picker column
#define CTL_W   124
#define FOOT_Y  195
#define FOOT_H   33
#define RESET_W 172
#define BACK_X  192
#define BACK_W  114

static bool sliderOf(int st, int** v, int* lo, int* hi, int* step) {   // the number a slider row sets
    Settings* s = &gSettings;
    switch (st) {
    case ST_LOOK:   *v = &s->lookSpeed; *lo = 1;  *hi = 5;   *step = 1;  return true;
    case ST_DEPTH:  *v = &s->depthPct;  *lo = 50; *hi = 150; *step = 25; return true;
    case ST_BRIGHT: *v = &s->bright;    *lo = 50; *hi = 150; *step = 10; return true;
    case ST_COLOR:  *v = &s->color;     *lo = 0;  *hi = 200; *step = 20; return true;
    case ST_MUSIC:  *v = &s->musicVol;  *lo = 0;  *hi = 10;  *step = 1;  return true;
    case ST_SFX:    *v = &s->sfxVol;    *lo = 0;  *hi = 10;  *step = 1;  return true;
    }
    return false;
}
static bool isSlider(int st) { int *v, lo, hi, step; return sliderOf(st, &v, &lo, &hi, &step); }
static float sliderPos(int st) { int *v, lo, hi, step; return sliderOf(st, &v, &lo, &hi, &step) ? (*v - lo) / (float)(hi - lo) : 0; }
static bool sliderSet(int st, float k) {              // dragged with the stylus
    int *v, lo, hi, step;
    if (!sliderOf(st, &v, &lo, &hi, &step)) return false;
    k = k < 0 ? 0 : k > 1 ? 1 : k;
    int to = lo + step * (int)(k * (hi - lo) / step + 0.5f);
    if (*v == to) return false;
    *v = to;
    return true;
}
// Change a row by dir (-1 / +1). Returns true if something changed.
static bool change(int row, int dir) {
    bool* b = boolOf(row);
    if (b) { *b = !*b; return true; }
    Settings* s = &gSettings;
    int *v, lo, hi, step, before;
    if (sliderOf(row, &v, &lo, &hi, &step)) { before = *v; *v = clampi(*v + dir * step, lo, hi); return before != *v; }
    switch (row) {
#if DEBUG_CHEATS
    case ST_LAGSAVE: return lagSave();
#endif
    case ST_DETAIL: before = s->detail;   s->detail = clampi(s->detail + dir, 0, 2); return before != s->detail;
    case ST_CROSSCOL: s->crossColor = (s->crossColor + dir + NUM_CROSS_COLORS) % NUM_CROSS_COLORS; return true;   // goes round
    case ST_DEFAULTS:
        if (page == PG_CONTROLS) { controlsDefaults(); swapped = -1; } else defaults(s);
        flash = 90;
        return true;
    }
    return false;
}

#define SLIDE_W 84
static void openPage(int p) { page = (p + NUM_PAGES) % NUM_PAGES; openT = arm = first = 0; swapped = -1; if (sel > rowsOn(page)) sel = rowsOn(page); }
static int  shown(void) { int n = rowsOn(page); return n < ROWS_MAX ? n : ROWS_MAX; }

void settingsInput(u32 kDown, u32 kHeld, touchPosition t, void (*sfx)(int)) {
    static int drag = -1;                             // the slider the stylus is holding
    if (!open_) return;
    if (flash > 0) flash--;
    if (arm > 0) arm--;
    openT++;
    if (!(kHeld & KEY_TOUCH)) drag = -1;
    if (waitBtn > 0) {                                // Controls: the next button is the new one
        u32 key = kDown & controlsCanBind();
        if (key) {
            int other = controlsBind(sel, key);
            swapped = other;
            waitBtn = 0;
            if (sfx) sfx(SFX_BUY);
        } else if (--waitBtn == 0 || (kDown & (KEY_TOUCH | KEY_START))) { waitBtn = 0; if (sfx) sfx(SFX_CURSOR); }
        return;
    }
    if (kDown & KEY_B) { open_ = false; settingsSave(); if (sfx) sfx(SFX_CURSOR); return; }
    if (kDown & (KEY_L | KEY_R)) { openPage(page + (kDown & KEY_R ? 1 : -1)); if (sfx) sfx(SFX_TAB); return; }
    int n = rowsOn(page), was = sel;
    if (kDown & (KEY_DUP | KEY_CPAD_UP))     sel = (sel + n) % (n + 1);
    if (kDown & (KEY_DDOWN | KEY_CPAD_DOWN)) sel = (sel + 1) % (n + 1);
    if (sel != was) { arm = 0; swapped = -1; if (sfx) sfx(SFX_CURSOR); }
    if (sel < n) { if (sel < first) first = sel; else if (sel >= first + ROWS_MAX) first = sel - ROWS_MAX + 1; }
    int dir = 0, st = current();
    bool rebind = st == ST_BUTTON && (kDown & KEY_A);
    bool reset = (kDown & KEY_X) || ((kDown & KEY_A) && st == ST_DEFAULTS);
    if (st != ST_DEFAULTS && st != ST_BUTTON) {
        if (kDown & (KEY_DLEFT | KEY_CPAD_LEFT))   dir = -1;
        if (kDown & (KEY_DRIGHT | KEY_CPAD_RIGHT)) dir = 1;
        if (kDown & KEY_A) {                          // A counts up and wraps to the bottom
            dir = 1;
            if (isSlider(st) && sliderPos(st) >= 1.0f) { sliderSet(st, 0); dir = 0; if (sfx) sfx(SFX_TAB); }
            else if (st == ST_DETAIL && gSettings.detail == 2) { gSettings.detail = 0; dir = 0; if (sfx) sfx(SFX_TAB); }
        }
    }
    if (kDown & KEY_TOUCH) {
        int tb = uiTabHit(ROW_X, TAB_Y, ROW_W, NUM_PAGES, t.px, t.py);
        if (tb >= 0) { if (tb != page) { openPage(tb); if (sfx) sfx(SFX_TAB); } return; }
        if (uiHit(BACK_X, FOOT_Y, BACK_W, FOOT_H, t.px, t.py)) { open_ = false; settingsSave(); if (sfx) sfx(SFX_CURSOR); return; }
        if (uiHit(ROW_X, FOOT_Y, RESET_W, FOOT_H, t.px, t.py)) { sel = n; reset = true; }
        int row = first + (t.py - ROW_Y0) / ROW_H;
        if (t.py >= ROW_Y0 && row < n && uiHit(ROW_X, ROW_Y0, ROW_W, shown() * ROW_H, t.px, t.py)) {
            if (row != sel) swapped = -1;
            sel = row; arm = 0; st = current();
            if (st == ST_BUTTON) rebind = true;
            else if (isSlider(st)) { if (t.px >= CTL_X - 10) drag = st; }
            else if (!boolOf(st) || st == ST_CAMERA) dir = t.px >= CTL_X && t.px < CTL_X + CTL_W / 2 ? -1 : 1;
            else dir = 1;
        }
    }
    if (drag >= 0 && sliderSet(drag, (t.px - CTL_X - 7) / (SLIDE_W - 15.0f)) && sfx) sfx(SFX_CURSOR);
    if (dir && change(st, dir) && sfx) sfx(SFX_TAB);
    if (rebind) { waitBtn = WAIT_FRAMES; swapped = -1; arm = 0; if (sfx) sfx(SFX_TAB); }
    if (reset) {                                      // asks for a second press
        if (arm > 0) { change(ST_DEFAULTS, 1); arm = 0; if (sfx) sfx(SFX_BUY); }
        else { arm = 180; sel = n; if (sfx) sfx(SFX_TAB); }
    }
}

// ---- drawing ----
void settingsDrawCrosshair(float x, float y, float k, bool onBlock) {
    const u8* c = onBlock ? CROSS[gSettings.crossColor].on : CROSS[gSettings.crossColor].idle;
    u32 edge = C2D_Color32(0, 0, 0, 160), col = C2D_Color32(c[0], c[1], c[2], 255);
    C2D_DrawRectSolid(x - 6 * k, y - k, 0, 4 * k, 2 * k, edge); C2D_DrawRectSolid(x + 2 * k, y - k, 0, 4 * k, 2 * k, edge);
    C2D_DrawRectSolid(x - k, y - 6 * k, 0, 2 * k, 4 * k, edge); C2D_DrawRectSolid(x - k, y + 2 * k, 0, 2 * k, 4 * k, edge);
    C2D_DrawRectSolid(x - 5 * k, y - 0.5f * k, 0, 3 * k, k, col); C2D_DrawRectSolid(x + 2 * k, y - 0.5f * k, 0, 3 * k, k, col);
    C2D_DrawRectSolid(x - 0.5f * k, y - 5 * k, 0, k, 3 * k, col); C2D_DrawRectSolid(x - 0.5f * k, y + 2 * k, 0, k, 3 * k, col);
}
static void valueText(int row, char* out, size_t n) {
    bool* b = boolOf(row);
    const Settings* s = &gSettings;
    if (row == ST_CAMERA) { snprintf(out, n, "%s", s->thirdPerson ? "3rd person" : "1st person"); return; }
    if (b) { snprintf(out, n, "%s", *b ? "On" : "Off"); return; }
    switch (row) {
    case ST_LOOK:  snprintf(out, n, "%d", s->lookSpeed); break;
    case ST_DEPTH: snprintf(out, n, "%d%%", s->depthPct); break;
    case ST_BRIGHT: snprintf(out, n, "%d%%", s->bright); break;
    case ST_COLOR: snprintf(out, n, "%d%%", s->color); break;
    case ST_MUSIC: snprintf(out, n, "%d", s->musicVol); break;
    case ST_SFX:   snprintf(out, n, "%d", s->sfxVol); break;
#if DEBUG_CHEATS
    case ST_LAGSAVE: snprintf(out, n, "%s", lagStatus()); break;
#endif
    case ST_DETAIL: { static const char* const D[3] = { "Low", "Medium", "High" }; snprintf(out, n, "%s", D[s->detail < 0 ? 0 : s->detail > 2 ? 2 : s->detail]); break; }
    case ST_CROSSCOL: snprintf(out, n, "%s", CROSS[s->crossColor].name); break;
    default:       out[0] = 0; break;
    }
}

// Top screen, Controls tab: the picked action and its button up close
static void drawTopButton(void) {
    bool wait = waitBtn > 0;
    int ic = controlsIcon(sel);
    float big = ic == UI_KEY_SELECT ? 2.0f : 4.0f, w = UI_SHARED[ic].w * big, h = UI_SHARED[ic].h * big;
    uiGlow(84, 118, 92, uiCol(UIC_GLOW), wait ? 0.45f + 0.2f * sinf(uiFrame() * 0.12f) : 0.32f);
    uiSocket(26, 60, 116);
    if (wait) uiTitle(UI_CENTER, 84, 100, 1, "?");
    else uiIcon(ic, floorf(84 - w / 2), floorf(118 - h / 2), big, 1.0f);
    uiTitle(UI_LEFT, 152, 52, 0, controlsName(sel));
    if (wait) uiText(UI_LEFT, 153, 83, 0.52f, uiCol(UIC_GOLD), "Press the new button...");
    else if (swapped >= 0) {
        float x = 153 + uiText(UI_LEFT, 153, 84, 0.46f, uiCol(UIC_GOOD), "Swapped: %s is now ", controlsName(swapped));
        uiIcon(controlsIcon(swapped), x, 85, 1.0f, 1.0f);
    } else if (flash > 0) uiText(UI_LEFT, 153, 83, 0.52f, uiCol(UIC_GOOD), "Back to the usual buttons!");
    uiWell(150, 114, 228, 78);
    if (wait) {
        uiTextWrap(160, 122, 208, 0.48f, 17, uiCol(UIC_TEXT), 3, "If another action uses that button, the two trade places.");
        uiBar(160, 170, 208, waitBtn / (float)WAIT_FRAMES, uiCol(UIC_GOLD));
    } else {
        int n = uiTextWrap(160, 122, 208, 0.48f, 17, uiCol(UIC_TEXT), 3, controlsHelp(sel));
        if (n < 3) uiText(UI_LEFT, 160, 174, 0.38f, uiCol(UIC_DIM), "Menus keep their usual buttons.");
    }
    uiHint(200, 204, UI_CENTER, wait ? "{START} or {TOUCH} Never mind" : "{UD} Choose   {A} Change   {L}{R} Tab   {B} Back");
}

// Top screen: the picked setting up close
void settingsDrawTop(void) {
    int st = current();
    bool* b = boolOf(st);
    char v[16];
    valueText(st, v, sizeof v);
    uiScreen(400);
    uiSign(200, 0, "Settings", UI_IC_GEAR);
    if (st == ST_BUTTON) { drawTopButton(); return; }
    uiGlow(84, 118, 92, uiCol(UIC_GLOW), 0.32f);
    uiSocket(34, 68, 100);
    if (st == ST_CROSSCOL) settingsDrawCrosshair(84, 118, 6, uiFrame() % 120 >= 60);   // takes turns: away from a block, on one
    else uiIcon(ROW[st].icon, 52, 86 + floorf(sinf(uiFrame() * 0.05f) * 2), 4.0f, b && st != ST_CAMERA && !*b ? 0.35f : 1.0f);
    uiTitle(UI_LEFT, 152, 52, 0, ROW[st].name);
    if (isSlider(st)) {
        uiBar(153, 86, 150, sliderPos(st), uiCol(UIC_GLOW));
        uiText(UI_LEFT, 312, 83, 0.58f, uiCol(UIC_TEXT), "%s", v);
    } else if (b && st != ST_CAMERA) {
        uiSwitch(153, 84, *b);
        uiText(UI_LEFT, 196, 83, 0.58f, uiCol(*b ? UIC_GOOD : UIC_DIM), "%s", v);
    } else if (v[0]) uiText(UI_LEFT, 153, 83, 0.58f, uiCol(UIC_GOOD), "%s", v);
    else if (flash > 0) uiText(UI_LEFT, 153, 83, 0.52f, uiCol(UIC_GOOD), "Back to the defaults!");
    uiWell(150, 114, 228, 78);
    uiTextWrap(160, 122, 208, 0.48f, 17, uiCol(UIC_TEXT), 4, page == PG_CONTROLS ? "Put every button back where it started." : ROW[st].help);
    uiHint(200, 204, UI_CENTER, "{UD} Choose   {LR} Change   {L}{R} Tab   {B} Back");
}

static void drawButtonRows(void) {
    int n = rowsOn(page), m = shown();
    for (int k = 0; k < m; k++) {
        int i = first + k;
        bool on = i == sel;
        float x = ROW_X + uiSlideIn(openT - k * 2, 10, 300), y = ROW_Y0 + k * ROW_H;
        int ic = controlsIcon(i);
        uiRow(x, y, ROW_W - 12, ROW_H - 2, on);
        uiText(UI_LEFT, x + 12, y + 4, 0.46f, on ? C2D_Color32(255, 255, 255, 255) : i == swapped ? uiCol(UIC_GOOD) : uiCol(UIC_TEXT), "%s", controlsName(i));
        if (on && waitBtn > 0) uiText(UI_RIGHT, x + ROW_W - 22, y + 4, 0.44f, uiFade(uiCol(UIC_GOLD), 0.6f + 0.4f * sinf(uiFrame() * 0.15f)), "Press a button...");
        else uiIcon(ic, x + ROW_W - 44 - UI_SHARED[ic].w / 2, y + 4, 1.0f, 1.0f);
    }
    uiScroll(ROW_X + ROW_W - 7, ROW_Y0, m * ROW_H - 2, first, m, n);
}
void settingsDrawBottom(void) {
    static float barY = -1;                           // the lit row glides to the picked one
    int n = rowsOn(page);
    uiScreen(320);
    uiTabs(ROW_X, TAB_Y, ROW_W, PAGE_NAME, NULL, NUM_PAGES, page);
    C2D_DrawRectSolid(ROW_X, TAB_Y + 25, 0, ROW_W, 2, uiCol(UIC_GLOW));
    if (page == PG_CONTROLS) { drawButtonRows(); goto foot; }
    float to = ROW_Y0 + (sel < n ? sel : n) * ROW_H;
    if (openT <= 1) barY = to;
    uiGlide(&barY, to);
    for (int i = 0; i < n; i++) uiRow(ROW_X + uiSlideIn(openT - i * 2, 10, 300), ROW_Y0 + i * ROW_H, ROW_W, ROW_H - 2, false);
    if (sel < n) uiRow(ROW_X + uiSlideIn(openT - sel * 2, 10, 300), barY, ROW_W, ROW_H - 2, true);
    for (int i = 0; i < n; i++) {
        int st = PAGE[page][i];
        bool on = i == sel, *b = boolOf(st);
        float x = ROW_X + uiSlideIn(openT - i * 2, 10, 300), y = ROW_Y0 + i * ROW_H, cx = x + CTL_X - ROW_X;
        char v[16];
        valueText(st, v, sizeof v);
        if (st == ST_CROSSCOL) settingsDrawCrosshair(x + 15, y + 11, 1.5f, true);
        else uiIcon(ROW[st].icon, x + 7, y + 3, 1.0f, 1.0f);
        uiText(UI_LEFT, x + 30, y + 4, 0.46f, on ? C2D_Color32(255, 255, 255, 255) : uiCol(UIC_TEXT), "%s", ROW[st].name);
        if (isSlider(st)) {
            uiSlider(cx, y + 1, SLIDE_W, sliderPos(st), on);
            uiText(UI_RIGHT, x + ROW_W - 8, y + 4, 0.44f, uiCol(UIC_TEXT), "%s", v);
        } else if (b && st != ST_CAMERA) uiSwitch(x + ROW_W - 42, y + 2, *b);
#if DEBUG_CHEATS
        else if (st == ST_LAGSAVE) uiMini(cx, y + 2, CTL_W - 8, 18, "Save now", -1, on ? UIB_ON : UIB_IDLE);   // (a button)
#endif
        else uiPicker(cx, y + 1, CTL_W - 8, v, on);
    }
    if (page == PG_PICTURE) {                         // colors to judge the picture by (they change with it)
        static const u8 C[8][3] = { { 226, 62, 58 }, { 240, 146, 50 }, { 246, 214, 80 }, { 96, 196, 86 }, { 70, 190, 206 }, { 74, 110, 220 }, { 158, 92, 214 }, { 232, 120, 176 } };
        uiWell(ROW_X, 145, ROW_W, 44);
        for (int i = 0; i < 8; i++) C2D_DrawRectSolid(22 + i * 34.5f, 150, 0, 34.5f, 17, C2D_Color32(C[i][0], C[i][1], C[i][2], 255));
        for (int i = 0; i < 12; i++) { int g = i * 255 / 11; C2D_DrawRectSolid(22 + i * 23, 167, 0, 23, 17, C2D_Color32(g, g, g, 255)); }
    }
    if (page == PG_SOUND) {                                  // the Sound tab has room: bars that dance to your volumes
        float k = gSettings.musicVol / 10.0f;
        uiWell(ROW_X, 98, ROW_W, 90);
        uiIcon(UI_IC_NOTE, 24, 106 + floorf(sinf(uiFrame() * 0.1f) * 2), 2.0f, 0.3f + 0.7f * k);
        for (int i = 0; i < 22; i++) {
            float h = (0.35f + 0.33f * sinf(uiFrame() * (0.07f + (i % 5) * 0.013f) + i * 1.7f) + 0.32f * sinf(uiFrame() * 0.16f + i * 0.6f)) * 62 * k;
            int nb = (int)(h / 5);
            for (int j = 0; j <= nb; j++) C2D_DrawRectSolid(68 + i * 10.5f, 178 - j * 5, 0, 8, 4, uiFade(uiCol(j == nb ? UIC_TEXT : UIC_GLOW), 0.45f + 0.05f * j));
        }
    }
foot:
    uiButton(ROW_X, FOOT_Y, RESET_W, FOOT_H, arm > 0 ? "Press again to reset" : flash > 0 ? "All reset!" : page == PG_CONTROLS ? "Usual buttons" : "Reset to defaults", UI_IC_RESET, sel == n || arm > 0 ? UIB_ON : UIB_IDLE);
    uiButton(BACK_X, FOOT_Y, BACK_W, FOOT_H, "Back", UI_KEY_B, UIB_IDLE);
}
