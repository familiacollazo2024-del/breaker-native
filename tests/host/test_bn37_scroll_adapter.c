#include <assert.h>
#include <stdio.h>
#include "bn_scroll_aga37.h"
int main(void) {
    BN_GameState g;
    BN_ScrollAGA37 d;
    bn_game_init(&g);
    assert(bn_scroll_aga37_snapshot(&g, &d));
    assert(!d.active && d.remaining_steps == 0u);
    bn_game_set_scroll_allowed(&g, 1u);
    assert(bn_game_start_scroll(&g));
    assert(bn_game_scroll_step(&g));
    assert(bn_scroll_aga37_snapshot(&g, &d));
    assert(d.active && d.remaining_steps == 15u);
    assert(d.fine_y == 1u && d.entering_line_y == 0xFFu);
    assert(bn_scroll_aga37_source_y(&d, 255u) == 0u);
    g.mode_elevator = 1u;
    assert(bn_scroll_aga37_snapshot(&g, &d) && d.elevator_mode);
    puts("BN37_SCROLL_ADAPTER_TEST: PASS");
    return 0;
}
