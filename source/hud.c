// Miner's Haven 3D - the top screen's plaques, notification cards and ore pickups (see hud.h)
#include "hud.h"
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "blockart.h"
#include "font.h"
#include "ui.h"

static const char* (*money)(long long);
void hudInit(const char* (*m)(long long)) { money = m; }

static void rect(float x, float y, float w, float h, u32 c) { C2D_DrawRectSolid(x, y, 0, w, h, c); }
static u32 rgba(int r, int g, int b, int a) { return C2D_Color32(r, g, b, a); }
#define ORANGE rgba(255, 164, 66, 255)

// ===================================================================
//  Notification cards
// ===================================================================
enum { N_PLAIN, N_BIG, N_NO };                       // N_BIG: worth a cheer. N_NO: "you can't"
// First match wins. "*" = anywhere in the text, else it has to start with it
static const struct { const char* key; short icon; char kind; } NOTES[] = {
    { "Debug", UI_IC_GEAR, N_PLAIN },
    { "Not enough", UI_IC_CROSS, N_NO }, { "Missing", UI_IC_CROSS, N_NO }, { "You need", UI_IC_CROSS, N_NO }, { "Already", UI_IC_CROSS, N_NO },
    { "You already", UI_IC_CROSS, N_NO }, { "You're already", UI_IC_CROSS, N_NO }, { "Nothing to", UI_IC_CROSS, N_NO }, { "Too far", UI_IC_CROSS, N_NO },
    { "Sold out", UI_IC_CROSS, N_NO }, { "Once a night", UI_IC_CROSS, N_NO }, { "Not finished", UI_IC_CROSS, N_NO }, { "You can't", UI_IC_CROSS, N_NO },
    { "You don't", UI_IC_CROSS, N_NO }, { "Needs ", UI_IC_BAG, N_NO }, { "Bag too full", UI_IC_BAG, N_NO }, { "Sell your ore", UI_IC_BAG, N_NO },
    { "That ore", UI_IC_CROSS, N_NO }, { "It's already", UI_IC_CROSS, N_NO }, { "Dig your way", UI_IC_PICK, N_NO }, { "Walk into", UI_IC_PICK, N_NO },
    { "Only the", UI_IC_TENT, N_NO }, { "*is already at", UI_IC_CROSS, N_NO }, { "A stronger", UI_IC_POTION, N_NO },
    { "Achievement", UI_IC_TROPHY, N_BIG }, { "BOSS", UI_IC_SKULL, N_BIG }, { "FIGHT!", UI_IC_SKULL, N_BIG }, { "TIME'S UP", UI_IC_CLOCK, N_PLAIN },
    { "GOLDEN FLOOR", UI_IC_STAR, N_BIG }, { "REBORN", UI_IC_STAR, N_BIG }, { "Quest complete", UI_IC_SCROLL, N_BIG }, { "BIG JOB", UI_IC_SCROLL, N_BIG },
    { "Quest reward", UI_IC_COIN, N_BIG }, { "New quests", UI_IC_SCROLL, N_PLAIN }, { "While you were", UI_IC_COIN, N_BIG },
    { "NEW ", UI_IC_FISH, N_BIG }, { "DRIP", UI_IC_CHAIN, N_BIG }, { "Drip Log", UI_IC_CHAIN, N_BIG }, { "Fish Log", UI_IC_FISH, N_BIG },
    { "MASTER ANGLER", UI_IC_FISH, N_BIG }, { "Something FLASHY", UI_IC_HOOK, N_BIG }, { "*fish caught", UI_IC_FISH, N_BIG },
    { "GOLD RUSH", UI_IC_COIN, N_BIG }, { "METEOR", UI_IC_METEOR, N_BIG }, { "EMBER", UI_IC_FLAME, N_BIG }, { "AURORA", UI_IC_AURORA, N_BIG },
    { "SPORE", UI_IC_SPORE, N_BIG }, { "STARFALL", UI_IC_STARFALL, N_BIG }, { "MARKET DAY", UI_IC_TENT, N_BIG }, { "*has passed", UI_IC_CLOCK, N_PLAIN },
    { "Forged", UI_IC_PICK, N_BIG }, { "New look", UI_IC_SHIRT, N_BIG }, { "New for your pets", UI_IC_PAW, N_BIG }, { "You adopted", UI_IC_PAW, N_BIG },
    { "Tour complete", UI_IC_STAR, N_BIG }, { "Tour skipped", UI_IC_PICK, N_PLAIN },
    { "*and learned", UI_IC_PAW, N_BIG }, { "*chest", UI_IC_CHEST, N_BIG },
    { "Sold", UI_IC_COIN, N_PLAIN }, { "Mine cart", UI_IC_CART, N_PLAIN }, { "Cart", UI_IC_CART, N_PLAIN }, { "All aboard", UI_IC_CART, N_PLAIN },
    { "*the cart", UI_IC_CART, N_PLAIN }, { "*Mine Cart", UI_IC_CART, N_PLAIN }, { "Waiting for", UI_IC_COOP, N_PLAIN },
    { "Entered", UI_IC_GLOBE, N_PLAIN }, { "*went to", UI_IC_GLOBE, N_PLAIN }, { "*took everyone", UI_IC_GLOBE, N_PLAIN }, { "Digging", UI_IC_PICK, N_PLAIN },
    { "*Star Shard", UI_IC_SHARD, N_PLAIN }, { "*potion", UI_IC_POTION, N_PLAIN }, { "*Potion", UI_IC_POTION, N_PLAIN }, { "*brew", UI_IC_POTION, N_PLAIN },
    { "*minutes", UI_IC_POTION, N_PLAIN }, { "*ingredients", UI_IC_POTION, N_PLAIN }, { "*fish", UI_IC_FISH, N_PLAIN }, { "*merchant", UI_IC_TENT, N_PLAIN },
    { "*pet", UI_IC_PAW, N_PLAIN }, { "*Pet", UI_IC_PAW, N_PLAIN }, { "*follow", UI_IC_PAW, N_PLAIN }, { "*resting", UI_IC_PAW, N_PLAIN }, { "*running!", UI_IC_PAW, N_PLAIN },
    { "*reached Lv", UI_IC_PAW, N_PLAIN }, { "*upgraded", UI_IC_PLUS, N_PLAIN }, { "*level", UI_IC_PLUS, N_PLAIN }, { "*unlocked", UI_IC_STAR, N_BIG },
    { "*joined", UI_IC_COOP, N_PLAIN }, { "*trade", UI_IC_SCALES, N_PLAIN },
};
typedef struct {
    char raw[64], head[64], body[64];
    short icon;
    signed char kind;
    bool cast;                                       // the head is in title letters
    int  age, out;                                   // out > 0: leaving
    float w, h, y;                                   // y glides to its place in the stack
} Note;
#define NOTE_MAX 3
#define NOTE_OUT 12
static Note note[NOTE_MAX];
static int  noteN;
#define NOTE_W 236                                    // the widest card

