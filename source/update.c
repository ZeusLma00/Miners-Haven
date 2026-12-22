// Miner's Haven 3D - in-game updates: background thread, installing, screens (see update.h).
// The order that keeps the player's game safe: download it all into memory, check it
// (updcore.c), and only then hand it to the system. The system swaps the old version for
// the new one in the last step, so anything that stops before it leaves the old one.
#include "update.h"
#include "updcore.h"
#include "patchnotes.h"
#include <citro2d.h>
#include <curl/curl.h>
#include <malloc.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include "font.h"
#include "sound.h"

#define CFG_PATH   "sdmc:/3ds/MinersHaven3D/update.cfg"     // skip = the version the player said "Later" to, seen = the last patch notes
#define NOTES_PATH "sdmc:/3ds/MinersHaven3D/notes.txt"      // the new version's notes, kept by the version that installed it
#define SOC_SIZE  0x100000
#define CHUNK     (128 * 1024)

typedef enum {
    US_IDLE,            // not asked yet
    US_CHECKING,
    US_NONE,            // up to date, or couldn't ask: nothing is shown
    US_READY,           // found one: rel
    US_DOWNLOADING,
    US_INSTALLING,
    US_DONE,            // installed, waiting for the restart
    US_FAILED,          // why
} UState;

static volatile int  state = US_IDLE;           // the thread writes it last, once its results are in place
static volatile bool cancel;
static volatile u32  got, total;                // progress bar
static UpdRelease    rel;
static char          why[2][64];                // error text, two lines
static bool          badClock;                  // the check failed on the HTTPS certificate
static bool          touchedGame;               // it failed while the system was installing
static Thread        thread;
static bool          open_, asked, restart_;
static int           openT;
static int           skip[3], seen[3], cur[3];
static char          mine[UPD_NOTES];           // this version's notes, from GitHub (the check fills it)
static bool          notesWanted;               // this version's notes haven't been seen
static bool          notesReady, notesShown;    // their button is on the title / the player has had it in front of them

static void saveCfg(void) {
    mkdir("sdmc:/3ds", 0777);
    mkdir("sdmc:/3ds/MinersHaven3D", 0777);
    FILE* f = fopen(CFG_PATH, "w");
    if (!f) return;
    fprintf(f, "skip=%d.%d.%d\nseen=%d.%d.%d\n", skip[0], skip[1], skip[2], seen[0], seen[1], seen[2]);
    fclose(f);
}
// Before the restart: the next version finds its notes here, even with Wi-Fi off
static void keepNotes(void) {
    FILE* f = fopen(NOTES_PATH, "w");
    if (!f) return;
    fprintf(f, "V%d.%d.%d\n%s", rel.ver[0], rel.ver[1], rel.ver[2], rel.notes);
    fclose(f);
}
static bool loadNotes(void) {
    static char text[UPD_NOTES];
    char ver[32] = "";
    int v[3];
    FILE* f = fopen(NOTES_PATH, "r");
    if (!f) return false;
    bool ok = fgets(ver, sizeof ver, f) != NULL;
    ver[strcspn(ver, "\r\n")] = 0;
    text[ok ? fread(text, 1, sizeof text - 1, f) : 0] = 0;
    fclose(f);
    return ok && updParseVersion(ver, v) && updCompare(v, cur) == 0 && notesParse(text);
}
static void notesDone(void) {
    notesWanted = notesReady = false;
    memcpy(seen, cur, sizeof seen);
    saveCfg();
    remove(NOTES_PATH);
}

void updateInit(bool hasSaves) {
    updParseVersion(APP_VERSION_STR, cur);
    FILE* f = fopen(CFG_PATH, "r");
    if (f) {
        char line[48];
        int v[3];
        while (fgets(line, sizeof line, f)) {
            if (sscanf(line, "skip=%d.%d.%d", &v[0], &v[1], &v[2]) == 3) memcpy(skip, v, sizeof skip);
            if (sscanf(line, "seen=%d.%d.%d", &v[0], &v[1], &v[2]) == 3) memcpy(seen, v, sizeof seen);
        }
        fclose(f);
    }
    if (updCompare(seen, cur) == 0) return;
    if (!seen[0] && !hasSaves) { notesDone(); return; }     // a new player: nothing is "new" to them
    notesWanted = true;
    notesReady = loadNotes();
    if (!notesReady) remove(NOTES_PATH);        // another version's, or unreadable: ask GitHub instead
}

