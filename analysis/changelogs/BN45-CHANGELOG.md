# BN45 — VBCC unsigned modulo fix

## Cause
The BN44 VBCC link failed with an unresolved `__lmodu` reference from
`bn_game_step()`. The six-frame animation index used `(value + 1) % 6`,
which caused VBCC to emit an unsigned long-modulo runtime helper.

## Change
Replaced the modulo expression with an increment and bounded wrap:
- increment `ball_frame`;
- if it reaches 6, reset it to 0.

This preserves the exact six-frame cycle while avoiding division/modulo
runtime support. A source scan confirms there are no remaining `%` operators
in `src/` C or header files.

## Regression
Extended `test_bn44_live_core.c` to run additional frames and assert that
`ball_frame` always remains in [0, 5].

Host validation: GCC C99 `-Wall -Wextra -Werror` regression suite.
Target validation: VBCC/WinUAE not run in this environment; user must rebuild
BN44 to confirm the link error is resolved.
