#include <exec/types.h>
#include <exec/memory.h>
#include <proto/exec.h>
#include <inline/exec_protos.h>

extern struct ExecBase *SysBase;

#include "bn_sprite_blit.h"
#include "bn_sprite_blit_plan.h"
#include "bn_sprites.h"
#include "bn_line_renderer_bn39.h"   /* BN39_FIELD_LINES */

/* The NDK in this toolchain has no inline stubs for these three, so they
 * are direct library-vector jumps like the ones in bn_frontend.c.
 * graphics.library counts WaitBlit at -228, OwnBlitter at -456 and
 * DisownBlitter at -462, the same table WaitTOF's -270 comes from. */
static void __WaitBlit(__reg("a6") struct GfxBase *) = "\tjsr\t-228(a6)";
static void __OwnBlitter(__reg("a6") struct GfxBase *) = "\tjsr\t-456(a6)";
static void __DisownBlitter(__reg("a6") struct GfxBase *) = "\tjsr\t-462(a6)";

#define BLTCON0  (*(volatile UWORD *)0xDFF040u)
#define BLTCON1  (*(volatile UWORD *)0xDFF042u)
#define BLTAFWM  (*(volatile UWORD *)0xDFF044u)
#define BLTALWM  (*(volatile UWORD *)0xDFF046u)
#define BLTCPT   (*(volatile APTR  *)0xDFF048u)
#define BLTAPT   (*(volatile APTR  *)0xDFF050u)
#define BLTDPT   (*(volatile APTR  *)0xDFF054u)
#define BLTSIZE  (*(volatile UWORD *)0xDFF058u)
#define BLTCMOD  (*(volatile UWORD *)0xDFF060u)
#define BLTAMOD  (*(volatile UWORD *)0xDFF064u)
#define BLTDMOD  (*(volatile UWORD *)0xDFF066u)

/* BLTCON0's channel-enable bits. B is never used: the sprite is one bit
 * plane of pattern, painted in a pen, so A is the pattern and C and D
 * are the destination. */
#define BLT_USEA 0x0800u
#define BLT_USEC 0x0200u
#define BLT_USED 0x0100u

/* D = A, for the flush blit below. */
#define BLT_MINTERM_COPY_A 0xF0u

/* Eight zero bytes past the table: four the flush blit reads, four it
 * writes over. */
#define BN_SPRBLIT_FLUSH_BYTES 8u
#define BN_SPRBLIT_TABLE_BYTES \
    ((ULONG)BN_SPRBLIT_PATTERNS * (ULONG)BN_SPRBLIT_CELL_BYTES)
#define BN_SPRBLIT_ALLOC_BYTES \
    (BN_SPRBLIT_TABLE_BYTES + (ULONG)BN_SPRBLIT_FLUSH_BYTES)

int bn_sprite_blit_open(BN_SpriteBlit *sb, struct GfxBase *gfx,
                        const uint8_t *page)
{
    UWORD pat;

    if (!sb) return 0;
    sb->cells = 0;
    sb->gfx = gfx;
    sb->owned = 0u;
    sb->page = 0u;
    sb->group = 0u;
    sb->merged_blits = 0ul;
    sb->plain_blits = 0ul;
    sb->block_count[0] = sb->block_count[1] = 0u;
    sb->block_unusable[0] = sb->block_unusable[1] = 0u;
    if (!gfx || !page) return 0;

    /* Chip RAM: the Blitter fetches the A channel from here. */
    sb->cells = (UBYTE *)AllocMem(BN_SPRBLIT_ALLOC_BYTES,
                                  MEMF_CHIP | MEMF_CLEAR);
    if (!sb->cells) return 0;

    for (pat = 0; pat < BN_SPRBLIT_PATTERNS; ++pat)
        bn_sprite_blit_cell(sb->cells + (ULONG)pat * BN_SPRBLIT_CELL_BYTES,
                            page, (uint8_t)pat);
    return 1;
}

void bn_sprite_blit_close(BN_SpriteBlit *sb)
{
    if (!sb) return;
    if (sb->cells) {
        FreeMem(sb->cells, BN_SPRBLIT_ALLOC_BYTES);
        sb->cells = 0;
    }
}

