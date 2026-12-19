/* TAB_NOTAS: the semitone table the music player reads from. */
#include <assert.h>
#include <math.h>
#include <stdio.h>

#include "bn_music_notes.h"
#include "bn_audio.h"

#define PSG_CLOCK 1789772.5
#define SEMITONE  1.0594630943592953

int main(void)
{
    unsigned i;
    double a4, worst = 0.0;

    /* Periods fall monotonically: pitch rises with the note number. */
    for (i = 1; i < BN_MUSIC_NOTE_COUNT; ++i)
        assert(bn_music_notes[i] < bn_music_notes[i - 1]);

    /* Equal temperament, within what a table of 16-bit integers allows. */
    for (i = 0; i + 1 < BN_MUSIC_NOTE_COUNT; ++i) {
        double r = (double)bn_music_notes[i] / (double)bn_music_notes[i + 1];
        double off = r - SEMITONE;
        if (off < 0.0) off = -off;
        if (off > worst) worst = off;
    }
    assert(worst < 0.02);

    /* Note 57 is concert A, which is what fixes the whole tuning. */
    a4 = PSG_CLOCK / (16.0 * (double)bn_music_notes[BN_MUSIC_NOTE_A4]);
    assert(a4 > 439.0 && a4 < 441.0);

    /* Eight octaves, and an octave really is a doubling. */
    assert(BN_MUSIC_NOTE_COUNT == 96u);
    for (i = 0; i + 12u < BN_MUSIC_NOTE_COUNT; ++i) {
        double ratio = (double)bn_music_notes[i] / (double)bn_music_notes[i + 12u];
        assert(ratio > 1.96 && ratio < 2.04);
    }

    /* Every note converts to a Paula period Paula can actually play, and
     * none of them lands in the silent band reserved for the ultrasonic. */
    for (i = 0; i < BN_MUSIC_NOTE_COUNT; ++i) {
        uint16_t q = bn_audio_period_for(bn_music_notes[i]);
        assert(q >= BN_AUDIO_PERIOD_MIN);
    }

    /* And the conversion keeps the pitch: check A4 end to end. */
    {
        uint16_t q = bn_audio_period_for(bn_music_notes[BN_MUSIC_NOTE_A4]);
        double fa = 3546895.0 / ((double)BN_AUDIO_SAMPLE_BYTES * (double)q);
        double err = (fa - a4) / a4;
        if (err < 0.0) err = -err;
        assert(err < 0.01);
    }

    printf("    96 semitons, A4 = %.2f Hz, desvio maximo %.4f\n", a4, worst);
    puts("MUSIC_NOTES: PASS");
    return 0;
}
