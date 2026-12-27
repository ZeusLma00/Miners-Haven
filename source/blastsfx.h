// The rebirth blast's sound (also a beaten boss's). Made in layers, once, at launch: the air cracking, a burst that starts
// bright and sinks into a rumble, a thump, the fire's roar and crackle, stones coming down, all of it ringing in a stone hall.
// Made for the 3DS's own speakers: they play next to nothing under about 400 Hz, so the weight sits above that,
// in overtones, and the deep bass that only eats up loudness is cut.
// Plain C: tools/blastsfx_preview.c writes it to a .wav on a PC.
#pragma once
#include <stdint.h>

#define BLAST_SECONDS 4.4f
void blastRender(int16_t* out, int n);      // n samples at SND_RATE, mono