void bn_sprite_blit_begin(BN_SpriteBlit *sb)
{
    UBYTE *flush;

    if (!sb || !sb->cells || !sb->gfx || sb->owned) return;
    __OwnBlitter(sb->gfx);
    /* Owning it does not mean it has finished what it was doing. */
    __WaitBlit(sb->gfx);
    sb->owned = 1u;

    /* The A barrel shifter holds the previous word across rows and
     * across blits, and that is what the sprite blits rely on: every
     * cell row's second word is zero, so the bits shifted into the next
     * row's first word are zero. The one word with no predecessor of
     * ours is the first word of the first blit after the Blitter came
     * back from whoever had it. Whether the hold register is cleared
     * when a blit starts is not something the hardware manual promises,
     * so two zero words are pushed through it here. One row, two words,
     * no C channel: under a microsecond, twice a frame. */
    flush = sb->cells + BN_SPRBLIT_TABLE_BYTES;
    BLTCON0 = (UWORD)(BLT_USEA | BLT_USED | BLT_MINTERM_COPY_A);
    BLTCON1 = 0u;
    BLTAFWM = (UWORD)BN_SPRBLIT_FWM;
    BLTALWM = (UWORD)BN_SPRBLIT_LWM;
    BLTAMOD = 0u;
    BLTDMOD = 0u;
    BLTAPT = (APTR)flush;
    BLTDPT = (APTR)(flush + 4u);
    BLTSIZE = BN_SPRBLIT_BLTSIZE(1u);
}

void bn_sprite_blit_end(BN_SpriteBlit *sb)
{
    if (!sb || !sb->owned) return;
    __WaitBlit(sb->gfx);
    __DisownBlitter(sb->gfx);
    sb->owned = 0u;
}

int bn_sprite_blit_draw(BN_SpriteBlit *sb, const BN_PlanarTarget *t,
                        const uint8_t *page, uint8_t pattern,
                        int x, int y, uint8_t pen)
{
    BN_SpriteBlitPlan plan;
    UBYTE *cell;
    UBYTE p;

    if (!sb || !sb->cells || !sb->owned || !t ||
        !bn_sprite_blit_plan(t, pattern, x, y, &plan)) {
        /* The CPU is about to write the same planes a blit may still be
         * working on. */
        if (sb && sb->owned) __WaitBlit(sb->gfx);
        /* And whatever it writes is not in the block list, so the next
         * frame cannot repair the screen from the ring: it has to copy
         * the field. */
        if (sb) sb->block_unusable[sb->page] = 1u;
        (void)bn_sprite_draw(t, page, pattern, x, y, pen);
        return 0;
    }
    if (plan.rows == 0u) return 1;   /* wholly above or below the target */

    /* Remember where this went, so the next frame can put the stage
     * back here instead of copying the whole field.
     *
     * A sprite that reaches past the foot of the field writes into the
     * band under it, and the band is not stage: the ring cannot put it
     * back. Until v0.61 that marked the whole list unusable and the
     * next frame copied the field entire - 297 to 385 lines of it.
     *
     * Measured on the A1200 on 2026-12-15 (v0.60): `copy marks` came
     * back rebase 0, ring jump 0, buffer behind 0, brick 0, scene 20,
     * against 516 field copies. None of the five reasons did it; this
     * was the sixth, and it was not being counted. The ball is lost at
     * y #BC, which is screen row 182 once the sprite origin comes off,
     * and 182 plus 16 passes 192 - so every frame of the two second
     * pause, and every frame of the climb back out of it, copied the
     * whole field.
     *
     * What it costs instead: restore_rect() already stops at the foot
     * of the field, and the scoreboard strip is blitted over the band
     * later in the same frame whenever the caller asks. So record the
     * block as usual and say the band was touched. */
    if ((uint32_t)plan.dest_offset / t->row_bytes + plan.rows >
        (uint32_t)BN39_FIELD_LINES) {
        sb->band_touched[sb->page] = 1u;
    }
    if (sb->block_count[sb->page] >= BN_SPRBLIT_MAX_BLOCKS) {
        sb->block_unusable[sb->page] = 1u;
    } else {
        BN_SpriteBlitBlock *b =
            &sb->blocks[sb->page][sb->block_count[sb->page]++];
        b->top = (uint16_t)(plan.dest_offset / t->row_bytes);
        b->first_byte = (uint16_t)(plan.dest_offset % t->row_bytes);
        b->rows = plan.rows;
        b->group = sb->group;
    }

    cell = sb->cells + (ULONG)pattern * BN_SPRBLIT_CELL_BYTES +
           (ULONG)plan.src_offset;

    /* The registers that do not change between the six planes. */
    __WaitBlit(sb->gfx);
    BLTCON1 = 0u;
    BLTAFWM = (UWORD)BN_SPRBLIT_FWM;
    BLTALWM = (UWORD)BN_SPRBLIT_LWM;
    BLTAMOD = 0u;                      /* the cell's rows are consecutive */
    BLTCMOD = (UWORD)plan.dest_modulo;
    BLTDMOD = (UWORD)plan.dest_modulo;

    for (p = 0; p < BN38_PLANES; ++p) {
        UWORD minterm = ((pen & (UBYTE)(1u << p)) != 0u)
                        ? (UWORD)BN_SPRBLIT_MINTERM_SET
                        : (UWORD)BN_SPRBLIT_MINTERM_CLEAR;
        APTR dest = (APTR)(t->plane[p] + plan.dest_offset);

        /* The first blit waited above; the rest wait for their
         * predecessor before the registers are touched again. */
        if (p != 0u) __WaitBlit(sb->gfx);
        BLTCON0 = (UWORD)((plan.shift << 12) | BLT_USEA | BLT_USEC |
                          BLT_USED | minterm);
        BLTAPT = (APTR)cell;
        BLTCPT = dest;
        BLTDPT = dest;
        BLTSIZE = BN_SPRBLIT_BLTSIZE(plan.rows);   /* starts it */
    }
    return 1;
}

