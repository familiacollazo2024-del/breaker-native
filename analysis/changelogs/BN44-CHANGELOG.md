# BN44 — Live Gameplay Core Integration

- Added `tests/amiga_bn44/BN44_GameplayIntegrationTest.c`.
- Reuses the BN41 authentic SCREEN 8 reconstruction, original palette, BN38 planar ring, BN39 line renderer, and BN40 initial viewport pipeline.
- Integrates `bn_game_init`, `bn_game_step`, and `bn_game_logic_frame` into a 50 Hz Amiga display loop.
- Adds joystick-port-2 input for paddle movement and a restart request after ball loss.
- Draws the ball and paddle as planar overlays in palette pens 61 and 60.
- Adds a host regression test for live core updates.

## Explicit limitations

- This is not a complete game and does not yet use BN21 original DMA sprites.
- Brick erasure is not yet reflected in the displayed map; the renderer acknowledgement path is not connected in this test.
- Live gameplay scrolling is not yet scheduled from `scroll_requested`.
- The test must be compiled with the user's VBCC toolchain and run in WinUAE; no target compilation or emulator execution was performed in this environment.