static void noteSplit(Note* n) {
    const char* s = n->raw;
    const char* cut = strstr(s, "! ");
    int skip = 2;
    if (cut) cut++, skip = 1;
    else if ((cut = strstr(s, ": ")) != NULL && cut - s <= 30) { }
    else if ((cut = strstr(s, ". ")) != NULL) { cut++; skip = 1; }
    else cut = NULL;
    n->body[0] = 0;
    if (!cut) { snprintf(n->head, sizeof n->head, "%s", s); return; }
    snprintf(n->head, sizeof n->head, "%.*s", (int)(cut - s), s);
    cut += skip;
    while (*cut == ' ') cut++;
    int len = (int)strlen(cut);
    if (cut[0] == '(' && cut[len - 1] == ')') { cut++; len -= 2; }      // (a note in brackets) doesn't need them on its own line
    snprintf(n->body, sizeof n->body, "%.*s", len, cut);
}
void hudNote(const char* text) {
    if (noteN && !note[0].out && !strncmp(note[0].raw, text, sizeof note[0].raw - 1)) {   // the same again: it stays up
        if (note[0].age > 10) note[0].age = 10;
        return;
    }
    Note n;
    memset(&n, 0, sizeof n);
    snprintf(n.raw, sizeof n.raw, "%s", text);
    n.icon = UI_IC_BELL;
    for (unsigned i = 0; i < sizeof NOTES / sizeof *NOTES; i++) {
        const char* k = NOTES[i].key;
        if (*k == '*' ? strstr(text, k + 1) != NULL : !strncmp(text, k, strlen(k))) { n.icon = NOTES[i].icon; n.kind = NOTES[i].kind; break; }
    }
    noteSplit(&n);
    float iw = n.kind == N_BIG ? 44 : 28;
    n.cast = n.kind == N_BIG && uiTitleWidth(0, n.head) <= NOTE_W - iw - 12;
    float hw = n.cast ? uiTitleWidth(0, n.head) : fontWidthC(n.head, 0.48f, 0xFFFFFFFF), bw = n.body[0] ? fontWidthC(n.body, 0.40f, 0xFFFFFFFF) : 0;
    n.w = ceilf(iw + 12 + (hw > bw ? hw : bw));
    if (n.w > NOTE_W) n.w = NOTE_W;
    float inner = n.w - iw - 11;
    int lines = 1 + (bw > inner);                    // long body: two lines
    n.h = (n.cast ? 27 : hw > inner ? 33 : 21) + (n.body[0] ? 13 * lines : 0) + (n.kind == N_BIG ? 3 : 1);
    if (n.kind == N_BIG && n.h < 40) n.h = 40;
    if (noteN && (note[0].age < 2 || (note[0].kind == N_NO && n.kind == N_NO))) { note[0] = n; return; }   // said in the same breath: only the last one counts
    if (noteN < NOTE_MAX) noteN++;
    for (int i = noteN - 1; i > 0; i--) note[i] = note[i - 1];
    note[0] = n;
}
static void notesTick(int left) {
    float y = 0;
    for (int i = 0; i < noteN; i++) {
        Note* n = &note[i];
        n->age++;
        if (n->out) n->out++;
        else if (i == 0 ? left <= 0 : n->age > 130) n->out = 1;
        if (n->age == 1) n->y = y;
        uiGlide(&n->y, y);
        if (!n->out) y += n->h + 3;
    }
    while (noteN && note[noteN - 1].out > NOTE_OUT) noteN--;
    if (noteN && note[0].out > NOTE_OUT) { for (int i = 1; i < noteN; i++) note[i - 1] = note[i]; noteN--; }
}
static void noteDraw(const Note* n, float cx, float y) {
    float in = uiEase(n->age, n->kind == N_BIG ? 14 : 9), a = n->out ? 1.0f - (float)n->out / NOTE_OUT : in;
    if (a <= 0.02f) return;
    float x = floorf(cx - n->w / 2), iw = n->kind == N_BIG ? 44 : 28;
    y += floorf((1 - in) * -18);
    if (n->kind == N_NO && n->age < 16) x += floorf(sinf(n->age * 1.3f) * (16 - n->age) * 0.25f + 0.5f);     // shakes its head
    if (n->kind == N_BIG) uiGlow(cx, y + n->h / 2, n->w * 0.60f, uiCol(UIC_GLOW), a * (0.34f + 0.08f * sinf(uiFrame() * 0.1f)));
    uiPlate(x, y, n->w, n->h, a);
    u32 bad = uiFade(uiCol(UIC_BAD), a), text = uiFade(uiCol(UIC_TEXT), a), title = uiFade(uiCol(UIC_TITLE), a);
    float mid = y + n->h / 2, tx = x + iw;
    if (n->kind == N_BIG) {
        int pop = n->age < 22 ? (int)(sinf(n->age / 22.0f * 3.1416f) * 5) : 0;            // the icon hops as it lands
        uiGlow(x + 24, mid, 22, uiCol(UIC_GLOW), a * 0.55f);
        uiIcon(n->icon, x + 8, floorf(mid - 16 - pop), 2.0f, a);
        for (int i = 0; i < 4 && a > 0.5f; i++) {                                         // glints run round the rim
            float t = fmodf(uiFrame() * 0.006f + i * 0.25f, 1.0f) * (n->w + n->h) * 2, gx, gy;
            if (t < n->w) gx = t, gy = 1; else if ((t -= n->w) < n->h) gx = n->w - 2, gy = t;
            else if ((t -= n->h) < n->w) gx = n->w - t, gy = n->h - 2; else gx = 1, gy = n->h - (t - n->w);
            rect(floorf(x + gx) - 1, floorf(y + gy), 3, 1, rgba(255, 250, 214, (int)(230 * a)));
            rect(floorf(x + gx), floorf(y + gy) - 1, 1, 3, rgba(255, 250, 214, (int)(230 * a)));
        }
    } else uiIcon(n->icon, x + 7, floorf(mid - 8), 1.0f, a);
    float inner = x + n->w - 11 - tx, hy = y + 2;
    if (n->kind == N_BIG && !n->body[0]) hy = floorf(mid - (n->cast ? 14 : 10));
    if (n->cast) { uiTitleCol(UI_LEFT, tx, hy - 1, 0, title, n->head); hy += 25; }
    else {
        u32 c = n->kind == N_NO ? bad : n->kind == N_BIG ? title : text;
        if (fontWidthC(n->head, 0.48f, c) > inner) hy += 15 * uiTextWrap(tx, hy, inner, 0.44f, 14, c, 2, n->head) + 2;
        else { uiText(UI_LEFT, tx, hy, 0.48f, c, "%s", n->head); hy += 18; }
    }
    if (n->body[0]) uiTextWrap(tx, hy - 1, inner + 4, 0.40f, 13, n->kind == N_BIG ? text : uiFade(uiCol(UIC_DIM), a), 2, n->body);
}
void hudDrawNotes(float cx, float y, int most) {
    for (int i = noteN < most ? noteN - 1 : most - 1; i >= 0; i--) noteDraw(&note[i], cx, floorf(y + (most == 1 ? 0 : note[i].y)));
}

