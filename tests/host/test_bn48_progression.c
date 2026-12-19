#include <assert.h>
#include <stdio.h>
#include <string.h>
#include "bn_game_progression_bn48.h"

static uint8_t planes[BN38_PLANES][40u * BN38_MIN_ROWS];
static uint8_t *plane_ptrs[BN38_PLANES];
static uint8_t page[BN39_PAGE_BYTES];

static void test_scroll_gate_and_16_steps(void)
{
    BN_GameState g;
    BN48_Progression p;
    BN40_ScrollPipeline pipe;
    BN38_PlanarRing ring;
    BN39_Renderer renderer;
    unsigned i;
    memset(&g, 0, sizeof(g)); memset(&p, 0, sizeof(p));
    memset(&pipe, 0, sizeof(pipe)); memset(&renderer, 0, sizeof(renderer));
    memset(page, 0, sizeof(page)); memset(planes, 0, sizeof(planes));
    for (i=0;i<BN38_PLANES;++i) plane_ptrs[i]=planes[i];
    assert(bn39_palette_init(&renderer,page));
    assert(bn38_ring_init(&ring,plane_ptrs,40u,BN38_MIN_ROWS));
    assert(bn40_pipeline_init(&pipe,&renderer,page,&ring,0x1F10u));
    bn_game_init(&g);
    assert(bn48_progression_init(&p,&g));
    assert(g.scroll_allowed==1u);
    assert(bn48_progression_frame(&p,&g,&pipe)==0);
    assert(g.scroll_count==0u);

    /* Scroll is demand-driven by the physics/elevator request, not a timer. */
    g.scroll_requested=1u;
    for (i=0;i<16u;++i) assert(bn48_progression_frame(&p,&g,&pipe)==1);
    assert(g.scroll_count==0u);
    assert(g.scroll_steps_done==16u);
    assert(g.scroll_y==0xEFu);
    assert(p.completed_scrolls==1u);
    assert(p.rendered_lines==16u);
    assert(g.scroll_allowed==1u); /* original LOGICA_QUADRO re-arms after row prep */
    assert(pipe.source_map_line==0x1F0Eu);  /* 16 pixel rows up the stage */
    assert(pipe.source_pixel_row==0u);
    assert(ring.origin_row==256u);

    g.scroll_requested=1u;
    for (i=0;i<16u;++i) assert(bn48_progression_frame(&p,&g,&pipe)==1);
    assert(p.completed_scrolls==2u);
    assert(p.rendered_lines==32u);
    assert(g.scroll_y==0xDFu);
    assert(pipe.source_map_line==0x1F0Cu);  /* 32 pixel rows up the stage */
    assert(pipe.source_pixel_row==0u);
}

int main(void)
{
    test_scroll_gate_and_16_steps();
    puts("BN48_VERTICAL_PROGRESSION_TEST: PASS");
    return 0;
}
