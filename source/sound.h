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
    SFX_SHOP_OPEN,                      // shop door bell
    SFX_ALCH_OPEN,                      // mystic chime swell (Alchemist)
    SFX_CURSOR,                         // soft blip when moving through menu items
    SFX_TAB,                            // two-note blip when switching tabs
    SFX_BUY,                            // coin + happy arpeggio when buying
    SFX_DENY,                           // low buzz: can't afford / can't do that
    SFX_INTRO_STRIKE,                   // title intro: heavy pickaxe blow on the rock wall
    SFX_INTRO_SHATTER,                  // title intro: the wall bursts, rocks tumble
    SFX_INTRO_LETTER,                   // title intro: a gold letter lands (clink)
    SFX_INTRO_LOGO,                     // title intro: HAVEN slams down + bright chord
    SFX_INTRO_SHINE,                    // title intro: shine sweeps across the logo
    SFX_TITLE_START,                    // title: A / START pressed
    // Block-break variants. Each material has 3 and one is picked at random,
    // so breaks don't all sound the same. (Stone's first variant is SFX_BREAK.)
    SFX_BREAK_STONE2, SFX_BREAK_STONE3, // rocky crumble
    SFX_BREAK_METAL1, SFX_BREAK_METAL2, SFX_BREAK_METAL3,   // ore chunk clanks loose
    SFX_BREAK_GEM1,   SFX_BREAK_GEM2,   SFX_BREAK_GEM3,     // glassy crack + shards
    SFX_BREAK_ICE1,   SFX_BREAK_ICE2,   SFX_BREAK_ICE3,     // crisp crack + tinkle (frost cave)
    SFX_BREAK_FUNGAL1, SFX_BREAK_FUNGAL2, SFX_BREAK_FUNGAL3, // squishy pop (fungal cave)
    SFX_BREAK_COSMIC1, SFX_BREAK_COSMIC2, SFX_BREAK_COSMIC3, // shimmering burst (celestial cave)
    SFX_INTRO_3D,                       // title intro (3D beta): the crystal "3D" zooms out of the screen and slams in
    // Boss fights (3D beta, Dec 7): the boss clock, the knock-back and the Boss Gong
    SFX_BOSS_START,                     // the clock starts: war drum + rising horn call
    SFX_BOSS_TICK,                      // the last 10 seconds: a wood-block tick each second
    SFX_BOSS_TIMEUP,                    // out of time: two heavy falling blows + rumble
    SFX_GONG,                           // the Boss Gong rung: deep bronze crash that hums out
    // The Gem Cutter (V1.8.3)
    SFX_GEM_START,                      // the wheel spins up
    SFX_GEM_CUT1, SFX_GEM_CUT2, SFX_GEM_CUT3,   // a clean stroke: each one rings a step higher
    SFX_GEM_CRACK,                      // a slip: a dull crack
    SFX_GEM_PERFECT,                    // the Perfect gem's chime
    // The opening intro in the 3D world (intro3d.c)
    SFX_INTRO_CAVE,                     // the dark: slow cave air, two drips
    SFX_INTRO_CART,                     // the ride out: wheels, rail joints, wind, all speeding up into the daylight
    SFX_INTRO_CRASH,                    // the cart hits the stop: iron, wood, the gold flying
    SFX_INTRO_LAND,                     // boots on the plaza
    SFX_REBIRTH_STAR,                   // the rebirth blast's star swells until all is white (REBIRTH_STAR_FRAME), and rings on as you're reborn
    NUM_SFX
};

#define REBIRTH_STAR_FRAME 64            // when it starts, in frames of the blast (room3d.c lights the star then); its peak is at main.c's FX_BLACK

// Number of samples sfx_render() writes for this effect.
int  sfx_length(int id);
// Fills out[0 .. sfx_length(id)-1] with mono 16-bit samples at SND_RATE.
void sfx_render(int id, int16_t* out);

// ---- Music (synthesized live, a little at a time) ----
// Areas: music_set() takes one of these. An area can have a playlist of
// several songs; the songs rotate (with a fade) every couple of minutes.
enum {
    MUS_NONE = -1,
    MUS_HAVEN,          // town + normal cave (rotates 6 songs)
    MUS_ROOM,           // rebirth portal room
    MUS_CAVE1,          // rebirth cave 1 (6 songs)
    MUS_CAVE2,          // rebirth cave 2, frost (6 songs)
    MUS_CAVE3,          // rebirth cave 3, fungal (6 songs)
    MUS_CAVE4,          // rebirth cave 4, celestial (6 songs)
    MUS_TITLE,          // title screen
    NUM_MUSIC
};

// Individual songs (used by music_play_song, e.g. for previews)
enum {
    SONG_HAVEN, SONG_ROOM, SONG_CAVE1,
    SONG_LANTERN,       // "Lantern Walk": warm and easygoing
    SONG_DEEP,          // "Deep Shaft": adventurous, minor key
    SONG_CRYSTAL,       // "Crystal Hollow": dreamy and sparkly
    SONG_MARCH,         // "Miner's March"
    SONG_SUNNY,         // "Sunny Seam"
    SONG_C1_EMBER,      // "Ember Descent"
    SONG_C1_PULSE,      // "Crimson Pulse"
    SONG_C1_BLOOD,      // "Bloodstone March"
    SONG_C1_WHISPER,    // "Void Whisper"
    SONG_C1_SHADOW,     // "Shadow Run"
    SONG_C2_ECHOES,     // "Frozen Echoes"
    SONG_C2_GLACIER,    // "Glacier Heart"
    SONG_C2_AURORA,     // "Aurora Drift"
    SONG_C2_SNOW,       // "Snowblind"
    SONG_C2_PERMA,      // "Permafrost"
    SONG_C2_CHIMES,     // "Icicle Chimes"
    SONG_C3_SPORE,      // "Spore Bloom"
    SONG_C3_GLOWCAP,    // "Glowcap Groove"
    SONG_C3_TOXIC,      // "Toxic Tunnels"
    SONG_C3_GROVE,      // "Mushroom Grove"
    SONG_C3_MYCEL,      // "Mycelium"
    SONG_C3_LICHEN,     // "Lichen Lullaby"
    SONG_C4_STARFALL,   // "Starfall"
    SONG_C4_FORGE,      // "Celestial Forge"
    SONG_C4_COMET,      // "Comet Trail"
    SONG_C4_GATE,       // "Astral Gate"
    SONG_C4_NEBULA,     // "Nebula"
    SONG_C4_FINAL,      // "Final Floor"
    SONG_TITLE,         // "Into the Haven": title screen
    NUM_SONGS
};

void music_init(void);
// Ask for an area's music. Switching fades the old song out and the new one in.
// MUS_NONE fades to silence.
void music_set(int area);
// Plays one song on loop with no rotation (for previews/testing).
void music_play_song(int song);
// Writes the next n mono samples of music.
void music_render(int16_t* out, int n);

#endif
