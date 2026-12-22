// Tests the in-game updater's checks (source/updcore.c) on a PC against a local
// server that behaves badly on purpose (tools/update_test.py starts it and runs this).
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static char apiUrl[256];
#define UPD_API_URL apiUrl
#define UPD_PROTOCOLS "http"
#define UPD_URL_START "http://127.0.0.1"
#include "../source/updcore.c"
#include <mbedtls/x509_crt.h>
#define GAME 0x000400000F4A3D00ULL
static const char* const N[] = { "OK", "NONE", "CANCELLED", "OFFLINE", "SECURE", "SERVER", "CUTOFF", "BADFILE", "MEMORY" };
static int bad;
static char mine[UPD_NOTES];
static void want(const char* what, int gotE, int e) {
    printf("%-4s %-44s %s\n", gotE == e ? "ok" : "FAIL", what, N[gotE]);
    bad += gotE != e;
}
static bool stopHalf(uint32_t g, uint32_t t) { return t && g > t / 2; }
int main(int argc, char** argv) {
    const char* base = argv[1]; (void)argc;
    setvbuf(stdout, NULL, _IOLBF, 0);
    int v[3];
    const int c180[3] = { 1, 8, 0 }, c179[3] = { 1, 7, 9 };
    want("version v1.8.10", updParseVersion("v1.8.10", v) && v[2] == 10 ? 0 : 7, 0);
    want("version junk", updParseVersion("1.8", v) || updParseVersion("tag", v) || updParseVersion("v1.8.1b", v) || updParseVersion("", v), 0);
    mbedtls_x509_crt ca; mbedtls_x509_crt_init(&ca);        // same mbedtls as the 3DS: does it read every certificate?
    int r = mbedtls_x509_crt_parse(&ca, (const unsigned char*)CACERTS_PEM, CACERTS_PEM_SIZE), n = 0;
    for (mbedtls_x509_crt* p = &ca; p; p = p->next) n++;
    printf("     %d certificates, result %d\n", n, r);
    want("certificates", r == 0 && n == 21 ? 0 : 7, 0);
    UpdRelease rel; uint8_t* cia;
    #define CHECK(path, cur) (snprintf(apiUrl, sizeof apiUrl, "%s/%s", base, path), updCheck(cur, &rel, mine, NULL))
    want("up to date", CHECK("list", c180), UPE_NONE);
    want("...with its own patch notes", strcmp(mine, "notes 1.8.0") ? 7 : 0, 0);
    want("older version sees V1.8.0", CHECK("list", c179), UPE_OK);
    want("...picked V1.8.0's release .cia", strstr(rel.url, "MinersHaven3D.V1.8.0.cia") && rel.ver[1] == 8 ? 0 : 7, 0);
    want("...and V1.8.0's patch notes, none of its own", strcmp(rel.notes, "notes 1.8.0") || mine[0] ? 7 : 0, 0);
    want("newest has no .cia / draft / prerelease", CHECK("odd", c179), UPE_NONE);
    want("page isn't a release list", CHECK("html", c179), UPE_SERVER);
    want("rate limited (403)", CHECK("403", c179), UPE_SERVER);
    want("empty answer", CHECK("empty", c179), UPE_SERVER);
    want("endless answer", CHECK("endless", c179), UPE_BADFILE);
    snprintf(apiUrl, sizeof apiUrl, "http://127.0.0.1:1/");
    want("offline", updCheck(c179, &rel, mine, NULL), UPE_OFFLINE);
    if (CHECK("list", c179) != UPE_OK) return 1;
    UpdRelease good = rel;
    want("good download", updDownload(&good, GAME, &cia, NULL), UPE_OK); free(cia);
    want("player cancels halfway", updDownload(&good, GAME, &cia, stopHalf), UPE_CANCELLED);
    want("different game's id", updDownload(&good, GAME + 0x100, &cia, NULL), UPE_BADFILE);
    rel = good; rel.ver[2] = 1;
    want("release says V1.8.1, file is V1.8.0", updDownload(&rel, GAME, &cia, NULL), UPE_BADFILE);
    rel = good; rel.ver[1] = 7;
    want("release says V1.7.0, file is V1.8.0", updDownload(&rel, GAME, &cia, NULL), UPE_BADFILE);
    static const char* const P[][2] = { { "cut", "6" }, { "short", "6" }, { "flip", "7" }, { "long", "7" }, { "404", "5" }, { "stall", "6" } };
    for (unsigned i = 0; i < sizeof P / sizeof P[0]; i++) {
        rel = good; snprintf(rel.url, sizeof rel.url, "%s/%s", base, P[i][0]);
        char what[64]; snprintf(what, sizeof what, "download: %s", P[i][0]);
        want(what, updDownload(&rel, GAME, &cia, NULL), atoi(P[i][1]));
        if (cia) { puts("FAIL returned a file"); bad++; }
    }
    // a .cia whose checksum is "right" but whose insides are nonsense must not crash the reader
    uint8_t* z = malloc(good.size);
    for (int k = 0; k < 300; k++) {
        for (uint32_t i = 0; i < good.size; i += k < 3 ? 1 : 997) z[i] = rand();
        if (k % 2) { memset(z, 0, 64); z[0] = 0x20; z[1] = 0x20; z[8] = rand(); z[9] = rand(); z[12] = rand(); z[13] = rand(); z[16] = rand(); z[17] = rand(); z[18] = rand(); }
        rel = good; mbedtls_sha256_ret(z, good.size, rel.sha256, 0);
        if (updCheckCia(z, good.size, &rel, GAME) != UPE_BADFILE) { puts("FAIL junk accepted"); bad++; }
    }
    free(z); mbedtls_x509_crt_free(&ca);
    puts(bad ? "SOME FAILED" : "all passed");
    return bad != 0;
}
