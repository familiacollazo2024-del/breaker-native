/* RASTRO_BOLA (9DDB): o rastro de quatro círculos atrás da bola.
 *
 * A cada quatro quadros um dos quatro slots recebe a posição da bola e o
 * padrão #48, e então TODOS os quatro padrões avançam de quatro — inclusive
 * o que acabou de ser posto. É por isso que o círculo mais novo na tela é
 * #4C e não #48, e o mais velho é #58 justo antes de o slot voltar a ser
 * usado: os visíveis são sempre #4C, #50, #54 e #58, cada vez menores.
 *
 * E no modo elevador não há rastro (9DDB-9DDF), que é também quando a bola
 * em si fica escondida. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "bn_game_core.h"

static void neutral(BN_GameInput *in) { memset(in, 0, sizeof(*in)); }

/* Quantos slots estão visíveis, e com que padrões. */
static unsigned live(const BN_GameState *g, unsigned char *pats)
{
    unsigned n = 0u, i;
    for (i = 0u; i < BN_TRAIL_COUNT; ++i)
        if (g->trail_pattern[i] != 0u) pats[n++] = g->trail_pattern[i];
    return n;
}

int main(void)
{
    BN_GameState g;
    BN_GameInput in;
    unsigned char pats[BN_TRAIL_COUNT];
    unsigned i, f, n;

    bn_game_init(&g);
    neutral(&in);
    /* Nada colocado ainda. */
    assert(live(&g, pats) == 0u);

    /* O primeiro círculo sai no quarto tique: DIV_RASTRO conta 3, 2, 1, 0. */
    bn_game_trail_tick(&g);  assert(live(&g, pats) == 0u);
    bn_game_trail_tick(&g);  assert(live(&g, pats) == 0u);
    bn_game_trail_tick(&g);  assert(live(&g, pats) == 0u);
    bn_game_trail_tick(&g);  assert(live(&g, pats) == 1u);
    /* E já nasce em #4C, porque o avanço inclui o recém-posto. */
    assert(pats[0] == 0x4Cu);

    /* Depois de dezesseis tiques os quatro estão na tela, e são exatamente
     * #4C, #50, #54 e #58. */
    bn_game_init(&g);
    for (f = 0u; f < 16u; ++f) bn_game_trail_tick(&g);
    n = live(&g, pats);
    assert(n == BN_TRAIL_COUNT);
    {
        unsigned char seen[0x100];
        memset(seen, 0, sizeof(seen));
        for (i = 0u; i < n; ++i) {
            assert(pats[i] >= BN_TRAIL_FIRST && pats[i] <= BN_TRAIL_LAST);
            assert(((pats[i] - BN_TRAIL_FIRST) & 3u) == 0u);
            assert(!seen[pats[i]]);        /* todos diferentes */
            seen[pats[i]] = 1u;
        }
        assert(seen[0x4Cu] && seen[0x50u] && seen[0x54u] && seen[0x58u]);
    }

    /* E continua assim para sempre: nenhum padrão escapa da faixa. */
    for (f = 0u; f < 4000u; ++f) {
        bn_game_trail_tick(&g);
        for (i = 0u; i < BN_TRAIL_COUNT; ++i) {
            uint8_t p = g.trail_pattern[i];
            assert(p >= BN_TRAIL_FIRST && p <= BN_TRAIL_LAST);
        }
    }

    /* Os slots são usados em ordem circular: 1, 2, 3, 0, 1, ... */
    bn_game_init(&g);
    for (f = 0u; f < 4u; ++f) bn_game_trail_tick(&g);
    assert(g.trail_index == 4u);           /* slot 1 */
    for (f = 0u; f < 4u; ++f) bn_game_trail_tick(&g);
    assert(g.trail_index == 8u);
    for (f = 0u; f < 4u; ++f) bn_game_trail_tick(&g);
    assert(g.trail_index == 12u);
    for (f = 0u; f < 4u; ++f) bn_game_trail_tick(&g);
    assert(g.trail_index == 0u);           /* deu a volta */

    /* O círculo fica onde a bola estava, não onde ela está agora. */
    bn_game_init(&g);
    g.ball_x = 0x5000; g.ball_y = 0x3000;
    for (f = 0u; f < 4u; ++f) bn_game_trail_tick(&g);
    assert(g.trail_x[1] == 0x50u && g.trail_y[1] == 0x30u);
    g.ball_x = 0x9000; g.ball_y = 0x7000;
    bn_game_trail_tick(&g);                 /* não é quadro de colocação */
    assert(g.trail_x[1] == 0x50u && g.trail_y[1] == 0x30u);

    /* No elevador o rastro para por completo: nem conta os quadros. */
    bn_game_init(&g);
    g.mode_elevator = 1u;
    for (f = 0u; f < 64u; ++f) bn_game_trail_tick(&g);
    assert(live(&g, pats) == 0u);
    assert(g.trail_div == 0u);

    /* E bn_game_step o chama: um passo de jogo deixa rastro sozinho. */
    bn_game_init(&g);
    for (f = 0u; f < 40u; ++f) bn_game_step(&g, &in);
    assert(live(&g, pats) == BN_TRAIL_COUNT);

    puts("BALL_TRAIL: PASS");
    return 0;
}
