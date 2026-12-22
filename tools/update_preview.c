// Renders the in-game update screens to PPM files on a PC (both 3DS screens stacked):
//   gcc -O2 -DSCENERY_PREVIEW -Itools -Isource -Itools/stubupd tools/update_preview.c source/title.c source/scenery.c source/font_data.c -lm -o update_preview
//   ./update_preview outdir [release-notes.txt ...]
// Uses title_preview.c's drawing and update.c's real screens; the 3DS calls are stubs that do nothing.
#define main title_preview_main
#include "title_preview.c"
#undef main
#include <stdlib.h>
#include <malloc.h>
#include <sys/stat.h>

// ---- just enough libctru for update.c ----
typedef uint16_t u16; typedef int32_t s32; typedef s32 Result; typedef u32 Handle; typedef void* Thread;
typedef struct { u16 px, py; } touchPosition;
typedef struct { u64 titleID, size; u16 version; } AM_TitleEntry;
typedef struct { u32 sectorSize, clusterSize, totalClusters, freeClusters; } FS_ArchiveResource;
enum { KEY_A = 1, KEY_B = 2, KEY_X = 1024, KEY_Y = 2048, KEY_DRIGHT = 16, KEY_DLEFT = 32, KEY_R = 256, KEY_L = 512, KEY_CPAD_LEFT = 1 << 29, KEY_CPAD_RIGHT = 1 << 28, KEY_TOUCH = 1 << 20, MEDIATYPE_SD = 1, FS_WRITE_FLUSH = 1, CUR_THREAD_HANDLE = 0 };
#define U64_MAX (~0ULL)
#define R_FAILED(r) ((r) < 0)
#define R_SUCCEEDED(r) ((r) >= 0)
static bool dbgBuild;
static bool envIsHomebrew(void) { return dbgBuild; }
#define S0(name) static Result name(void) { return 0; }
S0(sslcExit) S0(socExit) S0(acInit) S0(acExit) S0(ptmuInit) S0(ptmuExit) S0(amInit) S0(amExit) S0(aptSetChainloaderToSelf)
static Result sslcInit(u32 a) { (void)a; return 0; }
static Result socInit(u32* a, u32 b) { (void)a; (void)b; return 0; }
static Result ACU_GetWifiStatus(u32* a) { *a = 1; return 0; }
static void svcSleepThread(long long a) { (void)a; }
static Result PTMU_GetBatteryLevel(u8* a) { *a = 5; return 0; }
static Result PTMU_GetBatteryChargeState(u8* a) { *a = 0; return 0; }
static Result FSUSER_GetSdmcArchiveResource(FS_ArchiveResource* r) { memset(r, 0, sizeof *r); return 0; }
static Result AM_StartCiaInstall(int m, Handle* h) { (void)m; *h = 0; return 0; }
static Result AM_CancelCIAInstall(Handle h) { (void)h; return 0; }
static Result AM_FinishCiaInstall(Handle h) { (void)h; return 0; }
static Result AM_GetTitleInfo(int m, u32 n, u64* id, AM_TitleEntry* t) { (void)m; (void)n; (void)id; (void)t; return 0; }
static Result FSFILE_Write(Handle h, u32* w, u64 o, const void* b, u32 n, u32 f) { (void)h; (void)o; (void)b; (void)f; *w = n; return 0; }
static Result APT_GetProgramID(u64* id) { *id = 1; return 0; }
static Result APT_CheckNew3DS(bool* n) { *n = true; return 0; }
static Result svcGetThreadPriority(s32* p, Handle h) { (void)p; (void)h; return 0; }
static Thread threadCreate(void (*f)(void*), void* a, size_t s, int p, int c, bool d) { (void)f; (void)a; (void)s; (void)p; (void)c; (void)d; return (Thread)1; }
static Result threadJoin(Thread t, u64 n) { (void)t; (void)n; return 0; }
static void threadFree(Thread t) { (void)t; }
static void aptSetHomeAllowed(bool a) { (void)a; }
static void aptSetSleepAllowed(bool a) { (void)a; }
#define CURL_GLOBAL_DEFAULT 0
static void curl_global_init(int a) { (void)a; }
static void curl_global_cleanup(void) { }
#define APP_VERSION_STR "V1.8.1"
#include "../source/update.c"          // its #include <3ds.h>, <citro2d.h> and <curl/curl.h> find the empty files in tools/stubupd
#include "../source/updcore.h"
bool fontIsInk(u32 c);
float fontDrawInk(const char* s, float x, float y, float scale, u32 color);
float fontWidthInk(const char* s, float scale);
#define rgb pn_rgb                     // (both files have their own small helpers)
#define rect pn_rect
#define page pn_page
#include "../source/patchnotes.c"
#undef rgb
#undef rect
#undef page
bool fontIsInk(u32 c) { return (c & 255) * 30 + (c >> 8 & 255) * 59 + (c >> 16 & 255) * 11 < 11000; }
float fontWidthInk(const char* s, float scale) {
    float w = 0;
    for (int sz = fontPick(scale); *s; s++) w += FONT_GLYPHS_INK[sz][*s - FONT_FIRST_CHAR].adv;
    return w;
}
float fontDrawInk(const char* s, float x, float y, float scale, u32 color) {
    int sz = fontPick(scale), px = (int)floorf(x + 0.5f), py = (int)floorf(y + 0.5f), start = px;
    for (; *s; s++) {
        const FontGlyph* g = &FONT_GLYPHS_INK[sz][*s - FONT_FIRST_CHAR];
        for (int j = 0; j < g->h; j++) for (int i = 0; i < g->w; i++) {
            const unsigned char* p = &FONT_ATLAS[((g->y + j) * FONT_ATLAS_W + g->x + i) * 2];
            blend(px + g->xoff + i, py + g->yoff + j, p[0] * (color & 255) / 255, p[0] * (color >> 8 & 255) / 255, p[0] * (color >> 16 & 255) / 255, p[1]);
        }
        px += g->adv;
    }
    return px - start;
}
bool updParseVersion(const char* s, int v[3]) { (void)s; (void)v; return true; }
int updCompare(const int a[3], const int b[3]) { return memcmp(a, b, 12); }
int updCiaVersion(const uint8_t* c) { (void)c; return 0; }
UpdError updCheck(const int c[3], UpdRelease* r, char* m, UpdProgress p) { (void)c; (void)r; (void)m; (void)p; return UPE_NONE; }
UpdError updDownload(const UpdRelease* r, uint64_t t, uint8_t** o, UpdProgress p) { (void)r; (void)t; (void)p; *o = NULL; return UPE_OK; }

