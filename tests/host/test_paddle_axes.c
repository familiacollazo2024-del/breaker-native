/* The two paddles do not move alike, and the original says exactly how.
 *
 * MOVE_RAQUETES (9AA7):
 *   RAQ2_X += RAQ2_DX, clamped to [#16, #E6]        9AA7-9AC0
 *   RAQ1_X += RAQ1_DX, clamped to [#16, #E6]        9AC3-9ADC
 *   RAQ1_Y += RAQ1_DY, clamped to [#28, #A0],       9ADF-9B00
 *     and skipped entirely while RAQ1_Y is the #DC sentinel
 * RAQ2 has no Y of its own anywhere: FISICA_BOLA tests it against the
 * constant #B6 (9C85), and MOVE_RAQUETES writes only X into its four
 * sprite slots (9B27-9B37) while RAQ1 gets both (9B03-9B25).
 *
 * So the upper paddle - RAQ1, which JOGO_INIT starts at #80,#90
 * (AABE-AAC5) - is the one that roams both axes, and the lower one sits
 * at #B6 and only slides sideways. With one player LB97E (B984-B987)
 * gives it RAQ1's X, which is the lock between them.
 *
 * DEMO_LACO never writes RAQ1_DY - only RAQ1_DX, RAQ2_X and RAQ2_DX -
 * so throughout the demonstration the upper paddle stays on the #90 it
 * started at. That is the original's doing, not a port's omission, and
 * the last case here pins it down. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "bn_game_core.h"

static void run(BN_GameState *g, int8_t dx, int8_t dy, int8_t dx2,
                unsigned frames)
{
    BN_GameInput in;
    unsigned i;
    memset(&in, 0, sizeof in);
    in.launch = 1u;
    for (i = 0; i < frames; ++i) {
        in.dx = dx; in.dy = dy; in.dx2 = dx2;
        bn_game_step(g, &in);
        bn_game_logic_frame(g);
    }
}

int main(void)
{
    BN_GameState g;

    /* JOGO_INIT AABE-AAC5. */
    bn_game_init(&g);
    assert(g.paddle_x == 0x80u);
    assert(g.paddle_y == 0x90u);
    printf("  start: x %02X, y %02X\n", g.paddle_x, g.paddle_y);

    /* Up, to the 9AF4 clamp. */
    run(&g, 0, -3, 0, 200u);
    printf("  held up:    y %02X (floor #28)\n", g.paddle_y);
    assert(g.paddle_y == 0x28u);

    /* Down, to the 9AFE clamp. */
    run(&g, 0, 3, 0, 200u);
    printf("  held down:  y %02X (ceiling #A0)\n", g.paddle_y);
    assert(g.paddle_y == 0xA0u);

    /* And it really travels, rather than jumping between the stops. */
    {
        uint8_t before = g.paddle_y;
        run(&g, 0, -3, 0, 4u);
        printf("  four up:    y %02X -> %02X\n", before, g.paddle_y);
        assert(g.paddle_y < before);
        assert((unsigned)(before - g.paddle_y) == 12u);   /* 4 x 3 */
    }

    /* Sideways, to both 9AD0/9ADA stops. */
    run(&g, -3, 0, 0, 200u);
    assert(g.paddle_x == 0x16u);
    run(&g, 3, 0, 0, 200u);
    assert(g.paddle_x == 0xE6u);
    printf("  sideways:   x reaches #16 and #E6\n");

    /* One player: LB97E hands RAQ1's X to RAQ2, so the lower paddle is
     * locked to the upper one left and right. */
    bn_game_init(&g);
    bn_game_set_two_players(&g, 0u);
    run(&g, -3, -3, 0, 30u);
    printf("  one player: upper x %02X y %02X, lower x %02X\n",
           g.paddle_x, g.paddle_y, g.paddle2_x);
    assert(g.paddle2_x == g.paddle_x);
    assert(g.paddle_y != 0x90u);          /* the upper one did move */

    /* The #DC sentinel parks it: 9ADF-9AE4 skips the vertical step. */
    bn_game_init(&g);
    g.paddle_y = 0xDCu;
    run(&g, 0, -3, 0, 20u);
    assert(g.paddle_y == 0xDCu);
    printf("  parked at #DC: stays %02X\n", g.paddle_y);

    /* The demonstration leaves it where JOGO_INIT put it, because
     * DEMO_LACO writes RAQ1_DX, RAQ2_X and RAQ2_DX and nothing else. */
    {
        BN_GameInput in;
        unsigned i;
        bn_game_init(&g);
        bn_game_demo_begin(&g);
        for (i = 0; i < 600u; ++i) {
            bn_game_demo_control(&g, &in);
            bn_game_step(&g, &in);
            bn_game_logic_frame(&g);
            assert(in.dy == 0);           /* the controller never asks */
        }
        printf("  demo after 600 frames: y %02X (JOGO_INIT's #90)\n",
               g.paddle_y);
        assert(g.paddle_y == 0x90u);
    }

    puts("paddles: the upper one roams both axes, the lower one only sideways");
    return 0;
}
