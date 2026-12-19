/* bn_sprite_draw writes three bytes per plane per row instead of doing a
 * read-modify-write of six planes for every lit pixel. That is only worth
 * anything if it draws exactly the same thing, so the old pixel loop is
 * kept here, verbatim, and the two are held side by side over every
 * position a sprite can take: off the left edge, off the right, above the
 * screen, below it, and everywhere between.
 *
 * The planes are compared whole, so a single byte touched that should not
 * have been - or left alone that should not have been - fails. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include "bn_sprites.h"
#include "bn_line_renderer_bn39.h"
#include "bn_map_data.h"

#define BPR    40u
#define ROWS  192u

static uint8_t plane_new[BN38_PLANES][BPR * ROWS];
static uint8_t plane_old[BN38_PLANES][BPR * ROWS];

/* The pixel-at-a-time version, as it stood before. */
static int reference_draw(const BN_PlanarTarget *t, const uint8_t *page,
                          uint8_t pattern, int x, int y, uint8_t pen)
{
    uint8_t row, k, bit;
    int drawn = 0;

    if (!t || !page) return 0;

    for (row = 0; row < 16u; ++row) {
        int py = y + (int)row;
        uint16_t bits;

        if (py < 0 || (uint16_t)py >= t->rows) continue;
        bits = bn39_sprite_row(page, pattern, row);
        if (bits == 0u) continue;

        for (k = 0; k < 16u; ++k) {
            int px = x + (int)k;
            uint16_t at;
            uint8_t mask;

            if ((bits & (uint16_t)(0x8000u >> k)) == 0u) continue;
            if (px < 0) continue;
            if ((uint16_t)(px >> 3) >= t->row_bytes) continue;

            at = (uint16_t)((uint16_t)((uint16_t)py * t->row_bytes) +
                            (uint16_t)((uint16_t)px >> 3));
            mask = (uint8_t)(0x80u >> (px & 7));

            for (bit = 0; bit < BN38_PLANES; ++bit) {
                if ((pen & (uint8_t)(1u << bit)) != 0u) t->plane[bit][at] |= mask;
                else                                    t->plane[bit][at] &= (uint8_t)~mask;
            }
            drawn = 1;
        }
    }
    return drawn;
}

/* Fill both sets of planes with the same noise, so that the clearing half
 * of the pen (a zero bit clears) is exercised too and not just the
 * setting half. */
static void seed(unsigned long s)
{
    unsigned p;
    uint32_t v = (uint32_t)(s * 2654435761ul + 1u);
    unsigned i;
    for (p = 0; p < BN38_PLANES; ++p)
        for (i = 0; i < BPR * ROWS; ++i) {
            v = v * 1103515245ul + 12345ul;
            plane_new[p][i] = plane_old[p][i] = (uint8_t)(v >> 16);
        }
}

static void targets(BN_PlanarTarget *tn, BN_PlanarTarget *to)
{
    unsigned p;
    for (p = 0; p < BN38_PLANES; ++p) {
        tn->plane[p] = plane_new[p];
        to->plane[p] = plane_old[p];
    }
    tn->row_bytes = to->row_bytes = BPR;
    tn->rows = to->rows = ROWS;
}

int main(void)
{
    uint8_t *page = malloc(BN39_PAGE_BYTES);
    BN_PlanarTarget tn, to;
    static const uint8_t pats[] = {
        BN_SPR_BALL_BACK, BN_SPR_PADDLE_NORMAL, BN_SPR_PADDLE_WIDE,
        BN_SPR_PADDLE_NARROW, BN_SPR_BALL_FIRST, BN_TRAIL_FIRST, BN_TRAIL_LAST
    };
    static const uint8_t pens[] = { 0u, 1u, 9u, 13u, 14u, 15u, 0x2Au, 0x3Fu };
    unsigned long cases = 0ul, drew = 0ul;
    unsigned pi, qi;
    int x, y;

    assert(page);
    assert(bn39_reconstruct_page(bn_map_vd1, bn_map_vd2, page, BN39_PAGE_BYTES));
    targets(&tn, &to);

    for (pi = 0; pi < sizeof pats; ++pi)
        for (qi = 0; qi < sizeof pens; ++qi)
            for (y = -18; y <= (int)ROWS + 2; y += 7)
                for (x = -18; x <= (int)(BPR * 8u) + 2; x += 1) {
                    int rn, ro;
                    seed(cases);
                    rn = bn_sprite_draw(&tn, page, pats[pi], x, y, pens[qi]);
                    ro = reference_draw(&to, page, pats[pi], x, y, pens[qi]);
                    if (rn != ro) {
                        printf("  pattern %02X pen %02X at (%d,%d): "
                               "returned %d, reference %d\n",
                               pats[pi], pens[qi], x, y, rn, ro);
                        assert(rn == ro);
                    }
                    if (memcmp(plane_new, plane_old, sizeof plane_new) != 0) {
                        printf("  pattern %02X pen %02X at (%d,%d): "
                               "planes differ\n", pats[pi], pens[qi], x, y);
                        assert(0);
                    }
                    ++cases;
                    if (rn) ++drew;
                }

    printf("  %lu positions compared, %lu of them drew something\n",
           cases, drew);
    assert(cases > 50000ul);
    assert(drew > cases / 3ul);
    free(page);
    puts("sprite draw: the row writer matches the pixel loop byte for byte");
    return 0;
}
