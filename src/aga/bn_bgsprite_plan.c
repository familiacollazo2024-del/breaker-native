#include "bn_bgsprite_plan.h"

uint8_t bn_bgsprite_plan_line(BN_BgPlanStep *steps, uint8_t max)
{
    uint8_t slot, n = 0;
    const uint8_t sprites = (uint8_t)BN_BGSPR_COUNT;

    if (!steps || max < BN_BGPLAN_STEPS) return 0;

    for (slot = 0; slot < BN_BGPLAN_SLOTS; ++slot) {
        BN_BgPlanStep *s = &steps[n];
        uint8_t which = (uint8_t)(slot % sprites);
        s->sprite = (uint8_t)(BN_BGPLAN_FIRST_SPR + which);
        s->slot   = slot;
        s->x = (uint16_t)(BN_BGPLAN_DIW_X + BN_BGPLAN_FIELD_X +
                          (uint16_t)slot * BN_BGSPR_WIDTH);
        if (slot < sprites) {
            /* The first showing of each sprite is set up before the
             * beam reaches the field, so it needs no wait of its own. */
            s->wait_x = 0u;
        } else {
            /* Every later showing waits until that sprite has finished
             * the one before: its previous slot was `sprites` back, so
             * it ends one sprite-width past where it began. */
            uint16_t prev_x = (uint16_t)(s->x -
                (uint16_t)sprites * BN_BGSPR_WIDTH);
            s->wait_x = (uint16_t)(prev_x + BN_BGSPR_WIDTH);
        }
        ++n;
    }
    return n;
}

uint16_t bn_bgsprite_plan_pos(const BN_BgPlanStep *step, uint16_t line)
{
    uint16_t v;
    if (!step) return 0u;
    v = (uint16_t)(BN_BGPLAN_DIW_Y + line);
    return (uint16_t)(((v & 0xFFu) << 8) | ((step->x >> 1) & 0xFFu));
}

uint8_t bn_bgsprite_plan_hbit(const BN_BgPlanStep *step)
{
    return step ? (uint8_t)(step->x & 1u) : 0u;
}
