#include "bn_game_progression_bn48.h"

void bn48_load_map(BN_GameState *g, const uint8_t *page, uint16_t map_line)
{
    uint8_t row, i;
    uint8_t tiles[32];

    if (!g || !page) return;
    for (row = 0u; row < 32u; ++row) {
        uint16_t line = (uint16_t)((map_line + row) & BN39_MAP_LINE_MASK);
        for (i = 0u; i < 32u; ++i) tiles[i] = bn39_tile_at(page, line, i);
        bn_game_set_map_row(g, row, tiles);
    }
}

int bn48_progression_init(BN48_Progression *p, BN_GameState *g)
{
    if (!p || !g) return 0;
    p->completed_scrolls = 0u;
    p->rendered_lines = 0u;
    p->last_step_ok = 1u;
    p->initialized = 1u;
    p->phase_synced = 0u;
    /* The initial 32-row viewport has already been prepared by BN40. This
     * corresponds to the original game enabling PODE_ROLAR after DESENHA_FASE. */
    bn_game_set_scroll_allowed(g, 1u);
    return 1;
}

/* DESENHA_LINHA (A673) does two things at once: it paints a row of the stage
 * and, through DESENHA_8_TILES (A5F4), stores every tile index it paints into
 * MAPA_TIJOLOS. The picture and the collisions therefore scroll together by
 * construction. Here the two are separate modules, so the collision row has
 * to be fed explicitly from the same map line the renderer will draw. */
static void feed_map_row(BN_GameState *g, const BN40_ScrollPipeline *p,
                         uint16_t map_line, uint8_t screen_y)
{
    uint8_t tiles[32];
    uint8_t i;

    for (i = 0; i < 32u; ++i)
        tiles[i] = bn39_tile_at(p->page, map_line, i);
    bn_game_set_map_row(g, (uint8_t)(screen_y >> 3), tiles);
}

/* The 32 tiles of the row that is about to be exposed at the top of the
 * viewport, taken from the live collision grid rather than from the page.
 *
 * A destroyed brick is #FF in all four of its cells, which is only the
 * lower-right quarter of the empty-cell graphic. APAGAR_TIJOLO (B7C4/B7F7)
 * puts the right quarter in each place - #EE #EF over #FE #FF - so the
 * quarter is recovered here from the page's own tile, whose bit 0 is the
 * right half and bit 4 the lower half. Anything the grid still holds is
 * drawn as it stands. */
static const uint8_t *live_row(const BN_GameState *g,
                               const BN40_ScrollPipeline *pipeline)
{
    static uint8_t tiles[32];
    uint8_t row = bn_game_map_row(g, 0u);
    uint16_t line = bn40_pipeline_next_line(pipeline);
    uint8_t i;

    for (i = 0u; i < 32u; ++i) {
        uint8_t live = g->map[(uint16_t)row * 32u + i];
        uint8_t orig = bn39_tile_at(pipeline->page, line, i);
        if (live == 0xFFu && orig != 0xFFu &&
            (orig & 0xE0u) != 0xE0u && (orig & 0x80u) == 0u)
            tiles[i] = (uint8_t)(0xEEu | (orig & 0x11u));
        else
            tiles[i] = live;
    }
    return tiles;
}

int bn48_progression_frame(BN48_Progression *p, BN_GameState *g,
                           BN40_ScrollPipeline *pipeline)
{
    uint8_t old_count;
    if (!p || !p->initialized || !g || !pipeline || !pipeline->initialized)
        return -1;

    /* Align the ring phase with the original SCROLL_Y initial value (#FF)
     * before the first decrement. Without this, the first modulo-256 delta
     * would be interpreted as a two-pixel jump from the ring default zero. */
    if (!p->phase_synced) {
        pipeline->ring->last_scroll_y = g->scroll_y;
        p->phase_synced = 1u;
    }

    /* INICIA_SCROLL is requested by the original ball threshold/elevator logic.
     * Do not start an arbitrary timed scroll: the game core owns the trigger. */
    if (g->scroll_requested && g->scroll_count == 0u) {
        if (bn_game_start_scroll(g)) {
            /* LOGICA_QUADRO B737-B790 prepares the two tile lines above the
             * viewport before releasing the sixteen steps, decrementing
             * NIVEL_VRAM once for each. The pipeline will stream exactly
             * those two lines over the window. */
            uint16_t top = pipeline->source_map_line;
            feed_map_row(g, pipeline,
                         (uint16_t)((top - 1u) & BN39_MAP_LINE_MASK),
                         (uint8_t)(g->map_offset_y - 8u));
            feed_map_row(g, pipeline,
                         (uint16_t)((top - 2u) & BN39_MAP_LINE_MASK),
                         (uint8_t)(g->map_offset_y - 16u));
        }
    }

    if (g->scroll_count == 0u) return 0;
    old_count = g->scroll_count;
    if (!bn_game_scroll_step(g)) return 0;
    if (!bn40_pipeline_step_tiles(pipeline, g->scroll_y,
                                  live_row(g, pipeline))) {
        p->last_step_ok = 0u;
        return -1;
    }
    ++p->rendered_lines;
    if (old_count == 1u) {
        ++p->completed_scrolls;
        /* LOGICA_QUADRO redraws the two entering map lines after each 16px
         * scroll and re-enables PODE_ROLAR. BN40 has streamed the entering
         * scanlines during the 16 steps, so the next scroll may be armed. */
        bn_game_set_scroll_allowed(g, 1u);
    }
    return 1;
}