static bool busy(void) { int s = state; return s == US_CHECKING || s == US_DOWNLOADING || s == US_INSTALLING; }
static void finish(int s) { __sync_synchronize(); state = s; }

// ---- background thread ----
static bool onLoad(uint32_t g, uint32_t t) { got = g; total = t; return cancel; }

static u32* socBuf;
static bool netOpen(void) {
    socBuf = memalign(0x1000, SOC_SIZE);
    if (!socBuf) return false;
    if (R_FAILED(socInit(socBuf, SOC_SIZE))) { free(socBuf); socBuf = NULL; return false; }
    if (R_FAILED(sslcInit(0))) { socExit(); free(socBuf); socBuf = NULL; return false; }   // random numbers for HTTPS
    curl_global_init(CURL_GLOBAL_DEFAULT);
    return true;
}
static void netClose(void) {
    curl_global_cleanup();
    sslcExit();
    socExit();
    free(socBuf);
    socBuf = NULL;
}
static bool wifiOn(void) {
    u32 st = 0;
    if (R_FAILED(acInit())) return true;        // can't tell: just try
    Result r = ACU_GetWifiStatus(&st);
    acExit();
    return R_FAILED(r) || st != 0;
}

static void checkThread(void* arg) {
    (void)arg;
    // right after the console starts the game, Wi-Fi may still be connecting
    for (int i = 0; i < 40 && !wifiOn() && !cancel; i++) svcSleepThread(250000000LL);
    int end = US_NONE;
    if (!cancel && wifiOn() && netOpen()) {
        UpdError e = updCheck(cur, &rel, mine, onLoad);
        if (e == UPE_OK) end = US_READY;
        badClock = e == UPE_SECURE;
        netClose();
    }
    finish(cancel && end != US_READY ? US_IDLE : end);     // stopped for co-op: ask again later
}

static void fail(const char* a, const char* b) {
    snprintf(why[0], sizeof why[0], "%s", a);
    snprintf(why[1], sizeof why[1], "%s", b);
    finish(US_FAILED);
}
static void failLoad(UpdError e) {
    switch (e) {
    case UPE_SECURE:  fail("Couldn't connect safely.", "Check the date and time in System Settings."); break;
    case UPE_SERVER:  fail("GitHub isn't answering right now.", "Try again in a while."); break;
    case UPE_CUTOFF:  fail("The download was cut off.", "Check your Wi-Fi, then try again."); break;
    case UPE_BADFILE: fail("The downloaded file wasn't right,", "so it was thrown away."); break;
    case UPE_MEMORY:  fail("Not enough free memory.", "Restart the game, then try again."); break;
    default:          fail("Couldn't reach the internet.", "Check your Wi-Fi, then try again."); break;
    }
}

static bool batteryOk(void) {
    u8 level = 5, charging = 0;
    if (R_FAILED(ptmuInit())) return true;
    if (R_FAILED(PTMU_GetBatteryLevel(&level))) level = 5;
    PTMU_GetBatteryChargeState(&charging);
    ptmuExit();
    return charging || level > 1;
}
static bool sdRoom(u32 need) {
    FS_ArchiveResource r;
    if (R_FAILED(FSUSER_GetSdmcArchiveResource(&r))) return true;     // can't tell: the install itself will say
    return (u64)r.freeClusters * r.clusterSize > (u64)need;
}

static bool installCia(const u8* cia, u32 size, u64 titleId) {
    Handle h;
    Result r = AM_StartCiaInstall(MEDIATYPE_SD, &h);
    for (u32 at = 0; R_SUCCEEDED(r) && at < size; ) {
        u32 n = size - at < CHUNK ? size - at : CHUNK, wrote = 0;
        r = cancel ? -1 : FSFILE_Write(h, &wrote, at, cia + at, n, FS_WRITE_FLUSH);
        if (R_SUCCEEDED(r) && wrote != n) r = -1;
        if (R_FAILED(r)) { AM_CancelCIAInstall(h); break; }
        at += n;
        got = at;
    }
    if (R_FAILED(r)) return false;
    touchedGame = true;
    if (R_FAILED(AM_FinishCiaInstall(h))) return false;
    // ask the system what it has now
    AM_TitleEntry t;
    return R_SUCCEEDED(AM_GetTitleInfo(MEDIATYPE_SD, 1, &titleId, &t)) && t.version == updCiaVersion(cia);
}

