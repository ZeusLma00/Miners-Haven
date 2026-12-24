// Lag log: see laglog.h
#include "laglog.h"
#if DEBUG_CHEATS
#include <3ds.h>
#include <citro3d.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#define DIR_NAME   "sdmc:/3ds/MinersHaven3D/lag-logs"
#define FRAMES     1200                    // kept: 20 seconds at 60 fps
#define SECONDS    300                     // one line per second for the last 5 minutes
#define SLOW_US    18500                   // a frame longer than this missed the screen (16.7 ms)
#define AUTO_FPS   50                      // lagAuto: slower than this...
#define AUTO_SECS  3                       // ...for this many seconds in a row saves a log...
#define AUTO_AFTER 4                       // ...this many seconds later (more of the lag gets in)
#define AUTO_GAP   120                     // seconds between two logs by itself
#define AUTO_MAX   5                       // logs by itself each time the game runs
#define MAX_LOGS   99

static const char* const PART[LAG_PARTS] = {
    [LAG_OTHER] = "Everything else", [LAG_GAME] = "Game rules", [LAG_MUSIC] = "Music", [LAG_WORLD] = "Camera and set-up",
    [LAG_TOWNBAKE] = "Town: rebuilding it", [LAG_PORTALS] = "Town: portals", [LAG_BLDG] = "Town: building smoke etc.",
    [LAG_PLACES] = "Town: boards, Shop front, Pet Corner, wagon", [LAG_DECO] = "Town: moving decorations",
    [LAG_GATE] = "Town: moving parts of the cave entrance", [LAG_EVENT] = "Town: weather event props", [LAG_TROPHY] = "Town: Trophy Walk",
    [LAG_CAVE] = "Cave walls, ores and room", [LAG_MOTES] = "Particles", [LAG_YOU] = "Players, tools and debris", [LAG_PETS] = "Pets", [LAG_CART] = "Mine Cart",
    [LAG_UPLOAD] = "Sending shapes and textures to the GPU", [LAG_SKY] = "Sky", [LAG_DRAW] = "Drawing the 3D world",
    [LAG_HUD] = "Top screen menus and text", [LAG_BOTTOM] = "Bottom screen", [LAG_FINISH] = "Finishing the frame",
    [LAG_WAIT] = "(waiting for the screen or GPU)",
};
static const char* const COL[LAG_PARTS] = {   // the same parts as short column names
    "other", "game", "music", "setup", "rebuild", "portals", "smoke", "places", "deco", "gate", "event", "trophy",
    "cave", "motes", "you", "pets", "cart", "upload", "sky", "draw", "hud", "bottom", "finish", "wait",
};
static const struct { int bit; const char* s; } MARK[] = {
    { LAG_M_WORLD, "new-world-painted" }, { LAG_M_TOWN, "town-rebuilt" }, { LAG_M_MODELS, "decorations-rebuilt" }, { LAG_M_BOARD, "board-repainted" },
    { LAG_M_SAVE, "saving-game" }, { LAG_M_FLOOR, "new-floor" }, { LAG_M_SHOP, "shop-room-built" }, { LAG_M_ORES, "ore-textures" },
};
#define NUM_MARKS ((int)(sizeof MARK / sizeof MARK[0]))
#define US(t) ((unsigned)(t) * 10u)         // part times are kept in 10 us steps

typedef struct {
    unsigned n, us, realUs;                // frame number, its length by the console's clock, and by the PC's on an emulator
    unsigned short part[LAG_PARTS], gpu;   // 10 us steps
    unsigned short quads[LAG_QS], draws, marks, cmd;   // cmd: how full the GPU's command list was, 0.1%
    LagInfo in;
} Frame;
typedef struct { unsigned sec; unsigned short frames, slow; unsigned us, realUs, worst, work, gpu, freeKb; short floor, x, z; unsigned char cave, menu; } Second;

bool lagAuto;
static Frame   ring[FRAMES], cur;
static Second  secs[SECONDS], sec;
static unsigned nFrames, nSecs, playSec;    // ever kept
static bool    ready, running;              // running: between lagFrameStart and lagFrameEnd
static int     part, emu;                   // emu: 0 a real console, 1 Citra, 2 Azahar (or built on them)
static u64     tPart, tFrame, tReal;
static bool    news3ds;

