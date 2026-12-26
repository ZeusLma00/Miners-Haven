// Miner's Haven 3D - the menu kit: every menu is built from these pieces, so
// they all look like one game. The art is painted by tools/make_ui.py (one sheet
// per world, in that world's own materials: oak and brass, iron and embers, ice
// and snow, roots and glowing caps, marble and gold); this file puts it together.
//
// A menu, top to bottom:
//   uiSetTheme(curCave);                         whose look (UI_HAVEN .. UI_CELESTIAL)
//   uiScreen(320);                               a whole screen of framed rock (or uiPanel for a smaller slab)
//   uiSign(160, 0, "Settings", UI_IC_GEAR);      the title sign over the top beam
//   uiTabs(...); uiRow(...); uiButton(...);      see below
//   uiHint(160, 220, UI_CENTER, "{A} Select   {B} Back");
//
// Rules: whole pixels (the kit rounds), sizes in the comments are the smallest that
// look right, text over the kit is fontDraw / uiText in uiCol() colors. Everything is
// textured quads: a full menu costs about 300 to 900 with its text (the title's old one
// was 1000). Drawing all the shapes first and then the text saves texture switches.
#ifndef UI_H
#define UI_H
#include <3ds.h>
#include <citro2d.h>
#include <stdbool.h>
#include "ui_data.h"                // UI_IC_* icons and UI_KEY_* button caps

enum { UI_HAVEN, UI_CRIMSON, UI_FROST, UI_FUNGAL, UI_CELESTIAL, UI_THEMES };
enum { UI_LEFT, UI_CENTER, UI_RIGHT };

void uiInit(void);                  // once, after fontInit()
void uiExit(void);
void uiTick(void);                  // once a frame: runs the kit's motion
int  uiFrame(void);                 // frames since the start, for your own motion
void uiSetTheme(int world);         // everything after this wears that world's look
int  uiTheme(void);

// ---- colors that go with the current look ----
enum {
    UIC_TITLE,                      // headings
    UIC_TEXT,                       // main text
    UIC_DIM,                        // second line, notes
    UIC_OFF,                        // locked, not available
    UIC_GLOW,                       // the world's light: rims, highlights
    UIC_GOOD, UIC_BAD,              // money you have, done / can't afford, danger
    UIC_GOLD,                       // coins, stars
    NUM_UIC
};
u32  uiCol(int c);
u32  uiFade(u32 color, float a);    // the same color at a (0..1) of its strength

// ---- text ----
// Game font. Returns the width. uiTextFit shrinks the text until it fits maxW.
float uiText(int align, float x, float y, float scale, u32 color, const char* fmt, ...) __attribute__((format(printf, 6, 7)));
float uiTextFit(int align, float x, float y, float scale, float maxW, u32 color, const char* fmt, ...) __attribute__((format(printf, 7, 8)));
int   uiTextWrap(float x, float y, float w, float scale, float lineH, u32 color, int maxLines, const char* s);   // returns the lines drawn
// Title letters: the game font cast in the world's metal. big 0 = 20 px, 1 = 34 px (capitals, digits)
float uiTitle(int align, float x, float y, int big, const char* s);
float uiTitleCol(int align, float x, float y, int big, u32 color, const char* s);
float uiTitleWidth(int big, const char* s);
// A line of button hints: "{A} Buy   {B} Close". Names: A B X Y L R ZL ZR START SELECT DPAD UD LR UP DOWN LEFT RIGHT STICK TOUCH
// Always write the usual button. While map is set (main.c does it when the world has the buttons, never
// for menus) the caps show the buttons the player picked in Settings > Controls (controls.h).
void  uiHintMap(int (*map)(int key, int out[4]));
float uiHint(float x, float y, int align, const char* s);
float uiHintWidth(const char* s);

