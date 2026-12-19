#include "bn_music.h"
#include "bn_music_data.h"
#include "bn_music_notes.h"

/* The data is addressed with the original's own Z80 addresses. */
static uint8_t rd(uint16_t a)
{
    uint16_t i = (uint16_t)(a - BN_MUSIC_ROM_BASE);
    if (i >= BN_MUSIC_ROM_SIZE) return 0u;
    return bn_music_rom[i];
}
static uint16_t rdw(uint16_t a)
{
    return (uint16_t)(rd(a) | ((uint16_t)rd((uint16_t)(a + 1u)) << 8));
}

/* The per-voice constants MUS_CANAL_A/B/C are born with. mixer_bits is the
 * voice's tone bit (0..2) plus its noise bit (3..5); mixer_mask clears both,
 * and bit 6, which is the PSG's port direction and stays low. */
static const uint8_t voice_bits[BN_MUSIC_VOICES] = { 0x09u, 0x12u, 0x24u };
static const uint8_t voice_mask[BN_MUSIC_VOICES] = { 0xB6u, 0xADu, 0x9Bu };
static const uint8_t voice_chan[BN_MUSIC_VOICES] = { 0x01u, 0x02u, 0x04u };

/* MUS_TOCA_NOTA (8A3E). Note that it writes the note back into the voice,
 * which is what makes the alternating-octave effect cancel out frame by
 * frame, and what makes the semitone-down effect slide instead of step. */
static void toca_nota(BN_MusicVoice *v, uint8_t note)
{
    v->note = note;
    if (note >= BN_MUSIC_NOTE_COUNT) note = (uint8_t)(BN_MUSIC_NOTE_COUNT - 1u);
    v->period = bn_music_notes[note];
}

static void mixer_set(BN_Music *m, uint8_t value)
{
    m->mixer = value;
}

/* MUS_PROX_NOTA (8A83): the next (note, control) pair of the current
 * pattern, stepping the sequence when the pattern ends. */
static void prox_nota(BN_Music *m, BN_MusicVoice *v)
{
    uint8_t guard;

    for (guard = 0u; guard < 64u; ++guard) {
        uint16_t entry = (uint16_t)(v->seq_ptr + (uint16_t)v->seq_pos * 2u);
        uint8_t hi = rd((uint16_t)(entry + 1u));
        uint16_t pattern;
        uint8_t note, control;

        if (hi == 0x00u) {            /* 8A98: back to the top */
            v->seq_pos = 0u;
            pattern = rdw(v->seq_ptr);
        } else if (hi == 0x01u) {     /* 8AA8: the music ends */
            m->channels = 0u;
            return;
        } else {
            pattern = rdw(entry);
        }

        note = rd((uint16_t)(pattern + v->pat_pos));
        if (note == 0u) {             /* 8ACC: pattern over, next in sequence */
            v->pat_pos = 0u;
            ++v->seq_pos;
            continue;
        }
        v->pat_pos = (uint8_t)(v->pat_pos + 2u);

        control = rd((uint16_t)(pattern + v->pat_pos - 1u));
        v->duration = (uint8_t)(control & 0x1Fu);

        {   /* 8AE2: bits 5-7 of the control pick an eight-byte instrument. */
            uint16_t ins = (uint16_t)(v->inst_ptr + (uint16_t)((control & 0xE0u) >> 2));
            uint8_t b;

            v->gliss_step = (uint8_t)((rd(ins) & 0xF0u) >> 4);
            v->note_mixer = (uint8_t)(rd((uint16_t)(ins + 1u)) & v->mixer_bits);

            b = rd((uint16_t)(ins + 2u));
            v->env_attack = b;
            if (b == 0x0Fu) {         /* 8B13: starts full and only falls */
                v->volume = 15u;
                v->env_phase = 1u;
            } else {
                v->volume = 0u;
                v->env_phase = 0u;
            }

            v->env_decay_wait = rd((uint16_t)(ins + 3u));
            /* [4] and [5] are read and thrown away by the original. */
            v->arpeggio = rd((uint16_t)(ins + 6u));
            v->effects  = rd((uint16_t)(ins + 7u));
            v->mixer_flip = (uint8_t)((v->effects & 0x20u) ? 4u : 0u);
        }

        v->env_wait = 0u;
        v->octave_flip = 0u;
        v->arp_index = 0u;
        toca_nota(v, note);
        mixer_set(m, (uint8_t)((m->mixer & v->mixer_mask) | v->note_mixer));
        return;
    }
}

