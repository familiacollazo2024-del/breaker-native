#ifndef BN_SCROLL_AGA37_H
#define BN_SCROLL_AGA37_H
#include <stdint.h>
#include "bn_game_core.h"

/* AGA-side scroll descriptor. This is a display contract, not a claim that
 * Copper/bitplane hardware has already been programmed. */
typedef struct BN_ScrollAGA37 {
    uint8_t fine_y;             /* 0..15 pixel phase */
    uint8_t remaining_steps;    /* 0..16 */
    uint8_t entering_line_y;    /* logical line to prepare next */
    uint8_t elevator_mode;
    uint8_t active;
    uint16_t map_line;          /* wrapped logical map line */
} BN_ScrollAGA37;

uint8_t bn_scroll_aga37_snapshot(const BN_GameState *game,
                                 BN_ScrollAGA37 *out);
/* Convert a screen Y (0..255) to the source Y in the 256-line viewport.
 * Fine phase is kept separate: the renderer must combine it with its
 * bitplane/Copper strategy and must not treat it as BPLCON1 horizontal scroll. */
uint8_t bn_scroll_aga37_source_y(const BN_ScrollAGA37 *scroll,
                                 uint8_t screen_y);
#endif
