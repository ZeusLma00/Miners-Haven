// Films title.c's bottom screen on a PC, the opening intro and the title after it (tools/intro3d_film.c has the top).
// intro3d_bottom out first last step raw world version line skip
#include "title.h"
#include "font.h"
#include "ui.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
extern unsigned char FB[240][400][3];
void hostClear(int, int, int);
static void no3d(int stage, float eye) { (void)stage; (void)eye; }
int main(int argc, char** argv) {
    int f0 = atoi(argv[2]), f1 = atoi(argv[3]), step = atoi(argv[4]), raw = atoi(argv[5]), world = argc > 6 ? atoi(argv[6]) : 0;
    fontInit(); uiInit();
    TitleInfo ti = { world, { 0, 0, 0 }, "", argc > 7 ? argv[7] : "" };
    snprintf(ti.line, sizeof ti.line, "%s", argc > 8 ? argv[8] : "Last played: Save 1 - Haven World");
    titleSetWorld3D(no3d);
    titleAllowSkip(argc > 9 && atoi(argv[9]));
    titleStart(&ti, true);
    titleEnableMenu(true);
    FILE* f = raw ? fopen(argv[1], "wb") : NULL;
    for (int t = 0; t <= f1; t++) {
        uiTick();
        if (t >= f0 && (t - f0) % step == 0) {
            hostClear(0, 0, 0);
            titleDrawBottom();
            static unsigned char out[240][320][3];
            for (int y = 0; y < 240; y++) memcpy(out[y], FB[y], sizeof out[y]);
            FILE* g = f;
            if (!raw) { char n[300]; snprintf(n, sizeof n, "%s_%04d.ppm", argv[1], t); g = fopen(n, "wb"); fprintf(g, "P6\n320 240\n255\n"); }
            fwrite(out, 1, sizeof out, g);
            if (!raw) fclose(g);
        }
        titleUpdate(false, false, NULL);
    }
    if (f) fclose(f);
    fflush(stdout); _exit(0);
}
