#include <assert.h>
#include <stdio.h>
#include "bn_game_core.h"

int main(void) {
    BN_GameState g;
    bn_game_init(&g);
    assert(g.player_turn == 0u && g.next_player_switch == 100u);
    assert(bn_game_logic_frame(&g) == 0u);
    g.score = 99u;
    bn_game_set_two_players(&g, 1u);
    assert(bn_game_logic_frame(&g) == 0u);
    g.score = 100u;
    assert(bn_game_logic_frame(&g) == 1u);
    assert(g.player_turn == 1u && g.controller_swap == 1u);
    assert(g.next_player_switch == 200u);
    assert(bn_game_logic_frame(&g) == 0u);
    g.score = 250u;
    assert(bn_game_logic_frame(&g) == 1u);
    assert(g.player_turn == 0u && g.controller_swap == 0u);
    assert(g.next_player_switch == 300u);
    bn_game_set_two_players(&g, 0u);
    g.score = 500u;
    assert(bn_game_logic_frame(&g) == 0u);
    assert(g.player_turn == 0u && g.controller_swap == 0u);
    puts("BN35_PLAYER_SWITCH_TEST: PASS");
    return 0;
}
