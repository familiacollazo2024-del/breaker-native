#include "bn_sprite_manager.h"

static void bn_mark_dirty(BN_SpriteManager *manager, uint8_t slot)
{
    manager->dirty_mask |= ((uint32_t)1u << slot);
}

void bn_sprite_manager_init(BN_SpriteManager *manager,
                            uint32_t blank_sprite_chip_address)
{
    uint8_t i;
    if (manager == 0) return;
    manager->hardware_count = 0;
    manager->blitter_count = 0;
    manager->reserved = 0;
    manager->blank_sprite_address = blank_sprite_chip_address;
    manager->dirty_mask = 0xFFFFFFFFu;
    for (i = 0; i < BN_SPRITE_LOGICAL_SLOTS; ++i) {
        manager->slots[i].x = 0;
        manager->slots[i].y = 0;
        manager->slots[i].pattern = 0;
        manager->slots[i].reserved = 0;
        manager->slots[i].flags = 0;
        manager->slots[i].source_slot = i;
        manager->slots[i].chip_data_address = 0;
    }
    for (i = 0; i < BN_SPRITE_HW_CHANNELS; ++i) {
        manager->hardware_slots[i] = BN_SPRITE_NO_SLOT;
        manager->hardware_pointers[i] = blank_sprite_chip_address;
    }
    for (i = 0; i < BN_SPRITE_SOURCE_COMMIT_SLOTS; ++i)
        manager->blitter_slots[i] = BN_SPRITE_NO_SLOT;
}

int bn_sprite_import_msx_shadow(BN_SpriteManager *manager,
                                const uint8_t *shadow_128,
                                uint8_t scroll_y)
{
    uint8_t i;
    if (manager == 0 || shadow_128 == 0) return -1;
    for (i = 0; i < BN_SPRITE_LOGICAL_SLOTS; ++i) {
        BN_SpriteSlot *slot = &manager->slots[i];
        if (i >= BN_SPRITE_SOURCE_COMMIT_SLOTS) {
            slot->flags = 0;
            slot->x = 0;
            slot->y = 0;
            slot->pattern = 0;
            slot->reserved = 0;
            slot->chip_data_address = 0;
        } else {
            const uint8_t *record = shadow_128 + ((uint16_t)i * 4u);
            uint8_t keep = (uint8_t)(slot->flags &
                (BN_SPRITE_VISIBLE | BN_SPRITE_FORCE_BLITTER | BN_SPRITE_CAN_HARDWARE));
            uint8_t y = record[0];
            if (i <= 21u) y = (uint8_t)(y + scroll_y);
            slot->y = (int16_t)y;
            slot->x = (int16_t)record[1];
            slot->pattern = record[2];
            slot->reserved = record[3];
            slot->flags = (uint8_t)(BN_SPRITE_ACTIVE | keep);
        }
        bn_mark_dirty(manager, i);
    }
    return 0;
}

void bn_sprite_set_visible(BN_SpriteManager *manager,
                           uint8_t slot, uint8_t visible)
{
    if (manager == 0 || slot >= BN_SPRITE_LOGICAL_SLOTS) return;
    if (visible) manager->slots[slot].flags |= (BN_SPRITE_ACTIVE | BN_SPRITE_VISIBLE);
    else manager->slots[slot].flags &= (uint8_t)~BN_SPRITE_VISIBLE;
    bn_mark_dirty(manager, slot);
}

void bn_sprite_set_hardware_asset(BN_SpriteManager *manager,
                                  uint8_t slot, uint32_t chip_data_address)
{
    if (manager == 0 || slot >= BN_SPRITE_LOGICAL_SLOTS) return;
    manager->slots[slot].chip_data_address = chip_data_address;
    if (chip_data_address != 0) manager->slots[slot].flags |= BN_SPRITE_CAN_HARDWARE;
    else manager->slots[slot].flags &= (uint8_t)~BN_SPRITE_CAN_HARDWARE;
    bn_mark_dirty(manager, slot);
}

