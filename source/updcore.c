// Miner's Haven 3D - in-game updates: GitHub releases, download, checks (see updcore.h).
#include "updcore.h"
#include <curl/curl.h>
#include <jansson.h>
#include <mbedtls/sha256.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifndef UPD_API_URL                     // (tools/update_test.c points these at a PC test server)
#define UPD_API_URL "https://api.github.com/repos/ZeusLma00/Miners-Haven/releases?per_page=10"
#define UPD_PROTOCOLS "https"
#define UPD_URL_START "https://github.com/"
#endif
#define UPD_ASSET_START "MinersHaven3D"  // the release build; the debug build's name starts with 3DMH
#define UPD_MAX_JSON (1024 * 1024)
#define UPD_MIN_CIA  (64 * 1024)
#define UPD_MAX_CIA  (24 * 1024 * 1024)

extern const char CACERTS_PEM[];        // cacerts.c
extern const unsigned CACERTS_PEM_SIZE;

// ---- versions ----
bool updParseVersion(const char* s, int ver[3]) {
    if (*s == 'v' || *s == 'V') s++;
    for (int i = 0; i < 3; i++) {
        int v = 0, digits = 0;
        while (*s >= '0' && *s <= '9' && digits < 4) { v = v * 10 + (*s++ - '0'); digits++; }
        if (!digits || *s++ != (i < 2 ? '.' : 0)) return false;
        ver[i] = v;
    }
    return true;
}
int updCompare(const int a[3], const int b[3]) {
    for (int i = 0; i < 3; i++) if (a[i] != b[i]) return a[i] < b[i] ? -1 : 1;
    return 0;
}

// ---- the release list ----
static bool parseSha256(const char* s, uint8_t out[32]) {      // "sha256:" + 64 hex digits
    if (!s || strncmp(s, "sha256:", 7) != 0 || strlen(s + 7) != 64) return false;
    s += 7;
    for (int i = 0; i < 64; i++) {
        char c = s[i];
        int v = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
        if (v < 0) return false;
        out[i / 2] = (uint8_t)(i % 2 ? out[i / 2] | v : v << 4);
    }
    return true;
}

static bool readAsset(json_t* rel, UpdRelease* r) {
    size_t i; json_t* a;
    json_array_foreach(json_object_get(rel, "assets"), i, a) {
        const char* name = json_string_value(json_object_get(a, "name"));
        const char* url = json_string_value(json_object_get(a, "browser_download_url"));
        json_int_t size = json_integer_value(json_object_get(a, "size"));
        size_t n = name ? strlen(name) : 0;
        if (n < 4 || strncmp(name, UPD_ASSET_START, strlen(UPD_ASSET_START)) != 0 || strcmp(name + n - 4, ".cia") != 0) continue;
        if (!url || strncmp(url, UPD_URL_START, strlen(UPD_URL_START)) != 0 || strlen(url) >= sizeof r->url) continue;
        if (size < UPD_MIN_CIA || size > UPD_MAX_CIA) continue;
        if (!parseSha256(json_string_value(json_object_get(a, "digest")), r->sha256)) continue;
        strcpy(r->url, url);
        r->size = (uint32_t)size;
        return true;
    }
    return false;
}

static void copyNotes(json_t* rel, char out[UPD_NOTES]) {
    const char* b = json_string_value(json_object_get(rel, "body"));
    snprintf(out, UPD_NOTES, "%s", b ? b : "");
}

UpdError updPickRelease(const char* json, size_t len, const int cur[3], UpdRelease* out, char* mine) {
    mine[0] = 0;
    json_t* root = json_loadb(json, len, 0, NULL);
    if (!json_is_array(root)) { json_decref(root); return UPE_SERVER; }
    bool found = false;
    size_t i; json_t* rel;
    json_array_foreach(root, i, rel) {
        UpdRelease r;
        const char* tag = json_string_value(json_object_get(rel, "tag_name"));
        if (json_is_true(json_object_get(rel, "draft")) || json_is_true(json_object_get(rel, "prerelease"))) continue;
        if (!tag || !updParseVersion(tag, r.ver)) continue;
        if (updCompare(r.ver, cur) == 0) copyNotes(rel, mine);
#ifdef UPD_TEST
        if (r.ver[1] == 8 && r.ver[2] == 0) copyNotes(rel, mine);      // the test build has no release: show V1.8.0's
#endif
        if (updCompare(r.ver, found ? out->ver : cur) <= 0 || !readAsset(rel, &r)) continue;
        copyNotes(rel, r.notes);
        *out = r;
        found = true;
    }
    json_decref(root);
    return found ? UPE_OK : UPE_NONE;
}

