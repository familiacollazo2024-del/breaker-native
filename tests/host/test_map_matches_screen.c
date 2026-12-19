/* The collision map and the drawn background must be the same level.
 *
 * In the original they cannot diverge: DESENHA_8_TILES (A5F4) writes each tile
 * index into MAPA_TIJOLOS (#CC00) as it draws that tile, so the collision grid
 * is the screen. This port keeps them in two places - bn_game_map_initial.h and
 * the original map data - so the agreement has to be asserted.
 *
 * It was broken once: bn40_pipeline_init() was given #1F10 as a pixel address,
 * divided it by 8 and drew map line #3E2 while the physics played on #1F10.
 * The ball bounced off bricks that were not on screen. This test is the lock. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>

#include "bn_game_core.h"
#include "bn_line_renderer_bn39.h"
#include "bn_scroll_pipeline_bn40.h"
#include "bn_brick_erase.h"
#include "bn_map_data.h"

#define BASE 0x1F10u
#define BPR  40u
#define ROWS 272u

static uint8_t *page;

static int cells_matching(uint16_t base)
{
    BN_GameState g;
    int ty, tx, ok = 0;
    bn_game_init(&g);
    for (ty = 0; ty < 32; ++ty)
        for (tx = 0; tx < 32; ++tx)
            if (g.map[ty * 32 + tx] ==
                bn39_tile_at(page, (uint16_t)(base + ty), (uint8_t)tx)) ++ok;
    return ok;
}

/* Every cell of the logical map is the tile the renderer resolves. */
static void test_exact_agreement(void)
{
    BN_GameState g;
    int ty, tx;

    bn_game_init(&g);
    for (ty = 0; ty < 32; ++ty) {
        for (tx = 0; tx < 32; ++tx) {
            uint8_t want = g.map[ty * 32 + tx];
            uint8_t got  = bn39_tile_at(page, (uint16_t)(BASE + ty), (uint8_t)tx);
            if (want != got) {
                printf("    cell (ty=%d,tx=%d): map=0x%02X screen=0x%02X\n",
                       ty, tx, want, got);
                assert(0 && "collision map and drawn background disagree");
            }
        }
    }
    assert(cells_matching(BASE) == 1024);
}

/* #1F10 must be the only base that matches, so a drift cannot pass unnoticed. */
static void test_base_is_unique(void)
{
    unsigned long base;
    for (base = 0; base <= BN39_MAP_LINE_MASK; ++base) {
        int n = cells_matching((uint16_t)base);
        if (base == BASE) assert(n == 1024);
        else assert(n < 1024);
    }
}

/* The pipeline must start the viewport on that same map line. */
static void test_pipeline_starts_there(void)
{
    uint8_t *plane[BN38_PLANES];
    BN38_PlanarRing ring;
    BN39_Renderer renderer;
    BN40_ScrollPipeline pipe;
    BN_GameState g;
    uint8_t i;
    int bricks_drawn = 0, brick_cells = 0;

    assert(bn39_palette_init(&renderer, page));
    for (i = 0; i < BN38_PLANES; ++i) {
        plane[i] = calloc(1, BPR * ROWS);
        assert(plane[i]);
    }
    assert(bn38_ring_init(&ring, plane, BPR, ROWS));
    assert(bn40_pipeline_init(&pipe, &renderer, page, &ring, BASE));
    assert(pipe.source_map_line == BASE);
    assert(pipe.source_pixel_row == 0u);

    /* Now that both sides agree, a logical brick must have brick graphics on
     * screen: its tile index is below #80, which is the original's brick range
     * (#00-#7F bricks, #80-#DF walls, #E0-#FF background). */
    bn_game_init(&g);
    for (i = 0; i < 32u; ++i) {
        uint8_t tx;
        for (tx = 0; tx < 32u; ++tx) {
            uint8_t t = g.map[(int)i * 32 + tx];
            int logical_brick = !(t == 0xFFu || (t & 0xE0u) == 0xE0u || (t & 0x80u));
            if (!logical_brick) continue;
            ++brick_cells;
            if (bn39_tile_at(page, (uint16_t)(BASE + i), tx) < 0x80u) ++bricks_drawn;
        }
    }
    assert(brick_cells > 0);
    assert(bricks_drawn == brick_cells); /* every logical brick is drawn as one */
    printf("    %d celulas de tijolo, todas desenhadas como tijolo\n", brick_cells);

    for (i = 0; i < BN38_PLANES; ++i) free(plane[i]);
}

int main(void)
{
    page = malloc(BN39_PAGE_BYTES);
    assert(page);
    assert(bn39_reconstruct_page(bn_map_vd1, bn_map_vd2, page, BN39_PAGE_BYTES));

    test_exact_agreement();
    test_base_is_unique();
    test_pipeline_starts_there();

    free(page);
    puts("MAP_MATCHES_SCREEN: PASS");
    return 0;
}