// ===================================================================
//  Co-op chat: what a teammate wrote, small and out of the way
// ===================================================================
#define CHAT_MAX  2
#define CHAT_LIFE 300                                // about 5 seconds
#define CHAT_FADE 40
#define CHAT_TEXT 140                                // the widest message, in pixels; the rest is in the chat window
#define CHAT_H    34
typedef struct { char name[16], text[64]; u32 color; int age; float w, up; } Chat;      // up glides to its place above the bottom line
static Chat chat[CHAT_MAX];                          // newest first
static int  chatN;
void hudChat(const char* name, u32 color, const char* text) {
    Chat c;
    memset(&c, 0, sizeof c);
    snprintf(c.name, sizeof c.name, "%.12s", name);
    snprintf(c.text, sizeof c.text, "%s", text);
    c.color = color;
    if (fontWidthC(c.text, 0.42f, 0xFFFFFFFF) > CHAT_TEXT) {                            // cut it where "..." still fits
        int n = (int)strlen(c.text);
        if (n > (int)sizeof c.text - 4) n = (int)sizeof c.text - 4;
        do {
            while (n > 1 && c.text[n - 1] == ' ') n--;
            memcpy(c.text + n, "...", 4);
        } while (fontWidthC(c.text, 0.42f, 0xFFFFFFFF) > CHAT_TEXT && --n > 0);
    }
    float nw = fontWidthC(c.name, 0.40f, color), tw = fontWidthC(c.text, 0.42f, 0xFFFFFFFF);
    c.w = ceilf(28 + (nw > tw ? nw : tw) + 10);
    if (chatN < CHAT_MAX) chatN++;
    for (int i = chatN - 1; i > 0; i--) chat[i] = chat[i - 1];
    chat[0] = c;
}
static void chatTick(void) {
    for (int i = 0; i < chatN; i++) { chat[i].age++; uiGlide(&chat[i].up, i * (CHAT_H + 3)); }
    while (chatN && chat[chatN - 1].age >= CHAT_LIFE) chatN--;                           // the oldest is always last
}
static void chatDraw(const Chat* c, float x, float y) {
    float a = c->age > CHAT_LIFE - CHAT_FADE ? (float)(CHAT_LIFE - c->age) / CHAT_FADE : uiEase(c->age, 9);
    if (a <= 0.02f) return;
    uiPlate(x, y, c->w, CHAT_H, a);
    uiIcon(UI_IC_CHAT, x + 7, y + 9, 1.0f, a);
    uiText(UI_LEFT, x + 28, y + 2, 0.40f, uiFade(c->color, a), "%s", c->name);
    uiText(UI_LEFT, x + 28, y + 15, 0.42f, uiFade(uiCol(UIC_TEXT), a), "%s", c->text);
}
void hudDrawChat(float bottom) {
    for (int i = chatN - 1; i >= 0; i--)
        chatDraw(&chat[i], 4 + floorf(uiSlideIn(chat[i].age, 12, -40)), floorf(bottom - CHAT_H - chat[i].up));
}
void hudDrawChatTop(float cx, float y) {
    if (chatN) chatDraw(&chat[0], floorf(cx - chat[0].w / 2), floorf(y + (noteN ? note[0].h + 3 : 0)));
}

