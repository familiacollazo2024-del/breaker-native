#ifndef BN_SPRITE_BLIT_PLAN_H
#define BN_SPRITE_BLIT_PLAN_H

/* Where one 16x16 sprite lands, worked out for the Blitter.
 *
 * bn_sprite_draw() writes three bytes per row per plane with the CPU:
 * 16 rows x 3 bytes x 6 planes is 288 read-modify-writes into Chip RAM
 * for one sprite, and a frame has up to fourteen of them - the trail's
 * four, the ball's two, and four for each paddle. Measured on the A1200
 * 020/14 MHz that stage costs 167,6 of the 308 lines of the frame.
 *
 * The Blitter does the same work as six two-word-wide, sixteen-row
 * blits, one per plane, with the barrel shifter putting the pattern on
 * its pixel boundary. This header is the part that can be reasoned
 * about and tested on the host: the addresses, the shift and the size.
 * Running it belongs to bn_sprite_blit.c, which only the Amiga build
 * compiles.
 *
 * The pattern cell the plan points into is the sprite's sixteen rows
 * widened to two words each, the second word zero:
 *
 *   row 0:  pppppppp pppppppp 00000000 00000000
 *   ...
 *
 * so the shifted pattern always has somewhere to go and the Blitter's
 * first and last word masks can both stay at $FFFF. The minterms are
 * D = A + C where the pen bit is set and D = (NOT A) . C where it is
 * clear; either way a zero in A leaves the destination word alone, so
 * the parts of the two words the sprite does not cover come through
 * unchanged - the same bytes bn_sprite_draw() does not touch.
 */

#include <stdint.h>
#include "bn_hud.h"

#define BN_SPRBLIT_CELL_BYTES 64u   /* 16 rows x 2 words */
#define BN_SPRBLIT_ROW_BYTES   4u
#define BN_SPRBLIT_PATTERNS  128u   /* ids the cache holds; #74 is the last used */

/* Both words of the pair are always written in full. */
#define BN_SPRBLIT_FWM 0xFFFFu
#define BN_SPRBLIT_LWM 0xFFFFu

/* BLTSIZE for 2 words by `rows` rows is (rows << 6) | 2. */
#define BN_SPRBLIT_BLTSIZE(rows) ((uint16_t)(((uint16_t)(rows) << 6) | 2u))

/* D = A + C, for a plane whose pen bit is 1. */
#define BN_SPRBLIT_MINTERM_SET   0xFAu
/* D = (NOT A) . C, for a plane whose pen bit is 0. */
#define BN_SPRBLIT_MINTERM_CLEAR 0x0Au

typedef struct BN_SpriteBlitPlan {
    uint32_t dest_offset;  /* byte offset of the first word, in every plane */
    uint16_t src_offset;   /* byte offset into the pattern cell            */
    uint16_t rows;         /* rows the Blitter writes; 0 means nothing     */
    uint16_t shift;        /* 0..15, BLTCON0's ASH                         */
    uint16_t dest_modulo;  /* BLTCMOD and BLTDMOD: row_bytes - 4           */
} BN_SpriteBlitPlan;

/* Work out the plan for pattern `pattern` at (x, y) on `t`.
 *
 * Returns 1 when the Blitter can take it, and 0 when the caller must fall
 * back to bn_sprite_draw(): a pattern the cache does not hold, or a
 * sprite whose two-word window is not wholly inside the row. The field
 * is 256 pixels wide at x 32 of a 320 pixel screen, so in the game the
 * window is always inside; the fallback is for the edges the CPU path
 * already clips byte by byte, which the Blitter would clip by the word.
 *
 * A plan with rows 0 is a sprite entirely above or below the target, and
 * is returned as 1 with nothing to do. */
int bn_sprite_blit_plan(const BN_PlanarTarget *t, uint8_t pattern,
                        int x, int y, BN_SpriteBlitPlan *plan);

/* Write one pattern's 64 byte cell: the sixteen rows of
 * bn39_sprite_row(), each widened to two big-endian words with the
 * second one zero. `cell` must have room for BN_SPRBLIT_CELL_BYTES.
 * On the Amiga the whole table lives in Chip RAM, built once from the
 * page; the host test builds single cells the same way. */
void bn_sprite_blit_cell(uint8_t *cell, const uint8_t *page, uint8_t pattern);

#endif
