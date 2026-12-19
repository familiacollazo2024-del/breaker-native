#include "bn_blitter_bn23.h"

#if defined(__m68k__)
extern void bn23_blitter_run_job(void);

int bn23_blitter_run_plan(BN22_BlitterRuntime *runtime,
                          volatile uint8_t *custom_base)
{
    uint8_t count, i;
    const BN22_BlitJob *jobs;
    if (runtime == 0 || custom_base == 0 || !runtime->plan_ready) return -1;
    jobs = bn22_jobs(runtime, &count);
    if (jobs == 0 && count != 0u) return -2;
    for (i = 0; i < count; ++i) {
        register const BN22_BlitJob *job __asm__("a0") = &jobs[i];
        register volatile uint8_t *base __asm__("a1") = custom_base;
        __asm__ volatile ("jsr bn23_blitter_run_job"
                          : "+a"(job), "+a"(base)
                          :
                          : "d0", "d1", "a2", "cc", "memory");
    }
    return bn22_commit_frame(runtime);
}
#else
int bn23_blitter_run_plan(BN22_BlitterRuntime *runtime,
                          volatile uint8_t *custom_base)
{
    (void)runtime;
    (void)custom_base;
    return -127; /* hardware dispatcher unavailable on host */
}
#endif
