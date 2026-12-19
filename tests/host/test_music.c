/* The music player: MUS_INICIA, MUS_TICK, MUS_PROX_NOTA and MUS_EFEITOS. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "bn_music.h"
#include "bn_music_data.h"
#include "bn_music_notes.h"
#include "bn_noise.h"

/* Advance one musical step and report whether the song is still going. */
static int step(BN_Music *m)
{
    uint8_t guard;
    for (guard = 0; guard < 64u; ++guard) {
        int boundary = (m->count == (uint8_t)(m->tempo - 1u));
        bn_music_tick(m);
        if (!bn_music_playing(m)) return 0;
        if (boundary) return 1;
    }
    return 1;
}

/* The two songs start where their headers say and keep playing. */
static void test_songs_run(void)
{
    BN_Music m;
    unsigned i;

    bn_music_init(&m);
    bn_music_start(&m, BN_MUSIC_GAME, BN_MUSIC_GAME_TEMPO, BN_MUSIC_GAME_CHANNELS);
    assert(bn_music_playing(&m));
    assert(m.tempo == 3u);
    assert(bn_music_voice_on(&m, 0) && bn_music_voice_on(&m, 1));
    assert(!bn_music_voice_on(&m, 2));        /* C is the effects voice there */
    for (i = 0; i < 400u; ++i) assert(step(&m));

    bn_music_init(&m);
    bn_music_start(&m, BN_MUSIC_TITLE, BN_MUSIC_TITLE_TEMPO, BN_MUSIC_TITLE_CHANNELS);
    assert(m.tempo == 4u);
    assert(bn_music_voice_on(&m, 2));         /* the title uses all three */
    for (i = 0; i < 400u; ++i) assert(step(&m));
}

/* The opening of the game tune, read straight off pattern #8FFD: twelve B1,
 * then two D2, then two D#2, every note four steps long. */
static void test_game_opening(void)
{
    BN_Music m;
    static const uint8_t want[16] = { 23,23,23,23,23,23,23,23,23,23,23,23,
                                      26,26,27,27 };
    unsigned n;

    bn_music_init(&m);
    bn_music_start(&m, BN_MUSIC_GAME, BN_MUSIC_GAME_TEMPO, BN_MUSIC_GAME_CHANNELS);

    for (n = 0; n < 16u; ++n) {
        unsigned s;
        for (s = 0; s < 4u; ++s) {          /* duration 3 plays four steps */
            assert(step(&m));
            assert(m.voice[0].note == want[n]);
        }
    }
    /* B1 is 23 semitones above C0, and the table agrees it is 61.7 Hz. */
    {
        double f = 1789772.5 / (16.0 * (double)bn_music_notes[23]);
        assert(f > 61.0 && f < 62.5);
    }
}

/* The envelope rises to 15 then falls, waiting between steps. */
static void test_envelope(void)
{
    BN_Music m;
    uint8_t peak = 0u, seen_fall = 0u;
    unsigned i;

    bn_music_init(&m);
    bn_music_start(&m, BN_MUSIC_GAME, BN_MUSIC_GAME_TEMPO, BN_MUSIC_GAME_CHANNELS);
    for (i = 0; i < 60u; ++i) {
        uint8_t before = bn_music_voice_volume(&m, 0);
        bn_music_tick(&m);
        {
            uint8_t now = bn_music_voice_volume(&m, 0);
            if (now > peak) peak = now;
            if (now < before && before == 15u) seen_fall = 1u;
        }
        assert(bn_music_voice_volume(&m, 0) <= 15u);
    }
    assert(peak == 15u);
    assert(seen_fall);
}

/* The mixer: a voice sounds where its bit in register 7 is clear, and the
 * noise instruments really do reach for the noise. */
static void test_mixer(void)
{
    BN_Music m;
    unsigned i;
    int saw_noise = 0, saw_tone = 0;

    bn_music_init(&m);
    assert(m.mixer == 0xB8u);                 /* MUS_INICIA's starting mixer */
    bn_music_start(&m, BN_MUSIC_GAME, BN_MUSIC_GAME_TEMPO, BN_MUSIC_GAME_CHANNELS);
    for (i = 0; i < 400u; ++i) {
        bn_music_tick(&m);
        if (bn_music_voice_noise(&m, 0)) saw_noise = 1;
        if (bn_music_voice_tone(&m, 0)) saw_tone = 1;
    }
    assert(saw_noise && saw_tone);
}

