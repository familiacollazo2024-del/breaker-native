# BN48 — Vertical Gameplay Progression

## Objective

Connect the existing original-physics scroll request, 16-step game scroll state,
BN40 source-line pipeline, and BN38 six-plane circular buffer in one live frame
path. This addresses the missing vertical progression identified after BN46:
the game previously had scroll state and a tested pipeline, but the Amiga
integration loop did not connect them.

## Changes

- Added `src/game/bn_game_progression_bn48.c/.h`.
- `bn48_progression_init()` arms the first scroll window after BN40 has prepared
the original 256-line viewport, corresponding to the original `DESENHA_FASE`
then `PODE_ROLAR` sequence.
- `bn48_progression_frame()` starts scrolling only when `bn_game_step()` sets
  `scroll_requested` (upper ball threshold or elevator path). It advances one
  original scroll pixel per frame using `bn_game_scroll_step()` and calls
  `bn40_pipeline_step()` to advance the ring and render the newly exposed source
  scanline from the original SCREEN 8 page.
- The initial ring phase is synchronized to `SCROLL_Y=#FF` before the first
  decrement. This avoids treating the initial `#FF` phase as a two-pixel jump
  from the ring's zero initialization.
- After 16 steps, the progression controller records a completed scroll and
  re-arms the next scroll window, matching the original post-scroll readiness
  behavior. BN40 streams the entering scanlines during the 16 steps.
- Added `tests/amiga_bn48/BN48_VerticalProgressionTest.c` and `BUILD.BAT` to
  exercise the integrated path with original `BREAK.VD1`/`BREAK.VD2`, AGA
  six-plane screen, joystick, game physics and scroll pipeline.
- Added deterministic host regression test for two complete 16-pixel scrolls.

## Source fidelity / limitations

- Scroll initiation remains demand-driven by the existing physics/elevator
  request; it is not a timed or unconditional demo scroll.
- Each step advances `SCROLL_Y`, `BOLA_Y` (except elevator mode),
  `MAPA_DESLOC_Y`, the planar ring and original map source by one pixel.
- The dynamic 2x2 brick erase is still pending a renderer-to-core acknowledgement
  path in the Amiga frontend; score must not be awarded before visual erase.
- The upper/lower paddle progression and full stage-transition behavior are not
  yet complete. BN48 is the first connected vertical-scroll gameplay path, not
  a finished game.
- The test still copies the ring to the screen bitmap each frame; it does not
  yet use Copper-driven bitplane pointer scrolling or DMA-optimized presentation.

## Validation

All 15 host scripts under `tests/host/test_bn*.sh` passed with GCC C99,
`-Wall -Wextra -Werror`, including the new `BN48_VERTICAL_PROGRESSION_TEST`.
ZIP integrity is checked at packaging. No VBCC build or WinUAE run was performed
for BN48; the Amiga test is prepared for user-side validation.
