/* Which way the stage scrolls, and where the new row arrives.
 *
 * The level is one vertical strip of about 7960 tile lines, from #1F18 down
 * to 0, and progress climbs it: the comment on NIVEL_VRAM says the top line
 * of the screen is NIVEL_VRAM - 8 and that it "diminui quando a tela sobe".
 * LOGICA_QUADRO B737-B790 draws the two newly needed tile lines ABOVE the old
 * top, at MAPA_DESLOC_Y - 8 and - 16, decrementing NIVEL_VRAM for each, and
 * SCROLL_PASSO decrements VDP R#23 so the picture slides down. The core
 * already agreed: bn_game_scroll_step() increments BOLA_Y, so the ball runs
 * down the screen as the stage comes down past it.
 *
 * This port had all three backwards until 2026-12-09: the map line advanced,
 * the origin advanced, and the new row was drawn at screen row 255. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bn_game_core.h"
#include "bn_scroll_pipeline_bn40.h"
#include "bn_game_progression_bn48.h"
#include "bn_hud.h"
#include "bn_map_data.h"

#define BASE 0x1F10u
#define BPR  40u
#define ROWS 272u

static uint8_t *plane[BN38_PLANES];
static uint8_t *page;
static BN38_PlanarRing ring;
static BN39_Renderer renderer;
static BN40_ScrollPipeline pipe;

static void scene(void)
{
    uint8_t i;
    page = malloc(BN39_PAGE_BYTES);
    assert(page);
    assert(bn39_reconstruct_page(bn_map_vd1, bn_map_vd2, page, BN39_PAGE_BYTES));
    assert(bn39_palette_init(&renderer, page));
    for (i = 0; i < BN38_PLANES; ++i) {
        plane[i] = calloc(1, BPR * ROWS);
        assert(plane[i]);
    }
    assert(bn38_ring_init(&ring, plane, BPR, ROWS));
    ring.last_scroll_y = 0xFFu; /* BN_GameState starts SCROLL_Y at #FF */
    assert(bn40_pipeline_init(&pipe, &renderer, page, &ring, BASE));
}
static void scene_free(void)
{
    uint8_t i;
    for (i = 0; i < BN38_PLANES; ++i) free(plane[i]);
    free(page);
}

/* Copy the visible rows of one plane out of the ring. */
static void snapshot(uint8_t bit, uint8_t out[BN39_FIELD_LINES][BPR])
{
    uint16_t y;
    for (y = 0; y < BN39_FIELD_LINES; ++y)
        memcpy(out[y], bn38_ring_row(&ring, bit, y), BPR);
}

/* After one step every old row must appear exactly one row further down. */
static void test_picture_moves_down(void)
{
    static uint8_t before[BN39_FIELD_LINES][BPR];
    static uint8_t after[BN39_FIELD_LINES][BPR];
    uint16_t y;

    snapshot(3u, before);
    assert(bn40_pipeline_step(&pipe, 0xFEu));
    snapshot(3u, after);

    for (y = 0; y + 1u < BN39_FIELD_LINES; ++y) {
        if (memcmp(before[y], after[y + 1u], BPR) != 0) {
            printf("    row %u did not move down\n", (unsigned)y);
            assert(0 && "the picture must slide down, not up");
        }
    }
}

/* And row 0 must hold the line one pixel row further up the stage. */
static void test_new_row_arrives_at_top(void)
{
    static uint8_t top[BPR];
    uint8_t bit;

    /* The pipeline is now one pixel row up from the start. */
    assert(pipe.source_map_line == (uint16_t)(BASE - 1u));
    assert(pipe.source_pixel_row == 7u);

    /* Render that same source line into a scratch row and compare. */
    for (bit = 0; bit < BN38_PLANES; ++bit) {
        memcpy(top, bn38_ring_row(&ring, bit, 0u), BPR);
        assert(bn39_render_map_scanline(&renderer, page, pipe.source_map_line,
                                        pipe.source_pixel_row, &ring, 200u));
        assert(memcmp(top, bn38_ring_row(&ring, bit, 200u), BPR) == 0);
    }
    /* Put row 200 back so later checks see a clean viewport. */
    assert(bn40_pipeline_init(&pipe, &renderer, page, &ring, BASE));
}

/* A full 16-pixel window climbs exactly two tile lines, as LOGICA_QUADRO
 * prepares exactly two lines per window. */
static void test_window_is_two_tile_lines(void)
{
    BN_GameState g;
    BN48_Progression prog;
    uint8_t i;

    assert(bn38_ring_init(&ring, plane, BPR, ROWS));
    assert(bn40_pipeline_init(&pipe, &renderer, page, &ring, BASE));
    bn_game_init(&g);
    assert(bn48_progression_init(&prog, &g));

    g.scroll_requested = 1u;
    for (i = 0; i < 16u; ++i) assert(bn48_progression_frame(&prog, &g, &pipe) == 1);

    assert(pipe.source_map_line == (uint16_t)(BASE - 2u));
    assert(pipe.source_pixel_row == 0u);
    assert(prog.completed_scrolls == 1u);
    /* The ball travelled down the screen while the stage came down. */
    assert(g.scroll_steps_done == 16u);
}

/* The level the scoreboard shows must rise as the stage is climbed. */
static void test_level_rises(void)
{
    /* NIVEL_VRAM is the viewport top plus eight. */
    assert(bn_hud_level_for_map_line((uint16_t)(BASE + 8u)) == 1u);
    /* 64 map lines up the strip is the next level. */
    assert(bn_hud_level_for_map_line((uint16_t)(BASE + 8u - 64u)) == 2u);
    assert(bn_hud_level_for_map_line((uint16_t)(BASE + 8u - 128u)) == 3u);
}

int main(void)
{
    scene();
    test_picture_moves_down();
    test_new_row_arrives_at_top();
    test_window_is_two_tile_lines();
    test_level_rises();
    scene_free();
    puts("SCROLL_DIRECTION: PASS");
    return 0;
}
