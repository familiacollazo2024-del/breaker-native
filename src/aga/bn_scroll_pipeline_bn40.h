#ifndef BN_SCROLL_PIPELINE_BN40_H
#define BN_SCROLL_PIPELINE_BN40_H
#include <stdint.h>
#include "bn_line_renderer_bn39.h"
#include "bn_scroll_aga37.h"

typedef struct BN40_ScrollPipeline {
    BN39_Renderer *renderer;
    const uint8_t *page;
    BN38_PlanarRing *ring;
    uint16_t source_map_line;  /* map line v drawn at the top of the viewport */
    uint8_t  source_pixel_row; /* 0..7: row inside that map line */
    uint8_t initialized;
} BN40_ScrollPipeline;

/* Initialize all 256 visible rows from the original map.
 *
 * source_map_line is a MAP LINE v, the unit DESENHA_LINHA (A673) takes: the
 * record at #8000 + ((v & #7FF8) >> 1) and row (v & 7) of each of the four
 * blocks. One map line is one row of 32 tiles, so eight pixel rows. The first
 * stage starts at v = #1F10, and the 32 lines DESENHA_FASE draws are
 * #1F10..#1F2F - which is exactly the grid in bn_game_map_initial.h.
 *
 * Do not pass a pixel address here. An earlier revision did, dividing it by 8
 * and drawing map line #3E2 while the physics played on #1F10; the background
 * and the collision map were different parts of the level. */
int bn40_pipeline_init(BN40_ScrollPipeline *p, BN39_Renderer *renderer,
                       const uint8_t *page, BN38_PlanarRing *ring,
                       uint16_t source_map_line);
/* Apply one already-executed SCROLL_PASSO. The ring advances one physical row
 * and the newly exposed bottom row is rendered from the next source line.
 * Returns 1 only when the step and row render both succeed. */
int bn40_pipeline_step(BN40_ScrollPipeline *p, uint8_t scroll_y);

/* The same, but drawing the newly exposed row from 32 tile indices given
 * outright - the live collision row - instead of from the pristine page.
 * See bn39_render_map_scanline_tiles for why that matters. */
int bn40_pipeline_step_tiles(BN40_ScrollPipeline *p, uint8_t scroll_y,
                             const uint8_t tiles[32]);

/* The map line the next step will expose, which is one pixel row further
 * up the stage than the one standing at the top now. A caller that wants
 * to hand that step its tiles has to look the line up before the step. */
uint16_t bn40_pipeline_next_line(const BN40_ScrollPipeline *p);
#endif
