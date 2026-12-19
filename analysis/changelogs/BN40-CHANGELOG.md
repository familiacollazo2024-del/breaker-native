# BN40 — Original-map planar scroll pipeline

- Added `src/aga/bn_scroll_pipeline_bn40.c/.h` to populate the initial 256-line
  viewport from the reconstructed original SCREEN 8 page.
- Added one-step integration: advance the planar ring and render the newly
  exposed bottom scanline from the next original source line.
- Corrected BN38 phase synchronization to recognize both modulo-256 counter
  directions, including the original decrementing `SCROLL_Y` behavior.
- Added a GCC C99 regression test for viewport initialization, one-pixel scroll,
  source-address progression, ring origin progression and invalid large jumps.
- No Copper, bitplane DMA, VBlank synchronization, VBCC/VASM build or WinUAE
  execution is claimed.
