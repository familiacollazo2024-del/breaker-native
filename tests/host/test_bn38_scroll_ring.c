#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include "bn_scroll_ring_bn38.h"
int main(void) {
    uint8_t *p[BN38_PLANES]; BN38_PlanarRing r; unsigned i;
    for (i=0;i<BN38_PLANES;i++) p[i]=(uint8_t*)calloc(272u,40u);
    assert(bn38_ring_init(&r,p,40u,272u));
    assert(bn38_ring_physical_row(&r,0u)==0u);
    assert(bn38_ring_row(&r,5u,255u)==p[5]+255u*40u);
    /* The origin moves BACKWARD: SCROLL_PASSO decrements SCROLL_Y and the
     * picture slides down, so content keeps its physical row and appears
     * further down the screen. One step of phase from 0 leaves origin at
     * rows - 1. */
    assert(bn38_ring_sync(&r,1u));
    assert(r.origin_row==271u);
    assert(bn38_ring_physical_row(&r,0u)==271u);
    assert(bn38_ring_physical_row(&r,1u)==0u);   /* what was at the top */
    /* A further 15 of phase: 271 - 15 wraps to 256. */
    assert(bn38_ring_sync(&r,16u));
    assert(r.origin_row==256u);
    assert(bn38_ring_physical_row(&r,255u)==239u);
    assert(!bn38_ring_sync(&r,40u));
    assert(!bn38_ring_row(&r,6u,0u));
    assert(!bn38_ring_row(&r,0u,256u));
    for (i=0;i<BN38_PLANES;i++) free(p[i]);
    puts("BN38_SCROLL_RING_TEST: PASS"); return 0;
}
