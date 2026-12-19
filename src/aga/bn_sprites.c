#include "bn_sprites.h"
#include "bn_line_renderer_bn39.h"

uint8_t bn_sprite_paddle_base(uint8_t raq_largura)
{
    /* RAQ_LARGURA runs #08..#20, normal #18. */
    if (raq_largura >= 0x20u) return BN_SPR_PADDLE_WIDE;
    if (raq_largura >= 0x18u) return BN_SPR_PADDLE_NORMAL;
    return BN_SPR_PADDLE_NARROW;
}

/* One sprite row is sixteen pixels, so once the low three bits of x have
 * shifted them they occupy exactly three bytes of a plane. Writing those
 * three bytes is the whole job: the pixel-at-a-time version did a
 * read-modify-write of all six planes for every lit pixel, which for a
 * full 16x16 sprite is 1536 byte accesses against the 288 of this one.
 *
 * The result is identical to the pixel loop, clipping included. Both skip
 * whole bytes and never parts of one: a byte whose index is negative
 * holds only pixels left of the screen, and one at or past row_bytes only
 * pixels right of it. test_sprite_draw_rows holds the two side by side
 * over every x and y a sprite can take. */
int bn_sprite_draw(const BN_PlanarTarget *t, const uint8_t *page,
                   uint8_t pattern, int x, int y, uint8_t pen)
{
    uint8_t row, bit, k;
    int drawn = 0;
    int b0;
    uint8_t shift;

    if (!t || !page) return 0;

    /* Arithmetic shift and mask, so a sprite hanging off the left edge
     * still lands on the byte that holds it: x = -3 gives byte -1 and
     * shift 5, and -1 * 8 + 5 is -3. */
    b0 = x >> 3;
    shift = (uint8_t)(x & 7);

    for (row = 0; row < 16u; ++row) {
        int py = y + (int)row;
        uint16_t bits;
        uint32_t span;
        uint16_t base;

        if (py < 0 || (uint16_t)py >= t->rows) continue;
        bits = bn39_sprite_row(page, pattern, row);
        if (bits == 0u) continue;

        span = (uint32_t)bits << (16u - shift);
        base = (uint16_t)((uint16_t)py * t->row_bytes);

        for (k = 0; k < 3u; ++k) {
            int bx = b0 + (int)k;
            uint8_t mask = (uint8_t)(span >> (24u - k * 8u));
            uint16_t at;

            if (mask == 0u) continue;
            if (bx < 0 || (uint16_t)bx >= t->row_bytes) continue;

            at = (uint16_t)(base + (uint16_t)bx);
            for (bit = 0; bit < BN38_PLANES; ++bit) {
                if ((pen & (uint8_t)(1u << bit)) != 0u) t->plane[bit][at] |= mask;
                else                                    t->plane[bit][at] &= (uint8_t)~mask;
            }
            drawn = 1;
        }
    }
    return drawn;
}

void bn_sprite_paddle(const BN_PlanarTarget *t, const uint8_t *page,
                      int x, int y, uint8_t raq_largura,
                      uint8_t pen_back, uint8_t pen_front)
{
    uint8_t a = bn_sprite_paddle_base(raq_largura);
    int sx = x - BN_SPR_ORIGIN;
    int sy = y - BN_SPR_ORIGIN;

    /* Slots 4-7 first: a higher slot number is behind. */
    (void)bn_sprite_draw(t, page, a, sx, sy, pen_back);
    (void)bn_sprite_draw(t, page, (uint8_t)(a + 4u), sx + BN_SPR_SECOND, sy, pen_back);
    (void)bn_sprite_draw(t, page, (uint8_t)(a + 0x20u), sx, sy, pen_front);
    (void)bn_sprite_draw(t, page, (uint8_t)(a + 0x24u), sx + BN_SPR_SECOND, sy, pen_front);
}

void bn_sprite_ball(const BN_PlanarTarget *t, const uint8_t *page,
                    int x, int y, uint8_t frame,
                    uint8_t pen_back, uint8_t pen_front)
{
    int sx = x - BN_SPR_ORIGIN;
    int sy = y - BN_SPR_ORIGIN;
    uint8_t pat;

    if (frame >= BN_SPR_BALL_FRAMES) frame = 0u;
    pat = (uint8_t)(BN_SPR_BALL_FIRST + frame * BN_SPR_BALL_STEP);

    (void)bn_sprite_draw(t, page, BN_SPR_BALL_BACK, sx, sy, pen_back);
    (void)bn_sprite_draw(t, page, pat, sx, sy, pen_front);
}
