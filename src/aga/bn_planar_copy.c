#include "bn_planar_copy.h"

/* THE COPY USED TO GO BIT BY BIT.
 *
 * get_bit/put_bit for every pixel of every plane: two multiplications, four
 * shifts and a read-modify-write each. The Game Over animation's tall half
 * copies 224 pixels across six planes four times a step - 5376 of those per
 * step - and on an 020 at 14 MHz with Chip RAM in the way that is most of a
 * field for one step of an animation that wants two steps a frame. The
 * animation stopped being an animation. Reported on 2026-12-14.
 *
 * Both halves of that animation copy a rectangle to the same columns it
 * came from: only y moves in the tall half, and the wide half moves a
 * single column at a time. So there are two paths worth having:
 *
 *   - byte-aligned and a whole number of bytes wide, which the tall half
 *     always is (x 48, width 224): plain byte moves, 28 a plane a row
 *     instead of 224 read-modify-writes;
 *   - anything else: still bit by bit, but walking row pointers instead of
 *     multiplying out an address for every pixel.
 */
int bn_planar_copy_rect(const BN_PlanarTarget *target,
                        int src_x, int src_y, int dst_x, int dst_y,
                        unsigned width, unsigned height)
{
    unsigned plane, row, col;
    int y_reverse, x_reverse, aligned;
    uint16_t rb;

    if (!target || !width || !height || target->row_bytes == 0u || target->rows == 0u)
        return 0;
    if (src_x < 0 || src_y < 0 || dst_x < 0 || dst_y < 0) return 0;
    if ((unsigned)src_x + width > (unsigned)target->row_bytes * 8u ||
        (unsigned)dst_x + width > (unsigned)target->row_bytes * 8u ||
        (unsigned)src_y + height > target->rows ||
        (unsigned)dst_y + height > target->rows) return 0;
    for (plane = 0; plane < BN38_PLANES; ++plane)
        if (!target->plane[plane]) return 0;

    y_reverse = dst_y > src_y && (unsigned)dst_y < (unsigned)src_y + height;
    x_reverse = dst_y == src_y && dst_x > src_x &&
                (unsigned)dst_x < (unsigned)src_x + width;

    rb = target->row_bytes;
    aligned = ((src_x & 7) == 0) && ((dst_x & 7) == 0) && ((width & 7u) == 0u);

    for (plane = 0; plane < BN38_PLANES; ++plane) {
        uint8_t *base = target->plane[plane];

        if (aligned) {
            unsigned bytes = width >> 3;
            unsigned s_off = (unsigned)src_x >> 3;
            unsigned d_off = (unsigned)dst_x >> 3;
            for (row = 0; row < height; ++row) {
                unsigned ry = y_reverse ? height - 1u - row : row;
                uint8_t *s = base + ((unsigned)src_y + ry) * rb + s_off;
                uint8_t *d = base + ((unsigned)dst_y + ry) * rb + d_off;
                unsigned i;
                if (s == d) continue;
                /* Overlapping within one row: copy downwards so a byte is
                 * read before it is overwritten. Rows that differ cannot
                 * overlap, because a row is row_bytes apart and the strip
                 * is never wider than that. */
                if (d > s && d < s + bytes) {
                    i = bytes;
                    while (i--) d[i] = s[i];
                } else {
                    for (i = 0; i < bytes; ++i) d[i] = s[i];
                }
            }
            continue;
        }

        for (row = 0; row < height; ++row) {
            unsigned ry = y_reverse ? height - 1u - row : row;
            const uint8_t *s = base + ((unsigned)src_y + ry) * rb;
            uint8_t *d = base + ((unsigned)dst_y + ry) * rb;
            for (col = 0; col < width; ++col) {
                unsigned cx = x_reverse ? width - 1u - col : col;
                unsigned sx = (unsigned)src_x + cx;
                unsigned dx = (unsigned)dst_x + cx;
                uint8_t mask = (uint8_t)(0x80u >> (dx & 7u));
                if ((s[sx >> 3] >> (7u - (sx & 7u))) & 1u) d[dx >> 3] |= mask;
                else                                       d[dx >> 3] &= (uint8_t)~mask;
            }
        }
    }
    return 1;
}

int bn_planar_copy_column_pair(const BN_PlanarTarget *target,
                               int src_x, int dst_x0, int dst_x1,
                               int y, unsigned height)
{
    unsigned plane, row;
    uint16_t rb;
    unsigned sb, d0b, d1b;
    uint8_t smask, d0mask, d1mask;

    if (!target || !height || target->row_bytes == 0u || target->rows == 0u)
        return 0;
    if (src_x < 0 || dst_x0 < 0 || dst_x1 < 0 || y < 0) return 0;
    if ((unsigned)src_x  >= (unsigned)target->row_bytes * 8u ||
        (unsigned)dst_x0 >= (unsigned)target->row_bytes * 8u ||
        (unsigned)dst_x1 >= (unsigned)target->row_bytes * 8u) return 0;
    if ((unsigned)y + height > target->rows) return 0;
    for (plane = 0; plane < BN38_PLANES; ++plane)
        if (!target->plane[plane]) return 0;

    rb = target->row_bytes;
    sb  = (unsigned)src_x  >> 3;  smask  = (uint8_t)(0x80u >> ((unsigned)src_x  & 7u));
    d0b = (unsigned)dst_x0 >> 3;  d0mask = (uint8_t)(0x80u >> ((unsigned)dst_x0 & 7u));
    d1b = (unsigned)dst_x1 >> 3;  d1mask = (uint8_t)(0x80u >> ((unsigned)dst_x1 & 7u));

    /* The two destinations are neighbours, so seven times in eight they
     * share a byte and the pair costs one read-modify-write instead of
     * two: three memory touches a row a plane rather than five. */
    if (d0b == d1b) {
        uint8_t both = (uint8_t)(d0mask | d1mask);
        for (plane = 0; plane < BN38_PLANES; ++plane) {
            uint8_t *p = target->plane[plane] + (unsigned)y * rb;
            for (row = 0; row < height; ++row, p += rb) {
                if (p[sb] & smask) p[d0b] |= both;
                else               p[d0b] &= (uint8_t)~both;
            }
        }
        return 1;
    }

    for (plane = 0; plane < BN38_PLANES; ++plane) {
        uint8_t *p = target->plane[plane] + (unsigned)y * rb;
        for (row = 0; row < height; ++row, p += rb) {
            if (p[sb] & smask) { p[d0b] |= d0mask;  p[d1b] |= d1mask; }
            else               { p[d0b] &= (uint8_t)~d0mask;
                                 p[d1b] &= (uint8_t)~d1mask; }
        }
    }
    return 1;
}
