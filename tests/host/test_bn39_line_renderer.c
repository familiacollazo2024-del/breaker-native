#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "bn_line_renderer_bn39.h"

int main(void) {
    uint8_t *page=(uint8_t*)calloc(BN39_PAGE_BYTES,1);
    uint8_t *vd1=(uint8_t*)malloc(32768), *vd2=(uint8_t*)malloc(32768);
    uint8_t *planes[BN38_PLANES];
    BN38_PlanarRing ring; BN39_Renderer renderer;
    unsigned i; 
    assert(page && vd1 && vd2);
    for(i=0;i<32768;i++){ vd1[i]=(uint8_t)(i&255u); vd2[i]=(uint8_t)((i+1u)&255u); }
    assert(bn39_reconstruct_page(vd1,vd2,page,BN39_PAGE_BYTES));
    assert(page[0]==0 && page[1]==1 && page[2]==1 && page[3]==2);
    memset(page,0,BN39_PAGE_BYTES);
    /* Two source colors; all map records and block references point to block 0. */
    memset(page,1,0x4000);
    memset(page,0,0x4000);
    page[0]=0; page[1]=1; /* tile 0 and tile 1 rows use color 1 below */
    /* Block 0 references tile 1 for every tile position. */
    memset(page+0x4000,1,2048);
    memset(page+0x8000,0,0x4000);
    /* Tile 1, pixel row 0: eight pixels of color 1. */
    memset(page+8,1,8);
    assert(bn39_palette_init(&renderer,page));
    assert(renderer.color_count==2 && renderer.color_value[0]==0 && renderer.color_value[1]==1);
    for(i=0;i<BN38_PLANES;i++) planes[i]=(uint8_t*)calloc(272u*40u,1);
    assert(bn38_ring_init(&ring,planes,40,272));
    assert(bn39_render_map_scanline(&renderer,page,0,0,&ring,0));
    /* The first 256 pixels are centered at x=32: bitplane 0 has 0xFF. */
    assert(planes[0][4]==0xFF && planes[0][35]==0xFF);
    assert(planes[0][3]==0 && planes[0][36]==0);
    for(i=1;i<BN38_PLANES;i++) {
        unsigned j; for(j=0;j<40;j++) assert(planes[i][j]==0);
    }
    assert(!bn39_render_map_scanline(&renderer,page,0,8,&ring,0));
    assert(!bn39_reconstruct_page(vd1,vd2,page,BN39_PAGE_BYTES-1));
    puts("BN39_ORIGINAL_LINE_RENDERER_TEST: PASS");
    for(i=0;i<BN38_PLANES;i++) free(planes[i]);
    free(vd1); free(vd2); free(page);
    return 0;
}
