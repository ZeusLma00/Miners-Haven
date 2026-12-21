# Co-op Protocol & Save Compatibility Audit
**Repo:** `C:/Users/nothi/MinersHaven` (3DS homebrew, C) — branch `hermes/v17-batch`, HEAD `05387d7` "V1.6.0: tool wall, Upgrades Shop redesign, co-op fixes".
**Purpose:** what the 10 incoming V1.7 features must touch (proto bump / local-only / save field) without breaking older clients or existing saves.
**Caveat:** audit was read-only; `source/main.c` grew 9808→9811 lines mid-audit (V1.7 work landing live). Line refs are to the state at audit time; re-verify before editing.

---

## 1. Architecture map

| File | Size | Role |
|---|---|---|
| `source/net.h` | 75 L | UDS local-wireless transport contract, `NET_PROTO_VERSION`, `NetHostInfo`, handler registration |
| `source/coop.h` | 274 L (18.6 KB) | Co-op engine API + bridge prototypes; `CoopFloor` wire struct + static assert; difficulty constants |
| `source/coop.c` | 2576 L (117 KB) | Message enum + all wire structs, lobby, sync logic, trade, rebirth votes, boss clock |
| `source/saveslots.h/.c` | 46/266 L | Save-slot directories (`saves/`, `coop/`), `slots.cfg`, legacy migration, delete/copy |
| `source/main.c` | ~9811 L | Game state; `buildSave()` emits every persistent field, `applySave()` reads them; background save worker |

Transport facts (`net.h`): host = hub (id 1, `NET_HOST_ID`); guests talk only to host; host relays tagged with sender. Reliable in-order channel + unreliable per-frame channel; ~4 s heartbeat timeout. `NET_MSG_MAX 1200`, `NET_MAX_PLAYERS 4`. **`NET_PROTO_VERSION = 10`** — history: 2=player-count scaling, 3=boss clock+gong, 4=max 4 players, 5=host colors, 6=trading, 7=fishing/4-tall floors, 8=M_WORLD+chat, 9=16-bit petMask.

---

## 2. Co-op wire protocol (coop.c)

### 2.1 Message IDs (`source/coop.c:27-35`)
```c
enum {
    M_HELLO = 1, M_START, M_FLOOR, M_REQFLOOR, M_HITS, M_NEXT, M_POSE, M_STATUS,
    M_PING, M_EMOTE, M_TRADE, M_REBIRTH_GO, M_BYE,   // (M_TRADE took Haven Rush's old slot)
    M_BOSS_CLOCK, M_BOSS_FAIL, M_BOSS_VOTE,
    M_LEFT,                                  // host -> everyone: link gone
    M_COLORS,                                // host -> everyone: tag colors
    M_FISH,                                  // anyone: fishing state at the dock
    M_WORLD,                                 // guest->host "take us to this world"; host->all moved
    M_CHAT,                                  // anyone
    M_TYPING                                 // anyone: my chat keyboard open (my game paused)
};
```
Last ID = `M_TYPING` = 22. Next free message number = **23**.

### 2.2 Wire struct definitions (exact, `coop.c`)
```c
// ~L37-43
typedef struct { u8 ver, hpMult, rebirths, cave; u16 floor; s8 look[4]; char name[24]; } MsgHello;
// L45
typedef struct { u8 hpMult, players; } MsgStart;
typedef struct { u8 id; } MsgLeft;                                    // L46
// L47: MsgColors { n,pad,id[4],col[4] }  (host->all tag colors)
#define HIT_BOSS 255  #define HF_QUIET 1  #define HF_TANDEM 2  #define HF_BREAK 4   // L49-50
typedef struct { u8 cx, cy, flags, pad; u32 frac; } HitEntry;        // L51
typedef struct { u16 floorId; u8 n, pad; HitEntry e[HIT_BATCH]; } MsgHits;          // L52
typedef struct { float x,z,yaw; u8 anim; s8 aimX,aimY; u8 scene; float y; } MsgPose; // L54
// L56-67
typedef struct {
    u32 tapFrac; u16 used, cap;
    u8 eligible, ready, rebirths, cart;          // cart = COOP_CART_* byte (coop.h:115-118)
    s8 look[4]; u8 bossVote, pad0;
    u16 petMask;                                  // pets owned (16 bits, PETS[] index)
    s8 petOut[2]; u8 petLv[COOP_PETS /*=16*/];
    long long money, worth;                       // Co-op tab display
} MsgStatus;
// L74-81: MsgFish { flags,state,timer,species,r,g,b,landed,lost,pad[3]; castDist..progress floats }
typedef struct { u8 cave, by, req, pad; } MsgWorld;                  // ~L83
typedef struct { s8 cx, cy; u8 kind; } MsgPing;                      // ~L85
#define CHAT_LEN 64  #define CHAT_LOG 40  #define CHAT_GRACE (60*180) // ~L89-91
typedef struct { char text[CHAT_LEN]; } MsgChat; typedef struct { u8 on; } MsgTyping; typedef struct { u8 id; } MsgEmote;
typedef struct { u16 floorId; u16 left; u8 on, pad[3]; } MsgBossClock; // host->all clock; guest->host "start it"
typedef struct { u16 floor; u8 pad[2]; } MsgBossFail; typedef struct { u8 yes; } MsgBossVote;
```

