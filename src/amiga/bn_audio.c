#include <exec/types.h>
#include <exec/memory.h>
#include <proto/exec.h>
#include <inline/exec_protos.h>

#include "bn_audio.h"
#include "bn_noise.h"

extern struct ExecBase *SysBase;

#define CUSTOM_W(off)  (*(volatile UWORD *)(0xDFF000u + (off)))
#define CUSTOM_L(off)  (*(volatile ULONG *)(0xDFF000u + (off)))

#define DMACON   0x096u
#define AUD0LC   0x0A0u
#define AUD0LEN  0x0A4u
#define AUD0PER  0x0A6u
#define AUD0VOL  0x0A8u
#define AUD0DAT  0x0AAu
#define AUD_STEP 0x010u          /* channel stride */
#define DMAF_SETCLR 0x8000u

#define SFX_BASE  (BN_AUDIO_SFX_CHANNEL * AUD_STEP)
#define DMAF_ALL  0x000Fu        /* all four channels */

/* Moving a voice between the square and the noise needs the channel's DMA
 * restarted, not just new pointers. Paula only reloads AUDxLC and AUDxLEN
 * when the block it is playing runs out, and the noise block is 4096 bytes:
 * at its own period that is 185 ms, nine frames. Leaving the switch to the
 * loop boundary kept a voice on noise long after the music had moved on,
 * and - worse - played that noise at the period of the note meanwhile. That
 * one mistake was the noise, the tuning and the rhythm all at once.
 *
 * Since v0.58 a voice never moves between the two: the noise has a channel
 * of its own and the voice channels only ever carry a square. The restart
 * above is what made that necessary, and update_music() measures what it
 * used to cost. */
/* Defined below, next to the table chooser that goes with it, but
 * called from bn_audio_open() above it. */
static void square_fill(int8_t *p, uint16_t bytes);

/* Voice v plays on channel v. update_music() relies on that identity when
 * the noise hands a channel back, to find whose state to invalidate. */
static const uint8_t music_chan[BN_MUSIC_VOICES] = {
    BN_AUDIO_MUSIC_CHAN_A, BN_AUDIO_MUSIC_CHAN_B, BN_AUDIO_MUSIC_CHAN_C
};

/* The AY's 16 volume steps are about 3 dB apart: 64 * 2^((v-15)/2). */
static const uint8_t psg_volume[16] = {
    0u, 1u, 1u, 1u, 1u, 2u, 3u, 4u, 6u, 8u, 11u, 16u, 23u, 32u, 45u, 64u
};

uint8_t bn_audio_volume_for(uint8_t v)
{
    return psg_volume[v > 15u ? 15u : v];
}

uint16_t bn_audio_period_for(uint16_t psg_period)
{
    uint32_t q;

    /* 0 and 1 are ultrasonic on the PSG: silence, not a squeal. */
    if (psg_period <= 1u) return 0u;

    q = ((uint32_t)psg_period * 1015ul) >> 8;   /* x 3.965, see the header */
    if (q < BN_AUDIO_PERIOD_MIN) q = BN_AUDIO_PERIOD_MIN;
    if (q > 0xFFFFul) q = 0xFFFFul;
    return (uint16_t)q;
}

static void set_volume(uint8_t vol)
{
    CUSTOM_W(AUD0VOL + SFX_BASE) = (UWORD)vol;
}

static void set_period(uint16_t per)
{
    CUSTOM_W(AUD0PER + SFX_BASE) = (UWORD)per;
}

static void chan_source(uint8_t ch, const int8_t *data, uint16_t bytes,
                        uint16_t per)
{
    uint16_t base = (uint16_t)(ch * AUD_STEP);
    UWORD bit = (UWORD)(1u << ch);

    CUSTOM_W(DMACON) = bit;                 /* stop this channel */
    CUSTOM_L(AUD0LC + base) = (ULONG)data;
    CUSTOM_W(AUD0LEN + base) = (UWORD)(bytes / 2u);
    CUSTOM_W(AUD0PER + base) = (UWORD)per;
    CUSTOM_W(DMACON) = (UWORD)(DMAF_SETCLR | bit);   /* and start it again */
}
static void chan_period(uint8_t ch, uint16_t per)
{
    CUSTOM_W(AUD0PER + (uint16_t)(ch * AUD_STEP)) = (UWORD)per;
}
static void chan_volume(uint8_t ch, uint8_t vol)
{
    CUSTOM_W(AUD0VOL + (uint16_t)(ch * AUD_STEP)) = (UWORD)vol;
}

