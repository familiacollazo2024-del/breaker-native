#include "bn_sound.h"

#define FX(p, per, d, dur) { (uint8_t)(p), (uint16_t)(per), (uint16_t)(d), (uint16_t)(dur) }

const BN_SoundEffect bn_sfx_bounce_v     = FX(0x05, 0x0190, 0x0014, 0x0005);
const BN_SoundEffect bn_sfx_bounce_h     = FX(0x05, 0x01F4, 0xFFEC, 0x0005);
const BN_SoundEffect bn_sfx_action       = FX(0x14, 0x0000, 0x0005, 0x0028);
const BN_SoundEffect bn_sfx_bonus_all    = FX(0x28, 0x012C, 0xFFFF, 0x0064);
const BN_SoundEffect bn_sfx_bonus_one    = FX(0x1E, 0x01FE, 0xFFF6, 0x0032);
const BN_SoundEffect bn_sfx_width_normal = FX(0x19, 0x0190, 0x0005, 0x0028);
const BN_SoundEffect bn_sfx_bonus_point  = FX(0x23, 0x0032, 0x0005, 0x0005);
const BN_SoundEffect bn_sfx_paddle_back  = FX(0x19, 0x0064, 0xFFFF, 0x001E);
const BN_SoundEffect bn_sfx_special_pts  = FX(0x19, 0x0000, 0x0002, 0x0032);
const BN_SoundEffect bn_sfx_paddle_hide  = FX(0x19, 0x03E8, 0x0014, 0x001E);
const BN_SoundEffect bn_sfx_width_down   = FX(0x23, 0x0000, 0x0014, 0x0023);
const BN_SoundEffect bn_sfx_width_up     = FX(0x23, 0x02BC, 0xFFEC, 0x0023);
const BN_SoundEffect bn_sfx_elevator     = FX(0x0A, 0x01F4, 0xFFCE, 0x000A);
const BN_SoundEffect bn_sfx_brick        = FX(0x0A, 0x0000, 0x001E, 0x0005);
const BN_SoundEffect bn_sfx_ball_lost    = FX(0x3C, 0x0190, 0x0003, 0x0064);
const BN_SoundEffect bn_sfx_player_swap  = FX(0x2D, 0x0000, 0x0000, 0x0028);

void bn_sound_init(BN_Sound *s)
{
    if (!s) return;
    s->priority = 0u;
    s->freq = 0u;
    s->dfreq = 0u;
    s->duration = 0u;
    s->volume = 0u;
}

void bn_sound_play(BN_Sound *s, const BN_SoundEffect *fx)
{
    if (!s || !fx) return;

    /* 962B-962F: cp b with b = priority + 1, skip when SOM_PRIORIDADE >= b.
     * So the sound plays when its priority is at least the current one. */
    if (s->priority > fx->priority) return;

    s->priority = fx->priority;
    s->volume = 15u;            /* 9637: PSG register 10, channel C */
    s->dfreq = fx->delta;
    s->freq = fx->period;
    s->duration = fx->duration;
    /* The period reaches the chip on the next tick, not now. */
}

void bn_sound_tick(BN_Sound *s)
{
    if (!s) return;
    if (s->duration == 0u) return;

    --s->duration;
    if (s->duration == 0u) {
        s->volume = 0u;         /* 9600: volume 0 */
        s->priority = 0u;       /* 9608: and the priority is released */
        return;
    }

    /* 960E: SOM_FREQ += SOM_DFREQ, then registers 4 and 5. 16-bit wrap. */
    s->freq = (uint16_t)(s->freq + s->dfreq);
}

uint16_t bn_sound_period(const BN_Sound *s)
{
    if (!s) return 0u;
    return (uint16_t)(s->freq & 0x0FFFu);  /* PSG tone period is 12 bits */
}

uint8_t bn_sound_active(const BN_Sound *s)
{
    if (!s) return 0u;
    return (uint8_t)(s->duration != 0u && s->volume != 0u);
}
