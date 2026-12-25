// Miner's Haven 3D - local wireless (UDS) transport. See net.h.
//
// Star layout: the host keeps one link (Peer) per guest, a guest keeps one
// link to the host. Every link has its own reliable channel. A message a
// guest sends goes to the host, which hands it to the game AND passes it on
// to every other guest with the sender's id, so netSend() always reaches
// everyone and every console sees the same messages in each sender's order.
#include "net.h"
#include "update.h"
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

#define NET_WLAN_COMM_ID   0x4D484133u        // "MHA3": only Miner's Haven 3D consoles see each other
#define NET_PASSPHRASE     "MinersHaven3D-coop-v1"
#define NET_CHANNEL        1
#define NET_FRAME_MAGIC    0x4D49u            // "MI" (v4 frames carry the sender id; v3's "MH" frames are ignored)
#define NET_FRAME_MAX      1400               // under UDS_DATAFRAME_MAXSIZE (0x5C6)
#define NET_QUEUE          128                // reliable messages waiting for an ack, per link
#define NET_UNREL_MAX      16                 // unreliable messages per frame, per link (4 senders x poses + status)
#define NET_RESEND_FRAMES  8                  // resend an unacked message after ~130 ms
#define NET_HEARTBEAT      4                  // send at least every 4 frames (acks + keep-alive)
#define NET_TIMEOUT        240                // 4 s of silence = that player is gone
#define NET_SCAN_BUF       0x4000
#define NET_ENTRY_HDR      6                  // u8 type, u8 from, u16 len, u16 rseq

typedef struct {
    u16 rseq;
    u8  type, from;
    u16 len;
    int lastSent;          // frame it was last sent (-1 = never)
    u8  data[NET_MSG_MAX];
} QMsg;

typedef struct {
    u8  type, from;
    u16 len;
    u8  data[256];
} UMsg;

typedef struct {
    bool used;
    u8   id;                    // the other end's node id (guest: always NET_HOST_ID)
    QMsg queue[NET_QUEUE];
    int  qHead, qCount;         // ring buffer of unacked reliable messages
    u16  outSeq;                // last reliable seq handed out on this link
    u16  inSeq;                 // last reliable seq delivered in order
    bool ackDirty;              // received something reliable since the last send
    UMsg unrel[NET_UNREL_MAX];
    int  unrelN;
    int  lastRecvFrame, lastSendFrame;
    int  resendCount, quality;
    int  graceUntil;            // netGrace: no timeout before this frame (they're typing on the keyboard)
    bool overflow;              // a reliable message didn't fit the queue: this link is out of sync, drop it
} Peer;

static NetState         state = NET_OFF;
static bool             hosting;
static bool             lobbyLocked;
static u8               localId;
static udsBindContext   bindCtx;
static udsNetworkStruct hostNet;
static udsNetworkStruct scanNets[NET_MAX_HOSTS];
static int              scanCount;
static NetHandler       handler;
static NetPeerHandler   peerHandler;
static NetSkip          skipFor;
static char             localName[24] = "Miner";
static char             lastErr[64];

static Peer  peers[NET_MAX_PEERS];
static int   frame;                    // netPump calls
static u8    frameBuf[UDS_DATAFRAME_MAXSIZE];

static void setErr(const char* what, Result r) {
    snprintf(lastErr, sizeof(lastErr), "%s (%08lX)", what, (unsigned long)r);
}

static bool seqNewer(u16 a, u16 b) { return (s16)(a - b) > 0; }   // a after b, wrap-safe

static void peerReset(Peer* p, u8 id) {
    p->used = true;
    p->id = id;
    p->qHead = p->qCount = 0;
    p->outSeq = p->inSeq = 0;
    p->ackDirty = false;
    p->overflow = false;
    p->unrelN = 0;
    p->lastRecvFrame = p->lastSendFrame = frame;
    p->resendCount = 0;
    p->quality = 3;
    p->graceUntil = 0;
}

static void clearPeers(void) {
    for (int i = 0; i < NET_MAX_PEERS; i++) peers[i].used = false;
}

static Peer* findPeer(u8 id) {
    for (int i = 0; i < NET_MAX_PEERS; i++) if (peers[i].used && peers[i].id == id) return &peers[i];
    return NULL;
}

