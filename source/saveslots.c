// Miner's Haven 3D - save files (see saveslots.h).
#include "saveslots.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dirent.h>
#include <sys/stat.h>

#define SLOT_HEADER  "MHVN-SAVE"            // first line of every text save (main.c SAVE_HEADER)
#define CFG_PATH     SAVE_DIR "/slots.cfg"
#ifndef LEGACY_PATH
#define LEGACY_PATH  "sdmc:/3ds/MinersHaven3D.sav"
#endif   // the beta's single save before slots

static const char* const KIND_DIR[2] = { SAVE_DIR "/saves", SAVE_DIR "/coop" };
static int  lastId[2];             // last played id per kind (0 = none)
static char pathBuf[128];
static bool coopMode;              // playing a co-op save
static bool noSave;                // a guest in someone else's co-op game: nothing here is ours to write

static int kindOk(int k) { return k == SAVE_COOP ? SAVE_COOP : SAVE_SOLO; }
static void idFile(int kind, int id, const char* suffix, char* out, size_t n) {
    snprintf(out, n, "%s/%d.sav%s", KIND_DIR[kindOk(kind)], id, suffix);
}
static bool exists(const char* p) {
    FILE* f = fopen(p, "rb");
    if (!f) return false;
    fclose(f);
    return true;
}
static void writeCfg(void) {
    FILE* f = fopen(CFG_PATH, "wb");
    if (!f) return;
    fprintf(f, "last=%d\nlastCoop=%d\n", lastId[SAVE_SOLO], lastId[SAVE_COOP]);
    fclose(f);
}
// moves an old file (and its .tmp) to kind/id, unless that save is taken
static void migrate(const char* old, int kind, int id) {
    char dst[128], otmp[140], dtmp[140];
    idFile(kind, id, "", dst, sizeof dst);
    snprintf(otmp, sizeof otmp, "%s.tmp", old);
    if (exists(dst) || !(exists(old) || exists(otmp))) return;
    idFile(kind, id, ".tmp", dtmp, sizeof dtmp);
    if (exists(old)) rename(old, dst);
    if (exists(otmp)) rename(otmp, dtmp);
}

void saveSlotsInit(void) {
#ifndef SLOTS_HOST_TEST
    mkdir("sdmc:/3ds", 0777);
#endif
    mkdir(SAVE_DIR, 0777);
    mkdir(KIND_DIR[0], 0777);
    mkdir(KIND_DIR[1], 0777);
    int oldLast = 0;
    FILE* f = fopen(CFG_PATH, "rb");
    if (f) {
        char line[64];
        while (fgets(line, sizeof line, f)) {
            int n;
            if (sscanf(line, "lastCoop=%d", &n) == 1) lastId[SAVE_COOP] = n > 0 ? n : 0;
            else if (sscanf(line, "last=%d", &n) == 1) oldLast = n > 0 ? n : 0;
        }
        fclose(f);
    }
    lastId[SAVE_SOLO] = oldLast;
    // older layouts: three fixed slots + one co-op file, and before that one single save
    for (int s = 1; s <= 3; s++) {
        char old[128];
        snprintf(old, sizeof old, "%s/slot%d.sav", SAVE_DIR, s);
        migrate(old, SAVE_SOLO, s);
    }
    migrate(LEGACY_PATH, SAVE_SOLO, 1);
    {
        char old[128];
        snprintf(old, sizeof old, "%s/coop.sav", SAVE_DIR);
        bool had = exists(old);
        migrate(old, SAVE_COOP, 1);
        if (had && !lastId[SAVE_COOP]) lastId[SAVE_COOP] = 1;
    }
    coopMode = false;
    if (lastId[SAVE_SOLO] > 0) idFile(SAVE_SOLO, lastId[SAVE_SOLO], "", pathBuf, sizeof pathBuf);
    else pathBuf[0] = '\0';
}

