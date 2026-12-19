#ifndef BN_AUDIO_H
#define BN_AUDIO_H

/* The PSG voice on Paula.
 *
 * The MSX makes these effects with a square wave from the PSG's channel C,
 * so Paula plays a square wave from Chip RAM and the period follows SOM_FREQ.
 *
 * Channel budget. MUS_INICIA's own comment says it plainly: "título: tempo 4,
 * canais A B C; jogo: tempo 3, canais A B (o C fica para os efeitos
 * sonoros)". On the MSX the in-game music gives up a third of itself so the
 * effects have somewhere to sound. Paula has four channels, so here the
 * effects get one of their own and all three of the original's music voices
 * fit beside them - the game music can play with the three parts the title
 * music has.
 *
 * Since v0.58 the noise has a channel of its own as well, which fits
 * because the game music sounds only two voices. Where each one goes:
 *
 *     match  (voices A B)    A->0  B->1  noise->2  effects->3
 *     title  (voices A B C)  A->0  B->1  C->2      noise->3  (no effects)
 *
 * The noise channel follows the song's voice count, so it never lands on
 * a channel a voice is using. See update_music() for why it matters.
 *
 * The cost is stereo: a single Paula channel is on one side. Channel 3 is a
 * left-hand channel, so the effects come from the left until the music fills
 * the others. Change BN_AUDIO_SFX_CHANNEL to move them.
 *
 * Period conversion. The PSG tone period p gives 1789772.5 / (16 * p) Hz.
 * An 8-byte sample on Paula with period q gives 3546895 / (8 * q) Hz. Equal
 * frequencies mean q = p * 3546895 / (8 * 111860.8) = p * 3.9636, computed
 * as (p * 1015) >> 8 to keep the arithmetic in integers and off the 32-bit
 * divide helper VBCC does not have. Eight bytes rather than sixteen so that
 * the high end does not run into Paula's minimum period; across the periods
 * these effects actually use the frequency lands within 0.1%.
 *
 * A PSG period of 0 or 1 is ultrasonic and inaudible on the real machine -
 * which is how the original gets its "silêncio com prioridade" for the
 * player change, period 0 with no sweep. Those are played as silence rather
 * than clamped up into something you would hear. */

#include <stdint.h>
#include "bn_sound.h"
#include "bn_music.h"

/* Paula channels: 0 and 3 feed the left, 1 and 2 the right. */
#define BN_AUDIO_SFX_CHANNEL   3u
#define BN_AUDIO_MUSIC_CHAN_A  0u   /* reserved for MUS_* - not used yet */
#define BN_AUDIO_MUSIC_CHAN_B  1u
#define BN_AUDIO_MUSIC_CHAN_C  2u

/* THE SQUARE WAVE, AT THREE RESOLUTIONS.
 *
 * A square table of N bytes is sampled N times a cycle, so its own
 * Nyquist is N/2 times the note: with eight bytes only harmonics 1
 * and 3 survive, the 5th folds onto the 3rd and the 7th onto the
 * fundamental. Measured against the original on 2026-12-14, over 40
 * seconds of the title theme: a hole at 1,2-1,6 kHz (0,37x) where
 * those harmonics belong, and a swollen bass (2,14x at 117 Hz) where
 * they folded back. One mechanism, both readings.
 *
 * So the note picks the longest table Paula can still clock, because
 * Paula will not take a period under 124:
 *
 *     32 bytes  period = P x 0,991   up to  888 Hz
 *     16 bytes  period = P x 1,982   up to 1776 Hz
 *      8 bytes  period = P x 3,964   up to 3496 Hz
 *
 * The three cost 56 bytes of Chip between them. The sound effect
 * keeps the eight-byte table: it is one blip, and leaving it alone
 * keeps the next measurement about the music. */
#define BN_AUDIO_SAMPLE_BYTES 8u
#define BN_AUDIO_SQUARE16_BYTES 16u
#define BN_AUDIO_SQUARE32_BYTES 32u
#define BN_AUDIO_NOISE_BYTES  4096u

/* Paula period for the noise sample. The PSG clocks its noise at
 * 1789772.5 / 16 = 111.9 kHz, far above anything Paula can fetch, so the
 * hiss is played at a fixed brisk rate instead: 3546895 / 160 = 22.2 kHz.
 * The sample is 4096 bytes so its own loop lands near 5 Hz, out of hearing. */
#define BN_AUDIO_NOISE_PERIOD 160u

/* PSG volume 0..15 is 3 dB a step; Paula's 0..64 is linear. */
uint8_t bn_audio_volume_for(uint8_t psg_volume);
#define BN_AUDIO_PERIOD_MIN   124u   /* Paula cannot go faster than this */
#define BN_AUDIO_VOLUME       64u    /* PSG volume 15 is Paula's maximum */

typedef struct BN_Audio {
    int8_t  *square;     /* the square wave, in Chip RAM: 8 bytes */
    int8_t  *square16;   /* the same wave at 16 bytes a cycle */
    int8_t  *square32;   /* and at 32 */
    int8_t  *noise;      /* noise-only PSG output, rendered */
    uint8_t  started;    /* DMA is running */
    uint8_t  sfx_dma_on; /* Paula channel 3 was stopped by a scene handoff */
    /* The noise's own channel: armed once, then only its volume moves. */
    uint8_t  noise_ch;      /* 0xFF when the noise has no channel yet */
    uint8_t  noise_armed;   /* its DMA is running on that channel */
    uint8_t  noise_volume;  /* last volume written there */
    /* Every time a channel has to be repointed, which restarts its DMA
     * and re-attacks the sample. Reported by the game to check the
     * prediction recorded in ROADMAP.md. */
    uint32_t dma_restarts;
    uint16_t last_period;
    uint8_t  last_volume;
    /* Per music voice, so only real changes are written. */
    uint16_t voice_period[BN_MUSIC_VOICES];
    uint8_t  voice_volume[BN_MUSIC_VOICES];
    uint16_t voice_bytes[BN_MUSIC_VOICES];    /* square table in use: 8, 16 or 32 */
} BN_Audio;

/* Allocate the three square tables and the noise loop in Chip RAM; 0 on failure. */
int  bn_audio_open(BN_Audio *a);
void bn_audio_close(BN_Audio *a);

/* Once per frame: follow the sound model and the music player. music may
 * be 0 while there is none. */
/* The sound effect only. The music no longer comes through here: it
 * is ticked by a VBlank server, because tying it to the frame loop
 * made it drag whenever a frame ran long - and on the MSX it is the
 * interrupt that plays it. See bn_music_server() in bn_frontend.c. */
void bn_audio_update(BN_Audio *a, const BN_Sound *s);

/* The music's three voices onto Paula. Called from interrupt level:
 * it walks tables and writes custom registers, and must never call
 * the system, allocate or wait. */
void bn_audio_music(BN_Audio *a, const BN_Music *music);
/* Hard cut all Paula music voices before switching song/scene. */
void bn_audio_music_silence(BN_Audio *a);
/* Hard-stop every Paula channel, including lingering game sound effects. */
void bn_audio_silence_all(BN_Audio *a);

/* The Paula period for a PSG period, or 0 when it should be silent.
 * Exposed for the host test. */
uint16_t bn_audio_period_for(uint16_t psg_period);

#endif
