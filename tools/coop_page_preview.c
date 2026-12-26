// PC preview of the in-game "Co-op" page (coop.c coopDrawPage) next to the tab rail,
// with made-up teammates. Draws with the real baked font (font_data.c).
//   gcc -O2 -DSCENERY_PREVIEW -Itools -Isource -c source/blockart.c source/blockart_data.c source/scenery.c   (ore + pet art)
//   gcc -O2 -Itools/stub3ds -Itools -Isource tools/coop_page_preview.c source/font_data.c blockart.o blockart_data.o scenery.o -lm -o coop_page_preview
//   ./coop_page_preview outdir        (writes .ppm files, 320 x 240)
#include "../source/coop.c"
#include "font_data.h"
#include "ore_rgb.h"
void blockArtInit(void);
void blockArtBake(int cave, const unsigned char rgb[][3], int tintPct, int tr, int tg, int tb);
void drawOreBlock(int ore, float x, float y, int shadePct, int crackStage);
void drawPetSprite(int pet, float cx, float cy, int anim, bool faceLeft, bool lit);

// ---- framebuffer + citro2d / font stand-ins ----
#define FW 320
#define FH 240
static u8 fb[FW * FH * 3];
static u32 keysDown;
u32  hidKeysDown(void) { return keysDown; }
u32  hidKeysHeld(void) { return 0; }
void hidTouchRead(touchPosition* t) { t->px = t->py = 0; }
u64  osGetTime(void) { return 300000; }
static void blend(int x, int y, int r, int g, int b, int a) {
    if (x < 0 || y < 0 || x >= FW || y >= FH) return;
    u8* p = &fb[(y * FW + x) * 3];
    p[0] = (p[0] * (255 - a) + r * a) / 255; p[1] = (p[1] * (255 - a) + g * a) / 255; p[2] = (p[2] * (255 - a) + b * a) / 255;
}
bool C2D_DrawRectSolid(float x, float y, float z, float w, float h, u32 c) {
    (void)z;
    int x0 = (int)floorf(x), y0 = (int)floorf(y), x1 = (int)floorf(x + w), y1 = (int)floorf(y + h);
    for (int yy = y0; yy < y1; yy++) for (int xx = x0; xx < x1; xx++) blend(xx, yy, c & 255, (c >> 8) & 255, (c >> 16) & 255, c >> 24);
    return true;
}
static int fontPick(float scale) {
    float want = scale * 27.0f; int best = 0;
    for (int s = 1; s < FONT_NUM_SIZES; s++) if (fabsf(FONT_PX[s] - want) < fabsf(FONT_PX[best] - want)) best = s;
    return best;
}
float fontWidth(const char* s, float scale) {
    int sz = fontPick(scale); float w = 0;
    for (; *s; s++) { int c = (unsigned char)*s - FONT_FIRST_CHAR; if (c < 0 || c >= FONT_NUM_GLYPHS) c = '?' - FONT_FIRST_CHAR; w += FONT_GLYPHS[sz][c].adv; }
    return w;
}
float fontWidthC(const char* s, float scale, u32 color) { (void)color; return fontWidth(s, scale); }
float fontDraw(const char* s, float x, float y, float scale, u32 color) {
    int sz = fontPick(scale); int px = (int)floorf(x + 0.5f), py = (int)floorf(y + 0.5f), start = px;
    int cr = color & 255, cg = (color >> 8) & 255, cb = (color >> 16) & 255;
    for (; *s; s++) {
        int c = (unsigned char)*s - FONT_FIRST_CHAR; if (c < 0 || c >= FONT_NUM_GLYPHS) c = '?' - FONT_FIRST_CHAR;
        const FontGlyph* g = &FONT_GLYPHS[sz][c];
        for (int j = 0; j < g->h; j++) for (int i = 0; i < g->w; i++) {
            const unsigned char* p = &FONT_ATLAS[((g->y + j) * FONT_ATLAS_W + g->x + i) * 2];
            blend(px + g->xoff + i, py + g->yoff + j, p[0] * cr / 255, p[0] * cg / 255, p[0] * cb / 255, p[1]);
        }
        px += g->adv;
    }
    return px - start;
}