int saveSlotActive(void) { return lastId[SAVE_SOLO]; }
int saveSlotActiveCoop(void) { return lastId[SAVE_COOP]; }
bool saveSlotIsCoop(void) { return coopMode; }

// ---- The guests of a co-op save: <id>.guest-<who>.sav next to <id>.sav (+ .tmp / .bad like every save)
#define GUEST_TAG  "guest-"
#define GUEST_NAME 40
#define GUESTS_MAX 64                    // files looked at in one go
static char guestNames[GUESTS_MAX][GUEST_NAME];

static void guestFile(int id, const char* tail, char* out, size_t n) {
    snprintf(out, n, "%s/%d.%.39s", KIND_DIR[SAVE_COOP], id, tail);
}
// The names after "<id>." of the guest files this save has
static int listGuests(int id) {
    int n = 0;
    DIR* d = opendir(KIND_DIR[SAVE_COOP]);
    if (!d) return 0;
    struct dirent* e;
    while ((e = readdir(d)) != NULL && n < GUESTS_MAX) {
        char* end = NULL;
        if (strtol(e->d_name, &end, 10) != id || !end || end == e->d_name || *end != '.') continue;
        if (strncmp(end + 1, GUEST_TAG, strlen(GUEST_TAG)) != 0 || strlen(end + 1) >= GUEST_NAME) continue;
        strcpy(guestNames[n++], end + 1);
    }
    closedir(d);
    return n;
}
static void removeGuests(int id) {
    for (;;) {
        int n = listGuests(id), gone = 0;
        for (int i = 0; i < n; i++) {
            char p[160];
            guestFile(id, guestNames[i], p, sizeof p);
            if (remove(p) == 0) gone++;
        }
        if (n < GUESTS_MAX || !gone) return;
    }
}

void saveSlotSelect(int id) {
    if (id <= 0) id = saveSlotNewId(SAVE_SOLO);
    coopMode = noSave = false;
    lastId[SAVE_SOLO] = id;
    idFile(SAVE_SOLO, id, "", pathBuf, sizeof pathBuf);
    writeCfg();
}
void saveSlotSelectCoop(int id) {
    if (id <= 0) {
        id = saveSlotNewId(SAVE_COOP);
        removeGuests(id);           // (left over from a save with this number that was deleted by hand)
    }
    coopMode = true;
    noSave = false;
    lastId[SAVE_COOP] = id;
    idFile(SAVE_COOP, id, "", pathBuf, sizeof pathBuf);
    writeCfg();
}

void saveSlotSelectNone(void) { coopMode = false; noSave = true; }

bool saveSlotGuestPath(unsigned long long who, char* out, int n) {
    if (!coopMode || noSave || lastId[SAVE_COOP] <= 0) return false;
    char tail[GUEST_NAME];
    snprintf(tail, sizeof tail, "%s%08lx%08lx.sav", GUEST_TAG, (unsigned long)(who >> 32), (unsigned long)(who & 0xFFFFFFFFu));
    guestFile(lastId[SAVE_COOP], tail, out, (size_t)n);
    return true;
}

const char* saveSlotPath(void) {
    if (noSave) return "";
    if (!pathBuf[0]) saveSlotSelect(lastId[SAVE_SOLO]);
    return pathBuf;
}

// ---- Reading a summary. Same checksum as main.c's textChecksum().
static unsigned textChecksum(const char* p, int n) {
    unsigned sum = 0x1234ABCDu;
    for (int i = 0; i < n; i++) sum = (sum << 5) + (sum >> 27) + (unsigned char)p[i];
    return sum;
}

// Is this text a whole save (its header and its checksum)?
bool saveTextOk(const char* text, int len) {
    if (len <= 0 || text[len] != '\0' || strncmp(text, SLOT_HEADER, strlen(SLOT_HEADER)) != 0) return false;
    const char* end = NULL;
    for (const char* p = strstr(text, "\nend="); p; p = strstr(p + 1, "\nend=")) end = p;
    return end && textChecksum(text, (int)(end + 1 - text)) == (unsigned)strtoul(end + 5, NULL, 10);
}

