/* The picture drawn with 32 pens must be the picture the page asks for.
 *
 * test_pen32 proves the bookkeeping: every visible colour holds a pen,
 * and keeps the same one. This proves the part that actually reaches
 * the screen - that a scanline rendered through those pens, read back
 * out of the bitplanes and turned from pen to colour again, is the
 * original page pixel for pixel. Fidelity, not approximation: the map
 * wants 59 colours and ECS has 32, and none of them is rounded to a
 * neighbour.
 *
 * It also checks the thing that makes five bitplanes possible at all:
 * no pen may exceed 31. A pen of 32 or more needs a sixth plane, and
 * the whole point of this module is not to need one.
 *
 * SCOPE. This walks VRAM lines 0..170, a stretch where the colours do
 * fit in 32. It is not the whole map: the map is 8192 VRAM lines, and
 * 584 positions in it need more than 32 pens - see test_pen32, which
 * measures that. So what this proves is "where the pens suffice, the
 * picture is exact", not "an ECS port renders the game".
 */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "bn_pen32.h"
#include "bn_scroll_pipeline_bn40.h"
#include "bn_map_data.h"

#define VIEW   25u
#define WINDOW 34u

static uint8_t page[BN39_PAGE_BYTES];
static uint8_t planes[BN38_PLANES][40u * 272u];

static uint8_t page_pixel(const uint8_t *p, uint8_t t, uint8_t row, uint8_t x)
{
    uint16_t off = (uint16_t)((uint16_t)(t >> 5) * 2048u +
                              (uint16_t)row * 256u + (uint16_t)(t & 31u) * 8u);
    return p[off + x];
}

/* Rebuild the pen a pixel was drawn with, out of the bitplanes. */
static uint8_t pen_at(BN38_PlanarRing *ring, uint16_t y, unsigned x)
{
    unsigned bit;
    uint8_t pen = 0u;
    unsigned off = BN39_SCREEN_X_BYTE + (x >> 3);
    uint8_t mask = (uint8_t)(0x80u >> (x & 7u));
    for (bit = 0; bit < BN38_PLANES; ++bit) {
        const uint8_t *row = bn38_ring_row(ring, (uint8_t)bit, y);
        if (row[off] & mask) pen |= (uint8_t)(1u << bit);
    }
    return pen;
}

int main(void)
{
    BN39_Renderer r;
    BN32_Pens pens;
    BN38_PlanarRing ring;
    uint8_t *pp[BN38_PLANES];
    uint16_t line;
    unsigned i, checked = 0, highest_pen = 0;

    assert(bn39_reconstruct_page(bn_map_vd1, bn_map_vd2, page,
                                 BN39_PAGE_BYTES));
    assert(bn39_palette_init(&r, page));
    assert(bn32_pens_init(&pens, WINDOW));
    for (i = 0; i < BN38_PLANES; ++i) pp[i] = planes[i];

    assert(!bn32_pens_apply(&pens, NULL));

    /* Walk the map the way the stage scrolls. Every eighth line keeps
     * the run short while still crossing every pen eviction. */
    for (line = 0; line + VIEW <= 170u; line = (uint16_t)(line + 8u)) {
        uint16_t y;

        assert(bn32_pens_claim(&pens, page, line, VIEW));
        assert(bn32_pens_apply(&pens, &r));

        memset(planes, 0, sizeof planes);
        assert(bn38_ring_init(&ring, pp, 40u, 272u));

        /* One viewport: 192 screen lines, eight to a map line. */
        for (y = 0; y < 192u; ++y) {
            uint16_t ml = (uint16_t)(line + (y >> 3));
            uint8_t  row = (uint8_t)(y & 7u);
            unsigned x;

            assert(bn39_render_map_scanline(&r, page, ml, row, &ring, y));

            for (x = 0; x < BN39_WIDTH; ++x) {
                uint8_t tile = bn39_tile_at(page, ml, (uint8_t)(x >> 3));
                uint8_t want = page_pixel(page, tile, row, (uint8_t)(x & 7u));
                uint8_t pen  = pen_at(&ring, y, x);

                /* Five bitplanes, so nothing above 31 may appear. */
                assert(pen < BN32_PENS);
                if (pen > highest_pen) highest_pen = pen;

                /* And the pen must carry the colour the page wanted. */
                assert(pens.used[pen]);
                assert(pens.color[pen] == want);
                ++checked;
            }
        }
        bn32_pens_clear_dirty(&pens);
    }

    printf("pen32 render: %u pixels, highest pen %u of %u\n",
           checked, highest_pen, BN32_PENS - 1u);
    return 0;
}