// ---- net + game stand-ins ----
static const char* myNameP = "chase";
static int myQ = 3, packU = 31, packC = 40;
bool netStart(void) { return true; }
void netStop(void) {}
bool netHost(const NetHostInfo* info) { (void)info; return true; }
void netUpdateHostInfo(const NetHostInfo* info) { (void)info; }
void netLockLobby(bool locked) { (void)locked; }
int  netScan(NetHostInfo* out, int max) { (void)out; (void)max; return 0; }
bool netJoin(int index) { (void)index; return true; }
void netSetHandler(NetHandler h) { (void)h; }
void netSetPeerHandler(NetPeerHandler h) { (void)h; }
void netPump(void) {}
bool netSend(u8 type, const void* data, u16 len, bool reliable) { (void)type; (void)data; (void)len; (void)reliable; return true; }
void netKick(u8 id) { (void)id; }
void netGrace(u8 id, int frames) { (void)id; (void)frames; }
void netSetSkip(NetSkip f) { (void)f; }
bool netAllReceived(void) { return true; }
const char* mhcFishName(int s, bool d) { (void)s; (void)d; return "Fish"; }
NetState netState(void) { return NET_CONNECTED; }
bool netIsHost(void) { return host; }
u8   netLocalId(void) { return host ? 1 : 2; }
int  netPeerCount(void) { return 1; }
const char* netLocalName(void) { return myNameP; }
int  netLinkQuality(void) { return myQ; }
int  netPeerQuality(u8 id) { return id == 3 ? 2 : 3; }
const char* netLastError(void) { return ""; }
int  mhcCellType(int cx, int cy) { (void)cx; (void)cy; return 1; }
long long mhcCellMaxHp(int cx, int cy) { (void)cx; (void)cy; return 10; }
u32  mhcCellFrac(int cx, int cy) { (void)cx; (void)cy; return COOP_FRAC_ONE; }
u32  mhcBossFrac(void) { return COOP_FRAC_ONE; }
void mhcSetCellHp(int cx, int cy, u32 f) { (void)cx; (void)cy; (void)f; }
void mhcRemoteBreak(int cx, int cy) { (void)cx; (void)cy; }
void mhcRemoteHitFx(int cx, int cy) { (void)cx; (void)cy; }
void mhcScaleFloorHp(int num, int den) { (void)num; (void)den; }
void mhcFillFloor(CoopFloor* f) { (void)f; }
void mhcLoadFloor(const CoopFloor* f) { (void)f; }
bool mhcBossActive(void) { return false; }
long long mhcBossMaxHp(void) { return 1; }
void mhcSetBossHp(u32 f) { (void)f; }
void mhcDefeatBoss(void) {}
void mhcNextFloor(void) {}
bool mhcFloorCleared(void) { return false; }
bool mhcRebirthEligible(char* why, int n) { (void)why; (void)n; return true; }
void mhcStartRebirth(void) {}
void mhcGetLook(int look[4]) { look[0] = look[1] = look[2] = look[3] = 0; }
void mhcPack(int* used, int* cap) { *used = packU; *cap = packC; }
u32  mhcTapFrac(void) { return 1; }
void mhcSoloSave(void) {}
void mhcSoloRestore(void) {}
int  mhcCave(void) { return 0; }
const char* mhcCaveName(int c) { (void)c; return "Haven"; }
int  mhcFloor(void) { return 23; }
int  mhcRebirths(void) { return 1; }
void mhcToast(const char* t) { printf("toast: %s\n", t); }
void mhcChatNote(const char* name, u32 color, const char* text) { (void)color; printf("chat card: %s: %s\n", name, text); }
void mhcSfx(int which) { (void)which; }
void mhcSaveSoon(void) {}
u8   mhcCartState(void) { return 0; }
u8   mhcCartSpot(void) { return 0; }
void mhcCartHeard(u8 spot) { (void)spot; }
void mhcBossClockGet(u8* on, u16* left, u16* backFloor) { *on = 0; *left = 0; *backFloor = 0; }
void mhcBossSync(bool on, int left, int backFloor) { (void)on; (void)left; (void)backFloor; }
void mhcBossClockStart(void) {}
void mhcBossFailed(int floor) { (void)floor; }
bool mhcBossRetryReady(void) { return false; }
void mhcBossRetry(void) {}
void mhcBossGongRung(void) {}
static int inv[41];
static const char* const ORE_NAMES[] = { "Dirt", "Stone", "Coal", "Iron", "Copper", "Tin", "Lead", "Ardite", "Gold", "Diamond",
    "Cobalt", "Obsidian", "Quartz", "Titanium", "Osmium", "Uranium", "Draconium" };