static char  readBuf[65536];

// Reads one file; 0 = missing, 1 = good, -1 = there but damaged
static int readSlotFile(const char* path) {
    FILE* f = fopen(path, "rb");
    if (!f) return 0;
    size_t n = fread(readBuf, 1, sizeof readBuf - 1, f);
    fclose(f);
    readBuf[n] = '\0';
    return saveTextOk(readBuf, (int)n) ? 1 : -1;
}

// Value of "key=" at the start of a line, or NULL
static const char* findKey(const char* key) {
    size_t kl = strlen(key);
    for (const char* line = readBuf; line && *line; ) {
        if (strncmp(line, key, kl) == 0 && line[kl] == '=') return line + kl + 1;
        line = strchr(line, '\n');
        if (line) line++;
    }
    return NULL;
}
static long long keyInt(const char* key, long long def) {
    const char* v = findKey(key);
    return v ? strtoll(v, NULL, 10) : def;
}

static void keyText(const char* key, char* out, int size) {      // the rest of its line ("" = not there)
    const char* v = findKey(key);
    int i = 0;
    while (v && v[i] && v[i] != '\n' && v[i] != '\r' && i < size - 1) { out[i] = v[i]; i++; }
    out[i] = '\0';
}

void saveSlotScanId(int kind, int id, SlotSummary* out) {
    memset(out, 0, sizeof *out);
    char p[128], tmp[140];
    idFile(kind, id, "", p, sizeof p);
    idFile(kind, id, ".tmp", tmp, sizeof tmp);
    int r = readSlotFile(p);
    if (r != 1) {                       // main.c falls back to the .tmp copy too
        int r2 = readSlotFile(tmp);
        if (r2 == 1) r = 1;
        else if (r == 0) r = r2;
    }
    if (r == 0) return;
    out->used = true;
    if (r < 0) { out->damaged = true; return; }
    keyText("curCave", out->cave, sizeof out->cave);
    keyText("pickaxe", out->tool, sizeof out->tool);
    keyText("petActive", out->pet, sizeof out->pet);
    out->floor      = (int)keyInt("floorNum", 1);
    out->money      = keyInt("money", 0);
    out->rebirths   = (int)keyInt("rebirths", 0);
    out->playFrames = keyInt("stat.playFrames", 0);
    out->savedAt    = keyInt("savedAt", 0);
    for (int i = 0; i < 3; i++) {
        char k[16];
        snprintf(k, sizeof k, "look.%d", i);
        out->look[i] = (int)keyInt(k, 0);
        if (out->look[i] < 0) out->look[i] = 0;
    }
}

// Every id that has a file ("<id>.sav" or a leftover "<id>.sav.tmp")
static int listIds(int kind, int* ids, int max) {
    int n = 0;
    DIR* d = opendir(KIND_DIR[kindOk(kind)]);
    if (!d) return 0;
    struct dirent* e;
    while ((e = readdir(d)) != NULL && n < max) {
        char* end = NULL;
        long id = strtol(e->d_name, &end, 10);
        if (id <= 0 || !end || strncmp(end, ".sav", 4) != 0) continue;
        if (end[4] != '\0' && strcmp(end + 4, ".tmp") != 0) continue;
        bool dup = false;
        for (int i = 0; i < n; i++) if (ids[i] == (int)id) { dup = true; break; }
        if (!dup) ids[n++] = (int)id;
    }
    closedir(d);
    return n;
}