### 2.3 Version gating — strict equality, no negotiation (`coop.c:843-850`)
```c
case M_HELLO: {
    if (len < sizeof(MsgHello)) return;
    const MsgHello* h = data;
    if (h->ver != NET_PROTO_VERSION) {
        if (fromHost || !host) { endSession("A player has a different version of the game."); return; }
        netKick(from);   // host: just drop that one guest
        return;
    }
```
- Host with wrong-version guest → guest is **kicked** (can't join); guest joining wrong-version host → whole session ends.
- Consequence: **any struct change or required-message addition forces `NET_PROTO_VERSION++` and all clients must update together.** There is no partial/field-level compatibility path.
- Late HELLO after game locked (`CP_PLAYING`/`CP_STARTING`) → host kicks (L852-856). Full slot set → kicked (L858).

### 2.4 Join / identity flow
- `sendHello()` (`coop.c:310-323`, reliable): `ver=NET_PROTO_VERSION`, `hpMult=current scale`, `rebirths` capped at 255, `cave`/`floor` = where you are, `look[4]` via `mhcGetLook()`, name ≤23 chars.
- Host assigns colors (`sendColors`, L326-334; host always `PCOL_BLUE`) and relays them in `MsgColors`.
- Lobby: guests scan hosts' `NetHostInfo{name[24],cave,rebirths,floor,hpMult,ver,players,maxPlayers,open}` (net.h).

### 2.5 Floor sync (the host-authoritative core)
- `CoopFloor` (`coop.h:184-204`): `floorId u16; cave; golden; floor u16; goldenOre; chestX/Y s8; chestRarity; bossActive; bossType; hpMult; pad; bossFrac u32; type[32][14]; frac[32][14] (u8 0..255 of Q24 full health); bossClockLeft u16; bossBackFloor u16; bossClockOn; bossPad[3]; nextSeed u32`.
- **Size assert: `_Static_assert(sizeof(CoopFloor) <= 1200, ...)` (coop.h:207)** = `NET_MSG_MAX`. Current layout ≈ 926 bytes → **~270 bytes headroom** for new shared floor fields before a message split is needed.
- Flow: host `hostCaptureFloor()` (L397) → `sendFloor()` reliable `M_FLOOR` (L383-393, `sizeof(CoopFloor)`); guests handle `M_FLOOR` (L902-911) → `mhcLoadFloor(f)`. Guest asks host for current floor with empty-payload `M_REQFLOOR` (L681/1597/1691); host replies if `CP_PLAYING` (L923-924). `coopBlockNextFloor()` hook (L1695+): guest returns true, host advances and broadcasts; `MsgHits.floorId` discards stale hits.
- Difficulty is **derived, not stored**: `COOP_SCALE_FOR(players)` (coop.h:43) — `players` travels in `MsgStart`; every console computes the same multiplier locally from it.

### 2.6 Synced vs local-only state
| Host-authoritative (synced via wire) | Per-console local (never transmitted) |
|---|---|
| Floor grid `type/frac`, boss HP fraction + clock, `nextSeed`, world/cave placement (`M_WORLD` `by=netID`), player colors (`MsgColors`) | Money, backpack `inventory[]`, `upEver`, potions, pickaxe/pick.*, pets+XP+level-out, achievements, stats, `mod.*`, fish log/drip log, merchant flags, chest state, `lookSel/lookSeen` |
| Per-player but broadcast for display: pose (60 Hz-ish `MsgPose`), fishing (`MsgFish`), chat, emotes/pings, trade offers, ready votes, `MsgStatus` summary | Trade offer **storage** until accepted; quest board state (see §3.4); weather timers (`wxKind/wxFrames`, main.c:1109) |
| Each console saves **its own** `coop/<id>.sav` on its own SD card — there is no shared co-op save file to sync | Solo save and co-op save never mix (saveslots.h; `startSlot` vs `startCoopSave`, main.c:2536/2547) |

---

## 3. Save system

### 3.1 Format
- Text `key=value` lines; header `"MHVN-SAVE 4"` (`main.c:1836` write, ~2045 validate via `strncmp`).
- `SAVE_BUF 65536`, `SAVE_MAX_KEYS 1536`. Helpers: `putInt(key)`, `putNamed("group","name")` → `group.name=`, `putRow("group",row,...)` CSV (main.c:1805-1811).
- **By-name convention**: lists serialized with stable names (`inv.Coal=12`, `up.Backpack=3`, `fishlog.Golden Carp=2`); missing key → default, unknown line → ignored. Adding entries to `BLOCKS/UPGRADES/PETS/ACHS...` arrays is automatically forward/backward compatible.
- Checksum: final line `end=%lu\n`, seed `0x1234ABCD`, per byte `sum=(sum<<5)+(sum>>27)+b`. Failure → `SlotSummary.damaged` → game starts fresh (load doesn't hard-fail).
- Legacy binary saves (pre-v4): `convertOldSave()` reads `SaveV3` (`magic 0x4D48564E`, 15×14 single-cave grid, `caveFloor[2]`), verifies its own checksum, writes `<save>.sav.v42-backup`, re-emits as text using **frozen** `V3_ORES/UPGRADES/POTIONS/KINDS/CAVES` name lists ("Don't edit them").

### 3.2 `buildSave()` key map (main.c:1836-1922+, exact emit sites)
```
floorNum | curCave(=name) | money | savedAt(unix, idle money) | rebirths | rebirthUnlocked
cavesPortalCheat | cavesAllCheat | playerX | townArea | p3.x/p3.z(×100)/p3.yaw(×1000)
shopIntro | shopIntroW (per-world!) | petIntro
fish.caught fish.lure fish.rewards | fishlog.<name>×N | fish.drip fish.driprewards | driplog.<name>×N
merchant.night merchant.bought            <-- per-world? NO: single global flags
caveFloor.<CaveName> deepest.<CaveName> key.<CaveName>     (per-WORLD block)
inv.<BlockName> mined.<BlockName>                    (per-BLOCK, name-keyed)
up.<Name> upEver.<Name> | potion.<RecipeName> potMult.<Kind> potFrames.<Kind>
pickaxe=<Name> pick.<PickName> | pet.<PetName> petActive petActive2 petSlot2 petMode petxp.<PetName>
chestX chestY chestRarity | ach.<AchId>×N
stat.blocks earned crits petBlocks potions picks bestPick floors playFrames runFrames bestRebirth runTimed bosses quests golden
mod.run mod.shards mod.offerRb mod.lvl.<i> mod.offer.<i>
look.0..3 lookSeen.0..3 (via putInt loop, main.c:1909-1913)
```
`applySave()` readers: `getStr`, `getInt(key,def)`, `getNamed(group,name,def)`, `getRow(group,row,...)`; every field falls back to a default if absent.

### 3.3 Slot management (`saveslots.c/h`)
- Dirs `SAVE_DIR "/saves"` (solo `<id>.sav` + `.tmp` while writing) and `"/coop"` (co-op); `slots.cfg` holds `last=`/`lastCoop=`. Ids from 1, next free; max 200.
- Legacy auto-migration at init: `slot1-3.sav→saves/1-3`, `coop.sav→coop/1`, very-first `MinersHaven3D.sav→saves/1`.
- `saveSlotCopy` writes `<to>.sav.tmp` then renames (atomic-ish); delete removes `.tmp` **and** `.v42-backup`.
- `startCoopSave(id)` (main.c:2547): worker-wait → `saveSlotSelectCoop(id)` → `resetToNewGame()` → `loadGame()||write new file`; then lobby opens; on end `coopTakeEnded()` → save → title.

### 3.4 What is NOT persisted today (relevant to the 10 features)
- **Quest board state**: `quests[NUM_QUESTS]`, `questDay` (day number), `questToldDone[]` — all in RAM, regenerated per day (`main.c:1637-1650`). Only `statQuests` (claim count) persists. A weekly "Big Job" that must survive save/reload needs new keys unless it can be seeded deterministically from a week number/date.
- **Weather**: `wxKind, wxFrames, wxTotal, wxGap` (main.c:1109), `TOWNWX_GOLDRUSH`/meteor percentages — town-only, local RNG (`rand()%2` per gap), unsynced in co-op.
- Merchant stock is derived at runtime from `merchantNight`; no stock list is saved.

---

## 4. Existing per-player vs shared patterns to REUSE (don't reinvent)

| Pattern | Where | Reuse for |
|---|---|---|
| Derived difficulty `COOP_SCALE_FOR(players)`, transmitted as `players`/`hpMult` only | coop.h:43, `MsgStart`, `MsgHello`, `CoopFloor.hpMult` | Hardcore/modifier multipliers that affect shared HP — transmit the trigger byte, recompute locally |
| All-agree quorum gates (`eligible/ready/bossVote`, `M_REBIRTH_GO`, `MsgBossVote`) | coop.c rebirth block (~L767-799), boss gong | Weekly Big Job acceptance, visitor arrival, boss-bait activation — anything needing every player to act |
| Host-mediated broadcast: `MsgWorld {cave,by,req}` guest asks → host moves everyone | main.c/coop.c M_WORLD handlers | Weather events, boss bait pull, any "host decides, all execute" state |
| Appearance sync `look[4]` in `MsgHello`+`MsgStatus` | coop.c:318-320 | Wardrobe/rebirth-unlock visuals (already synced!) |
| Ownership broadcast `petMask u16 + petLv[16] + petOut[2]` in `MsgStatus` | coop.c MsgStatus | Pet accessories — extend mask/level arrays, same pattern |
| `mhcSoloSave()/mhcSoloRestore()` bridge (save your world+floor across session) | coop.h:251-252 | New teleport/world features that must not clobber player position |
| Trade offer/reserve flow (`TR_OPEN/OFFER/READY/BUSY`, backpack-reserve check) | coop.c trade block | Any new give/take between players (e.g., bait sharing) |
| `saveDirty` + background worker | main.c save-worker block | All new persistent fields ride the existing dirty/save pipeline for free |

---

## 5. Decision table — 10 incoming features

Verdicts keyed to: **Proto** = NET_PROTO_VERSION bump needed; **Save** = new persistent field(s); **Local** = no wire changes, per-console only.

| # | Feature | Proto bump? | Save fields? | Verdict & notes |
|---|---|---|---|---|
| 1 | Per-world fish pools | No | Optional (`fish.pool.<CaveName>` only if pool outcome is non-deterministic) | **Local.** Fishing state already per-console (`MsgFish`). Pool = world config → each console derives locally from `cave` (+seed). Deterministic ⇒ nothing to sync or save. |
| 2 | Alchemist world-brew potions | No (unless co-op brewing gate) | No — new recipes ride existing name-keyed `potion.<RecipeName>`, `potMult/potFrames.<Kind>` | **Local + auto-save.** Adding a `RECIPES[]` entry is save-compatible by the name convention. If "all players must contribute to brew": reuse ready-vote/boss-gong gate → new reliable msg → **proto bump**. |
| 3 | New quest types + weekly Big Job | No (unless host assigns same job) | `wjob.<id>`/`wjob.claimed.YYYYMMDD` if claim state must survive reload; otherwise seed from week number = zero saves | **Local-first.** Current board is RAM-only, day-seeded (`questDay`, main.c:1649). Weekly selection seeded by ISO-week works with no persistence. Host-assigned shared job ⇒ piggyback `MsgStart`/floor msg → **proto bump**. Claims can reuse `ach.*` (already persisted). |
| 4 | Per-world weather events | Only if guests must see the same event | None (timers are runtime) | **Conditional.** Today town-only + local RNG (main.c:1109, unsynced). Local variant = no change. Synchronized variant: add `u8 wx` to `MsgStatus` (frequent, cheap) or start-of-event via `M_WORLD`-style host broadcast → **proto bump**. |
| 5 | Town visitor NPC dialogues | No (unless host-timed arrival) | `visitor.<npc>` keys if visits persist across saves; follow `shopIntro/shopIntroW` precedent (main.c:1855-1856) | **Local.** Dialog choices are per-console. Host-timed arrival ⇒ `MsgWorld` pattern → **proto bump**. |
| 6 | Trophy shelf display | No | None — reads existing `ach.<id>` + `stat.*` (all persisted, main.c:1895-1922) | **Pure local display.** Optional "new trophy" nudge via existing `MsgStatus`/emote. |
| 7 | Rebirth achievements / wardrobe unlocks | No | `ward.<item>` keys via `putNamed`; new `ACHS[]` entries auto-compatible (name-keyed) | **Local + save fields.** Wardrobe look is already synced (`look[4]` in HELLO+STATUS); unlock flags are per-console like `achDone[]`. |
| 8 | Rebirth modifiers + hardcore mode | Only if modifiers touch shared state (HP/boss/payouts) | `mod.hardcore` + extend existing `mod.lvl.<i>`/`mod.offer.<i>` style keys (`mod.*` block, main.c:1917-1921) | **Split.** Personal modifiers (drop rates etc.) = local. Shared effects = transmit trigger only, recompute per console following the `hpMult` precedent → **proto bump**. Hardcore gating at session start fits `MsgHello`/`MsgStart`. |
| 9 | Pet accessories (level-10 unlock) | No (unless shown in trades/status) | `acc.<PetName>` owned/purchase keys | **Local + save fields.** Ownership derives from existing `petLv[COOP_PETS]` (already in `MsgStatus`) — no new sync needed for display. Trade exchange of accessories ⇒ extend `MsgTrade` → optional **proto bump**. |
| 10 | Merchant world stock + Star Shard Exchange + boss bait | Only for boss bait if effect is world-wide | Exchange purchases: `exch.<item>` keys; stock itself = derived from `cave` (no save, follows `merchant.night/bought` precedent main.c:1865-1866); `mod.shards` already persists star shards (main.c:1918) | **Mixed.** World-themed stock = local derivation. Exchange = local + save fields. Bait local-to-player = no proto; world-wide pull/bite = new msg or `M_REQFLOOR`-style request → **proto bump**. |

**Summary:** none of the 10 features *requires* a proto change if implemented with the existing patterns (derived state, host-mediated broadcasts, quorum gates). Proto bumps become necessary only where feature X must be *identical on every console*: shared weather (4), host-assigned weekly job (3), world-wide bait pull (10), co-op brew gate (2), shared hardcore modifiers (8) — and each is a 1-line `NET_PROTO_VERSION++` + optional struct-field add. No feature needs a save-format version bump; all are additive keys under v4.

---

## 6. Minimal safe procedures

### 6.1 Adding persistent save fields (without breaking v4 saves or older-client reads)
1. **Never touch the header.** `"MHVN-SAVE 4"` stays; readers `strncmp` it and ignore unknown keys, so additive keys are backward/forward compatible by construction. Only bump a version concept if you change *meaning* of existing keys — then add a `saveVer=<n>` key and default-convert inside `applySave()` (no binary conversion needed since v4 is text).
2. Add emission in `buildSave()` after related existing keys: scalar → `putInt("key", v)`; list/array → `putNamed("group", StableName[i], v)` or `putRow` — **always by name, never by index** (indices shift when content arrays change; names don't).
3. Add the matching read in `applySave()`: `getInt("key", default)` / `getNamed(...)` with a sane default so old saves load fine and new saves load on older builds (older build ignores the extra line).
4. Guard anything clamped or user-editable; verify the damaged path still behaves (checksum fail → fresh start, not a crash).
5. Co-op note: each console writes its own `coop/<id>.sav`, so per-player fields need zero wire work. Fields that must be *shared* belong in §6.2 instead.
6. Test matrix: load v4 save (new keys default), load new save on old build, copy/delete slot (`saveslots.c` copy uses `.tmp`+rename; delete also removes `.v42-backup`).

### 6.2 Adding protocol-synced state
1. Prefer extending an existing struct over a new message when the data is needed at handshake/lobby time (`MsgHello`, `MsgStart`) — but remember **all fields are gated by strict version equality** (coop.c:846-850), so any edit forces the bump anyway.
2. Bump `NET_PROTO_VERSION` in `net.h` and add a history-comment line (the file's convention).
3. Shared floor/world data must fit `CoopFloor ≤ 1200 B` (`coop.h:207` assert): ~270 B headroom currently; adding >~15 u32 fields or new arrays needs either packing into existing pads (`pad0`, `bossPad[3]`) or a split message.
4. "All players must agree" actions reuse the ready/vote gate; "host decides, all execute" reuses `MsgWorld`; per-player visuals reuse `MsgStatus`/pose patterns.
5. Update both directions of request/response pairs (`M_REQFLOOR`-style) and remember late joiners get kicked after `CP_PLAYING` — new handshake fields must be present in `MsgHello`.

---

*Audit method: read-only grep/read over coop.c, coop.h, net.h, saveslots.c/h, main.c; no files were modified. Key line refs verified against HEAD `05387d7` working tree.*