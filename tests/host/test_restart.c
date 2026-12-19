/* Restarting after game over must leave no trace of the finished game.
 *
 * The Amiga loop restarts by calling bn_frontend_reset_scene() (ring and
 * viewport), bn_game_init() and bn48_progression_init(). The frontend half
 * needs the Amiga libraries, so what is checkable here is the state half -
 * which is where a leftover value would quietly ruin the next game. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bn_game_core.h"
#include "bn_game_progression_bn48.h"
#include "bn_line_renderer_bn39.h"
#include "bn_map_data.h"

#define BPR  40u
#define ROWS 272u

int main(void)
{
    uint8_t *plane[BN38_PLANES];
    uint8_t *page;
    BN38_PlanarRing ring;
    BN39_Renderer renderer;
    BN40_ScrollPipeline pipe;
    BN48_Progression prog;
    BN_GameState g, fresh;
    BN_GameInput in;
    unsigned long frame;
    uint8_t i;

    page = malloc(BN39_PAGE_BYTES);
    assert(page);
    assert(bn39_reconstruct_page(bn_map_vd1, bn_map_vd2, page, BN39_PAGE_BYTES));
    assert(bn39_palette_init(&renderer, page));
    for (i = 0; i < BN38_PLANES; ++i) {
        plane[i] = calloc(1, BPR * ROWS);
        assert(plane[i]);
    }

    /* The reference state is built exactly the way a restart builds one:
     * bn_game_init() then bn48_progression_init(), which arms PODE_ROLAR.
     *
     * Both structs get the same filler first, so the padding bytes around
     * `lives` and `score` compare equal and the comparison below is about the
     * fields only. Any field bn_game_init() forgets keeps the played value in
     * one struct and the filler in the other, so it still shows. */
    {
        BN48_Progression ref;
        memset(&fresh, 0xAA, sizeof(fresh));
        bn_game_init(&fresh);
        assert(bn48_progression_init(&ref, &fresh));
    }

    assert(bn38_ring_init(&ring, plane, BPR, ROWS));
    assert(bn40_pipeline_init(&pipe, &renderer, page, &ring, 0x1F10u));
    memset(&g, 0xAA, sizeof(g));
    bn_game_init(&g);
    assert(bn48_progression_init(&prog, &g));

    /* Play until game over, serving whenever the ball is lost. */
    in.dx = 0; in.dy = 0; in.dx2 = 0; in.launch = 0; in.pause = 0;
    for (frame = 0; frame < 2000000ul && !g.game_over; ++frame) {
        bn_game_step(&g, &in);
        bn_game_logic_frame(&g);
        if (g.brick_erase_pending) (void)bn_game_commit_brick_erase(&g);
        assert(bn48_progression_frame(&prog, &g, &pipe) >= 0);
    }
    assert(g.game_over);
    assert(g.lives == 0u);
    printf("    game over em %lu quadros, %u tijolos, %u scrolls\n",
           frame, (unsigned int)g.destroyed_bricks,
           (unsigned int)prog.completed_scrolls);

    /* Restart, exactly as the loop does. */
    assert(bn38_ring_init(&ring, plane, BPR, ROWS));
    assert(bn40_pipeline_init(&pipe, &renderer, page, &ring, 0x1F10u));
    bn_game_init(&g);
    assert(bn48_progression_init(&prog, &g));

    /* The map, the lives, the score and every flag are back to a new game.
     * bn_game_init() must leave no field of the finished game behind. */
    assert(memcmp(&g, &fresh, sizeof(g)) == 0);

    /* The progression is re-armed and the viewport is back at the stage start. */
    assert(prog.completed_scrolls == 0u);
    assert(prog.rendered_lines == 0u);
    assert(prog.phase_synced == 0u);
    assert(g.scroll_allowed == 1u);
    assert(pipe.source_map_line == 0x1F10u);
    assert(pipe.source_pixel_row == 0u);
    assert(ring.origin_row == 0u);

    /* And the new game actually runs: the ball is in play and the pipeline
     * never loses sync. Reaching game over inside these frames is not a
     * failure - since TIJOLO_EFEITO landed, a #2C block can hide the paddle
     * and a run can end quickly. */
    for (frame = 0; frame < 600ul; ++frame) {
        bn_game_step(&g, &in);
        assert(bn48_progression_frame(&prog, &g, &pipe) >= 0);
    }
    assert(g.bounce_count > 0u);

    for (i = 0; i < BN38_PLANES; ++i) free(plane[i]);
    free(page);
    puts("RESTART: PASS");
    return 0;
}
