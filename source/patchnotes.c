// Miner's Haven 3D - patch notes: reading the text, laying it out, drawing (see patchnotes.h).
#include "patchnotes.h"
#include <citro2d.h>
#include <stdio.h>
#include <string.h>
#include "font.h"
#include "sound.h"

#define MAX_SECTIONS 8
#define MAX_ITEMS    64
#define MAX_PAGES    16

// Text area on each screen: left, width, top, bottom
#define TOP_X  26
#define TOP_W  350
#define TOP_Y0 70
#define TOP_Y1 234
#define BOT_X  18
#define BOT_W  284
#define BOT_Y0 12
#define BOT_Y1 190
#define GAP    5                    // between two notes
#define DOT    12                   // the bullet's room on the left

static const struct { float scale; int lineH; } SIZES[] = { { 0.52f, 18 }, { 0.46f, 15 }, { 0.42f, 14 } };
#define NUM_SIZES 3

typedef struct { const char* name; int first, count; } Section;
typedef struct { int section, first, onTop, onBottom, size, part, parts; } Page;

static char    buf[NOTES_MAX + 1];
static char    intro[160];
static Section sections[MAX_SECTIONS];
static const char* items[MAX_ITEMS];
static Page    pages[MAX_PAGES];
static int     nSections, nItems, nPages, page;
static bool    open_;

// ---- reading the text ----
// One line, in place: UTF-8 punctuation to plain ASCII (all the game font has), markdown marks dropped
static void cleanLine(char* s) {
    static const struct { const char* utf; const char* ascii; } MAP[] = {
        { "\xE2\x80\x98", "'" }, { "\xE2\x80\x99", "'" }, { "\xE2\x80\x9C", "\"" }, { "\xE2\x80\x9D", "\"" },
        { "\xE2\x80\x93", "-" }, { "\xE2\x80\x94", "-" }, { "\xE2\x80\xA6", "..." }, { "\xC3\x97", "x" }, { "\xC2\xA0", " " },
        { "\xC3\xA9", "e" },
    };
    char* o = s;
    while (*s) {
        unsigned char c = (unsigned char)*s;
        if (c == '*' || c == '`' || (c == '_' && s[1] == '_')) { s += c == '_' ? 2 : 1; continue; }
        if (c == '[' && strstr(s, "](")) { s++; continue; }                    // [text](link) -> text
        if (c == ']' && s[1] == '(') { char* e = strchr(s, ')'); if (e) { s = e + 1; continue; } }
        if (c < 0x80) { if (c >= ' ') *o++ = *s; s++; continue; }
        bool hit = false;
        for (unsigned i = 0; i < sizeof MAP / sizeof MAP[0] && !hit; i++) {
            size_t n = strlen(MAP[i].utf);
            if (strncmp(s, MAP[i].utf, n) != 0) continue;
            for (const char* a = MAP[i].ascii; *a; a++) *o++ = *a;             // never longer than the UTF-8 was
            s += n;
            hit = true;
        }
        if (!hit) do s++; while (((unsigned char)*s & 0xC0) == 0x80);          // an emoji or so: skip it
    }
    while (o > buf && o[-1] == ' ') o--;
    *o = 0;
}

static void addSection(const char* name) {
    if (nSections > 0 && sections[nSections - 1].count == 0) nSections--;      // a heading with nothing under it
    if (nSections >= MAX_SECTIONS) return;
    sections[nSections++] = (Section){ name, nItems, 0 };
}
static void addItem(const char* s) {
    if (nItems >= MAX_ITEMS) return;
    if (nSections == 0) addSection("Changes");
    items[nItems++] = s;
    sections[nSections - 1].count++;
}

static void layout(void);

