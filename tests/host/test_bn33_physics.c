#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "bn_game_core.h"

static void neutral(BN_GameInput *in) {
    memset(in,0,sizeof(*in));
}
static void clear_map(BN_GameState *g) {
    memset(g->map,0xFF,sizeof(g->map));
}
int main(void) {
    BN_GameState g; BN_GameInput in;
    bn_game_init(&g); neutral(&in);
    assert(g.ball_x==0x8000 && g.ball_y==0x0090);
    assert(g.lives==5);

    /* BOLA_PERDIDA: bottom threshold #C4, life decrement, Y then X invert. */
    clear_map(&g); g.ball_x=0x8000; g.ball_y=0xC400;
    g.ball_vx=0x0100; g.ball_vy=0x0100; g.lives=2;
    bn_game_step(&g,&in);
    assert(g.lost_ball==1 && g.lives==1);
    assert(g.ball_vx==-0x0200 && g.ball_vy==-0x0200);
    assert(g.ball_y==0xC200);

    /* The final life ends the game in JOGO_LACO (B98D), after LOGICA_QUADRO,
     * not inside BOLA_PERDIDA. The loss pause is measured by the sound, so
     * it has to be released before the ball can be lost again. */
    bn_game_init(&g); clear_map(&g);
    g.ball_x=0x8000; g.ball_y=0xC400; g.ball_vx=0x0100; g.ball_vy=0x0100;
    g.lives=1;
    bn_game_step(&g,&in);
    assert(g.lost_ball==1 && g.lives==0);
    assert(g.game_over==0);                  /* the frame still finishes */
    bn_game_logic_frame(&g);
    assert(g.game_over==1);

    /* Top edge: upward ball below #08 reverses; scroll request starts below #28. */
    bn_game_init(&g); clear_map(&g); g.ball_x=0x8000; g.ball_y=0x2000;
    g.ball_vx=0; g.ball_vy=-0x0100;
    bn_game_step(&g,&in);
    assert(g.ball_vy==-0x0100 && g.scroll_requested==1);
    assert(g.ball_y==0x1F00);

    /* The hard top boundary is the wall cell above the first map row. */
    g.ball_y=0x0500; g.ball_vy=-0x0100;
    bn_game_step(&g,&in);
    assert(g.ball_vy==0x0200);

    /* LOGICA_QUADRO: points are awarded only after the renderer confirms
     * both visual halves of the pending brick have been erased. */
    bn_game_init(&g);
    assert(g.score==0 && g.destroyed_bricks==0);
    assert(bn_game_commit_brick_erase(&g)==0);
    g.brick_erase_pending=1;
    g.pending_brick_x=0x40; g.pending_brick_y=0x28;
    g.pending_brick_type=0x12;
    assert(g.score==0 && g.destroyed_bricks==0);
    assert(bn_game_commit_brick_erase(&g)==1);
    assert(g.score==1 && g.destroyed_bricks==1);
    assert(g.brick_erase_pending==0);
    assert(bn_game_commit_brick_erase(&g)==0);
    assert(g.score==1 && g.destroyed_bricks==1);

    /* ATINGE_TIJOLO (9B3B): on a right-half hit it steps left first, then
     * reads the left cell's bit 4 to locate the top row. The screen Y is the
     * physical ring row minus MAPA_DESLOC_Y, not simply row * 8. */
    bn_game_init(&g); clear_map(&g);
    g.ball_x=0x4700; g.ball_y=0x1800; g.ball_vx=0x0100; g.ball_vy=0;
    g.map_offset_y=0x10u;
    g.map[5u*32u+9u]=0x01u; /* right half; deliberately no lower bit */
    g.map[5u*32u+8u]=0x10u; /* left cell says this is the lower half */
    g.map[4u*32u+8u]=0x00u;
    g.map[4u*32u+9u]=0x01u;
    bn_game_step(&g,&in);
    assert(g.brick_erase_pending==1u);
    assert(g.pending_brick_x==0x40u);
    assert(g.pending_brick_y==0x10u); /* (row 4 * 8) - offset 0x10 */
    assert(g.map[4u*32u+8u]==0xFFu && g.map[4u*32u+9u]==0xFFu);
    assert(g.map[5u*32u+8u]==0xFFu && g.map[5u*32u+9u]==0xFFu);

    /* VERIFICA_CELULA: #ED enters elevator mode and freezes ball movement. */
    bn_game_init(&g); clear_map(&g); g.map[16]=0xED;
    {
        uint16_t oldx=g.ball_x, oldy=g.ball_y;
        bn_game_step(&g,&in);
        assert(g.mode_elevator==1 && g.scroll_requested==1);
        assert(g.ball_x==oldx && g.ball_y==oldy);
    }
    /* #FD releases elevator mode. */
    g.map[16]=0xFD;
    bn_game_step(&g,&in);
    assert(g.mode_elevator==0);

    puts("BN33_ORIGINAL_PHYSICS_TEST: PASS");
    return 0;
}
