# BN46 — WinUAE Live Gameplay Stabilization

## Context
BN44 was successfully executed in WinUAE by the user. The captured output showed
`BN44_GAME_CORE: RUNNING`, 961 frames, score 0, lives 0, and a final PASS. The
loop was running, but the result exposed two gameplay/frontend gaps: the second
paddle was not drawn or mirrored to player-one input in one-player mode, and a
lost ball was not held in a serve-wait state.

## Changes
- `bn_game_step()` no longer clears `lost_ball` on every frame.
- When `lost_ball` is set, physics/ball movement remains suspended while paddle
  movement remains active. The frontend must explicitly clear the flag when it
  serves a replacement ball.
- BN46 frontend mirrors horizontal joystick input to paddle 2 in one-player mode,
  matching the original `JOGO_LACO` behavior.
- Both paddles are drawn; the lower paddle is rendered at Y `0xB6`.
- The ball is hidden while waiting for a serve or after game over.
- Added bounce and paddle-position diagnostics.
- Added host regression `test_bn46_serve_wait.c`.

## Validation
- GCC C99 host regression suite BN33–BN46: PASS (11 scripts).
- ZIP integrity: checked after packaging.
- No VBCC build or WinUAE execution was performed in this environment.

## Important
The user has validated BN41 and BN44 in WinUAE. BN46 is a new candidate build;
its VBCC compilation and WinUAE behavior still require user verification.
