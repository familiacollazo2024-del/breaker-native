/* The line renderer writes the stage and leaves the margins alone.
 *
 * The original is 256 pixels wide and the screen is 320, so bytes 0-3
 * and 36-39 of every 40-byte row are border. They used to be cleared by
 * the renderer and written back into the screen after every copy: 8
 * bytes on each of 192 rows in six planes, 9 216 byte writes a frame.
 *
 * They now live in the ring, written once when the frontend opens, and
 * the copy to the screen brings them along. That only works while the
 * renderer keeps its hands off them - and it is also what lets a frame
 * repair the screen out of the ring instead of copying the whole field,
 * because a sprite at the right-hand edge of the field reaches into the
 * margin bytes.
 *
 * So: put a mark in the margins, render over the row, and the mark must
 * still be there. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bn_line_renderer_bn39.h"
#include "bn_map_data.h"
#include "bn_scroll_ring_bn38.h"

#define BPR   40u
#define ROWS 272u

#define LEFT  BN39_SCREEN_X_BYTE          /* 4  */
#define RIGHT (BN39_SCREEN_X_BYTE + BN39_WIDTH / 8u)   /* 36 */

static uint8_t *plane[BN38_PLANES];
static BN38_PlanarRing ring;
static BN39_Renderer renderer;
static uint8_t *page;

int main(void)
{
    uint8_t i;
    uint16_t y;
    uint32_t j;

    page = (uint8_t *)calloc(1, BN39_PAGE_BYTES);
    assert(page);
    assert(bn39_reconstruct_page(bn_map_vd1, bn_map_vd2, page,
                                 BN39_PAGE_BYTES));
    assert(bn39_palette_init(&renderer, page));

    for (i = 0; i < BN38_PLANES; ++i) {
        plane[i] = (uint8_t *)malloc((size_t)BPR * ROWS);
        assert(plane[i]);
        /* A mark the renderer must not touch, different in every byte so
         * a wrong one is easy to name. */
        for (j = 0; j < (uint32_t)BPR * ROWS; ++j)
            plane[i][j] = (uint8_t)(0xA0u + (j % 40u));
    }
    {
        uint8_t *p6[BN38_PLANES];
        for (i = 0; i < BN38_PLANES; ++i) p6[i] = plane[i];
        assert(bn38_ring_init(&ring, p6, BPR, ROWS));
    }

    /* Every row of the window, at a few phases of the ring. */
    for (y = 0; y < BN39_VISIBLE_LINES; ++y)
        assert(bn39_render_map_scanline(&renderer, page,
                                        (uint16_t)(0x1F18u + y), 0u, &ring, y));
    ring.origin_row = 137u;
    for (y = 0; y < BN39_VISIBLE_LINES; ++y)
        assert(bn39_render_map_scanline(&renderer, page,
                                        (uint16_t)(0x1F18u + y), 3u, &ring, y));

    for (i = 0; i < BN38_PLANES; ++i) {
        uint16_t row;
        for (row = 0; row < ROWS; ++row) {
            const uint8_t *r = plane[i] + (size_t)row * BPR;
            uint8_t b;
            for (b = 0; b < BPR; ++b) {
                int margin = (b < LEFT) || (b >= RIGHT);
                if (!margin) continue;
                if (r[b] == (uint8_t)(0xA0u + b)) continue;
                fprintf(stderr,
                        "plane %u row %u byte %u: margin was %02X, now %02X\n",
                        i, row, b, (uint8_t)(0xA0u + b), r[b]);
                assert(0 && "the renderer wrote into the margins");
            }
        }
    }

    /* And it really did draw: at least one field byte changed. */
    {
        int drew = 0;
        uint16_t row;
        for (row = 0; row < BN39_VISIBLE_LINES && !drew; ++row) {
            uint8_t b;
            for (b = LEFT; b < RIGHT; ++b)
                if (plane[0][(size_t)row * BPR + b] != (uint8_t)(0xA0u + b)) {
                    drew = 1;
                    break;
                }
        }
        assert(drew && "the renderer drew nothing, so the test proves nothing");
    }

    printf("renderer margins: the stage is drawn and the margins are left "
           "alone\n");
    return 0;
}