int saveList(int kind, int* ids, SlotSummary* sums, int max) {
    static int all[SAVE_LIST_MAX];
    static SlotSummary s[SAVE_LIST_MAX];
    if (max > SAVE_LIST_MAX) max = SAVE_LIST_MAX;
    int n = listIds(kind, all, SAVE_LIST_MAX);
    for (int i = 0; i < n; i++) saveSlotScanId(kind, all[i], &s[i]);
    // most recently saved first (damaged ones last); same time -> bigger id first
    for (int i = 1; i < n; i++)
        for (int j = i; j > 0; j--) {
            long long a = s[j].damaged ? -1 : s[j].savedAt, b = s[j - 1].damaged ? -1 : s[j - 1].savedAt;
            if (a > b || (a == b && all[j] > all[j - 1])) {
                int t = all[j]; all[j] = all[j - 1]; all[j - 1] = t;
                SlotSummary ts = s[j]; s[j] = s[j - 1]; s[j - 1] = ts;
            } else break;
        }
    if (n > max) n = max;
    for (int i = 0; i < n; i++) {
        if (ids) ids[i] = all[i];
        if (sums) sums[i] = s[i];
    }
    return n;
}

bool saveAny(void) {
    int id;
    return listIds(SAVE_SOLO, &id, 1) + listIds(SAVE_COOP, &id, 1) > 0;
}

int saveSlotNewId(int kind) {
    static int ids[SAVE_LIST_MAX];
    int n = listIds(kind, ids, SAVE_LIST_MAX), top = 0;
    for (int i = 0; i < n; i++) if (ids[i] > top) top = ids[i];
    if (lastId[kindOk(kind)] > top) top = lastId[kindOk(kind)];   // picked as new but not written yet
    for (;;) {                                      // the list stops at SAVE_LIST_MAX files: never land on one it didn't see
        char p[128], tmp[140];
        idFile(kind, ++top, "", p, sizeof p);
        idFile(kind, top, ".tmp", tmp, sizeof tmp);
        if (!exists(p) && !exists(tmp)) return top;
    }
}

bool saveSlotDelete(int kind, int id) {
    if (id <= 0) return false;
    char p[140];
    idFile(kind, id, ".tmp", p, sizeof p);         remove(p);
    idFile(kind, id, ".v42-backup", p, sizeof p);  remove(p);
    idFile(kind, id, "", p, sizeof p);             remove(p);
    if (lastId[kindOk(kind)] == id) { lastId[kindOk(kind)] = 0; writeCfg(); }
    if (kind == SAVE_COOP && !exists(p)) removeGuests(id);    // its guests' miners go with it
    return !exists(p);
}

static bool copyFile(const char* from, const char* to) {
    FILE* in = fopen(from, "rb");
    if (!in) return false;
    size_t n = fread(readBuf, 1, sizeof readBuf, in);
    fclose(in);
    if (n == 0) return false;
    FILE* out = fopen(to, "wb");
    if (!out) return false;
    size_t w = fwrite(readBuf, 1, n, out);
    return fclose(out) == 0 && w == n;
}

int saveSlotCopy(int kind, int from) {
    if (from <= 0) return 0;
    char src[140], dst[128], dtmp[140];
    idFile(kind, from, "", src, sizeof src);
    if (readSlotFile(src) != 1) idFile(kind, from, ".tmp", src, sizeof src);   // use the good copy
    int to = saveSlotNewId(kind);
    idFile(kind, to, "", dst, sizeof dst);
    idFile(kind, to, ".tmp", dtmp, sizeof dtmp);
    if (kind == SAVE_COOP) {                    // its guests' miners first: the save only shows up once all of it is there
        removeGuests(to);
        int n = listGuests(from);
        for (int i = 0; i < n; i++) {
            char a[160], b[160];
            guestFile(from, guestNames[i], a, sizeof a);
            guestFile(to, guestNames[i], b, sizeof b);
            if (!copyFile(a, b)) { removeGuests(to); return 0; }
        }
    }
    // write to "to".tmp first, then swap it in, so a failed copy never leaves half a file
    if (!copyFile(src, dtmp) || rename(dtmp, dst) != 0) {
        remove(dtmp);
        if (kind == SAVE_COOP) removeGuests(to);
        return 0;
    }
    return to;
}
