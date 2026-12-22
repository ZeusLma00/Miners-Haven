// Miner's Haven 3D - "What's new" after an update, spread over both screens.
// The text is the GitHub release's own notes (update.c gets them together with the
// update). A version's notes show once: opening them, or starting a game while
// their button is on the title, puts them away for good.
#ifndef PATCHNOTES_H
#define PATCHNOTES_H
#include <3ds.h>
#include <stdbool.h>
#include <stddef.h>

#define NOTES_MAX 6000

// Sorts the release text into pages. Understands "New" / "## New" headings, indented,
// "- " or plain lines under them, and leaves out the title and the "Files:" line.
bool notesParse(const char* text);              // false: nothing to show
int  notesPages(void);
void notesOpen(void);
bool notesActive(void);
void notesInput(u32 kDown, touchPosition t, void (*sfx)(int));
void notesDrawTop(const char* version);         // 400x240
void notesDrawBottom(void);                     // 320x240

#endif
