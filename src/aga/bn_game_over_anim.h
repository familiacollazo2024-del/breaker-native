#ifndef BN_GAME_OVER_ANIM_H
#define BN_GAME_OVER_ANIM_H

#include <stdint.h>
#include "bn_hud.h"

/* ANIM_GAME_OVER_1 (AD44) and ANIM_GAME_OVER_2 (AE08): the two passes that
 * blow up the game over screen, one doubling it vertically and the other
 * horizontally. TELA_GAME_OVER runs them tall, wide, tall, wide, tall.
 *
 * The disassembly's comments on the two are swapped - AD44 is annotated as
 * the horizontal one, yet its COPY_VRAM calls copy #E0-wide, one-pixel-tall
 * rows, and AE08's copy one-pixel-wide, #AE-tall columns. The parameters
 * and the recording agree with each other.
 *
 * Each pass is given one step at a time so the caller can pace it and let
 * it be seen happening: the original works straight on VRAM, and the
 * recording catches frames where the old text still stands between two
 * stretched copies of itself.
 *
 * A step writes the source line d away from the centre to the two lines 2d
 * away. Call d from STEPS-1 down to 0, as the original does: counting down
 * is what keeps a destination from landing on a source still to be read.
 *
 * Coordinates are in the original's 256-pixel picture; field_x says where
 * that picture sits in the target's wider bitmap. */
#define BN_GAME_OVER_TALL_STEPS 0x2C
#define BN_GAME_OVER_WIDE_STEPS 0x38

void bn_game_over_tall_step(const BN_PlanarTarget *target, int field_x, int d);
void bn_game_over_wide_step(const BN_PlanarTarget *target, int field_x, int d);

#endif
