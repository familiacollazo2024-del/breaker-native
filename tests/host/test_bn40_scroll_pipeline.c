#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bn_scroll_pipeline_bn40.h"

int main(void)
{
    uint8_t *page = (uint8_t *)calloc(BN39_PAGE_BYTES, 1u);
    uint8_t *planes[BN38_PLANES];
    BN38_PlanarRing ring;
    BN39_Renderer renderer;
    BN40_ScrollPipeline pipeline;
    unsigned i;
    assert(page);
    /* One-color source: tile patterns, block references and map records all
     * resolve to color 1, allowing deterministic planar-row assertions. */
    memset(page, 1, 0x4000u);
    page[0] = 0u; /* palette index zero is reserved before color one */
    memset(page + 0x4000u, 0, 0x4000u);
    memset(page + 0x8000u, 0, 0x4000u);
    memset(page + 0x4000u, 1, 2048u);
    assert(bn39_palette_init(&renderer, page));
    for (i = 0; i < BN38_PLANES; ++i) {
        planes[i] = (uint8_t *)calloc(272u * 40u, 1u);
        assert(planes[i]);
    }
    assert(bn38_ring_init(&ring, planes, 40u, 272u));
    /* Match BN_GameState initialization: SCROLL_Y starts at #FF. */
    ring.last_scroll_y = 0xFFu;
    assert(bn40_pipeline_init(&pipeline, &renderer, page, &ring, 0x1F10u));
    assert(pipeline.initialized);
    assert(planes[0][4] == 0xFFu);
    assert(bn40_pipeline_step(&pipeline, 0xFEu));
    /* Backward origin, one pixel row up the stage. */
    assert(ring.origin_row == 271u);
    assert(ring.last_scroll_y == 0xFEu);
    assert(pipeline.source_map_line == 0x1F0Fu);
    assert(pipeline.source_pixel_row == 7u);
    assert(!bn40_pipeline_step(&pipeline, 0xD0u)); /* >16 rows is rejected */
    assert(ring.origin_row == 271u);
    assert(bn40_pipeline_init(&pipeline, &renderer, page, &ring, 0x1F10u));
    for (i = 0; i < BN38_PLANES; ++i) free(planes[i]);
    free(page);
    puts("BN40_SCROLL_PIPELINE_TEST: PASS");
    return 0;
}
