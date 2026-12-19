#include <assert.h>
#include <stdio.h>
#include "bn_game_core.h"

int main(void) {
    BN_GameState g;
    bn_game_init(&g);
    assert(g.score == 0u && g.destroyed_bricks == 0u);
    assert(bn_game_commit_brick_erase(&g) == 0u);

    /* Equivalent to ATINGE_TIJOLO setting its deferred-erase record. */
    g.brick_erase_pending = 1u;
    g.pending_brick_x = 0x40u;
    g.pending_brick_y = 0x28u;
    g.pending_brick_type = 0x12u;
    assert(g.score == 0u && g.destroyed_bricks == 0u);

    /* LOGICA_QUADRO acknowledges the visual erase and awards one point. */
    assert(bn_game_commit_brick_erase(&g) == 1u);
    assert(g.brick_erase_pending == 0u);
    assert(g.score == 1u && g.destroyed_bricks == 1u);
    assert(bn_game_commit_brick_erase(&g) == 0u);
    assert(g.score == 1u && g.destroyed_bricks == 1u);

    puts("BN34_DEFERRED_BRICK_ERASE_TEST: PASS");
    return 0;
}
