#ifndef BN_SPRITE_ASSETS_BN20_H
#define BN_SPRITE_ASSETS_BN20_H

#include <stdint.h>
#include "bn_sprite_aga32_bn20.h"

#define BN_MSX_SPRITE_PATTERN_COUNT 64u
#define BN_MSX_SPRITE_MASK_ROWS 16u
#define BN_MSX_SPRITE_COLOR_SLOTS 32u
#define BN_MSX_SPRITE_COLORS_PER_SLOT 16u

typedef struct BN_MsxSpriteMask16 {
    uint16_t rows[16];
} BN_MsxSpriteMask16;

extern const BN_MsxSpriteMask16 bn_msx_sprite_masks[BN_MSX_SPRITE_PATTERN_COUNT];
extern const uint8_t bn_msx_sprite_initial_colors[BN_MSX_SPRITE_COLOR_SLOTS][BN_MSX_SPRITE_COLORS_PER_SLOT];
extern const uint16_t bn_msx_sprite_palette_rgb4[16];
extern const uint8_t bn_msx_sprite_source_color_to_pen[16];

typedef struct BN_MsxPaddleColorPair { uint8_t front; uint8_t back; } BN_MsxPaddleColorPair;
extern const BN_MsxPaddleColorPair bn_msx_paddle_colors_by_turn[2][2];

typedef struct BN_MsxSpriteColorCall {
    uint16_t address;
    uint8_t slot;
    uint8_t color;
} BN_MsxSpriteColorCall;
extern const BN_MsxSpriteColorCall bn_msx_sprite_color_calls[];
extern const uint16_t bn_msx_sprite_color_call_count;

/* Pattern IDs are VDP pattern numbers; the two low bits are ignored. */
const BN_MsxSpriteMask16 *bn_msx_sprite_mask(uint8_t pattern_id);
int bn_msx_paddle_patterns(uint8_t width_code, uint8_t half,
                           uint8_t *front_pattern, uint8_t *back_pattern);
int bn_msx_compose_paddle32(uint8_t *pixels, uint32_t capacity,
                            uint8_t width_code, uint8_t front_color,
                            uint8_t back_color);
int bn_msx_compose_ball32(uint8_t *pixels, uint32_t capacity,
                          uint8_t frame, uint8_t front_color,
                          uint8_t back_color);
int bn_msx_compose_explosion32(uint8_t *pixels, uint32_t capacity,
                               uint8_t frame, uint8_t front_color,
                               uint8_t back_color);
int bn_msx_compose_trail32(uint8_t *pixels, uint32_t capacity,
                           uint8_t slot, uint8_t color);
void bn_msx_build_aga_sprite_palette(uint16_t colors_rgb4[16]);

#endif
