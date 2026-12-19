#include "bn_brick_erase.h"

/* Same tile addressing the line renderer uses: the pattern area starts at
 * page offset 0, a tile's bank is bits 7..5 and its column is bits 4..0. */
static uint16_t tile_row_base(uint8_t tile, uint8_t pixel_row)
{
    return (uint16_t)((uint16_t)(tile >> 5) * 2048u +
                      (uint16_t)pixel_row * 256u +
                      (uint16_t)(tile & 31u) * 8u);
}

static int erase_half(const BN39_Renderer *r, const uint8_t *page,
                      BN38_PlanarRing *ring, uint8_t x, uint8_t y,
                      uint8_t tile_left, uint8_t tile_right)
{
    uint16_t off = (uint16_t)(BN39_SCREEN_X_BYTE + ((uint16_t)x >> 3));
    uint8_t row;

    if ((uint16_t)(off + 1u) >= ring->row_bytes) return 0;

    for (row = 0; row < 8u; ++row) {
        uint8_t plane_byte[BN38_PLANES][2];
        uint16_t screen_y = (uint16_t)((uint16_t)(y + row) & 0xFFu);
        uint8_t half, bit, px;

        for (bit = 0; bit < BN38_PLANES; ++bit) {
            plane_byte[bit][0] = 0u;
            plane_byte[bit][1] = 0u;
        }

        for (half = 0; half < 2u; ++half) {
            uint8_t  tile = half ? tile_right : tile_left;
            uint16_t base = tile_row_base(tile, row);
            /* Where the background is drawn by the hardware sprites, a
             * cleared brick has to leave colour 0 behind, not a repaint
             * of the checker: painting it put the bitplanes' own
             * pattern on top of the sprites, so every brick the ball
             * broke left a blue square sitting over the background.
             * Seen in play on the A1200, 2026-12-15. */
            if (r->bg_transparent && r->bg_tile[tile]) continue;
            for (px = 0; px < 8u; ++px) {
                int pen = bn39_pen_for_color(r, page[base + px]);
                uint8_t mask = (uint8_t)(0x80u >> px);
                if (pen < 0) return 0; /* empty-cell tile outside the palette */
                for (bit = 0; bit < BN38_PLANES; ++bit) {
                    if (((uint8_t)pen & (uint8_t)(1u << bit)) != 0u)
                        plane_byte[bit][half] |= mask;
                }
            }
        }

        /* The brick is byte aligned, so each plane row is exactly two stores.
         * They assign rather than OR: the old brick bits must disappear. */
        for (bit = 0; bit < BN38_PLANES; ++bit) {
            uint8_t *dst = bn38_ring_row(ring, bit, screen_y);
            if (!dst) return 0;
            dst[off] = plane_byte[bit][0];
            dst[off + 1u] = plane_byte[bit][1];
        }
    }
    return 1;
}

int bn_brick_erase_at(const BN39_Renderer *r, const uint8_t *page,
                      BN38_PlanarRing *ring, uint8_t x, uint8_t y)
{
    if (!r || !r->initialized || !page || !ring || !ring->initialized) return 0;
    if ((x & 7u) != 0u) return 0; /* TIJOLO_X is always a cell boundary */

    /* B7C4: upper half at TIJOLO_Y. */
    if (!erase_half(r, page, ring, x, y,
                    BN_BRICK_TILE_TOP_LEFT, BN_BRICK_TILE_TOP_RIGHT))
        return 0;

    /* B7F7: lower half at (TIJOLO_Y + 8) & #FF - the original masks to 8 bits. */
    if (!erase_half(r, page, ring, x, (uint8_t)((y + 8u) & 0xFFu),
                    BN_BRICK_TILE_BOTTOM_LEFT, BN_BRICK_TILE_BOTTOM_RIGHT))
        return 0;

    return 1;
}

int bn_brick_erase_pending(const BN39_Renderer *r, const uint8_t *page,
                           BN38_PlanarRing *ring, const BN_GameState *game)
{
    if (!game || !game->brick_erase_pending) return 0;
    return bn_brick_erase_at(r, page, ring,
                             game->pending_brick_x, game->pending_brick_y);
}
