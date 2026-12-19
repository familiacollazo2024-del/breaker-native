/* TIJOLO_EFEITO (99D0) and the effects it starts. */
#include <assert.h>
#include <stdio.h>
#include <string.h>

#include "bn_game_core.h"

static void fresh(BN_GameState *g) { bn_game_init(g); }

/* 99DE-99F5: a plain brick is worth TIJOLO_TIPO >> 5. */
static void test_points_by_type(void)
{
    BN_GameState g;
    uint8_t t;

    for (t = 0; t < 0x80u; ++t) {
        if (t & 0x08u) continue;            /* special blocks, not plain */
        fresh(&g);
        bn_game_brick_effect(&g, t);
        assert(g.score == (uint32_t)(t >> 5));
    }
    /* With the point LOGICA_QUADRO adds after the erase the board shows
     * 10, 20, 30 and 40, which is what the original's comment says. */
    fresh(&g);
    bn_game_brick_effect(&g, 0x02u);
    assert(bn_game_commit_brick_erase(&g) == 0u); /* nothing pending here */
    assert(g.score == 0u);
    fresh(&g);
    bn_game_brick_effect(&g, 0x62u);
    assert(g.score == 3u);

    /* 99D3: walls do nothing at all. */
    fresh(&g);
    bn_game_brick_effect(&g, 0x80u);
    bn_game_brick_effect(&g, 0xE2u);
    assert(g.score == 0u);
}

/* BLOCO_ACAO_A/B: the arrow's axis gets the fast value, the other the slow. */
static void test_action_blocks(void)
{
    BN_GameState g;

    fresh(&g); g.ball_vy = 0x0200; g.ball_vx = 0x0200;
    bn_game_brick_effect(&g, 0x08u);              /* up */
    assert(g.ball_vy == 0x0100 && g.ball_vx == 0x0100);
    fresh(&g); g.ball_vy = -0x0200; g.ball_vx = 0x0200;
    bn_game_brick_effect(&g, 0x08u);
    assert(g.ball_vy == -0x0300);                 /* fast, keeping up */

    fresh(&g); g.ball_vx = 0x0200;
    bn_game_brick_effect(&g, 0x68u);              /* right */
    assert(g.ball_vx == 0x0300);
    fresh(&g); g.ball_vx = 0x0200;
    bn_game_brick_effect(&g, 0x48u);              /* left */
    assert(g.ball_vx == 0x0100);

    /* Diagonal: both axes get a fast value. */
    fresh(&g); g.ball_vx = 0x0200; g.ball_vy = -0x0200;
    bn_game_brick_effect(&g, 0x0Au);              /* up-right */
    assert(g.ball_vy == -0x0300 && g.ball_vx == 0x0300);
}

/* BLOCO_ESPECIAL: points, hidden paddle, width up and down with limits. */
static void test_special_blocks(void)
{
    BN_GameState g;
    unsigned i;

    /* #00: 25 points, paid one per eight frames, through the low byte. */
    fresh(&g);
    bn_game_brick_effect(&g, 0x0Cu);
    assert(g.bonus_points == 25u);
    for (i = 0; i < 8u * 25u; ++i) bn_game_effects_tick(&g);
    assert(g.bonus_points == 0u);
    assert(g.score == 25u);

    /* #20: the paddle disappears for 1024 frames and comes back at #90. */
    fresh(&g);
    bn_game_brick_effect(&g, 0x2Cu);
    assert(g.paddle_y == 0xDCu);
    assert(g.hidden_timer == 1024u);
    for (i = 0; i < 1023u; ++i) bn_game_effects_tick(&g);
    assert(g.paddle_y == 0xDCu);
    bn_game_effects_tick(&g);
    assert(g.paddle_y == 0x90u);

    /* #40 widens to 32 and stops; #60 narrows to 16 and stops. */
    fresh(&g);
    assert(g.paddle_width == 0x18u);
    bn_game_brick_effect(&g, 0x4Cu);
    assert(g.paddle_width == 0x20u && g.width_timer == 500u);
    g.width_timer = 0u;
    bn_game_brick_effect(&g, 0x4Cu);              /* at the limit: nothing */
    assert(g.paddle_width == 0x20u && g.width_timer == 0u);

    fresh(&g);
    bn_game_brick_effect(&g, 0x6Cu);
    assert(g.paddle_width == 0x10u && g.width_timer == 500u);
    g.width_timer = 0u;
    bn_game_brick_effect(&g, 0x6Cu);
    assert(g.paddle_width == 0x10u && g.width_timer == 0u);

    /* After 500 frames the width is 24 again. */
    fresh(&g);
    bn_game_brick_effect(&g, 0x6Cu);
    for (i = 0; i < 499u; ++i) bn_game_effects_tick(&g);
    assert(g.paddle_width == 0x10u);
    bn_game_effects_tick(&g);
    assert(g.paddle_width == BN_PADDLE_W_DEF);
}

