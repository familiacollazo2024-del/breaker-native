/* Copying the ring in unbroken runs lands the same bytes as copying it
 * one row at a time.
 *
 * blit_ring() used to call CopyMem once per row per plane: 1 152 library
 * calls a frame. With the meter's clock fixed on 2026-12-14 that stage
 * measured 999,7 of the 1 265 lines of the frame on a 14 MHz 020 - 79%
 * of it, and the 50 880 bytes it moves do not account for that on their
 * own. The window is contiguous in the ring until it runs off the end
 * and begins again at row 0, so the whole thing is one copy or two.
 *
 * The frontend is not host testable, so this test holds the two ways of
 * walking the ring side by side over every origin the ring can have,
 * using the same bn38_ring_run() and bn38_ring_row() the frontend uses.
 */
#include <assert.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "bn_scroll_ring_bn38.h"

#define BPR    40u
#define ROWS  272u
#define FIELD 192u
#define FULL  212u

static uint8_t *plane[BN38_PLANES];
static uint8_t *per_row[BN38_PLANES];
static uint8_t *in_runs[BN38_PLANES];
static BN38_PlanarRing ring;

static void build(void)
{
    uint8_t i;
    uint32_t j;
    uint32_t seed = 0xC0FFEEul;
    for (i = 0; i < BN38_PLANES; ++i) {
        plane[i] = (uint8_t *)malloc((size_t)BPR * ROWS);
        per_row[i] = (uint8_t *)malloc((size_t)BPR * FULL);
        in_runs[i] = (uint8_t *)malloc((size_t)BPR * FULL);
        assert(plane[i] && per_row[i] && in_runs[i]);
        for (j = 0; j < (uint32_t)BPR * ROWS; ++j) {
            seed = seed * 1103515245ul + 12345ul;
            plane[i][j] = (uint8_t)(seed >> 16);
        }
    }
}

/* What blit_ring() did: one row at a time. */
static void copy_per_row(uint8_t p, uint8_t *dst, uint16_t count)
{
    uint16_t y;
    for (y = 0; y < count; ++y)
        memcpy(dst + (size_t)y * BPR, bn38_ring_row(&ring, p, y), BPR);
}

/* What it does now: as few copies as the ring allows. */
static int copy_in_runs(uint8_t p, uint8_t *dst, uint16_t count)
{
    uint16_t y = 0;
    int calls = 0;
    while (y < count) {
        uint16_t run = bn38_ring_run(&ring, y, (uint16_t)(count - y));
        if (run == 0u) break;
        memcpy(dst + (size_t)y * BPR, bn38_ring_row(&ring, p, y),
               (size_t)run * BPR);
        y = (uint16_t)(y + run);
        ++calls;
    }
    assert(y == count && "the runs did not cover the window");
    return calls;
}

static void compare(uint16_t origin, uint16_t count)
{
    uint8_t p;
    int calls;
    for (p = 0; p < BN38_PLANES; ++p) {
        memset(per_row[p], 0xA5, (size_t)BPR * FULL);
        memset(in_runs[p], 0x5A, (size_t)BPR * FULL);
        copy_per_row(p, per_row[p], count);
        calls = copy_in_runs(p, in_runs[p], count);
        /* One run when the window does not wrap, two when it does, and
         * never more: the window is shorter than the ring. */
        assert(calls == 1 || calls == 2);
        if (memcmp(per_row[p], in_runs[p], (size_t)count * BPR) != 0) {
            size_t j;
            for (j = 0; j < (size_t)count * BPR; ++j) {
                if (per_row[p][j] == in_runs[p][j]) continue;
                fprintf(stderr,
                        "origin %u, %u rows, plane %u: byte %lu (row %lu) "
                        "per-row %02X in-runs %02X\n",
                        origin, count, p, (unsigned long)j,
                        (unsigned long)(j / BPR),
                        per_row[p][j], in_runs[p][j]);
                break;
            }
            assert(0 && "the runs do not copy what the rows copy");
        }
    }
}

int main(void)
{
    uint16_t origin;
    int wrapped = 0, straight = 0;

    build();
    {
        uint8_t *p6[BN38_PLANES];
        uint8_t i;
        for (i = 0; i < BN38_PLANES; ++i) p6[i] = plane[i];
        assert(bn38_ring_init(&ring, p6, BPR, ROWS));
    }

    /* Every origin the ring can take, for the playfield window the game
     * draws and the whole-screen window the menus draw. */
    for (origin = 0; origin < ROWS; ++origin) {
        ring.origin_row = origin;
        compare(origin, FIELD);
        compare(origin, FULL);
        if (origin + FIELD > ROWS) ++wrapped; else ++straight;
    }
    assert(wrapped > 0 && straight > 0);

    /* The run never reaches past the end of the ring, and never past
     * what was asked for. */
    for (origin = 0; origin < ROWS; ++origin) {
        uint16_t y;
        ring.origin_row = origin;
        for (y = 0; y < FULL; ++y) {
            uint16_t want = (uint16_t)(FULL - y);
            uint16_t run = bn38_ring_run(&ring, y, want);
            uint16_t row = bn38_ring_physical_row(&ring, y);
            assert(run >= 1u && run <= want);
            assert((uint32_t)row + run <= ROWS);
            /* And it is exactly the stretch that stays unbroken. */
            if (run < want)
                assert(bn38_ring_physical_row(&ring, (uint16_t)(y + run)) == 0u);
        }
    }

    /* What it refuses. */
    assert(bn38_ring_run(&ring, 0u, 0u) == 0u);
    assert(bn38_ring_run(&ring, 256u, 8u) == 0u);
    assert(bn38_ring_run(0, 0u, 8u) == 0u);
    {
        BN38_PlanarRing cold;
        memset(&cold, 0, sizeof cold);
        assert(bn38_ring_run(&cold, 0u, 8u) == 0u);
    }

    printf("ring runs: %d origins wrap and %d do not, and both copy the "
           "same bytes as the row loop\n", wrapped, straight);
    return 0;
}
