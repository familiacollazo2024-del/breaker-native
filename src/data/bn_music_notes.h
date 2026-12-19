#ifndef BN_MUSIC_NOTES_H
#define BN_MUSIC_NOTES_H

/* TAB_NOTAS (#897E): the PSG tone period of each semitone, straight from the
 * original. Equal tempered, 96 semitones, note 0 = C0. Regenerate with
 * tools/gen_music_notes.py.
 *
 * To sound one on Paula, put the period through bn_audio_period_for(). */

#include <stdint.h>

#define BN_MUSIC_NOTE_COUNT 96u
#define BN_MUSIC_NOTE_A4    57u    /* 440 Hz with the PSG's 1.7897725 MHz */

extern const uint16_t bn_music_notes[BN_MUSIC_NOTE_COUNT];

#endif
