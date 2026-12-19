#ifndef BN_SPRITE_AGA32_BN20_H
#define BN_SPRITE_AGA32_BN20_H

#include <stdint.h>

#define BN_AGA_SPRITE32_WIDTH              32u
#define BN_AGA_SPRITE32_WORDS_PER_LINE     4u
#define BN_AGA_SPRITE32_HEADER_WORDS       4u
#define BN_AGA_SPRITE32_TERMINATOR_WORDS   4u
#define BN_AGA_SPRITE32_MAX_HEIGHT         255u
#define BN_AGA_SPRITE32_ATTACH_BIT         0x0080u
#define BN_AGA_FMODE_SPRITE_WIDTH_MASK     0xC000u
#define BN_AGA_FMODE_SPRITE_WIDTH_32       0x4000u

/* One 32-pixel-wide, two-plane AGA sprite channel. The data stream is
 * header [POS,0,CTL,0], then 4 words per row (DATA0,DATA1,DATB0,DATB1),
 * then a four-word zero terminator. Use a 4-byte-aligned Chip RAM buffer. */
uint32_t bn_aga_sprite32_stream_bytes(uint16_t height);

/* Encode a 32xheight image with 4-bit pen indices into an attached pair.
 * even_stream carries color bits 0-1; odd_stream carries bits 2-3.
 * Both output buffers must be 4-byte aligned and reside in Chip RAM before DMA.
 * The encoder writes zero headers; call set_position after encoding. */
int bn_aga_sprite32_encode_attached(uint8_t *even_stream,
                                    uint32_t even_capacity,
                                    uint8_t *odd_stream,
                                    uint32_t odd_capacity,
                                    const uint8_t *pixels_32wide,
                                    uint16_t height);

/* Write matching POS/CTL words; ATTACH is set only in the odd channel.
 * vstop is vstart + height (the first scanline after the sprite). */
int bn_aga_sprite32_set_position(uint8_t *even_stream,
                                 uint32_t even_capacity,
                                 uint8_t *odd_stream,
                                 uint32_t odd_capacity,
                                 uint16_t height,
                                 uint16_t vstart,
                                 uint16_t hstart);

/* Preserve unrelated FMODE/BPLCON4 bits while selecting 32px sprite fetch
 * and an AGA 16-color sprite bank for even/odd channels. Attached pairs use
 * the odd-sprite bank (OSPRM) for their 16-color pens. */
uint16_t bn_aga_fmode_set_sprite32(uint16_t current_fmode);
uint16_t bn_aga_bplcon4_set_sprite_banks(uint16_t current_bplcon4,
                                         uint8_t even_bank,
                                         uint8_t odd_bank);

#endif