// ===================================================================
//  Ore pickups: a list under the Bag meter
// ===================================================================
#define GOT_MAX  4
#define GOT_LIFE 130
typedef struct { short ore; int n, age, hit; u32 color; char name[24]; float y; } Got;     // age: since the last one, hit: flash
static Got got[GOT_MAX];
static int gotN, bump;
void hudGot(int ore, const char* name, int n, u32 color) {
    for (int i = 0; i < gotN; i++) if (got[i].ore == ore && got[i].age < GOT_LIFE - 10) {
        got[i].n += n;
        if (got[i].age > 12) got[i].age = 12;
        got[i].hit = 9;
        return;
    }
    if (gotN == GOT_MAX) {                            // full: the one that waited longest goes
        int old = 0;
        for (int i = 1; i < gotN; i++) if (got[i].age > got[old].age) old = i;
        for (int i = old; i < gotN - 1; i++) got[i] = got[i + 1];
        gotN--;
    }
    Got* g = &got[gotN];
    memset(g, 0, sizeof *g);
    g->ore = (short)ore; g->n = n; g->color = color; g->hit = 9;
    g->y = gotN * 20;
    snprintf(g->name, sizeof g->name, "%s", name);
    gotN++;
}
static void gotTick(void) {
    for (int i = 0; i < gotN; i++) {
        got[i].age++;
        if (got[i].hit) got[i].hit--;
        uiGlide(&got[i].y, i * 20);
        if (got[i].age > GOT_LIFE) { for (int k = i; k < gotN - 1; k++) got[k] = got[k + 1]; gotN--; i--; }
    }
}
void hudDrawGot(float right, float y0) {
    for (int i = 0; i < gotN; i++) {
        const Got* g = &got[i];
        char cnt[12];
        snprintf(cnt, sizeof cnt, "+%d", g->n);
        float cw = fontWidthC(cnt, 0.48f, g->color), nw = fontWidthC(g->name, 0.40f, g->color), w = ceilf(24 + nw + 6 + cw + 7);
        float a = g->age > GOT_LIFE - 14 ? (GOT_LIFE - g->age) / 14.0f : 1.0f;
        float x = floorf(right - w + uiSlideIn(g->age, 10, 60) * (g->age < 10) + (1 - a) * 30), y = floorf(y0 + g->y);
        uiPlate(x, y, w, 19, a);
        if (g->hit) uiGlow(x + 12, y + 9, 16, g->color, g->hit / 9.0f * a);
        if (a > 0.6f) drawOreBlock(g->ore, x + 5, y + 2, 100, 0);
        uiText(UI_LEFT, x + 24, y + 2, 0.40f, uiFade(uiCol(UIC_TEXT), a), "%s", g->name);
        uiText(UI_RIGHT, x + w - 6, y - (g->hit > 5 ? 1 : 0), 0.48f, uiFade(g->hit > 4 ? 0xFFFFFFFF : g->color, a), "%s", cnt);
    }
}

