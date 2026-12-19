#include "bn_game_over_anim.h"
#include "bn_planar_copy.h"

/* The four COPY_VRAM calls of AD44, which between them write both halves
 * of the picture: rows #68+2d and #69+2d take row #68+d, rows #67-2d and
 * #66-2d take row #67-d. The strip copied is x #10 wide #E0, the whole of
 * the picture bar its brick frame. */
#define TALL_X      0x10
#define TALL_W      0xE0u
#define TALL_TOP    0x67
#define TALL_BOTTOM 0x68

/* AE08, the same the other way: columns #80+2d and #81+2d take column
 * #80+d, columns #7F-2d and #7E-2d take column #7F-d, each #AE tall from
 * y #10. */
#define WIDE_Y      0x10
#define WIDE_H      0xAEu
#define WIDE_LEFT   0x7F
#define WIDE_RIGHT  0x80

void bn_game_over_tall_step(const BN_PlanarTarget *t, int field_x, int d)
{
    int x = field_x + TALL_X;

    if (!t || d < 0) return;
    bn_planar_copy_rect(t, x, TALL_BOTTOM + d,                 /* AD7E */
                           x, TALL_BOTTOM + 1 + 2 * d, TALL_W, 1u);
    bn_planar_copy_rect(t, x, TALL_TOP - d,                    /* ADA8 */
                           x, TALL_TOP - 1 - 2 * d, TALL_W, 1u);
    bn_planar_copy_rect(t, x, TALL_BOTTOM + d,                 /* ADD2 */
                           x, TALL_BOTTOM + 2 * d, TALL_W, 1u);
    bn_planar_copy_rect(t, x, TALL_TOP - d,                    /* ADFC */
                           x, TALL_TOP - 2 * d, TALL_W, 1u);
}

/* The original's four COPY_VRAM calls are two pairs: AE3C and AE84 both
 * read column #80+d, AE60 and AEA8 both read column #7F-d. Read once and
 * written twice, each pair costs two thirds of what it did, and the four
 * writes land on the same columns in the same state - the two destinations
 * of a pair are #2d and #2d+1, never the source, except at d = 0 where the
 * source is written back unchanged. */
void bn_game_over_wide_step(const BN_PlanarTarget *t, int field_x, int d)
{
    if (!t || d < 0) return;
    bn_planar_copy_column_pair(t, field_x + WIDE_RIGHT + d,         /* AE3C */
                                  field_x + WIDE_RIGHT + 1 + 2 * d, /* AE84 */
                                  field_x + WIDE_RIGHT + 2 * d,
                                  WIDE_Y, WIDE_H);
    bn_planar_copy_column_pair(t, field_x + WIDE_LEFT - d,          /* AE60 */
                                  field_x + WIDE_LEFT - 1 - 2 * d,  /* AEA8 */
                                  field_x + WIDE_LEFT - 2 * d,
                                  WIDE_Y, WIDE_H);
}