// Copied when a log starts, so the game can go on while a thread writes it
static Frame*  shot;
static Second* shotSecs;
static unsigned shotN, shotSecN;
static bool    shotAuto;
static Thread  thr;
static volatile bool busy, doneNew;
static volatile bool failed;
static char    lastName[24];
static int     slowSecs, autoIn, autoGap, autoLeft = AUTO_MAX;

static unsigned ticksUs(u64 t) { return (unsigned)(t * 1000 / (u64)CPU_TICKS_PER_MSEC); }
static u64 realNs(void) {                   // the PC's own clock: an emulator that can't keep up slows the 3DS clock down with the game
    s64 v = 0;
    return emu && R_SUCCEEDED(svcGetSystemInfo(&v, 0x20000, 1)) ? (u64)v : 0;
}
static unsigned short clip(unsigned v) { return v > 65535 ? 65535 : (unsigned short)v; }

void lagInit(void) {
    s64 v = 0;
    if (R_SUCCEEDED(svcGetSystemInfo(&v, 0x20000, 0)) && v > 0 && v < 16) emu = (int)v;
    if (emu && !realNs()) emu = 0;
    APT_CheckNew3DS(&news3ds);
    ready = true;
}

// ---- recording ----
static void countPart(void) {               // the time since the last call goes to the running part
    u64 now = svcGetSystemTick();
    cur.part[part] = clip(cur.part[part] + (ticksUs(now - tPart) + 5) / 10);
    tPart = now;
}
int lagPart(int p) {
    int was = part;
    if (running && p != was) { countPart(); part = p; }
    return was;
}
void lagMark(int what) { cur.marks |= what; }
void lagQuads(int kind, int quads) {
    if (!running) return;
    cur.quads[kind] = clip(cur.quads[kind] + (unsigned)quads);
    cur.draws++;
}
void lagFrameStart(void) {
    if (!ready) return;
    int marks = cur.marks;                  // from between two frames (a save that was loaded)
    memset(&cur, 0, sizeof cur);
    cur.marks = marks;
    part = LAG_OTHER;
    tPart = svcGetSystemTick();
    if (ticksUs(tPart - tFrame) > 100000) running = false;      // back from the title screen or the HOME Menu: that wasn't a frame
    if (!running) { tFrame = tPart; tReal = realNs(); }
    running = true;
}
void lagGpu(float ms) {
    if (running && nFrames && ms > 0) ring[(nFrames - 1) % FRAMES].gpu = clip((unsigned)(ms * 100.0f + 0.5f));
}
static unsigned workOf(const Frame* f) { unsigned w = 0; for (int i = 0; i < LAG_PARTS; i++) if (i != LAG_WAIT) w += US(f->part[i]); return w; }

static bool startLog(bool byItself);
static void secondDone(void) {
    sec.sec = playSec++;
    sec.freeKb = linearSpaceFree() / 1024;
    secs[nSecs++ % SECONDS] = sec;
    unsigned us = sec.realUs;
    bool slow = (u64)sec.frames * 1000000u < (u64)AUTO_FPS * us;
    memset(&sec, 0, sizeof sec);
    if (autoGap > 0) autoGap--;
    slowSecs = slow ? slowSecs + 1 : 0;
    if (autoIn > 0) {
        if (--autoIn == 0 && lagAuto && startLog(true)) { autoLeft--; autoGap = AUTO_GAP; }
    } else if (lagAuto && slowSecs >= AUTO_SECS && autoGap == 0 && autoLeft > 0 && playSec > 10) autoIn = AUTO_AFTER;
}
void lagFrameEnd(const LagInfo* in) {
    if (!running) return;
    if (!in) { running = false; slowSecs = 0; return; }      // paused: the next frame starts a new count
    countPart();
    u64 now = tPart, real = realNs();
    cur.us = ticksUs(now - tFrame);
    cur.realUs = real > tReal && tReal ? (unsigned)((real - tReal) / 1000) : cur.us;   // (a real console, or the PC's clock couldn't be read)
    tFrame = now; tReal = real;
    cur.n = nFrames;
    cur.cmd = clip((unsigned)(C3D_GetCmdBufUsage() * 1000.0f));
    cur.in = *in;
    ring[nFrames % FRAMES] = cur;
    nFrames++;
    cur.marks = 0;

    unsigned prevGpu = nFrames > 1 ? US(ring[(nFrames - 2) % FRAMES].gpu) : 0;
    sec.frames++;
    sec.us += cur.us; sec.realUs += cur.realUs; sec.work += workOf(&cur); sec.gpu += prevGpu;
    if (cur.realUs > sec.worst) sec.worst = cur.realUs;
    if (cur.realUs > SLOW_US) sec.slow++;
    sec.floor = in->floor; sec.x = (short)in->x; sec.z = (short)in->z; sec.cave = in->inCave; sec.menu = in->menu;
    if (sec.realUs >= 1000000) secondDone();
}

