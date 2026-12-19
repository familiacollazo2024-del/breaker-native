#ifndef BN_MUSIC_DATA_H
#define BN_MUSIC_DATA_H

/* The original's music data, kept whole with its own addresses.
 * Regenerate with tools/gen_music_data.py. */

#include <stdint.h>

#define BN_MUSIC_ROM_BASE 0x8D00u
#define BN_MUSIC_ROM_SIZE 0x03C0u

/* The two song headers: three sequence pointers, three instrument-table
 * pointers, then the arpeggio table. MUS_TOCA_TITULO (9259) plays the first
 * at tempo 4 on channels A B C; MUS_TOCA_JOGO (926C) plays the second at
 * tempo 3 on A and B only, leaving C to the sound effects on the MSX. */
#define BN_MUSIC_TITLE 0x8F8Eu
#define BN_MUSIC_GAME  0x9084u

#define BN_MUSIC_TITLE_TEMPO    4u
#define BN_MUSIC_TITLE_CHANNELS 7u
#define BN_MUSIC_GAME_TEMPO     3u
#define BN_MUSIC_GAME_CHANNELS  3u

extern const uint8_t bn_music_rom[BN_MUSIC_ROM_SIZE];

#endif
