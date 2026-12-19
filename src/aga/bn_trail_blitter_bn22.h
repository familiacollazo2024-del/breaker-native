#ifndef BN_TRAIL_BLITTER_BN22_H
#define BN_TRAIL_BLITTER_BN22_H

#include <stdint.h>
#include "bn_sprite_runtime_bn21.h"

#define BN22_TRAIL_COUNT 4u
#define BN22_PLANES 4u
#define BN22_BOB_WIDTH 16u
#define BN22_BOB_HEIGHT 16u
#define BN22_WORDS_PER_ROW 2u
#define BN22_ROW_BYTES 4u
#define BN22_PLANE_BYTES 64u
#define BN22_MAX_JOBS 48u
#define BN22_COOKIECUT_MINTERM 0x0FCAu
#define BN22_COPY_MINTERM 0x09F0u
#define BN22_BLTSIZE_16X2 0x0402u

typedef struct BN22_Screen {
    uint8_t *plane[BN22_PLANES];
    uint16_t width_pixels;
    uint16_t height_pixels;
    uint16_t row_bytes;
} BN22_Screen;

typedef struct BN22_TrailStorage {
    uint8_t *save[BN22_PLANES];
    uint32_t save_capacity[BN22_PLANES];
    /* CPU staging may be Fast RAM. DMA mirrors below must be Chip RAM. */
    uint8_t mask[BN22_PLANE_BYTES];
    uint8_t image[BN22_PLANES][BN22_PLANE_BYTES];
    uint8_t *mask_dma;
    uint8_t *image_dma[BN22_PLANES];
    uint32_t mask_dma_capacity;
    uint32_t image_dma_capacity[BN22_PLANES];
} BN22_TrailStorage;

typedef enum BN22_JobKind {
    BN22_JOB_RESTORE = 0,
    BN22_JOB_SAVE = 1,
    BN22_JOB_DRAW = 2
} BN22_JobKind;

typedef struct BN22_BlitJob {
    uintptr_t a_ptr;
    uintptr_t b_ptr;
    uintptr_t c_ptr;
    uintptr_t d_ptr;
    uint16_t con0;
    uint16_t con1;
    uint16_t a_mod;
    uint16_t b_mod;
    uint16_t c_mod;
    uint16_t d_mod;
    uint16_t size;
    uint8_t kind;
    uint8_t bob_index;
    uint8_t plane;
    uint8_t reserved;
} BN22_BlitJob;

typedef struct BN22_TrailPosition {
    int16_t x;
    int16_t y;
    uint8_t color;
    uint8_t visible;
} BN22_TrailPosition;

typedef struct BN22_BlitterRuntime {
    BN22_Screen screen;
    BN22_TrailStorage storage[BN22_TRAIL_COUNT];
    BN22_TrailPosition current[BN22_TRAIL_COUNT];
    BN22_TrailPosition pending[BN22_TRAIL_COUNT];
    BN22_BlitJob jobs[BN22_MAX_JOBS];
    uint8_t job_count;
    uint8_t plan_ready;
} BN22_BlitterRuntime;

/* Screen planes, save-under buffers, mask_dma and image_dma must be Chip RAM.
 * CPU staging, runtime and job list may be Fast RAM. Screen is 4-plane planar,
 * word-aligned, with an even row_bytes >= ceil(width/16)*2. */
int bn22_init(BN22_BlitterRuntime *runtime, const BN22_Screen *screen,
              const BN22_TrailStorage storage[BN22_TRAIL_COUNT]);

/* Builds a sequential Blitter plan: restore moved/removed old BOBs, save the
 * new background under moved/new BOBs, then cookie-cut draw them. The plan is
 * rejected if BOB rectangles overlap or exceed the screen. Input colors are
 * original MSX colors 9 or 13. Queue entries are the BN21 trail requests. */
int bn22_plan_frame(BN22_BlitterRuntime *runtime,
                    const BN21_TrailBob *requests, uint8_t request_count);

const BN22_BlitJob *bn22_jobs(const BN22_BlitterRuntime *runtime,
                              uint8_t *job_count);

/* Call only after every planned Blitter job has completed successfully. */
int bn22_commit_frame(BN22_BlitterRuntime *runtime);

#endif