// ---- writing (on its own thread) ----
static int ms10(unsigned us) { return (int)((us + 50) / 100); }       // tenths of a ms
#define MS(us) ms10(us) / 10, ms10(us) % 10                          // for "%d.%d"
static void marksText(int m, char* out) {
    out[0] = 0;
    for (int i = 0; i < NUM_MARKS; i++) if (m & MARK[i].bit) { if (out[0]) strcat(out, "+"); strcat(out, MARK[i].s); }
}
typedef struct { unsigned n; u64 us, real, work, gpu, part[LAG_PARTS], q[LAG_QS], draws; } Sum;
static void addTo(Sum* s, const Frame* f) {
    s->n++; s->us += f->us; s->real += f->realUs; s->work += workOf(f); s->gpu += US(f->gpu); s->draws += f->draws;
    for (int i = 0; i < LAG_PARTS; i++) s->part[i] += US(f->part[i]);
    for (int i = 0; i < LAG_QS; i++) s->q[i] += f->quads[i];
}
static unsigned avg(u64 v, unsigned n) { return n ? (unsigned)(v / n) : 0; }

static void writeLog(FILE* o) {
    unsigned have = shotN < FRAMES ? shotN : FRAMES, haveS = shotSecN < SECONDS ? shotSecN : SECONDS;
#define F(i) (&shot[(shotN - have + (i)) % FRAMES])
    static Sum all, slow, good;
    memset(&all, 0, sizeof all); memset(&slow, 0, sizeof slow); memset(&good, 0, sizeof good);
    unsigned worst[LAG_PARTS] = { 0 };
    for (unsigned i = 0; i < have; i++) {
        const Frame* f = F(i);
        addTo(&all, f);
        addTo(f->realUs > SLOW_US ? &slow : &good, f);
        for (int p = 0; p < LAG_PARTS; p++) if (US(f->part[p]) > worst[p]) worst[p] = US(f->part[p]);
    }
    const LagInfo* in = &F(have - 1)->in;
    fprintf(o, "Miner's Haven 3D lag log, %s, %s\n", APP_VERSION_STR, shotAuto ? "saved by itself because the game was slow" : "saved from Settings");
    fprintf(o, "Running on: %s%s\n", emu == 0 ? "a real console, " : emu == 2 ? "the Azahar emulator, set to " : "a Citra emulator, set to ", news3ds ? "New 3DS" : "Old 3DS");
    fprintf(o, "Where: %s, %s, floor %d, x %.1f z %.1f looking %.2f, %s, event: %s\n", in->world, in->room ? "in a room" : in->inCave ? "in the cave" : "in town",
            in->floor, in->x, in->z, in->yaw, in->night ? "night" : "day", in->event ? in->event : "none");
    fprintf(o, "Settings: graphics detail %s, 3D slider %s, camera %s, brightness %d%%, saturation %d%%, co-op %s\n\n", in->detail == 2 ? "High" : in->detail == 1 ? "Medium" : "Low",
            in->stereo ? "up" : "down", in->thirdPerson ? "3rd person" : "1st person", in->bright, in->color, in->coop ? "on" : "off");

    // ---- what it means ----
    unsigned real = avg(all.real, all.n);
    fprintf(o, "SUMMARY of the last %u frames (%u seconds)\n", have, (unsigned)(all.real / 1000000));
    fprintf(o, "  %u fps on average, %u of the frames were slow (over %d.%d ms; 60 fps needs 16.7)\n", real ? 1000000u / real : 0, slow.n, MS(SLOW_US));
    if (emu) fprintf(o, "  The emulator ran at %u%% speed (100%% = keeping up)\n", all.real ? (unsigned)(all.us * 100 / all.real) : 0);
    if (!slow.n) fprintf(o, "  Verdict: no lag in these frames.\n");
    else {
        unsigned w = avg(slow.work, slow.n), g = avg(slow.gpu, slow.n), len = avg(slow.us, slow.n), rl = avg(slow.real, slow.n);
        fprintf(o, "  In the slow frames: %d.%d ms long, processor work %d.%d ms, GPU %d.%d ms\n", MS(rl), MS(w), MS(g));
        if (emu && rl > len + len / 7) fprintf(o, "  Verdict: the PC couldn't keep up with the emulator (a real 3DS may be fine).\n");
        else if (w > 16000 && w >= g) fprintf(o, "  Verdict: the processor (CPU) has too much to do. See the biggest parts below.\n");
        else if (g > 15500) fprintf(o, "  Verdict: the graphics chip (GPU) has too much to draw. See the shapes below.\n");
        else fprintf(o, "  Verdict: neither CPU nor GPU is full: something else holds the frame up. See the slowest frames below.\n");
        if (slow.n * 20 < have) fprintf(o, "  Only a few frames were slow: these are short hitches, not steady lag.\n");
    }
    if (emu) fprintf(o, "  Note: on an emulator the GPU times aren't real, and the CPU times are a guess.\n");

    fprintf(o, "\nWHERE THE TIME GOES (ms a frame)\n  smooth   slow  worst  part\n");
    bool shown[LAG_PARTS] = { false };
    for (int k = 0; k < LAG_PARTS; k++) {                      // the biggest first
        const Sum* by = slow.n ? &slow : &all;
        int b = -1;
        for (int p = 0; p < LAG_PARTS; p++) if (!shown[p] && (b < 0 || by->part[p] > by->part[b])) b = p;
        shown[b] = true;
        if (all.part[b] == 0) continue;
        fprintf(o, "  %4d.%d %4d.%d %4d.%d  %s\n", MS(avg(good.part[b], good.n)), MS(avg(slow.part[b], slow.n)), MS(worst[b]), PART[b]);
    }
    static const char* const QN[LAG_QS] = { "built every frame", "baked town", "baked decorations", "baked room" };
    fprintf(o, "\nSHAPES SENT TO THE GPU (quads a frame, both eyes counted)\n  smooth   slow  what\n");
    for (int q = 0; q < LAG_QS; q++) fprintf(o, "  %6u %6u  %s\n", avg(good.q[q], good.n), avg(slow.q[q], slow.n), QN[q]);
    fprintf(o, "  %6u %6u  draw calls\n", avg(good.draws, good.n), avg(slow.draws, slow.n));

    // ---- the slowest ----
    fprintf(o, "\nTHE 15 SLOWEST FRAMES (ms)\n  frame   length    cpu    gpu  biggest parts, and what happened\n");
    static bool used[FRAMES];
    memset(used, 0, sizeof used);
    for (int k = 0; k < 15 && k < (int)have; k++) {
        int b = -1;
        for (unsigned i = 0; i < have; i++) if (!used[i] && (b < 0 || F(i)->realUs > F(b)->realUs)) b = (int)i;
        used[b] = true;
        const Frame* f = F(b);
        fprintf(o, "  %-7u %4d.%d %4d.%d %4d.%d ", f->n, MS(f->realUs), MS(workOf(f)), MS(US(f->gpu)));
        int a = -1;
        for (int t = 0; t < 3; t++) {                          // its three biggest parts
            int m = -1;
            for (int p = 0; p < LAG_WAIT; p++)
                if ((m < 0 || f->part[p] > f->part[m]) && (a < 0 || f->part[p] < f->part[a] || (f->part[p] == f->part[a] && p > a))) m = p;
            if (m < 0) break;
            fprintf(o, " %s %d.%d", COL[m], MS(US(f->part[m])));
            a = m;
        }
        char mk[200];
        marksText(f->marks, mk);
        fprintf(o, "%s%s\n", mk[0] ? "  <- " : "", mk);
    }

    // ---- everything ----
    fprintf(o, "\nEVERY SECOND, up to 5 minutes back (ms; times in the pause menu aren't counted)\nsecond,fps,slow_frames,worst,cpu,gpu,speed%%,free_gpu_memory_kb,cave,floor,x,z,menu\n");
    for (unsigned i = 0; i < haveS; i++) {
        const Second* s = &shotSecs[(shotSecN - haveS + i) % SECONDS];
        if (!s->frames) continue;
        fprintf(o, "%u,%u,%u,%d.%d,%d.%d,%d.%d,%u,%u,%d,%d,%d,%d,%d\n", s->sec, s->realUs ? (unsigned)(s->frames * 1000000ull / s->realUs) : 0, s->slow, MS(s->worst),
                MS(s->work / s->frames), MS(s->gpu / s->frames), s->realUs ? (unsigned)(s->us * 100ull / s->realUs) : 0, s->freeKb, s->cave, s->floor, s->x, s->z, s->menu);
    }
    fprintf(o, "\nEVERY FRAME (ms)\nframe,length,console_length,cpu,gpu");
    for (int p = 0; p < LAG_PARTS; p++) fprintf(o, ",%s", COL[p]);
    fprintf(o, ",quads_live,quads_town,quads_deco,quads_room,draw_calls,command_list%%,world,event,floor,x,z,yaw,night,stereo,menu,tab,happened\n");
    for (unsigned i = 0; i < have; i++) {
        const Frame* f = F(i);
        fprintf(o, "%u,%d.%d,%d.%d,%d.%d,%d.%d", f->n, MS(f->realUs), MS(f->us), MS(workOf(f)), MS(US(f->gpu)));
        for (int p = 0; p < LAG_PARTS; p++) { unsigned h = (US(f->part[p]) + 5) / 10; fprintf(o, ",%u.%02u", h / 100, h % 100); }
        for (int q = 0; q < LAG_QS; q++) fprintf(o, ",%u", f->quads[q]);
        char mk[200];
        marksText(f->marks, mk);
        fprintf(o, ",%u,%u.%u,%s,%s,%d,%.1f,%.1f,%.2f,%d,%d,%d,%d,%s\n", f->draws, f->cmd / 10u, f->cmd % 10u, f->in.world, f->in.event ? f->in.event : "", f->in.floor,
                f->in.x, f->in.z, f->in.yaw, f->in.night, f->in.stereo, f->in.menu, f->in.tab, mk);
    }
#undef F
}
static void logThread(void* arg) {
    (void)arg;
    char path[96], name[24];
    mkdir("sdmc:/3ds", 0777); mkdir("sdmc:/3ds/MinersHaven3D", 0777); mkdir(DIR_NAME, 0777);
    int i = 1;
    for (; i <= MAX_LOGS; i++) {                               // never over an old log
        struct stat st;
        snprintf(name, sizeof name, "lag-%02d.txt", i);
        snprintf(path, sizeof path, DIR_NAME "/%s", name);
        if (stat(path, &st) != 0) break;
    }
    FILE* o = i <= MAX_LOGS ? fopen(path, "wb") : NULL;
    bool ok = o != NULL;
    if (o) {
        setvbuf(o, NULL, _IOFBF, 16 * 1024);
        writeLog(o);
        if (ferror(o)) ok = false;
        if (fclose(o) != 0) ok = false;
        if (!ok) remove(path);
    }
    strcpy(lastName, ok ? name : "");
    failed = !ok;
    free(shot); free(shotSecs);
    shot = NULL; shotSecs = NULL;
    doneNew = true;
    busy = false;
}
static void joinOld(void) {
    if (!thr) return;
    threadJoin(thr, U64_MAX);
    threadFree(thr);
    thr = NULL;
}
static bool startLog(bool byItself) {
    if (busy || !nFrames) return false;
    joinOld();
    shot = (Frame*)malloc(sizeof ring);
    shotSecs = (Second*)malloc(sizeof secs);
    if (shot && shotSecs) {
        memcpy(shot, ring, sizeof ring);
        memcpy(shotSecs, secs, sizeof secs);
        shotN = nFrames; shotSecN = nSecs; shotAuto = byItself;
        busy = true;
        s32 prio = 0x30;
        svcGetThreadPriority(&prio, CUR_THREAD_HANDLE);
        thr = threadCreate(logThread, NULL, 32 * 1024, prio < 0x3F ? prio + 1 : prio, -2, false);   // below the game, like the save worker
        if (thr) return true;
        busy = false;
    }
    free(shot); free(shotSecs);
    shot = NULL; shotSecs = NULL;
    failed = true;
    return false;
}
bool lagSave(void) { return startLog(false); }
void lagExit(void) { joinOld(); }
const char* lagStatus(void) { return busy ? "Saving..." : failed ? "Didn't save" : lastName[0] ? lastName : nFrames ? "Save now" : "Nothing yet"; }
bool lagNews(char* out, int n) {
    if (!doneNew) return false;
    doneNew = false;
    if (failed) snprintf(out, n, "The lag log didn't save (SD card full?)");
    else snprintf(out, n, "Lag log saved: %s", lastName);
    return true;
}
#endif