int bn_audio_open(BN_Audio *a)
{
    uint8_t i;

    if (!a) return 0;
    a->square = 0;
    a->noise = 0;
    a->started = 0u;
    a->sfx_dma_on = 0u;
    a->noise_ch = 0xFFu;
    a->noise_armed = 0u;
    a->noise_volume = 0u;
    a->dma_restarts = 0ul;
    a->last_period = 0u;
    a->last_volume = 0xFFu;      /* force the first write */

    a->square   = (int8_t *)AllocMem(BN_AUDIO_SAMPLE_BYTES, MEMF_CHIP | MEMF_CLEAR);
    a->square16 = (int8_t *)AllocMem(BN_AUDIO_SQUARE16_BYTES, MEMF_CHIP | MEMF_CLEAR);
    a->square32 = (int8_t *)AllocMem(BN_AUDIO_SQUARE32_BYTES, MEMF_CHIP | MEMF_CLEAR);
    a->noise  = (int8_t *)AllocMem(BN_AUDIO_NOISE_BYTES, MEMF_CHIP | MEMF_CLEAR);
    if (!a->square || !a->square16 || !a->square32 || !a->noise) {
        bn_audio_close(a);
        return 0;
    }

    /* A square wave: half at the top, half at the bottom. Three
     * tables of the same wave, so a note can be clocked at 8, 16 or
     * 32 samples a cycle - see the header for why that is the whole
     * difference between harmonic 3 and harmonic 15. */
    square_fill(a->square,   BN_AUDIO_SAMPLE_BYTES);
    square_fill(a->square16, BN_AUDIO_SQUARE16_BYTES);
    square_fill(a->square32, BN_AUDIO_SQUARE32_BYTES);
    bn_noise_fill(a->noise, BN_AUDIO_NOISE_BYTES);

    for (i = 0; i < 4u; ++i) {
        chan_volume(i, 0u);
        chan_source(i, a->square, BN_AUDIO_SAMPLE_BYTES, BN_AUDIO_PERIOD_MIN);
    }
    for (i = 0; i < BN_MUSIC_VOICES; ++i) {
        a->voice_period[i] = 0u;
        a->voice_volume[i] = 0xFFu;
        a->voice_bytes[i] = 0u;
    }

    CUSTOM_W(DMACON) = (UWORD)(DMAF_SETCLR | DMAF_ALL);
    a->sfx_dma_on = 1u;
    a->started = 1u;
    return 1;
}

void bn_audio_close(BN_Audio *a)
{
    if (!a) return;
    if (a->started) {
        uint8_t i;
        for (i = 0; i < 4u; ++i) chan_volume(i, 0u);
        CUSTOM_W(DMACON) = (UWORD)DMAF_ALL;     /* clear: DMA off */
        a->started = 0u;
        a->sfx_dma_on = 0u;
    }
    if (a->square) { FreeMem(a->square, BN_AUDIO_SAMPLE_BYTES); a->square = 0; }
    if (a->square16) { FreeMem(a->square16, BN_AUDIO_SQUARE16_BYTES); a->square16 = 0; }
    if (a->square32) { FreeMem(a->square32, BN_AUDIO_SQUARE32_BYTES); a->square32 = 0; }
    if (a->noise)  { FreeMem(a->noise, BN_AUDIO_NOISE_BYTES);  a->noise = 0; }
}

static void square_fill(int8_t *p, uint16_t bytes)
{
    uint16_t i;
    for (i = 0; i < bytes; ++i)
        p[i] = (i < (uint16_t)(bytes / 2u)) ? (int8_t)127 : (int8_t)-127;
}

