/* DEMO (B9BB-BA60): the seed of RAQ1_DX, the sweep between #32 and #C9,
 * RAQ2 put on the ball, and the one-player rule of JOGO_LACO staying out
 * of the demonstration's path. */
#include <assert.h>
#include <stdio.h>

#include "bn_game_core.h"

int main(void)
{
    BN_GameState g;
    BN_GameInput in;
    int i, went_right = 0, went_left = 0, min_x = 0x100, max_x = -1;

    /* Without B9F5's seed the first pass finds RAQ1_X at #80, which is
     * neither below #32 nor at/above #C9, keeps the previous delta - zero
     * - and the upper paddle never moves. */
    bn_game_init(&g);
    assert(g.paddle_x == 0x80);
    assert(g.paddle_dx == 0);
    bn_game_demo_control(&g, &in);
    assert(in.dx == 0);

    bn_game_init(&g);
    bn_game_demo_begin(&g);
    assert(g.demo == 1u);
    assert(g.paddle_dx == 3);        /* B9F5-B9F7 */
    bn_game_demo_control(&g, &in);
    assert(in.dx == 3);

    /* The sweep: run the controller and the step together and watch the
     * upper paddle cross the field and come back. */
    bn_game_init(&g);
    bn_game_demo_begin(&g);
    for (i = 0; i < 1200; ++i) {
        bn_game_demo_control(&g, &in);
        if (in.dx > 0) went_right = 1;
        if (in.dx < 0) went_left = 1;
        bn_game_step(&g, &in);
        if (g.game_over) break;
        if ((int)g.paddle_x < min_x) min_x = (int)g.paddle_x;
        if ((int)g.paddle_x > max_x) max_x = (int)g.paddle_x;
    }
    assert(went_right && went_left);
    /* BA00/BA10: it turns at #32 and at #C9, and the clamp in the mover
     * never gets a chance to pin it to a wall. */
    assert(min_x < 0x40);
    assert(max_x > 0xC0);
    assert(min_x >= 0x16 && max_x <= 0xE6);

    /* BA25-BA2F: RAQ2_X is the ball's high byte, and LB97E's mirroring
     * must not overwrite it - that rule lives in JOGO_LACO, which the
     * demonstration never runs. */
    bn_game_init(&g);
    bn_game_demo_begin(&g);
    g.ball_x = 0x4000u;
    g.paddle_x = 0xA0u;
    bn_game_demo_control(&g, &in);
    assert(g.paddle2_x == 0x40u);
    assert(g.two_players == 0u);
    bn_game_step(&g, &in);
    assert(g.paddle2_x != 0xA0u);

    /* A real one-player game does the opposite: the lower paddle is put
     * on the upper one every frame. */
    bn_game_init(&g);
    g.paddle_x = 0xA0u;
    g.paddle2_x = 0x40u;
    in.dx = 0; in.dy = 0; in.dx2 = 0; in.launch = 0; in.pause = 0;
    bn_game_step(&g, &in);
    assert(g.paddle2_x == 0xA0u);

    puts("demo control: seed, sweep and RAQ2 on the ball");
    return 0;
}