static Peer* addPeer(u8 id) {
    Peer* p = findPeer(id);
    if (p) return p;
    for (int i = 0; i < NET_MAX_PEERS; i++)
        if (!peers[i].used) { peerReset(&peers[i], id); return &peers[i]; }
    return NULL;
}

int netPeerCount(void) {
    int n = 0;
    for (int i = 0; i < NET_MAX_PEERS; i++) if (peers[i].used) n++;
    return n;
}

// A 3DS name as the game's font can show it: accents come off, anything else (Japanese...) is one '?' a letter
static void plainName(char* out, size_t n, const char* in) {
    static const char LATIN[] = "AAAAAAACEEEEIIIIDNOOOOOxOUUUUYPsaaaaaaaceeeeiiiidnooooo/ouuuuypy";   // U+00C0 .. U+00FF
    size_t o = 0;
    for (const u8* p = (const u8*)in; *p && o + 1 < n; p++) {
        u8 c = *p;
        if ((c & 0xC0) == 0x80) continue;                                  // the rest of a letter already done
        if (c == 0xC3 && (p[1] & 0xC0) == 0x80) c = (u8)LATIN[p[1] & 0x3F];
        else if (c >= 0x7F) c = '?';
        else if (c < 0x20) c = ' ';
        out[o++] = (char)c;
    }
    out[o] = 0;
}

static void readLocalName(void) {
    udsConnectionStatus st;
    udsNodeInfo node;
    char buf[0x20];
    if (R_FAILED(udsGetConnectionStatus(&st))) return;
    if (R_FAILED(udsGetNodeInformation(st.cur_NetworkNodeID, &node))) return;
    memset(buf, 0, sizeof(buf));
    if (R_FAILED(udsGetNodeInfoUsername(&node, buf)) || !buf[0]) return;
    buf[sizeof(buf) - 1] = 0;
    plainName(localName, sizeof(localName), buf);
}

bool netStart(void) {
    if (state != NET_OFF && state != NET_ERROR) return true;
    lastErr[0] = 0;
    updateNetStop();                           // the update check uses the internet: off before local wireless
    Result r = udsInit(0x3000, NULL);          // NULL = the console's own user name
    if (R_FAILED(r)) {
        setErr("Wireless is off", r);
        state = NET_ERROR;
        return false;
    }
    state = NET_IDLE;
    hosting = false;
    localId = 0;
    return true;
}

void netStop(void) {
    if (state == NET_OFF) return;
    if (state == NET_HOSTING || state == NET_CONNECTED || state == NET_LOST) {
        udsUnbind(&bindCtx);
        if (hosting) udsDestroyNetwork();
        else         udsDisconnectNetwork();
    }
    if (state != NET_ERROR) udsExit();
    state = NET_OFF;
    hosting = false;
    lobbyLocked = false;
    localId = 0;
    clearPeers();
}

static void packHostInfo(const NetHostInfo* info, u8* out, size_t* n) {
    // appdata: magic, then the struct (all consoles run the same build, same layout)
    u32 magic = NET_WLAN_COMM_ID;
    memcpy(out, &magic, 4);
    memcpy(out + 4, info, sizeof(NetHostInfo));
    *n = 4 + sizeof(NetHostInfo);
}

bool netHost(const NetHostInfo* info) {
    if (!netStart()) return false;
    if (state != NET_IDLE) return false;
    udsGenerateDefaultNetworkStruct(&hostNet, NET_WLAN_COMM_ID, 0, NET_MAX_PLAYERS);   // host + 3 guests
    Result r = udsCreateNetwork(&hostNet, NET_PASSPHRASE, strlen(NET_PASSPHRASE) + 1, &bindCtx,
                                NET_CHANNEL, UDS_DEFAULT_RECVBUFSIZE);
    if (R_FAILED(r)) { setErr("Could not open a game", r); return false; }
    hosting = true;
    lobbyLocked = false;
    localId = NET_HOST_ID;
    state = NET_HOSTING;
    clearPeers();
    readLocalName();
    netUpdateHostInfo(info);
    return true;
}

void netUpdateHostInfo(const NetHostInfo* info) {
    if (!hosting || !info) return;
    u8 buf[64];
    size_t n;
    NetHostInfo copy = *info;
    snprintf(copy.name, sizeof(copy.name), "%.23s", localName);
    copy.ver = NET_PROTO_VERSION;
    copy.maxPlayers = NET_MAX_PLAYERS;
    packHostInfo(&copy, buf, &n);
    udsSetApplicationData(buf, n);
}