static void shot(const char* dir, const char* name) {
    memset(fb, 0, sizeof fb);
    offX = 0; offY = 0; clipW = 400;
    if (!updateDrawTop()) titleDrawTop();
    offX = 40; offY = 240; clipW = 320;
    if (updateActive()) updateDrawBottom();
    else { titleDrawBottom(); updateDrawBanner(titleSpot()); }
    save(dir, name);
}
int main(int argc, char** argv) {
    const char* dir = argc > 1 ? argv[1] : ".";
    TitleInfo in = { 0, { 0, 0, 0, 0 }, "Last played: Save 1 - Haven World", APP_VERSION_STR };
    fakeMs = 300 * 1000; sceneryUpdate();
    titleStart(&in);
    titleEnableMenu(true);
    for (int f = 0; f < 440; f++) titleUpdate(false, false, noSfx);
    rel = (UpdRelease){ .ver = { 1, 8, 2 }, .size = 2693824 };
    state = US_READY;
    shot(dir, "update_1_front");
    titleUpdate(false, true, noSfx);
    for (int f = 0; f < 60; f++) titleUpdate(false, false, noSfx);
    shot(dir, "update_2_menu");
    open_ = true;                                   shot(dir, "update_3_offer");
    state = US_DOWNLOADING; got = 1650000;          shot(dir, "update_4_download");
    state = US_INSTALLING; got = 2300000;           shot(dir, "update_5_install");
    state = US_DONE;                                shot(dir, "update_6_done");
    failLoad(UPE_CUTOFF);                           shot(dir, "update_7_cutoff");
    touchedGame = true; fail("The console couldn't install the update.", "Try again."); shot(dir, "update_8_install_failed");
    failLoad(UPE_SECURE); touchedGame = false;      shot(dir, "update_9_clock");
    dbgBuild = true; state = US_READY;              shot(dir, "update_10_debug");
    open_ = false; state = US_NONE; badClock = true; shot(dir, "update_11_menu_clock");
    badClock = false;
    for (int a = 2; a < argc; a++) {                // patch notes, every page
        static char text[20000];
        FILE* f = fopen(argv[a], "rb");
        text[f ? fread(text, 1, sizeof text - 1, f) : 0] = 0;
        if (f) fclose(f);
        notesReady = notesParse(text);
        printf("%s: %d pages\n", argv[a], notesPages());
        if (a == 2) {
            shot(dir, "notes_button");
            state = US_READY; shot(dir, "notes_button_both"); state = US_NONE;
        }
        notesOpen();
        for (int p = 0; p < notesPages(); p++) {
            char n[64];
            snprintf(n, sizeof n, "notes_%d_page_%d", a - 1, p + 1);
            shot(dir, n);
            notesInput(KEY_A, (touchPosition){ 0, 0 }, NULL);
        }
        notesInput(KEY_B, (touchPosition){ 0, 0 }, NULL);
    }
    return 0;
}
