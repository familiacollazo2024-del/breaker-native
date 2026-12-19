#ifndef BN_SPRITE_RUNTIME_BN21_H
#define BN_SPRITE_RUNTIME_BN21_H

#include <stdint.h>
#include "bn_sprite_aga32_bn20.h"

#define BN21_OBJECT_COUNT 4u
#define BN21_CHANNEL_COUNT 8u
#define BN21_OBJECT_HEIGHT 16u
#define BN21_PIXELS_BYTES (32u * BN21_OBJECT_HEIGHT)
#define BN21_STREAM_BYTES (16u + 8u * BN21_OBJECT_HEIGHT)
#define BN21_BLANK_BYTES 16u
#define BN21_TRAIL_QUEUE_CAPACITY 4u

typedef enum BN21_ObjectId {
    BN21_PADDLE_LEFT = 0,
    BN21_PADDLE_RIGHT = 1,
    BN21_BALL = 2,
    BN21_EXPLOSION = 3
} BN21_ObjectId;

typedef struct BN21_SpritePairBuffer {
    uint8_t *even_stream;
    uint8_t *odd_stream;
    uint32_t even_capacity;
    uint32_t odd_capacity;
} BN21_SpritePairBuffer;

typedef struct BN21_TrailBob {
    int16_t x;
    int16_t y;
    uint8_t source_slot;
    uint8_t color;
} BN21_TrailBob;

typedef struct BN21_Runtime {
    BN21_SpritePairBuffer pair[BN21_OBJECT_COUNT];
    uint8_t *blank_stream;
    uint32_t blank_capacity;
    uint32_t pointer_table[BN21_CHANNEL_COUNT];
    BN21_TrailBob trail_queue[BN21_TRAIL_QUEUE_CAPACITY];
    uint8_t trail_count;
    uint8_t frame_ready;
} BN21_Runtime;

typedef struct BN21_ObjectState {
    int16_t x;
    int16_t y;
    uint8_t visible;
} BN21_ObjectState;

typedef struct BN21_FrameState {
    BN21_ObjectState paddle_left;
    BN21_ObjectState paddle_right;
    BN21_ObjectState ball;
    BN21_ObjectState explosion;
    uint8_t paddle_width_code; /* 0 wide, 1 normal, 2 narrow */
    uint8_t player_turn;       /* 0 or 1, matching JOGADOR_VEZ */
    uint8_t ball_frame;        /* 0..5 */
    uint8_t explosion_frame;   /* 0..7 */
    uint8_t ball_front_color;  /* original MSX color number */
    uint8_t ball_back_color;
    uint8_t explosion_front_color;
    uint8_t explosion_back_color;
} BN21_FrameState;

/* Buffers must be 4-byte aligned Chip RAM allocations. The runtime itself and
 * pixel scratch storage may live in Fast RAM; only DMA streams/blank do not. */
int bn21_runtime_init(BN21_Runtime *runtime,
                      const BN21_SpritePairBuffer pairs[BN21_OBJECT_COUNT],
                      uint8_t *blank_stream, uint32_t blank_capacity);

/* Compose and encode all four attached objects. Hidden objects point to the
 * shared blank stream; visible streams receive their beam headers. */
int bn21_build_frame(BN21_Runtime *runtime, const BN21_FrameState *state,
                     uint8_t *scratch_pixels, uint32_t scratch_capacity);

/* The returned table is eight 32-bit Amiga addresses, ready for
 * bn_aga_write_sprite_pointers(A0=table,A1=$DFF000). */
const uint32_t *bn21_sprite_pointer_table(const BN21_Runtime *runtime);

/* Reset and append trail BOB requests. The queue is consumed by a later
 * Blitter scheduler; this module deliberately does not touch hardware regs. */
void bn21_trail_queue_reset(BN21_Runtime *runtime);
int bn21_trail_queue_push(BN21_Runtime *runtime, int16_t x, int16_t y,
                          uint8_t source_slot, uint8_t color);

#endif
