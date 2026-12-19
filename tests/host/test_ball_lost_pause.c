/* A bola perdida não espera saque: é uma pausa de 100 quadros.
 *
 * BOLA_PERDIDA (9BCB) toca o som #3C com duração #64 e decrementa VIDAS.
 * FISICA_BOLA (9C4E-9C53) então retorna enquanto SOM_PRIORIDADE valer #3C,
 * ou seja pelos 100 ticks que SOM_TOCA deu ao som. Passados eles, a bola
 * volta a andar de onde parou, já invertida nos dois eixos por 9BEC/9BEF.
 *
 * Não existe "aperte fire para sacar" no original: esse estado era uma
 * invenção deste port, e deixava a partida parada à espera de um controle
 * que o jogo nunca pediu. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "bn_game_core.h"

static void neutral(BN_GameInput *in) { memset(in, 0, sizeof(*in)); }
static void clear_map(BN_GameState *g) { memset(g->map, 0xFF, sizeof(g->map)); }

int main(void)
{
    BN_GameState g;
    BN_GameInput in;
    uint16_t x_at_loss, y_at_loss;
    uint8_t frame_at_loss;
    unsigned frame, resumed;

    bn_game_init(&g);
    neutral(&in);
    clear_map(&g);

    /* Drop the ball past #C4 while descending: 9D66-9D73. */
    g.ball_x = 0x8000; g.ball_y = 0xC400;
    g.ball_vx = 0x0100; g.ball_vy = 0x0100;
    g.lives = 3;
    bn_game_step(&g, &in);

    /* One life gone, both axes inverted to the fixed +-2, and the pause
     * armed through the sound's priority. */
    assert(g.lives == 2u);
    assert(g.lost_ball == 1u);
    assert(g.ball_vx == -0x0200 && g.ball_vy == -0x0200);
    assert(g.sound.priority == 0x3Cu);

    /* lost_ball is only a marker for that one frame. */
    x_at_loss = g.ball_x; y_at_loss = g.ball_y;
    frame_at_loss = g.ball_frame;
    resumed = 0u;
    for (frame = 1u; frame < 200u; ++frame) {
        uint8_t expected_frame;
        bn_game_step(&g, &in);
        expected_frame = (uint8_t)((frame_at_loss + frame) % 6u);
        assert(g.ball_frame == expected_frame);
        assert(g.lost_ball == 0u);
        if (g.ball_x != x_at_loss || g.ball_y != y_at_loss) { resumed = frame; break; }
        /* While paused the life is not taken again, however long it lasts. */
        assert(g.lives == 2u);
    }

    /* SOM_TOCA gave the sound #64 = 100 ticks, and SOM_TICK spends one a
     * frame, so the ball is still by the time the hundredth is spent. */
    printf("    a bola voltou a andar no quadro %u (pausa de %u); animacao continuou\n",
           resumed, resumed - 1u);
    assert(resumed == 100u);
    assert(g.sound.priority != 0x3Cu);

    /* And it resumed upward and leftward, not from a serve position. */
    assert(g.ball_vy < 0 && g.ball_vx < 0);
    assert(g.ball_y == (uint16_t)(y_at_loss + (uint16_t)g.ball_vy));

    /* A second loss during the same pause must not take another life:
     * that is the entry test at 9BCB-9BD0. */
    bn_game_init(&g); clear_map(&g);
    g.ball_x = 0x8000; g.ball_y = 0xC400;
    g.ball_vx = 0x0100; g.ball_vy = 0x0100;
    g.lives = 3;
    bn_game_step(&g, &in);
    assert(g.lives == 2u);
    g.ball_y = 0xC400; g.ball_vy = 0x0100;   /* force the condition again */
    bn_game_step(&g, &in);
    assert(g.lives == 2u);                   /* still two */

    /* The game ends through JOGO_LACO (B98D), after LOGICA_QUADRO, not
     * inside BOLA_PERDIDA. */
    bn_game_init(&g); clear_map(&g);
    g.lives = 1;
    g.ball_x = 0x8000; g.ball_y = 0xC400;
    g.ball_vx = 0x0100; g.ball_vy = 0x0100;
    bn_game_step(&g, &in);
    assert(g.lives == 0u);
    assert(g.game_over == 0u);               /* the frame still finishes */
    assert(bn_game_logic_frame(&g) == 0u);
    assert(g.game_over == 1u);

    puts("BALL_LOST_PAUSE: PASS");
    return 0;
}