// ---- loading ----
typedef struct {
    uint8_t* data;
    size_t   got, cap, max;             // cap grows up to max
    uint32_t total;
    bool     overflow, noMemory;
    UpdProgress progress;
} Load;

static size_t onData(char* p, size_t sz, size_t n, void* user) {
    Load* l = user;
    n *= sz;
    if (n > l->max - l->got) { l->overflow = true; return 0; }
    if (l->got + n > l->cap) {
        size_t cap = l->cap ? l->cap * 2 : 32 * 1024;
        while (cap < l->got + n) cap *= 2;
        if (cap > l->max) cap = l->max;
        uint8_t* d = realloc(l->data, cap);
        if (!d) { l->noMemory = true; return 0; }
        l->data = d; l->cap = cap;
    }
    memcpy(l->data + l->got, p, n);
    l->got += n;
    return n;
}
static int onProgress(void* user, curl_off_t dt, curl_off_t dn, curl_off_t ut, curl_off_t un) {
    (void)dt; (void)dn; (void)ut; (void)un;
    Load* l = user;
    return l->progress && l->progress((uint32_t)l->got, l->total);
}

// Loads url into l. l->max (and l->data / l->cap, if already there) are set by the caller
static UpdError load(const char* url, Load* l, long maxSeconds) {
    CURL* c = curl_easy_init();
    if (!c) return UPE_MEMORY;
    struct curl_blob ca = { (void*)CACERTS_PEM, CACERTS_PEM_SIZE, CURL_BLOB_NOCOPY };
    curl_easy_setopt(c, CURLOPT_URL, url);
    curl_easy_setopt(c, CURLOPT_USERAGENT, "MinersHaven3D");         // GitHub refuses requests without one
    curl_easy_setopt(c, CURLOPT_PROTOCOLS_STR, UPD_PROTOCOLS);
    curl_easy_setopt(c, CURLOPT_REDIR_PROTOCOLS_STR, UPD_PROTOCOLS);
    curl_easy_setopt(c, CURLOPT_FOLLOWLOCATION, 1L);                 // the file itself is on another GitHub host
    curl_easy_setopt(c, CURLOPT_MAXREDIRS, 5L);
    curl_easy_setopt(c, CURLOPT_FAILONERROR, 1L);
    curl_easy_setopt(c, CURLOPT_NOSIGNAL, 1L);
    curl_easy_setopt(c, CURLOPT_CAINFO_BLOB, &ca);                   // trust these and nothing else
    curl_easy_setopt(c, CURLOPT_CAINFO, NULL);
    curl_easy_setopt(c, CURLOPT_CAPATH, NULL);
    curl_easy_setopt(c, CURLOPT_CONNECTTIMEOUT, 15L);
    curl_easy_setopt(c, CURLOPT_LOW_SPEED_LIMIT, 64L);               // under 64 bytes/s for 20 s: it's dead
    curl_easy_setopt(c, CURLOPT_LOW_SPEED_TIME, 20L);
    curl_easy_setopt(c, CURLOPT_TIMEOUT, maxSeconds);
    curl_easy_setopt(c, CURLOPT_BUFFERSIZE, 64L * 1024);
    curl_easy_setopt(c, CURLOPT_WRITEFUNCTION, onData);
    curl_easy_setopt(c, CURLOPT_WRITEDATA, l);
    curl_easy_setopt(c, CURLOPT_NOPROGRESS, 0L);
    curl_easy_setopt(c, CURLOPT_XFERINFOFUNCTION, onProgress);
    curl_easy_setopt(c, CURLOPT_XFERINFODATA, l);
    CURLcode r = curl_easy_perform(c);
    curl_easy_cleanup(c);
    if (l->overflow) return UPE_BADFILE;
    if (l->noMemory) return UPE_MEMORY;
    switch (r) {
    case CURLE_OK:                       return UPE_OK;
    case CURLE_ABORTED_BY_CALLBACK:      return UPE_CANCELLED;
    case CURLE_OUT_OF_MEMORY:            return UPE_MEMORY;
    case CURLE_PEER_FAILED_VERIFICATION: return UPE_SECURE;
    case CURLE_HTTP_RETURNED_ERROR:      return UPE_SERVER;
    default:                             return l->got ? UPE_CUTOFF : UPE_OFFLINE;
    }
}

