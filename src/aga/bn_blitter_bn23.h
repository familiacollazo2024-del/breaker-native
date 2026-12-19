#ifndef BN_BLITTER_BN23_H
#define BN_BLITTER_BN23_H

#include "bn_trail_blitter_bn22.h"

/* Assembly custom ABI: A0=one BN22_BlitJob (32-bit Amiga layout),
 * A1=$DFF000. The routine waits before programming and after starting each
 * job. It is deliberately synchronous and safe as a first hardware-test
 * milestone; a pipelined dispatcher can follow after hardware validation. */
void bn23_blitter_run_job(void);

/* Execute the current plan in strict order. Must only be called on Amiga
 * target; the C host build intentionally does not provide this symbol. */
int bn23_blitter_run_plan(BN22_BlitterRuntime *runtime,
                          volatile uint8_t *custom_base);

#endif
