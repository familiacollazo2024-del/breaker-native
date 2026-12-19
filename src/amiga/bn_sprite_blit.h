#ifndef BN_SPRITE_BLIT_H
#define BN_SPRITE_BLIT_H

/* The trail, the ball and the paddles through the Blitter.
 *
 * Same pictures as bn_sprites.c, same order, same pens - the work moves
 * off the CPU. bn_sprite_blit_plan() in src/aga works out where each
 * sprite lands and is held against the CPU renderer by
 * tests/host/test_sprite_blit_plan.c; this file is the part that pokes
 * the hardware, which only the Amiga build compiles.
 *
 * Patterns are read from the page once at open and kept in a Chip RAM
 * table the Blitter can fetch from: 128 cells of 64 bytes, each row of
 * each sprite widened to two words with the second one zero.
 *
 * A sprite the plan will not take - one whose two-word window runs off
 * the row - falls back to bn_sprite_draw(), so the edges keep the
 * byte-by-byte clipping they always had. In the game that never
 * happens: the field is 256 pixels wide at x 32 of a 320 pixel screen.
 */

#include <exec/types.h>
#include <graphics/gfxbase.h>
#include <stdint.h>

#include "bn_hud.h"
#include "bn_scroll_ring_bn38.h"

/* Fourteen is what a frame draws - four trail, two ball, four per
 * paddle - and a couple spare. Past this the frame gives up on the
 * cheap path and copies the whole field, which is always correct. */
#define BN_SPRBLIT_MAX_BLOCKS 20u

/* The sprites a frame draws are three clumps, not fourteen loose
 * things: the trail and the ball sit on top of each other, and each
 * paddle is four cells side by side. Putting a clump back is one
 * rectangle, so it is one blit per plane and not four or six - and
 * what a blit costs here is almost all fixed overhead. Measured
 * 2026-12-14: 84 blits a frame for the repair, 66 of the 267 lines
 * of the frame, at some 54 us each, of which the blit itself is 64
 * cycles. */
#define BN_SPRBLIT_GROUPS 4u

/* Where one sprite landed, so the next frame can put the stage back
 * there without copying all 192 rows. */
typedef struct BN_SpriteBlitBlock {
    uint16_t top;         /* first screen row */
    uint16_t first_byte;  /* byte offset of the two-word window in a row */
    uint16_t rows;
    uint8_t  group;       /* the clump it belongs to */
} BN_SpriteBlitBlock;

/* One list per display buffer. With two of them the picture a buffer
 * has to be put right is the one IT was left with, two frames ago,
 * not the one the other buffer shows now. */
#define BN_SPRBLIT_PAGES 2u

typedef struct BN_SpriteBlit {
    UBYTE *cells;          /* Chip RAM pattern table, or 0 */
    struct GfxBase *gfx;
    UBYTE owned;           /* inside a begin/end pair */
    /* What that buffer was last left with, and whether it can be
     * trusted. */
    BN_SpriteBlitBlock blocks[BN_SPRBLIT_PAGES][BN_SPRBLIT_MAX_BLOCKS];
    UBYTE block_count[BN_SPRBLIT_PAGES];
    UBYTE block_unusable[BN_SPRBLIT_PAGES];
    /* An object reached past the foot of the field and wrote into the
     * band under it. The band is not stage, so the ring cannot put it
     * back - but the scoreboard strip is rewritten over it in the same
     * frame, which costs a strip blit instead of a whole field copy. */
    UBYTE band_touched[BN_SPRBLIT_PAGES];
    UBYTE page;            /* the list draws are recorded into */
    UBYTE group;           /* the clump draws are recorded into */
    /* Merged rectangles a frame actually used, for the summary. */
    uint32_t merged_blits;
    uint32_t plain_blits;
} BN_SpriteBlit;

/* Allocates the Chip RAM table and fills it from the page. Returns 0 if
 * the Chip RAM is not there; the caller may then keep using the CPU
 * renderer, which is what a zero `cells` makes every call below do. */
