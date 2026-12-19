#include "bn_sprite_blit_plan.h"
#include "bn_line_renderer_bn39.h"

int bn_sprite_blit_plan(const BN_PlanarTarget *t, uint8_t pattern,
                        int x, int y, BN_SpriteBlitPlan *plan)
{
    int word, first_byte;
    int top, bottom;

    if (!t || !plan) return 0;
    if (pattern >= (uint8_t)BN_SPRBLIT_PATTERNS) return 0;
    if (t->row_bytes < BN_SPRBLIT_ROW_BYTES) return 0;

    /* Arithmetic shift, so a sprite hanging off the left edge gives the
     * word that holds it and a shift inside that word - the same reading
     * bn_sprite_draw() makes of x >> 3 and x & 7, one step coarser. */
    word = x >> 4;
    first_byte = word * 2;
    if (first_byte < 0) return 0;
    if ((uint32_t)first_byte + BN_SPRBLIT_ROW_BYTES > (uint32_t)t->row_bytes)
        return 0;

    top = y;
    if (top < 0) top = 0;
    bottom = y + 16;
    if (bottom > (int)t->rows) bottom = (int)t->rows;
    if (bottom <= top) {
        plan->dest_offset = 0ul;
        plan->src_offset = 0u;
        plan->rows = 0u;
        plan->shift = 0u;
        plan->dest_modulo = 0u;
        return 1;
    }

    plan->rows = (uint16_t)(bottom - top);
    plan->src_offset = (uint16_t)((top - y) * (int)BN_SPRBLIT_ROW_BYTES);
    plan->shift = (uint16_t)(x & 15);
    plan->dest_offset = (uint32_t)top * (uint32_t)t->row_bytes +
                        (uint32_t)first_byte;
    plan->dest_modulo = (uint16_t)(t->row_bytes - BN_SPRBLIT_ROW_BYTES);
    return 1;
}

void bn_sprite_blit_cell(uint8_t *cell, const uint8_t *page, uint8_t pattern)
{
    uint8_t row;
    if (!cell) return;
    for (row = 0; row < 16u; ++row) {
        uint16_t bits = bn39_sprite_row(page, pattern, row);
        uint8_t *at = cell + (uint16_t)row * BN_SPRBLIT_ROW_BYTES;
        at[0] = (uint8_t)(bits >> 8);
        at[1] = (uint8_t)bits;
        at[2] = 0u;
        at[3] = 0u;
    }
}