bool notesParse(const char* text) {
    nSections = nItems = nPages = page = 0;
    intro[0] = 0;
    size_t n = strlen(text);
    if (n > NOTES_MAX) {                                // too long: stop after a whole line
        n = NOTES_MAX;
        while (n > 0 && text[n - 1] != '\n') n--;
    }
    memcpy(buf, text, n);
    buf[n] = 0;
    static const char* loose[8];                        // plain lines after a list ("Co-op: every player needs V1.8.0.")
    int nLoose = 0;
    bool indented = false;                              // this section's notes are indented or have dashes
    for (char *line = buf, *next; line && *line; line = next) {
        next = strchr(line, '\n');
        if (next) *next++ = 0;
        char* s = line;
        while (*s == ' ' || *s == '\t') s++;
        bool bullet = s - line >= 2 || line[0] == '\t';
        bool heading = *s == '#';
        while (*s == '#') s++;
        if (!heading && ((*s == '-' || *s == '*' || *s == '+') && s[1] == ' ')) { bullet = true; s += 2; }
        else if (!heading && strncmp(s, "\xE2\x80\xA2", 3) == 0) { bullet = true; s += 3; }
        while (*s == ' ') s++;
        if (*s == '<' || strncmp(s, "---", 3) == 0) continue;      // html, a ruler
        cleanLine(s);
        size_t len = strlen(s);
        if (!len || strncmp(s, "Files:", 6) == 0 || strncmp(s, "Miner's Haven 3D V", 18) == 0) continue;
        char last = s[len - 1];
        if (!bullet && !heading && len <= 28 && !strchr(".!?,;", last)) heading = true;
        if (heading) {
            if (last == ':') s[len - 1] = 0;
            addSection(s);
            indented = false;
        } else if (bullet) { addItem(s); indented = true; }
        else if (nSections == 0 && nItems == 0 && !intro[0]) snprintf(intro, sizeof intro, "%.*s", (int)sizeof intro - 1, s);
        else if (!indented && nSections > 0) addItem(s);            // plain lines right under a heading
        else if (nLoose < 8) loose[nLoose++] = s;
    }
    if (nLoose) {
        addSection("Good to know");
        for (int i = 0; i < nLoose; i++) addItem(loose[i]);
    }
    if (nSections > 0 && sections[nSections - 1].count == 0) nSections--;
    if (nItems == 0 && intro[0]) { addItem(intro); }
    layout();
    return nPages > 0;
}

// ---- laying it out ----
// Finds the end of the line that starts at s and fits in w
static const char* wrapEnd(const char* s, float w, float scale, u32 color) {
    char t[128];
    const char *end = s, *p = s;
    while (*p) {
        const char* q = p;
        while (*q == ' ') q++;
        while (*q && *q != ' ') q++;
        size_t n = (size_t)(q - s);
        bool fits = n < sizeof t;
        if (fits) { memcpy(t, s, n); t[n] = 0; fits = fontWidthC(t, scale, color) <= w; }
        if (!fits) break;
        end = p = q;
    }
    if (end == s) {                                     // one word wider than the line: cut it
        size_t n = 0;
        while (s[n] && n < sizeof t - 1) {
            t[n] = s[n]; t[n + 1] = 0;
            if (n && fontWidthC(t, scale, color) > w) break;
            n++;
        }
        end = s + n;
    }
    return end;
}
#define INK C2D_Color32(46, 28, 16, 255)
static int lines(const char* s, float w, int size) {
    int n = 0;
    while (*s) { s = wrapEnd(s, w - DOT, SIZES[size].scale, INK); while (*s == ' ') s++; n++; }
    return n;
}
static int height(int first, int count, float w, int size) {
    int h = 0;
    for (int i = first; i < first + count; i++) h += lines(items[i], w, size) * SIZES[size].lineH + (i > first ? GAP : 0);
    return h;
}

