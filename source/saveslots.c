// Miner's Haven 3D beta - save slots (see saveslots.h).
#include "saveslots.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#define SLOT_HEADER  "MHVN-SAVE"            // first line of every text save (main.c SAVE_HEADER)
#define CFG_PATH     SAVE_DIR "/slots.cfg"
#ifndef LEGACY_PATH
#define LEGACY_PATH  "sdmc:/3ds/MinersHaven3D.sav"
#endif   // the beta's single save before slots

static int  active;
static char pathBuf[96];
static bool coopMode;              // playing the co-op game (its own file)

static void slotFile(int slot, const char* suffix, char* out, size_t n) {
    snprintf(out, n, "%s/slot%d.sav%s", SAVE_DIR, slot + 1, suffix);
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
    fprintf(f, "last=%d\n", active + 1);
    fclose(f);
}

void saveSlotsInit(void) {
#ifndef SLOTS_HOST_TEST
    mkdir("sdmc:/3ds", 0777);
#endif
    mkdir(SAVE_DIR, 0777);
    active = 0;
    FILE* f = fopen(CFG_PATH, "rb");
    if (f) {
        int n = 0;
        if (fscanf(f, "last=%d", &n) == 1 && n >= 1 && n <= SAVE_SLOTS) active = n - 1;
        fclose(f);
    }
    // A save from before slots existed becomes slot 1 (only if slot 1 is empty)
    char s1[96];
    slotFile(0, "", s1, sizeof s1);
    if (!exists(s1) && exists(LEGACY_PATH)) rename(LEGACY_PATH, s1);
    slotFile(active, "", pathBuf, sizeof pathBuf);
}

int saveSlotActive(void) { return active; }

void saveSlotSelect(int slot) {
    if (slot < 0 || slot >= SAVE_SLOTS) slot = 0;
    coopMode = false;
    active = slot;
    slotFile(active, "", pathBuf, sizeof pathBuf);
    writeCfg();
}

// Co-op has its own game file, so a co-op session never touches slots 1-3
void saveSlotSelectCoop(void) {
    coopMode = true;
    snprintf(pathBuf, sizeof pathBuf, "%s/coop.sav", SAVE_DIR);
}
bool saveSlotIsCoop(void) { return coopMode; }

const char* saveSlotPath(void) {
    if (!pathBuf[0]) slotFile(active, "", pathBuf, sizeof pathBuf);
    return pathBuf;
}

// ---- Reading a summary. Same checksum as main.c's textChecksum().
static unsigned textChecksum(const char* p, int n) {
    unsigned sum = 0x1234ABCDu;
    for (int i = 0; i < n; i++) sum = (sum << 5) + (sum >> 27) + (unsigned char)p[i];
    return sum;
}

static char  readBuf[65536];

// Reads one file; 0 = missing, 1 = good, -1 = there but damaged
static int readSlotFile(const char* path) {
    FILE* f = fopen(path, "rb");
    if (!f) return 0;
    size_t n = fread(readBuf, 1, sizeof readBuf - 1, f);
    fclose(f);
    readBuf[n] = '\0';
    if (n == 0 || strncmp(readBuf, SLOT_HEADER, strlen(SLOT_HEADER)) != 0) return -1;
    char* end = NULL;
    for (char* p = strstr(readBuf, "\nend="); p; p = strstr(p + 1, "\nend=")) end = p;
    if (!end) return -1;
    unsigned long want = strtoul(end + 5, NULL, 10);
    return textChecksum(readBuf, (int)(end + 1 - readBuf)) == (unsigned)want ? 1 : -1;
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

void saveSlotScan(int slot, SlotSummary* out) {
    memset(out, 0, sizeof *out);
    char p[96], tmp[96];
    slotFile(slot, "", p, sizeof p);
    slotFile(slot, ".tmp", tmp, sizeof tmp);
    int r = readSlotFile(p);
    if (r != 1) {                       // main.c falls back to the .tmp copy too
        int r2 = readSlotFile(tmp);
        if (r2 == 1) r = 1;
        else if (r == 0) r = r2;
    }
    if (r == 0) return;
    out->used = true;
    if (r < 0) { out->damaged = true; return; }
    const char* cv = findKey("curCave");
    if (cv) {
        int i = 0;
        while (cv[i] && cv[i] != '\n' && cv[i] != '\r' && i < (int)sizeof out->cave - 1) { out->cave[i] = cv[i]; i++; }
        out->cave[i] = '\0';
    }
    out->floor      = (int)keyInt("floorNum", 1);
    out->money      = keyInt("money", 0);
    out->rebirths   = (int)keyInt("rebirths", 0);
    out->playFrames = keyInt("stat.playFrames", 0);
    out->savedAt    = keyInt("savedAt", 0);
    for (int i = 0; i < 4; i++) {
        char k[16];
        snprintf(k, sizeof k, "look.%d", i);
        out->look[i] = (int)keyInt(k, 0);
        if (out->look[i] < 0) out->look[i] = 0;
    }
}

bool saveSlotDelete(int slot) {
    if (slot < 0 || slot >= SAVE_SLOTS) return false;
    char p[96];
    slotFile(slot, ".tmp", p, sizeof p);         remove(p);
    slotFile(slot, ".v42-backup", p, sizeof p);  remove(p);
    slotFile(slot, "", p, sizeof p);             remove(p);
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
    fclose(out);
    return w == n;
}

bool saveSlotCopy(int from, int to) {
    if (from < 0 || from >= SAVE_SLOTS || to < 0 || to >= SAVE_SLOTS || from == to) return false;
    char src[96], dst[96], dtmp[96];
    slotFile(from, "", src, sizeof src);
    if (readSlotFile(src) != 1) slotFile(from, ".tmp", src, sizeof src);   // use the good copy
    slotFile(to, "", dst, sizeof dst);
    slotFile(to, ".tmp", dtmp, sizeof dtmp);
    // write to "to".tmp first, then swap it in, so a failed copy never leaves half a file
    if (!copyFile(src, dtmp)) return false;
    remove(dst);
    if (rename(dtmp, dst) != 0) return false;
    return true;
}
