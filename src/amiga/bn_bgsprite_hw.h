#ifndef BN_BGSPRITE_HW_H
#define BN_BGSPRITE_HW_H
#include <exec/types.h>
#include <graphics/view.h>
#include <stdint.h>
#include "bn_bgsprite.h"
#include "bn_line_renderer_bn39.h"

/* Hangs the background sprites on the screen's ViewPort.
 *
 * The data and the copper plan are worked out in src/aga and held by
 * the host suite; this file is only the part that talks to the
 * hardware, and the Amiga build is the only one that compiles it. */

typedef struct BN_BgSpriteHw {
    struct ViewPort *vp;
    struct UCopList *ucl;      /* the ViewPort owns it once attached */
    uint8_t *live;             /* Chip: the sprite the hardware reads */
    uint8_t *phases;           /* Fast if it can be had: the 16 shifts */
    uint16_t phase;
    uint8_t  on;
    const char *error;
} BN_BgSpriteHw;

/* How much of the background to set up. v0.70 died with an F-line
 * exception before the title ever appeared, and inspection did not
 * find it: every library offset checked out against the NDK. So this
 * is a dial, and the A1200 is the instrument.
 *
 *   0  off - nothing is built, the bitplanes keep the checker
 *   1  one showing per sprite: 64 of the field's 256 pixels, and a
 *      copper list of ~780 instructions instead of ~5 390
 *   2  the whole thing
 *
 * If 1 runs and 2 does not, the size of the copper list is the fault.
 * If neither runs, it is the sprites themselves. */
extern uint8_t bn_bgsprite_mode;

/* The pens sprite pairs 2/3 and 4/5 read. A pair owns four of the
 * first 32 pens and the first of them is the transparent one, so
 * pair 2/3 draws in 21..23 and pair 4/5 in 25..27. The frontend hands
 * these to bn39_reserve_pens with the background's three colours,
 * twice over, before it loads the palette. */
#define BN_BGSPR_PEN_COUNT 6u
extern const uint8_t bn_bgsprite_pens[BN_BGSPR_PEN_COUNT];

/* `Breaker bgtrace`: print each step of the open before it runs, so a
 * machine that stops leaves the guilty step as the last line in the
 * Shell. Off by default - in ordinary play it is only noise. */
extern uint8_t bn_bgsprite_trace;

/* The three colours of the checker, read off the map page. Returns 0
 * if that screen is not the plain background. */
int bn_bgsprite_colors(const uint8_t *page, uint8_t *colors);

/* Builds everything and attaches it. Returns 1 on success; on failure
 * nothing is attached and `error` says why. */
/* THE BORDER OUTSIDE THE PICTURE.
 *
 * The MSX fills everything around its 256x212 picture with COR_BORDA,
 * and the recording of the original shows that band above and below
 * the picture as well as beside it. The Amiga port had it only at the
 * sides, because the sides are 32 real pixels of the 320 and live in
 * the bitplanes, while above and below the picture there are no
 * bitplanes at all - what shows there is COLOR00, and COLOR00 was the
 * picture's own colour 0, black.
 *
 * So the band costs nothing to draw: it is two CMOVEs of COLOR00 in a
 * list that already exists. Black at the first line of the picture,
 * the border colour at the line past its last. The register keeps its
 * value through the blanking and into the top of the next frame, so
 * one write at the bottom paints both the bottom band and the top one.
 *
 * Set these before bn_bgsprite_hw_open(). Both zero leaves COLOR00
 * alone, which is what the port did before. */
extern uint16_t bn_bgsprite_color0_in;   /* RGB12 inside the picture */
extern uint16_t bn_bgsprite_color0_out;  /* RGB12 outside it */
extern uint16_t bn_bgsprite_last_line;   /* first line past the picture */

int bn_bgsprite_hw_open(BN_BgSpriteHw *hw, struct ViewPort *vp,
                        const uint8_t *page, const BN39_Renderer *r,
                        void *gfx_base);

/* Slides the background sideways. `phase` is taken modulo the sixteen
 * shifts, so a counter may simply climb. Costs one copy of the sprite
 * and nothing else. */
void bn_bgsprite_hw_scroll(BN_BgSpriteHw *hw, uint16_t phase);

void bn_bgsprite_hw_close(BN_BgSpriteHw *hw);

#endif