// The ore hops out of the block, hangs a moment, then flies to the Bag trailing sparks
#define BAG_X 303
#define BAG_Y 16
static void flyAt(float x, float y, float age, float* ox, float* oy) {
    float up = age < 12 ? sinf(age / 12 * 1.5708f) * 16 : 16, k = age < 13 ? 0 : (age - 13) / (HUD_FLY - 13);
    if (k > 1) k = 1;
    float e = k * k * (3 - 2 * k);
    *ox = x + (BAG_X - x) * e;
    *oy = y - up + (BAG_Y - (y - up)) * e - sinf(k * 3.1416f) * 14;
}
void hudDrawFly(int ore, int n, float x, float y, int age) {
    if (age < 0 || age >= HUD_FLY) return;
    float px, py;
    u32 c = uiCol(UIC_GOLD);
    for (int i = 3; i >= 1 && age > 14; i--) {
        flyAt(x, y, age - i * 1.8f, &px, &py);
        uiGlow(px, py, 7 - i, c, 0.75f - i * 0.18f);
    }
    flyAt(x, y, age, &px, &py);
    uiGlow(px, py, 17, c, age < 8 ? 0.8f - age * 0.05f : 0.4f);
    if (age < 10)                                    // a little burst where it came out
        for (int i = 0; i < 6; i++) {
            float an = i * 1.047f + ore, r = 5 + age * 1.6f;
            rect(floorf(x + cosf(an) * r), floorf(y - 6 + sinf(an) * r * 0.8f), 2, 2, rgba(255, 240, 180, 250 - age * 22));
        }
    float ox = floorf(px - 7), oy = floorf(py - 7);
    rect(ox - 1, oy - 1, 17, 17, rgba(20, 12, 14, 255));
    drawOreBlock(ore, ox, oy, 100, 0);
    if (n > 1) uiText(UI_LEFT, ox + 12, oy + 4, 0.44f, uiCol(UIC_GOLD), "x%d", n);
}
void hudBump(void) { bump = 12; }