void netLockLobby(bool locked) {
    if (!hosting || locked == lobbyLocked) return;
    lobbyLocked = locked;
    udsSetNewConnectionsBlocked(locked, true, false);
}

int netScan(NetHostInfo* out, int max) {
    scanCount = 0;
    if (!netStart() || state != NET_IDLE) return 0;
    readLocalName();
    void* tmp = malloc(NET_SCAN_BUF);
    if (!tmp) return 0;
    udsNetworkScanInfo* nets = NULL;
    size_t total = 0;
    Result r = udsScanBeacons(tmp, NET_SCAN_BUF, &nets, &total, NET_WLAN_COMM_ID, 0, NULL, false);
    free(tmp);
    if (R_FAILED(r)) { setErr("Scan failed", r); if (nets) free(nets); return 0; }
    for (size_t i = 0; i < total && scanCount < max && scanCount < NET_MAX_HOSTS; i++) {
        u8 app[0xC8];
        size_t got = 0;
        if (R_FAILED(udsGetNetworkStructApplicationData(&nets[i].network, app, sizeof(app), &got))) continue;
        if (got < 4 + sizeof(NetHostInfo)) continue;
        u32 magic;
        memcpy(&magic, app, 4);
        if (magic != NET_WLAN_COMM_ID) continue;
        NetHostInfo hi;
        memcpy(&hi, app + 4, sizeof(hi));
        hi.name[sizeof(hi.name) - 1] = 0;
        if (hi.ver == NET_PROTO_VERSION && !hi.open) continue;                     // already mining
        if (nets[i].network.total_nodes >= nets[i].network.max_nodes) continue;   // already full
        if (!hi.players) hi.players = nets[i].network.total_nodes;
        char uname[0x20];
        memset(uname, 0, sizeof(uname));
        if (R_SUCCEEDED(udsGetNodeInfoUsername(&nets[i].nodes[0], uname)) && uname[0]) {
            uname[sizeof(uname) - 1] = 0;
            plainName(hi.name, sizeof(hi.name), uname);
        }
        scanNets[scanCount] = nets[i].network;
        out[scanCount] = hi;
        scanCount++;
    }
    if (nets) free(nets);
    return scanCount;
}

bool netJoin(int index) {
    if (index < 0 || index >= scanCount || state != NET_IDLE) return false;
    Result r = 0;
    for (int tries = 0; tries < 6; tries++) {
        r = udsConnectNetwork(&scanNets[index], NET_PASSPHRASE, strlen(NET_PASSPHRASE) + 1, &bindCtx,
                              UDS_BROADCAST_NETWORKNODEID, UDSCONTYPE_Client, NET_CHANNEL,
                              UDS_DEFAULT_RECVBUFSIZE);
        if (R_SUCCEEDED(r)) break;
    }
    if (R_FAILED(r)) { setErr("Could not join", r); return false; }
    hosting = false;
    state = NET_CONNECTED;
    clearPeers();
    addPeer(NET_HOST_ID);
    localId = 0;
    udsConnectionStatus st;
    if (R_SUCCEEDED(udsGetConnectionStatus(&st))) localId = (u8)st.cur_NetworkNodeID;
    readLocalName();
    return true;
}

void netSetHandler(NetHandler h) { handler = h; }
void netSetPeerHandler(NetPeerHandler h) { peerHandler = h; }
void netSetSkip(NetSkip f) { skipFor = f; }
NetState netState(void) { return state; }
bool netIsHost(void) { return hosting; }
u8 netLocalId(void) { return localId; }
const char* netLocalName(void) { return localName; }
const char* netLastError(void) { return lastErr; }
int netLinkQuality(void) {
    if (state != NET_CONNECTED) return 0;
    int q = 3;
    for (int i = 0; i < NET_MAX_PEERS; i++) if (peers[i].used && peers[i].quality < q) q = peers[i].quality;
    return q;
}
int netPeerQuality(u8 id) {
    if (state != NET_CONNECTED) return 0;
    for (int i = 0; i < NET_MAX_PEERS; i++)
        if (peers[i].used && (peers[i].id == id || !hosting)) return peers[i].quality;   // guest: everyone comes through the host
    return 0;
}

