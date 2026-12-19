/* JOGO_INIT (AA72) value by value.
 *
 * This test exists because the ball's starting Y looks like a bug and is not.
 * bn_game_init() sets ball_y = 0x0090, whose integer part is 0, so the ball
 * starts at the very top of the screen while the paddles sit at 0x90 and
 * 0xB6 below it. That is exactly what the original does:
 *
 *   AAA6  ld hl,08000h    AAA9  ld (BOLA_X),hl    -> X = #80.00
 *   AAAC  ld hl,00090h    AAAF  ld (BOLA_Y),hl    -> Y = #00.90
 *
 * and the comment above JOGO_INIT says so in words: "bola em (#80,#00) com
 * velocidade (+2,+2)". BOLA_X/BOLA_Y are 8.8 pairs with the fraction in the
 * low byte (BOLA_X #9229, BOLA_X_INT #922A), so #0090 is y = 0 plus 144/256
 * of a pixel. The ball falls from the top onto the paddles, which is what the
 * corrected scroll direction expects: the stage comes down, the ball is
 * pushed down a pixel per scroll step (BOLA_Y++ in SCROLL_PASSO) and has to
 * climb back up.
 *
 * Do not "fix" ball_y to 0x9000. */
#include <assert.h>
#include <stdio.h>

#include "bn_game_core.h"

int main(void)
{
    BN_GameState g;

    bn_game_init(&g);

    /* AAA6/AAA9 and AAAC/AAAF: the ball, in 8.8. */
    assert(g.ball_x == 0x8000u);
    assert(g.ball_y == 0x0090u);
    assert((g.ball_x >> 8) == 0x80u); /* pixel 128, centred */
    assert((g.ball_y >> 8) == 0x00u); /* pixel 0, the top of the screen */

    /* AAB2/AAB5 and AAB8/AABB: velocity (+2, +2), one unit = #0100. */
    assert(g.ball_vx == 0x0200);
    assert(g.ball_vy == 0x0200);
    assert(g.ball_vy > 0); /* downward: the ball starts falling */

    /* AABE/AAC0 and AAC3/AAC5: the upper paddle. */
    assert(g.paddle_x == 0x80u);
    assert(g.paddle_y == 0x90u);
    /* The ball starts above the paddle it will fall onto. */
    assert((g.ball_y >> 8) < g.paddle_y);

    /* AAC8-AACF: no paddle movement pending. */
    assert(g.paddle_dx == 0);
    assert(g.paddle_dy == 0);
    assert(g.paddle2_dx == 0);

    /* AA9C/AA9E: five lives. AAA1/AAA3: RAQ_LARGURA #18. */
    assert(g.lives == 5u);
    assert(g.paddle_width == 0x18u);

    /* AADC/AADF: PONTOS zero. AAD7/AAD9: APAGAR_TIJOLO clear.
     * AAD2/AAD4: PODE_ROLAR clear - DESENHA_FASE has not armed the scroll. */
    assert(g.score == 0u);
    assert(g.destroyed_bricks == 0u);
    assert(g.brick_erase_pending == 0u);
    assert(g.scroll_allowed == 0u);

    /* SCROLL_Y starts at #FF, before the first decrement. */
    assert(g.scroll_y == 0xFFu);
    assert(g.scroll_count == 0u);
    assert(g.map_offset_y == 0u);

    /* The game is live and the ball is in play. */
    assert(g.launched == 1u);
    assert(g.lost_ball == 0u);
    assert(g.game_over == 0u);

    /* One-player by default, so the lower paddle follows the upper one. */
    assert(g.two_players == 0u);
    assert(g.paddle2_x == g.paddle_x);

    /* The paddle clamps MOVE_RAQUETES (9AA7) uses: X #16..#E6 for both
     * paddles, Y #28..#A0 for the upper one. Both start inside them. */
    assert(g.paddle_x >= 0x16u && g.paddle_x <= 0xE6u);
    assert(g.paddle2_x >= 0x16u && g.paddle2_x <= 0xE6u);
    assert(g.paddle_y >= 0x28u && g.paddle_y <= 0xA0u);

    /* JOGO_LACO B984-B987: with one player the two paddles never part, even
     * when the upper one is driven into a wall and the lower one would clamp
     * on its own. */
    {
        BN_GameInput in;
        unsigned i;
        in.dy = 0; in.launch = 0; in.pause = 0;

        /* Drive hard left well past the clamp, then hard right. */
        for (i = 0; i < 400u; ++i) {
            in.dx = (int8_t)(i < 200u ? -2 : 2);
            in.dx2 = in.dx;
            bn_game_step(&g, &in);
            assert(g.paddle2_x == g.paddle_x);
        }
        assert(g.paddle_x == 0xE6u); /* parked on the right clamp */

        /* Pull them apart by hand; one frame of one-player play resyncs. */
        g.paddle2_x = 0x30u;
        in.dx = 0; in.dx2 = 0;
        bn_game_step(&g, &in);
        assert(g.paddle2_x == g.paddle_x);

        /* With two players the lower paddle is independent again. */
        bn_game_set_two_players(&g, 1u);
        g.paddle2_x = 0x30u;
        bn_game_step(&g, &in);
        assert(g.paddle2_x == 0x30u);
        assert(g.paddle_x == 0xE6u);
    }

    puts("GAME_INIT: PASS");
    return 0;
}