static void updateThread(void* arg) {
    (void)arg;
    u64 titleId = 0;
    u8* cia;
    if (R_FAILED(APT_GetProgramID(&titleId)) || !titleId) { fail("Couldn't tell which game to update.", "Install the new .cia by hand instead."); return; }
    if (!batteryOk()) { fail("The battery is almost empty.", "Plug in the charger, then try again."); return; }
    if (!sdRoom(rel.size * 2 + 1024 * 1024)) { fail("The SD card is too full.", "Free up some space, then try again."); return; }
    if (!wifiOn()) { failLoad(UPE_OFFLINE); return; }
    if (!netOpen()) { failLoad(UPE_MEMORY); return; }
    UpdError e = updDownload(&rel, titleId, &cia, onLoad);
    netClose();
    if (e == UPE_CANCELLED || (e == UPE_OK && cancel)) { free(cia); finish(US_READY); return; }
    if (e != UPE_OK) { failLoad(e); return; }
    got = 0;
    finish(US_INSTALLING);
    bool ok = false;
    if (R_SUCCEEDED(amInit())) { ok = installCia(cia, rel.size, titleId); amExit(); }
    free(cia);
    if (ok) { keepNotes(); finish(US_DONE); }
    else fail("The console couldn't install the update.", "Try again.");
}

static void joinThread(void) {
    if (!thread) return;
    threadJoin(thread, U64_MAX);
    threadFree(thread);
    thread = NULL;
}
static void startThread(void (*fn)(void*), int first, int onError) {
    joinThread();
    cancel = false;
    got = total = 0;
    touchedGame = false;
    state = first;
    s32 prio = 0x30;
    svcGetThreadPriority(&prio, CUR_THREAD_HANDLE);
    if (prio < 0x3F) prio++;                    // below the game loop, so it never steals frames
    bool n3ds = false;
    APT_CheckNew3DS(&n3ds);
    if (n3ds) thread = threadCreate(fn, NULL, 128 * 1024, prio, 2, false);      // New 3DS: the spare core
    if (!thread) thread = threadCreate(fn, NULL, 128 * 1024, prio, -2, false);
    if (!thread) state = onError;
}

// ---- the title screen ----
static void openPrompt(void) { open_ = asked = true; openT = 0; }

void updateTick(int spot) {
    static bool home = true, sleep = true;
    if (thread && !busy()) {                    // it's done (or about to return)
        joinThread();
        if (notesWanted && !notesReady && mine[0]) notesReady = notesParse(mine);
    }
    if (state == US_IDLE && !thread && spot != UPT_ELSEWHERE) startThread(checkThread, US_CHECKING, US_NONE);
    if (state == US_READY && spot == UPT_MENU && !updateActive() && !asked && updCompare(rel.ver, skip) != 0) openPrompt();
    if (open_) openT++;
    // no HOME button while the system is writing the new version
    bool h = state != US_INSTALLING;
    if (h != home) { home = h; aptSetHomeAllowed(h); }
    // and closing the lid doesn't cut the download off
    h = state != US_DOWNLOADING && state != US_INSTALLING;
    if (h != sleep) { sleep = h; aptSetSleepAllowed(h); }
}

bool updateActive(void) { return open_ || notesActive(); }
void updateGameStarted(void) { if (notesReady && notesShown) notesDone(); }
bool updateRestart(void) { return restart_; }

void updateNetPause(void) { if (state == US_CHECKING) cancel = true; }
void updateNetStop(void) {
    if (!thread) return;
    cancel = true;
    joinThread();
}
void updateExit(void) { updateNetStop(); }

static bool canInstall(void) { return !envIsHomebrew(); }   // a .3dsx isn't an installed title: nothing to replace

// ---- the update screen ----
#define BTN_W 130
#define BTN_H 32
#define BTN_Y 190
typedef struct { const char *a, *b; } Btns;     // left (A) and right (B) button, NULL = none

static Btns buttons(void) {
    switch (state) {
    case US_READY:       return canInstall() ? (Btns){ "A: Update", "B: Later" } : (Btns){ NULL, "B: Back" };
    case US_DOWNLOADING: return (Btns){ NULL, cancel ? NULL : "B: Cancel" };
    case US_DONE:        return (Btns){ "A: Restart", NULL };
    case US_FAILED:      return (Btns){ "A: Try again", "B: Back" };
    default:             return (Btns){ NULL, NULL };
    }
}
static float btnX(Btns b, int right) { return b.a && b.b ? (right ? 168 : 22) : 95; }
static bool hit(touchPosition t, float x) { return t.px >= x && t.px < x + BTN_W && t.py >= BTN_Y && t.py < BTN_Y + BTN_H; }