void bn_sprite_blit_paddle(BN_SpriteBlit *sb, const BN_PlanarTarget *t,
                           const uint8_t *page, int x, int y,
                           uint8_t raq_largura,
                           uint8_t pen_back, uint8_t pen_front)
{
    uint8_t a = bn_sprite_paddle_base(raq_largura);
    int sx = x - BN_SPR_ORIGIN;
    int sy = y - BN_SPR_ORIGIN;

    /* Slots 4-7 first: a higher slot number is behind. */
    (void)bn_sprite_blit_draw(sb, t, page, a, sx, sy, pen_back);
    (void)bn_sprite_blit_draw(sb, t, page, (uint8_t)(a + 4u),
                              sx + BN_SPR_SECOND, sy, pen_back);
    (void)bn_sprite_blit_draw(sb, t, page, (uint8_t)(a + 0x20u),
                              sx, sy, pen_front);
    (void)bn_sprite_blit_draw(sb, t, page, (uint8_t)(a + 0x24u),
                              sx + BN_SPR_SECOND, sy, pen_front);
}

void bn_sprite_blit_ball(BN_SpriteBlit *sb, const BN_PlanarTarget *t,
                         const uint8_t *page, int x, int y, uint8_t frame,
                         uint8_t pen_back, uint8_t pen_front)
{
    int sx = x - BN_SPR_ORIGIN;
    int sy = y - BN_SPR_ORIGIN;
    uint8_t pat;

    if (frame >= BN_SPR_BALL_FRAMES) frame = 0u;
    pat = (uint8_t)(BN_SPR_BALL_FIRST + frame * BN_SPR_BALL_STEP);

    (void)bn_sprite_blit_draw(sb, t, page, BN_SPR_BALL_BACK, sx, sy, pen_back);
    (void)bn_sprite_blit_draw(sb, t, page, pat, sx, sy, pen_front);
}

void bn_sprite_blit_group(BN_SpriteBlit *sb, UBYTE group)
{
    if (!sb || group >= BN_SPRBLIT_GROUPS) return;
    sb->group = group;
}

