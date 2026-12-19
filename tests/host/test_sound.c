/* SOM_TOCA (9628) and SOM_TICK (95F1). */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "bn_sound.h"
#include "bn_game_core.h"
#include "bn_audio.h"

/* "Toca só se A >= SOM_PRIORIDADE": equal priority wins, lower does not. */
static void test_priority(void)
{
    BN_Sound s;

    bn_sound_init(&s);
    bn_sound_play(&s, &bn_sfx_bounce_v);              /* priority #05 */
    assert(s.priority == 0x05u);
    assert(s.duration == bn_sfx_bounce_v.duration);

    /* Lower priority is refused while that one is still playing. */
    bn_sound_play(&s, &bn_sfx_brick);                 /* #0A beats #05 */
    assert(s.priority == 0x0Au);
    bn_sound_play(&s, &bn_sfx_bounce_v);              /* #05 loses */
    assert(s.priority == 0x0Au);
    assert(s.freq == bn_sfx_brick.period);

    /* Equal priority is allowed, and restarts the sound. */
    s.duration = 2u;
    bn_sound_play(&s, &bn_sfx_elevator);              /* also #0A */
    assert(s.duration == bn_sfx_elevator.duration);
    assert(s.freq == bn_sfx_elevator.period);
}

/* The period is only written on the next tick, and it sweeps by SOM_DFREQ. */
static void test_sweep(void)
{
    BN_Sound s;
    uint16_t expect;
    unsigned i;

    bn_sound_init(&s);
    bn_sound_play(&s, &bn_sfx_ball_lost);   /* #0190, +3, 100 frames */
    assert(s.volume == 15u);
    assert(s.freq == 0x0190u);

    expect = 0x0190u;
    for (i = 1; i < bn_sfx_ball_lost.duration; ++i) {
        bn_sound_tick(&s);
        expect = (uint16_t)(expect + bn_sfx_ball_lost.delta);
        assert(s.freq == expect);
        assert(s.volume == 15u);
        assert(bn_sound_active(&s));
    }
    /* The last tick silences it and releases the priority. */
    bn_sound_tick(&s);
    assert(s.duration == 0u);
    assert(s.volume == 0u);
    assert(s.priority == 0u);
    assert(!bn_sound_active(&s));
    /* And a further tick does nothing. */
    bn_sound_tick(&s);
    assert(s.duration == 0u);
}

/* A negative delta is a 16-bit wrap on the Z80, so it must wrap here too. */
static void test_downward_sweep(void)
{
    BN_Sound s;
    bn_sound_init(&s);
    bn_sound_play(&s, &bn_sfx_bonus_one);   /* #01FE, delta #FFF6 = -10 */
    bn_sound_tick(&s);
    assert(s.freq == (uint16_t)(0x01FEu - 10u));

    /* Below zero it wraps, which is what the PSG saw. */
    bn_sound_init(&s);
    bn_sound_play(&s, &bn_sfx_brick);
    s.freq = 5u; s.dfreq = 0xFFF6u;
    bn_sound_tick(&s);
    assert(s.freq == (uint16_t)(5u - 10u));
    /* Only 12 bits reach the chip. */
    assert(bn_sound_period(&s) == (uint16_t)((uint16_t)(5u - 10u) & 0x0FFFu));
}

/* The seventeen effects carry the parameters the listing shows. */
static void test_effect_table(void)
{
    assert(bn_sfx_bounce_v.priority == 0x05u && bn_sfx_bounce_v.period == 0x0190u);
    assert(bn_sfx_bounce_h.delta == 0xFFECu);
    assert(bn_sfx_ball_lost.priority == 0x3Cu);   /* the loudest claim */
    assert(bn_sfx_bonus_all.priority == 0x28u);
    assert(bn_sfx_player_swap.delta == 0u);       /* "silence with priority" */
    assert(bn_sfx_player_swap.period == 0u);
    /* Losing the ball outranks everything else in the table. */
    assert(bn_sfx_ball_lost.priority > bn_sfx_bonus_all.priority);
    assert(bn_sfx_ball_lost.priority > bn_sfx_brick.priority);
}

