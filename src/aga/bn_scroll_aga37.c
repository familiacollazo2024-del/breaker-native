#include "bn_scroll_aga37.h"

uint8_t bn_scroll_aga37_snapshot(const BN_GameState *game,
                                 BN_ScrollAGA37 *out)
{
    if (!game || !out) return 0u;
    out->active = game->scroll_count ? 1u : 0u;
    out->remaining_steps = game->scroll_count;
    out->fine_y = (uint8_t)(game->scroll_steps_done & 0x0Fu);
    out->entering_line_y = game->map_offset_y;
    out->elevator_mode = game->mode_elevator ? 1u : 0u;
    /* Original MAPA_DESLOC_Y is an 8-bit wrapping line coordinate. */
    out->map_line = (uint16_t)game->map_offset_y;
    return 1u;
}

uint8_t bn_scroll_aga37_source_y(const BN_ScrollAGA37 *scroll,
                                 uint8_t screen_y)
{
    if (!scroll) return screen_y;
    /* Source line advances opposite to the MSX display scroll counter.
     * The byte cast deliberately preserves the original 8-bit wrap. */
    return (uint8_t)(screen_y + scroll->fine_y);
}
