#include <stdio.h>
#include "bn_game_core.h"
int main(void) {
    BN_GameState g; BN_GameInput in; unsigned int i; unsigned int x0;
    bn_game_init(&g);
    x0=g.ball_x;
    in.dx=2; in.dy=0; in.dx2=0; in.launch=0; in.pause=0;
    for(i=0;i<20u;i++) bn_game_step(&g,&in);
    if(g.paddle_x!=(unsigned char)(0x80+40)) return 1;
    if(g.ball_x==x0 && g.ball_y==0x0090u) return 2;
    if(g.lives>5u || g.paddle_x>0xE6u) return 3;
    puts("BN44_LIVE_CORE_INTEGRATION_TEST: PASS");
    return 0;
}
