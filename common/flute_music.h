
#ifndef _FLUTE_MUSIC_H_
#define _FLUTE_MUSIC_H_

#include "dwr_types.h"

#define FLUTE_MUSIC_ADDRESS 0x4c9a
#define FLUTE_SONG_SIZE 71

void randomize_flute_song(dw_rom *rom);
/* randomized: the song at FLUTE_MUSIC_ADDRESS is a Randomize Flute Music song (personal, so passed in, not read from the flags). */
void speed_up_flute_song(dw_rom *rom, BOOL randomized);

#endif
