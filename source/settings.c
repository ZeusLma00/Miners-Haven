// Miner's Haven 3D beta - Settings screen (see settings.h).
#include "settings.h"
#include <citro2d.h>
#include <stdio.h>
#include <string.h>
#include <math.h>
#include <sys/stat.h>
#include "font.h"
#include "sound.h"
#include "ui.h"

#ifndef DEBUG_CHEATS
#define DEBUG_CHEATS 0
#endif
#define SETTINGS_PATH "sdmc:/3ds/MinersHaven3D/settings.cfg"

Settings gSettings;
static bool open_;
static int  page, sel;             // open tab; picked row in it (the last one is the Reset button)
static int  flash;                 // frames of the "Back to the defaults" note
static int  arm;                   // Reset pressed once: frames left to press it again
static int  openT;                 // frames since the tab opened (rows slide in)

enum { ST_CAMERA, ST_CONTROLS, ST_NAMES, ST_POPS, ST_CROSS, ST_SHAKE, ST_LOOK, ST_INVERT, ST_DEPTH, ST_MUSIC, ST_SFX, ST_DETAIL,
#if DEBUG_CHEATS
       ST_FPS,                     // debug builds only: the release has no FPS meter
#endif
       ST_DEFAULTS, NUM_ST };
static const char* const NAMES[NUM_ST] = {
    "Camera view", "Show controls", "Building names", "Ore pop-ups", "Crosshair", "Screen shake",
    "Look speed", "Invert look", "3D depth", "Music", "Sounds", "Graphics detail",
#if DEBUG_CHEATS
    "Show FPS",
#endif
    "Reset to defaults",
};
static const char* const HELP[NUM_ST] = {
    "3rd person: camera behind you. 1st person: through your miner's eyes.",
    "The hint line at the bottom of the top screen (A: Mine, X: Ride the cart...).",
    "Names floating over the buildings in town.",
    "\"+1 Coal\" floating up when a block breaks.",
    "The aiming cross in the cave.",
    "The camera shakes on crits, boss hits and big breaks.",
    "How fast the D-Pad and C-Stick turn the camera.",
    "Push up to look down and down to look up.",
    "How strong the 3D effect is with the 3D slider all the way up.",
    "Music loudness.",
    "Loudness of mining, selling, menus and everything else.",
    "Low runs smoother on an Old 3DS: simpler trees and props, fewer particles.",
#if DEBUG_CHEATS
    "Frames per second and how long each frame takes (CPU / GPU), top right.",
#endif
    "Put every setting back the way it started.",
};

static const int ICONS[NUM_ST] = {
    UI_IC_CAMERA, UI_IC_PAD, UI_IC_SIGN, UI_IC_POPS, UI_IC_AIM, UI_IC_SHAKE, UI_IC_TURN, UI_IC_FLIP, UI_IC_CUBE, UI_IC_NOTE, UI_IC_SOUND, UI_IC_SCREEN,
#if DEBUG_CHEATS
    UI_IC_METER,
#endif
    UI_IC_RESET,
};
// The tabs and what's on them
#define NUM_PAGES 3
static const char* const PAGE_NAME[NUM_PAGES] = { "Camera", "Screen", "Sound" };
static const int PAGE_ICON[NUM_PAGES] = { UI_IC_CAMERA, UI_IC_EYE, UI_IC_SOUND };
static const s8 PAGE[NUM_PAGES][7] = {
    { ST_CAMERA, ST_LOOK, ST_INVERT, ST_DEPTH, ST_DETAIL, -1 },
    { ST_CONTROLS, ST_NAMES, ST_POPS, ST_CROSS, ST_SHAKE,
#if DEBUG_CHEATS
      ST_FPS,
#endif
      -1 },
    { ST_MUSIC, ST_SFX, -1 },
};
static int rowsOn(int p) { int n = 0; while (PAGE[p][n] >= 0) n++; return n; }
static int current(void) { int n = rowsOn(page); return sel < n ? PAGE[page][sel] : ST_DEFAULTS; }