void bn_sprite_force_blitter(BN_SpriteManager *manager,
                             uint8_t slot, uint8_t force_blitter)
{
    if (manager == 0 || slot >= BN_SPRITE_LOGICAL_SLOTS) return;
    if (force_blitter) manager->slots[slot].flags |= BN_SPRITE_FORCE_BLITTER;
    else manager->slots[slot].flags &= (uint8_t)~BN_SPRITE_FORCE_BLITTER;
    bn_mark_dirty(manager, slot);
}

void bn_sprite_allocate(BN_SpriteManager *manager)
{
    uint8_t i;
    uint8_t hw = 0;
    uint8_t sw = 0;
    if (manager == 0) return;
    for (i = 0; i < BN_SPRITE_HW_CHANNELS; ++i) {
        manager->hardware_slots[i] = BN_SPRITE_NO_SLOT;
        manager->hardware_pointers[i] = manager->blank_sprite_address;
    }
    for (i = 0; i < BN_SPRITE_SOURCE_COMMIT_SLOTS; ++i)
        manager->blitter_slots[i] = BN_SPRITE_NO_SLOT;

    /* Ascending source slot order is the deterministic z-order baseline. */
    for (i = 0; i < BN_SPRITE_SOURCE_COMMIT_SLOTS; ++i) {
        BN_SpriteSlot *slot = &manager->slots[i];
        uint8_t visible = (uint8_t)((slot->flags &
            (BN_SPRITE_ACTIVE | BN_SPRITE_VISIBLE)) ==
            (BN_SPRITE_ACTIVE | BN_SPRITE_VISIBLE));
        uint8_t can_hw = (uint8_t)((slot->flags &
            (BN_SPRITE_CAN_HARDWARE | BN_SPRITE_FORCE_BLITTER)) ==
            BN_SPRITE_CAN_HARDWARE && slot->chip_data_address != 0);
        if (!visible) continue;
        if (can_hw && hw < BN_SPRITE_HW_CHANNELS) {
            manager->hardware_slots[hw] = i;
            manager->hardware_pointers[hw] = slot->chip_data_address;
            ++hw;
        } else if (sw < BN_SPRITE_SOURCE_COMMIT_SLOTS) {
            manager->blitter_slots[sw++] = i;
        }
    }
    manager->hardware_count = hw;
    manager->blitter_count = sw;
}

int bn_sprite_encode_2bpp(BN_AgaSpriteData *out,
                          const uint8_t pixels_16x16[256])
{
    uint8_t y, x;
    if (out == 0 || pixels_16x16 == 0) return -1;
    out->pos = 0;
    out->ctl = 0;
    for (y = 0; y < BN_SPRITE_HEIGHT; ++y) {
        uint16_t plane0 = 0;
        uint16_t plane1 = 0;
        for (x = 0; x < BN_SPRITE_WIDTH; ++x) {
            uint8_t pixel = pixels_16x16[(uint16_t)y * 16u + x];
            uint16_t mask = (uint16_t)(1u << (15u - x));
            if (pixel > 3u) return -1;
            if (pixel & 1u) plane0 |= mask;
            if (pixel & 2u) plane1 |= mask;
        }
        out->rows[y][0] = plane0;
        out->rows[y][1] = plane1;
    }
    out->terminator[0] = 0;
    out->terminator[1] = 0;
    return 0;
}

int bn_sprite_set_beam_header(BN_AgaSpriteData *sprite,
                              uint16_t vstart, uint16_t hstart,
                              uint16_t vstop)
{
    uint16_t ctl;
    if (sprite == 0 || vstart > 0x1FFu || hstart > 0x1FFu || vstop > 0x1FFu)
        return -1;
    sprite->pos = (uint16_t)(((vstart & 0xFFu) << 8) | ((hstart >> 1) & 0xFFu));
    ctl = (uint16_t)(((vstop & 0xFFu) << 8) |
                     (((vstop >> 8) & 1u) << 1) |
                     (((vstart >> 8) & 1u) << 2) | (hstart & 1u));
    sprite->ctl = ctl;
    return 0;
}
