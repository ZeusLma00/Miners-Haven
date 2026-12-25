// Miner's Haven 3D - guests' miners live in the host's co-op save. See coopsave.h.
#include "coopsave.h"
#include "coop.h"
#include "net.h"
#include "saveslots.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define PIECE       512                  // bytes a message: small enough to share a frame with hits and floors
#define SEND_GAP    180                  // frames between two texts from a guest (3 s)
#define WAIT_FRAMES 120                  // leaving: how long to wait for the other side

typedef struct { u16 seq, off, total; u8 last, pad; u8 data[PIECE]; } MsgSave;   // total 0 = "you have no miner here yet"; last = nothing newer follows
#define SAVE_HDR ((u16)(sizeof(MsgSave) - PIECE))
typedef struct { u16 seq; } MsgSaveOk;

// Host: one box per guest. First it holds the text they get, then the ones they send.
typedef struct {
    bool used;
    u8   id;                             // net player id
    unsigned long long who;
    bool known;                          // had a miner in this save when they joined
    bool given;                          // they have it (or know they start fresh)
    int  total, at;                      // giving: text length / sent so far. Getting: length / arrived so far
    u16  seq;
    bool ready;                          // a whole text is in buf and not on the SD card yet
    bool last;                           // ...and it was their last one
    char buf[GUEST_SAVE_MAX + 1];
} Box;
static Box boxes[NET_MAX_PEERS];

// Guest: one buffer, for the text that comes in the lobby and the ones that go out
static CoopSaveGuest gState;
static char gBuf[GUEST_SAVE_MAX + 1];
static int  gTotal, gAt;                 // the text going out (or coming in)
static u16  gSeq;
static bool gBusy;                       // sent, or being sent: the host hasn't said it has it
static bool gLast;
static int  gSince;                      // frames since the last one went out
static bool gClosing;

// ---------------------------------------------------------------------------
//  Who is this? A number made from the console (salted: no other game or app sees the same one), so a
//  guest is recognized whatever they call themselves.
// ---------------------------------------------------------------------------
unsigned long long coopSaveMyId(void) {
    static unsigned long long id;
    if (id) return id;
#ifdef __3DS__
    u64 h = 0;
    if (R_SUCCEEDED(CFGU_GenHashConsoleUnique(0x4D4833u, &h)) && h) return id = h;
#endif
    // no answer: a random number, kept on the SD card
    static const char* const PATH = SAVE_DIR "/player.id";
    FILE* f = fopen(PATH, "rb");
    if (f) {
        char b[24] = "";
        if (fgets(b, sizeof b, f)) id = strtoull(b, NULL, 16);
        fclose(f);
    }
    if (id) return id;
    id = ((unsigned long long)svcGetSystemTick() << 20) ^ (unsigned long long)osGetTime() ^ 1;
    if ((f = fopen(PATH, "wb"))) { fprintf(f, "%016llx\n", id); fclose(f); }
    return id;
}

static Box* findBox(u8 id) {
    for (int i = 0; i < NET_MAX_PEERS; i++) if (boxes[i].used && boxes[i].id == id) return &boxes[i];
    return NULL;
}

void coopSaveReset(void) {
    for (int i = 0; i < NET_MAX_PEERS; i++) boxes[i].used = boxes[i].ready = false;
    gState = CSG_NONE;
    gBusy = gLast = gClosing = false;
    gTotal = gAt = gSince = 0;
}

// Sends the next piece of a text; false = nothing left (or it didn't fit)
static bool sendPiece(u8 to, const char* text, int total, int* at, u16 seq, bool last) {
    static MsgSave m;
    if (*at >= total && total > 0) return false;
    int n = total - *at < PIECE ? total - *at : PIECE;
    m.seq = seq; m.off = (u16)*at; m.total = (u16)total; m.last = last; m.pad = 0;
    if (n > 0) memcpy(m.data, text + *at, n);
    if (!netSendTo(to, M_SAVE, &m, (u16)(SAVE_HDR + n))) return false;
    *at += n;
    return true;
}

// ---------------------------------------------------------------------------
//  Host
// ---------------------------------------------------------------------------
void coopSaveGuestJoined(u8 id, unsigned long long who) {
    if (findBox(id)) return;
    Box* b = NULL;
    for (int i = 0; i < NET_MAX_PEERS && !b; i++) if (!boxes[i].used) b = &boxes[i];
    if (!b) return;
    for (int i = 0; i < NET_MAX_PEERS; i++)            // two consoles with the same number (copied emulators): not the same miner
        if (boxes[i].used && boxes[i].who == who) { who++; i = -1; }
    b->used = true;
    b->id = id; b->who = who;
    b->given = b->ready = b->last = false;
    b->seq = 1; b->at = 0;
    b->total = mhcGuestRead(who, b->buf, sizeof b->buf);
    b->known = b->total > 0;
    if (!b->total) sendPiece(id, b->buf, 0, &b->at, b->seq, false);
}
void coopSaveGuestGone(u8 id) {
    Box* b = findBox(id);
    if (b) b->used = false;
}
bool coopSaveGuestsReady(void) {
    for (int i = 0; i < NET_MAX_PEERS; i++) if (boxes[i].used && !boxes[i].given) return false;
    return true;
}
bool coopSaveGuestKnown(u8 id) { const Box* b = findBox(id); return b && b->known; }

static bool store(Box* b, bool now) {                  // the guest hears "got it" once its text is on the way to the card
    if (!b->ready || !mhcGuestStore(b->who, b->buf, b->total, now)) return false;
    b->ready = false;
    MsgSaveOk ok = { b->seq };
    netSendTo(b->id, M_SAVE_OK, &ok, sizeof ok);
    return true;
}
void coopSaveStoreAll(void) {
    for (int i = 0; i < NET_MAX_PEERS; i++) if (boxes[i].used) store(&boxes[i], true);
}