static void defaults(Settings* s) {
    s->showControls = true; s->showNames = true; s->showPops = true; s->crosshair = true; s->shake = true;
    s->invertY = false; s->lookSpeed = 3; s->depthPct = 100; s->musicVol = 8; s->sfxVol = 10;
    s->showFps = false; s->thirdPerson = true;
    bool n3ds = false;
    APT_CheckNew3DS(&n3ds);
    s->detail = n3ds ? 2 : 0;          // New 3DS: High, Old 3DS: Low
}
static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

void settingsInit(void) {
    defaults(&gSettings);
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
        else if (!strcmp(key, "shake")) gSettings.shake = v != 0;
        else if (!strcmp(key, "invert")) gSettings.invertY = v != 0;
        else if (!strcmp(key, "look")) gSettings.lookSpeed = clampi(v, 1, 5);
        else if (!strcmp(key, "depth")) gSettings.depthPct = clampi(v, 50, 150);
        else if (!strcmp(key, "music")) gSettings.musicVol = clampi(v, 0, 10);
        else if (!strcmp(key, "sfx")) gSettings.sfxVol = clampi(v, 0, 10);
        else if (!strcmp(key, "fps")) gSettings.showFps = v != 0;
        else if (!strcmp(key, "camera")) gSettings.thirdPerson = v != 0;
        else if (!strcmp(key, "detail")) gSettings.detail = clampi(v, 0, 2);
    }
    fclose(f);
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
    fclose(f);
}

void settingsOpen(void) { open_ = true; page = sel = flash = arm = openT = 0; }
bool settingsActive(void) { return open_; }

