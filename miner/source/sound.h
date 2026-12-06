// Miner's Haven - synthesized sound effects and music.
// Pure C with no 3DS calls, so it can also be built on a PC to preview the sounds.
#ifndef SOUND_H
#define SOUND_H

#include <stdint.h>

#define SND_RATE 22050

// ---- Sound effects (rendered once into memory) ----
enum {
    SFX_MINE1, SFX_MINE2, SFX_MINE3,    // pickaxe hits (3 pitches so fast mining isn't monotonous)
    SFX_BREAK,                          // block crumbles
    SFX_SELL,                           // cha-ching
    SFX_POTION,                         // bubbling brew + sparkle
    SFX_PORTAL,                         // swirling warp
    NUM_SFX
};

// Number of samples sfx_render() writes for this effect.
int  sfx_length(int id);
// Fills out[0 .. sfx_length(id)-1] with mono 16-bit samples at SND_RATE.
void sfx_render(int id, int16_t* out);

// ---- Music (synthesized live, a little at a time) ----
enum {
    MUS_NONE = -1,
    MUS_HAVEN,          // town + normal cave
    MUS_ROOM,           // rebirth portal room
    MUS_CAVE1,          // rebirth cave 1
    NUM_MUSIC
};

void music_init(void);
// Ask for a track. Switching fades the old one out and the new one in.
// MUS_NONE fades to silence.
void music_set(int track);
// Writes the next n mono samples of music.
void music_render(int16_t* out, int n);

#endif