int bn_sprite_blit_open(BN_SpriteBlit *sb, struct GfxBase *gfx,
                        const uint8_t *page);
void bn_sprite_blit_close(BN_SpriteBlit *sb);

/* Whether this buffer's objects wrote into the band under the field,
 * so the caller knows to put the scoreboard strip back over them. */
UBYTE bn_sprite_blit_band_touched(const BN_SpriteBlit *sb, UBYTE page);

/* Own the Blitter for a run of sprites, and give it back. Nothing the
 * CPU reads or writes in the target is valid until the end call has
 * returned: it waits for the last blit. */
void bn_sprite_blit_begin(BN_SpriteBlit *sb);
void bn_sprite_blit_end(BN_SpriteBlit *sb);

/* One 16x16 pattern at (x, y) in `pen`, transparent where the pattern
 * bit is 0. Returns 1 when the Blitter took it, 0 when the CPU did. */
int bn_sprite_blit_draw(BN_SpriteBlit *sb, const BN_PlanarTarget *t,
                        const uint8_t *page, uint8_t pattern,
                        int x, int y, uint8_t pen);

/* Which clump the draws that follow belong to. The caller knows:
 * the trail and the ball are one, and each paddle is another. */
void bn_sprite_blit_group(BN_SpriteBlit *sb, UBYTE group);

/* Start a frame's list of blocks over, for the buffer about to be
 * drawn. Call once a frame, after the restore below and before
 * anything is drawn; every draw until the next call is recorded
 * against `page`. */
void bn_sprite_blit_begin_frame(BN_SpriteBlit *sb, UBYTE page);

/* Put the stage back where the last frame's sprites were, straight out
 * of the ring, instead of copying the whole field into the screen.
 *
 * The ring is clean: the sprites are drawn into the screen and never
 * into the ring, so the ring still holds the picture that belongs under
 * them. Returns 1 when the screen is whole again and 0 when the caller
 * must copy the field itself - the block list overflowed, a sprite
 * reached past the playfield into the scoreboard's band, or the ring is
 * not addressable there.
 *
 * `shift` is how many rows the window has scrolled since those blocks
 * were drawn. The display buffer does not move when the stage does -
 * the window slides up it - so a block drawn at screen row T sits at
 * screen row T + shift now, and the stage under it is at the ring's
 * window row T + shift as well: the same memory, named by a smaller
 * origin. Rows past the end of the window are dropped.
 *
 * Must be called inside a begin/end pair. */
int bn_sprite_blit_restore(BN_SpriteBlit *sb, const BN_PlanarTarget *screen,
                           BN38_PlanarRing *ring, uint16_t shift, UBYTE page);

/* A straight rectangular copy of `rows` rows of `words` words, Chip to
 * Chip, no shift: D = A. `words` is at most 64 and `rows` at most 1024,
 * which is what BLTSIZE holds. Both addresses must be even.
 *
 * The caller owns the Blitter (bn_sprite_blit_begin) and must not touch
 * either rectangle until it has let go of it again, because this only
 * starts the blit. Returns 0 if the Blitter is not ours, so the caller
 * can fall back to the CPU. */
int bn_sprite_blit_rect(BN_SpriteBlit *sb,
                        const UBYTE *src, UWORD src_modulo,
                        UBYTE *dst, UWORD dst_modulo,
                        UWORD words, UWORD rows);

/* The same whole-object helpers bn_sprites.h has, in the same order. */
void bn_sprite_blit_paddle(BN_SpriteBlit *sb, const BN_PlanarTarget *t,
                           const uint8_t *page, int x, int y,
                           uint8_t raq_largura,
                           uint8_t pen_back, uint8_t pen_front);
void bn_sprite_blit_ball(BN_SpriteBlit *sb, const BN_PlanarTarget *t,
                         const uint8_t *page, int x, int y, uint8_t frame,
                         uint8_t pen_back, uint8_t pen_front);

#endif