// ===================================================================
//  Plaques
// ===================================================================
static long long shown, last, gain;                  // the number rolls to the real amount
static int gainT, lastTick = -999;
static float gainW, full;
void hudClear(void) { noteN = gotN = chatN = 0; bump = gainT = 0; gain = 0; gainW = 0; lastTick = -999; }
void hudTick(long long m, int noteLeft) {
    int f = uiFrame();
    if (f - lastTick > 30) { shown = last = m; gainT = 0; }        // just loaded, or back from a pause
    lastTick = f;
    if (m != last) {
        if (gainT <= 12 || (gain > 0) != (m > last)) gain = 0;
        gain += m - last;
        gainT = 90;
        last = m;
    }
    if (gainT > 0) gainT--;
    long long d = m - shown;
    shown = d > -8 && d < 8 ? m : shown + d / 6 + (d > 0 ? 1 : -1);
    char t[32];
    snprintf(t, sizeof t, "%s$%s", gain < 0 ? "-" : "+", money(gain < 0 ? -gain : gain));
    uiGlide(&gainW, gainT > 12 ? fontWidthC(t, 0.44f, 0xFFFFFFFF) + 9 : 0);
    if (bump) bump--;
    full += 0.09f;
    notesTick(noteLeft);
    chatTick();
    gotTick();
}
void hudDrawMoney(void) {
    char s[32];
    snprintf(s, sizeof s, "$%s", money(shown));
    float sw = fontWidthC(s, 0.56f, 0xFFFFFFFF), w = ceilf(sw + 36 + gainW), x = floorf(200 - w / 2);
    if (gainT > 60 && gain > 0) uiGlow(200, 16, w * 0.6f, uiCol(UIC_GOLD), (gainT - 60) / 30.0f * 0.5f);
    uiPlate(x, 4, w, 24, 1);
    uiIcon(UI_IC_COIN, x + 7, 8 - (gainT > 78 && gain > 0 ? 90 - gainT > 6 ? 90 - gainT - 6 : 90 - gainT : 0) / 3, 1.0f, 1.0f);
    uiText(UI_LEFT, x + 26, 6, 0.56f, uiCol(UIC_GOLD), "%s", s);
    if (gainW > 14) {
        rect(x + 29 + sw, 9, 1, 13, uiFade(uiCol(UIC_DIM), 0.4f));
        uiTextFit(UI_LEFT, x + 34 + sw, 8, 0.44f, gainW - 5, uiCol(gain < 0 ? UIC_BAD : UIC_GOOD), "%s$%s", gain < 0 ? "-" : "+", money(gain < 0 ? -gain : gain));
    }
}
float hudNotesRight(float cx) {
    float r = 0;
    for (int i = 0; i < noteN; i++) if (cx + note[i].w / 2 > r) r = cx + note[i].w / 2;
    return r;
}
void hudDrawBag(int used, int cap, bool hints, int cart, float clear) {
    bool isFull = used >= cap;
    float beat = isFull ? 0.5f + 0.5f * sinf(full * 1.4f) : 0;
    if (isFull) uiGlow(340, 16, 66, ORANGE, 0.25f + 0.3f * beat);
    else if (bump) uiGlow(BAG_X, BAG_Y, 20, uiCol(UIC_GOLD), bump / 12.0f);
    uiPlate(290, 4, 106, 24, 1);
    uiIcon(UI_IC_BAG, 295, 8 - (bump > 6 ? 12 - bump : bump) / 2, 1.0f, 1.0f);
    uiBar(313, 9, 77, cap > 0 ? (float)used / cap : 0, isFull ? ORANGE : uiCol(UIC_GLOW));
    uiText(UI_CENTER, 351.5f, 7, 0.44f, isFull ? rgba(255, 226 - (int)(50 * beat), 170 - (int)(80 * beat), 255) : uiCol(UIC_TEXT), "%d/%d", used, cap);
    if (!hints) return;
    float x = 394;
    if (cart >= 0) {
        x -= uiText(UI_RIGHT, x, 28, 0.40f, uiCol(cart ? UIC_GOOD : UIC_OFF), cart ? "On" : "Off") + 19;
        uiIcon(UI_IC_CART, x, 28, 1.0f, cart ? 1.0f : 0.5f);
        x -= 47;
        if (x >= clear) uiHint(x, 29, UI_LEFT, "{SELECT}");
        x -= 5;
    }
    if (x - 34 >= clear) uiHint(x, 29, UI_RIGHT, "{R}Bag");
}
void hudDrawTimer(float x, float y, float w, int icon, const char* title, u32 color, const char* what, int secs, float left) {
    uiPlate(x, y, w, 36, 1);
    uiGlow(x + 15, y + 15, 16, color, 0.5f + 0.15f * sinf(uiFrame() * 0.08f));
    uiIcon(icon, x + 7, y + 7, 1.0f, 1.0f);
    uiTextFit(UI_LEFT, x + 27, y + 2, 0.44f, w - 33, color, "%s", title);
    float tw = uiText(UI_RIGHT, x + w - 7, y + 16, 0.36f, secs < 10 && uiFrame() / 15 % 2 ? uiCol(UIC_BAD) : uiCol(UIC_DIM), "%d:%02d", secs / 60, secs % 60);
    uiTextFit(UI_LEFT, x + 27, y + 16, 0.36f, w - 39 - tw, uiCol(UIC_TEXT), "%s", what);   // never into the time
    rect(x + 6, y + 30, w - 12, 2, rgba(0, 0, 0, 170));
    rect(x + 6, y + 30, floorf((w - 12) * (left < 0 ? 0 : left > 1 ? 1 : left)), 2, color);
}
float hudDrawBoss(int ore, const char* name, float k, int secs, bool running, bool warn, const char* tip, u32 tipColor) {
    static float ghost;                              // the health you just knocked off drains a moment later
    static int seen;
    if (uiFrame() != seen) {
        if (uiFrame() - seen > 30 || k > ghost) ghost = k;
        else if (ghost > k) ghost -= (ghost - k) * 0.05f + 0.0004f;
        seen = uiFrame();
    }
    const float x = 76, y = 31, w = 248, bx = x + 41, bw = w - 49;
    if (warn && running) uiGlow(200, y + 20, 150, rgba(255, 60, 50, 255), 0.25f + 0.2f * sinf(uiFrame() * 0.25f));
    uiPlate(x, y, w, 40, 1);
    uiSocket(x + 6, y + 5, 30);
    drawOreBlock(ore, x + 14, y + 12, 100, 0);
    uiIcon(UI_IC_SKULL, x + 23, y + 21, 1.0f, 1.0f);
    uiTextFit(UI_LEFT, bx + 1, y + 3, 0.48f, bw - 58, rgba(255, 176, 146, 255), "Giant %s", name);
    u32 tc = !running ? uiCol(UIC_DIM) : warn ? (uiFrame() / 6 % 2 ? rgba(255, 70, 60, 255) : rgba(255, 206, 196, 255)) : uiCol(UIC_TEXT);
    float tw = uiText(UI_RIGHT, x + w - 9, y + 2, 0.52f, tc, "%d:%02d", secs / 60, secs % 60);
    uiIcon(UI_IC_CLOCK, x + w - 27 - tw, y + 4, 1.0f, running ? 1.0f : 0.55f);
    uiBar(bx, y + 21, bw, 0, 0xFFFFFFFF);
    float in = bw - 6;
    rect(bx + 3, y + 24, floorf(in * ghost), 8, rgba(255, 232, 190, 255));
    if (k > 0) {
        float n = ceilf(in * k);
        C2D_DrawRectangle(bx + 3, y + 24, 0, n, 8, rgba(255, 112, 78, 255), rgba(255, 112, 78, 255), rgba(178, 26, 38, 255), rgba(178, 26, 38, 255));
        rect(bx + 3, y + 25, n, 1, rgba(255, 206, 170, 255));
        rect(bx + 2 + n, y + 24, 1, 8, rgba(255, 240, 200, 255));
    }
    for (int i = 1; i < 4; i++) rect(bx + 3 + floorf(in * i / 4), y + 24, 1, 8, rgba(0, 0, 0, 110));       // quarters
    uiText(UI_CENTER, bx + bw / 2, y + 19, 0.44f, 0xFFFFFFFF, "%d%%", (int)ceilf(k * 100));
    if (!tip || !tip[0]) return y + 43;
    float sc = 0.42f;
    while (sc > 0.33f && fontWidthC(tip, sc, tipColor) > 250) sc -= 0.037f;
    float pw = ceilf(fontWidthC(tip, sc, tipColor)) + 20;
    uiPlate(floorf(200 - pw / 2), y + 42, pw, 19, 1);
    uiText(UI_CENTER, 200, y + 43, sc, tipColor, "%s", tip);
    return y + 64;
}
float hudDrawAlert(float y, int icon, u32 color, const char* text) {
    float w = ceilf(fontWidthC(text, 0.44f, color)) + 36, x = floorf(200 - w / 2);
    uiGlow(200, y + 10, w * 0.55f, color, 0.24f + 0.12f * sinf(uiFrame() * 0.1f));
    uiPlate(x, y, w, 21, 1);
    uiIcon(icon, x + 7, y + 2, 1.0f, 1.0f);
    uiText(UI_LEFT, x + 27, y + 3, 0.44f, color, "%s", text);
    return y + 24;
}
void hudDrawHint(float y, const char* s) {
    float w = ceilf(uiHintWidth(s)) + 18, x = floorf(200 - w / 2);
    uiPlate(x, y, w, 21, 0.92f);
    uiHint(x + 9, y + 3, UI_LEFT, s);
}
