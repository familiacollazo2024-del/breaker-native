#ifndef BN_BGSPRITE_PLAN_H
#define BN_BGSPRITE_PLAN_H
#include <stdint.h>
#include "bn_bgsprite.h"

/* Where the copper puts each sprite, line by line, so the four of them
 * cover the field's 256 pixels sixteen at a time.
 *
 * A sprite can be shown again further along the same line by writing
 * SPRxPOS after it has finished drawing - R-Type 2 and Risky Woods both
 * live on this. The catch is the word "finished": write the position
 * while the beam is still inside the sprite and the picture tears. The
 * hardware is the only place that can be seen, and it is not here, so
 * the plan is built as data and the rule is checked by
 * tests/host/test_bgsprite_plan.c instead: no sprite is ever moved
 * between the pixel it starts on and the pixel it ends on.
 *
 * Positions are in Amiga hardware pixels, where the first pixel the
 * display window shows is BN_BGPLAN_DIW_X. Everything else about the
 * screen follows the port's own geometry: the field is 256 wide at x 32
 * of a 320 pixel screen. */

#define BN_BGPLAN_DIW_X    0x81u  /* PAL lores, the usual DIWSTRT */
#define BN_BGPLAN_DIW_Y    0x2Cu
#define BN_BGPLAN_FIELD_X    32u  /* the field inside the screen */
#define BN_BGPLAN_FIELD_W   256u
#define BN_BGPLAN_LINES     192u
#define BN_BGPLAN_FIRST_SPR   2u  /* 0 and 1 are Intuition's pointer */

/* Sixteen showings of sixteen pixels fill the field. */
#define BN_BGPLAN_SLOTS (BN_BGPLAN_FIELD_W / BN_BGSPR_WIDTH)

typedef struct BN_BgPlanStep {
    uint8_t  sprite;   /* 0..7, the hardware sprite */
    uint8_t  slot;     /* which of the sixteen showings */
    uint16_t x;        /* hardware pixel it is placed at */
    uint16_t wait_x;   /* hardware pixel the copper waits for first;
                        * 0 means no wait - it is set at the top */
} BN_BgPlanStep;

#define BN_BGPLAN_STEPS BN_BGPLAN_SLOTS

/* Builds the steps for one line. They come out in the order the copper
 * must run them. Returns the number written, 0 on bad arguments. */
uint8_t bn_bgsprite_plan_line(BN_BgPlanStep *steps, uint8_t max);

/* The value SPRxPOS takes for a step on a given display line, and the
 * SPRxCTL low bit that goes with it. The horizontal start is nine bits:
 * eight in SPRxPOS and the last one in SPRxCTL, which is why the data's
 * control word has to agree with the plan. */
uint16_t bn_bgsprite_plan_pos(const BN_BgPlanStep *step, uint16_t line);
uint8_t  bn_bgsprite_plan_hbit(const BN_BgPlanStep *step);

#endif