void bn_sprite_blit_begin_frame(BN_SpriteBlit *sb, UBYTE page)
{
    if (!sb || page >= BN_SPRBLIT_PAGES) return;
    sb->page = page;
    sb->group = 0u;
    sb->block_count[page] = 0u;
    sb->block_unusable[page] = 0u;
    sb->band_touched[page] = 0u;
}

UBYTE bn_sprite_blit_band_touched(const BN_SpriteBlit *sb, UBYTE page)
{
    if (!sb || page >= BN_SPRBLIT_PAGES) return 0u;
    return sb->band_touched[page];
}

int bn_sprite_blit_rect(BN_SpriteBlit *sb,
                        const UBYTE *src, UWORD src_modulo,
                        UBYTE *dst, UWORD dst_modulo,
                        UWORD words, UWORD rows)
{
    if (!sb || !sb->owned || !src || !dst) return 0;
    if (words == 0u || words > 64u || rows == 0u || rows > 1024u) return 0;
    if ((((ULONG)src | (ULONG)dst) & 1ul) != 0ul) return 0;

    __WaitBlit(sb->gfx);
    BLTCON0 = (UWORD)(BLT_USEA | BLT_USED | BLT_MINTERM_COPY_A);
    BLTCON1 = 0u;
    BLTAFWM = (UWORD)BN_SPRBLIT_FWM;
    BLTALWM = (UWORD)BN_SPRBLIT_LWM;
    BLTAMOD = src_modulo;
    BLTDMOD = dst_modulo;
    BLTAPT = (APTR)src;
    BLTDPT = (APTR)dst;
    /* Height in bits 6-15, width in words in bits 0-5; 1024 and 64 both
     * encode as zero, which is why the bounds above are inclusive. */
    BLTSIZE = (UWORD)(((rows & 1023u) << 6) | (words & 63u));
    return 1;
}

/* One stretch of `rows` rows, two words wide, straight across: D = A.
 * No C channel and no shift - the stage goes back exactly where it
 * came from. */
static void restore_blit(BN_SpriteBlit *sb, const UBYTE *src, UBYTE *dst,
                         UWORD words, UWORD rows, UWORD modulo)
{
    __WaitBlit(sb->gfx);
    BLTCON0 = (UWORD)(BLT_USEA | BLT_USED | BLT_MINTERM_COPY_A);
    BLTCON1 = 0u;
    BLTAFWM = (UWORD)BN_SPRBLIT_FWM;
    BLTALWM = (UWORD)BN_SPRBLIT_LWM;
    BLTAMOD = modulo;
    BLTDMOD = modulo;
    BLTAPT = (APTR)src;
    BLTDPT = (APTR)dst;
    BLTSIZE = (UWORD)(((rows & 1023u) << 6) | (words & 63u));
}

/* One rectangle of stage, out of the ring and into the six planes of
 * the screen, cut at the ring's wrap and at the foot of the field.
 * `top` is already a screen row of the frame being drawn. */
static int restore_rect(BN_SpriteBlit *sb, const BN_PlanarTarget *screen,
                        BN38_PlanarRing *ring, UWORD top, UWORD rows,
                        UWORD first_byte, UWORD words, UWORD limit)
{
    UWORD modulo = (UWORD)(screen->row_bytes - (UWORD)(words * 2u));
    UWORD done = 0u;

    while (done < rows) {
        UWORD y = (UWORD)(top + done);
        UWORD run;
        ULONG at;
        UBYTE p;
        /* Scrolled out from under the window: there is nothing of
         * ours left on screen to put right. */
        if (y >= limit) break;
        run = bn38_ring_run(ring, y, (UWORD)(rows - done));
        if (run == 0u) return 0;
        if ((UWORD)(y + run) > limit) run = (UWORD)(limit - y);
        at = (ULONG)y * (ULONG)screen->row_bytes + (ULONG)first_byte;
        for (p = 0; p < BN38_PLANES; ++p) {
            const UBYTE *src = bn38_ring_row(ring, p, y);
            if (!src) return 0;
            restore_blit(sb, src + first_byte, screen->plane[p] + at,
                         words, run, modulo);
        }
        done = (UWORD)(done + run);
    }
    return 1;
}

