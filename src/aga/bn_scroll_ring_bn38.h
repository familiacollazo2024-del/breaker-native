#ifndef BN_SCROLL_RING_BN38_H
#define BN_SCROLL_RING_BN38_H
#include <stdint.h>
#include "bn_scroll_aga37.h"

#define BN38_PLANES 6u
#define BN38_MIN_ROWS 272u

typedef struct BN38_PlanarRing {
    uint8_t *plane[BN38_PLANES];
    uint16_t row_bytes;
    uint16_t rows;
    uint16_t origin_row;
    uint8_t last_scroll_y;
    uint8_t initialized;
} BN38_PlanarRing;

/* All six plane buffers must address writable, word-aligned storage. Each
 * plane contains rows * row_bytes bytes. This module manages CPU-side ring
 * addressing only; it does not program DMA, Copper, or bitplane registers. */
int bn38_ring_init(BN38_PlanarRing *ring, uint8_t *const planes[BN38_PLANES],
                   uint16_t row_bytes, uint16_t rows);
/* Synchronize ring origin with the native 8-bit SCROLL_Y counter. Handles
 * wraparound using modulo-256 subtraction; rejects jumps larger than 16. */
int bn38_ring_sync(BN38_PlanarRing *ring, uint8_t scroll_y);
uint8_t *bn38_ring_row(BN38_PlanarRing *ring, uint8_t plane, uint16_t screen_y);
uint16_t bn38_ring_physical_row(const BN38_PlanarRing *ring, uint16_t screen_y);
/* How many screen rows from screen_y onwards sit in one unbroken stretch
 * of a plane's memory, at most `want`. The window is contiguous until it
 * runs off the end of the ring and starts again at row 0, so a copy of
 * the whole window is one such stretch or two - never the 192 separate
 * rows it used to be. Returns 0 for a ring that is not set up or a row
 * past the addressable 256. */
uint16_t bn38_ring_run(const BN38_PlanarRing *ring, uint16_t screen_y,
                       uint16_t want);
#endif
