#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include "bn_scroll_pipeline_bn40.h"
#include "bn_map_data.h"

int main(void)
{
    uint8_t *page=(uint8_t *)calloc(BN39_PAGE_BYTES,1);
    uint8_t *planes[BN38_PLANES];
    BN38_PlanarRing ring;
    BN39_Renderer renderer;
    BN40_ScrollPipeline pipeline;
    unsigned i;
    uint8_t scroll=0;
    int ok=1;
    if (!page) return 2;
    for (i=0;i<BN38_PLANES;i++) {
        planes[i]=(uint8_t *)calloc(BN38_MIN_ROWS,40u);
        if (!planes[i]) return 3;
    }
    ok &= bn39_reconstruct_page(bn_map_vd1,bn_map_vd2,page,BN39_PAGE_BYTES);
    ok &= bn39_palette_init(&renderer,page);
    ok &= (renderer.color_count == 59u);
    ok &= bn38_ring_init(&ring,planes,40u,BN38_MIN_ROWS);
    ok &= bn40_pipeline_init(&pipeline,&renderer,page,&ring,0x1F10u);
    for (i=0;i<16u && ok;i++) {
        scroll=(uint8_t)(scroll-1u);
        ok &= bn40_pipeline_step(&pipeline,scroll);
    }
    /* 16 pixel rows UP the stage: NIVEL_VRAM falls, so the map line does too. */
    if (pipeline.source_map_line != 0x1F0Eu) ok=0;
    if (pipeline.source_pixel_row != 0u) ok=0;
    if (ring.origin_row != 256u) ok=0;
    for (i=0;i<BN38_PLANES;i++) free(planes[i]);
    free(page);
    puts(ok?"BN41_AMIGA_INTEGRATION_TEST: PASS":"BN41_AMIGA_INTEGRATION_TEST: FAIL");
    return ok?0:1;
}
