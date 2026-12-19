#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include "bn_joystick.h"

static void expect(uint16_t raw, int dx, int dy)
{
    int8_t x = 99, y = 99;
    bn_decode_joy1dat(raw, &x, &y);
    assert(x == dx);
    assert(y == dy);
}

int main(void)
{
    /* LE_JOYSTICK (B860) answers #03 or #FD - three, on both axes. The ball
     * moves two a frame, so three is what lets the paddle gain on it. */
    expect(0x0000u, 0, 0);
    expect(0x0003u, 3, 0);   /* RIGHT: bit 1 set, bit0 follows phase */
    expect(0x0300u, -3, 0);  /* LEFT: bit 9 set, bit8 follows phase */
    expect(0x0001u, 0, 3);   /* DOWN/BACK: bit0 XOR bit1 */
    expect(0x0100u, 0, -3);  /* UP/FORWARD: bit8 XOR bit9 */
    expect(0x0103u, 3, -3);  /* diagonal right + up */
    expect(0x0301u, -3, 3);  /* diagonal left + down */
    puts("BN47_JOYSTICK_DECODE_TEST: PASS");
    return 0;
}