/* The longest square table this note can be clocked from, and the
 * Paula period that plays it. `base` is the period for the 8-byte
 * table; the longer tables are played proportionally slower, so the
 * period simply halves and quarters.
 *
 * `now` is the table the voice is already on, and it buys eight
 * counts of hysteresis: a glissando walks the period one step a
 * tick, a table change restarts that voice's DMA, and without the
 * margin a note sliding across a boundary would restart on every
 * tick and click all the way down. */
static uint16_t square_pick(uint16_t base, uint16_t now, uint16_t *out)
{
    uint16_t p32 = (uint16_t)((base + 2u) >> 2);
    uint16_t p16 = (uint16_t)((base + 1u) >> 1);
    uint16_t need;

    need = (now == BN_AUDIO_SQUARE32_BYTES) ? (uint16_t)BN_AUDIO_PERIOD_MIN
                                            : (uint16_t)(BN_AUDIO_PERIOD_MIN + 8u);
    if (p32 >= need) { *out = p32; return BN_AUDIO_SQUARE32_BYTES; }

    need = (now == BN_AUDIO_SQUARE16_BYTES) ? (uint16_t)BN_AUDIO_PERIOD_MIN
                                            : (uint16_t)(BN_AUDIO_PERIOD_MIN + 8u);
    if (p16 >= need) { *out = p16; return BN_AUDIO_SQUARE16_BYTES; }

    *out = (base < (uint16_t)BN_AUDIO_PERIOD_MIN) ? (uint16_t)BN_AUDIO_PERIOD_MIN : base;
    return BN_AUDIO_SAMPLE_BYTES;
}

/* THE NOISE HAS A CHANNEL OF ITS OWN.
 *
 * On the PSG a mixer bit only connects a generator to the output. The tone
 * and noise generators keep running, in phase, and nothing is re-attacked -
 * so blinking the noise bit is a timbre, not an event.
 *
 * Until v0.57 this code answered that same blink by repointing the channel:
 * DMACON off, AUDxLC/LEN/PER, DMACON on - and Paula restarted the sample
 * from index zero while the volume was high. Measured on the host on
 * 2026-12-14, over 60 s of each song: 1096 restarts in the game music and
 * 2303 in the title, 18 to 36 a second in the rhythm of the music. Forty
 * per cent of the game music is noise, at a volume close to the tone's, so
 * this was not a corner case. That was the click.
 *
 * The same measurement found the channel that fixes it: across 3000 ticks
 * the game music never sounds its voice C, so Paula's channel 2 is idle for
 * the whole match. The noise now gets a channel to itself, armed once and
 * never repointed again - only its volume moves - and each voice keeps its
 * own channel for tone alone, repointed only when the note crosses into a
 * different square table. A voice that is sounding noise only has its tone
 * channel turned down to zero, never stopped, so coming back costs nothing.
 *
 * Tone and noise on the same voice now play on two channels instead of the
 * pre-rendered mixed[] loop. The PSG ANDs its two generators, which does not
 * raise the amplitude, so each side gets half the voice's volume. That also
 * retires the last place where the noise was pitched by the note: on the
 * shared channel it always runs at BN_AUDIO_NOISE_PERIOD, as the PSG's own
 * separate noise generator does. */
