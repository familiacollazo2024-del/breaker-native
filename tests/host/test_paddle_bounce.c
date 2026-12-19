/* COLISAO_RAQUETE (9A29): the paddle has to be solid.
 *
 * It was not. The port inverted the direction test - 9A4C-9A54 reads
 * BOLA_VY_INT, masks #80 and *skips* the inversion when the bit is set, so
 * the bounce happens when the ball is coming DOWN. The port bounced only
 * when the ball was already going up, which can never happen on the way in,
 * and the ball fell straight through both paddles to the loss line. */
#include <assert.h>
#include <stdio.h>

#include "bn_game_core.h"

static void drop_onto(BN_GameState *g, int px, int py, int ball_dx)
{
    bn_game_init(g);
    g->two_players = 1u;          /* keep the paddles independent */
    g->paddle_y = 0xDCu;          /* hide the upper one */
    g->paddle_x = (uint8_t)px;
    g->paddle2_x = (uint8_t)px;
    g->ball_x = (uint16_t)((px + ball_dx) << 8);
    g->ball_y = (uint16_t)(150 << 8);
    g->ball_vx = 0;
    g->ball_vy = 0x0200;          /* two pixels a frame, downward */
    (void)py;
}

static int falls_through(int ball_dx)
{
    BN_GameState g;
    BN_GameInput in;
    int i;

    in.dx = 0; in.dy = 0; in.dx2 = 0; in.launch = 0; in.pause = 0;
    drop_onto(&g, 0x80, 0xB6, ball_dx);
    for (i = 0; i < 40; ++i) {
        bn_game_step(&g, &in);
        /* BOLA_PERDIDA inverts Y too, so the loss has to be tested first or
         * it reads as a bounce - which is how the original defect hid. */
        if (g.lost_ball) return 1;        /* went past */
        if (g.ball_vy < 0) return 0;      /* bounced */
    }
    return 1;
}

int main(void)
{
    int dx;

    /* Inside the paddle the ball comes back. The window COLISAO_RAQUETE
     * computes is BOLA_X - (RAQ_X - 12) in [4, RAQ_LARGURA + 8), which for
     * the normal 24-pixel paddle is x - RAQ_X in [-8, +19]. */
    for (dx = -8; dx <= 16; dx += 4) {
        if (falls_through(dx)) {
            printf("    a bola atravessou a raquete em x%+d\n", dx);
            assert(0 && "the paddle must be solid where it is drawn");
        }
    }

    /* Outside it, the ball is lost - the paddle is not wider than it looks. */
    assert(falls_through(-16));
    assert(falls_through(+28));

    /* And the paddle's own movement is passed on, whichever way the ball
     * travels: FISICA_BOLA (9C54-9C8A) calls COLISAO_RAQUETE with no guard
     * on the ball's direction. */
    {
        BN_GameState g;
        BN_GameInput in;
        int16_t before;
        in.dx = 2; in.dy = 0; in.dx2 = 2; in.launch = 0; in.pause = 0;
        drop_onto(&g, 0x80, 0xB6, 0);
        g.ball_y = (uint16_t)(172 << 8);   /* already in the window */
        g.ball_vx = -0x0200;
        before = g.ball_vx;
        bn_game_step(&g, &in);
        assert(g.ball_vx != before);       /* the paddle pushed it */
    }

    puts("PADDLE_BOUNCE: PASS");
    return 0;
}
