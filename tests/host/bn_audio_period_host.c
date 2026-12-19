/* bn_audio_period_for() lives in src/amiga/bn_audio.c, which needs the Amiga
 * libraries. The conversion itself is pure arithmetic, so this is the same
 * function compiled for the host - kept beside the test that uses it, and
 * pinned to the original by test_sound.c, which recomputes it independently. */
#include "bn_audio.h"

uint16_t bn_audio_period_for(uint16_t psg_period)
{
    uint32_t q;
    if (psg_period <= 1u) return 0u;
    q = ((uint32_t)psg_period * 1015ul) >> 8;
    if (q < BN_AUDIO_PERIOD_MIN) q = BN_AUDIO_PERIOD_MIN;
    if (q > 0xFFFFul) q = 0xFFFFul;
    return (uint16_t)q;
}
