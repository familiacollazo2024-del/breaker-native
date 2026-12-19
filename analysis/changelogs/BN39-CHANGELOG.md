# BN39 — Original SCREEN 8 Line Renderer

- Added native C reconstruction of the original 64 KiB MSX2 VDP page from VD1/VD2 payloads.
- Added original tile-palette discovery and GGGRRRBB-to-AGA RGB12 conversion.
- Added one-scanline map renderer expanding four 64-pixel blocks into six planar buffers.
- Writes the 256-pixel playfield centered in a 320-pixel row and targets the BN38 circular ring.
- Added host regression test for interleave, palette, map expansion, planar packing, and invalid inputs.
- Explicitly does not claim Copper, DMA, beam-synchronized updates, or WinUAE validation.
