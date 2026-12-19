#include <assert.h>
#include <stdio.h>
#include "bn_game_core.h"

static void init_input(BN_GameInput *in) {
    in->dx=0; in->dy=0; in->dx2=0; in->launch=0; in->pause=0;
}

int main(void) {
    BN_GameState g; BN_GameInput in;
    bn_game_init(&g); init_input(&in);
    assert(g.ball_x==0x8000 && g.ball_y==0x0090);
    assert(g.ball_vx==0x0200 && g.ball_vy==0x0200);
    assert(g.lives==5 && g.paddle_x==0x80 && g.paddle_y==0x90);
    assert(g.paddle2_x==0x80);
    assert(sizeof(g.map)==1024);

    /* MOVE_RAQUETES moves the two horizontal paddles independently - which
     * only happens with two players. With one player JOGO_LACO (B984) copies
     * RAQ1_X into RAQ2_X every frame, so opposite movement cannot occur;
     * test_game_init.c covers that side. */
    bn_game_set_two_players(&g,1u);
    in.dx=10; in.dx2=-7; in.dy=3;
    bn_game_step(&g,&in);
    assert(g.paddle_x==0x8A && g.paddle2_x==0x79 && g.paddle_y==0x93);

    /* Exact inclusive horizontal clamps from 9AAF..9ABE and 9ACB..9ADA. */
    in.dx=127; in.dx2=-127; in.dy=0;
    bn_game_step(&g,&in);
    assert(g.paddle_x==0xE6 && g.paddle2_x==0x16);
    g.paddle_x=0x30; in.dx=-127; in.dx2=127;
    bn_game_step(&g,&in);
    assert(g.paddle_x==0x16 && g.paddle2_x==0x95);

    /* RAQ1_Y=#DC is the hidden-paddle sentinel; Y must remain unchanged. */
    g.paddle_y=0xDC; in.dx=0; in.dx2=0; in.dy=-20;
    bn_game_step(&g,&in);
    assert(g.paddle_y==0xDC);

    /* Tile accessor protects all out-of-range map accesses. */
    assert(bn_game_tile_at(&g,-1,0)==0x80);
    assert(bn_game_tile_at(&g,32,0)==0x80);
    puts("BN32_CORE_AUDIT_TEST: PASS");
    return 0;
}