/* The PSG noise generator is a maximal 17-bit register. */
static void test_noise(void)
{
    uint32_t l = BN_NOISE_LFSR_SEED;
    unsigned long i, ones = 0;
    unsigned long period = 0;

    for (i = 1; i <= 200000ul; ++i) {
        ones += (l & 1ul);
        l = bn_noise_step(l);
        if (l == BN_NOISE_LFSR_SEED && !period) period = i;
    }
    assert(period == 131071ul);               /* 2^17 - 1, maximal */
    assert(ones > 99000ul && ones < 101000ul);

    {
        static int8_t buf[1024];
        int hi = 0, lo = 0, run = 1, worst = 1;
        bn_noise_fill(buf, 1024u);
        for (i = 0; i < 1024u; ++i) {
            assert(buf[i] == (int8_t)127 || buf[i] == (int8_t)-127);
            if (buf[i] > 0) ++hi; else ++lo;
            if (i && buf[i] == buf[i - 1]) { ++run; if (run > worst) worst = run; }
            else run = 1;
        }
        /* Balanced, and with no long flat stretch to thump on the loop. */
        assert(hi > 400 && lo > 400);
        assert(worst <= 20);
    }
    {
        static int8_t mixed[4096];
        static int8_t repeat[4096];
        unsigned long high = 0;
        bn_noise_mix_tone_fill(mixed, 4096u, BN_NOISE_LFSR_SEED);
        bn_noise_mix_tone_fill(repeat, 4096u, BN_NOISE_LFSR_SEED);
        for (i = 0; i < 4096u; ++i) {
            assert(mixed[i] == repeat[i]);       /* deterministic DMA loop */
            assert(mixed[i] == (int8_t)95 || mixed[i] == (int8_t)-32);
            if (mixed[i] > 0) {
                assert((i & 7u) < 4u);           /* noise never bypasses tone */
                ++high;
            }
        }
        /* Tone high for half the samples; noise gates roughly half of those. */
        assert(high > 850ul && high < 1200ul);
    }
}

/* Both songs run for a long time without the player losing its footing.
 * The period is free to reach 0: a glissando instrument slides it there and
 * the original wraps at 16 bits just the same, which is why the Amiga side
 * treats a period of 0 or 1 as silence rather than as a note. */
static void test_long_run(void)
{
    BN_Music m;
    unsigned s;
    uint8_t song;

    for (song = 0; song < 2u; ++song) {
        bn_music_init(&m);
        bn_music_start(&m, song ? BN_MUSIC_TITLE : BN_MUSIC_GAME,
                       song ? BN_MUSIC_TITLE_TEMPO : BN_MUSIC_GAME_TEMPO,
                       song ? BN_MUSIC_TITLE_CHANNELS : BN_MUSIC_GAME_CHANNELS);
        for (s = 0; s < 2000u; ++s) {
            uint8_t v;
            bn_music_tick(&m);
            for (v = 0; v < BN_MUSIC_VOICES; ++v) {
                if (!bn_music_voice_on(&m, v)) continue;
                assert(bn_music_voice_period(&m, v) <= 0x0FFFu);
                assert(bn_music_voice_volume(&m, v) <= 15u);
                assert(m.voice[v].seq_pos < 64u);
            }
        }
    }
}

/* Glissando: instrument [0] bits 4-7 are the step, and effects bit 4 says
 * the period goes down - a rising pitch. */
static void test_glissando(void)
{
    BN_Music m;
    uint16_t first, later;
    unsigned i;

    bn_music_init(&m);
    bn_music_start(&m, BN_MUSIC_GAME, BN_MUSIC_GAME_TEMPO, BN_MUSIC_GAME_CHANNELS);
    /* Drive a voice by hand so the test does not depend on the tune. */
    m.voice[0].gliss_step = 10u;
    m.voice[0].effects = 0u;              /* no bit 4: the period grows */
    m.voice[0].period = 1000u;
    m.voice[0].duration = 200u;
    first = m.voice[0].period;
    for (i = 0; i < 5u; ++i) bn_music_tick(&m);
    later = m.voice[0].period;
    assert(later > first);

    m.voice[0].effects = 0x10u;           /* bit 4: the period shrinks */
    m.voice[0].period = 1000u;
    for (i = 0; i < 5u; ++i) bn_music_tick(&m);
    assert(m.voice[0].period < 1000u);
}

int main(void)
{
    test_songs_run();
    test_game_opening();
    test_envelope();
    test_mixer();
    test_noise();
    test_glissando();
    test_long_run();
    puts("MUSIC: PASS");
    return 0;
}
