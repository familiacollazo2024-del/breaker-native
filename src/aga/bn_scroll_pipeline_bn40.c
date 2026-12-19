#include "bn_scroll_pipeline_bn40.h"

/* Render the viewport row at screen_y from the map line / pixel row pair. */
static int render_source_line(BN40_ScrollPipeline *p, uint16_t map_line,
                              uint8_t pixel_row, uint16_t screen_y)
{
    return bn39_render_map_scanline(p->renderer, p->page,
                                    (uint16_t)(map_line & BN39_MAP_LINE_MASK),
                                    pixel_row, p->ring, screen_y);
}

/* Move a (map line, pixel row) pair one pixel row DOWN the stage, which is
 * the direction screen_y runs in. */
static void advance(uint16_t *map_line, uint8_t *pixel_row)
{
    if (*pixel_row == 7u) {
        *pixel_row = 0u;
        *map_line = (uint16_t)((*map_line + 1u) & BN39_MAP_LINE_MASK);
    } else {
        ++(*pixel_row);
    }
}

/* Move the pair one pixel row UP the stage. Progress through the level runs
 * this way: LOGICA_QUADRO B737/B772 decrements NIVEL_VRAM for each new tile
 * line, so the viewport top climbs from #1F18 towards 0. */
static void retreat(uint16_t *map_line, uint8_t *pixel_row)
{
    if (*pixel_row == 0u) {
        *pixel_row = 7u;
        *map_line = (uint16_t)((*map_line - 1u) & BN39_MAP_LINE_MASK);
    } else {
        --(*pixel_row);
    }
}

int bn40_pipeline_init(BN40_ScrollPipeline *p, BN39_Renderer *renderer,
                       const uint8_t *page, BN38_PlanarRing *ring,
                       uint16_t source_map_line)
{
    uint16_t line;
    uint8_t row;
    uint16_t y;

    if (!p || !renderer || !renderer->initialized || !page || !ring ||
        !ring->initialized || ring->rows < BN38_MIN_ROWS || ring->row_bytes < 40u)
        return 0;

    p->renderer = renderer;
    p->page = page;
    p->ring = ring;
    p->source_map_line = (uint16_t)(source_map_line & BN39_MAP_LINE_MASK);
    p->source_pixel_row = 0u;
    p->initialized = 0u;

    line = p->source_map_line;
    row = p->source_pixel_row;
    /* All 212, so a menu screen can show the whole window; in the game
     * the frontend covers the last 20 with the border band. */
    for (y = 0; y < BN39_VISIBLE_LINES; ++y) {
        if (!render_source_line(p, line, row, y)) return 0;
        advance(&line, &row);
    }
    p->initialized = 1u;
    return 1;
}

int bn40_pipeline_step_tiles(BN40_ScrollPipeline *p, uint8_t scroll_y,
                             const uint8_t tiles[32])
{
    if (!p || !p->initialized) return 0;

    /* SCROLL_PASSO decrements SCROLL_Y; the ring origin moves back with it so
     * the picture slides down. */
    if (!bn38_ring_sync(p->ring, scroll_y)) return 0;

    /* One pixel row further up the stage, and that row is the one newly
     * exposed at the top of the viewport. The original does the same work in
     * whole tile lines ahead of the 16 steps (B762, B790); streaming one row
     * per step spreads the identical pixels over the window. */
    retreat(&p->source_map_line, &p->source_pixel_row);

    if (tiles)
        return bn39_render_map_scanline_tiles(p->renderer, p->page, tiles,
                                              p->source_pixel_row, p->ring, 0u);
    return render_source_line(p, p->source_map_line, p->source_pixel_row, 0u);
}

int bn40_pipeline_step(BN40_ScrollPipeline *p, uint8_t scroll_y)
{
    return bn40_pipeline_step_tiles(p, scroll_y, 0);
}

uint16_t bn40_pipeline_next_line(const BN40_ScrollPipeline *p)
{
    if (!p) return 0u;
    if (p->source_pixel_row == 0u)
        return (uint16_t)((p->source_map_line - 1u) & BN39_MAP_LINE_MASK);
    return p->source_map_line;
}
