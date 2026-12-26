// Miner's Haven 3D - local wireless (UDS) transport for co-op (2 to 4 players).
//
// Up to four 3DS consoles: one hosts, up to three join, over the 3DS's own
// local wireless (no internet, no router). The host is the hub: each guest
// talks only to the host, and the host passes every guest's messages on to
// the other guests (tagged with who sent them). On top of UDS this adds:
//   - a reliable, in-order message channel per link (sequence numbers, acks, resends)
//   - an unreliable channel for things that are sent every frame (positions)
//   - heartbeat + timeout so a dropped player is noticed within ~4 seconds
//
// The game layer (coop.c) only sees typed messages: netSend(type, data, len,
// reliable) goes to EVERY other player, and a handler callback receives each
// message in order with the sender's player id (their UDS node id, 1 = host).
#ifndef NET_H
#define NET_H

#include <3ds.h>
#include <stdbool.h>

#define NET_PROTO_VERSION  17        // 17: the Mine Cart stays where the last ride left it (MsgStatus.cartSpot); 16: the host's console keeps every guest's progress (coopsave.c: M_SAVE messages, who you are in the hello); 15 (V1.8.3): trades are finished by one side (TR_DONE), rebirth asks everyone first, floors say which hits are in them, HOME Menu pause; 14 (V1.8.3): the Gem Cutter stands in the plaza (new town layout), 13 (V1.8.2): new town layout + faster cart (rides are timed on each console), 12 (V1.8.1): look[3] is always a crafted tool (no pickaxe skins), 11 (V1.8.0): 24 fish species (new order), new tools/looks, 10: floors 6-8 long (32-row grid, packed health, chase #63), 2: difficulty scales with players, 3: boss clock + Boss Gong, 4: up to 4 players, 5: host-assigned player colors, 6: trading (no Haven Rush), 7 (V1.1.3): 4-tall floors + standing on blocks, synced fishing, next-floor seed, 8 (V1.2.0): world switch moves everyone (M_WORLD) + team chat (M_CHAT, M_TYPING), 9 (V1.4.0): 15 per-world pets (16-bit pet masks), 18 tools in look[3]
#define NET_MSG_MAX        1200      // biggest single message payload (a full floor is ~1,070 bytes)
#define NET_MAX_HOSTS      8         // games shown in the Join list
#define NET_MAX_PLAYERS    4         // host + 3 guests (= COOP_MAX_PLAYERS)
#define NET_MAX_PEERS      (NET_MAX_PLAYERS - 1)
#define NET_PRIVATE        0x80      // message types with this bit go to one player only: the host doesn't pass them on (netSendTo)
#define NET_HOST_ID        1         // the host's player id (UDS_HOST_NETWORKNODEID)

typedef enum {
    NET_OFF = 0,        // wireless not started
    NET_IDLE,           // UDS started, nothing open (ready to host or scan)
    NET_HOSTING,        // network open, nobody has joined yet (or everyone left)
    NET_CONNECTED,      // linked: host with 1+ guests, or a guest linked to the host
    NET_LOST,           // the link dropped (call netStop)
    NET_ERROR           // could not start wireless (switched off?)
} NetState;

// Shown in the Join list (the host's beacon data)
typedef struct {
    char name[24];      // host's 3DS user name
    u8   cave;          // world the host is in
    u8   rebirths;
    u16  floor;
    u8   hpMult;        // co-op difficulty right now: health x this (= player count)
    u8   ver;           // co-op protocol version (must match)
    u8   players;       // players in the game now (host included)
    u8   maxPlayers;    // NET_MAX_PLAYERS
    u8   open;          // 1 = still in the lobby (0 = already mining, can't join)
    u8   pad[3];
} NetHostInfo;

typedef void (*NetHandler)(u8 from, u8 type, const void* data, u16 len);
typedef void (*NetPeerHandler)(u8 id, bool joined);   // host only: a guest's link came up / went away

bool        netStart(void);                    // udsInit; false = wireless is off / failed
void        netStop(void);                     // leave/close everything, udsExit
bool        netHost(const NetHostInfo* info);  // open a network for up to 3 guests
void        netUpdateHostInfo(const NetHostInfo* info);
void        netLockLobby(bool locked);         // host: stop (or allow) new players joining
int         netScan(NetHostInfo* out, int max);// blocking (~0.5-1 s); returns games found
bool        netJoin(int index);                // join the index-th game of the last scan
void        netSetHandler(NetHandler h);
void        netSetPeerHandler(NetPeerHandler h);
void        netPump(void);                     // once per frame: receive, deliver, relay, resend, send
bool        netSendTo(u8 id, u8 type, const void* data, u16 len);    // reliable, to one linked player (guest: the host); type has NET_PRIVATE
bool        netLinked(u8 id);                  // is the link to this player up?
bool        netAllReceived(void);              // nothing you sent is still waiting for an answer
bool        netSend(u8 type, const void* data, u16 len, bool reliable);   // to every other player
void        netKick(u8 id);                    // host: drop this guest
void        netGrace(u8 id, int frames);       // don't time this player out for a while (their game stands still: chat keyboard, HOME Menu)
// While a player has that grace, what's sent to them piles up. This says which messages they can do without (true = don't send)
typedef bool (*NetSkip)(u8 to, u8 type, const void* data);
void        netSetSkip(NetSkip f);
NetState    netState(void);
bool        netIsHost(void);
u8          netLocalId(void);                  // this console's player id (1 = host, 0 = not linked)
int         netPeerCount(void);                // links up: host = guests linked, guest = 1 (the host)
const char* netLocalName(void);                // this console's user name ("Miner" if unknown)
int         netLinkQuality(void);              // 0-3 bars: the worst link (host) / the link to the host (guest)
int         netPeerQuality(u8 id);             // 0-3 bars to that player (guest: the link to the host, everything goes through it)
const char* netLastError(void);

#endif
