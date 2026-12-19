/* DEMO_FASES (B9B2) and DEMO_INDICE (B9BA): the four starting points of
 * the demonstration, the order they come round in, and the collision grid
 * that has to be read off the page for each of them. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

#include "bn_game_core.h"
#include "bn_game_progression_bn48.h"
#include "bn_line_renderer_bn39.h"
#include "bn_hud.h"
#include "bn_map_data.h"

static uint8_t *page;

int main(void)
{
    BN_GameState g;
    uint8_t index, i;
    int ty, tx;

    page = malloc(BN39_PAGE_BYTES);
    assert(page);
    assert(bn39_reconstruct_page(bn_map_vd1, bn_map_vd2, page,
                                 BN39_PAGE_BYTES));

    /* The four words of B9B2, and the levels the scoreboard shows for
     * them: the comment in the disassembly says 12, 19, 23 and 9. */
    assert(bn_demo_stages[0] == 0x1C38u);
    assert(bn_demo_stages[1] == 0x1A70u);
    assert(bn_demo_stages[2] == 0x1980u);
    assert(bn_demo_stages[3] == 0x1CF0u);
    assert(bn_hud_level_for_map_line(bn_demo_stages[0]) == 12u);
    assert(bn_hud_level_for_map_line(bn_demo_stages[1]) == 19u);
    assert(bn_hud_level_for_map_line(bn_demo_stages[2]) == 23u);
    assert(bn_hud_level_for_map_line(bn_demo_stages[3]) == 9u);
    /* A real game is level 1, and its viewport starts eight lines above. */
    assert(bn_hud_level_for_map_line(BN_GAME_START_LINE) == 1u);

    /* B9DC-B9E8: a byte offset stepping by two, masked with 6. It walks
     * every entry once and comes back, so the four stages take turns. */
    index = 0u;
    for (i = 0u; i < BN_DEMO_STAGES; ++i) {
        assert(index == (uint8_t)(2u * i));
        assert((index >> 1) < BN_DEMO_STAGES);
        index = bn_demo_next_index(index);
    }
    assert(index == 0u);

    /* bn48_load_map at the first stage's own line has to land on exactly
     * the grid that is compiled in: the two ways of getting the collision
     * map must not be able to disagree. */
    bn_game_init(&g);
    {
        BN_GameState from_page;
        bn_game_init(&from_page);
        /* Scribble over it first, so a loader that does nothing fails. */
        for (ty = 0; ty < 32; ++ty)
            for (tx = 0; tx < 32; ++tx) from_page.map[ty * 32 + tx] = 0x5Au;
        bn48_load_map(&from_page, page, BN_GAME_START_LINE - 8u);
        for (ty = 0; ty < 32; ++ty)
            for (tx = 0; tx < 32; ++tx)
                assert(from_page.map[ty * 32 + tx] == g.map[ty * 32 + tx]);
    }

    /* And at each demonstration stage every cell has to be the tile the
     * renderer will draw there - the same lock test_map_matches_screen
     * puts on the first stage. */
    for (i = 0u; i < BN_DEMO_STAGES; ++i) {
        uint16_t top = (uint16_t)((bn_demo_stages[i] - 8u) &
                                  BN39_MAP_LINE_MASK);
        int bricks = 0;
        bn_game_init(&g);
        bn48_load_map(&g, page, top);
        for (ty = 0; ty < 32; ++ty)
            for (tx = 0; tx < 32; ++tx) {
                uint8_t want = bn39_tile_at(page, (uint16_t)(top + ty),
                                            (uint8_t)tx);
                assert(g.map[ty * 32 + tx] == want);
                /* #E0..#FF is empty or scenery; anything below is a brick
                 * the ball can hit. A stage with none would be a dead
                 * demonstration. */
                if (want < 0xE0u) ++bricks;
            }
        assert(bricks > 40);
        printf("  stage %u: NIVEL_VRAM #%04X, level %2u, %4d bricks\n",
               (unsigned)i, (unsigned)bn_demo_stages[i],
               (unsigned)bn_hud_level_for_map_line(bn_demo_stages[i]),
               bricks);
    }

    free(page);
    puts("demo stages: four starting points, in turn, each with its grid");
    return 0;
}
