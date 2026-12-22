// Miner's Haven 3D beta - Settings screen (see settings.h).
#include "settings.h"
#include <citro2d.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include "font.h"
#include "sound.h"

#ifndef DEBUG_CHEATS
#define DEBUG_CHEATS 0
#endif
#define SETTINGS_PATH "sdmc:/3ds/MinersHaven3D/settings.cfg"

Settings gSettings;
static bool open_;
static int  sel;
static int  flash;                 // frames of the "Saved" note after Defaults

enum { ST_CAMERA, ST_CONTROLS, ST_NAMES, ST_POPS, ST_CROSS, ST_SHAKE, ST_LOOK, ST_INVERT, ST_DEPTH, ST_MUSIC, ST_SFX, ST_DETAIL,
#if DEBUG_CHEATS
       ST_FPS,                     // debug builds only: the release has no FPS meter
#endif
       ST_DEFAULTS, NUM_ST };
static const char* const NAMES[NUM_ST] = {
    "Camera view", "Show controls", "Building names", "Ore pop-ups", "Crosshair", "Screen shake",
    "Look speed", "Invert look", "3D depth", "Music volume", "Sound volume", "Graphics detail",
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

void settingsOpen(void) { open_ = true; sel = 0; flash = 0; }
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

#define ROW_Y0  28
#define ROW_H   15              // 14 rows in debug builds: 28 + 14 * 15 = 238
#define ARROW_L 196             // "<" and ">" touch areas on the bottom screen
#define ARROW_R 290

void settingsInput(u32 kDown, u32 kHeld, touchPosition t, void (*sfx)(int)) {
    (void)kHeld;
    if (!open_) return;
    if (flash > 0) flash--;
    if (kDown & KEY_B) { open_ = false; settingsSave(); if (sfx) sfx(SFX_CURSOR); return; }
    if (kDown & (KEY_DUP | KEY_CPAD_UP))     { sel = (sel + NUM_ST - 1) % NUM_ST; if (sfx) sfx(SFX_CURSOR); }
    if (kDown & (KEY_DDOWN | KEY_CPAD_DOWN)) { sel = (sel + 1) % NUM_ST; if (sfx) sfx(SFX_CURSOR); }
    int dir = 0;
    if (kDown & (KEY_DLEFT | KEY_CPAD_LEFT))   dir = -1;
    if (kDown & (KEY_DRIGHT | KEY_CPAD_RIGHT)) dir = 1;
    if (kDown & KEY_A) dir = 1;
    if ((kDown & KEY_A) && sel != ST_DEFAULTS && !boolOf(sel)) {    // A on a number: count up, wrap to the bottom
        Settings* s = &gSettings;
        if (sel == ST_LOOK && s->lookSpeed == 5) { s->lookSpeed = 1; dir = 0; if (sfx) sfx(SFX_TAB); }
        else if (sel == ST_DEPTH && s->depthPct == 150) { s->depthPct = 50; dir = 0; if (sfx) sfx(SFX_TAB); }
        else if (sel == ST_MUSIC && s->musicVol == 10) { s->musicVol = 0; dir = 0; if (sfx) sfx(SFX_TAB); }
        else if (sel == ST_SFX && s->sfxVol == 10) { s->sfxVol = 0; dir = 0; if (sfx) sfx(SFX_TAB); }
        else if (sel == ST_DETAIL && s->detail == 2) { s->detail = 0; dir = 0; if (sfx) sfx(SFX_TAB); }
    }
    if (sel == ST_DEFAULTS && dir != 0 && !(kDown & KEY_A)) dir = 0;       // only A resets
    if (kDown & KEY_TOUCH) {
        int row = (t.py - ROW_Y0) / ROW_H;
        if (t.py >= ROW_Y0 && row >= 0 && row < NUM_ST) {
            sel = row;
            if (row == ST_DEFAULTS) dir = 1;
            else if (t.px >= ARROW_L - 8 && t.px < ARROW_L + 22) dir = -1;
            else dir = 1;
        }
    }
    if (dir && change(sel, dir) && sfx) sfx(SFX_TAB);
}

// ---- drawing ----
static void rect(float x, float y, float w, float h, u32 c) { C2D_DrawRectSolid(x, y, 0, w, h, c); }
static void text(float x, float y, float scale, u32 c, const char* s, int align) {
    float w = fontWidthC(s, scale, c);
    if (align == 1) x -= w / 2; else if (align == 2) x -= w;
    fontDraw(s, x, y, scale, c);
}
static u32 rgb(int r, int g, int b) { return C2D_Color32(r, g, b, 255); }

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

void settingsDrawTop(void) {
    // night-mine backdrop: deep blue to near black, with lantern-gold trim
    for (int i = 0; i < 12; i++) rect(0, i * 20, 400, 20, rgb(22 - i, 24 - i, 44 - i * 2));
    rect(0, 46, 400, 2, rgb(200, 150, 60));
    text(200, 10, 0.8f, rgb(255, 215, 110), "SETTINGS", 1);
    text(200, 70, 0.6f, rgb(255, 255, 255), NAMES[sel], 1);
    char v[16];
    valueText(sel, v, sizeof v);
    if (v[0]) text(200, 96, 0.7f, rgb(140, 238, 140), v, 1);
    text(200, 134, 0.42f, rgb(205, 205, 222), HELP[sel], 1);
    if (flash > 0) text(200, 160, 0.45f, rgb(255, 200, 70), "Back to the defaults", 1);
    rect(0, 214, 400, 2, rgb(200, 150, 60));
    text(200, 220, 0.42f, rgb(180, 180, 205), "Up/Down: choose    Left/Right or A: change    B: back", 1);
}

void settingsDrawBottom(void) {
    rect(0, 0, 320, 240, rgb(16, 14, 24));
    rect(0, 0, 320, 24, rgb(60, 40, 24));
    rect(0, 24, 320, 2, rgb(200, 150, 60));
    text(160, 4, 0.5f, rgb(255, 215, 110), "Settings", 1);
    for (int i = 0; i < NUM_ST; i++) {
        float y = ROW_Y0 + i * ROW_H;
        bool on = i == sel;
        if (on) { rect(4, y - 1, 312, ROW_H, rgb(70, 52, 30)); rect(4, y - 1, 3, ROW_H, rgb(255, 200, 70)); }
        text(14, y + 1, 0.42f, on ? rgb(255, 230, 150) : rgb(220, 220, 235), NAMES[i], 0);
        char v[16];
        valueText(i, v, sizeof v);
        if (!v[0]) continue;
        bool* b = boolOf(i);
        u32 vc = i == ST_CAMERA ? rgb(255, 255, 255) : b ? (*b ? rgb(140, 238, 140) : rgb(255, 125, 120)) : rgb(255, 255, 255);
        text(ARROW_L, y + 1, 0.42f, on ? rgb(255, 200, 70) : rgb(120, 110, 130), "<", 0);
        text((ARROW_L + ARROW_R + 10) / 2.0f, y + 1, 0.42f, vc, v, 1);
        text(ARROW_R, y + 1, 0.42f, on ? rgb(255, 200, 70) : rgb(120, 110, 130), ">", 0);
    }
}