static void hostGot(Box* b, const MsgSave* m, int n) {
    if (!b->given) return;
    if (m->off == 0) {
        store(b, true);                                // the one before is still here: it's whole, keep it
        b->seq = m->seq; b->at = 0; b->total = m->total;
        if (b->total <= 0 || b->total > GUEST_SAVE_MAX) b->total = 0;
    }
    if (!b->total || m->seq != b->seq || m->off != b->at || b->at + n > b->total) return;
    memcpy(b->buf + b->at, m->data, n);
    b->at += n;
    if (b->at < b->total) return;
    b->buf[b->total] = '\0';
    if (!saveTextOk(b->buf, b->total)) { b->total = 0; return; }     // (never over a good one)
    b->ready = true;
    b->last = m->last != 0;
}

void coopSaveCollect(void) {
    bool any = false;
    for (int i = 0; i < NET_MAX_PEERS; i++)
        if (boxes[i].used) { boxes[i].last = false; if (netSendTo(boxes[i].id, M_SAVE_ASK, NULL, 0)) any = true; }
    for (int f = 0; any && f < WAIT_FRAMES && netState() == NET_CONNECTED; f++) {
        netPump();
        coopSaveStoreAll();
        any = false;
        for (int i = 0; i < NET_MAX_PEERS; i++)
            if (boxes[i].used && !boxes[i].last && netLinked(boxes[i].id)) any = true;
#ifdef __3DS__
        svcSleepThread(16000000LL);
#endif
    }
    coopSaveStoreAll();
}

// ---------------------------------------------------------------------------
//  Guest
// ---------------------------------------------------------------------------
void coopSaveGuestBegin(void) { coopSaveReset(); gState = CSG_WAIT; }
CoopSaveGuest coopSaveGuestState(void) { return gState; }
static bool playing(void) { return gState == CSG_FRESH || gState == CSG_BACK; }
bool coopSaveCanSend(void) { return playing() && !gBusy && gSince >= SEND_GAP; }
bool coopSaveHostClosing(void) { return gClosing; }
void coopSaveSend(const char* text, int len) {
    if (!playing() || !text || len <= 0 || len > GUEST_SAVE_MAX) return;
    memcpy(gBuf, text, len);
    gTotal = len; gAt = 0;
    gSeq++;
    gBusy = true;
    gSince = 0;
}
static void sendLast(void) {                           // everything, in one go
    int len;
    const char* t = mhcGuestText(&len);
    if (!t) return;
    coopSaveSend(t, len);
    while (gBusy && sendPiece(NET_HOST_ID, gBuf, gTotal, &gAt, gSeq, gLast)) { }
}
void coopSaveFlush(bool wait) {
    if (!playing()) return;
    gLast = wait;
    sendLast();
    gLast = false;
    for (int f = 0; wait && gBusy && f < WAIT_FRAMES && netState() == NET_CONNECTED && playing(); f++) {
        netPump();
#ifdef __3DS__
        svcSleepThread(16000000LL);
#endif
    }
}

static void guestGot(const MsgSave* m, int n) {        // your miner, in the lobby
    if (gState != CSG_WAIT) return;
    MsgSaveOk ok = { m->seq };
    if (!m->total) { gState = CSG_FRESH; netSendTo(NET_HOST_ID, M_SAVE_OK, &ok, sizeof ok); return; }
    if (m->off == 0) { gAt = 0; gTotal = m->total; }
    if (gTotal > GUEST_SAVE_MAX || m->off != gAt || gAt + n > gTotal) return;
    memcpy(gBuf + gAt, m->data, n);
    gAt += n;
    if (gAt < gTotal) return;
    gBuf[gTotal] = '\0';
    gState = mhcGuestApply(gBuf, gTotal) ? CSG_BACK : CSG_FRESH;
    netSendTo(NET_HOST_ID, M_SAVE_OK, &ok, sizeof ok);
}

// ---------------------------------------------------------------------------
//  Both
// ---------------------------------------------------------------------------
void coopSaveMessage(u8 from, u8 type, const void* data, u16 len) {
    if (netIsHost()) {
        Box* b = findBox(from);
        if (!b) return;
        if (type == M_SAVE && len >= SAVE_HDR) hostGot(b, data, len - SAVE_HDR);
        else if (type == M_SAVE_OK && len >= sizeof(MsgSaveOk) && !b->given) { b->given = true; b->total = b->at = 0; }
        return;
    }
    if (from != NET_HOST_ID) return;
    if (type == M_SAVE && len >= SAVE_HDR) guestGot(data, len - SAVE_HDR);
    else if (type == M_SAVE_OK && len >= sizeof(MsgSaveOk) && ((const MsgSaveOk*)data)->seq == gSeq) gBusy = false;
    else if (type == M_SAVE_ASK && playing()) { gClosing = gLast = true; sendLast(); gLast = false; }
}

void coopSaveTick(void) {
    if (netIsHost()) {
        for (int i = 0; i < NET_MAX_PEERS; i++) {
            Box* b = &boxes[i];
            if (!b->used) continue;
            if (!b->given && b->total) sendPiece(b->id, b->buf, b->total, &b->at, b->seq, false);
            store(b, false);
        }
        return;
    }
    if (!playing()) return;
    gSince++;
    if (gBusy) sendPiece(NET_HOST_ID, gBuf, gTotal, &gAt, gSeq, false);
}
