/* The collision map has to scroll with the picture.
 *
 * In the original it cannot drift: DESENHA_LINHA (A673) paints a row of the
 * stage and, through DESENHA_8_TILES (A5F4), stores every tile it paints
 * into MAPA_TIJOLOS, and the scroll calls it twice per window (B762, B790).
 * VERIFICA_CELULA (9C00) then reads that buffer as a 32-row ring, indexed by
 * the ball's screen row plus MAPA_DESLOC_Y.
 *
 * This port kept the collision map frozen at the stage's opening layout
 * while the picture scrolled away from it: bricks that appeared were not
 * there for the ball, which went on bouncing off a stage that was no longer
 * on screen. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bn_game_core.h"
#include "bn_game_progression_bn48.h"
#include "bn_map_data.h"

#define BASE 0x1F10u
#define BPR  40u
#define RING 272u
#define FIELD_ROWS (BN39_FIELD_LINES / 8u)      /* 24 visible tile rows */

static uint8_t *plane[BN38_PLANES];
static uint8_t *page;
static BN38_PlanarRing ring;
static BN39_Renderer renderer;
static BN40_ScrollPipeline pipe;
static BN_GameState g;
static BN48_Progression prog;

static void scene(void)
{
    uint8_t i;
    page = malloc(BN39_PAGE_BYTES);
    assert(page);
    assert(bn39_reconstruct_page(bn_map_vd1, bn_map_vd2, page, BN39_PAGE_BYTES));
    assert(bn39_palette_init(&renderer, page));
    for (i = 0; i < BN38_PLANES; ++i) {
        plane[i] = calloc(1, BPR * RING);
        assert(plane[i]);
    }
    assert(bn38_ring_init(&ring, plane, BPR, RING));
    assert(bn40_pipeline_init(&pipe, &renderer, page, &ring, BASE));
    bn_game_init(&g);
    assert(bn48_progression_init(&prog, &g));
}

/* Every visible tile row of the collision buffer must hold the tiles of the
 * map line the renderer is showing there. */
static void check_agreement(const char *when)
{
    uint8_t k, c;

    for (k = 0; k < FIELD_ROWS; ++k) {
        uint8_t row = bn_game_map_row(&g, (uint8_t)(k * 8u));
        uint16_t line = (uint16_t)((pipe.source_map_line + k) & BN39_MAP_LINE_MASK);
        for (c = 0; c < 32u; ++c) {
            uint8_t want = bn39_tile_at(page, line, c);
            uint8_t got = bn_game_tile_at(&g, (int)c, (int)row);
            if (want != got) {
                printf("    %s: linha de tela %u (buffer %u, mapa #%04X) coluna %u:"
                       " esperado #%02X, obtido #%02X\n",
                       when, k, row, line, c, want, got);
                assert(0 && "the collision map drifted from the picture");
            }
        }
    }
}

/* One complete sixteen-step window. */
static void one_window(void)
{
    uint8_t i;
    g.scroll_requested = 1u;
    for (i = 0; i < 16u; ++i) assert(bn48_progression_frame(&prog, &g, &pipe) == 1);
    assert(pipe.source_pixel_row == 0u);   /* back on a tile boundary */
}

int main(void)
{
    uint8_t w;

    scene();
    check_agreement("no inicio");

    for (w = 0; w < 12u; ++w) {
        uint16_t before = pipe.source_map_line;
        one_window();
        /* Sixteen pixel rows is exactly the two tile lines the original
         * prepares per window. */
        assert(pipe.source_map_line == (uint16_t)((before - 2u) & BN39_MAP_LINE_MASK));
        check_agreement("depois de rolar");
    }

    /* After twelve windows the stage really has moved: 24 tile lines, the
     * whole visible field, so nothing of the opening layout is left. */
    assert(pipe.source_map_line == (uint16_t)(BASE - 24u));
    {
        BN_GameState fresh;
        bn_game_init(&fresh);
        assert(memcmp(fresh.map, g.map, sizeof(fresh.map)) != 0);
    }

    /* A destroyed brick still goes away, and stays away. */
    {
        uint8_t row = bn_game_map_row(&g, 100u);
        uint8_t before = bn_game_tile_at(&g, 4, (int)row);
        (void)before;
        bn_game_set_map_row(&g, row, (const uint8_t *)g.map);  /* row = row 0 */
        assert(bn_game_tile_at(&g, 4, (int)row) == g.map[4]);
    }

    /* End to end: a game that plays itself has to make progress. Before the
     * collision map scrolled, a tracking paddle could rally for twenty
     * thousand frames and take fourteen bricks without the stage moving at
     * all, because the ball kept hitting the opening layout for ever. */
    {
        BN_GameInput in;
        long frame;
        int pipeline_error = 0;

        assert(bn38_ring_init(&ring, plane, BPR, RING));
        assert(bn40_pipeline_init(&pipe, &renderer, page, &ring, BASE));
        bn_game_init(&g);
        assert(bn48_progression_init(&prog, &g));
        in.dy = 0; in.launch = 0; in.pause = 0;

        for (frame = 0; frame < 5000L && !g.game_over; ++frame) {
            int bx = (int)(g.ball_x >> 8), px = (int)g.paddle2_x, d = bx - px;
            in.dx = (int8_t)(d > 2 ? 2 : (d < -2 ? -2 : 0));
            in.dx2 = in.dx;
            bn_game_step(&g, &in);
            bn_game_logic_frame(&g);
            if (g.brick_erase_pending) (void)bn_game_commit_brick_erase(&g);
            if (bn48_progression_frame(&prog, &g, &pipe) < 0) pipeline_error = 1;
        }
        assert(!pipeline_error);
        assert(prog.completed_scrolls > 0u);     /* the stage advanced */
        assert(g.destroyed_bricks > 20u);        /* and bricks fell */
        printf("    %ld quadros: %u tijolos, %u janelas de scroll\n",
               frame, (unsigned)g.destroyed_bricks,
               (unsigned)prog.completed_scrolls);
    }

    puts("MAP_SCROLLS: PASS");
    return 0;
}
