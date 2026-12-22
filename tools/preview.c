// Builds on a PC: renders every sound effect and ~70s of each song (one song at a time, no rotation) to .wav files.
//   gcc -O2 -Isource tools/preview.c source/sound.c -lm -o preview && ./preview outdir
#include "sound.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void writeWav(const char* path, const int16_t* d, int n) {
    FILE* f = fopen(path, "wb");
    if (!f) { perror(path); return; }
    int rate = SND_RATE, bytes = n * 2;
    int hdr32[] = { 36 + bytes, 0, 16, 0, rate, rate * 2, 0, bytes };
    fwrite("RIFF", 1, 4, f); fwrite(&hdr32[0], 4, 1, f); fwrite("WAVEfmt ", 1, 8, f);
    fwrite(&hdr32[2], 4, 1, f);
    short fmt[2] = { 1, 1 }; fwrite(fmt, 2, 2, f);
    fwrite(&hdr32[4], 4, 1, f); fwrite(&hdr32[5], 4, 1, f);
    short ba[2] = { 2, 16 }; fwrite(ba, 2, 2, f);
    fwrite("data", 1, 4, f); fwrite(&hdr32[7], 4, 1, f);
    fwrite(d, 2, n, f); fclose(f);
    int peak = 0; for (int i = 0; i < n; i++) { int a = abs(d[i]); if (a > peak) peak = a; }
    printf("%-40s %6.2fs peak %5d%s\n", path, n / (double)SND_RATE, peak, peak >= 30000 ? "  CLIPPING" : "");
}

int main(int argc, char** argv) {
    const char* dir = argc > 1 ? argv[1] : ".";
    static const char* sfxNames[NUM_SFX] = { "mine1", "mine2", "mine3", "break", "sell", "potion", "portal",
                                                 "shop_open", "alchemist_open", "cursor", "tab", "buy", "deny",
                                                 "intro_strike", "intro_shatter", "intro_letter", "intro_logo", "intro_shine", "title_start",
                                                 "break_stone2", "break_stone3", "break_metal1", "break_metal2", "break_metal3",
                                                 "break_gem1", "break_gem2", "break_gem3", "break_ice1", "break_ice2", "break_ice3",
                                                 "break_fungal1", "break_fungal2", "break_fungal3",
                                                 "break_cosmic1", "break_cosmic2", "break_cosmic3",
                                                 "intro_3d", "boss_start", "boss_tick", "boss_timeup", "gong", "game_start" };
    char path[512];
    for (int i = 0; i < NUM_SFX; i++) {
        int n = sfx_length(i);
        int16_t* b = calloc(n, 2);
        sfx_render(i, b);
        snprintf(path, sizeof path, "%s/sfx_%s.wav", dir, sfxNames[i]);
        writeWav(path, b, n);
        free(b);
    }
    // The first seconds of the game as you hear them: the title intro's sounds at the frames title.c plays them
    static const struct { int frame, id; } INTRO[] = { { 1, SFX_GAME_START }, { 30, SFX_INTRO_STRIKE }, { 62, SFX_INTRO_STRIKE }, { 94, SFX_INTRO_STRIKE },
        { 122, SFX_INTRO_SHATTER }, { 158, SFX_INTRO_LETTER }, { 166, SFX_INTRO_LETTER }, { 174, SFX_INTRO_LETTER }, { 182, SFX_INTRO_LETTER }, { 190, SFX_INTRO_LETTER },
        { 198, SFX_INTRO_LETTER }, { 206, SFX_INTRO_LOGO }, { 212, SFX_INTRO_3D }, { 238, SFX_INTRO_SHINE } };
    {
        int n = SND_RATE * 8;
        int32_t* mix = calloc(n, 4);
        int16_t* b = calloc(n, 2);
        for (unsigned k = 0; k < sizeof INTRO / sizeof INTRO[0]; k++) {
            sfx_render(INTRO[k].id, b);
            int at = INTRO[k].frame * SND_RATE / 60;
            for (int i = 0; i < sfx_length(INTRO[k].id) && at + i < n; i++) mix[at + i] += b[i];
        }
        int m0 = 236 * SND_RATE / 60;                       // T_MUSIC
        music_init(); music_play_song(SONG_TITLE); music_render(b, n - m0);
        for (int i = m0; i < n; i++) mix[i] += b[i - m0] * 55 / 100;
        for (int i = 0; i < n; i++) b[i] = mix[i] > 32767 ? 32767 : mix[i] < -32768 ? -32768 : mix[i];
        snprintf(path, sizeof path, "%s/title_intro.wav", dir);
        writeWav(path, b, n);
        free(mix); free(b);
    }
    static const char* musNames[NUM_SONGS] = { "haven", "rebirth_room", "rebirth_cave1",
                                                "lantern_walk", "deep_shaft", "crystal_hollow",
                                                "miners_march", "sunny_seam", "ember_descent", "crimson_pulse", "bloodstone_march", "void_whisper", "shadow_run", "frozen_echoes", "glacier_heart", "aurora_drift", "snowblind", "permafrost", "icicle_chimes", "spore_bloom", "glowcap_groove", "toxic_tunnels", "mushroom_grove", "mycelium", "lichen_lullaby", "starfall", "celestial_forge", "comet_trail", "astral_gate", "nebula", "final_floor", "title_into_the_haven" };
    for (int m = 0; m < NUM_SONGS; m++) {
        music_init();
        music_play_song(m);
        int n = SND_RATE * 70;
        int16_t* b = calloc(n, 2);
        for (int i = 0; i < n; i += 1024) music_render(b + i, n - i < 1024 ? n - i : 1024);
        snprintf(path, sizeof path, "%s/music_%s.wav", dir, musNames[m]);
        writeWav(path, b, n);
        free(b);
    }
    return 0;
}