static bool* boolOf(int row) {
    switch (row) {
    case ST_CONTROLS: return &gSettings.showControls;
    case ST_NAMES:    return &gSettings.showNames;
    case ST_POPS:     return &gSettings.showPops;
    case ST_CROSS:    return &gSettings.crosshair;
    case ST_SHAKE:    return &gSettings.shake;
    case ST_INVERT:   return &gSettings.invertY;
#if DEBUG_CHEATS
    case ST_FPS:      return &gSettings.showFps;
#endif
    case ST_CAMERA:   return &gSettings.thirdPerson;
    default:          return NULL;
    }
}
// Change a row by dir (-1 / +1). Returns true if something changed.
static bool change(int row, int dir) {
    bool* b = boolOf(row);
    if (b) { *b = !*b; return true; }
    Settings* s = &gSettings;
    int before;
    switch (row) {
    case ST_LOOK:  before = s->lookSpeed; s->lookSpeed = clampi(s->lookSpeed + dir, 1, 5); return before != s->lookSpeed;
    case ST_DEPTH: before = s->depthPct;  s->depthPct = clampi(s->depthPct + dir * 25, 50, 150); return before != s->depthPct;
    case ST_MUSIC: before = s->musicVol;  s->musicVol = clampi(s->musicVol + dir, 0, 10); return before != s->musicVol;
    case ST_SFX:   before = s->sfxVol;    s->sfxVol = clampi(s->sfxVol + dir, 0, 10); return before != s->sfxVol;
    case ST_DETAIL: before = s->detail;   s->detail = clampi(s->detail + dir, 0, 2); return before != s->detail;
    case ST_DEFAULTS: defaults(s); flash = 90; return true;
    }
    return false;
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

static bool isSlider(int st) { return st == ST_LOOK || st == ST_DEPTH || st == ST_MUSIC || st == ST_SFX; }
static float sliderPos(int st) {
    const Settings* s = &gSettings;
    return st == ST_LOOK ? (s->lookSpeed - 1) / 4.0f : st == ST_DEPTH ? (s->depthPct - 50) / 100.0f : st == ST_MUSIC ? s->musicVol / 10.0f : s->sfxVol / 10.0f;
}
static bool sliderSet(int st, float k) {              // dragged with the stylus
    Settings* s = &gSettings;
    k = k < 0 ? 0 : k > 1 ? 1 : k;
    int* v = st == ST_LOOK ? &s->lookSpeed : st == ST_DEPTH ? &s->depthPct : st == ST_MUSIC ? &s->musicVol : &s->sfxVol;
    int to = st == ST_LOOK ? 1 + (int)(k * 4 + 0.5f) : st == ST_DEPTH ? 50 + 25 * (int)(k * 4 + 0.5f) : (int)(k * 10 + 0.5f);
    if (*v == to) return false;
    *v = to;
    return true;
}
#define SLIDE_W 84
static void openPage(int p) { page = (p + NUM_PAGES) % NUM_PAGES; openT = 0; arm = 0; if (sel > rowsOn(page)) sel = rowsOn(page); }

void settingsInput(u32 kDown, u32 kHeld, touchPosition t, void (*sfx)(int)) {
    static int drag = -1;                             // the slider the stylus is holding
    if (!open_) return;
    if (flash > 0) flash--;
    if (arm > 0) arm--;
    openT++;
    if (!(kHeld & KEY_TOUCH)) drag = -1;
    if (kDown & KEY_B) { open_ = false; settingsSave(); if (sfx) sfx(SFX_CURSOR); return; }
    if (kDown & (KEY_L | KEY_R)) { openPage(page + (kDown & KEY_R ? 1 : -1)); if (sfx) sfx(SFX_TAB); return; }
    int n = rowsOn(page), was = sel;
    if (kDown & (KEY_DUP | KEY_CPAD_UP))     sel = (sel + n) % (n + 1);
    if (kDown & (KEY_DDOWN | KEY_CPAD_DOWN)) sel = (sel + 1) % (n + 1);
    if (sel != was) { arm = 0; if (sfx) sfx(SFX_CURSOR); }
    int dir = 0, st = current();
    bool reset = (kDown & KEY_X) || ((kDown & KEY_A) && st == ST_DEFAULTS);
    if (st != ST_DEFAULTS) {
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
        int row = (t.py - ROW_Y0) / ROW_H;
        if (t.py >= ROW_Y0 && row < n && uiHit(ROW_X, ROW_Y0, ROW_W, n * ROW_H, t.px, t.py)) {
            sel = row; arm = 0; st = current();
            if (isSlider(st)) { if (t.px >= CTL_X - 10) drag = st; }
            else if (!boolOf(st) || st == ST_CAMERA) dir = t.px >= CTL_X && t.px < CTL_X + CTL_W / 2 ? -1 : 1;
            else dir = 1;
        }
    }
    if (drag >= 0 && sliderSet(drag, (t.px - CTL_X - 7) / (SLIDE_W - 15.0f)) && sfx) sfx(SFX_CURSOR);
    if (dir && change(st, dir) && sfx) sfx(SFX_TAB);
    if (reset) {                                      // asks for a second press
        if (arm > 0) { change(ST_DEFAULTS, 1); arm = 0; if (sfx) sfx(SFX_BUY); }
        else { arm = 180; sel = n; if (sfx) sfx(SFX_TAB); }
    }
}

// ---- drawing ----
static void valueText(int row, char* out, size_t n) {
    bool* b = boolOf(row);
    const Settings* s = &gSettings;
    if (row == ST_CAMERA) { snprintf(out, n, "%s", s->thirdPerson ? "3rd person" : "1st person"); return; }
    if (b) { snprintf(out, n, "%s", *b ? "On" : "Off"); return; }
    switch (row) {
    case ST_LOOK:  snprintf(out, n, "%d", s->lookSpeed); break;
    case ST_DEPTH: snprintf(out, n, "%d%%", s->depthPct); break;
    case ST_MUSIC: snprintf(out, n, "%d", s->musicVol); break;
    case ST_SFX:   snprintf(out, n, "%d", s->sfxVol); break;
    case ST_DETAIL: { static const char* const D[3] = { "Low", "Medium", "High" }; snprintf(out, n, "%s", D[s->detail < 0 ? 0 : s->detail > 2 ? 2 : s->detail]); break; }
    default:       out[0] = 0; break;
    }
}

// Top screen: the picked setting up close
void settingsDrawTop(void) {
    int st = current();
    bool* b = boolOf(st);
    char v[16];
    valueText(st, v, sizeof v);
    uiScreen(400);
    uiSign(200, 0, "Settings", UI_IC_GEAR);
    uiGlow(84, 118, 92, uiCol(UIC_GLOW), 0.32f);
    uiSocket(34, 68, 100);
    uiIcon(ICONS[st], 52, 86 + floorf(sinf(uiFrame() * 0.05f) * 2), 4.0f, b && st != ST_CAMERA && !*b ? 0.35f : 1.0f);
    uiTitle(UI_LEFT, 152, 52, 0, st == ST_DEFAULTS ? "Reset to defaults" : NAMES[st]);
    if (isSlider(st)) {
        uiBar(153, 86, 150, sliderPos(st), uiCol(UIC_GLOW));
        uiText(UI_LEFT, 312, 83, 0.58f, uiCol(UIC_TEXT), "%s", v);
    } else if (b && st != ST_CAMERA) {
        uiSwitch(153, 84, *b);
        uiText(UI_LEFT, 196, 83, 0.58f, uiCol(*b ? UIC_GOOD : UIC_DIM), "%s", v);
    } else if (v[0]) uiText(UI_LEFT, 153, 83, 0.58f, uiCol(UIC_GOOD), "%s", v);
    else if (flash > 0) uiText(UI_LEFT, 153, 83, 0.52f, uiCol(UIC_GOOD), "Back to the defaults!");
    uiWell(150, 114, 228, 78);
    uiTextWrap(160, 122, 208, 0.48f, 17, uiCol(UIC_TEXT), 4, HELP[st]);
    uiHint(200, 204, UI_CENTER, "{UD} Choose   {LR} Change   {L}{R} Tab   {B} Back");
}

void settingsDrawBottom(void) {
    static float barY = -1;                           // the lit row glides to the picked one
    int n = rowsOn(page);
    uiScreen(320);
    uiTabs(ROW_X, TAB_Y, ROW_W, PAGE_NAME, PAGE_ICON, NUM_PAGES, page);
    C2D_DrawRectSolid(ROW_X, TAB_Y + 25, 0, ROW_W, 2, uiCol(UIC_GLOW));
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
        uiIcon(ICONS[st], x + 7, y + 3, 1.0f, 1.0f);
        uiText(UI_LEFT, x + 30, y + 4, 0.46f, on ? C2D_Color32(255, 255, 255, 255) : uiCol(UIC_TEXT), "%s", NAMES[st]);
        if (isSlider(st)) {
            uiSlider(cx, y + 1, SLIDE_W, sliderPos(st), on);
            uiText(UI_RIGHT, x + ROW_W - 8, y + 4, 0.44f, uiCol(UIC_TEXT), "%s", v);
        } else if (b && st != ST_CAMERA) uiSwitch(x + ROW_W - 42, y + 2, *b);
        else uiPicker(cx, y + 1, CTL_W - 8, v, on);
    }
    if (page == 2) {                                  // the Sound tab has room: bars that dance to your volumes
        float k = gSettings.musicVol / 10.0f;
        uiWell(ROW_X, 98, ROW_W, 90);
        uiIcon(UI_IC_NOTE, 24, 106 + floorf(sinf(uiFrame() * 0.1f) * 2), 2.0f, 0.3f + 0.7f * k);
        for (int i = 0; i < 22; i++) {
            float h = (0.35f + 0.33f * sinf(uiFrame() * (0.07f + (i % 5) * 0.013f) + i * 1.7f) + 0.32f * sinf(uiFrame() * 0.16f + i * 0.6f)) * 62 * k;
            int nb = (int)(h / 5);
            for (int j = 0; j <= nb; j++) C2D_DrawRectSolid(68 + i * 10.5f, 178 - j * 5, 0, 8, 4, uiFade(uiCol(j == nb ? UIC_TEXT : UIC_GLOW), 0.45f + 0.05f * j));
        }
    }
    uiButton(ROW_X, FOOT_Y, RESET_W, FOOT_H, arm > 0 ? "Press again to reset" : flash > 0 ? "All reset!" : "Reset to defaults", UI_IC_RESET, sel == n || arm > 0 ? UIB_ON : UIB_IDLE);
    uiButton(BACK_X, FOOT_Y, BACK_W, FOOT_H, "Back", UI_KEY_B, UIB_IDLE);
}
