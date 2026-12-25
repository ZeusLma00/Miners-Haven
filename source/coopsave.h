// Miner's Haven 3D - where a co-op game is saved: on the host's 3DS, for everyone.
//
// The host picks a co-op save. It holds the shared floor and the host's miner, plus one file per guest
// (saveslots.h). A guest needs no save and writes nothing on its own SD card:
//   - you join: the host sends the miner you had in this game (or "nothing yet": you start fresh)
//   - you play: your 3DS sends your whole save text to the host a moment after something changed
//   - you leave, or the host closes the game: the newest text goes over first, then the link is cut
// If a 3DS drops out, the host keeps the last text that arrived complete (a few seconds old at most).
//
// The text is the same as in a normal save, without the floor (main.c buildSave), sent in pieces through
// net.c's reliable channel. Players are told apart by a number made from their console (coopSaveMyId).
// coop.c drives this file; the save work itself is in main.c (the mhcGuest* functions).
#ifndef COOPSAVE_H
#define COOPSAVE_H

#include <3ds.h>
#include <stdbool.h>

#define M_SAVE        0x80           // NET_PRIVATE message types: a piece of a save text...
#define M_SAVE_OK     0x81           // ...the whole text arrived...
#define M_SAVE_ASK    0x82           // ...host: "the game closes, send me your newest"
#define GUEST_SAVE_MAX 24576         // longest save text of a guest (a finished one is about 12 KB)

unsigned long long coopSaveMyId(void);

void coopSaveReset(void);                          // no session: forget everything not stored yet
void coopSaveMessage(u8 from, u8 type, const void* data, u16 len);
void coopSaveTick(void);                           // every frame while linked: sends pieces, hands finished texts to the SD card

// host
void coopSaveGuestJoined(u8 id, unsigned long long who);   // said hello: send them their miner
void coopSaveGuestGone(u8 id);                     // left the lobby (mid-game their last text still has to be stored: ignored)
bool coopSaveGuestsReady(void);                    // every guest has their miner
bool coopSaveGuestKnown(u8 id);                    // they had a miner in this game already
void coopSaveCollect(void);                        // closing: ask every guest for the newest and wait (2 s at most)
void coopSaveStoreAll(void);                       // write what's still here now

// guest
typedef enum { CSG_NONE, CSG_WAIT, CSG_FRESH, CSG_BACK } CoopSaveGuest;
void coopSaveGuestBegin(void);                     // linked: wait for the host's answer
CoopSaveGuest coopSaveGuestState(void);
bool coopSaveHostClosing(void);                    // the host asked for the newest: the link goes next
bool coopSaveCanSend(void);                        // the last one arrived and it's been a moment
void coopSaveSend(const char* text, int len);      // your save text, now
void coopSaveFlush(bool wait);                     // send the newest right away; wait = until the host has it (2 s at most)

// ---- implemented in main.c ----
int  mhcGuestRead(unsigned long long who, char* buf, int cap);   // host: that guest's save text (0 = none), ends with a 0
bool mhcGuestStore(unsigned long long who, const char* text, int len, bool now);   // host: to the SD card (false = busy, try again; now = wait for it)
void mhcGuestStart(void);                          // guest: a fresh miner, and no save file on this 3DS
bool mhcGuestApply(const char* text, int len);     // guest: this is your miner
const char* mhcGuestText(int* len);                // guest: your save text now (NULL = couldn't)

#endif
