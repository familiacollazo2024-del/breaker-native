/* Deferred brick removal, renderer side.
 *
 * Covers the ordering LOGICA_QUADRO (B798-B803) imposes: the brick leaves the
 * logical map on impact, the two visual halves are blanked afterwards, and the
 * point is credited only once that erase is done. */
#include <assert.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include "bn_game_core.h"
#include "bn_brick_erase.h"
#include "bn_scroll_pipeline_bn40.h"
#include "bn_map_data.h"

#define BPR  40u
#define ROWS 272u

static uint8_t *g_plane[BN38_PLANES];
static uint8_t *g_page;
static BN38_PlanarRing   g_ring;
static BN39_Renderer     g_renderer;
static BN40_ScrollPipeline g_pipe;

static void scene_init(void)
{
    uint8_t i;
    g_page = malloc(BN39_PAGE_BYTES);
    assert(g_page);
    assert(bn39_reconstruct_page(bn_map_vd1, bn_map_vd2, g_page, BN39_PAGE_BYTES));
    assert(bn39_palette_init(&g_renderer, g_page));
    for (i = 0; i < BN38_PLANES; ++i) {
        g_plane[i] = calloc(1, BPR * ROWS);
        assert(g_plane[i]);
    }
    assert(bn38_ring_init(&g_ring, g_plane, BPR, ROWS));
    assert(bn40_pipeline_init(&g_pipe, &g_renderer, g_page, &g_ring, 0x1F10u));
}

static void scene_free(void)
{
    uint8_t i;
    for (i = 0; i < BN38_PLANES; ++i) free(g_plane[i]);
    free(g_page);
}

/* Expected plane byte for one row of one empty-cell tile. */
static uint8_t expected_byte(uint8_t tile, uint8_t row, uint8_t bit)
{
    uint16_t base = (uint16_t)((uint16_t)(tile >> 5) * 2048u +
                               (uint16_t)row * 256u +
                               (uint16_t)(tile & 31u) * 8u);
    uint8_t out = 0u;
    uint8_t px;
    for (px = 0; px < 8u; ++px) {
        int pen = bn39_pen_for_color(&g_renderer, g_page[base + px]);
        assert(pen >= 0);
        if (((uint8_t)pen & (uint8_t)(1u << bit)) != 0u) out |= (uint8_t)(0x80u >> px);
    }
    return out;
}

static void check_half(uint8_t x, uint8_t y, uint8_t tl, uint8_t tr)
{
    uint16_t off = (uint16_t)(BN39_SCREEN_X_BYTE + (x >> 3));
    uint8_t row, bit;
    for (row = 0; row < 8u; ++row) {
        uint16_t screen_y = (uint16_t)((y + row) & 0xFFu);
        for (bit = 0; bit < BN38_PLANES; ++bit) {
            const uint8_t *r = bn38_ring_row(&g_ring, bit, screen_y);
            assert(r);
            assert(r[off]      == expected_byte(tl, row, bit));
            assert(r[off + 1u] == expected_byte(tr, row, bit));
        }
    }
}

/* Is the 16x8 area at (x,y) already identical to the empty tile pair? */
static int half_already_empty(uint8_t x, uint8_t y, uint8_t tl, uint8_t tr)
{
    uint16_t off = (uint16_t)(BN39_SCREEN_X_BYTE + (x >> 3));
    uint8_t row, bit;
    for (row = 0; row < 8u; ++row) {
        uint16_t screen_y = (uint16_t)((y + row) & 0xFFu);
        for (bit = 0; bit < BN38_PLANES; ++bit) {
            const uint8_t *r = bn38_ring_row(&g_ring, bit, screen_y);
            if (r[off] != expected_byte(tl, row, bit) ||
                r[off + 1u] != expected_byte(tr, row, bit)) return 0;
        }
    }
    return 1;
}

/* Take the top-left corner of a real brick from the logical map. The collision
 * map and the drawn background are the same level - test_map_matches_screen.c
 * asserts all 1024 cells agree - so a logical brick corner is a drawn brick,
 * and the erase has something real to remove. */
static void find_brick(uint8_t *out_x, uint8_t *out_y)
{
    BN_GameState g;
    int ty, tx;

    bn_game_init(&g);
    for (ty = 0; ty < 31; ++ty) {
        for (tx = 0; tx < 31; ++tx) {
            uint8_t t = g.map[ty * 32 + tx];
            if (t == 0xFFu || (t & 0xE0u) == 0xE0u || (t & 0x80u)) continue;
            /* A 2x2 brick's top-left cell: right neighbour is +1, lower +#10. */
            if (g.map[ty * 32 + tx + 1] != (uint8_t)(t + 1u)) continue;
            if (g.map[(ty + 1) * 32 + tx] != (uint8_t)(t + 0x10u)) continue;
            *out_x = (uint8_t)(tx * 8);
            *out_y = (uint8_t)(ty * 8);
            /* It must not already look blank on screen. */
            assert(!half_already_empty(*out_x, *out_y,
                                       BN_BRICK_TILE_TOP_LEFT, BN_BRICK_TILE_TOP_RIGHT));
            return;
        }
    }
    assert(0 && "the logical map holds no 2x2 brick");
}

