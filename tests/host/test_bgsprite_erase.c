/* A cleared brick must leave a hole, not a repaint of the checker.
 *
 * The background is drawn by the hardware sprites, which sit BEHIND the
 * bitplanes; the planes show them through colour 0. bn_brick_erase_at
 * fills a cleared brick with the empty-cell tiles, and those tiles are
 * the checker - so with the hole on it has to write zero instead, or
 * every brick the ball breaks leaves the bitplanes' own blue square
 * sitting on top of the sprites. That is exactly what happened in play
 * on the A1200 on 2026-12-15. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "bn_brick_erase.h"
#include "bn_scroll_pipeline_bn40.h"
#include "bn_map_data.h"

static uint8_t page[BN39_PAGE_BYTES];
static uint8_t planes[BN38_PLANES][40u * 272u];

static unsigned painted(BN38_PlanarRing *ring, uint8_t x, uint8_t y)
{
    unsigned n = 0, p, row;
    for (p = 0; p < BN38_PLANES; ++p)
        for (row = 0; row < 16u; ++row) {
            const uint8_t *r = bn38_ring_row(ring, (uint8_t)p,
                                             (uint16_t)((y + row) & 0xFFu));
            unsigned off = BN39_SCREEN_X_BYTE + (x >> 3);
            if (r[off]) ++n;
            if (r[off + 1u]) ++n;
        }
    return n;
}

int main(void)
{
    BN39_Renderer r;
    BN38_PlanarRing ring;
    uint8_t *pp[BN38_PLANES];
    unsigned i, with_checker, with_hole;

    assert(bn39_reconstruct_page(bn_map_vd1, bn_map_vd2, page,
                                 BN39_PAGE_BYTES));
    assert(bn39_palette_init(&r, page));
    for (i = 0; i < BN38_PLANES; ++i) pp[i] = planes[i];

    /* The empty-cell tiles the erase paints really are the background's,
     * which is the whole reason this matters. */
    assert(bn39_set_bg_transparent(&r, page, 0u, 1u));
    assert(r.bg_tile[BN_BRICK_TILE_TOP_LEFT]);
    assert(r.bg_tile[BN_BRICK_TILE_TOP_RIGHT]);
    assert(r.bg_tile[BN_BRICK_TILE_BOTTOM_LEFT]);
    assert(r.bg_tile[BN_BRICK_TILE_BOTTOM_RIGHT]);

    /* Hole off: the erase paints the checker, as it always did. */
    r.bg_transparent = 0u;
    memset(planes, 0, sizeof planes);
    assert(bn38_ring_init(&ring, pp, 40u, 272u));
    assert(bn_brick_erase_at(&r, page, &ring, 64u, 32u));
    with_checker = painted(&ring, 64u, 32u);
    assert(with_checker > 0u);

    /* Hole on: nothing is left behind for the sprites to fight with. */
    r.bg_transparent = 1u;
    memset(planes, 0, sizeof planes);
    assert(bn38_ring_init(&ring, pp, 40u, 272u));
    assert(bn_brick_erase_at(&r, page, &ring, 64u, 32u));
    with_hole = painted(&ring, 64u, 32u);
    assert(with_hole == 0u);

    /* And it still clears what a brick had put there. */
    memset(planes, 0xFF, sizeof planes);
    assert(bn38_ring_init(&ring, pp, 40u, 272u));
    assert(bn_brick_erase_at(&r, page, &ring, 64u, 32u));
    assert(painted(&ring, 64u, 32u) == 0u);

    printf("bgsprite erase: checker %u bytes painted, hole %u\n",
           with_checker, with_hole);
    return 0;
}
