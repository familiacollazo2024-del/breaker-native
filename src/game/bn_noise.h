#ifndef BN_NOISE_H
#define BN_NOISE_H

/* The PSG's noise generator, so Paula can play it.
 *
 * The AY-3-8910 makes noise with a 17-bit shift register: the bit shifted in
 * is bit 0 exclusive-or bit 3, and the output is bit 0. Paula has no noise
 * of its own, so the sequence is rendered into a sample and looped. Because
 * the register is deterministic this is the chip's own noise, not a
 * substitute for it.
 *
 * MUS_INICIA sets the noise period to 1 and nothing ever changes it, so one
 * fixed sample serves the whole game.
 *
 * Two practical points. The register seeded with 1 opens on a long run of
 * zeros - on the real chip that is over in a few microseconds, but a short
 * looping sample would turn it into an audible thump, so the fill starts
 * BN_NOISE_WARMUP steps in. And the loop length itself is a pitch: 4096
 * bytes at the playback rate puts it near 5 Hz, below hearing, where 512
 * would have buzzed at 43 Hz. */

#include <stdint.h>

#define BN_NOISE_LFSR_SEED 1ul
#define BN_NOISE_WARMUP    1024u

/* Fill count bytes with the generator's output as a +-127 square. */
void bn_noise_fill(int8_t *dst, uint16_t count);

/* A single tone/noise AY mixer output, sampled over 512 tone cycles.
 * Paula replays it at the tone's sample rate; the long loop lets the noise
 * evolve independently instead of replacing the tone for the whole note. */
void bn_noise_mix_tone_fill(int8_t *dst, uint16_t count, uint32_t seed);

/* One step of the register, exposed so the host can check it. */
uint32_t bn_noise_step(uint32_t lfsr);

#endif
