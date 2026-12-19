#ifndef BN_JOYSTICK_H
#define BN_JOYSTICK_H
#include <stdint.h>

/* Decode the Amiga JOY1DAT quadrature pin state as specified by the
 * Amiga Hardware Reference Manual, Controller Port Interface:
 * bit 1 = RIGHT, bit 9 = LEFT;
 * bit 0 XOR bit 1 = BACK/DOWN;
 * bit 8 XOR bit 9 = FORWARD/UP.
 * JOY1DAT is not a pair of independent 2-bit direction fields. */
static void bn_decode_joy1dat(uint16_t raw, int8_t *dx, int8_t *dy)
{
    uint16_t q;
    int8_t x;
    int8_t y;

    q = (uint16_t)(raw ^ (raw >> 1));
    x = 0;
    y = 0;

    /* LE_JOYSTICK (B860) converts GTSTCK into CTRL_DX/CTRL_DY of exactly
     * #03 or #FD - three pixels a frame, on both axes. The ball moves two,
     * so three is what lets the paddle get under it; at two the paddle can
     * never gain on the ball and the game is unplayable. */
    if ((raw & 0x0002u) != 0u) x = 3;
    else if ((raw & 0x0200u) != 0u) x = -3;

    if ((q & 0x0100u) != 0u) y = -3;
    else if ((q & 0x0001u) != 0u) y = 3;

    if (dx) *dx = x;
    if (dy) *dy = y;
}
#endif
