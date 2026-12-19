/* The palette table answers exactly what the search answered.
 *
 * render_scanline() needs the pen for all 256 pixels of every scanline
 * it draws, and bn39_pen_for_color() used to walk color_value[]
 * comparing - up to 64 comparisons a pixel, some 16 000 a line. On the
 * A1200 the scroll stage peaked at 550 of the 313 lines of a field.
 *
 * It is a table now, built once in bn39_palette_init(). This test holds
 * the table against the search it replaced, for all 256 byte values. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bn_line_renderer_bn39.h"
#include "bn_map_data.h"

static BN39_Renderer renderer;
static uint8_t *page;

/* What bn39_pen_for_color() used to do. */
static int linear_search(const BN39_Renderer *r, uint8_t c)
{
    uint8_t i;
    for (i = 0; i < r->color_count; ++i)
        if (r->color_value[i] == c) return (int)i;
    return -1;
}

int main(void)
{
    unsigned c;
    int found = 0, missing = 0;

    page = (uint8_t *)calloc(1, BN39_PAGE_BYTES);
    assert(page);
    assert(bn39_reconstruct_page(bn_map_vd1, bn_map_vd2, page,
                                 BN39_PAGE_BYTES));
    assert(bn39_palette_init(&renderer, page));
    assert(renderer.color_count > 0u &&
           renderer.color_count <= BN39_PALETTE_SIZE);

    for (c = 0; c < 256u; ++c) {
        int want = linear_search(&renderer, (uint8_t)c);
        int got = bn39_pen_for_color(&renderer, (uint8_t)c);
        if (want != got) {
            fprintf(stderr, "colour %02X: search says %d, table says %d\n",
                    c, want, got);
            assert(0 && "the table and the search disagree");
        }
        if (want >= 0) ++found; else ++missing;
    }
    /* The page does not use every byte value, and it uses more than one:
     * a test where everything or nothing is in the palette would pass
     * with a broken table. */
    assert(found == (int)renderer.color_count);
    assert(missing > 0);

    /* Every pen round-trips to the colour it came from. */
    {
        uint8_t i;
        for (i = 0; i < renderer.color_count; ++i)
            assert(bn39_pen_for_color(&renderer, renderer.color_value[i]) ==
                   (int)i);
    }

    /* A renderer nobody built answers nothing, as before - the table of a
     * zeroed struct is all zeroes and would otherwise read as pen 0. */
    {
        BN39_Renderer cold;
        memset(&cold, 0, sizeof cold);
        for (c = 0; c < 256u; ++c)
            assert(bn39_pen_for_color(&cold, (uint8_t)c) == -1);
        assert(bn39_pen_for_color(0, 0u) == -1);
    }

    printf("palette table: %d colours and %d non-colours agree with the "
           "search\n", found, missing);
    return 0;
}
