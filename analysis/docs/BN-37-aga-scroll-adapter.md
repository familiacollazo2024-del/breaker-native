# BN37 — AGA scroll adapter contract

BN37 adds a small adapter between the BN36 game scroll state and the future AGA display backend.

- `bn_scroll_aga37_snapshot()` copies the active 16-step scroll phase, remaining count, elevator flag and wrapped logical map-line coordinate into a stable display descriptor.
- `bn_scroll_aga37_source_y()` computes the byte-wrapped source line for a screen line using the fine vertical phase.
- The adapter deliberately does **not** write AGA registers, alter bitplane pointers, build Copper instructions, or claim hardware scrolling is implemented. `BPLCON1` is horizontal fine scrolling and is not misused for vertical scrolling.
- The original MSX `SCROLL_PASSO` continues to own the authoritative 16-step state; the display backend consumes this descriptor once per frame.

Next integration work: add an AGA-specific Copper/bitplane strategy and an entering-line renderer sourced from the original `BREAK.VD1`/`BREAK.VD2` map data, then test it in WinUAE.
