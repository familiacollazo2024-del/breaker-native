#include <string.h>
#include "bn_bgsprite.h"

static void put16(uint8_t *p, uint16_t v)
{
    p[0] = (uint8_t)(v >> 8);
    p[1] = (uint8_t)(v & 0xFFu);
}

static uint8_t page_pixel(const uint8_t *page, uint8_t tile,
                          uint8_t pixel_row, uint8_t x)
{
    uint16_t off = (uint16_t)((uint16_t)(tile >> 5) * 2048u +
                              (uint16_t)pixel_row * 256u +
                              (uint16_t)(tile & 31u) * 8u);
    return page[off + x];
}

int bn_bgsprite_pattern(const uint8_t *page, uint16_t map_line,
                        uint8_t tile_x, BN_BgPattern *out)
{
    uint8_t y, i, n = 0;
    uint8_t seen[BN_BGSPR_COLORS];

    if (!page || !out) return 0;
    memset(out, 0, sizeof *out);

    for (y = 0; y < BN_BGSPR_TILE; ++y) {
        /* One map line covers eight screen lines: the map line steps
         * every eight and the remainder picks the row inside the tile.
         * Reading this wrong is what made an earlier count of mine
         * sweep eight times the area it meant to. */
        uint16_t vram_y = (uint16_t)(map_line + (y >> 3));
        uint8_t  pixel_row = (uint8_t)(y & 7u);
        uint8_t  t;
        for (t = 0; t < 2u; ++t) {
            uint8_t tile = bn39_tile_at(page, vram_y, (uint8_t)(tile_x + t));
            uint8_t x;
            for (x = 0; x < 8u; ++x)
                out->color[y][t * 8u + x] =
                    page_pixel(page, tile, pixel_row, x);
        }
    }

    /* The page's colour 0 is the one that shows through, so it takes
     * sprite pen 0 whether or not it is the first one met. */
    seen[n++] = 0u;
    for (y = 0; y < BN_BGSPR_TILE; ++y) {
        uint8_t x;
        for (x = 0; x < BN_BGSPR_TILE; ++x) {
            uint8_t c = out->color[y][x], k;
            for (k = 0; k < n; ++k) if (seen[k] == c) break;
            if (k == n) {
                if (n >= BN_BGSPR_COLORS) return 0;  /* not the checker */
                seen[n++] = c;
            }
            out->pen[y][x] = k;
        }
    }
    for (i = 0; i < n; ++i) out->pen_color[i] = seen[i];
    out->colors = n;
    return 1;
}

int bn_bgsprite_move(uint8_t *data, uint32_t data_bytes,
                     uint16_t vstart, uint16_t hstart)
{
    uint16_t vstop;

    if (!data || data_bytes < BN_BGSPR_BYTES) return 0;
    vstop = (uint16_t)(vstart + BN_BGSPR_SHOWN);

    /* SPRxPOS holds the top eight bits of each, SPRxCTL the odd bits
     * left over - and bit 0 of it is the low bit of the horizontal
     * start, which is how a sprite moves one lores pixel. */
    put16(data, (uint16_t)(((vstart & 0xFFu) << 8) |
                           ((hstart >> 1) & 0xFFu)));
    put16(data + BN_BGSPR_FETCH,
          (uint16_t)(((vstop & 0xFFu) << 8) |
                     (((vstart >> 8) & 1u) << 2) |
                     (((vstop  >> 8) & 1u) << 1) |
                     (hstart & 1u)));
    return 1;
}

/* The pattern, rotated `shift` pixels to the left. Rotating rather
 * than shifting is what makes the phases seamless: the pattern is as
 * wide as the sprite, so what leaves one side is what enters the
 * other. */
static uint8_t pattern_pen(const BN_BgPattern *pat, uint8_t py,
                           uint8_t x, uint8_t shift)
{
    return pat->pen[py][(uint8_t)((x + shift) % BN_BGSPR_TILE)];
}

static int build_phase(const BN_BgPattern *pat, uint8_t *data,
                       uint16_t vstart, uint16_t hstart, uint8_t shift)
{
    uint16_t line;

    memset(data, 0, BN_BGSPR_BYTES);
    if (!bn_bgsprite_move(data, BN_BGSPR_BYTES, vstart, hstart)) return 0;

    for (line = 0; line < BN_BGSPR_LINES; ++line) {
        uint8_t *a = data + BN_BGSPR_HEAD +
                     (uint32_t)line * BN_BGSPR_FETCH * 2u;
        uint8_t *b = a + BN_BGSPR_FETCH;
        uint8_t  py = (uint8_t)(line % BN_BGSPR_TILE);
        uint8_t  x;
        for (x = 0; x < BN_BGSPR_WIDTH; ++x) {
            uint8_t pen = pattern_pen(pat, py, x, shift);
            uint8_t byte = (uint8_t)(x >> 3);
            uint8_t mask = (uint8_t)(0x80u >> (x & 7u));
            if (pen & 1u) a[byte] |= mask;
            if (pen & 2u) b[byte] |= mask;
        }
    }
    return 1;
}

uint32_t bn_bgsprite_phase_offset(uint8_t phase)
{
    return (uint32_t)(phase % BN_BGSPR_PHASES) * BN_BGSPR_BYTES;
}

int bn_bgsprite_build_phases(const BN_BgPattern *pat, uint8_t *block,
                             uint32_t block_bytes,
                             uint16_t vstart, uint16_t hstart)
{
    uint8_t k;

    if (!pat || !pat->colors || !block) return 0;
    if (block_bytes < BN_BGSPR_BLOCK) return 0;
    for (k = 0; k < BN_BGSPR_PHASES; ++k)
        if (!build_phase(pat, block + bn_bgsprite_phase_offset(k),
                         vstart, hstart, k))
            return 0;
    return 1;
}

int bn_bgsprite_build(const BN_BgPattern *pat, uint8_t *data,
                      uint32_t data_bytes,
                      uint16_t vstart, uint16_t hstart)
{

    if (!pat || !pat->colors || !data) return 0;
    if (data_bytes < BN_BGSPR_BYTES) return 0;
    /* Phase 0 is the pattern as it stands; the zero words that end the
     * list come from the clear inside build_phase. */
    return build_phase(pat, data, vstart, hstart, 0u);
}