// ---- queueing (per link) ----
static bool queueRel(Peer* p, u8 from, u8 type, const void* data, u16 len) {
    if (len > NET_MSG_MAX) return false;
    // A full queue means this link has fallen far behind. Dropping a reliable message would leave
    // the two consoles with different floors (a block broken here stays solid there), so flag the
    // link and netUpdate drops it with a notice instead of carrying on out of sync.
    if (p->qCount >= NET_QUEUE) { p->overflow = true; return false; }
    QMsg* m = &p->queue[(p->qHead + p->qCount) % NET_QUEUE];
    m->rseq = ++p->outSeq;
    m->type = type;
    m->from = from;
    m->len = len;
    m->lastSent = -1;
    if (len) memcpy(m->data, data, len);
    p->qCount++;
    return true;
}

static bool queueUnrel(Peer* p, u8 from, u8 type, const void* data, u16 len) {
    if (len > sizeof(p->unrel[0].data)) return false;
    // replace an older unreliable message of the same type from the same player (only the newest pose matters)
    int slot = -1;
    for (int i = 0; i < p->unrelN; i++) if (p->unrel[i].type == type && p->unrel[i].from == from) { slot = i; break; }
    if (slot < 0) {
        if (p->unrelN >= NET_UNREL_MAX) return false;
        slot = p->unrelN++;
    }
    p->unrel[slot].type = type;
    p->unrel[slot].from = from;
    p->unrel[slot].len = len;
    if (len) memcpy(p->unrel[slot].data, data, len);
    return true;
}

static bool skipped(const Peer* p, u8 type, const void* data) { return p->graceUntil && skipFor && skipFor(p->id, type, data); }

bool netSend(u8 type, const void* data, u16 len, bool reliable) {
    if (state != NET_CONNECTED) return false;
    bool ok = true, any = false;
    for (int i = 0; i < NET_MAX_PEERS; i++) {
        if (!peers[i].used) continue;
        any = true;
        if (skipped(&peers[i], type, data)) continue;
        if (!(reliable ? queueRel(&peers[i], localId, type, data, len) : queueUnrel(&peers[i], localId, type, data, len))) ok = false;
    }
    return ok && any;
}

bool netLinked(u8 id) { return state == NET_CONNECTED && findPeer(id) != NULL; }

bool netSendTo(u8 id, u8 type, const void* data, u16 len) {
    if (state != NET_CONNECTED || !(type & NET_PRIVATE)) return false;
    Peer* p = findPeer(id);
    return p && queueRel(p, localId, type, data, len);
}

// Host: pass a guest's message on to every other guest
static void relay(const Peer* src, u8 from, u8 type, const void* data, u16 len, bool reliable) {
    for (int i = 0; i < NET_MAX_PEERS; i++) {
        Peer* p = &peers[i];
        if (!p->used || p == src || skipped(p, type, data)) continue;
        if (reliable) queueRel(p, from, type, data, len);
        else queueUnrel(p, from, type, data, len);
    }
}

static void dropPeer(u8 id, bool kick) {
    Peer* p = findPeer(id);
    if (!p) return;
    p->used = false;
    if (kick && hosting) udsEjectClient(id);
    if (hosting && peerHandler) peerHandler(id, false);
    if (hosting && state == NET_CONNECTED && netPeerCount() == 0) state = NET_HOSTING;
}

// That player's console went quiet on purpose (the chat keyboard or the HOME Menu pauses its game): don't time
// it out for this many frames (0 = back to normal). Only links this console has (guests: the host).
void netGrace(u8 id, int frames) {
    Peer* p = findPeer(id);
    if (!p) return;
    p->graceUntil = frames > 0 ? frame + frames : 0;
    if (!frames) p->lastRecvFrame = frame;
}

void netKick(u8 id) {
    if (!hosting || id == NET_HOST_ID) return;
    dropPeer(id, true);
}

// ---- frame format ----
//  u16 magic, u16 ack, u8 count, then count x { u8 type, u8 from, u16 len, u16 rseq (0 = unreliable), payload }
static void put16(u8* p, u16 v) { p[0] = v & 0xFF; p[1] = v >> 8; }
static u16  get16(const u8* p)  { return (u16)(p[0] | (p[1] << 8)); }

// still the same link after a handler ran? (the handler may stop the network or kick the sender)
static bool stillLinked(const Peer* p, u8 id) { return state == NET_CONNECTED && p->used && p->id == id; }

