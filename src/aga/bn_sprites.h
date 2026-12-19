#ifndef BN_SPRITES_H
#define BN_SPRITES_H

/* The paddles and the ball, as the original's sprites.
 *
 * MOVE_RAQUETES (9AA7) places two 16x16 sprites per paddle, at
 * X - 6 and (X - 6) + #10, both at Y - 6, and does it twice over: the back
 * layer in slots 4-7 and the front layer in slots 0-3. RAQ_POSICIONA (988F)
 * picks the patterns from the paddle width - back A and A+4, front A+#20 and
 * A+#24, with A = 0 wide, 8 normal, #10 narrow.
 *
 * FISICA_BOLA writes the same position into slots 16 and 17, at
 * X - 6 and Y - 6. Slot 17 holds the fixed pattern #40; slot 16 animates
 * #60..#74, and since the VDP ignores the low two bits of a pattern id the
 * six distinct frames are #60, #64, #68, #6C, #70 and #74.
 *
 * Colours come from SPRITES_INIT (A82E) through the original sprite palette:
 * paddles 13 over 9 (#0FF over #00F), ball 10 over 14 (#F00 over #FF0).
 * A lower slot number is in front, so the back layer is drawn first.
 *
 * Patterns are read from the sprite table of the original page; see
 * bn39_sprite_row(). */

#include <stdint.h>
#include "bn_game_core.h"
#include "bn_hud.h"

/* Pattern ids. */
#define BN_SPR_BALL_BACK   0x40u
#define BN_SPR_BALL_FIRST  0x60u
#define BN_SPR_BALL_STEP   0x04u
#define BN_SPR_BALL_FRAMES 6u

/* RAQ_POSICIONA's A for a RAQ_LARGURA. */
#define BN_SPR_PADDLE_WIDE   0x00u
#define BN_SPR_PADDLE_NORMAL 0x08u
#define BN_SPR_PADDLE_NARROW 0x10u
uint8_t bn_sprite_paddle_base(uint8_t raq_largura);

/* Offsets MOVE_RAQUETES and FISICA_BOLA apply before storing a position. */
#define BN_SPR_ORIGIN   6    /* subtracted from both X and Y */
#define BN_SPR_SECOND  16    /* the second half of a paddle  */

/* RAQ1_Y #DC hides the upper paddle. */
#define BN_SPR_PADDLE_HIDDEN 0xDCu

/* Draw one 16x16 sprite pattern at (x, y) in `pen`, transparent wherever the
 * pattern bit is 0, clipped to the target. Returns 1 if anything landed. */
int bn_sprite_draw(const BN_PlanarTarget *target, const uint8_t *page,
                   uint8_t pattern, int x, int y, uint8_t pen);

/* A whole paddle: back layer then front, two halves each. (x, y) is the
 * paddle position already in screen coordinates, before the -6. */
void bn_sprite_paddle(const BN_PlanarTarget *target, const uint8_t *page,
                      int x, int y, uint8_t raq_largura,
                      uint8_t pen_back, uint8_t pen_front);

/* The ball: fixed layer then the animated frame. frame is 0..5. */
void bn_sprite_ball(const BN_PlanarTarget *target, const uint8_t *page,
                    int x, int y, uint8_t frame,
                    uint8_t pen_back, uint8_t pen_front);

#endif