static void later(void) {
    open_ = false;
    memcpy(skip, rel.ver, sizeof skip);
    saveCfg();
}

void updateInput(u32 kDown, touchPosition t, void (*sfx)(int)) {
    if (notesActive()) { notesInput(kDown, t, sfx); return; }
    if (!open_ || openT < 20) return;           // it can pop up mid-press: don't take that press
    Btns b = buttons();
    bool touch = kDown & KEY_TOUCH;
    bool yes = b.a && ((kDown & KEY_A) || (touch && hit(t, btnX(b, 0))));
    bool no  = !yes && b.b && ((kDown & KEY_B) || (touch && hit(t, btnX(b, 1))));
    if (!yes && !no) return;
    if (sfx) sfx(yes ? SFX_TAB : SFX_CURSOR);
    switch (state) {
    case US_READY:
        if (no) { later(); break; }             // fallthrough to the download
        startThread(updateThread, US_DOWNLOADING, US_READY);
        break;
    case US_FAILED:
        if (no) { open_ = false; state = US_READY; }
        else startThread(updateThread, US_DOWNLOADING, US_READY);
        break;
    case US_DOWNLOADING: cancel = true; break;
    case US_DONE:
        restart_ = true;
        aptSetChainloaderToSelf();              // the game closes, then the system starts the new version
        break;
    }
}

// ---- drawing ----
static u32 rgb(int r, int g, int b) { return C2D_Color32(r, g, b, 255); }
static void rect(float x, float y, float w, float h, u32 c) { C2D_DrawRectSolid(x, y, 0, w, h, c); }
static void text(float y, float scale, u32 c, const char* s) { fontDraw(s, 160 - fontWidthC(s, scale, c) / 2, y, scale, c); }
static void plank(float x, float y, float w, float h, bool lit) {       // wood + brass, like the title menu
    rect(x - 2, y - 2, w + 4, h + 4, lit ? rgb(217, 164, 65) : rgb(46, 29, 18));
    rect(x, y, w, h, lit ? rgb(150, 100, 52) : rgb(110, 72, 40));
    rect(x, y, w, 3, lit ? rgb(240, 200, 110) : rgb(140, 98, 60));
}

// The buttons under the title menu: Update, Patch notes, or both side by side
#define BAN_Y 207
#define BAN_H 20
typedef struct { float x, w; } Ban;             // w 0 = not there
static bool banOn(int spot) { return !updateActive() && spot != UPT_ELSEWHERE; }
static Ban banUpdate(int spot) {
    if (!banOn(spot) || state != US_READY) return (Ban){ 0, 0 };
    return notesReady ? (Ban){ 14, 126 } : (Ban){ 60, 200 };
}
static Ban banNotes(int spot) {
    if (!banOn(spot) || !notesReady) return (Ban){ 0, 0 };
    return state == US_READY ? (Ban){ 146, 126 } : (Ban){ 60, 200 };
}
static bool banHit(Ban b, u32 kDown, u32 key, touchPosition t) {
    if (!b.w) return false;
    return (kDown & key) || ((kDown & KEY_TOUCH) && t.px >= b.x && t.px < b.x + b.w && t.py >= BAN_Y && t.py < BAN_Y + BAN_H);
}

bool updateBannerInput(int spot, u32 kDown, touchPosition t, void (*sfx)(int)) {
    if (banHit(banUpdate(spot), kDown, KEY_X, t)) openPrompt();
    else if (banHit(banNotes(spot), kDown, KEY_Y, t)) { notesOpen(); notesDone(); }    // opened = seen
    else return false;
    if (sfx) sfx(SFX_TAB);
    return true;
}
static void drawBan(Ban b, const char* s) {
    if (!b.w) return;
    plank(b.x, BAN_Y, b.w, BAN_H, true);
    fontDraw(s, b.x + b.w / 2 - fontWidth(s, 0.46f) / 2, BAN_Y + 3, 0.46f, rgb(255, 245, 220));
}
void updateDrawBanner(int spot) {
    char s[48];
    Ban u = banUpdate(spot), n = banNotes(spot);
    if (state == US_NONE && badClock && !n.w && spot == UPT_MENU)
        text(BAN_Y + 3, 0.36f, C2D_Color32(220, 210, 190, 255), "Can't check for updates: is the console's date right?");
    snprintf(s, sizeof s, n.w ? "X: Get V%d.%d.%d" : "X: Update to V%d.%d.%d", rel.ver[0], rel.ver[1], rel.ver[2]);
    drawBan(u, s);
    drawBan(n, "Y: Patch notes");
    if (n.w) notesShown = true;
}

