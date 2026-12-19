/* The invariant the original keeps by construction, played out over a whole
 * game: DESENHA_8_TILES (A5F4) stores into MAPA_TIJOLOS the very tile it is
 * painting, and APAGAR_TIJOLO (B7C4/B7F7) blanks the sixteen rows of the
 * brick it has just emptied. So a cell the logical map calls empty must be
 * showing empty graphics. If a brick is erased at the wrong row, or only
 * half of it is, the two sides disagree and this catches it.
 *
 * Runs the real loop - core, progression, ring, erase - for as long as a
 * game lasts, and checks every cell of every frame. */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bn_game_core.h"
#include "bn_game_progression_bn48.h"
#include "bn_line_renderer_bn39.h"
#include "bn_scroll_ring_bn38.h"
#include "bn_scroll_pipeline_bn40.h"
#include "bn_brick_erase.h"
#include "bn_map_data.h"

#define BPR   40u
#define ROWS 272u
#define FIELD_X 32
#define FIELD_LINES 192u

static uint8_t          *page;
static uint8_t           planes[BN38_PLANES][BPR * ROWS];
static BN38_PlanarRing   ring;
static BN39_Renderer     renderer;
static BN40_ScrollPipeline pipeline;
static BN_GameState      game;
static BN48_Progression  prog;

/* The four tiles of the empty-cell graphic, as pens. */
static uint8_t empty_pen[4][8][8];
static const uint8_t empty_tile[4] = { 0xEEu, 0xEFu, 0xFEu, 0xFFu };

static void build_empty_pens(void)
{
    unsigned t, row, px;
    for (t = 0; t < 4u; ++t) {
        uint8_t tile = empty_tile[t];
        for (row = 0; row < 8u; ++row) {
            uint16_t base = (uint16_t)((uint16_t)(tile >> 5) * 2048u +
                                       (uint16_t)row * 256u +
                                       (uint16_t)(tile & 31u) * 8u);
            for (px = 0; px < 8u; ++px) {
                int pen = bn39_pen_for_color(&renderer, page[base + px]);
                assert(pen >= 0);
                empty_pen[t][row][px] = (uint8_t)pen;
            }
        }
    }
}

static unsigned pen_at(unsigned x, unsigned y)
{
    unsigned pen = 0u, p;
    for (p = 0; p < BN38_PLANES; ++p) {
        const uint8_t *row = bn38_ring_row(&ring, (uint8_t)p, (uint16_t)y);
        if (row[x >> 3] & (uint8_t)(0x80u >> (x & 7u))) pen |= 1u << p;
    }
    return pen;
}

/* Does the 8x8 cell at this screen position show one of the four empty
 * tiles? Which one depends on the parity of the 16x16 block it belongs
 * to, and an erased cell no longer remembers it, so any of the four is
 * accepted - a brick remnant matches none. */
static int cell_is_empty_graphic(unsigned sx, unsigned sy)
{
    unsigned t, row, px;
    for (t = 0; t < 4u; ++t) {
        int ok = 1;
        for (row = 0; row < 8u && ok; ++row)
            for (px = 0; px < 8u; ++px)
                if (pen_at(sx + px, sy + row) != empty_pen[t][row][px]) {
                    ok = 0; break;
                }
        if (ok) return 1;
    }
    return 0;
}

static int check_frame(unsigned long frame)
{
    unsigned r, c, bad = 0;
    for (r = 0; r < 32u; ++r) {
        unsigned sy = (unsigned)((uint8_t)((uint8_t)(r * 8u) - game.map_offset_y));
        if (sy + 8u > FIELD_LINES) continue;
        for (c = 0; c < 32u; ++c) {
            if (game.map[r * 32u + c] != 0xFFu) continue;
            if (cell_is_empty_graphic((unsigned)FIELD_X + c * 8u, sy)) continue;
            if (bad < 6u)
                printf("    frame %lu: cell (row %u, col %u) is empty in the "
                       "map but screen y %u still shows a brick\n",
                       frame, r, c, sy);
            ++bad;
        }
    }
    return (int)bad;
}

int main(void)
{
    uint8_t *pl[BN38_PLANES];
    unsigned long frame;
    unsigned p, erases = 0, failures = 0;

    page = malloc(BN39_PAGE_BYTES);
    assert(page);
    assert(bn39_reconstruct_page(bn_map_vd1, bn_map_vd2, page, BN39_PAGE_BYTES));
    assert(bn39_palette_init(&renderer, page));
    build_empty_pens();

    for (p = 0; p < BN38_PLANES; ++p) {
        memset(planes[p], 0, sizeof planes[p]);
        pl[p] = planes[p];
    }
    assert(bn38_ring_init(&ring, pl, BPR, ROWS));
    assert(bn40_pipeline_init(&pipeline, &renderer, page, &ring, 0x1F10u));
    bn_game_init(&game);
    assert(bn48_progression_init(&prog, &game));

    /* The demonstration's own controller: it keeps the ball alive without
     * any input of ours, so the run is deterministic. */
    bn_game_demo_begin(&game);
    failures += (unsigned)check_frame(0);

    for (frame = 1; frame <= 12000ul && !game.game_over; ++frame) {
        BN_GameInput in;
        bn_game_demo_control(&game, &in);
        bn_game_step(&game, &in);
        bn_game_logic_frame(&game);
        if (game.brick_erase_pending &&
            bn_brick_erase_pending(&renderer, page, &ring, &game)) {
            bn_game_commit_brick_erase(&game);
            ++erases;
            failures += (unsigned)check_frame(frame);
        }
        assert(bn48_progression_frame(&prog, &game, &pipeline) >= 0);
    }

    printf("  %lu frames, %u bricks erased, %u disagreements\n",
           frame - 1ul, erases, failures);
    assert(erases > 20u);
    assert(failures == 0u);
    free(page);
    puts("brick erase: the map and the screen never disagree");
    return 0;
}
