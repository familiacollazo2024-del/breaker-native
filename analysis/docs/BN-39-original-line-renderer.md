# BN-39 — Original SCREEN 8 line renderer

## Scope

BN-39 adds a CPU-side renderer for one horizontal scanline of the original
MSX2 SCREEN 8 map. It reconstructs the 64 KiB VDP page from the interleaved
32 KiB payloads of `BREAK.VD1` and `BREAK.VD2`, discovers the source colors in
the original 8x8 tile-pattern area, converts those colors to AGA RGB12 values,
expands the four 64-pixel blocks referenced by a map record, and writes the
result into the six-plane BN-38 circular buffer. The 256-pixel playfield is
centered at byte offset 4 in a 320-pixel row.

## New files

- `src/aga/bn_line_renderer_bn39.h/.c`
- `tests/host/test_bn39_line_renderer.c/.sh`

## Data layout and translation

The renderer follows the same address equations used by the BN-27 scene
reconstruction script and the original SCREEN 8 data organization:

- tile patterns: `0x0000..0x3FFF`;
- block patterns: `0x4000..0x7FFF`;
- four-block map records: `0x8000..0xBFFF`;
- 256 source pixels per rendered row, stored in six planar bitplanes.

The palette order is deterministic first occurrence in the 16 KiB tile-pattern
area. `palette_rgb12[]` exposes the matching AGA 12-bit RGB values. Pixel values
not present in that palette cause a safe failure instead of silently selecting
an incorrect color.

## Deliberate limitations

This is a line-generation module, not a complete display driver. It does not
allocate Chip RAM, own the frame loop, program bitplane pointers, program the
Copper, trigger DMA, or schedule the line update against the beam. It also does
not yet decide which source map row should be fed for each of the 16 scroll
steps; that mapping remains an integration responsibility for the next stage.
The caller must provide the reconstructed 64 KiB page and a valid BN-38 ring.

## Validation

`tests/host/test_bn39_line_renderer.sh` compiles with GCC C99,
`-Wall -Wextra -Werror`. It verifies VD1/VD2 interleave, palette discovery,
RGB12 palette population, source map expansion, centered planar output, and
invalid-input rejection. No VBCC/VASM build or WinUAE hardware test is claimed.
