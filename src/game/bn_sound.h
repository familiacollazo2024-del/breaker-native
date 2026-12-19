#ifndef BN_SOUND_H
#define BN_SOUND_H

/* The original's sound effects: SOM_TOCA (9628) and SOM_TICK (95F1).
 *
 * One voice, channel C of the PSG, with four pieces of state:
 *
 *   SOM_PRIORIDADE  a sound is only replaced by one of equal or higher
 *                   priority ("Toca só se A >= SOM_PRIORIDADE")
 *   SOM_FREQ        the current period, written to PSG registers 4 and 5
 *   SOM_DFREQ       added to the period every frame - the whole character
 *                   of these effects is this sweep
 *   SOM_DURACAO     frames left; at zero the volume and the priority go
 *                   back to zero
 *
 * SOM_TOCA sets the volume to 15 at once but does not write the period:
 * that happens on the next SOM_TICK, exactly as the original comments say.
 *
 * This is the platform-free half. The Amiga side turns the period into a
 * Paula period and the volume into a Paula volume; see src/amiga/bn_audio.h. */

#include <stdint.h>

typedef struct BN_Sound {
    uint8_t  priority;   /* SOM_PRIORIDADE */
    uint16_t freq;       /* SOM_FREQ, wraps at 16 bits like the Z80 add */
    uint16_t dfreq;      /* SOM_DFREQ */
    uint16_t duration;   /* SOM_DURACAO */
    uint8_t  volume;     /* PSG channel C volume: 0 or 15 */
} BN_Sound;

/* The seventeen effects, with the parameters the original passes and its own
 * description of each. Priority, period, period delta, duration in frames. */
typedef struct BN_SoundEffect {
    uint8_t  priority;
    uint16_t period;
    uint16_t delta;
    uint16_t duration;
} BN_SoundEffect;

extern const BN_SoundEffect bn_sfx_bounce_v;      /* 969A ball bounces vertically   */
extern const BN_SoundEffect bn_sfx_bounce_h;      /* 96C3 ball bounces horizontally */
extern const BN_SoundEffect bn_sfx_action;        /* 9782 action block              */
extern const BN_SoundEffect bn_sfx_bonus_all;     /* 9877 four bonuses: extra life  */
extern const BN_SoundEffect bn_sfx_bonus_one;     /* 988C one bonus block lit       */
extern const BN_SoundEffect bn_sfx_width_normal;  /* 98D4 paddle back to 24         */
extern const BN_SoundEffect bn_sfx_bonus_point;   /* 9900 one bonus point paid      */
extern const BN_SoundEffect bn_sfx_paddle_back;   /* 9924 paddle 1 reappears        */
extern const BN_SoundEffect bn_sfx_special_pts;   /* 9940 special #00: 25 points    */
extern const BN_SoundEffect bn_sfx_paddle_hide;   /* 995B special #20: paddle hides */
extern const BN_SoundEffect bn_sfx_width_down;    /* 9999 special #60: narrower     */
extern const BN_SoundEffect bn_sfx_width_up;      /* 99CC special #40: wider        */
extern const BN_SoundEffect bn_sfx_elevator;      /* 9A9E elevator scroll           */
extern const BN_SoundEffect bn_sfx_brick;         /* 9BA9 a brick is destroyed      */
extern const BN_SoundEffect bn_sfx_ball_lost;     /* 9BDE the ball escaped          */
extern const BN_SoundEffect bn_sfx_player_swap;   /* B65E player change: silence    */

void bn_sound_init(BN_Sound *s);

/* SOM_TOCA. Ignored unless priority >= the one already playing. */
void bn_sound_play(BN_Sound *s, const BN_SoundEffect *fx);

/* SOM_TICK, once per frame. */
void bn_sound_tick(BN_Sound *s);

/* The 12 bits the PSG actually uses of the period. */
uint16_t bn_sound_period(const BN_Sound *s);

/* Non-zero while a sound is sounding. */
uint8_t bn_sound_active(const BN_Sound *s);

#endif