/* MUS_EFEITOS (8B74): envelope, arpeggio and the six instrument effects. */
static void efeitos(BN_Music *m, BN_MusicVoice *v)
{
    if (v->env_wait != 0u) {
        --v->env_wait;
    } else {
        if (v->env_phase == 0u) {                 /* 8B81: rising */
            if (v->volume == 15u) v->env_phase = 1u;
            else v->volume = (uint8_t)(v->volume + v->env_attack);
        } else {                                  /* 8BA5: falling */
            if (v->volume != 0u) --v->volume;
            v->env_wait = v->env_decay_wait;
        }
    }

    if (v->arpeggio != 0u) {                      /* 8BBF: never used */
        uint8_t step = rd((uint16_t)(m->arpeggio + v->arpeggio + v->arp_index));
        toca_nota(v, (uint8_t)(step + v->note));
        v->arp_index = (uint8_t)(v->arp_index + 1u);
        if (v->arp_index == 12u) v->arp_index = 0u;
    }

    if (v->effects & 0x01u) {                     /* 8BE5: octave alternates */
        v->octave_flip ^= 0x80u;
        toca_nota(v, (uint8_t)(v->octave_flip == 0u ? v->note - 12u : v->note + 12u));
    }

    if ((v->effects & 0x02u) && v->note != 0u) {  /* 8C0B: slides down */
        toca_nota(v, (uint8_t)(v->note - 1u));
    }

    if (v->effects & 0x0Cu) {                     /* 8C1E: blink the mixer */
        uint8_t b = m->mixer;
        if (v->effects & 0x04u) b ^= (uint8_t)(v->mixer_bits & 0x38u);
        if (v->effects & 0x08u) b ^= (uint8_t)(v->mixer_bits & 0x07u);
        mixer_set(m, b);
    }

    if (v->mixer_flip != 0u) {                    /* 8C4C: invert after four */
        if ((uint8_t)(v->mixer_flip - 1u) == 0u)
            mixer_set(m, (uint8_t)(m->mixer ^ v->mixer_bits));
        --v->mixer_flip;
    }

    if (v->gliss_step != 0u) {                    /* 8C63: slide the period */
        if (v->effects & 0x10u) v->period = (uint16_t)(v->period - v->gliss_step);
        else                    v->period = (uint16_t)(v->period + v->gliss_step);
    }
}

void bn_music_init(BN_Music *m)
{
    uint8_t i;
    if (!m) return;
    for (i = 0; i < BN_MUSIC_VOICES; ++i) {
        BN_MusicVoice *v = &m->voice[i];
        v->gliss_step = 0u; v->duration = 0u; v->note_mixer = 0u;
        v->env_phase = 0u; v->env_wait = 0u; v->effects = 0u;
        v->octave_flip = 0u; v->env_attack = 0u; v->env_decay_wait = 0u;
        v->note = 0u; v->seq_pos = 0u; v->seq_ptr = 0u;
        v->chan_bit = voice_chan[i]; v->pat_pos = 0u; v->mixer_flip = 0u;
        v->arpeggio = 0u; v->period = 0u; v->arp_index = 0u;
        v->mixer_bits = voice_bits[i]; v->mixer_mask = voice_mask[i];
        v->volume = 0u; v->inst_ptr = 0u;
    }
    m->channels = 0u;
    m->tempo = 1u;
    m->count = 0u;
    m->mixer = 0xB8u;     /* MUS_INICIA: tones on, noise off */
    m->arpeggio = 0u;
}

