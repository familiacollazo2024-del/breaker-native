#ifndef BN_SPRITE_MANAGER_H
#define BN_SPRITE_MANAGER_H

#include <stdint.h>

#define BN_SPRITE_LOGICAL_SLOTS       32u
#define BN_SPRITE_SOURCE_COMMIT_SLOTS 30u
#define BN_SPRITE_HW_CHANNELS         8u
#define BN_SPRITE_SOURCE_RECORD_SIZE  4u
#define BN_SPRITE_WIDTH               16u
#define BN_SPRITE_HEIGHT              16u

#define BN_SPRITE_ACTIVE        0x01u
#define BN_SPRITE_VISIBLE       0x02u
#define BN_SPRITE_FORCE_BLITTER 0x04u
#define BN_SPRITE_CAN_HARDWARE  0x08u

#define BN_SPRITE_NO_SLOT       0xFFu

typedef struct BN_SpriteSlot {
    int16_t x;
    int16_t y;
    uint8_t pattern;
    uint8_t reserved;
    uint8_t flags;
    uint8_t source_slot;
    uint32_t chip_data_address;
} BN_SpriteSlot;

typedef struct BN_SpriteManager {
    BN_SpriteSlot slots[BN_SPRITE_LOGICAL_SLOTS];
    uint8_t hardware_slots[BN_SPRITE_HW_CHANNELS];
    uint8_t blitter_slots[BN_SPRITE_SOURCE_COMMIT_SLOTS];
    uint8_t hardware_count;
    uint8_t blitter_count;
    uint16_t reserved;
    uint32_t hardware_pointers[BN_SPRITE_HW_CHANNELS];
    uint32_t blank_sprite_address;
    uint32_t dirty_mask;
} BN_SpriteManager;

/* Legacy 16x16, two-plane Amiga sprite stream: 72 bytes total.
 * BN20 AGA rendering uses the 32px attached-pair stream in bn_sprite_aga32_bn20.h. */
typedef struct BN_AgaSpriteData {
    uint16_t pos;
    uint16_t ctl;
    uint16_t rows[BN_SPRITE_HEIGHT][2];
    uint16_t terminator[2];
} BN_AgaSpriteData;

typedef char BN_AgaSpriteData_must_be_72_bytes[
    (sizeof(BN_AgaSpriteData) == 72u) ? 1 : -1];

void bn_sprite_manager_init(BN_SpriteManager *manager,
                            uint32_t blank_sprite_chip_address);

/* Imports 30 four-byte records from the original 128-byte shadow table.
 * SCROLL_Y is added only to source slots 0..21. Visibility is not inferred.
 * Slots 30..31 remain inactive. */
int bn_sprite_import_msx_shadow(BN_SpriteManager *manager,
                                const uint8_t *shadow_128,
                                uint8_t scroll_y);

void bn_sprite_set_visible(BN_SpriteManager *manager,
                           uint8_t slot, uint8_t visible);
void bn_sprite_set_hardware_asset(BN_SpriteManager *manager,
                                  uint8_t slot, uint32_t chip_data_address);
void bn_sprite_force_blitter(BN_SpriteManager *manager,
                             uint8_t slot, uint8_t force_blitter);

/* Deterministic baseline: scan logical slots in ascending source order.
 * First eight visible hardware-capable objects use AGA channels; remaining
 * visible objects become ordered Blitter candidates. Unused channels point
 * at a valid blank sprite stream in Chip RAM. */
void bn_sprite_allocate(BN_SpriteManager *manager);

/* Encodes palette indices 0..3 into two big-endian 16-bit bitplanes per row.
 * The output buffer must reside in Chip RAM before it is assigned to DMA. */
int bn_sprite_encode_2bpp(BN_AgaSpriteData *out,
                          const uint8_t pixels_16x16[256]);

/* Beam coordinates, not game-space pixels. POS/CTL are classic sprite fields. */
int bn_sprite_set_beam_header(BN_AgaSpriteData *sprite,
                              uint16_t vstart, uint16_t hstart,
                              uint16_t vstop);

#endif
