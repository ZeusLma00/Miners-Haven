// The opening intro's sound on a PC: sound.c's effects and the title song at intro3d.h's frames -> a .wav
#include "sound.h"
#include "intro3d.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
static float* mix; static int total;
static void sfx(int id, float frame, float vol) {
    int n = sfx_length(id); int16_t* b = malloc(n * 2); sfx_render(id, b);
    int at = (int)(frame / 60.0f * SND_RATE);
    for (int i = 0; i < n; i++) if (at + i >= 0 && at + i < total) mix[at + i] += b[i] / 32768.0f * vol;
    free(b);
}
int main(int ac, char** av) {
    int frames = atoi(av[2]); float mv = atof(av[3]);
    total = frames * (SND_RATE / 60.0f); mix = calloc(total, sizeof *mix);
    sfx(SFX_INTRO_CAVE, 4, 1);
    sfx(SFX_INTRO_STRIKE, I3_HIT1, 0.80f); sfx(SFX_INTRO_STRIKE, I3_HIT2, 0.95f); sfx(SFX_INTRO_STRIKE, I3_HIT3, 1);
    sfx(SFX_INTRO_SHATTER, I3_HIT3, 0.75f); sfx(SFX_GEM_PERFECT, I3_HIT3 + 9, 0.75f);
    sfx(SFX_INTRO_CART, I3_RIDE - 2, 1);
    sfx(SFX_INTRO_CRASH, I3_STOP, 0.9f); sfx(SFX_INTRO_LAND, I3_LAND, 1);
    for (int i = 0; i < 7; i++) sfx(SFX_INTRO_LETTER, I3_LETTERS + i * I3_LETTER_GAP, 1);
    sfx(SFX_INTRO_LOGO, I3_HAVEN, 0.72f); sfx(SFX_INTRO_3D, I3_3D - 14, 0.72f); sfx(SFX_INTRO_SHINE, I3_SHINE, 0.9f);
    sfx(SFX_TAB, I3_DONE - 2, 1);
    int at = I3_OUT * SND_RATE / 60, n = total - at; int16_t* m = malloc(n * 2);
    music_init(); music_set(MUS_TITLE); music_render(m, n);
    float pk = 0, tail = SND_RATE * 1.0f;
    for (int i = 0; i < n; i++) mix[at + i] += m[i] / 32768.0f * mv;
    int16_t* o = malloc(total * 2);
    for (int i = 0; i < total; i++) { float x = mix[i] * 1.25f; if (fabsf(x) > pk) pk = fabsf(x); if (total - i < tail) x *= (total - i) / tail; if (fabsf(x) > 0.8f) x = copysignf(0.8f + 0.2f * tanhf((fabsf(x) - 0.8f) / 0.2f), x); o[i] = (int16_t)(x * 32767); }
    FILE* f = fopen(av[1], "wb"); unsigned r = SND_RATE, d = total * 2, z = 36 + d, k = 16, br = r * 2; unsigned short a[2] = { 1, 1 }, c[2] = { 2, 16 };
    fwrite("RIFF", 1, 4, f); fwrite(&z, 4, 1, f); fwrite("WAVEfmt ", 1, 8, f); fwrite(&k, 4, 1, f); fwrite(a, 2, 2, f); fwrite(&r, 4, 1, f); fwrite(&br, 4, 1, f); fwrite(c, 2, 2, f); fwrite("data", 1, 4, f); fwrite(&d, 4, 1, f); fwrite(o, 2, total, f); fclose(f);
    printf("peak before limit %.2f\n", pk); return 0;
}
