# BN38 — Six-plane planar ring buffer

BN38 adds a CPU-side six-plane circular row store for the 320x256 AGA viewport. Each plane is an independently allocated planar buffer; `row_bytes` must be even and each plane must contain at least `rows * row_bytes` bytes. At least 272 rows are required, providing the 256-line viewport plus 16 rows of scroll headroom.

`bn38_ring_sync()` advances the viewport origin by the unsigned delta in the original 8-bit `SCROLL_Y` counter, including counter wrap. It rejects jumps greater than 16 pixels so a stale or skipped frame cannot silently corrupt the viewport. `bn38_ring_row()` resolves a visible screen row to its physical ring row and returns the corresponding plane address.

This is a storage/addressing backend, not yet the complete display engine: it does not write AGA registers, build Copper lists, launch Blitter jobs, or decode the entering row from `BREAK.VD1`/`BREAK.VD2`. The caller must render each newly exposed row before presenting a frame whose origin includes it. Chip-RAM placement and DMA safety remain the responsibility of the Amiga allocation layer.