int bn_sprite_blit_restore(BN_SpriteBlit *sb, const BN_PlanarTarget *screen,
                           BN38_PlanarRing *ring, uint16_t shift, UBYTE page)
{
    UBYTE g, i;
    UWORD sb_limit;

    if (!sb || !sb->owned || !screen || !ring) return 0;
    if (page >= BN_SPRBLIT_PAGES) return 0;
    if (sb->block_unusable[page]) return 0;
    if (screen->row_bytes < BN_SPRBLIT_ROW_BYTES) return 0;
    if (ring->row_bytes != screen->row_bytes) return 0;
    /* Never past the stage: a block that has scrolled into the
     * scoreboard's band would put stage pixels in it for the rest of
     * the frame, and the band is rewritten whole anyway whenever the
     * window moves. */
    {
        UWORD limit = screen->rows;
        if (limit > (UWORD)BN39_FIELD_LINES) limit = (UWORD)BN39_FIELD_LINES;
        sb_limit = limit;
    }

    /* A clump at a time. What costs here is the number of blits, not
     * the number of bytes - 54 us each, of which the blit itself is
     * 64 cycles - so one rectangle round a clump beats four or six
     * rectangles inside it even when it moves more bytes. */
    for (g = 0; g < BN_SPRBLIT_GROUPS; ++g) {
        UWORD top = 0xFFFFu, bottom = 0u, lo = 0xFFFFu, hi = 0u;
        ULONG area = 0ul;
        UBYTE n = 0u;

        for (i = 0; i < sb->block_count[page]; ++i) {
            const BN_SpriteBlitBlock *b = &sb->blocks[page][i];
            if (b->group != g) continue;
            ++n;
            if (b->top < top) top = b->top;
            if ((UWORD)(b->top + b->rows) > bottom)
                bottom = (UWORD)(b->top + b->rows);
            if (b->first_byte < lo) lo = b->first_byte;
            if ((UWORD)(b->first_byte + BN_SPRBLIT_ROW_BYTES) > hi)
                hi = (UWORD)(b->first_byte + BN_SPRBLIT_ROW_BYTES);
            area += (ULONG)b->rows * (ULONG)(BN_SPRBLIT_ROW_BYTES / 2u);
        }
        if (n == 0u) continue;

        lo = (UWORD)(lo & (UWORD)~1u);
        {
            UWORD words = (UWORD)((hi - lo) / 2u);
            UWORD rows  = (UWORD)(bottom - top);
            ULONG box   = (ULONG)words * (ULONG)rows;
            /* Merge while the rectangle stays a rectangle: inside
             * what BLTSIZE holds, inside the row, and not so much
             * bigger than the blocks themselves that the bytes start
             * to cost more than the blits saved. A clump that has
             * come apart - the ball jumping, the trail stretched -
             * falls back to block by block, which is always right. */
            int merged = (n > 1u) && words >= 1u && words <= 16u &&
                         rows >= 1u && rows <= 64u &&
                         box <= area * 3ul &&
                         (UWORD)(lo + (UWORD)(words * 2u)) <= screen->row_bytes;
            if (merged) {
                if (!restore_rect(sb, screen, ring, (UWORD)(top + shift),
                                  rows, lo, words, sb_limit))
                    return 0;
                ++sb->merged_blits;
            } else {
                for (i = 0; i < sb->block_count[page]; ++i) {
                    const BN_SpriteBlitBlock *b = &sb->blocks[page][i];
                    if (b->group != g) continue;
                    if (!restore_rect(sb, screen, ring,
                                      (UWORD)(b->top + shift), b->rows,
                                      b->first_byte,
                                      (UWORD)(BN_SPRBLIT_ROW_BYTES / 2u),
                                      sb_limit))
                        return 0;
                    ++sb->plain_blits;
                }
            }
        }
    }
    return 1;
}
