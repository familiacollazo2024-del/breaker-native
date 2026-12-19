#ifndef BN_BG_TINT_H
#define BN_BG_TINT_H
/* The background's colour as a function of where the stage is.
 *
 * The hardware sprites that draw the checker carry three colours, and
 * nothing in the game needs them to stay blue. Rotating them gives the
 * long climb some variety - but there is no moment to do it AT. The
 * level on the scoreboard is not an event: MOSTRA_PLACAR reads it off
 * the position, (#1F18 - NIVEL_VRAM) >> 6 + 1, and the number simply
 * ticks over mid-scroll, with no clear screen and no redraw. Swapping
 * the colours on that tick would leave half the field disagreeing with
 * the other half, and the checker runs across the seam, so the change
 * would show as a horizontal line travelling up the screen.
 *
 * So the colour is a function of NIVEL_VRAM itself - the same number
 * the level is read from. It varies with the scroll instead of jumping
 * at a boundary, which removes the seam rather than hiding it; it
 * keeps no state of its own, so it cannot drift out of step with the
 * scoreboard; and the demonstration, which starts at levels 9, 12, 19
 * and 23 rather than 1, gets the right colour for free. A counter of
 * transitions would have begun wrong in all four. */
#include <stdint.h>

/* One turn of the hue every four levels: a level is 64 map lines, so
 * the cycle is 256 of them - about ten field-heights of scrolling. */
#define BN_BG_TINT_CYCLE   256u
#define BN_BG_TINT_SHADES  3u

/* The three shades the checker is built from, as the original has
 * them: #005, #00A, #00F - blue at 5, 10 and 15 of 15. The shades are
 * kept and only the hue turns, so the pattern kept its own depth. */
extern const uint8_t bn_bg_tint_shade[BN_BG_TINT_SHADES];

/* The colour of one shade at this position, as 12-bit RGB (0x0RGB).
 * At the start of a game - NIVEL_VRAM #1F18, level 1 - this returns
 * exactly the original blues, so the game still opens the way it
 * always did. */
uint16_t bn_bg_tint_rgb12(uint16_t nivel_vram, uint8_t shade);

/* The six pens bn_bgsprite_pens wants, in its order: the three shades
 * once for each sprite pair. Returns 0 if out is NULL. */
int bn_bg_tint_pens(uint16_t nivel_vram, uint16_t *out);

#endif
