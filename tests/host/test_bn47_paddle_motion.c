#include <assert.h>
#include <stdio.h>
#include "bn_game_core.h"
#include "bn_joystick.h"

int main(void)
{
    BN_GameState g;
    BN_GameInput in;
    int8_t dx, dy;
    bn_game_init(&g);
    in.dx=0; in.dy=0; in.dx2=0; in.launch=0; in.pause=0;

    bn_decode_joy1dat(0x0003u, &dx, &dy);
    in.dx=dx; in.dx2=dx; in.dy=dy; bn_game_step(&g,&in);
    assert(g.paddle_x==0x83u && g.paddle2_x==0x83u);  /* +3 */

    bn_decode_joy1dat(0x0300u, &dx, &dy);
    in.dx=dx; in.dx2=dx; in.dy=dy; bn_game_step(&g,&in);
    assert(g.paddle_x==0x80u && g.paddle2_x==0x80u);

    bn_decode_joy1dat(0x0100u, &dx, &dy);
    in.dx=dx; in.dx2=dx; in.dy=dy; bn_game_step(&g,&in);
    assert(g.paddle_y==0x8Du);  /* -3 */

    bn_decode_joy1dat(0x0001u, &dx, &dy);
    in.dx=dx; in.dx2=dx; in.dy=dy; bn_game_step(&g,&in);
    assert(g.paddle_y==0x90u);

    /* The point of three rather than two: the ball also moves two pixels a
     * frame, so a paddle limited to two can never gain on it. A paddle that
     * tracks the ball at whatever speed the decoder gives has to be able to
     * keep it alive; at two it loses every life in about a minute. */
    {
        long frame;
        int8_t jx, jy;
        unsigned losses = 0u;

        bn_decode_joy1dat(0x0003u, &jx, &jy);   /* the real step */
        bn_game_init(&g);
        in.dy = 0; in.launch = 0; in.pause = 0;

        for (frame = 0; frame < 20000L && !g.game_over; ++frame) {
            int bx = (int)(g.ball_x >> 8), px = (int)g.paddle2_x;
            int d = bx - px;
            int s = (d > 0) ? ((d < jx) ? d : jx) : ((d < 0) ? ((-d < jx) ? d : -jx) : 0);
            in.dx = (int8_t)s;
            in.dx2 = in.dx;
            bn_game_step(&g, &in);
            if (g.lost_ball) ++losses;
        }
        printf("    %ld quadros seguindo a bola: %u perdas, %u vidas\n",
               frame, losses, (unsigned)g.lives);
        assert(frame == 20000L);        /* no game over */
        assert(losses == 0u);           /* and not a single life lost */
    }

    puts("BN47_PADDLE_MOTION_TEST: PASS");
    return 0;
}