/* BLOCO_BONUS: XOR one oval; all four lit gives a life and a 100-frame blink. */
static void test_bonus_ovals(void)
{
    BN_GameState g;
    unsigned i;

    fresh(&g);
    assert(bn_game_bonus_lit(&g, 0) == 0u);

    bn_game_brick_effect(&g, 0x0Eu);              /* red on */
    assert(bn_game_bonus_lit(&g, 0) == BN_BONUS_COLOR_0);
    bn_game_brick_effect(&g, 0x0Eu);              /* and off again: XOR */
    assert(bn_game_bonus_lit(&g, 0) == 0u);

    bn_game_brick_effect(&g, 0x0Eu);
    bn_game_brick_effect(&g, 0x2Eu);
    bn_game_brick_effect(&g, 0x4Eu);
    assert(g.lives == 5u);                        /* three is not enough */
    assert(g.bonus_blink == 0u);
    bn_game_brick_effect(&g, 0x6Eu);              /* the fourth */
    assert(g.lives == 6u);                        /* extra life */
    assert(g.bonus_blink == BN_BONUS_BLINK_FRAMES);
    assert(bn_game_bonus_lit(&g, 3) == BN_BONUS_COLOR_3);

    /* Ignored while the blink runs. */
    bn_game_brick_effect(&g, 0x0Eu);
    assert(bn_game_bonus_lit(&g, 0) == BN_BONUS_COLOR_0);
    assert(g.lives == 6u);

    /* At the end of the blink all four go out. */
    for (i = 0; i < BN_BONUS_BLINK_FRAMES - 1u; ++i) {
        bn_game_effects_tick(&g);
        assert(bn_game_bonus_lit(&g, 0) != 0u);
    }
    bn_game_effects_tick(&g);
    assert(g.bonus_blink == 0u);
    for (i = 0; i < BN_BONUS_COUNT; ++i) assert(bn_game_bonus_lit(&g, (uint8_t)i) == 0u);

    /* The four colours sum to #2D, which is how the original detects them. */
    assert((uint8_t)(BN_BONUS_COLOR_0 + BN_BONUS_COLOR_1 +
                     BN_BONUS_COLOR_2 + BN_BONUS_COLOR_3) == BN_BONUS_ALL);
    assert(bn_game_bonus_lit(&g, BN_BONUS_COUNT) == 0u);
}

/* bn_game_init must leave none of the new state behind. */
static void test_init_clears(void)
{
    BN_GameState a, b;
    unsigned i;

    memset(&a, 0xAA, sizeof(a)); bn_game_init(&a);
    memset(&b, 0xAA, sizeof(b)); bn_game_init(&b);
    bn_game_brick_effect(&b, 0x0Eu);
    bn_game_brick_effect(&b, 0x2Cu);
    bn_game_brick_effect(&b, 0x0Cu);
    for (i = 0; i < 50u; ++i) bn_game_effects_tick(&b);
    bn_game_init(&b);
    assert(memcmp(&a, &b, sizeof(a)) == 0);
}

int main(void)
{
    test_points_by_type();
    test_action_blocks();
    test_special_blocks();
    test_bonus_ovals();
    test_init_clears();
    puts("BONUS: PASS");
    return 0;
}