static const int ORE_VAL[] = { 0, 1, 4, 7, 11, 20, 30, 65, 120, 150, 95, 180, 210, 300, 360, 420, 600 };
int  mhcOreTypes(void) { return 17; }
int  mhcInvCount(int o) { return o > 0 && o < 41 ? inv[o] : 0; }
void mhcInvAdd(int o, int n) { inv[o] += n; }
const char* mhcOreName(int o) { return o < 17 ? ORE_NAMES[o] : "?"; }
long long mhcOreWorth(int o, int n) { return o < 17 ? (long long)ORE_VAL[o] * 6 * n : 0; }
void mhcDrawOre(int o, float x, float y) { drawOreBlock(o, x, y, 100, 0); }
static const char* const PET_NAMES[5] = { "Mole", "Bat", "Rock Golem", "Baby Dragon", "Crystal Fox" };
static bool petOwn[5]; static int petLvl[5] = { 4, 3, 1, 2, 1 }; static int petA = -1, petB = -1;
long long mhcMoney(void) { return 1284000; }
long long mhcBagWorth(void) { return 18350; }
int  mhcPetCount(void) { return 5; }
const char* mhcPetName(int p) { return PET_NAMES[p]; }
bool mhcPetOwned(int p) { return petOwn[p]; }
int  mhcPetLevel(int p) { return petLvl[p]; }
int  mhcPetXp(int p) { return petLvl[p] * 150; }
int  mhcPetOut(int w) { return w ? petB : petA; }
void mhcPetGive(int p) { petOwn[p] = false; }
void mhcPetTake(int p, int xp) { (void)xp; petOwn[p] = true; }
void mhcDrawPet(int p, float cx, float cy) { drawPetSprite(p, cx, cy, 0, false, false); }

// ---- the tab rail, as main.c draws it in co-op (6 tabs of 40 px) ----
static void drawRail(bool alert) {
    static const char* const N[6] = { "Home", "Bag", "Floor", "Quests", "Pets", "Co-op" };
    C2D_DrawRectSolid(272, 0, 0, 48, 240, C2D_Color32(22, 16, 14, 255));
    C2D_DrawRectSolid(272, 0, 0, 2, 240, C2D_Color32(200, 150, 60, 255));
    for (int i = 0; i < 6; i++) {
        float y = i * 40; bool on = i == 5;
        C2D_DrawRectSolid(275, y + 2, 0, 43, 36, on ? C2D_Color32(92, 66, 34, 255) : C2D_Color32(44, 34, 28, 255));
        if (on) C2D_DrawRectSolid(275, y + 2, 0, 3, 36, C2D_Color32(255, 200, 70, 255));
        u32 c = on ? C2D_Color32(255, 230, 150, 255) : C2D_Color32(170, 170, 185, 255);
        fontDraw(N[i], 275 + 21.5f - fontWidth(N[i], 0.36f) / 2, y + 20 - 7, 0.36f, c);
        if (i == 5 && alert) C2D_DrawRectSolid(272 + 48 - 9, y + 5, 0, 4, 4, C2D_Color32(255, 200, 70, 255));
    }
}
static void save(const char* dir, const char* name) {
    char path[512]; snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
    FILE* f = fopen(path, "wb"); fprintf(f, "P6\n%d %d\n255\n", FW, FH); fwrite(fb, 3, FW * FH, f); fclose(f);
}
static void shot(const char* dir, const char* name) {
    memset(fb, 0, sizeof fb);
    C2D_DrawRectSolid(0, 0, 0, 320, 240, C2D_Color32(16, 14, 24, 255));
    coopDrawPage();
    drawRail(coopPageAlert());
    save(dir, name);
}
static Mate* mk(int slot, u8 id, const char* name, int color, int used, int cap, float z, int scene, int anim) {
    Mate* m = &mates[slot];
    memset(m, 0, sizeof *m);
    m->used = true; m->id = id; snprintf(m->name, sizeof m->name, "%s", name);
    m->color = (u8)color; m->packUsed = used; m->packCap = cap; m->pZ = z; m->scene = scene; m->anim = anim;
    m->poseSeen = true; m->heardAt = 1000;
    return m;
}

