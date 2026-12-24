// Miner's Haven 3D - your own buttons (see controls.h).
#include "controls.h"
#include "ui.h"

#ifndef DEBUG_CHEATS
#define DEBUG_CHEATS 0
#endif

// The buttons an action can sit on. START (pause) and the touch screen stay what they are,
// so you can always get back to Settings.
static const struct { u32 key; int icon; } BTN[] = {
    { KEY_A, UI_KEY_A }, { KEY_B, UI_KEY_B }, { KEY_Y, UI_KEY_Y }, { KEY_X, UI_KEY_X }, { KEY_L, UI_KEY_L }, { KEY_R, UI_KEY_R }, { KEY_SELECT, UI_KEY_SELECT },
    { KEY_DUP, UI_KEY_UP }, { KEY_DDOWN, UI_KEY_DOWN }, { KEY_DLEFT, UI_KEY_LEFT }, { KEY_DRIGHT, UI_KEY_RIGHT }, { KEY_ZR, UI_KEY_ZR }, { KEY_ZL, UI_KEY_ZL },
};
#define NUM_BTN ((int)(sizeof BTN / sizeof *BTN))
_Static_assert(NUM_BTN == NUM_CTL + 1, "BTN: each action's usual button in CTL_ order, then ZL (free)");

static const char* const NAME[NUM_CTL] = {
    "Mine / Use", "Jump", "More options", "Ride the cart", "Sprint", "Backpack", "Cart on / off", "Look up", "Look down", "Look left", "Look right", "Mine only",
};
static const char* const HELP[NUM_CTL] = {
    "Digs the block you aim at. In town it talks, shops, sells and opens doors.",
    "Hop up onto a block. At the Shop door it also leaves.",
    "Choose what to sell, the Fish Log, and arranging the Trophy Walk.",
    "Hop on the Mine Cart when you're next to its rails.",
    "Hold it to run. In co-op, hold it and look to ping a block or say something.",
    "Look inside your backpack on the top screen.",
    "Turns the Mine Cart's auto-sell on or off.",
    "Turns the camera up. The C-Stick does too.",
    "Turns the camera down. The C-Stick does too.",
    "Turns the camera left. The C-Stick does too.",
    "Turns the camera right. The C-Stick does too.",
    "Only ever digs, even next to something you can use.",
};

static u8 on[NUM_CTL];                      // the BTN each action is on

static bool isNew3ds(void) {
    static int is = -1;
    if (is < 0) { bool n = false; APT_CheckNew3DS(&n); is = n; }
    return is;
}
void controlsDefaults(void) { for (int i = 0; i < NUM_CTL; i++) on[i] = (u8)i; }
int  controlsCount(void) { return isNew3ds() ? NUM_CTL : NUM_CTL - 1; }
const char* controlsName(int c) { return NAME[c]; }
const char* controlsHelp(int c) { return HELP[c]; }
int  controlsIcon(int c) { return BTN[on[c]].icon; }
u32 controlsCanBind(void) {
    u32 k = 0;
    for (int b = 0; b < NUM_BTN; b++) k |= BTN[b].key;
    if (DEBUG_CHEATS) k &= ~(u32)KEY_ZL;    // debug builds: ZL is the cheat menu
    return k;
}
int controlsBind(int ctl, u32 key) {
    key &= controlsCanBind();
    for (int b = 0; b < NUM_BTN; b++) {
        if (!(key & BTN[b].key)) continue;
        int other = -1;
        for (int i = 0; i < NUM_CTL; i++) if (i != ctl && on[i] == b) other = i;
        if (other >= 0) on[other] = on[ctl];
        on[ctl] = (u8)b;
        return other;
    }
    return -2;
}
u32 controlsMap(u32 keys) {
    u32 all = 0, out = 0;
    for (int b = 0; b < NUM_BTN; b++) all |= BTN[b].key;
    for (int i = 0; i < NUM_CTL; i++) if (keys & BTN[on[i]].key) out |= BTN[i].key;
    return out | (keys & ~all);             // the Circle Pad, C-Stick, START and touch bits pass through
}
int controlsHintIcons(int icon, int out[4]) {
    static const u8 PAD[4] = { CTL_UP, CTL_DOWN, CTL_LEFT, CTL_RIGHT };
    int from = 0, to = 0;
    if (icon == UI_KEY_DPAD) to = 4;
    else if (icon == UI_KEY_UD) to = 2;
    else if (icon == UI_KEY_LR) { from = 2; to = 4; }
    bool moved = false;
    for (int i = from; i < to; i++) moved |= on[PAD[i]] != PAD[i];
    if (moved) {
        for (int i = from; i < to; i++) out[i - from] = BTN[on[PAD[i]]].icon;
        return to - from;
    }
    out[0] = icon;
    for (int i = 0; i < NUM_CTL; i++) if (BTN[i].icon == icon) out[0] = BTN[on[i]].icon;
    return 1;
}

int  controlsGet(int ctl) { return on[ctl]; }
void controlsSet(int ctl, int b) { if (ctl >= 0 && ctl < NUM_CTL) on[ctl] = (u8)(b < 0 || b >= NUM_BTN ? 255 : b); }
void controlsCheck(void) {
    u32 used = 0, can = controlsCanBind();
    if (DEBUG_CHEATS) for (int i = 0; i < NUM_CTL; i++) {    // picked ZL in the release: just that one moves to the free button
        if (on[i] >= NUM_BTN || BTN[on[i]].key != KEY_ZL) continue;
        for (int b = 0; b < NUM_BTN; b++) {
            bool taken = false;
            for (int k = 0; k < NUM_CTL; k++) if (on[k] == b) taken = true;
            if (!taken) { on[i] = (u8)b; break; }
        }
    }
    for (int i = 0; i < NUM_CTL; i++) {
        bool ok = on[i] < NUM_BTN && (BTN[on[i]].key & can) && !(used & BTN[on[i]].key);
        if (ok && !isNew3ds() && i != CTL_MINE && (BTN[on[i]].key & (KEY_ZL | KEY_ZR))) ok = false;   // (an SD card from a New 3DS)
        if (!ok) { controlsDefaults(); return; }
        used |= BTN[on[i]].key;
    }
}
