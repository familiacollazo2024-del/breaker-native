#ifndef BN_BGSPRITE_H
#define BN_BGSPRITE_H
#include <stdint.h>
#include "bn_line_renderer_bn39.h"

/* The checkered blue background, moved off the bitplanes and onto the
 * hardware sprites so it can scroll on its own.
 *
 * Measured on 2026-12-15 from the map rendered through the real
 * pipeline: the field's background is a pattern of 16 by 16 pixels in
 * four colours - black and three blues. Four colours is exactly what
 * one Amiga sprite holds: two bitplanes, three colours and the
 * transparent one, with the black falling through to COLOR00 behind
 * everything.
 *
 * Two games do this and Codetapper took both apart (codetapper.com,
 * sprite tricks); what is taken from each:
 *
 * R-Type 2 - every sprite may point at the SAME data, so the whole
 * background costs one buffer; and the copper can reposition a sprite
 * further along a line to show it again. Its 16 pre-shifted copies,
 * 50 KB of Chip, are NOT taken: that is needed because its pattern is
 * 64 wide and each 16-pixel sprite shows a different quarter. Ours is
 * 16 wide, the same as the sprite, so every showing is identical.
 *
 * Risky Woods - the position lives in the DATA, not only in the
 * registers: the first two words of a sprite's data are SPRxPOS and
 * SPRxCTL, and bit 0 of SPRxCTL is the low bit of the horizontal
 * start. So scrolling sideways is writing two words per sprite, with
 * no copper list rewritten. Its eight 2-pixel-shifted copies are not
 * needed here either, for the same reason as above.
 *
 * Sprites stay 16 pixels wide - FMODE is left alone, since graphics
 * library owns it and the wide-sprite header format is a detail this
 * has no way to test from here. Four sprites repositioned four times a
 * line cover the field's 256 pixels. */

#define BN_BGSPR_TILE    16u  /* the pattern repeats every 16 pixels */
/* 64 pixels wide, through FMODE's SPR32 and SPAGEM.
 *
 * Measured on the A1200 on 2026-12-15: a sprite repositioned by the
 * copper is shown TWICE on a line, not four times. With four sprites
 * 16 pixels wide that covered 8 of the field's 16 slots - half of it -
 * and two sprites covered two slots, so the limit is not per sprite
 * and not the copper's timing either. Eight sprites would reach 16
 * showings, but four sprite pairs want twelve pens for three colours
 * and the palette has five to spare.
 *
 * Widening to 32 was tried next and reached 5 slots of 8, so the
 * limit is neither a count per sprite nor the copper's timing - it is
 * something about repositioning that was not worth more of the
 * tester's day to name.
 *
 * At 64 pixels the field is FOUR slots, and four sprites cover it
 * with ONE showing each. No repositioning at all, so the limit cannot
 * apply: the first showing of a sprite has never failed. The pattern
 * is 16 wide and sits four times in each sprite. */
#define BN_BGSPR_WIDTH   64u
#define BN_BGSPR_COLORS   4u  /* black and three blues */
#define BN_BGSPR_COUNT    4u  /* sprites used, each shown four times */
#define BN_BGSPR_SHOWS    4u  /* times each is repositioned on a line */
/* 192 field lines plus one tile, so a vertical scroll of 0..15 lines is
 * a move of the data pointer and nothing else. */
#define BN_BGSPR_LINES  208u
/* But only the field's own lines are shown: the sprite stops at
 * VSTOP, and the tile of slack past the field exists for a vertical
 * scroll to move into, not to be drawn. Letting it draw put a band of
 * checker across the scoreboard on the A1200. */
#define BN_BGSPR_SHOWN  192u

/* In SPR32 the hardware reads 32 bits at a time, control words
 * included: each of SPRxPOS and SPRxCTL takes a long word of its own
 * with the value in the top half, and each line is one long word per
 * bitplane. The list ends in a long word of zero per plane. */
#define BN_BGSPR_FETCH  (BN_BGSPR_WIDTH / 8u)      /* bytes a plane a line */
#define BN_BGSPR_HEAD   (BN_BGSPR_FETCH * 2u)      /* SPRxPOS and SPRxCTL */
#define BN_BGSPR_BYTES  (BN_BGSPR_HEAD + \
                         BN_BGSPR_LINES * BN_BGSPR_FETCH * 2u + \
                         BN_BGSPR_FETCH * 2u)

typedef struct BN_BgPattern {
    uint8_t color[BN_BGSPR_TILE][BN_BGSPR_TILE];
    uint8_t pen[BN_BGSPR_TILE][BN_BGSPR_TILE];
    /* The page colour behind each sprite pen; pen 0 is the one that
     * shows through, and is the page's colour 0. */
    uint8_t pen_color[BN_BGSPR_COLORS];
    uint8_t colors;
} BN_BgPattern;

/* Reads the 16 by 16 pattern out of the map page. Returns 0 if what it
 * finds needs more than BN_BGSPR_COLORS colours - which is the check
 * that this is the checker and not a screen with bricks on it. */
int bn_bgsprite_pattern(const uint8_t *page, uint16_t map_line,
                        uint8_t tile_x, BN_BgPattern *out);

/* Writes a whole sprite data list: the two control words, the pattern
 * tiled down BN_BGSPR_LINES lines, and the terminator. Big-endian, as
 * the hardware reads it. */
int bn_bgsprite_build(const BN_BgPattern *pat, uint8_t *data,
                      uint32_t data_bytes,
                      uint16_t vstart, uint16_t hstart);

/* Rewrites just the two control words, which is all a scroll costs.
 * `hstart` is in low-resolution pixels and carries its low bit into
 * SPRxCTL, the way Risky Woods moves a pixel at a time. */
int bn_bgsprite_move(uint8_t *data, uint32_t data_bytes,
                     uint16_t vstart, uint16_t hstart);

/* The sixteen phases of the sideways scroll, one after another in one
 * block: phase k is the pattern rotated k pixels left. Scrolling is
 * then pointing the sprites at another phase - four long words in the
 * copper list - which is how Risky Woods moves its background without
 * rewriting thousands of positions. It needs sixteen because the
 * pattern is sixteen wide; past that it wraps and nothing is seen.
 *
 * `block` must hold BN_BGSPR_PHASES * BN_BGSPR_BYTES. */
#define BN_BGSPR_PHASES 16u
#define BN_BGSPR_BLOCK  (BN_BGSPR_PHASES * BN_BGSPR_BYTES)

int bn_bgsprite_build_phases(const BN_BgPattern *pat, uint8_t *block,
                             uint32_t block_bytes,
                             uint16_t vstart, uint16_t hstart);

/* Where phase k starts, in bytes from the front of the block. */
uint32_t bn_bgsprite_phase_offset(uint8_t phase);

/* Both scrolls are those same two words, so there is one buffer and no
 * copies of it. Sideways is `hstart`, whose low bit rides in SPRxCTL.
 * Downwards is `vstart`: the data holds one tile more than the field
 * needs, so starting the sprite 0..15 lines ABOVE the field's top makes
 * the first visible line fall on that row of the pattern. Lines before
 * the display window are fetched and not shown, which is what makes
 * this cost nothing. */

#endif
