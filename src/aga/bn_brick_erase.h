#ifndef BN_BRICK_ERASE_H
#define BN_BRICK_ERASE_H

/* Deferred visual brick removal - the renderer side of APAGAR_TIJOLO.
 *
 * ATINGE_TIJOLO (9B3B) empties the four logical map cells on impact and sets
 * APAGAR_TIJOLO, but awards nothing. LOGICA_QUADRO (B798-B803) then erases
 * the two visual halves of the brick and only afterwards increments PONTOS.
 * This module is the erase; bn_game_commit_brick_erase() is the increment.
 *
 * The original blanks the brick with COPY_VRAM twice:
 *   B7C4  dest (TIJOLO_X, TIJOLO_Y),           16x8, tiles #EE #EF
 *   B7F7  dest (TIJOLO_X, (TIJOLO_Y+8) & #FF), 16x8, tiles #FE #FF
 * Those two tile pairs are the empty-cell graphics. We reproduce the same
 * tile pairs through the renderer's tile lookup rather than copying from the
 * original VRAM coordinates (#138,#70 and #138,#F0), because this port
 * resolves the background through the map/block/tile tables and has no
 * linear VRAM to copy from. The resulting pixels are identical. */

#include <stdint.h>
#include "bn_game_core.h"
#include "bn_line_renderer_bn39.h"
#include "bn_scroll_ring_bn38.h"

/* Empty-cell tile indices taken from the two COPY_VRAM calls. */
#define BN_BRICK_TILE_TOP_LEFT      0xEEu
#define BN_BRICK_TILE_TOP_RIGHT     0xEFu
#define BN_BRICK_TILE_BOTTOM_LEFT   0xFEu
#define BN_BRICK_TILE_BOTTOM_RIGHT  0xFFu

/* Blank a 16x16 brick whose top-left corner is at the field pixel position
 * (x, y). x must be a multiple of 8: TIJOLO_X is always a cell boundary.
 * Returns 1 when both halves were written. */
int bn_brick_erase_at(const BN39_Renderer *renderer, const uint8_t *page,
                      BN38_PlanarRing *ring, uint8_t x, uint8_t y);

/* Erase the brick the game core is waiting on. Returns 0 and touches nothing
 * when no erase is pending, so the caller must not acknowledge. On 1 the
 * caller must call bn_game_commit_brick_erase() to release the point. */
int bn_brick_erase_pending(const BN39_Renderer *renderer, const uint8_t *page,
                           BN38_PlanarRing *ring, const BN_GameState *game);

#endif
