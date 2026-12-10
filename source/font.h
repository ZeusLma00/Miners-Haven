// Miner's Haven - smooth game font (baked by tools/make_font.py into font_data.c).
#ifndef FONT_H
#define FONT_H

#include <3ds.h>

// Load the font texture. Call once after C2D_Prepare().
void  fontInit(void);
void  fontExit(void);
// Draw one line of text with its top-left at (x, y). "scale" uses the same
// numbers the old system-font code used (0.32 .. 0.8); the nearest baked size
// is drawn at 1:1 so it stays sharp. Returns the width in pixels.
// Dec 10: every style uses the letters of Barnaby's dialogue. A DARK color
// (text on a light panel or speech bubble) is drawn as plain ink, exactly like
// Barnaby's dialogue; a light color gets the same letters with a thin dark edge.
float fontDraw(const char* s, float x, float y, float scale, u32 color);
float fontWidth(const char* s, float scale);
// Width of what fontDraw draws in this color (ink spacing for dark colors)
float fontWidthC(const char* s, float scale, u32 color);
bool  fontIsInk(u32 color);
// Plain "ink" letters with no outline or shadow, for dark text on light panels
// (the NPC dialogue parchment). Same scale numbers as fontDraw.
float fontDrawInk(const char* s, float x, float y, float scale, u32 color);
float fontWidthInk(const char* s, float scale);

#endif
