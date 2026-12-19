/* The copper's plan for the background sprites.
 *
 * Four sprites shown four times each cover the field's 256 pixels. The
 * whole risk in that is timing: a sprite moved while the beam is still
 * inside it tears. Real hardware is the only place to see that happen,
 * so what is checked here is the rule it would break - across one whole
 * line, every showing is sixteen pixels wide, they sit end to end from
 * the field's first pixel to its last, and no sprite is ever placed at
 * a point where its previous showing has not finished.
 *
 * What this cannot settle: whether the copper actually gets its write
 * in before the beam arrives. Each move has a sprite's width of slack
 * here, which should be plenty, but only the A1200 says so. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "bn_bgsprite_plan.h"

int main(void)
{
    BN_BgPlanStep steps[BN_BGPLAN_STEPS];
    uint8_t n, i, j;
    uint16_t field_lo = BN_BGPLAN_DIW_X + BN_BGPLAN_FIELD_X;
    uint16_t field_hi = (uint16_t)(field_lo + BN_BGPLAN_FIELD_W);
    uint8_t  covered[BN_BGPLAN_SLOTS];

    n = bn_bgsprite_plan_line(steps, (uint8_t)BN_BGPLAN_STEPS);
    assert(n == BN_BGPLAN_SLOTS);
    assert(bn_bgsprite_plan_line(steps, 0u) == 0u);
    assert(bn_bgsprite_plan_line(0, (uint8_t)BN_BGPLAN_STEPS) == 0u);

    /* The showings tile the field exactly, each one where its slot
     * says, none outside. */
    memset(covered, 0, sizeof covered);
    for (i = 0; i < n; ++i) {
        assert(steps[i].slot < BN_BGPLAN_SLOTS);
        assert(!covered[steps[i].slot]);
        covered[steps[i].slot] = 1u;
        assert(steps[i].x == field_lo + steps[i].slot * BN_BGSPR_WIDTH);
        assert(steps[i].x >= field_lo);
        assert(steps[i].x + BN_BGSPR_WIDTH <= field_hi);
    }
    for (i = 0; i < BN_BGPLAN_SLOTS; ++i) assert(covered[i]);

    /* Only sprites the game is free to use, and never sprite 0 or 1,
     * which Intuition keeps for the mouse pointer. */
    for (i = 0; i < n; ++i) {
        assert(steps[i].sprite >= BN_BGPLAN_FIRST_SPR);
        assert(steps[i].sprite < BN_BGPLAN_FIRST_SPR + BN_BGSPR_COUNT);
        assert(steps[i].sprite < 8u);
    }

    /* The rule that matters: when a sprite is placed, its previous
     * showing has ended - the wait is at or after that pixel, and the
     * new position is at or after the wait. */
    for (i = 0; i < n; ++i) {
        uint16_t prev_end = 0u;
        int found = 0;
        for (j = 0; j < i; ++j)
            if (steps[j].sprite == steps[i].sprite) {
                prev_end = (uint16_t)(steps[j].x + BN_BGSPR_WIDTH);
                found = 1;
            }
        if (!found) { assert(steps[i].wait_x == 0u); continue; }
        assert(steps[i].wait_x >= prev_end);
        assert(steps[i].x >= steps[i].wait_x);
        /* And the copper is not asked to wait for something already
         * past, which would stall the line. */
        assert(steps[i].wait_x <= steps[i].x);
    }

    /* The copper runs them in order, so the waits must not go
     * backwards. */
    for (i = 1; i < n; ++i)
        if (steps[i].wait_x && steps[i - 1].wait_x)
            assert(steps[i].wait_x >= steps[i - 1].wait_x);

    /* SPRxPOS carries the line and the top eight bits of x; the ninth
     * bit is the one that goes into SPRxCTL. */
    for (i = 0; i < n; ++i) {
        uint16_t pos = bn_bgsprite_plan_pos(&steps[i], 0u);
        assert((pos >> 8) == (BN_BGPLAN_DIW_Y & 0xFFu));
        assert((pos & 0xFFu) == ((steps[i].x >> 1) & 0xFFu));
        assert(bn_bgsprite_plan_hbit(&steps[i]) == (steps[i].x & 1u));
    }
    {
        uint16_t last = bn_bgsprite_plan_pos(&steps[0],
                                             BN_BGPLAN_LINES - 1u);
        /* The field's last line still fits in eight bits of vertical,
         * so no copper list needs the wait past line 255 split in two. */
        assert(BN_BGPLAN_DIW_Y + BN_BGPLAN_LINES - 1u < 256u);
        assert((last >> 8) ==
               ((BN_BGPLAN_DIW_Y + BN_BGPLAN_LINES - 1u) & 0xFFu));
    }

    /* Every showing of every sprite shares one control word, so they
     * must all want the same ninth bit of x. */
    for (i = 1; i < n; ++i)
        assert(bn_bgsprite_plan_hbit(&steps[i]) ==
               bn_bgsprite_plan_hbit(&steps[0]));

    printf("bgsprite plan: %u showings of %u sprites, x %u to %u, "
           "%u copper words a line\n",
           n, (unsigned)BN_BGSPR_COUNT, field_lo, field_hi,
           (unsigned)(n * 2u + (n - BN_BGSPR_COUNT) * 2u));
    return 0;
}