// Messages lie one after the other in the frame, so most start at an odd address. The game reads them as
// structs, and the ARM11 can't load a 64-bit number (or two registers at once) from there: it stops with a
// data abort. So every message goes through this aligned copy first.
static u8 msgBuf[NET_FRAME_MAX] __attribute__((aligned(8)));

static void handleFrame(Peer* p, const u8* buf, size_t n) {
    if (n < 5 || get16(buf) != NET_FRAME_MAGIC) return;
    u8  pid = p->id;
    u16 ack = get16(buf + 2);
    int count = buf[4];
    // drop everything the other end has confirmed
    while (p->qCount > 0 && !seqNewer(p->queue[p->qHead].rseq, ack)) {
        p->qHead = (p->qHead + 1) % NET_QUEUE;
        p->qCount--;
    }
    size_t off = 5;
    for (int i = 0; i < count; i++) {
        if (off + NET_ENTRY_HDR > n) return;
        u8  type = buf[off];
        u8  from = buf[off + 1];
        u16 len  = get16(buf + off + 2);
        u16 rseq = get16(buf + off + 4);
        off += NET_ENTRY_HDR;
        if (off + len > n) return;
        if (len > sizeof(msgBuf)) return;
        memcpy(msgBuf, buf + off, len);
        const u8* payload = msgBuf;
        off += len;
        if (hosting) from = pid;                         // a guest can only speak for itself
        if (!from || from == localId) continue;          // never our own message coming back
        if (rseq == 0) {
            if (hosting && !(type & NET_PRIVATE)) relay(p, from, type, payload, len, false);
            if (handler) handler(from, type, payload, len);
        } else {
            p->ackDirty = true;
            if (rseq == (u16)(p->inSeq + 1)) {
                p->inSeq = rseq;
                if (hosting && !(type & NET_PRIVATE)) relay(p, from, type, payload, len, true);
                if (handler) handler(from, type, payload, len);
            }
            // older = duplicate, newer = a gap (it will be resent in order): skip both
        }
        if (!stillLinked(p, pid)) return;
    }
}

static void sendFrame(Peer* pr) {
    u8* p = frameBuf;
    size_t off = 5;
    int count = 0;
    put16(p, NET_FRAME_MAGIC);
    put16(p + 2, pr->inSeq);
    for (int i = 0; i < pr->qCount && count < 255; i++) {
        QMsg* m = &pr->queue[(pr->qHead + i) % NET_QUEUE];
        if (m->lastSent >= 0 && frame - m->lastSent < NET_RESEND_FRAMES) continue;
        if (off + NET_ENTRY_HDR + m->len > NET_FRAME_MAX) break;   // keep order: stop at the first that doesn't fit
        if (m->lastSent >= 0) pr->resendCount++;
        p[off] = m->type; p[off + 1] = m->from; put16(p + off + 2, m->len); put16(p + off + 4, m->rseq);
        memcpy(p + off + NET_ENTRY_HDR, m->data, m->len);
        off += NET_ENTRY_HDR + m->len;
        m->lastSent = frame;
        count++;
    }
    for (int i = 0; i < pr->unrelN && count < 255; i++) {
        UMsg* u = &pr->unrel[i];
        if (off + NET_ENTRY_HDR + u->len > NET_FRAME_MAX) break;
        p[off] = u->type; p[off + 1] = u->from; put16(p + off + 2, u->len); put16(p + off + 4, 0);
        memcpy(p + off + NET_ENTRY_HDR, u->data, u->len);
        off += NET_ENTRY_HDR + u->len;
        count++;
    }
    pr->unrelN = 0;
    p[4] = (u8)count;
    Result r = udsSendTo(pr->id, NET_CHANNEL, UDS_SENDFLAG_Default, p, off);
    if (UDS_CHECK_SENDTO_FATALERROR(r)) {
        if (hosting) { dropPeer(pr->id, true); return; }   // that guest is gone; the others carry on
        setErr("Link lost", r);
        state = NET_LOST;
        return;
    }
    pr->lastSendFrame = frame;
    pr->ackDirty = false;
}

