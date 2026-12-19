#include <assert.h>
#include <stdio.h>
#include "bn_game_core.h"

int main(void) {
    BN_GameState g;
    unsigned i;
    bn_game_init(&g);
    assert(g.scroll_y == 0xFFu && g.scroll_count == 0u);
    assert(bn_game_start_scroll(&g) == 0u); /* PODE_ROLAR is initially clear. */

    bn_game_set_scroll_allowed(&g, 1u);
    assert(bn_game_start_scroll(&g) == 1u);
    assert(g.scroll_count == 16u);
    assert(bn_game_start_scroll(&g) == 0u); /* no nested scroll */

    g.ball_y = 0x1200u;
    g.map_offset_y = 0u;
    for (i = 0; i < 15u; ++i) {
        assert(bn_game_scroll_step(&g) == 1u);
        assert(g.scroll_count == (uint8_t)(15u-i));
        assert(g.scroll_allowed == 1u);
    }
    assert(g.ball_y == 0x2100u);
    assert(g.scroll_y == 0xF0u);
    assert(g.map_offset_y == 0xF1u);
    assert(bn_game_scroll_step(&g) == 1u);
    assert(g.scroll_count == 0u && g.scroll_allowed == 0u);
    assert(g.ball_y == 0x2200u && g.scroll_y == 0xEFu);
    assert(g.scroll_steps_done == 16u);
    assert(bn_game_scroll_step(&g) == 0u);

    /* Elevator scrolls the scenery but does not compensate ball Y. */
    bn_game_set_scroll_allowed(&g, 1u);
    assert(bn_game_start_scroll(&g) == 1u);
    g.mode_elevator = 1u;
    g.ball_y = 0x4567u;
    assert(bn_game_scroll_step(&g) == 1u);
    assert(g.ball_y == 0x4567u);
    assert(g.scroll_count == 15u);
    puts("BN36_SCROLL_TEST: PASS");
    return 0;
}
