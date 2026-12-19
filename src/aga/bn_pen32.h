#ifndef BN_PEN32_H
#define BN_PEN32_H
/* Pens for a 32-colour screen, handed out as the stage scrolls.
 *
 * NOT ENOUGH ON ITS OWN. Read this before relying on it.
 *
 * An ECS machine gives five bitplanes, so 32 pens, and the map wants
 * more colours than that. This module lends the 32 to whatever is in
 * view and takes them back as it scrolls, which costs no fidelity
 * WHERE IT FITS - and measured over the real map, on 2026-12-19, it
 * does not always fit:
 *
 *   window of 25 map lines, all 8192 VRAM lines of the map
 *     up to 24 colours   5530 positions
 *     25-28              1098
 *     29-32               980
 *     33-36               412
 *     37-40                97
 *     41-44                51
 *     45 and over          24
 *
 *   worst case 48 colours, at VRAM line 6634
 *   584 of 8192 positions need more than 32 pens - and the game
 *   starts at line 7952, inside the range that fails
 *
 * So bn32_pens_claim() returns 0 across about 7% of the map, and an
 * ECS port needs something this module does not do: fewer colours in
 * those places, by quantising the palette or by redrawing the art.
 * Lending pens solves the other 93%.
 *
 * An earlier version of this comment claimed "at most 22 colours
 * anywhere". That was wrong: the measurement behind it swept VRAM
 * lines 0..169, and bn39_tile_at masks the line with 0x1FFF, so the
 * map is 8192 lines and it had looked at two per cent of it.
 *
 * The rule that keeps the lending honest: a pen is only reused once
 * its colour has been gone for a whole window, so nothing still on
 * screen changes colour under the player. That is what `window` sets.
 *
 * This is for an ECS target. The AGA build has six planes and 64 pens
 * and does not need it, so BUILD.BAT leaves it out.
 */
#include <stdint.h>
#include "bn_line_renderer_bn39.h"

#define BN32_PENS 32u

typedef struct BN32_Pens {
    /* Page byte to pen, or BN39_PEN_NONE while that colour has none. */
    uint8_t  pen_of[256];
    uint8_t  color[BN32_PENS];     /* pen to page byte */
    uint8_t  used[BN32_PENS];
    uint16_t last[BN32_PENS];      /* newest map line that wanted it */
    uint16_t window;               /* map lines a colour stays protected */
    /* Pens whose colour changed since the caller last looked, so the
     * caller can push just those to the hardware instead of all 32. */
    uint8_t  dirty[BN32_PENS];
    uint8_t  dirty_count;
    uint8_t  initialized;
} BN32_Pens;

/* window: how many map lines a colour keeps its pen after it was last
 * wanted. Pass the tallest thing still on display, in map lines - the
 * ring is 34. Zero is rejected: it would let a visible colour be
 * recycled. */
int bn32_pens_init(BN32_Pens *p, uint16_t window);

/* Give a pen to every colour in map lines [line, line + span), evicting
 * only colours untouched for longer than the window. Returns 0 if that
 * cannot be done without taking a pen from something still displayed -
 * which the measurements say should not happen, so a caller that sees it
 * has found either a map it did not expect or a window set too wide. */
int bn32_pens_claim(BN32_Pens *p, const uint8_t *page,
                    uint16_t line, uint16_t span);

/* The pen for a page byte, or BN39_PEN_NONE if it has none right now. */
uint8_t bn32_pen_for(const BN32_Pens *p, uint8_t color);

/* Forget the list of changed pens, after pushing them to the hardware. */
void bn32_pens_clear_dirty(BN32_Pens *p);

/* Hand the current assignment to the renderer.
 *
 * render_scanline() reads r->pen_of[] once per pixel and knows nothing
 * about where it came from, so the whole integration is this copy -
 * the inner loop is not touched and costs nothing extra. Call it after
 * a claim that reported changed pens. */
int bn32_pens_apply(const BN32_Pens *p, BN39_Renderer *r);

#endif