// Host: line our links up with who UDS says is in the network
static void hostSyncPeers(void) {
    udsConnectionStatus st;
    if (R_FAILED(udsGetConnectionStatus(&st))) return;
    for (int i = 0; i < NET_MAX_PEERS; i++) {             // gone
        Peer* p = &peers[i];
        if (!p->used) continue;
        if (p->id < 1 || p->id > 16 || !(st.node_bitmask & (1u << (p->id - 1)))) {
            setErr("A player left", 0);
            dropPeer(p->id, false);
            if (state != NET_CONNECTED && state != NET_HOSTING) return;
        }
    }
    for (int id = 2; id <= 16; id++) {                    // new
        if (!(st.node_bitmask & (1u << (id - 1))) || findPeer((u8)id)) continue;
        if (lobbyLocked) { udsEjectClient((u16)id); continue; }   // slipped in as the game started
        if (!addPeer((u8)id)) { udsEjectClient((u16)id); continue; }   // full
        state = NET_CONNECTED;
        if (peerHandler) peerHandler((u8)id, true);
        if (state != NET_CONNECTED) return;
    }
}

// Everything you sent has arrived (a teammate whose game stands still doesn't answer)
bool netAllReceived(void) {
    for (int i = 0; i < NET_MAX_PEERS; i++)
        if (peers[i].used && peers[i].qCount) return false;
    return true;
}

void netPump(void) {
    if (state != NET_HOSTING && state != NET_CONNECTED) return;
    frame++;

    // connection changes (players joined / left); hosts also re-check twice a second
    bool ev = udsWaitConnectionStatusEvent(false, false);
    if (hosting) {
        if (ev || (frame & 31) == 0) hostSyncPeers();
        if (state != NET_HOSTING && state != NET_CONNECTED) return;
        // nobody linked: what still comes in is from someone who left. Left in the buffer, their goodbye
        // would throw out the next player who gets the same node id
        size_t got = 0;
        u16 src = 0;
        for (int guard = 0; state == NET_HOSTING && guard < 48; guard++)
            if (R_FAILED(udsPullPacket(&bindCtx, frameBuf, sizeof(frameBuf), &got, &src)) || got == 0) break;
    } else if (ev) {
        udsConnectionStatus st;
        if (R_SUCCEEDED(udsGetConnectionStatus(&st)) && (st.total_nodes < 2 || st.cur_NetworkNodeID == 0)) {
            setErr("Host left", 0);
            state = NET_LOST;
            return;
        }
    }
    if (state != NET_CONNECTED) return;

    // receive everything waiting
    for (int guard = 0; guard < 48; guard++) {
        size_t got = 0;
        u16 src = 0;
        Result r = udsPullPacket(&bindCtx, frameBuf, sizeof(frameBuf), &got, &src);
        if (R_FAILED(r) || got == 0) break;
        Peer* p = findPeer((u8)src);
        if (!p) continue;                                 // not linked (yet): its reliable data is resent
        p->lastRecvFrame = frame;
        handleFrame(p, frameBuf, got);
        if (state != NET_CONNECTED) return;
    }

    for (int i = 0; i < NET_MAX_PEERS && state == NET_CONNECTED; i++) {
        Peer* p = &peers[i];
        if (!p->used) continue;
        if (p->overflow) {
            if (hosting) { setErr("A player's connection was too slow", 0); dropPeer(p->id, true); continue; }
            setErr("Connection too slow", 0);
            state = NET_LOST;
            return;
        }
        if (frame - p->lastRecvFrame > NET_TIMEOUT && frame >= p->graceUntil) {
            if (hosting) { setErr("A player timed out", 0); dropPeer(p->id, true); continue; }
            setErr("Host timed out", 0);
            state = NET_LOST;
            return;
        }
        // link bars: silence and resends both lower it
        if ((frame & 63) == 0) {
            int silent = frame - p->lastRecvFrame;
            p->quality = 3;
            if (p->resendCount > 6 || silent > 30) p->quality = 2;
            if (p->resendCount > 20 || silent > 90) p->quality = 1;
            p->resendCount = 0;
        }
        bool due = p->unrelN > 0 || p->ackDirty || frame - p->lastSendFrame >= NET_HEARTBEAT;
        if (!due)
            for (int k = 0; k < p->qCount; k++) {
                QMsg* m = &p->queue[(p->qHead + k) % NET_QUEUE];
                if (m->lastSent < 0 || frame - m->lastSent >= NET_RESEND_FRAMES) { due = true; break; }
            }
        if (due) sendFrame(p);
    }
}
