/* The background tint: a function of NIVEL_VRAM, not of a transition.
 *
 * What matters is that it opens on the original blue, that it never
 * jumps (the whole point - a jump would show as a line travelling up
 * the field), and that it needs no state, so the demonstration's four
 * starting levels get the right colour without being told. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "bn_bg_tint.h"
#include "bn_hud.h"

static int comp_max(uint16_t c)
{
    int r = (c >> 8) & 15, g = (c >> 4) & 15, b = c & 15;
    int m = r > g ? r : g;
    return m > b ? m : b;
}

int main(void)
{
    uint16_t pens[6];
    unsigned i, s;

    /* A game starts at #1F18 and must look exactly as it always did:
     * #005, #00A, #00F, pure blue at the three shades. */
    assert(bn_bg_tint_rgb12(BN_HUD_LEVEL_BASE_LINE, 0u) == 0x005u);
    assert(bn_bg_tint_rgb12(BN_HUD_LEVEL_BASE_LINE, 1u) == 0x00Au);
    assert(bn_bg_tint_rgb12(BN_HUD_LEVEL_BASE_LINE, 2u) == 0x00Fu);
    /* And so does anything before it, where the level is still 1. */
    assert(bn_bg_tint_rgb12((uint16_t)(BN_HUD_LEVEL_BASE_LINE + 40u), 2u)
           == 0x00Fu);

    /* Each shade keeps its depth: the brightest component is the shade
     * itself, whatever the hue. That is what stops the pattern going
     * flat halfway round the cycle. */
    for (i = 0; i < BN_BG_TINT_CYCLE; ++i) {
        uint16_t nv = (uint16_t)(BN_HUD_LEVEL_BASE_LINE - i);
        for (s = 0; s < BN_BG_TINT_SHADES; ++s)
            assert(comp_max(bn_bg_tint_rgb12(nv, (uint8_t)s))
                   == bn_bg_tint_shade[s]);
    }

    /* No jump anywhere, the wrap included: one map line never moves a
     * component by more than one step of 15. A seam would show up here
     * as a leap, which is exactly the defect being designed out. */
    for (i = 1; i < BN_BG_TINT_CYCLE * 3u; ++i) {
        uint16_t a = bn_bg_tint_rgb12(
            (uint16_t)(BN_HUD_LEVEL_BASE_LINE - (i - 1u)), 2u);
        uint16_t b = bn_bg_tint_rgb12(
            (uint16_t)(BN_HUD_LEVEL_BASE_LINE - i), 2u);
        int k;
        for (k = 0; k < 3; ++k) {
            int sh = k * 4;
            int d = ((a >> sh) & 15) - ((b >> sh) & 15);
            if (d < 0) d = -d;
            assert(d <= 1);
        }
    }

    /* The cycle really is four levels: 256 map lines, and a level is
     * 64. Same colour one cycle on. */
    for (i = 0; i < 64u; ++i) {
        uint16_t nv = (uint16_t)(BN_HUD_LEVEL_BASE_LINE - i);
        uint16_t nw = (uint16_t)(nv - BN_BG_TINT_CYCLE);
        assert(bn_bg_tint_rgb12(nv, 1u) == bn_bg_tint_rgb12(nw, 1u));
    }
    assert(bn_hud_level_for_map_line(
               (uint16_t)(BN_HUD_LEVEL_BASE_LINE - BN_BG_TINT_CYCLE)) == 5u);

    /* It does turn: a quarter cycle in, the blue is gone. */
    assert(bn_bg_tint_rgb12(
               (uint16_t)(BN_HUD_LEVEL_BASE_LINE - BN_BG_TINT_CYCLE / 4u), 2u)
           != 0x00Fu);

    /* The six pens are the three shades once per sprite pair. */
    assert(bn_bg_tint_pens(BN_HUD_LEVEL_BASE_LINE, pens));
    for (s = 0; s < BN_BG_TINT_SHADES; ++s)
        assert(pens[s] == pens[s + BN_BG_TINT_SHADES]);
    assert(!bn_bg_tint_pens(BN_HUD_LEVEL_BASE_LINE, NULL));

    printf("bg tint: opens #%03X/#%03X/#%03X, one turn every 4 levels\n",
           bn_bg_tint_rgb12(BN_HUD_LEVEL_BASE_LINE, 0u),
           bn_bg_tint_rgb12(BN_HUD_LEVEL_BASE_LINE, 1u),
           bn_bg_tint_rgb12(BN_HUD_LEVEL_BASE_LINE, 2u));
    return 0;
}
