/* Thirty-two pens against the real map - including where they lose.
 *
 * This test was first written sweeping VRAM lines 0..169 and reported
 * that 32 pens were always enough. That was wrong. bn39_tile_at masks
 * the line with 0x1FFF, so the map is 8192 VRAM lines and the sweep
 * had covered two per cent of it. Measured properly on 2026-12-19:
 * the worst position needs 48 colours and 584 of 8192 need more than
 * 32. The game starts at line 7952, inside the failing range.
 *
 * So the test now pins two things. Where the colours fit, the
 * invariant that makes the scheme usable at all: a colour on screen
 * never changes pen under the player. And the limit itself, as a
 * number, so that nobody - including a later version of me - reads
 * the module as a solved ECS renderer.
 */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "bn_pen32.h"
#include "bn_scroll_pipeline_bn40.h"
#include "bn_map_data.h"

#define VIEW   25u
#define WINDOW 34u
#define STEP   8u     /* sampling: 1024 positions spread over the map */

static uint8_t page[BN39_PAGE_BYTES];

static uint8_t page_pixel(const uint8_t *p, uint8_t t, uint8_t row, uint8_t x)
{
    uint16_t off = (uint16_t)((uint16_t)(t >> 5) * 2048u +
                              (uint16_t)row * 256u + (uint16_t)(t & 31u) * 8u);
    return p[off + x];
}

static unsigned colours_at(uint16_t line)
{
    uint8_t seen[256];
    unsigned y, tx, x, row, n = 0;
    memset(seen, 0, sizeof seen);
    for (y = 0; y < VIEW; ++y)
        for (tx = 0; tx < 32u; ++tx) {
            uint8_t t = bn39_tile_at(page, (uint16_t)(line + y), (uint8_t)tx);
            for (x = 0; x < 8u; ++x)
                for (row = 0; row < 8u; ++row) {
                    uint8_t c = page_pixel(page, t, (uint8_t)row, (uint8_t)x);
                    if (!seen[c]) { seen[c] = 1u; ++n; }
                }
        }
    return n;
}

int main(void)
{
    BN32_Pens pens;
    unsigned line, fits = 0, over = 0, worst = 0;

    assert(bn39_reconstruct_page(bn_map_vd1, bn_map_vd2, page,
                                 BN39_PAGE_BYTES));
    assert(!bn32_pens_init(&pens, 0u));     /* zero would recycle visibly */
    assert(bn32_pens_init(&pens, WINDOW));

    /* Part one: does a position fit at all? Fresh pens each time -
     * jumping across the map is not scrolling, and a stale window
     * would hold pens for colours left far behind. */
    for (line = 0; line < 8192u; line += STEP) {
        unsigned n = colours_at((uint16_t)line);
        int ok;
        if (n > worst) worst = n;
        assert(bn32_pens_init(&pens, WINDOW));
        ok = bn32_pens_claim(&pens, page, (uint16_t)line, VIEW);
        if (n > BN32_PENS) {
            /* More colours than pens: the claim must refuse, not
             * quietly drop one and draw the wrong picture. */
            assert(!ok);
            ++over;
        } else {
            assert(ok);
            ++fits;
        }
    }

    /* Part two: the invariant, over a stretch that does fit, scrolled
     * one map line at a time the way the game moves. A colour on
     * screen must never change pen under the player. */
    {
        uint8_t prev[256];
        unsigned i;
        assert(bn32_pens_init(&pens, WINDOW));
        memset(prev, BN39_PEN_NONE, sizeof prev);
        for (line = 0; line + VIEW <= 230u; ++line) {
            assert(bn32_pens_claim(&pens, page, (uint16_t)line, VIEW));
            for (i = 0; i < 256u; ++i) {
                uint8_t pen = bn32_pen_for(&pens, (uint8_t)i);
                if (pen == BN39_PEN_NONE) continue;
                assert(pen < BN32_PENS);
                if (prev[i] != BN39_PEN_NONE) assert(pen == prev[i]);
            }
            for (i = 0; i < 256u; ++i) prev[i] = bn32_pen_for(&pens, (uint8_t)i);
        }
    }

    /* The limit, as a fact. The map does NOT fit 32 pens everywhere. */
    assert(over > 0u);
    assert(worst > BN32_PENS);

    printf("pen32: %u positions fit, %u need more than %u pens "
           "(worst %u colours)\n", fits, over, BN32_PENS, worst);
    return 0;
}
