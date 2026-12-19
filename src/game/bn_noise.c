#include "bn_noise.h"

uint32_t bn_noise_step(uint32_t lfsr)
{
    /* 17 bits; the new top bit is bit 0 xor bit 3. */
    uint32_t feed = (lfsr ^ (lfsr >> 3)) & 1ul;
    return (uint32_t)(((lfsr >> 1) | (feed << 16)) & 0x1FFFFul);
}

void bn_noise_fill(int8_t *dst, uint16_t count)
{
    uint32_t lfsr = BN_NOISE_LFSR_SEED;
    uint16_t i;

    if (!dst) return;
    for (i = 0; i < BN_NOISE_WARMUP; ++i) lfsr = bn_noise_step(lfsr);
    for (i = 0; i < count; ++i) {
        dst[i] = (lfsr & 1ul) ? (int8_t)127 : (int8_t)-127;
        lfsr = bn_noise_step(lfsr);
    }
}


void bn_noise_mix_tone_fill(int8_t *dst, uint16_t count, uint32_t seed)
{
    uint32_t lfsr;
    uint16_t i;

    if (!dst) return;
    lfsr = seed & 0x1FFFFul;
    if (lfsr == 0ul) lfsr = BN_NOISE_LFSR_SEED;
    for (i = 0; i < BN_NOISE_WARMUP; ++i) lfsr = bn_noise_step(lfsr);

    /* The original AY mixer is a logical AND: with both generators enabled,
     * the tone's high half-cycle passes only while noise is high. The PSG
     * output is unipolar; these 3:1 signed levels preserve its AC-coupled
     * duty-cycle balance without clipping Paula's signed 8-bit sample. */
    for (i = 0; i < count; ++i) {
        uint8_t tone_high = (uint8_t)((i & 7u) < 4u);
        uint8_t noise_high = (uint8_t)(lfsr & 1ul);
        dst[i] = (tone_high && noise_high) ? (int8_t)95 : (int8_t)-32;
        lfsr = bn_noise_step(lfsr);
    }
}