void bn_music_start(BN_Music *m, uint16_t song, uint8_t tempo, uint8_t channels)
{
    uint8_t i;
    if (!m) return;

    m->tempo = (tempo == 0u) ? 1u : tempo;
    m->channels = channels;
    /* MUS_INICIA does not clear MUS_CONTA. */

    for (i = 0; i < BN_MUSIC_VOICES; ++i)
        m->voice[i].seq_ptr = rdw((uint16_t)(song + (uint16_t)i * 2u));
    for (i = 0; i < BN_MUSIC_VOICES; ++i)
        m->voice[i].inst_ptr = rdw((uint16_t)(song + 6u + (uint16_t)i * 2u));
    m->arpeggio = rdw((uint16_t)(song + 12u));

    /* MUS_INICIA resets the position of voices A and B only: for C it writes
     * the sequence pointer and moves straight on to the instrument tables.
     * Reproduced; it only shows on a second start, and no instrument uses
     * the arpeggio table whose pointer the original also mangles. */
    for (i = 0; i < 2u; ++i) {
        m->voice[i].seq_pos = 0u;
        m->voice[i].duration = 0u;
        m->voice[i].pat_pos = 0u;
    }

    for (i = 0; i < BN_MUSIC_VOICES; ++i) m->voice[i].volume = 0u;
    m->mixer = 0xB8u;
}

void bn_music_stop(BN_Music *m)
{
    uint8_t i;
    if (!m) return;
    m->channels = 0u;
    for (i = 0; i < BN_MUSIC_VOICES; ++i) m->voice[i].volume = 0u;
}

void bn_music_tick(BN_Music *m)
{
    uint8_t i;
    if (!m || m->channels == 0u) return;

    m->count = (uint8_t)(m->count + 1u);

    for (i = 0; i < BN_MUSIC_VOICES; ++i) {
        BN_MusicVoice *v = &m->voice[i];
        if ((v->chan_bit & m->channels) == 0u) continue;

        efeitos(m, v);

        if (m->count == m->tempo) {
            uint8_t was = v->duration;
            --v->duration;
            if (was == 0u) prox_nota(m, v);
        }
    }

    if (m->count == m->tempo) m->count = 0u;
}

uint8_t bn_music_playing(const BN_Music *m)
{
    return (uint8_t)(m && m->channels != 0u);
}

uint8_t bn_music_voice_on(const BN_Music *m, uint8_t v)
{
    if (!m || v >= BN_MUSIC_VOICES || m->channels == 0u) return 0u;
    return (uint8_t)((m->voice[v].chan_bit & m->channels) != 0u);
}

uint16_t bn_music_voice_period(const BN_Music *m, uint8_t v)
{
    if (!m || v >= BN_MUSIC_VOICES) return 0u;
    return (uint16_t)(m->voice[v].period & 0x0FFFu);
}

uint8_t bn_music_voice_volume(const BN_Music *m, uint8_t v)
{
    if (!m || v >= BN_MUSIC_VOICES) return 0u;
    return (uint8_t)(m->voice[v].volume > 15u ? 15u : m->voice[v].volume);
}

/* Register 7 holds disable bits: a voice sounds where its bit is clear. */
uint8_t bn_music_voice_tone(const BN_Music *m, uint8_t v)
{
    if (!m || v >= BN_MUSIC_VOICES) return 0u;
    return (uint8_t)((m->mixer & (uint8_t)(1u << v)) == 0u);
}

uint8_t bn_music_voice_noise(const BN_Music *m, uint8_t v)
{
    if (!m || v >= BN_MUSIC_VOICES) return 0u;
    return (uint8_t)((m->mixer & (uint8_t)(1u << (v + 3u))) == 0u);
}
