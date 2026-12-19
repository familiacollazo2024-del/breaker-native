#ifndef BN_MUSIC_H
#define BN_MUSIC_H

/* The original's music player: MUS_INICIA (8D0A), MUS_TICK (8CA7),
 * MUS_PROX_NOTA (8A83) and MUS_EFEITOS (8B74).
 *
 * Three voices on the PSG. Per 50 Hz frame MUS_TICK runs the effects on every
 * active voice and, every MUS_TEMPO frames, advances one step. A note lasts
 * (duration + 1) steps.
 *
 * Data, all inside bn_music_rom with the original's own addresses:
 *   sequence     16-bit pattern addresses; high byte #00 restarts, #01 ends
 *   pattern      pairs (note, control), terminated by note 0
 *   control      bits 0-4 duration, bits 5-7 instrument
 *   instrument   8 bytes: [0] bits 4-7 glissando step, [1] the mixer bits to
 *                set for this note (#07 noise, #38 tone, #00 both),
 *                [2] volume attack step (#0F starts at full and decays),
 *                [3] frames to wait between decay steps, [4][5] unused,
 *                [6] arpeggio, [7] effects
 *   effects      bit 0 alternate octave, 1 one semitone down every frame,
 *                2 blink the noise bit, 3 blink the tone bit, 4 glissando
 *                upward, 5 invert the channel's mixer bits after 4 frames
 *
 * This is the platform-free half: it keeps each voice's period, volume and
 * mixer state, and the Amiga side turns those into Paula channels. */

#include <stdint.h>

#define BN_MUSIC_VOICES 3u

typedef struct BN_MusicVoice {
    uint8_t  gliss_step;     /* +00 */
    uint8_t  duration;       /* +01 steps left on this note */
    uint8_t  note_mixer;     /* +02 the mixer bits this note sets */
    uint8_t  env_phase;      /* +03 0 rising, 1 falling */
    uint8_t  env_wait;       /* +04 */
    uint8_t  effects;        /* +05 */
    uint8_t  octave_flip;    /* +06 */
    uint8_t  env_attack;     /* +07 */
    uint8_t  env_decay_wait; /* +08 */
    uint8_t  note;           /* +09 */
    uint8_t  seq_pos;        /* +0A */
    uint16_t seq_ptr;        /* +0B/+0C */
    uint8_t  chan_bit;       /* +0D 1, 2 or 4 */
    uint8_t  pat_pos;        /* +0E */
    uint8_t  mixer_flip;     /* +0F counts down to the mixer inversion */
    uint8_t  arpeggio;       /* +10 */
    uint16_t period;         /* +11/+12 PSG tone period */
    uint8_t  arp_index;      /* +13 */
    uint8_t  mixer_bits;     /* +17 this voice's bits in register 7 */
    uint8_t  mixer_mask;     /* +18 */
    uint8_t  volume;         /* +1A 0..15 */
    uint16_t inst_ptr;       /* +1B/+1C */
} BN_MusicVoice;

typedef struct BN_Music {
    BN_MusicVoice voice[BN_MUSIC_VOICES];
    uint8_t  channels;   /* MUS_CANAIS, 0 = stopped */
    uint8_t  tempo;      /* MUS_TEMPO  */
    uint8_t  count;      /* MUS_CONTA  */
    uint8_t  mixer;      /* MUS_MIXER, PSG register 7 */
    uint16_t arpeggio;   /* MUS_ARPEJO */
} BN_Music;

void bn_music_init(BN_Music *m);

/* MUS_INICIA. song is BN_MUSIC_TITLE or BN_MUSIC_GAME. */
void bn_music_start(BN_Music *m, uint16_t song, uint8_t tempo, uint8_t channels);

/* MUS_SILENCIO plus MUS_CANAIS = 0. */
void bn_music_stop(BN_Music *m);

/* MUS_TICK, once per frame. */
void bn_music_tick(BN_Music *m);

uint8_t  bn_music_playing(const BN_Music *m);
/* Per voice, for the sound hardware. */
uint8_t  bn_music_voice_on(const BN_Music *m, uint8_t v);
uint16_t bn_music_voice_period(const BN_Music *m, uint8_t v);
uint8_t  bn_music_voice_volume(const BN_Music *m, uint8_t v);
uint8_t  bn_music_voice_tone(const BN_Music *m, uint8_t v);
uint8_t  bn_music_voice_noise(const BN_Music *m, uint8_t v);

#endif
