#include "bn_sprite_runtime_bn21.h"
#include "bn_sprite_assets_bn20.h"
#include <stddef.h>

static int bn21_aligned4(const void *p)
{
    return p != 0 && ((((uintptr_t)p) & 3u) == 0u);
}

static void bn21_clear_blank(uint8_t *p)
{
    uint8_t i;
    for (i = 0; i < BN21_BLANK_BYTES; ++i) p[i] = 0u;
}

static int bn21_encode_object(BN21_Runtime *rt, BN21_ObjectId id,
                              const uint8_t *pixels, const BN21_ObjectState *obj)
{
    BN21_SpritePairBuffer *b = &rt->pair[(uint8_t)id];
    uint16_t vstart, hstart;
    if (!obj->visible) {
        rt->pointer_table[(uint8_t)id * 2u] = (uint32_t)(uintptr_t)rt->blank_stream;
        rt->pointer_table[(uint8_t)id * 2u + 1u] = (uint32_t)(uintptr_t)rt->blank_stream;
        return 0;
    }
    if (obj->x < 0 || obj->y < 0) return -10;
    /* Hardware coordinates are encoded as 9-bit beam positions. The caller
     * supplies beam-space coordinates, not screen-relative coordinates. */
    hstart = (uint16_t)obj->x;
    vstart = (uint16_t)obj->y;
    if (bn_aga_sprite32_encode_attached(b->even_stream, b->even_capacity,
                                        b->odd_stream, b->odd_capacity,
                                        pixels, BN21_OBJECT_HEIGHT) != 0) return -11;
    if (bn_aga_sprite32_set_position(b->even_stream, b->even_capacity,
                                     b->odd_stream, b->odd_capacity,
                                     BN21_OBJECT_HEIGHT, vstart, hstart) != 0) return -12;
    rt->pointer_table[(uint8_t)id * 2u] = (uint32_t)(uintptr_t)b->even_stream;
    rt->pointer_table[(uint8_t)id * 2u + 1u] = (uint32_t)(uintptr_t)b->odd_stream;
    return 0;
}

int bn21_runtime_init(BN21_Runtime *runtime,
                      const BN21_SpritePairBuffer pairs[BN21_OBJECT_COUNT],
                      uint8_t *blank_stream, uint32_t blank_capacity)
{
    uint8_t i;
    if (runtime == 0 || pairs == 0 || !bn21_aligned4(blank_stream) ||
        blank_capacity < BN21_BLANK_BYTES) return -1;
    for (i = 0; i < BN21_OBJECT_COUNT; ++i) {
        if (!bn21_aligned4(pairs[i].even_stream) || !bn21_aligned4(pairs[i].odd_stream) ||
            pairs[i].even_capacity < BN21_STREAM_BYTES ||
            pairs[i].odd_capacity < BN21_STREAM_BYTES) return -2;
    }
    runtime->blank_stream = blank_stream;
    runtime->blank_capacity = blank_capacity;
    runtime->trail_count = 0u;
    runtime->frame_ready = 0u;
    bn21_clear_blank(blank_stream);
    for (i = 0; i < BN21_OBJECT_COUNT; ++i) {
        runtime->pair[i] = pairs[i];
        runtime->pointer_table[i * 2u] = (uint32_t)(uintptr_t)blank_stream;
        runtime->pointer_table[i * 2u + 1u] = (uint32_t)(uintptr_t)blank_stream;
    }
    return 0;
}

int bn21_build_frame(BN21_Runtime *runtime, const BN21_FrameState *s,
                     uint8_t *pixels, uint32_t capacity)
{
    uint8_t front, back;
    int rc;
    if (runtime == 0 || s == 0 || pixels == 0 || capacity < BN21_PIXELS_BYTES ||
        s->paddle_width_code > 2u || s->player_turn > 1u ||
        s->ball_frame > 5u || s->explosion_frame > 7u) return -1;
    runtime->frame_ready = 0u;

    /* Original runtime palette switches both paddles when JOGADOR_VEZ flips.
     * Pair 0 in the source table belongs to the left paddle, pair 1 to right. */
    front = bn_msx_paddle_colors_by_turn[s->player_turn][0].front;
    back  = bn_msx_paddle_colors_by_turn[s->player_turn][0].back;
    rc = bn_msx_compose_paddle32(pixels, capacity, s->paddle_width_code, front, back);
    if (rc != 0) return -2;
    rc = bn21_encode_object(runtime, BN21_PADDLE_LEFT, pixels, &s->paddle_left);
    if (rc != 0) return rc;

    front = bn_msx_paddle_colors_by_turn[s->player_turn][1].front;
    back  = bn_msx_paddle_colors_by_turn[s->player_turn][1].back;
    rc = bn_msx_compose_paddle32(pixels, capacity, s->paddle_width_code, front, back);
    if (rc != 0) return -3;
    rc = bn21_encode_object(runtime, BN21_PADDLE_RIGHT, pixels, &s->paddle_right);
    if (rc != 0) return rc;

    rc = bn_msx_compose_ball32(pixels, capacity, s->ball_frame,
                               s->ball_front_color, s->ball_back_color);
    if (rc != 0) return -4;
    rc = bn21_encode_object(runtime, BN21_BALL, pixels, &s->ball);
    if (rc != 0) return rc;

    rc = bn_msx_compose_explosion32(pixels, capacity, s->explosion_frame,
                                    s->explosion_front_color, s->explosion_back_color);
    if (rc != 0) return -5;
    rc = bn21_encode_object(runtime, BN21_EXPLOSION, pixels, &s->explosion);
    if (rc != 0) return rc;

    runtime->frame_ready = 1u;
    return 0;
}

const uint32_t *bn21_sprite_pointer_table(const BN21_Runtime *runtime)
{
    return runtime != 0 && runtime->frame_ready ? runtime->pointer_table : 0;
}

void bn21_trail_queue_reset(BN21_Runtime *runtime)
{
    if (runtime != 0) runtime->trail_count = 0u;
}

int bn21_trail_queue_push(BN21_Runtime *runtime, int16_t x, int16_t y,
                          uint8_t source_slot, uint8_t color)
{
    BN21_TrailBob *entry;
    if (runtime == 0 || source_slot < 18u || source_slot > 21u || color == 0u ||
        runtime->trail_count >= BN21_TRAIL_QUEUE_CAPACITY) return -1;
    entry = &runtime->trail_queue[runtime->trail_count++];
    entry->x = x;
    entry->y = y;
    entry->source_slot = source_slot;
    entry->color = color;
    return 0;
}