static void update_music(BN_Audio *a, const BN_Music *m)
{
    uint8_t v;
    uint8_t noise_ch;
    uint16_t noise_vol = 0u;

    if (!m) {
        for (v = 0; v < BN_MUSIC_VOICES; ++v) {
            uint8_t ch = music_chan[v];
            if (a->voice_volume[v] != 0u) {
                chan_volume(ch, 0u);
                a->voice_volume[v] = 0u;
            }
        }
        if (a->noise_armed && a->noise_volume != 0u) {
            chan_volume(a->noise_ch, 0u);
            a->noise_volume = 0u;
        }
        return;
    }

    /* Voice C decides where the noise lives, so the noise can never land
     * on a channel a voice of this song is using. */
    noise_ch = (uint8_t)(bn_music_voice_on(m, 2u) ? BN_AUDIO_SFX_CHANNEL
                                                  : BN_AUDIO_MUSIC_CHAN_C);
    if (noise_ch != a->noise_ch) {
        if (a->noise_armed) {
            CUSTOM_W(DMACON) = (UWORD)(1u << a->noise_ch);
            chan_volume(a->noise_ch, 0u);
            if (a->noise_ch == BN_AUDIO_SFX_CHANNEL) a->sfx_dma_on = 0u;
            /* The channel goes back to a voice with its DMA stopped, so
             * forget the table that voice was on: otherwise the next note
             * that happens to want the same table would skip the repoint
             * and play nothing. */
            if (a->noise_ch < BN_MUSIC_VOICES) {
                a->voice_bytes[a->noise_ch] = 0u;
                a->voice_volume[a->noise_ch] = 0u;
                a->voice_period[a->noise_ch] = 0u;
            }
        }
        a->noise_ch = noise_ch;
        a->noise_armed = 0u;
        a->noise_volume = 0u;
    }

    for (v = 0; v < BN_MUSIC_VOICES; ++v) {
        uint8_t ch = music_chan[v];
        uint8_t tone_on, noise_on, want_vol;
        uint16_t want_per, want_bytes;

        if (ch == noise_ch) continue;      /* this one belongs to the noise */

        if (!bn_music_voice_on(m, v)) {
            if (a->voice_volume[v] != 0u) {
                chan_volume(ch, 0u);
                a->voice_volume[v] = 0u;
            }
            continue;
        }

        tone_on  = bn_music_voice_tone(m, v);
        noise_on = bn_music_voice_noise(m, v);
        want_vol = bn_audio_volume_for(bn_music_voice_volume(m, v));
        if (tone_on && noise_on) want_vol = (uint8_t)(want_vol >> 1);
        if (noise_on) noise_vol += (uint16_t)want_vol;

        want_per = tone_on ? bn_audio_period_for(bn_music_voice_period(m, v)) : 0u;
        if (!tone_on || want_per == 0u) {
            /* Down, not stopped: the square keeps looping under a zero
             * volume, so the next note needs no restart. */
            if (a->voice_volume[v] != 0u) {
                chan_volume(ch, 0u);
                a->voice_volume[v] = 0u;
            }
            continue;
        }

        want_bytes = square_pick(want_per, a->voice_bytes[v], &want_per);
        if (want_bytes != a->voice_bytes[v]) {
            const int8_t *sample;
            /* The restart also sets the period, so the new table never
             * plays for a moment at the old one's rate. */
            if      (want_bytes == BN_AUDIO_SQUARE32_BYTES) sample = a->square32;
            else if (want_bytes == BN_AUDIO_SQUARE16_BYTES) sample = a->square16;
            else                                            sample = a->square;
            chan_source(ch, sample, want_bytes, want_per);
            a->voice_bytes[v] = want_bytes;
            a->voice_period[v] = want_per;
            ++a->dma_restarts;
        }
        if (want_per != a->voice_period[v]) {
            chan_period(ch, want_per);
            a->voice_period[v] = want_per;
        }
        if (want_vol != a->voice_volume[v]) {
            chan_volume(ch, want_vol);
            a->voice_volume[v] = want_vol;
        }
    }

    /* Two voices can ask for noise at once; the PSG sums its channels, so
     * the volumes add, clamped to Paula's maximum. */
    if (noise_vol > (uint16_t)BN_AUDIO_VOLUME) noise_vol = (uint16_t)BN_AUDIO_VOLUME;
    if (noise_vol != 0u && !a->noise_armed) {
        chan_source(noise_ch, a->noise, BN_AUDIO_NOISE_BYTES, BN_AUDIO_NOISE_PERIOD);
        a->noise_armed = 1u;
        a->noise_volume = 0u;
        ++a->dma_restarts;
        if (noise_ch == BN_AUDIO_SFX_CHANNEL) a->sfx_dma_on = 0u;
    }
    if (a->noise_armed && (uint8_t)noise_vol != a->noise_volume) {
        chan_volume(noise_ch, (uint8_t)noise_vol);
        a->noise_volume = (uint8_t)noise_vol;
    }
}


