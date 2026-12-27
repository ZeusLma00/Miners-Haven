// Writes the rebirth blast's sound to a .wav, with the star's swell mixed in at its frame like in the game.
//   gcc -O2 -Isource tools/blastsfx_preview.c source/blastsfx.c source/sound.c -lm -o /tmp/blastsfx && /tmp/blastsfx out.wav [blast|star]
#include "blastsfx.h"
#include "sound.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

int main(int argc, char** argv) {
    const char* what = argc > 2 ? argv[2] : "both";
    int n = (int)(BLAST_SECONDS * SND_RATE), ns = sfx_length(SFX_REBIRTH_STAR), at = REBIRTH_STAR_FRAME * SND_RATE / 60;
    int16_t *b = malloc(n * 2), *s = malloc(ns * 2);
    clock_t c = clock();
    blastRender(b, n);
    printf("blast %.0f ms", (clock() - c) * 1000.0 / CLOCKS_PER_SEC); c = clock();
    sfx_render(SFX_REBIRTH_STAR, s);
    printf(", star %.0f ms\n", (clock() - c) * 1000.0 / CLOCKS_PER_SEC);
    int len = n > at + ns ? n : at + ns;
    int16_t* o = calloc(len, 2);
    for (int i = 0; i < len; i++) {
        int v = (i < n && strcmp(what, "star") ? b[i] : 0) + (i >= at && i < at + ns && strcmp(what, "blast") ? s[i - at] : 0);
        o[i] = v > 32767 ? 32767 : v < -32768 ? -32768 : v;
    }
    FILE* f = fopen(argc > 1 ? argv[1] : "blast.wav", "wb");
    int bytes = len * 2, r = SND_RATE, br = r * 2, fmt = 16, all = 36 + bytes;
    short one = 1, two = 2, bits = 16;
    fwrite("RIFF", 1, 4, f); fwrite(&all, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f); fwrite(&fmt, 4, 1, f); fwrite(&one, 2, 1, f); fwrite(&one, 2, 1, f);
    fwrite(&r, 4, 1, f); fwrite(&br, 4, 1, f); fwrite(&two, 2, 1, f); fwrite(&bits, 2, 1, f); fwrite("data", 1, 4, f); fwrite(&bytes, 4, 1, f);
    fwrite(o, 2, len, f); fclose(f);
    return 0;
}