bool updateDrawTop(void) {
    if (!notesActive()) return false;
    notesDrawTop(APP_VERSION_STR);
    return true;
}
void updateDrawBottom(void) {
    if (notesActive()) { notesDrawBottom(); return; }
    const u32 gold = rgb(255, 215, 110), white = rgb(255, 255, 255), dim = rgb(205, 205, 222), green = rgb(140, 238, 140);
    char ver[24], s[64];
    int st = state;
    snprintf(ver, sizeof ver, "V%d.%d.%d", rel.ver[0], rel.ver[1], rel.ver[2]);
    rect(0, 0, 320, 240, rgb(16, 14, 24));
    rect(0, 0, 320, 30, rgb(60, 40, 24));
    rect(0, 30, 320, 2, rgb(200, 150, 60));
    text(6, 0.55f, gold, st == US_DONE ? "Update installed" : st == US_FAILED ? "Update stopped" : "Game update");

    if (st == US_READY) {
        text(48, 0.7f, white, ver);
        text(76, 0.46f, green, "A new version is out!");
        snprintf(s, sizeof s, "You have %s  -  Download: %.1f MB", APP_VERSION_STR, rel.size / 1048576.0f);
        text(104, 0.42f, dim, s);
        if (canInstall()) {
            text(130, 0.42f, dim, "The game downloads it, installs it and restarts.");
            text(148, 0.42f, dim, "Your saves stay where they are.");
        } else {
            text(130, 0.42f, dim, "This is the debug build: only the .cia can update.");
            text(148, 0.42f, dim, "(This screen is here so you can see how it looks.)");
        }
    } else if (st == US_DOWNLOADING || st == US_INSTALLING) {
        bool inst = st == US_INSTALLING;
        float k = rel.size ? (float)got / rel.size : 0;
        if (k > 1) k = 1;
        snprintf(s, sizeof s, inst ? "Installing %s..." : cancel ? "Cancelling..." : "Downloading %s...", ver);
        text(58, 0.55f, white, s);
        rect(38, 98, 244, 24, rgb(46, 29, 18));
        rect(40, 100, 240, 20, rgb(40, 34, 48));
        rect(40, 100, floorf(240 * k), 20, inst ? rgb(96, 190, 96) : rgb(217, 164, 65));
        rect(40, 100, floorf(240 * k), 3, inst ? rgb(160, 236, 150) : rgb(255, 226, 140));
        if (inst) snprintf(s, sizeof s, "%d%%", (int)(k * 100));
        else snprintf(s, sizeof s, "%d%%  -  %.1f of %.1f MB", (int)(k * 100), got / 1048576.0f, rel.size / 1048576.0f);
        text(128, 0.46f, gold, s);
        text(158, 0.42f, dim, inst ? "Almost done. Please don't turn off your console." : "You can cancel. Nothing changes until it's all here.");
    } else if (st == US_DONE) {
        snprintf(s, sizeof s, "You now have %s!", ver);
        text(76, 0.6f, green, s);
        text(114, 0.42f, dim, "Restart the game to play the new version.");
        text(132, 0.42f, dim, "Your saves are all still there.");
    } else if (st == US_FAILED) {
        text(62, 0.46f, rgb(255, 150, 130), why[0]);
        text(82, 0.46f, rgb(255, 150, 130), why[1]);
        snprintf(s, sizeof s, "You still have %s, and your saves are safe.", APP_VERSION_STR);
        text(120, 0.42f, dim, touchedGame ? "Your saves are safe. If the game won't open later," : s);
        if (touchedGame) text(138, 0.42f, dim, "install the .cia from the GitHub releases page.");
    }

    Btns b = buttons();
    for (int i = 0; i < 2; i++) {
        const char* l = i ? b.b : b.a;
        if (!l) continue;
        float x = btnX(b, i);
        plank(x, BTN_Y, BTN_W, BTN_H, i == 0);
        fontDraw(l, x + BTN_W / 2 - fontWidth(l, 0.5f) / 2, BTN_Y + 8, 0.5f, rgb(255, 245, 220));
    }
}
