/* The scoreboard drawn into its own 16-row strip is the same picture as
 * the scoreboard drawn in place.
 *
 * The frontend stopped redrawing MOSTRA_PLACAR's two rows every frame: on a
 * 14 MHz 020 that cost 284 of the 313 lines of a PAL field, half the frame,
 * and almost every frame drew the same thing twice. It now draws the band
 * once into a strip of its own - the border fill the ring copy puts under
 * the scoreboard, and the scoreboard over it - and copies that strip into
 * the screen. This test is what says the two are the same picture, because
 * the frontend itself is not host testable.
 *
 * The glyphs mask themselves (put_block masks by the pattern, not by the
 * cell), so the fill underneath has to be part of the comparison: a strip
 * built over the wrong background would differ only between the letters. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bn_game_core.h"
#include "bn_hud.h"
#include "bn_map_data.h"
#include "bn_sprites.h"

#define BPR    40u
#define ROWS   BN39_VISIBLE_LINES
#define STRIP  BN_HUD_HEIGHT

/* The border colour TELA_INIT sets, as the frontend derives the per plane
 * fill from it: plane bit set means 0xFF along the row. */
#define BORDER 0x49u

static uint8_t *screen_plane[BN38_PLANES];
static uint8_t *strip_plane[BN38_PLANES];
static BN_PlanarTarget screen_target, strip_target;
static uint8_t *page;

static void fill_band(uint8_t **planes, uint16_t rows)
{
    uint8_t i;
    for (i = 0; i < BN38_PLANES; ++i) {
        uint8_t fill = ((BORDER & (uint8_t)(1u << i)) != 0u) ? 0xFFu : 0x00u;
        memset(planes[i], fill, (size_t)BPR * rows);
    }
}

static void setup(void)
{
    uint8_t i;
    page = malloc(BN39_PAGE_BYTES);
    assert(page);
    assert(bn39_reconstruct_page(bn_map_vd1, bn_map_vd2, page, BN39_PAGE_BYTES));
    for (i = 0; i < BN38_PLANES; ++i) {
        screen_plane[i] = malloc((size_t)BPR * ROWS);
        strip_plane[i] = malloc((size_t)BPR * STRIP);
        assert(screen_plane[i] && strip_plane[i]);
        screen_target.plane[i] = screen_plane[i];
        strip_target.plane[i] = strip_plane[i];
    }
    screen_target.row_bytes = BPR;
    screen_target.rows = ROWS;
    strip_target.row_bytes = BPR;
    strip_target.rows = STRIP;
}

static void teardown(void)
{
    uint8_t i;
    for (i = 0; i < BN38_PLANES; ++i) { free(screen_plane[i]); free(strip_plane[i]); }
    free(page);
}

static void pens_of(BN_HudPens *pens)
{
    uint8_t i;
    pens->top_upper = 62u;
    pens->top_lower = 63u;
    pens->bottom = 59u;
    for (i = 0; i < BN_BONUS_COUNT; ++i) pens->bonus[i] = (uint8_t)(56u + i);
}

/* Draw the same state both ways and compare the sixteen rows byte for byte. */
static int same_picture(const BN_GameState *game, uint8_t level, int show_score)
{
    BN_HudPens pens;
    uint8_t i;
    uint16_t row;

    pens_of(&pens);

    fill_band(screen_plane, ROWS);
    assert(bn_hud_draw(&screen_target, page, game, level, &pens));
    if (!show_score) assert(bn_hud_blank_score(&screen_target));

    fill_band(strip_plane, STRIP);
    assert(bn_hud_draw_at(&strip_target, page, game, level, &pens, 0));
    if (!show_score) assert(bn_hud_blank_score_at(&strip_target, 0));

    for (i = 0; i < BN38_PLANES; ++i)
        for (row = 0; row < STRIP; ++row)
            if (memcmp(screen_plane[i] + (size_t)(BN_HUD_Y + row) * BPR,
                       strip_plane[i] + (size_t)row * BPR, BPR) != 0)
                return 0;
    return 1;
}

int main(void)
{
    BN_GameState game;
    uint8_t i;

    setup();

    /* A fresh game: level 1, five balls, no score, no bonus lit. */
    bn_game_init(&game);
    assert(same_picture(&game, 1u, 1));

    /* The four values the strip is cached on, one at a time. */
    game.score = 12345ul;
    assert(same_picture(&game, 1u, 1));
    game.lives = 0u;
    assert(same_picture(&game, 1u, 1));
    assert(same_picture(&game, 12u, 1));
    for (i = 0; i < BN_BONUS_COUNT; ++i) game.bonus_state[i] = (uint8_t)(i + 1u);
    assert(same_picture(&game, 12u, 1));

    /* And the game-over blink, which blanks the score field. */
    assert(same_picture(&game, 12u, 0));

    /* A score wider than the field shows all nines in both. */
    game.score = 999999999ul;
    assert(same_picture(&game, 99u, 1));

    /* The strip is exactly the band: drawing at 0 must not reach past its
     * sixteen rows, which a target of sixteen rows is what proves - fits()
     * refuses anything that would. */
    {
        BN_HudPens pens;
        pens_of(&pens);
        fill_band(strip_plane, STRIP);
        assert(bn_hud_draw_at(&strip_target, page, &game, 1u, &pens, 0));
        /* One row lower there is no room for the bottom line any more. */
        assert(!bn_hud_draw_at(&strip_target, page, &game, 1u, &pens, 1));
    }

    teardown();
    puts("hud strip: the strip is the same picture as the band");
    return 0;
}
