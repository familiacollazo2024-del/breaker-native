/* DEMO_LACO never looks at VIDAS.
 *
 * BOLA_PERDIDA (9BCB) stops nothing. It plays the loss sound, takes one
 * life unless the counter is already empty (9BE5 jumps past the decrement
 * on zero) and inverts the ball on both axes, and play carries on. The
 * whole game over is one test inside JOGO_LACO, at B98D: VIDAS == 0, or
 * ESC. DEMO_LACO (BA43-BA5D) has no such test - only a key and
 * TEMPORIZADOR - so a demonstration that runs out of balls goes on
 * bouncing until its own timer ends it.
 *
 * Two runs of the same position, one marked as the demonstration and one
 * not, are what tell the two loops apart. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "bn_game_core.h"

/* Drive the ball out of the bottom edge over and over by leaving the
 * paddle where it cannot reach it. Returns the frame the state gave up
 * on, or 0 if it never did. */
static unsigned long run(int as_demo, unsigned *lives_out,
                         unsigned *losses_out, uint16_t *last_ball_y)
{
    BN_GameState g;
    BN_GameInput in;
    unsigned long frame;
    unsigned losses = 0u;

    bn_game_init(&g);
    if (as_demo) bn_game_demo_begin(&g);
    memset(&in, 0, sizeof in);
    in.launch = 1u;

    for (frame = 1ul; frame <= 20000ul; ++frame) {
        /* Park both paddles hard left; the ball is served to the right,
         * so it keeps escaping underneath them. */
        in.dx = -3;
        in.dx2 = -3;
        bn_game_step(&g, &in);
        bn_game_logic_frame(&g);
        if (g.lost_ball) ++losses;
        if (g.game_over) {
            *lives_out = g.lives;
            *losses_out = losses;
            *last_ball_y = g.ball_y;
            return frame;
        }
    }
    *lives_out = g.lives;
    *losses_out = losses;
    *last_ball_y = g.ball_y;
    return 0ul;
}

int main(void)
{
    unsigned long over_game, over_demo;
    unsigned lives_game, lives_demo, losses_game, losses_demo;
    uint16_t y_game, y_demo;
    BN_GameState g;
    BN_GameInput in;
    unsigned long f;
    uint16_t first_y, moved_after = 0u;

    over_game = run(0, &lives_game, &losses_game, &y_game);
    over_demo = run(1, &lives_demo, &losses_demo, &y_demo);

    printf("  match: over at frame %lu, %u lives, %u balls lost\n",
           over_game, lives_game, losses_game);
    printf("  demo : over at frame %lu, %u lives, %u balls lost\n",
           over_demo, lives_demo, losses_demo);

    /* A match ends: JOGO_LACO B98D. */
    assert(over_game > 0ul);
    assert(lives_game == 0u);
    assert(losses_game >= 5u);

    /* The demonstration does not, and it kept losing balls long after the
     * counter emptied - BOLA_PERDIDA leaves VIDAS at zero (9BE5) instead
     * of wrapping round to #FF. */
    assert(over_demo == 0ul);
    assert(lives_demo == 0u);
    assert(losses_demo > losses_game);

    /* And the physics is still running at the end of it: bn_game_step
     * returns early on game_over, so a moving ball proves the gate never
     * closed. */
    bn_game_init(&g);
    bn_game_demo_begin(&g);
    memset(&in, 0, sizeof in);
    in.launch = 1u;
    for (f = 1ul; f <= 20000ul; ++f) {
        in.dx = -3; in.dx2 = -3;
        bn_game_step(&g, &in);
        bn_game_logic_frame(&g);
        if (g.lives == 0u && !moved_after) {
            first_y = g.ball_y;
            /* let the loss sound's hundred ticks pass, then look again */
            {   unsigned long k;
                for (k = 0ul; k < 200ul; ++k) {
                    in.dx = -3; in.dx2 = -3;
                    bn_game_step(&g, &in);
                    bn_game_logic_frame(&g);
                }
            }
            moved_after = (uint16_t)(g.ball_y != first_y);
            assert(!g.game_over);
            break;
        }
    }
    assert(moved_after);

    puts("demo: an empty ball counter ends nothing (DEMO_LACO has no VIDAS test)");
    return 0;
}