static Mate* stat(Mate* m, long long money, long long worth, u8 pets, s8 out0, int rb) {
    m->statusSeen = true; m->money = money; m->worth = worth; m->petMask = pets; m->petOut[0] = out0; m->petOut[1] = -1;
    m->rebirths = rb; for (int i = 0; i < 5; i++) m->petLv[i] = (u8)(2 + i % 3);
    return m;
}
int main(int argc, char** argv) {
    const char* dir = argc > 1 ? argv[1] : ".";
    blockArtInit();
    blockArtBake(0, ORE_RGB, 0, 0, 0, 0);
    phase = CP_PLAYING; floorValid = true; frame = 1010;
    petOwn[0] = petOwn[1] = true; petA = 1;
    // 4 players, you are the host; Mason picked
    host = true; myScene = 0; myZ = -30; hpMult = COOP_SCALE_FOR(4);
    stat(mk(0, 2, "Mason", PCOL_RED, 40, 40, -28, 0, 0), 3420000, 52300, 0x0D, 3, 2);
    stat(mk(1, 3, "Lily", PCOL_GREEN, 12, 56, 8, 0, 0), 96000, 2100, 0x01, 0, 0);
    stat(mk(2, 4, "Theodore", PCOL_PURPLE, 22, 48, -10, 0, COOP_ANIM_RIDING), 12500000000LL, 410000, 0x1F, 4, 5);
    pickSlot = 0;
    shot(dir, "coop_tab_1_player_info");
    // 3 players, you joined (red), looking at your own info; Mason asks to trade
    memset(mates, 0, sizeof mates);
    host = false; myColor = PCOL_RED; hpMult = COOP_SCALE_FOR(3); myQ = 2;
    stat(mk(0, 1, "Mason", PCOL_BLUE, 18, 64, 0, 0, 0), 3420000, 52300, 0x0D, 3, 2);
    stat(mk(1, 3, "Lily", PCOL_GREEN, 5, 40, 10, 0, 0), 96000, 2100, 0x01, 0, 0)->heardAt = 1010 - 50;
    myScene = 0; myZ = -40; packU = 31; packC = 40;
    pickSlot = -1;
    tradeReset(); trOn = true; trWith = 1; trNew = true;
    shot(dir, "coop_tab_2_trade_request");
    // the trade window: you give your Bat + gold + iron, Mason gives his Baby Dragon + diamonds, and has accepted
    inv[2] = 14; inv[3] = 9; inv[4] = 6; inv[8] = 5; inv[9] = 1; inv[1] = 30; inv[6] = 3;
    trNew = false; trWindow = true;
    trMinePets = 0x02; trMine[8] = 3; trMine[3] = 9; trMyRev = 4;
    trTheirsPets = 0x08; trTheirsPetXp[3] = 600; trTheirs[9] = 2; trTheirs[10] = 4; trTheirRev = 3;
    trTheirReady = true; trTheirReadyRev = 3; trTheirReadySeen = 4;
    shot(dir, "coop_tab_3_trade_window");
    // chat (#30): the header's Chat button with 3 unread, then the chat window
    trWindow = false; tradeReset();
    chatHead = chatN = 0;
    chatAdd(CHAT_SYSTEM, 0, "", "Co-op started. Tap \"Type a message\" to chat.", false);
    chatAdd(CHAT_PLAYER, coopMateColor(0), "Mason", "anyone got diamonds? need 4 for the next pick", true);
    chatAdd(CHAT_PLAYER, coopMyColor(), myNameP, "I have 9, trade you for gold?", false);
    chatAdd(CHAT_PLAYER, coopMateColor(0), "Mason", "deal! sending a trade now", true);
    chatAdd(CHAT_PLAYER, coopMateColor(1), "Lily", "Nice!", false);
    chatAdd(CHAT_PLAYER, coopMateColor(1), "Lily", "boss floor in 2, everyone meet at the gong before we start okay?", true);
    chatAdd(CHAT_PLAYER, coopMateColor(0), "Mason", "omw", true);
    pickSlot = 0;
    shot(dir, "coop_chat_1_badge");
    mates[1].typing = true;
    shot(dir, "coop_chat_2_typing_card");
    chatOpen = true;
    shot(dir, "coop_chat_3_window");
    for (int i = 0; i < 14; i++) chatAdd(CHAT_PLAYER, coopMateColor(i % 2), i % 2 ? "Lily" : "Mason", i % 3 ? "scrolling test line, the log keeps 40 messages" : "ok", true);
    chatScroll = 6;
    mates[0].typing = true;
    shot(dir, "coop_chat_4_scrolled_two_typing");
    chatOpen = false; mates[0].typing = mates[1].typing = false;
    keysDown = KEY_TOUCH;
    touchPosition ok = { TW_OK_X + 20, TW_BTN_Y + 10 };
    coopTouchPage(ok);
    printf("after trade: bat %d dragon %d gold %d diamond %d trOn %d\n", petOwn[1], petOwn[3], inv[8], inv[9], trOn);
    return 0;
}
