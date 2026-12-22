// Battery meter (see battery.h). The exact percentage comes from the console's
// battery chip (mcu::HWC, which the .cia asks for in MinersHaven3D.rsf). The
// system's own 0-5 level (ptm:u) checks it and stands in when the chip can't be
// read (some emulators): then only the bars show, never a made-up number.
#include "battery.h"
#include <3ds.h>
#include <citro2d.h>
#include <stdio.h>
#include "font.h"

static bool mcuOk, ptmOk;
static int  pct = -1;           // 0..100, -1 = not known
static int  bars = -1;          // 0..5, -1 = not known
static bool charging;
static u64  readAt;             // when the battery was last read (0 = never)

void batteryInit(void) {
    ptmOk = R_SUCCEEDED(ptmuInit());
    mcuOk = R_SUCCEEDED(mcuHwcInit());
}
void batteryExit(void) {
    if (mcuOk) mcuHwcExit();
    if (ptmOk) ptmuExit();
    mcuOk = ptmOk = false;
}

static void readBattery(void) {
    static const u8 LO[6] = { 0, 1, 6, 11, 31, 61 }, HI[6] = { 0, 5, 10, 30, 60, 100 };   // the percentages each system level stands for
    u8 v = 0;
    pct = bars = -1;
    charging = false;
    if (ptmOk) {
        if (R_SUCCEEDED(PTMU_GetBatteryLevel(&v)) && v <= 5) bars = v;
        if (R_SUCCEEDED(PTMU_GetBatteryChargeState(&v))) charging = v == 1;
    }
    if (mcuOk && R_SUCCEEDED(MCUHWC_GetBatteryLevel(&v)) && v <= 100
        && (bars < 0 || (v + 6 >= LO[bars] && v <= HI[bars] + 6))) pct = v;    // a few % of slack: the two aren't read at the same moment
}

static void rect(float x, float y, float w, float h, u32 c) { C2D_DrawRectSolid(x, y, 0, w, h, c); }

void batteryDraw(float right, float y) {
    u64 now = osGetTime();
    if (readAt == 0 || now - readAt >= 2000) { readBattery(); readAt = now; }
    if (pct < 0 && bars < 0) return;

    char num[12] = "";
    if (pct >= 0) snprintf(num, sizeof num, "%d%%", pct);
    float frac = pct >= 0 ? pct / 100.0f : bars / 5.0f;
    float tw = num[0] ? fontWidth(num, 0.42f) + 5 : 0;
    float x = right - 30;                                   // the battery: 24 x 11 and its tip

    rect(right - 34 - tw, y, 34 + tw, 17, C2D_Color32(16, 12, 24, 225));
    if (num[0]) fontDraw(num, x - tw, y + 1, 0.42f, C2D_Color32(255, 255, 255, 255));
    rect(x, y + 3, 24, 11, C2D_Color32(235, 232, 220, 255));
    rect(x + 24, y + 6, 2, 5, C2D_Color32(235, 232, 220, 255));
    rect(x + 1, y + 4, 22, 9, C2D_Color32(30, 26, 38, 255));
    u32 c = charging || frac > 0.30f ? C2D_Color32(104, 214, 110, 255)
          : frac > 0.10f             ? C2D_Color32(255, 196, 70, 255) : C2D_Color32(240, 80, 70, 255);
    int w = (int)(20 * frac + 0.5f);
    if (w < 1 && frac > 0) w = 1;
    rect(x + 2, y + 5, w, 7, c);
    rect(x + 2, y + 5, w, 2, C2D_Color32(255, 255, 255, 70));
    if (charging) {                                         // a lightning bolt over it
        static const signed char BOLT[9][2] = { { 12, 3 }, { 11, 3 }, { 10, 3 }, { 9, 6 }, { 9, 6 }, { 12, 3 }, { 11, 3 }, { 10, 3 }, { 10, 1 } };   // x, width per row
        for (int i = 0; i < 9; i++) rect(x + BOLT[i][0] - 1, y + 4 + i, BOLT[i][1] + 2, 1, C2D_Color32(30, 26, 38, 255));
        for (int i = 0; i < 9; i++) rect(x + BOLT[i][0], y + 4 + i, BOLT[i][1], 1, C2D_Color32(255, 232, 120, 255));
    }
}