void bn_audio_music_silence(BN_Audio *a)
{
    uint8_t v;
    if (!a || !a->started) return;

    /* Stop DMA on the three music channels, then explicitly zero volume.
     * Mark each source invalid so the next song restarts its sample pointer
     * instead of inheriting the previous song's Paula block position. */
    for (v = 0; v < BN_MUSIC_VOICES; ++v) {
        uint8_t ch = music_chan[v];
        UWORD bit = (UWORD)(1u << ch);
        CUSTOM_W(DMACON) = bit;
        chan_volume(ch, 0u);
        a->voice_volume[v] = 0u;
        a->voice_period[v] = 0u;
        a->voice_bytes[v] = 0u;
    }
    /* And the noise's own channel, which may be channel 3 while the title
     * music plays: give the effects back a stopped DMA to re-arm. */
    if (a->noise_armed) {
        CUSTOM_W(DMACON) = (UWORD)(1u << a->noise_ch);
        chan_volume(a->noise_ch, 0u);
        if (a->noise_ch == BN_AUDIO_SFX_CHANNEL) a->sfx_dma_on = 0u;
    }
    a->noise_ch = 0xFFu;
    a->noise_armed = 0u;
    a->noise_volume = 0u;
}

void bn_audio_silence_all(BN_Audio *a)
{
    uint8_t ch;
    if (!a || !a->started) return;

    /* Stop all four DMA channels (including channel 3 SFX), then clear the
     * Paula data/length registers as well as volume. A zero software music
     * state alone cannot silence a sample already looping in AUD3. */
    CUSTOM_W(DMACON) = (UWORD)0x000Fu;
    a->sfx_dma_on = 0u;
    for (ch = 0; ch < 4u; ++ch) {
        uint16_t base = (uint16_t)(ch * AUD_STEP);
        CUSTOM_W(AUD0VOL + base) = 0u;
        CUSTOM_W(AUD0LEN + base) = 0u;
        CUSTOM_W(AUD0DAT + base) = 0u;
    }
    a->last_volume = 0u;
    a->last_period = 0u;
    for (ch = 0; ch < BN_MUSIC_VOICES; ++ch) {
        a->voice_volume[ch] = 0u;
        a->voice_period[ch] = 0u;
        a->voice_bytes[ch] = 0u;
    }
    a->noise_ch = 0xFFu;
    a->noise_armed = 0u;
    a->noise_volume = 0u;
}

void bn_audio_music(BN_Audio *a, const BN_Music *music)
{
    if (!a || !a->started) return;
    update_music(a, music);
}

void bn_audio_update(BN_Audio *a, const BN_Sound *s)
{
    uint8_t want_vol;
    uint16_t want_per;

    if (!a || !a->started) return;
    if (!s) return;
    /* While the title music is playing, the noise is on channel 3 and the
     * effects have nowhere to sound - but the effects only run inside the
     * game frame, where the noise is on channel 2. This guard just makes
     * that impossible to get wrong. */
    if (a->noise_ch == BN_AUDIO_SFX_CHANNEL) return;

    if (!bn_sound_active(s)) {
        if (a->last_volume != 0u) { set_volume(0u); a->last_volume = 0u; }
        return;
    }

    want_per = bn_audio_period_for(bn_sound_period(s));
    if (want_per == 0u) {          /* ultrasonic: the original is silent here */
        if (a->last_volume != 0u) { set_volume(0u); a->last_volume = 0u; }
        return;
    }
    want_vol = BN_AUDIO_VOLUME;

    /* Scene handoff silences all four Paula channels to prevent a previous
     * effect from leaking into the title tune. Channel 3 is the dedicated
     * SFX voice, so its DMA must be explicitly re-armed on the first effect
     * of the next game. Updating PER/VOL alone cannot restart stopped DMA. */
    if (!a->sfx_dma_on) {
        chan_source(BN_AUDIO_SFX_CHANNEL, a->square,
                    BN_AUDIO_SAMPLE_BYTES, want_per);
        a->sfx_dma_on = 1u;
        a->last_period = want_per;
    }

    /* Writing only on change keeps the per-frame cost near nothing. */
    if (want_per != a->last_period) { set_period(want_per); a->last_period = want_per; }
    if (want_vol != a->last_volume) { set_volume(want_vol); a->last_volume = want_vol; }
}
