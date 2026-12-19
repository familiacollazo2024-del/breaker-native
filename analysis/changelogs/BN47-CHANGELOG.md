# BN47 — Joystick Direction Decode Fix

## User-reported BN46 behavior
- Horizontal movement did not track left/right correctly.
- Upper paddle moved upward but did not move downward.
- FIRE successfully served/relaunched the ball.

## Root cause
BN46 treated `JOY1DAT` as two independent 2-bit fields (`h == 1/2`,
`v == 1/2`). Amiga joystick direction data is quadrature encoded.

## Change
Added `src/aga/bn_joystick_decode_bn47.h` and replaced the incorrect decoder
with documented direct/XOR decoding. Port 2 FIRE remains CIAA PRA bit 7,
active low. Horizontal movement continues to mirror to the second paddle in
one-player mode; vertical movement controls the upper paddle.

## Validation
Host decoder tests cover neutral, four cardinal directions and diagonals.
VBCC/WinUAE validation remains pending user execution.