/* The erase must write the empty-cell tiles #EE/#EF over #FE/#FF. */
static void test_pixels_written(void)
{
    uint8_t bx = 0u, by = 0u;
    uint8_t before[BN38_PLANES][16];
    uint16_t off;
    uint8_t bit, row;
    int changed = 0;

    find_brick(&bx, &by);
    off = (uint16_t)(BN39_SCREEN_X_BYTE + (bx >> 3));

    for (bit = 0; bit < BN38_PLANES; ++bit)
        for (row = 0; row < 16u; ++row)
            before[bit][row] = bn38_ring_row(&g_ring, bit, (uint16_t)(by + row))[off];

    assert(bn_brick_erase_at(&g_renderer, g_page, &g_ring, bx, by) == 1);

    check_half(bx, by, BN_BRICK_TILE_TOP_LEFT, BN_BRICK_TILE_TOP_RIGHT);
    check_half(bx, (uint8_t)(by + 8u), BN_BRICK_TILE_BOTTOM_LEFT, BN_BRICK_TILE_BOTTOM_RIGHT);

    for (bit = 0; bit < BN38_PLANES; ++bit)
        for (row = 0; row < 16u; ++row)
            if (before[bit][row] != bn38_ring_row(&g_ring, bit, (uint16_t)(by + row))[off])
                changed = 1;
    assert(changed); /* a brick really was drawn there */

    /* Erasing twice must be stable. */
    assert(bn_brick_erase_at(&g_renderer, g_page, &g_ring, bx, by) == 1);
    check_half(bx, by, BN_BRICK_TILE_TOP_LEFT, BN_BRICK_TILE_TOP_RIGHT);

    /* Nothing outside the brick's own two bytes per plane row may change. */
    {
        uint8_t snap[BN38_PLANES][16][BPR];
        uint16_t b;
        for (bit = 0; bit < BN38_PLANES; ++bit)
            for (row = 0; row < 16u; ++row)
                memcpy(snap[bit][row],
                       bn38_ring_row(&g_ring, bit, (uint16_t)(by + row)), BPR);

        assert(bn_brick_erase_at(&g_renderer, g_page, &g_ring, bx, by) == 1);

        for (bit = 0; bit < BN38_PLANES; ++bit)
            for (row = 0; row < 16u; ++row) {
                const uint8_t *r = bn38_ring_row(&g_ring, bit, (uint16_t)(by + row));
                for (b = 0; b < BPR; ++b) {
                    if (b == off || b == off + 1u) continue;
                    assert(r[b] == snap[bit][row][b]);
                }
            }
    }

    /* Rows above and below the 16-pixel brick must be untouched too. */
    {
        uint8_t above[BN38_PLANES][BPR], below[BN38_PLANES][BPR];
        for (bit = 0; bit < BN38_PLANES; ++bit) {
            memcpy(above[bit], bn38_ring_row(&g_ring, bit, (uint16_t)(by - 1u)), BPR);
            memcpy(below[bit], bn38_ring_row(&g_ring, bit, (uint16_t)(by + 16u)), BPR);
        }
        assert(bn_brick_erase_at(&g_renderer, g_page, &g_ring, bx, by) == 1);
        for (bit = 0; bit < BN38_PLANES; ++bit) {
            assert(memcmp(above[bit], bn38_ring_row(&g_ring, bit, (uint16_t)(by - 1u)), BPR) == 0);
            assert(memcmp(below[bit], bn38_ring_row(&g_ring, bit, (uint16_t)(by + 16u)), BPR) == 0);
        }
    }
}

static void test_guards(void)
{
    /* TIJOLO_X is always a cell boundary; a misaligned x must be refused. */
    assert(bn_brick_erase_at(&g_renderer, g_page, &g_ring, 83u, 96u) == 0);
    assert(bn_brick_erase_at(0, g_page, &g_ring, 80u, 96u) == 0);
    assert(bn_brick_erase_at(&g_renderer, 0, &g_ring, 80u, 96u) == 0);
}

/* The ordering that actually broke the score: no erase, no point. */
static void test_score_follows_erase(void)
{
    BN_GameState g;
    BN_GameInput in;
    unsigned long frame;

    bn_game_init(&g);
    in.dx = 0; in.dy = 0; in.dx2 = 0; in.launch = 0; in.pause = 0;

    for (frame = 0; frame < 20000ul && !g.brick_erase_pending; ++frame) {
        bn_game_step(&g, &in);
    }
    assert(g.brick_erase_pending == 1u); /* a brick was hit */
    assert(g.score == 0u);               /* and credited nothing yet */
    assert((g.pending_brick_x & 7u) == 0u);

    /* Frames keep passing with no renderer ack. ATINGE_TIJOLO refuses a new
     * hit while one is pending, so the state holds and nothing is credited -
     * this is exactly the behaviour that kept the score at 0. */
    for (frame = 0; frame < 200ul && !g.lost_ball && !g.game_over; ++frame) {
        bn_game_step(&g, &in);
        assert(g.brick_erase_pending == 1u);
        assert(g.score == 0u);
        assert(g.destroyed_bricks == 0u);
    }

    /* Nothing pending anywhere else: the erase succeeds, then the point lands. */
    assert(bn_brick_erase_pending(&g_renderer, g_page, &g_ring, &g) == 1);
    assert(bn_game_commit_brick_erase(&g) == 1u);
    assert(g.score == 1u);
    assert(g.destroyed_bricks == 1u);
    assert(g.brick_erase_pending == 0u);

    /* A second ack with nothing pending must not award anything. */
    assert(bn_game_commit_brick_erase(&g) == 0u);
    assert(g.score == 1u);

    /* With nothing pending the renderer must refuse and touch nothing. */
    assert(bn_brick_erase_pending(&g_renderer, g_page, &g_ring, &g) == 0);
}

int main(void)
{
    scene_init();
    test_pixels_written();
    test_guards();
    test_score_follows_erase();
    scene_free();
    puts("BRICK_ERASE_RENDER: PASS");
    return 0;
}
