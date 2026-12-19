#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "bn_game_core.h"

int main(void)
{
    BN_GameState g;
    BN_GameInput in;

    memset(&g, 0, sizeof(g));
    memset(&in, 0x7f, sizeof(in));
    g.paddle_x = 0x31u;
    g.paddle_dx = -1;
    g.paddle_dy = 2;
    g.ball_x = 0x8A80u;
    g.ball_vx = (int16_t)-0x0200;
    bn_game_demo_control(&g, &in);
    assert(in.dx == 3);
    assert(in.dy == 2);             /* DEMO does not overwrite RAQ1_DY */
    assert(g.paddle2_x == 0x8Au);   /* RAQ2_X follows BOLA_X directly */
    assert(in.dx2 == -2);
    assert(in.launch == 1u && in.pause == 0u);

    g.paddle_x = 0x80u;
    g.paddle_dx = -2;
    g.ball_x = 0x4411u;
    g.ball_vx = 0x0100;
    bn_game_demo_control(&g, &in);
    assert(in.dx == -2);            /* retain direction inside limits */
    assert(g.paddle2_x == 0x44u);
    assert(in.dx2 == 1);

    g.paddle_x = 0xC9u;
    g.paddle_dx = 3;
    bn_game_demo_control(&g, &in);
    assert(in.dx == -3);

    puts("ATTRACT_CONTROLLER: PASS");
    return 0;
}
