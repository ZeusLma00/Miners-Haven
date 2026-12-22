// Miner's Haven 3D - in-game updates, the part with no 3DS calls in it: ask
// GitHub which releases exist, download the .cia and check every byte of it.
// update.c does the screens and the installing. tools/update_test.c runs this
// file on a PC against broken downloads, wrong files and dead connections.
#ifndef UPDCORE_H
#define UPDCORE_H
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define UPD_NOTES 6001          // patchnotes.h NOTES_MAX + the ending 0

typedef struct {
    int      ver[3];            // V1.8.1 -> { 1, 8, 1 }
    char     url[512];          // the .cia on GitHub
    uint8_t  sha256[32];        // GitHub's own checksum of that file
    uint32_t size;              // bytes
    char     notes[UPD_NOTES];  // the release's text, for the patch notes screen
} UpdRelease;

typedef enum {
    UPE_OK,
    UPE_NONE,                   // no newer version
    UPE_CANCELLED,
    UPE_OFFLINE,                // couldn't reach GitHub
    UPE_SECURE,                 // the HTTPS certificate check failed (nearly always a wrong clock)
    UPE_SERVER,                 // GitHub answered with an error, or something unreadable
    UPE_CUTOFF,                 // the download stopped partway
    UPE_BADFILE,                // the checksum or the file's version / game id doesn't match
    UPE_MEMORY,
} UpdError;

// Called while loading; return true to stop. got / total in bytes (total 0 = unknown)
typedef bool (*UpdProgress)(uint32_t got, uint32_t total);

bool     updParseVersion(const char* s, int ver[3]);          // "v1.8.1", "V1.8.1" or "1.8.1", nothing else
int      updCompare(const int a[3], const int b[3]);          // < 0, 0, > 0
// Newest published release above cur that has a "MinersHaven3D....cia" in it
// mine (UPD_NOTES bytes) gets the text of the release you're already on, "" if there is none
UpdError updPickRelease(const char* json, size_t len, const int cur[3], UpdRelease* out, char* mine);
UpdError updCheck(const int cur[3], UpdRelease* out, char* mine, UpdProgress progress);
// The whole .cia into memory, checked against rel (*out: free() it). titleId 0 = don't check the game id
UpdError updDownload(const UpdRelease* rel, uint64_t titleId, uint8_t** out, UpdProgress progress);
UpdError updCheckCia(const uint8_t* cia, uint32_t size, const UpdRelease* rel, uint64_t titleId);

int      updCiaVersion(const uint8_t* cia);                    // the version packed in a checked .cia, as the 3DS counts it

#endif