// ---- slabs ----
void uiScreen(int w);                                       // the whole screen (320 or 400): rock, frame, the world's own weather
void uiPanel(float x, float y, float w, float h);           // framed slab, at least 60 x 60; text starts 14 px in
void uiRock(float x, float y, float w, float h);            // just the rock, no frame
void uiSign(float cx, float y, const char* title, int icon);// title sign, 32 high (icon UI_IC_NONE = the world's gems)
void uiWell(float x, float y, float w, float h);            // dark recess for values, lists, pictures (16 x 16 up)
void uiSocket(float x, float y, float s);                   // metal-rimmed niche for an icon, 24 px up
void uiPaper(float x, float y, float w, float h);           // parchment (dark ink text: fontDrawInk), 40 x 40 up
void uiPlate(float x, float y, float w, float h, float a);  // small see-through plaque for the top screen, over the 3D world, 18 high up (a = fade)
void uiCard(float x, float y, float w, float h, const char* title, int icon, bool on);   // small framed box, title strip 16 high, contents from y + 19; on = lit frame
void uiHead(float w, const char* title, int icon);          // a page's title beam across the top, 22 high
void uiRail(float x, float y, float h);                     // upright beam, 8 wide
void uiDivider(float cx, float y, float w);                 // a line with a gem, 9 high
void uiShelf(float x, float y, float w);                    // the front edge of a trophy shelf, 12 high (its shadow included)
void uiEmblem(int world, float x, float y, float scale);    // that world's sign, 32 x 32 at scale 1

// ---- things to press ----
enum { UIB_IDLE, UIB_ON, UIB_DOWN, UIB_OFF };               // idle, picked, pressed, not available
void uiButton(float x, float y, float w, float h, const char* label, int icon, int state);       // h 26 up (label 0.5 at 30+)
void uiButton2(float x, float y, float w, float h, const char* label, const char* note, int icon, int state);   // a big one with a second line, h 44 up
void uiMini(float x, float y, float w, float h, const char* label, int icon, int state);         // a small one for tight spots, h 11 up
void uiTile(float x, float y, float w, float h, const char* line1, const char* line2, int icon, int state);       // big icon over one or two lines, h 66 up
void uiRow(float x, float y, float w, float h, bool on);    // a list row, h 16 up
void uiPointer(float x, float cy);                          // the gem that points at the picked thing (nudges)
void uiTabs(float x, float y, float w, const char* const* names, const int* icons, int n, int sel);   // 26 high, joined to what's at y + 24
int  uiTabHit(float x, float y, float w, int n, int tx, int ty);     // which tab a touch is on, -1 = none
void uiBadge(float x, float y, int n);                      // green count bubble (n < 0: "!")
void uiSwitch(float x, float y, bool on);                   // 34 x 18
void uiPicker(float x, float y, float w, const char* value, bool on);         // "< value >", 20 high
void uiSlider(float x, float y, float w, float k, bool on); // k 0..1, 20 high
void uiBar(float x, float y, float w, float k, u32 color);  // progress tube, 14 high
void uiScroll(float x, float y, float h, int first, int shown, int total);    // 6 wide

// ---- pictures ----
void uiIcon(int icon, float x, float y, float scale, float a);       // UI_IC_* 16 x 16, UI_KEY_* about 15 x 15, UI_MEDAL / UI_MEDAL_OFF 30 x 34
void uiGlow(float cx, float cy, float r, u32 color, float a);        // soft round light
void uiShade(float w, float h, float a);                    // darken a whole screen, more toward the corners (behind panels over the world)

bool uiSheetTex(C3D_Tex* t, const UiSheet* S, int W, int H);   // makes a texture of a packed sheet (tools/make_ui.py's rle); false = no memory

void uiWait(float cx, float y);                             // three gems taking turns: something is loading

// ---- motion ----
float uiEase(int t, int len);                               // 0 -> 1, quick then gentle
float uiSlideIn(int t, int len, float from);                // from -> 0 the same way
void  uiGlide(float* v, float target);                      // follow a target (a highlight moving between rows)
bool  uiHit(float x, float y, float w, float h, int tx, int ty);

#endif