UpdError updCheck(const int cur[3], UpdRelease* out, char* mine, UpdProgress progress) {
    mine[0] = 0;
    Load l = { .max = UPD_MAX_JSON, .progress = progress };
    UpdError e = load(UPD_API_URL, &l, 60);
    if (e == UPE_OK) e = l.got ? updPickRelease((const char*)l.data, l.got, cur, out, mine) : UPE_SERVER;
    free(l.data);
    return e;
}

// ---- the .cia ----
static uint32_t le32(const uint8_t* p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }
static uint32_t align64(uint32_t v) { return (v + 63) & ~63u; }

// Where the TMD starts (0 = not a .cia). It has a 0x140-byte RSA-2048 signature,
// then the title id at +0x4C and the version at +0x9C.
static uint32_t findTmd(const uint8_t* cia, uint32_t size) {
    uint32_t head = le32(cia), certs = le32(cia + 8), tik = le32(cia + 12), tmdSize = le32(cia + 16);
    if (head != 0x2020 || certs > 0x10000 || tik > 0x10000 || tmdSize < 0x140 + 0xC4) return 0;
    uint32_t at = align64(head) + align64(certs) + align64(tik);
    if (at > size || tmdSize > size - at) return 0;
    const uint8_t* tmd = cia + at;
    return tmd[0] == 0 && tmd[1] == 1 && tmd[2] == 0 && tmd[3] == 4 ? at : 0;
}
int updCiaVersion(const uint8_t* cia) {             // major 6 bits, minor 6, micro 4
    const uint8_t* v = cia + findTmd(cia, UPD_MAX_CIA) + 0x140 + 0x9C;
    return v[0] << 8 | v[1];
}

// Right checksum, really a .cia, really this game, really that version. Anything else is never installed.
UpdError updCheckCia(const uint8_t* cia, uint32_t size, const UpdRelease* rel, uint64_t titleId) {
    uint8_t sum[32];
    if (size != rel->size || size < UPD_MIN_CIA) return UPE_BADFILE;
    if (mbedtls_sha256_ret(cia, size, sum, 0) != 0 || memcmp(sum, rel->sha256, 32) != 0) return UPE_BADFILE;
    uint32_t at = findTmd(cia, size);
    if (!at) return UPE_BADFILE;
    uint64_t id = 0;
    for (int i = 0; i < 8; i++) id = id << 8 | cia[at + 0x140 + 0x4C + i];
    if (titleId && id != titleId) return UPE_BADFILE;
    int minor = rel->ver[1];
#ifdef UPD_TEST
    minor = 0;                  // V1.8.0 and older were packed without their middle number (see TITLE_VER in the Makefile)
#endif
    return updCiaVersion(cia) == (rel->ver[0] << 10 | minor << 4 | rel->ver[2]) ? UPE_OK : UPE_BADFILE;
}

UpdError updDownload(const UpdRelease* rel, uint64_t titleId, uint8_t** out, UpdProgress progress) {
    *out = NULL;
    Load l = { .max = rel->size, .cap = rel->size, .total = rel->size, .progress = progress };
    l.data = malloc(rel->size);
    if (!l.data) return UPE_MEMORY;
    UpdError e = load(rel->url, &l, 1800);
    if (e == UPE_OK && l.got < rel->size) e = UPE_CUTOFF;
    if (e == UPE_OK) e = updCheckCia(l.data, (uint32_t)l.got, rel, titleId);
    if (e == UPE_OK) *out = l.data;
    else free(l.data);
    return e;
}
