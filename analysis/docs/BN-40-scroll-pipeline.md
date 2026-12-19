# BN-40 — Original-map planar scroll pipeline

BN-40 connects the BN-39 SCREEN 8 scanline renderer to the BN-38 six-plane
circular row store. `bn40_pipeline_init()` populates all 256 visible rows from a
caller-supplied 15-bit original SCREEN 8 pixel-line address. `bn40_pipeline_step()`
consumes one completed `SCROLL_PASSO`, advances the ring by one physical row,
advances the source address and renders the newly exposed bottom row.

The caller must initialize `ring.last_scroll_y` to the current native `SCROLL_Y`
phase before starting the pipeline (the game core initializes it to `#FF`). The
pipeline expects one-pixel steps; BN38 rejects phase jumps greater than 16.

BN38 phase synchronization accepts the shortest modulo-256 delta in either
counter direction. This preserves standalone adapter use while supporting the
original MSX behavior, where `SCROLL_PASSO` decrements `SCROLL_Y`.

This is CPU-side preparation and ring bookkeeping. It does not program AGA
bitplane pointers, Copper lists, DMA, VBlank synchronization, or display start
addresses. The hardware display backend must present the ring using its current
`origin_row` and the chosen vertical fine-scroll strategy. No claim of VBCC,
VASM, or WinUAE validation is made.

Run `tests/host/test_bn40_scroll_pipeline.sh` for the GCC C99 regression test.