// Each section gets a page: the biggest letters that fit, the notes shared evenly between the
// two screens. Only a very long section runs on to another page.
static void layout(void) {
    const int topH = TOP_Y1 - TOP_Y0, botH = BOT_Y1 - BOT_Y0;
    for (int s = 0; s < nSections; s++) {
        int first = sections[s].first, left = sections[s].count, from = nPages;
        while (left > 0 && nPages < MAX_PAGES) {
            Page p = { s, first, 0, 0, 0, 0, 0 };
            bool ok = false;
            for (int z = 0; z < NUM_SIZES && !ok; z++) {
                int best = 1 << 20;
                for (int k = 1; k <= left; k++) {
                    int a = height(first, k, TOP_W, z), b = height(first + k, left - k, BOT_W, z);
                    if (a > topH) break;
                    int d = a > b ? a - b : b - a;
                    if (b > botH || d >= best) continue;
                    best = d; ok = true;
                    p.onTop = k; p.onBottom = left - k; p.size = z;
                }
            }
            if (!ok) {                                  // fill both screens, the rest goes on the next page
                p.size = NUM_SIZES - 1;
                while (p.onTop < left && height(first, p.onTop + 1, TOP_W, p.size) <= topH) p.onTop++;
                while (p.onTop + p.onBottom < left && height(first + p.onTop, p.onBottom + 1, BOT_W, p.size) <= botH) p.onBottom++;
                if (p.onTop + p.onBottom == 0) p.onTop = 1;
            }
            pages[nPages++] = p;
            first += p.onTop + p.onBottom;
            left -= p.onTop + p.onBottom;
        }
        for (int i = from; i < nPages; i++) { pages[i].part = i - from + 1; pages[i].parts = nPages - from; }
    }
}

// ---- the screens ----
int  notesPages(void) { return nPages; }
void notesOpen(void) { if (nPages > 0) { open_ = true; page = 0; } }
bool notesActive(void) { return open_; }

#define BY 204
#define BH 30
static const struct { int x, w; } BTN[3] = { { 6, 40 }, { 178, 40 }, { 226, 88 } };     // < , > , Close

void notesInput(u32 kDown, touchPosition t, void (*sfx)(int)) {
    if (!open_) return;
    int hit = -1;
    if ((kDown & KEY_TOUCH) && t.py >= BY - 4)
        for (int i = 0; i < 3; i++) if (t.px >= BTN[i].x && t.px < BTN[i].x + BTN[i].w) hit = i;
    int to = page;
    if ((kDown & (KEY_DLEFT | KEY_CPAD_LEFT | KEY_L)) || hit == 0) to--;
    if ((kDown & (KEY_DRIGHT | KEY_CPAD_RIGHT | KEY_R | KEY_A)) || hit == 1) to++;
    if ((kDown & KEY_B) || hit == 2) { open_ = false; if (sfx) sfx(SFX_CURSOR); return; }
    if (to < 0 || to >= nPages || to == page) return;
    page = to;
    if (sfx) sfx(SFX_TAB);
}

static u32 rgb(int r, int g, int b) { return C2D_Color32(r, g, b, 255); }
static void rect(float x, float y, float w, float h, u32 c) { C2D_DrawRectSolid(x, y, 0, w, h, c); }
static void parchment(float x, float y, float w, float h) {
    rect(x - 3, y - 3, w + 6, h + 6, rgb(92, 60, 32));
    rect(x, y, w, h, rgb(240, 224, 188));
    rect(x, y, w, 2, rgb(252, 242, 216));
    rect(x, y + h - 2, w, 2, rgb(214, 192, 148));
}
static void wood(float x, float y, float w, float h) {
    rect(x, y, w, h, rgb(84, 54, 30));
    for (float yy = y + 9; yy < y + h; yy += 10) rect(x, yy, w, 1, rgb(66, 41, 24));
}