/* The core fires sounds where the original does. */
static void test_core_fires_sounds(void)
{
    BN_GameState g;
    BN_GameInput in;
    unsigned long i;
    int heard_brick = 0;

    bn_game_init(&g);
    assert(g.sound.duration == 0u);
    in.dx = 0; in.dy = 0; in.dx2 = 0; in.launch = 0; in.pause = 0;

    for (i = 0; i < 20000ul && !heard_brick; ++i) {
        uint16_t before = g.sound.duration;
        bn_game_step(&g, &in);
        if (g.destroyed_bricks == 0u && g.brick_erase_pending && before == 0u &&
            g.sound.duration != 0u) heard_brick = 1;
    }
    assert(heard_brick);

    /* A brick effect with no sound would leave the model untouched. */
    bn_game_init(&g);
    bn_game_brick_effect(&g, 0x0Eu);            /* bonus block */
    assert(g.sound.priority == bn_sfx_bonus_one.priority);

    /* bn_game_init clears the voice. */
    bn_game_init(&g);
    assert(g.sound.priority == 0u && g.sound.duration == 0u && g.sound.volume == 0u);
}

/* The Paula conversion: accurate where it matters, silent where the PSG is
 * ultrasonic. The function is in the Amiga file but is pure arithmetic, so
 * the host can check it by repeating the same formula. */
static uint16_t paula_period(uint16_t p)
{
    unsigned long q;
    if (p <= 1u) return 0u;
    q = ((unsigned long)p * 1015ul) >> 8;
    if (q < 124ul) q = 124ul;
    if (q > 0xFFFFul) q = 0xFFFFul;
    return (uint16_t)q;
}

static void test_paula_conversion(void)
{
    static const uint16_t periods[] = { 0x0032, 0x0064, 0x012C, 0x0190,
                                        0x01F4, 0x02BC, 0x03E8 };
    unsigned i;

    /* "silêncio com prioridade": period 0 with no sweep must stay silent. */
    assert(paula_period(0u) == 0u);
    assert(paula_period(1u) == 0u);
    assert(bn_sfx_player_swap.period == 0u && bn_sfx_player_swap.delta == 0u);

    for (i = 0; i < sizeof(periods) / sizeof(periods[0]); ++i) {
        uint16_t p = periods[i];
        uint16_t q = paula_period(p);
        /* PSG 1789772.5/(16p) against Paula 3546895/(8q), within 1%. */
        double fp = 1789772.5 / (16.0 * (double)p);
        double fa = 3546895.0 / (8.0 * (double)q);
        double err = (fa - fp) / fp;
        if (err < 0.0) err = -err;
        assert(q >= 124u);
        assert(err < 0.01);
    }
}

/* One Paula channel for the effects, three left for the music - which is
 * more than the MSX manages: MUS_INICIA gives the game music only A and B
 * because C belongs to the effects. */
static void test_channel_budget(void)
{
    assert(BN_AUDIO_SFX_CHANNEL <= 3u);
    assert(BN_AUDIO_MUSIC_CHAN_A != BN_AUDIO_SFX_CHANNEL);
    assert(BN_AUDIO_MUSIC_CHAN_B != BN_AUDIO_SFX_CHANNEL);
    assert(BN_AUDIO_MUSIC_CHAN_C != BN_AUDIO_SFX_CHANNEL);
    assert(BN_AUDIO_MUSIC_CHAN_A != BN_AUDIO_MUSIC_CHAN_B);
    assert(BN_AUDIO_MUSIC_CHAN_B != BN_AUDIO_MUSIC_CHAN_C);
    assert(BN_AUDIO_MUSIC_CHAN_A != BN_AUDIO_MUSIC_CHAN_C);
    /* The four together are exactly Paula's four. */
    assert((1u << BN_AUDIO_SFX_CHANNEL) + (1u << BN_AUDIO_MUSIC_CHAN_A) +
           (1u << BN_AUDIO_MUSIC_CHAN_B) + (1u << BN_AUDIO_MUSIC_CHAN_C) == 15u);
}

int main(void)
{
    test_paula_conversion();
    test_channel_budget();
    test_priority();
    test_sweep();
    test_downward_sweep();
    test_effect_table();
    test_core_fires_sounds();
    puts("SOUND: PASS");
    return 0;
}
