#include "bn_sprite_aga32_bn20.h"
#include <stddef.h>

static void bn_put_be16(uint8_t *p, uint16_t value)
{
    p[0] = (uint8_t)(value >> 8);
    p[1] = (uint8_t)value;
}

static void bn_put_header(uint8_t *stream, uint16_t pos, uint16_t ctl)
{
    bn_put_be16(stream + 0u, pos);
    bn_put_be16(stream + 2u, 0u);
    bn_put_be16(stream + 4u, ctl);
    bn_put_be16(stream + 6u, 0u);
}

uint32_t bn_aga_sprite32_stream_bytes(uint16_t height)
{
    if (height == 0u || height > BN_AGA_SPRITE32_MAX_HEIGHT) return 0u;
    return 16u + ((uint32_t)height * 8u);
}

static uint16_t bn_plane_word(const uint8_t *row, uint8_t chunk,
                              uint8_t plane)
{
    uint8_t x;
    uint16_t word = 0u;
    for (x = 0; x < 16u; ++x) {
        uint8_t pixel = row[(uint16_t)chunk * 16u + x];
        if (pixel & (uint8_t)(1u << plane))
            word |= (uint16_t)(0x8000u >> x);
    }
    return word;
}

int bn_aga_sprite32_encode_attached(uint8_t *even_stream,
                                    uint32_t even_capacity,
                                    uint8_t *odd_stream,
                                    uint32_t odd_capacity,
                                    const uint8_t *pixels_32wide,
                                    uint16_t height)
{
    uint32_t needed = bn_aga_sprite32_stream_bytes(height);
    uint16_t y;
    if (even_stream == 0 || odd_stream == 0 || pixels_32wide == 0 || needed == 0u)
        return -1;
    if (even_capacity < needed || odd_capacity < needed) return -2;
    if ((((uintptr_t)even_stream) & 3u) != 0u || (((uintptr_t)odd_stream) & 3u) != 0u)
        return -3;
    {
        uint32_t i;
        for (i = 0; i < ((uint32_t)height * 32u); ++i)
            if (pixels_32wide[i] > 15u) return -4;
    }

    /* Four-word header; position is filled later by set_position(). */
    for (y = 0; y < 8u; ++y) {
        even_stream[y] = 0u;
        odd_stream[y] = 0u;
    }

    for (y = 0; y < height; ++y) {
        const uint8_t *row = pixels_32wide + ((uint32_t)y * 32u);
        uint32_t offset = 8u + ((uint32_t)y * 8u);
        uint8_t plane;
        uint8_t chunk;
        for (plane = 0; plane < 2u; ++plane) {
            for (chunk = 0; chunk < 2u; ++chunk) {
                uint16_t word = bn_plane_word(row, chunk, plane);
                uint32_t wi = (uint32_t)plane * 2u + chunk;
                bn_put_be16(even_stream + offset + wi * 2u, word);
            }
        }
        for (plane = 0; plane < 2u; ++plane) {
            for (chunk = 0; chunk < 2u; ++chunk) {
                uint16_t word = bn_plane_word(row, chunk, (uint8_t)(plane + 2u));
                uint32_t wi = (uint32_t)plane * 2u + chunk;
                bn_put_be16(odd_stream + offset + wi * 2u, word);
            }
        }
    }

    /* The zero terminators are already present in the caller's cleared
     * buffers only if they were cleared; write them explicitly. */
    {
        uint32_t end = 8u + ((uint32_t)height * 8u);
        uint8_t i;
        for (i = 0; i < 8u; ++i) {
            even_stream[end + i] = 0u;
            odd_stream[end + i] = 0u;
        }
    }
    return 0;
}

int bn_aga_sprite32_set_position(uint8_t *even_stream,
                                 uint32_t even_capacity,
                                 uint8_t *odd_stream,
                                 uint32_t odd_capacity,
                                 uint16_t height,
                                 uint16_t vstart,
                                 uint16_t hstart)
{
    uint32_t needed = bn_aga_sprite32_stream_bytes(height);
    uint16_t vstop;
    uint16_t pos;
    uint16_t ctl;
    if (even_stream == 0 || odd_stream == 0 || needed == 0u) return -1;
    if (even_capacity < needed || odd_capacity < needed) return -2;
    if ((((uintptr_t)even_stream) & 3u) != 0u || (((uintptr_t)odd_stream) & 3u) != 0u)
        return -3;
    if (vstart > 0x1FFu || hstart > 0x1FFu) return -4;
    vstop = (uint16_t)(vstart + height);
    if (vstop > 0x1FFu) return -4;

    pos = (uint16_t)(((vstart & 0xFFu) << 8) | ((hstart >> 1) & 0xFFu));
    /* CTL: VSTOP[8] is bit 1, ATTACH is bit 7, VSTART[8] is bit 2,
     * HSTART[0] is bit 0. */
    ctl = (uint16_t)(((vstop & 0xFFu) << 8) |
                     (((vstop >> 8) & 1u) << 1) |
                     (((vstart >> 8) & 1u) << 2) |
                     (hstart & 1u));
    bn_put_header(even_stream, pos, ctl);
    bn_put_header(odd_stream, pos, (uint16_t)(ctl | BN_AGA_SPRITE32_ATTACH_BIT));
    return 0;
}

uint16_t bn_aga_fmode_set_sprite32(uint16_t current_fmode)
{
    return (uint16_t)((current_fmode & (uint16_t)~BN_AGA_FMODE_SPRITE_WIDTH_MASK) |
                      BN_AGA_FMODE_SPRITE_WIDTH_32);
}

uint16_t bn_aga_bplcon4_set_sprite_banks(uint16_t current_bplcon4,
                                         uint8_t even_bank,
                                         uint8_t odd_bank)
{
    uint16_t banks = (uint16_t)(((uint16_t)(even_bank & 0x0Fu) << 4) |
                                (uint16_t)(odd_bank & 0x0Fu));
    return (uint16_t)((current_bplcon4 & 0xFF00u) | banks);
}