// One note: a gold nugget, then the text ("Fish: ..." gets its first words in red-brown)
static float drawItem(const char* s, float x, float y, float w, int size) {
    float scale = SIZES[size].scale;
    int lh = SIZES[size].lineH;
    float my = y + lh / 2 - 3;
    rect(x, my, 6, 6, rgb(150, 96, 24));
    rect(x + 1, my + 1, 4, 4, rgb(226, 166, 48));
    rect(x + 1, my + 1, 2, 2, rgb(255, 226, 130));
    const char* colon = strstr(s, ": ");
    bool lead = colon && colon - s <= 24;
    for (bool firstLine = true; *s; firstLine = false) {
        const char* e = wrapEnd(s, w - DOT, scale, INK);
        char t[128];
        float tx = x + DOT;
        if (firstLine && lead && colon < e) {
            snprintf(t, sizeof t, "%.*s", (int)(colon + 1 - s), s);
            fontDrawInk(t, tx, y, scale, rgb(150, 48, 20));
            snprintf(t, sizeof t, "%.*s ", (int)(colon + 1 - s), s);
            tx += fontWidthInk(t, scale);
            s = colon + 2;
        }
        snprintf(t, sizeof t, "%.*s", (int)(e - s), s);
        fontDrawInk(t, tx, y, scale, INK);
        y += lh;
        s = e;
        while (*s == ' ') s++;
    }
    return y;
}

void notesDrawTop(const char* version) {
    const Page* p = &pages[page];
    char s[96];
    wood(0, 0, 400, 240);
    rect(0, 30, 400, 2, rgb(200, 150, 60));
    snprintf(s, sizeof s, "What's new in %s", version);
    fontDraw(s, 200 - fontWidth(s, 0.62f) / 2, 6, 0.62f, rgb(255, 215, 110));
    parchment(12, 40, 376, 206);                        // runs off the edge: it goes on below
    if (p->parts > 1) snprintf(s, sizeof s, "%.60s (%d of %d)", sections[p->section].name, p->part, p->parts);
    else snprintf(s, sizeof s, "%.70s", sections[p->section].name);
    fontDrawInk(s, 200 - fontWidthInk(s, 0.6f) / 2, 44, 0.6f, rgb(150, 48, 20));
    rect(TOP_X, 64, TOP_W, 1, rgb(196, 168, 118));
    float y = TOP_Y0;
    for (int i = 0; i < p->onTop; i++) y = drawItem(items[p->first + i], TOP_X, y, TOP_W, p->size) + GAP;
}

void notesDrawBottom(void) {
    const Page* p = &pages[page];
    wood(0, 0, 320, 240);
    parchment(8, -6, 304, 200);
    float y = BOT_Y0;
    for (int i = 0; i < p->onBottom; i++) y = drawItem(items[p->first + p->onTop + i], BOT_X, y, BOT_W, p->size) + GAP;
    if (!p->onBottom && intro[0]) {                     // a short page: the release's own first line fills the space
        const char* q = intro;
        for (y = 60; *q && y < 150; y += 18) {
            const char* e = wrapEnd(q, 250, 0.52f, INK);
            char t[128];
            snprintf(t, sizeof t, "%.*s", (int)(e - q), q);
            fontDrawInk(t, 160 - fontWidthInk(t, 0.52f) / 2, y, 0.52f, rgb(110, 78, 46));
            for (q = e; *q == ' '; ) q++;
        }
    }
    static const char* const L[3] = { "<", ">", "B: Close" };
    for (int i = 0; i < 3; i++) {
        bool on = i == 0 ? page > 0 : i == 1 ? page < nPages - 1 : true;
        if (nPages == 1 && i < 2) continue;
        rect(BTN[i].x - 2, BY - 2, BTN[i].w + 4, BH + 4, on ? rgb(217, 164, 65) : rgb(46, 29, 18));
        rect(BTN[i].x, BY, BTN[i].w, BH, on ? rgb(150, 100, 52) : rgb(84, 56, 34));
        if (on) rect(BTN[i].x, BY, BTN[i].w, 3, rgb(240, 200, 110));
        fontDraw(L[i], BTN[i].x + BTN[i].w / 2 - fontWidth(L[i], 0.5f) / 2, BY + 7, 0.5f, on ? rgb(255, 245, 220) : rgb(150, 124, 96));
    }
    if (nPages > 1) {
        char s[32];
        snprintf(s, sizeof s, "Page %d of %d", page + 1, nPages);
        fontDraw(s, 112 - fontWidth(s, 0.46f) / 2, BY + 8, 0.46f, rgb(255, 235, 190));
    }
}
